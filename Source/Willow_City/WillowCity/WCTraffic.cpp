#include "WCTraffic.h"
#include "WCNpc.h"
#include "WCCar.h"
#include "WCAutos.h"
#include "WCWorld.h"
#include "WCAutoLicht.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"

static constexpr float LaneOff = 280.f, Box = 950.f; // aus WCTraffic.h verschoben (MSVC: constexpr-static in DLL-Klasse nicht erlaubt)

// Zwei Strassennetze: die Kreuzungen der alten Innenstadt und das Raster der Downtown (Unreal: X Osten, Y Sueden)
static const float GTX0[] = { -5600.f, 0.f, 5600.f };
static const float GTY0[] = { -4800.f, 0.f, 4800.f };
static const float GTX1[] = { -26000.f, -13000.f, 0.f, 13000.f, 26000.f };
static const float GTY1[] = { -52500.f, -43000.f, -32000.f, -21000.f, -10000.f };
static int32 NumX(int32 Net) { return Net == 1 ? UE_ARRAY_COUNT(GTX1) : UE_ARRAY_COUNT(GTX0); }
static int32 NumY(int32 Net) { return Net == 1 ? UE_ARRAY_COUNT(GTY1) : UE_ARRAY_COUNT(GTY0); }
FVector AWCTraffic::Cross(int32 Net, int32 X, int32 Y) { return AWCWorld::City(0.f, 0.f) + FVector(Net == 1 ? GTX1[X] : GTX0[X], Net == 1 ? GTY1[Y] : GTY0[Y], 0.f); }
bool AWCTraffic::Valid(int32 Net, int32 X, int32 Y) { return X >= 0 && Y >= 0 && X < NumX(Net) && Y < NumY(Net); }

// ------------------------------------------------------------------ Wagen
AWCTrafficCar::AWCTrafficCar()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(12.f);
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetBoxExtent(FVector(245.f, 92.f, 70.f));
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCachedMaxDrawDistance(12000.f);
}

void AWCTrafficCar::BeginPlay()
{
	Super::BeginPlay();
	// Enes' Auto-Modelle (Ursprung am Boden, Front = +X), Raeder einzeln
	const int32 M = FMath::Clamp((int32)Skin, 1, WCAutos().Num() - 1);
	const FWCAuto& A = WCAutos()[M];
	Mesh->SetStaticMesh(WCAutoMesh(M, TEXT("")));
	if (!Mesh->GetStaticMesh()) { UE_LOG(LogTemp, Error, TEXT("WC_VERKEHR Fahrzeug fehlt: %s"), A.Key); return; }
	HalfZ = A.H * 50.f; HalfL = A.L * 50.f;
	Body->SetBoxExtent(FVector(HalfL, A.W * 47.f, HalfZ));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, -HalfZ));
	TArray<UStaticMeshComponent*> Wh; WCAutoWheels(this, Mesh, M, Wh);
	for (UStaticMeshComponent* C : Wh) { Wheels.Add(C); }
	LastPos = GetActorLocation();
	Lamp = UWCAutoLicht::Ensure(Lamp, this, Mesh, 9000.f);
}

