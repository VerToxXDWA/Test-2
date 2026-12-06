#include "WCLandVerkehr.h"
#include "WCTraffic.h"
#include "WCAutoLicht.h"
#include "WCWorld.h"
#include "WCOrte.h"
#include "WCGreyford.h"
#include "WCAutos.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

AWCLandVerkehr::AWCLandVerkehr() { PrimaryActorTick.bCanEverTick = true; }

// Strassen aus land.txt (alte Karte, Willow-Meter) bzw. greyford.txt (Greyford-Meter: Stadtstrassen und Landstrassen)
static void LeseStrassen(TArray<FWCLandRoad>& R, const TArray<FString>& Lines, bool bG)
{
	for (const FString& L : Lines)
	{
		if (!L.StartsWith(TEXT("S "))) { continue; }
		TArray<FString> A; L.ParseIntoArrayWS(A); if (A.Num() < 3) { continue; }
		FWCLandRoad Rd; Rd.Name = A[1]; const int32 N = FCString::Atoi(*A[2]);
		for (int32 k = 0; k < N && 5 + 3 * k < A.Num(); ++k)
		{
			const float X = FCString::Atof(*A[3 + 3 * k]), Y = FCString::Atof(*A[4 + 3 * k]), Z = FCString::Atof(*A[5 + 3 * k]);
			Rd.P.Add(bG ? WCOrte::G(X, Y, Z) : AWCWorld::City(X, Y, Z));
		}
		float S = 0.f; for (int32 k = 0; k < Rd.P.Num(); ++k) { if (k) { S += FVector::Dist2D(Rd.P[k], Rd.P[k - 1]); } Rd.S.Add(S); }
		Rd.Len = S; Rd.bStadt = Rd.Name.StartsWith(TEXT("Stadt_")); if (Rd.P.Num() > 2) { R.Add(Rd); }
	}
}

const TArray<FWCLandRoad>& AWCLandVerkehr::Roads()
{
	if (WCOrte::Aktiv())
	{
		static TArray<FWCLandRoad> G; static bool bG = false;
		if (!bG) { bG = true; LeseStrassen(G, AWCGreyford::Daten(), true); }
		return G;
	}
	static TArray<FWCLandRoad> R; static bool bDone = false;
	if (bDone) { return R; }
	bDone = true; TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectContentDir() / TEXT("WillowCity/LandData/land.txt")))) { return R; }
	LeseStrassen(R, Lines, false);
	return R;
}

FVector AWCLandVerkehr::At(const FWCLandRoad& R, float S, float Dir, float Right, FVector* Fwd)
{
	S = FMath::Clamp(S, 0.f, R.Len); int32 i = FMath::Clamp(Algo::UpperBound(R.S, S) - 1, 0, R.P.Num() - 2);
	const float T = (S - R.S[i]) / FMath::Max(1.f, R.S[i + 1] - R.S[i]); const FVector P = FMath::Lerp(R.P[i], R.P[i + 1], T);
	FVector F = (R.P[i + 1] - R.P[i]).GetSafeNormal2D() * Dir; if (Fwd) { *Fwd = F; }
	return P + FVector(-F.Y, F.X, 0.f) * -Right * -1.f;
}