void AWCTrafficCar::Place(const FVector& P, float Yaw)
{
	SetActorLocationAndRotation(FVector(P.X, P.Y, P.Z + HalfZ + 3.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	NetPos = GetActorLocation(); NetYaw = Yaw;
}

void AWCTrafficCar::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Lamp) { Lamp->Set(Licht); }
	// Raeder drehen und einschlagen, nur in Sichtnaehe
	if (Wheels.Num() && Dt > 0.0001f)
	{
		const APawn* Pw = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		const float Fw = FVector::DotProduct(GetActorLocation() - LastPos, GetActorForwardVector()); LastPos = GetActorLocation();
		const float dY = FMath::UnwindDegrees(GetActorRotation().Yaw - LastYaw); LastYaw = GetActorRotation().Yaw;
		if (FMath::Abs(Fw) > 0.05f && Fw < 400.f && (!Pw || FVector::DistSquared(Pw->GetActorLocation(), GetActorLocation()) < 6000.f * 6000.f))
		{
			const int32 M = FMath::Clamp((int32)Skin, 1, WCAutos().Num() - 1); const FWCAuto& A = WCAutos()[M];
			TArray<UStaticMeshComponent*> Wh; for (UStaticMeshComponent* C : Wheels) { Wh.Add(C); }
			WCAutoSpin(Wh, M, -Fw, WheelA, FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(FMath::DegreesToRadians(dY) * (A.Xf - A.Xr) * 100.f / FMath::Max(1.f, Fw))), -38.f, 38.f));
		}
	}
	if (HasAuthority()) { return; }
	const FVector L = GetActorLocation(), T = NetPos;
	SetActorLocationAndRotation(FVector::Dist(L, T) > 900.f ? T : FMath::VInterpTo(L, T, Dt, 7.f), FMath::RInterpTo(GetActorRotation(), FRotator(0.f, NetYaw, 0.f), Dt, 7.f), false, nullptr, ETeleportType::TeleportPhysics);
}

void AWCTrafficCar::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AWCTrafficCar, Skin, COND_InitialOnly);
	DOREPLIFETIME(AWCTrafficCar, NetPos);
	DOREPLIFETIME(AWCTrafficCar, NetYaw);
	DOREPLIFETIME(AWCTrafficCar, Licht);
}

// ------------------------------------------------------------------ Verkehr
AWCTraffic::AWCTraffic() { PrimaryActorTick.bCanEverTick = true; }

void AWCTraffic::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) { return; }
#if PLATFORM_IOS || PLATFORM_ANDROID
	const int32 N = NumCarsMobile;
#else
	const int32 N = NumCars;
#endif
	const int32 SkinOff = FMath::RandRange(0, WCAutos().Num() - 2);
	for (int32 i = 0; i < N; ++i)
	{
		const FTransform T(FVector(0.f, 0.f, -2000.f - i * 300.f));
		AWCTrafficCar* K = GetWorld()->SpawnActorDeferred<AWCTrafficCar>(AWCTrafficCar::StaticClass(), T, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!K) { continue; }
		K->Skin = (uint8)(1 + (i * 4 + SkinOff) % (WCAutos().Num() - 1)); // lauter verschiedene Fahrzeuge
		K->Cruise = WCAutos()[K->Skin].City / 3.6f * 100.f * FMath::FRandRange(0.86f, 1.06f);
		K->Net = i % 2;   // abwechselnd alte Innenstadt und Downtown
		K->FinishSpawning(T);
		Cars.Add(K);
		if (!Spawn(*K, 0.f, 15000.f)) { Spawn(*K, 0.f, 1.e9f); } // steht der Spieler weit draussen, faehrt der Verkehr trotzdem in der Stadt
	}
	UE_LOG(LogTemp, Log, TEXT("WC_VERKEHR %d Wagen"), Cars.Num());
}

void AWCTraffic::StartLine(AWCTrafficCar& K, const FVector* From)
{
	// Gerade Strecke bis zur Haltelinie der naechsten Kreuzung
	const FVector Cx = Cross(K.Net, K.NX, K.NY), F = DirV(K.Dir), R = RightV(K.Dir);
	K.B = Cx - F * Box + R * LaneOff;
	K.A = From ? *From : K.B - F * 6000.f;
	K.bTurn = false; K.S = 0.f; K.Len = FMath::Max(1.f, FVector::Dist2D(K.A, K.B)); K.NextOut = -1;
}

int32 AWCTraffic::RollOut(const AWCTrafficCar& K) const
{
	// Abbiegen wuerfeln (kein Wenden), gerade doppelt so oft wie rechts oder links
	TArray<int32> O;
	for (int32 D = 0; D < 4; ++D) { if (D != (K.Dir + 2) % 4 && Valid(K.Net, K.NX + (D == 0) - (D == 2), K.NY + (D == 1) - (D == 3))) { O.Add(D); if (D == K.Dir) { O.Add(D); } } }
	return O.Num() ? O[FMath::RandRange(0, O.Num() - 1)] : (K.Dir + 2) % 4;
}

bool AWCTraffic::Spawn(AWCTrafficCar& K, float MinD, float MaxD)
{
	for (int32 Try = 0; Try < 40; ++Try)
	{
		const int32 X = FMath::RandRange(0, NumX(K.Net) - 1), Y = FMath::RandRange(0, NumY(K.Net) - 1), D = FMath::RandRange(0, 3);
		const int32 PX = X - (D == 0) + (D == 2), PY = Y - (D == 1) + (D == 3);   // woher der Wagen kommt
		if (!Valid(K.Net, PX, PY)) { continue; }
		const FVector F = DirV(D), R = RightV(D);
		const FVector P0 = Cross(K.Net, PX, PY) + F * Box + R * LaneOff, P1 = Cross(K.Net, X, Y) - F * Box + R * LaneOff;
		const FVector P = FMath::Lerp(P0, P1, FMath::FRandRange(0.05f, 0.9f));
		bool bOk = true; float Near = MAX_flt;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APawn* Pw = It->Get() ? It->Get()->GetPawn() : nullptr; if (!Pw) { continue; }
			const FVector V = P - Pw->GetActorLocation(); Near = FMath::Min(Near, (float)V.Size2D());
			// nicht vor den Augen erscheinen
			if (MinD > 0.f && V.Size2D() < 9000.f && FVector::DotProduct(V.GetSafeNormal2D(), It->Get()->GetControlRotation().Vector()) > 0.4f) { bOk = false; }
		}
		if (Near < MinD || (Near < MAX_flt && Near > MaxD)) { bOk = false; }
		for (const TWeakObjectPtr<AWCTrafficCar>& O : Cars) { if (O.IsValid() && O.Get() != &K && FVector::Dist2D(O->GetActorLocation(), P) < 1500.f) { bOk = false; } }
		if (!bOk) { continue; }
		K.NX = X; K.NY = Y; K.Dir = D; StartLine(K, &P); K.Speed = K.Cruise * 0.6f; K.FarT = K.StuckT = 0.f; K.Place(P, F.Rotation().Yaw);
		return true;
	}
	return false;
}