// Kreuzungen: je Strassen-Ende (Strasse * 2 + 0 Anfang / 1 Ende) die Strassen, die dort bis 15 m nah vorbeigehen, mit dem Weg S dort
namespace { struct FWCJoin { int32 Road; float S; }; }
static const TArray<TArray<FWCJoin>>& Joins()
{
	static TArray<TArray<FWCJoin>> J; static const void* For = nullptr;
	const TArray<FWCLandRoad>& R = AWCLandVerkehr::Roads();
	if (For == &R) { return J; }
	For = &R; J.Reset(); J.SetNum(R.Num() * 2);
	for (int32 r = 0; r < R.Num(); ++r)
	{
		for (int32 e = 0; e < 2; ++e)
		{
			const FVector E = e ? R[r].P.Last() : R[r].P[0];
			for (int32 j = 0; j < R.Num(); ++j)
			{
				if (j == r) { continue; }
				float Best = 1500.f, Bs = -1.f;
				for (int32 i = 1; i < R[j].P.Num(); ++i)
				{
					const FVector A = R[j].P[i - 1], B = R[j].P[i], D = (B - A) * FVector(1, 1, 0); const float L2 = FMath::Max(1.f, D.SizeSquared());
					const float T = FMath::Clamp(FVector::DotProduct((E - A) * FVector(1, 1, 0), D) / L2, 0.f, 1.f);
					const float Dd = FVector::Dist2D(E, A + (B - A) * T);
					if (Dd < Best) { Best = Dd; Bs = R[j].S[i - 1] + (R[j].S[i] - R[j].S[i - 1]) * T; }
				}
				if (Bs >= 0.f) { J[r * 2 + e].Add({ j, Bs }); }
			}
		}
	}
	return J;
}

// Greyford: Strasse nach Laenge, Stadtstrassen dreifach (dort ist man meistens)
int32 AWCLandVerkehr::PickRoad(int32 Seed)
{
	const TArray<FWCLandRoad>& R = Roads(); float Sum = 0.f;
	for (const FWCLandRoad& Rd : R) { Sum += Rd.Len * (Rd.bStadt ? 3.f : 1.f); }
	float X = FMath::FRand() * Sum;
	for (int32 i = 0; i < R.Num(); ++i) { X -= R[i].Len * (R[i].bStadt ? 3.f : 1.f); if (X <= 0.f) { return i; } }
	return FMath::Max(0, R.Num() - 1);
}

void AWCLandVerkehr::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || Roads().Num() == 0) { return; }
	const bool bG = WCOrte::Aktiv();
#if PLATFORM_IOS || PLATFORM_ANDROID
	const int32 N = bG ? NumCarsMobileGreyford : NumCarsMobile;
#else
	const int32 N = bG ? NumCarsGreyford : NumCars;
#endif
	for (int32 i = 0; i < N; ++i)
	{
		FCar C; C.Road = bG ? PickRoad(i) : i % Roads().Num(); const FWCLandRoad& R = Roads()[C.Road]; C.Dir = (bG ? FMath::RandBool() : (i / Roads().Num()) % 2) ? -1.f : 1.f; C.S = FMath::FRandRange(0.25f, 0.85f) * R.Len;
		const FTransform T(FVector(0.f, 0.f, -3000.f - i * 400.f));
		AWCTrafficCar* K = GetWorld()->SpawnActorDeferred<AWCTrafficCar>(AWCTrafficCar::StaticClass(), T, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!K) { continue; }
		K->Skin = (uint8)(1 + FMath::RandRange(0, WCAutos().Num() - 2)); K->FinishSpawning(T);
		C.A = K; C.Cruise = (R.bStadt ? FMath::FRandRange(35.f, 50.f) : FMath::FRandRange(75.f, 95.f)) / 3.6f * 100.f; C.V = C.Cruise * 0.7f; Cars.Add(C);
	}
	UE_LOG(LogTemp, Log, TEXT("WC_LANDVERKEHR %d Wagen auf %d Strassen"), Cars.Num(), Roads().Num());
}