void AWCTraffic::Drive(AWCTrafficCar& K, float Dt)
{
	const FVector L = K.GetActorLocation(), F = K.GetActorForwardVector(), R = K.GetActorRightVector();
	const int32 Key = K.Net * 100 + K.NX * 10 + K.NY;
	float Want = K.bTurn ? 450.f : K.Cruise;
	// Was steht voraus? (Korridor vor dem Wagen)
	float Gap = 1.e6f, CarGap = 1.e6f;
	const AActor* Who = nullptr;
	auto Obstacle = [&](const FVector& P, float HalfW, float Back, const AActor* Src = nullptr)
	{
		const FVector D = P - L; const float Fw = FVector::DotProduct(D, F) - Back;
		if (Fw > 60.f && Fw < 2600.f && FMath::Abs(FVector::DotProduct(D, R)) < HalfW && FMath::Abs(D.Z) < 260.f) { if (Fw - 30.f - K.HalfL < Gap) { Gap = Fw - 30.f - K.HalfL; Who = Src; } }
	};
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { if (const APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr) { Obstacle(P->GetActorLocation(), 175.f, 60.f, P); } }
	for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { const bool bParked = !It->HasDriver() && It->GetSpeedKmh() < 3.f; if (bParked && K.bTurn) { continue; } Obstacle(It->GetActorLocation(), bParked ? 120.f : 185.f, It->HalfL, *It); } // geparkte am Bordstein sind kein Hindernis
	for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It)
	{
		if (It->Life == 0 || FVector::DistSquared2D(It->GetActorLocation(), L) > 2600.f * 2600.f) { continue; }
		Obstacle(It->GetActorLocation() + It->GetActorForwardVector() * (It->IsWalkingLife() ? 90.f : 0.f), 190.f, 60.f, *It); // auch wer gerade auf die Fahrbahn tritt
	}
	for (const TWeakObjectPtr<AWCTrafficCar>& O : Cars)
	{
		if (!O.IsValid() || O.Get() == &K) { continue; }
		if (FVector::DotProduct(O->GetActorForwardVector(), F) > (O->bTurn ? -0.2f : 0.5f)) { const float G0 = Gap; Gap = 1.e6f; Obstacle(O->GetActorLocation(), 150.f, O->HalfL + 20.f, O.Get()); if (!O->bTurn) { CarGap = FMath::Min(CarGap, Gap + 260.f); } Gap = FMath::Min(G0, Gap); }
	}
	if (Gap < 1.e5f) { Want = FMath::Min(Want, FMath::Max(0.f, (Gap - 200.f) * 0.9f)); }
	// Kreuzung: nur ein Wagen gleichzeitig, sonst an der Haltelinie warten
	if (!K.bTurn)
	{
		const float Rest = K.Len - K.S;
		if (Rest < 1500.f)
		{
			if (K.NextOut < 0) { K.NextOut = RollOut(K); }   // Richtung schon jetzt festlegen, damit der Wagen vorher blinkt
			TWeakObjectPtr<AWCTrafficCar>& Lk = Lock.FindOrAdd(Key);
			const bool bFront = CarGap > Rest + 150.f;
			if (!Lk.IsValid() && bFront) { Lk = &K; }
			else if (Lk.Get() == &K && !bFront) { Lk = nullptr; }
			Want = FMath::Min(Want, Lk.Get() == &K ? FMath::Max(450.f, Rest * 0.9f) : FMath::Max(0.f, (Rest - 120.f) * 0.8f));
		}
	}
	K.Speed = FMath::FInterpConstantTo(K.Speed, Want, Dt, Want < K.Speed ? 1500.f : 420.f);
	if (K.StuckT > 6.f && K.StuckT - Dt <= 6.f) { UE_LOG(LogTemp, Log, TEXT("WC_STAU %s Skin %d bei %.0f,%.0f Kurve %d: Luecke %.0f wegen %s (%.0f,%.0f), Rest %.0f, Kreuzung %d von %s"), *K.GetName(), K.Skin, L.X, L.Y, K.bTurn ? 1 : 0, Gap, *GetNameSafe(Who), Who ? Who->GetActorLocation().X : 0.f, Who ? Who->GetActorLocation().Y : 0.f, K.Len - K.S, Key, *GetNameSafe(Lock.FindRef(Key).Get())); }
	if (K.Speed < 20.f) { K.StuckT += Dt; } else { K.StuckT = 0.f; }
	K.S += K.Speed * Dt; K.Driven += K.Speed * Dt;
	if (K.S >= K.Len)
	{
		const bool bMine = Lock.FindRef(Key).Get() == &K;
		if (!K.bTurn)
		{
			if (!bMine) { K.S = K.Len; K.Speed = 0.f; }
			else
			{
				K.OutDir = K.NextOut >= 0 ? K.NextOut : RollOut(K); K.NextOut = -1;
				const FVector Cx = Cross(K.Net, K.NX, K.NY);
				K.A = K.B; K.B = Cx + DirV(K.OutDir) * Box + RightV(K.OutDir) * LaneOff;
				K.C = K.OutDir == K.Dir ? (K.A + K.B) * 0.5f : Cx + RightV(K.Dir) * LaneOff + RightV(K.OutDir) * LaneOff;
				K.Len = FVector::Dist2D(K.A, K.C) * 0.55f + FVector::Dist2D(K.C, K.B) * 0.55f + FVector::Dist2D(K.A, K.B) * 0.2f; K.S = 0.f; K.bTurn = true; ++K.Turns;
			}
		}
		else
		{
			if (bMine) { Lock.Remove(Key); }
			const FVector From = K.B;
			K.Dir = K.OutDir; K.NX += (K.Dir == 0) - (K.Dir == 2); K.NY += (K.Dir == 1) - (K.Dir == 3);
			if (!Valid(K.Net, K.NX, K.NY)) { Spawn(K, 0.f, 1.e9f); return; }
			StartLine(K, &From);
		}
	}
	// Leuchten: Licht bei Dunkelheit (Nacht, Daemmerung, Nebel, Regen), Bremslicht beim Bremsen und im Stand, Blinker vor und in der Kurve
	{
		uint8 B = bDunkel ? UWCAutoLicht::Abblend : 0;
		if (Want < K.Speed - 40.f || K.Speed < 30.f) { B |= UWCAutoLicht::Bremse; }
		const int32 Out = K.bTurn ? K.OutDir : K.NextOut;
		if (Out >= 0 && Out != K.Dir && (K.bTurn || K.Len - K.S < 1500.f))
		{
			const float Side = FVector::DotProduct(DirV(Out), RightV(K.Dir));
			if (Side > 0.5f) { B |= UWCAutoLicht::BlinkR; } else if (Side < -0.5f) { B |= UWCAutoLicht::BlinkL; }
		}
		K.Licht = B;
	}
	const float T = FMath::Clamp(K.S / K.Len, 0.f, 1.f);
	FVector P, Tan;
	if (K.bTurn) { P = FMath::Square(1 - T) * K.A + 2 * (1 - T) * T * K.C + T * T * K.B; Tan = 2 * (1 - T) * (K.C - K.A) + 2 * T * (K.B - K.C); }
	else { P = FMath::Lerp(K.A, K.B, T); Tan = K.B - K.A; }
	K.Place(P, Tan.IsNearlyZero() ? K.GetActorRotation().Yaw : Tan.Rotation().Yaw);
}

void AWCTraffic::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!HasAuthority()) { return; }
	Dt = FMath::Min(Dt, 0.1f);
	DunkelT -= Dt; if (DunkelT <= 0.f) { DunkelT = 1.f; bDunkel = UWCAutoLicht::Dunkel(GetWorld()); }
	for (const TWeakObjectPtr<AWCTrafficCar>& W : Cars)
	{
		AWCTrafficCar* K = W.Get(); if (!K) { continue; }
		Drive(*K, Dt);
		float Near = MAX_flt;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { if (const APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr) { Near = FMath::Min(Near, (float)FVector::Dist2D(P->GetActorLocation(), K->GetActorLocation())); } }
		K->FarT = Near < MAX_flt && Near > 13000.f && Near < 20000.f ? K->FarT + Dt : 0.f;
		if (K->FarT > 4.f || (K->StuckT > 25.f && Near > 5000.f))
		{
			for (auto It = Lock.CreateIterator(); It; ++It) { if (It->Value.Get() == K) { It.RemoveCurrent(); } }
			Spawn(*K, 5000.f, 12000.f); K->FarT = 0.f; K->StuckT = 0.f;
		}
	}
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("WCTour"));
	LogT += Dt;
	if (bLog && LogT > 10.f)
	{
		LogT = 0.f; FString S; float MinGap = 1.e6f;
		for (const TWeakObjectPtr<AWCTrafficCar>& W : Cars)
		{
			if (!W.IsValid()) { continue; }
			S += FString::Printf(TEXT(" [%.0f,%.0f v%.0f %.0fm %dx]"), W->GetActorLocation().X, W->GetActorLocation().Y, W->Speed, W->Driven / 100.f, W->Turns);
			for (const TWeakObjectPtr<AWCTrafficCar>& O : Cars) { if (O.IsValid() && O != W) { MinGap = FMath::Min(MinGap, (float)FVector::Dist2D(O->GetActorLocation(), W->GetActorLocation())); } }
		}
		UE_LOG(LogTemp, Log, TEXT("WC_VERKEHR kleinster Abstand %.0f cm:%s"), MinGap, *S);
	}
}