void AWCLandVerkehr::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!HasAuthority()) { return; }
	Dt = FMath::Min(Dt, 0.1f);
	TArray<FVector> Pl; for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { if (const APawn* Pw = It->Get() ? It->Get()->GetPawn() : nullptr) { Pl.Add(Pw->GetActorLocation()); } }
	const bool bDunkel = UWCAutoLicht::Dunkel(GetWorld());
	auto Seen = [&Pl](const FVector& X) { for (const FVector& Q : Pl) { if (FVector::Dist(Q, X) < 18000.f) { return true; } } return false; };
	for (FCar& C : Cars)
	{
		AWCTrafficCar* K = C.A.Get(); if (!K) { continue; }
		const FWCLandRoad& R = Roads()[C.Road];
		// Kurven: Tempo nach der Richtungsaenderung auf den naechsten 60 m
		FVector F0, F1; At(R, C.S, C.Dir, 0.f, &F0); At(R, C.S + C.Dir * 6000.f, C.Dir, 0.f, &F1);
		const float Turn = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(F0, F1), -1.f, 1.f)));
		float Want = C.Cruise * FMath::Clamp(1.f - Turn / 70.f, 0.45f, 1.f);
		// Hindernisse vorn auf der eigenen Spur: Spieler, Autos, andere Landwagen
		const FVector Me = K->GetActorLocation(), Rt(-F0.Y, F0.X, 0.f); float Gap = 1e9f;
		auto Look = [&](const FVector& Q, float Half) { const FVector D = Q - Me; const float Fw = FVector::DotProduct(D, F0); if (Fw > K->HalfL * 0.6f && Fw < 5000.f && FMath::Abs(FVector::DotProduct(D, Rt)) < Half && FMath::Abs(D.Z) < 400.f) { Gap = FMath::Min(Gap, Fw - K->HalfL - 300.f); } };
		for (const FVector& Q : Pl) { Look(Q, 260.f); }
		for (const FCar& O : Cars) { if (&O != &C && O.A.IsValid()) { Look(O.A->GetActorLocation(), 230.f); } }
		if (Gap < 1e8f) { Want = FMath::Min(Want, FMath::Max(0.f, Gap * 0.8f)); }
		// Kreuzung voraus: 60 m vor dem Ende eine anschliessende Strasse waehlen, Blinker-Seite aus dem Knick, vor dem Abbiegen langsam
		const float Rem = C.Dir > 0.f ? R.Len - C.S : C.S;
		if (C.Next < 0 && Rem < 6000.f)
		{
			const TArray<FWCJoin>& Js = Joins()[C.Road * 2 + (C.Dir > 0.f ? 1 : 0)];
			if (Js.Num())
			{
				const FWCJoin& J = Js[FMath::RandRange(0, Js.Num() - 1)]; const FWCLandRoad& Rn = Roads()[J.Road];
				const float Nd = J.S < 1500.f ? 1.f : (J.S > Rn.Len - 1500.f ? -1.f : (FMath::RandBool() ? 1.f : -1.f));
				if ((Nd > 0.f ? Rn.Len - J.S : J.S) > 3000.f)
				{
					C.Next = J.Road; C.NS = J.S; C.NDir = Nd;
					FVector Fc, Fn; At(R, C.Dir > 0.f ? R.Len - 10.f : 10.f, C.Dir, 0.f, &Fc); At(Rn, J.S, Nd, 0.f, &Fn);
					const float A = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Fc, Fn), -1.f, 1.f)));
					C.BSide = A > 30.f ? (FVector::CrossProduct(Fc, Fn).Z > 0.f ? 2 : 1) : 0;
				}
			}
		}
		if (C.Next >= 0 && C.BSide) { Want = FMath::Min(Want, 550.f + Rem * 0.3f); }
		// Ende der Strasse ohne Abzweig: wenden, wenn es keiner sieht, sonst warten
		const bool bEnd = C.Next < 0 && ((C.Dir > 0.f && C.S > R.Len - 900.f) || (C.Dir < 0.f && C.S < 900.f));
		if (bEnd)
		{
			Want = 0.f;
			if (!Seen(Me))
			{
				C.Dir = -C.Dir; C.V = C.Cruise * 0.6f;
				if (FMath::RandBool())
				{
					// auf eine andere Strasse wechseln, aber nur, wo es auch dort keiner sieht
					const int32 Nr = WCOrte::Aktiv() ? PickRoad(FMath::Rand()) : FMath::RandRange(0, Roads().Num() - 1);
					const float Ns = C.Dir > 0.f ? 1200.f : Roads()[Nr].Len - 1200.f;
					if (!Seen(At(Roads()[Nr], Ns, C.Dir, 210.f)))
					{
						C.Road = Nr; C.S = Ns;
						const bool bSt = Roads()[Nr].bStadt; C.Cruise = (bSt ? FMath::FRandRange(35.f, 50.f) : FMath::FRandRange(75.f, 95.f)) / 3.6f * 100.f; C.V = C.Cruise * 0.6f;
					}
				}
			}
		}
		C.V = FMath::FInterpConstantTo(C.V, Want, Dt, Want < C.V ? 900.f : 320.f);
		C.S += C.V * Dt * C.Dir;
		if (C.Next >= 0 && (C.Dir > 0.f ? C.S >= R.Len - 100.f : C.S <= 100.f))
		{
			// abbiegen: auf die naechste Strasse, der Wagen gleitet in gut einer Sekunde von der alten Lage hinueber
			const FVector OldP = K->GetActorLocation(); const float OldYaw = K->GetActorRotation().Yaw;
			C.Road = C.Next; C.S = C.NS; C.Dir = C.NDir; C.Next = -1;
			const bool bSt = Roads()[C.Road].bStadt; C.Cruise = (bSt ? FMath::FRandRange(35.f, 50.f) : FMath::FRandRange(75.f, 95.f)) / 3.6f * 100.f;
			FVector Fn; const FVector Np = At(Roads()[C.Road], C.S, C.Dir, 210.f, &Fn);
			C.Off = (OldP - Np) * FVector(1, 1, 0); C.OffYaw = FRotator::NormalizeAxis(OldYaw - Fn.Rotation().Yaw);
		}
		const float Dk = FMath::Exp(-Dt * 2.2f); C.Off *= Dk; C.OffYaw *= Dk;
		FVector Fw; const FVector P = At(Roads()[C.Road], C.S, C.Dir, 210.f, &Fw);
		K->Speed = C.V; K->Place(P + C.Off, Fw.Rotation().Yaw + C.OffYaw);
		// Leuchten: Licht bei Dunkelheit, Bremslicht beim Bremsen/Stehen, Blinker vor Ecken in der Stadt (Seite aus der Kurve der naechsten 40 m)
		{
			uint8 B = bDunkel ? UWCAutoLicht::Abblend : 0;
			if (Want < C.V - 40.f || C.V < 30.f) { B |= UWCAutoLicht::Bremse; }
			// vor dem Abbiegen an der Kreuzung (und bis der Wagen eingeschwenkt ist)
			const uint8 Bs = (C.Next >= 0 || C.Off.Size2D() > 120.f) ? C.BSide : 0;
			if (Bs) { B |= Bs == 2 ? UWCAutoLicht::BlinkR : UWCAutoLicht::BlinkL; }
			else if (R.bStadt && !bEnd)
			{
				FVector G0, G1; At(R, C.S, C.Dir, 0.f, &G0); At(R, C.S + C.Dir * 4000.f, C.Dir, 0.f, &G1);
				const float Ang = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(G0, G1), -1.f, 1.f)));
				if (Ang > 30.f) { B |= FVector::CrossProduct(G0, G1).Z > 0.f ? UWCAutoLicht::BlinkR : UWCAutoLicht::BlinkL; }
			}
			K->Licht = B;
		}
	}
	LogT += Dt;
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("WCTour"));
	if (bLog && LogT > 10.f) { LogT = 0.f; FString S; for (const FCar& C : Cars) { S += FString::Printf(TEXT(" [%s %.0fm %.0fkm/h]"), *Roads()[C.Road].Name, C.S / 100.f, C.V * 0.036f); } UE_LOG(LogTemp, Log, TEXT("WC_LANDVERKEHR%s"), *S); }
}
