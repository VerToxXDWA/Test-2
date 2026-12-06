#include "WCCar.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Willow_CityCharacter.h"
#include "WCAutos.h"
#include "Net/UnrealNetwork.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "WCAutoLicht.h"

AWCCar::AWCCar()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(30.f);
	SetNetCullDistanceSquared(FMath::Square(120000.f));   // grosse Map: Wagen des Mitspielers bis 1,2 km sichtbar
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetBoxExtent(FVector(250.f, 95.f, 70.f));
	Body->SetCollisionProfileName(TEXT("Vehicle"));
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(Body);
	Arm->TargetArmLength = 700.f;
	Arm->SetRelativeRotation(FRotator(-14.f, 0.f, 0.f));
	Arm->SocketOffset = FVector(0.f, 0.f, 120.f);
	Arm->bEnableCameraLag = true;
	Arm->bEnableCameraRotationLag = true;
	Arm->CameraLagSpeed = 6.f;
	Arm->CameraRotationLagSpeed = 4.f;
	Arm->bInheritPitch = false;
	Arm->bInheritRoll = false;
	Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Cam"));
	Cam->SetupAttachment(Arm);
	Cam->SetFieldOfView(80.f);
}

void AWCCar::BeginPlay()
{
	Super::BeginPlay();
	LastPos = GetActorLocation();
	ApplyModel();
}

void AWCCar::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCCar, Model);
	DOREPLIFETIME(AWCCar, NetSteer);
	DOREPLIFETIME(AWCCar, NetLoc);
	DOREPLIFETIME(AWCCar, NetYaw);
	DOREPLIFETIME(AWCCar, NetSpeed);
	DOREPLIFETIME(AWCCar, Lamps);
	DOREPLIFETIME(AWCCar, NetLicht);
}

const TCHAR* AWCCar::GetCarName() const { return WCAutos().IsValidIndex(Model) ? WCAutos()[Model].Name : TEXT(""); }

void AWCCar::ApplyModel()
{
	for (UStaticMeshComponent* C : Wheels) { if (C) { C->DestroyComponent(); } }
	Wheels.Reset(); bLit = false;
	if (Model > 0 && WCAutos().IsValidIndex(Model))
	{
		// Enes' Modell: Ursprung am Boden in der Wagenmitte, Front = +X, Raeder einzeln
		const FWCAuto& A = WCAutos()[Model];
		Mesh->SetStaticMesh(WCAutoMesh(Model, TEXT("")));
		if (!Mesh->GetStaticMesh()) { UE_LOG(LogTemp, Error, TEXT("WC_AUTO Modell fehlt: %s"), A.Key); }
		HalfL = A.L * 50.f; HalfW = A.W * 50.f; HalfHeight = (A.H - 0.25f) * 50.f;
		Body->SetBoxExtent(FVector(HalfL * 0.97f, HalfW * 0.95f, HalfHeight));
		Mesh->SetRelativeScale3D(FVector(1.f)); Mesh->SetRelativeLocation(FVector(0.f, 0.f, -HalfHeight - Clear + 3.f));
		TArray<UStaticMeshComponent*> Wh; WCAutoWheels(this, Mesh, Model, Wh);
		for (UStaticMeshComponent* C : Wh) { Wheels.Add(C); }
		Arm->TargetArmLength = 420.f + A.L * 62.f + (A.L > 8.f ? 450.f : 0.f); Arm->SocketOffset = FVector(0.f, 0.f, 60.f + A.H * 45.f);
	}
	// Modell: Crown Victoria, ca. 5,2 m lang, Front = +X
	else if (UStaticMesh* PM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/WillowCity/Vehicles/SM_PoliceCar.SM_PoliceCar"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Mesh->SetStaticMesh(PM);
		const FBox B = PM->GetBoundingBox();
		const float Len = FMath::Max(B.GetSize().X, 1.f);
		const float S = 520.f / Len;
		Mesh->SetRelativeScale3D(FVector(S));
		HalfHeight = B.GetSize().Z * S * 0.45f; HalfL = 260.f; HalfW = B.GetSize().Y * S * 0.5f;
		Body->SetBoxExtent(FVector(Len * S * 0.47f, B.GetSize().Y * S * 0.45f, HalfHeight));
		Mesh->SetRelativeLocation(-B.GetCenter() * S + FVector(0.f, 0.f, B.GetSize().Z * S * 0.5f - HalfHeight - (Clear - 2.f)));
	}
	MeshBase = Mesh->GetRelativeLocation(); SlopeP = 0.f; SlopeR = 0.f;
	Mesh->SetCachedMaxDrawDistance(12000.f);
	Licht = UWCAutoLicht::Ensure(Licht, this, Mesh, 12000.f);
}

void AWCCar::Settle()
{
	FHitResult G; FCollisionQueryParams Q(SCENE_QUERY_STAT(WCCarSettle), false, this); const FVector L = GetActorLocation();
	if (GetWorld()->LineTraceSingleByChannel(G, L + FVector(0, 0, 100.f), L - FVector(0, 0, 500.f), ECC_WorldStatic, Q)) { SetActorLocation(FVector(L.X, L.Y, G.ImpactPoint.Z + HalfHeight + Clear)); }
	LastPos = GetActorLocation(); NetLoc = LastPos; NetYaw = GetActorRotation().Yaw;
}

void AWCCar::Enter(AWillow_CityCharacter* Who)
{
	if (!Who || Driver.IsValid()) { return; }
	APlayerController* PC = Cast<APlayerController>(Who->GetController());
	if (!PC) { return; }
	Driver = Who;
	Who->GetCharacterMovement()->DisableMovement();
	Who->SetActorEnableCollision(false);
	Who->SetActorHiddenInGame(true);
	PC->Possess(this);
}

void AWCCar::ExitCar()
{
	AWillow_CityCharacter* Who = Driver.Get();
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!Who || !PC) { return; }
	const FVector Out = GetActorLocation() - GetActorRightVector() * (HalfW + 75.f) + FVector(0.f, 0.f, 60.f);
	Who->SetActorLocation(Out, false, nullptr, ETeleportType::TeleportPhysics);
	Who->SetActorHiddenInGame(false);
	Who->SetActorEnableCollision(true);
	Who->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	PC->Possess(Who);
	PC->SetControlRotation(GetActorRotation());
	Driver = nullptr;
	Throttle = Steer = 0.f;
}

void AWCCar::ServerInput_Implementation(float InThrottle, float InSteer, bool bInBrake)
{
	Throttle = FMath::Clamp(InThrottle, -1.f, 1.f);
	Steer = FMath::Clamp(InSteer, -1.f, 1.f);
	bBrake = bInBrake;
}

void AWCCar::ServerExit_Implementation()
{
	ExitCar();
}

void AWCCar::SetLamps(uint8 L)
{
	if (!IsPolice()) { L &= ~8; }
	if (HasAuthority()) { Lamps = L; ApplyLamps(); } else { Lamps = L; ApplyLamps(); ServerLamps(L); }
}

void AWCCar::ServerLamps_Implementation(uint8 L) { Lamps = IsPolice() ? L : (L & ~8); ApplyLamps(); }

void AWCCar::AddLook(float DYaw, float DPitch)
{
	LookYaw = FMath::Clamp(LookYaw + DYaw, -170.f, 170.f); LookPitch = FMath::Clamp(LookPitch + DPitch, -35.f, 25.f); LookIdle = 0.f;
}

void AWCCar::ApplyLamps()
{
	// Scheinwerfer und Nebel als echtes Licht nur fuer den, der faehrt (iPhone); andere sehen das Leuchten der Lampen am Modell
	const bool bLocal = IsLocallyControlled();
	const int32 Mode = Lamps & 3; const bool bFog = (Lamps & 4) != 0, bSiren = (Lamps & 8) != 0;
	const float Gz = -HalfHeight - Clear;
	if (bLocal && (Mode > 0 || bFog))
	{
		if (Heads.Num() == 0)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				USpotLightComponent* L = NewObject<USpotLightComponent>(this); L->SetupAttachment(Body); L->RegisterComponent();
				L->SetCastShadows(false); L->SetIntensityUnits(ELightUnits::Candelas); L->SetLightColor(i < 2 ? FLinearColor(1.f, 0.93f, 0.78f) : FLinearColor(1.f, 0.85f, 0.55f));
				L->SetRelativeLocation(FVector(HalfL * 0.93f, (i % 2 ? 1.f : -1.f) * HalfW * (i < 2 ? 0.62f : 0.72f), Gz + (i < 2 ? 70.f : 38.f)));
				Heads.Add(L);
			}
		}
		for (int32 i = 0; i < 2; ++i)
		{
			USpotLightComponent* L = Heads[i]; L->SetVisibility(Mode > 0);
			L->SetIntensity(Mode == 2 ? 2600.f : 1100.f); L->SetAttenuationRadius(Mode == 2 ? 13000.f : 5500.f);
			L->SetInnerConeAngle(Mode == 2 ? 10.f : 16.f); L->SetOuterConeAngle(Mode == 2 ? 26.f : 38.f);
			L->SetRelativeRotation(FRotator(Mode == 2 ? -0.6f : -2.6f, 0.f, 0.f));
		}
		for (int32 i = 2; i < 4; ++i)
		{
			USpotLightComponent* L = Heads[i]; L->SetVisibility(bFog);
			L->SetIntensity(260.f); L->SetAttenuationRadius(1800.f); L->SetInnerConeAngle(30.f); L->SetOuterConeAngle(62.f); L->SetRelativeRotation(FRotator(-9.f, 0.f, 0.f));
		}
	}
	else { for (USpotLightComponent* L : Heads) { if (L) { L->SetVisibility(false); } } }
	// Blaulicht: zwei Lichter auf dem Dach, blinken im Wechsel (Tick)
	if (bSiren && Blues.Num() == 0)
	{
		for (int32 i = 0; i < 2; ++i)
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this); L->SetupAttachment(Body); L->RegisterComponent();
			L->SetCastShadows(false); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0.f); L->SetAttenuationRadius(1400.f);
			L->SetLightColor(i == 0 ? FLinearColor(0.1f, 0.25f, 1.f) : FLinearColor(1.f, 0.08f, 0.05f));
			L->SetRelativeLocation(FVector(-20.f, (i ? 1.f : -1.f) * 45.f, HalfHeight + 30.f)); Blues.Add(L);
		}
	}
	for (UPointLightComponent* L : Blues) { if (L) { L->SetVisibility(bSiren); } }
	bHeadsLocal = bLocal;
}

void AWCCar::Tick(float Dt)
{
	Super::Tick(Dt);
	// Umsehen kehrt nach einer Weile zur Fahrtrichtung zurueck; Blaulicht blinkt
	LookIdle += Dt;
	if (LookIdle > 1.6f) { LookYaw = FMath::FInterpTo(LookYaw, 0.f, Dt, 2.5f); LookPitch = FMath::FInterpTo(LookPitch, 0.f, Dt, 2.5f); }
	if (Arm) { Arm->SetRelativeRotation(FRotator(-14.f + LookPitch, LookYaw, 0.f)); }
	if (Blues.Num() == 2 && (Lamps & 8)) { SirenT += Dt; const bool bA = FMath::Fmod(SirenT, 0.5f) < 0.25f; Blues[0]->SetIntensity(bA ? 900.f : 0.f); Blues[1]->SetIntensity(bA ? 0.f : 900.f); }
	if (!IsLocallyControlled() && bHeadsLocal) { ApplyLamps(); }
	TickLicht(Dt);
	// Eingabe lesen (nur beim Fahrer)
	if (IsLocallyControlled())
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			float T = 0.f, S = 0.f;
			if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up)) { T += 1.f; }
			if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down)) { T -= 1.f; }
			if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) { S += 1.f; }
			if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left)) { S -= 1.f; }
			T += PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) - PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
			S += PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
			T += TouchInput.Y * -1.f;
			S += TouchInput.X;
			const bool bB = PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) || bTouchHand;
			if (PC->WasInputKeyJustPressed(EKeys::L)) { CycleLights(); }
			if (PC->WasInputKeyJustPressed(EKeys::N)) { ToggleFog(); }
			if (PC->WasInputKeyJustPressed(EKeys::K)) { ToggleSiren(); }
			if (PC->WasInputKeyJustPressed(EKeys::Q)) { BlinkLeft(); }
			if (PC->WasInputKeyJustPressed(EKeys::R)) { BlinkRight(); }
			if (PC->WasInputKeyJustPressed(EKeys::H)) { ToggleHazard(); }
			{ float MX = 0.f, MY = 0.f; PC->GetInputMouseDelta(MX, MY); if (PC->IsInputKeyDown(EKeys::RightMouseButton) && FMath::Abs(MX) + FMath::Abs(MY) > 0.f) { AddLook(MX * 1.2f, MY * 1.2f); } }
			if (bHeadsLocal != IsLocallyControlled()) { ApplyLamps(); }
			if (HasAuthority()) { Throttle = FMath::Clamp(T, -1.f, 1.f); Steer = FMath::Clamp(S, -1.f, 1.f); bBrake = bB; }
			else { ServerInput(T, S, bB); }
			if (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))
			{
				if (HasAuthority()) { ExitCar(); } else { ServerExit(); }
				return;
			}
		}
	}
	if (!HasAuthority())
	{
		// Mitspieler: zur gemeldeten Stelle gleiten, zwischen zwei Meldungen mit dem letzten Tempo weiter
		if (!NetLoc.IsZero())
		{
			if (!LastNet.Equals(NetLoc, 0.05f)) { LastNet = NetLoc; SinceNet = 0.f; } else { SinceNet += Dt; }
			const FRotator Rt(0.f, NetYaw, 0.f); const FVector Goal = FVector(NetLoc) + Rt.Vector() * NetSpeed * FMath::Min(SinceNet, 0.15f);
			const bool bFar = FVector::Dist(GetActorLocation(), Goal) > 900.f;
			SetActorLocationAndRotation(bFar ? Goal : FMath::VInterpTo(GetActorLocation(), Goal, Dt, 16.f), bFar ? Rt : FMath::RInterpTo(GetActorRotation(), Rt, Dt, 14.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		TickLook(Dt);
		return;
	}
	Dt = FMath::Min(Dt, 0.066f);
	NetLoc = GetActorLocation(); NetYaw = GetActorRotation().Yaw; NetSpeed = Speed;
	// Steht und niemand faehrt: nichts rechnen
	if (!Driver.IsValid() && FMath::Abs(Speed) < 1.f && FMath::Abs(Slide) < 1.f) { Speed = Slide = 0.f; TickLook(Dt); return; }
	// Fahrphysik je Wagen: Anzug faellt zum Hoechsttempo hin ab, Bremse und Seitenhalt nach Haftung
	const FWCAuto& A = WCAutos()[FMath::Clamp((int32)Model, 0, WCAutos().Num() - 1)];
	const float VMax = A.Top / 3.6f * 100.f, A0 = A.A0() * 100.f, MaxR = A.Top < 100.f ? 350.f : 800.f;
	const float Vn = FMath::Clamp(FMath::Abs(Speed) / VMax, 0.f, 1.f);
	if (Throttle > 0.05f && !bBrake) { Speed += Throttle * (Speed < -30.f ? A.Brake * 100.f : A0 * (1.f - Vn * Vn)) * Dt; }
	else if (Throttle < -0.05f && !bBrake) { Speed += Throttle * (Speed > 30.f ? A.Brake * 100.f : A0 * 0.55f) * Dt; }
	else { Speed = FMath::FInterpConstantTo(Speed, 0.f, Dt, bBrake ? A.Grip * 560.f : 60.f + 260.f * Vn); }
	Speed = FMath::Clamp(Speed, -MaxR, VMax);
	// Lenkung: Einspurmodell, Einschlag wird mit dem Tempo kleiner, Kurve nie enger als die Haftung erlaubt
	const float V = FMath::Abs(Speed) / 100.f, Base = FMath::Max(2.f, A.Xf - A.Xr);
	const float MaxDeg = FMath::Lerp(A.L > 8.f ? 42.f : 34.f, 5.f, FMath::Clamp(V / 38.f, 0.f, 1.f));
	SteerDeg = FMath::FInterpConstantTo(SteerDeg, Steer * MaxDeg, Dt, FMath::Lerp(150.f, 60.f, FMath::Clamp(V / 30.f, 0.f, 1.f)));
	NetSteer = SteerDeg;
	const float Grip = A.Grip * 9.81f * (bBrake ? 0.42f : 1.f);
	float Yaw = Speed / 100.f / Base * FMath::Tan(FMath::DegreesToRadians(SteerDeg));
	const float YMax = V > 1.f ? A.Grip * 9.81f * (bBrake ? 1.35f : 1.05f) / V : 10.f;
	Yaw = FMath::Clamp(Yaw, -YMax, YMax);
	// Beim Drehen bleibt ein Teil der Bewegung in alter Richtung: daraus entsteht das Rutschen
	const float dA = Yaw * Dt, F0 = Speed, S0 = Slide;
	AddActorWorldRotation(FRotator(0.f, FMath::RadiansToDegrees(dA), 0.f));
	Speed = F0 * FMath::Cos(dA) + S0 * FMath::Sin(dA);
	Slide = S0 * FMath::Cos(dA) - F0 * FMath::Sin(dA);
	Slide = FMath::FInterpConstantTo(Slide, 0.f, Dt, Grip * 100.f * 1.12f);
	const FVector Move = (GetActorForwardVector() * Speed + GetActorRightVector() * Slide) * Dt;
	// Stufe: vor dem Schieben kurz anheben, danach wieder auf den Boden (Steigungen, Bordsteine, Kanten im Gelaende)
	const float Step = 45.f; AddActorWorldOffset(FVector(0.f, 0.f, Step), false);
	FHitResult Hit;
	AddActorWorldOffset(FVector(Move.X, Move.Y, 0.f), true, &Hit);
	for (int32 Try = 0; Try < 3 && Hit.bBlockingHit && Hit.bStartPenetrating && Hit.Normal.Z > 0.55f; ++Try)
	{
		// steckt unten im Hang (steile Kuppe, Boeschung am Rand): nach oben herausheben und nochmal schieben
		AddActorWorldOffset(FVector(0.f, 0.f, FMath::Min(Hit.PenetrationDepth + 10.f + Try * 30.f, 150.f)), false);
		Hit = FHitResult(); AddActorWorldOffset(FVector(Move.X, Move.Y, 0.f), true, &Hit);
	}
	if (Hit.bBlockingHit && Hit.bStartPenetrating && Hit.Normal.Z > 0.55f) { AddActorWorldOffset(FVector(Move.X, Move.Y, 0.f), false); Hit = FHitResult(); }   // Boden, kein Hindernis: einfach weiter
	if (Hit.bBlockingHit && FMath::Abs(Speed) > 300.f)
	{
		static double LastLog = 0.0; const double Now = FPlatformTime::Seconds();
		if (Now - LastLog > 2.0) { LastLog = Now; UE_LOG(LogTemp, Log, TEXT("WC_AUTOSTOSS %s n=(%.2f,%.2f,%.2f) start=%d tief=%.0f t=%.2f bei %.0f,%.0f"), Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("?"), Hit.Normal.X, Hit.Normal.Y, Hit.Normal.Z, Hit.bStartPenetrating ? 1 : 0, Hit.PenetrationDepth, Hit.Time, (GetActorLocation().X + 60000.f) / 100.f, -GetActorLocation().Y / 100.f); }
	}
	if (Hit.bBlockingHit && Hit.ImpactNormal.Z > 0.55f && !Hit.bStartPenetrating)
	{
		// Steigung (Strasse, Gelaende): kein Hindernis, am Hang entlang weiter; die Bodenfolge setzt die Hoehe
		const float Up = Move.Size2D() * FMath::Min(1.2f, FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).Size() / Hit.ImpactNormal.Z) + 2.f;
		AddActorWorldOffset(FVector(0.f, 0.f, Up), false); FHitResult H2; AddActorWorldOffset(FVector(Move.X, Move.Y, 0.f) * (1.f - Hit.Time), true, &H2);
		Hit = H2;
	}
	if (Hit.bBlockingHit && !(Hit.ImpactNormal.Z > 0.55f))
	{
		// Aufprall: frontal prallt er ab, streifend rutscht er an der Wand entlang
		const FVector N = Hit.ImpactNormal.GetSafeNormal2D();
		const float Front = FMath::Abs(FVector::DotProduct(GetActorForwardVector(), N));
		if (Hit.bStartPenetrating) { AddActorWorldOffset(FVector(Hit.Normal.X, Hit.Normal.Y, 0.f) * FMath::Max(4.f, Hit.PenetrationDepth + 1.f), false); Speed *= 0.6f; Slide = 0.f; }
		else if (Front > 0.5f) { Speed *= -0.18f; Slide = 0.f; }
		else
		{
			FHitResult H2; const FVector Rest = FVector::VectorPlaneProject(Move * (1.f - Hit.Time), N);
			AddActorWorldOffset(FVector(Rest.X, Rest.Y, 0.f), true, &H2); Speed *= FMath::Max(0.f, 1.f - 2.2f * Dt - Front * 0.4f); Slide = 0.f;
			const float Side = FVector::DotProduct(GetActorRightVector(), N); AddActorWorldRotation(FRotator(0.f, FMath::Clamp(Side, -1.f, 1.f) * FMath::Sign(Speed) * 30.f * Dt, 0.f));
		}
	}
	// Am Boden halten
	FHitResult G;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(WCCarGround), false, this);
	if (Driver.IsValid()) { Q.AddIgnoredActor(Driver.Get()); }
	const FVector L = GetActorLocation(); const float Was = L.Z - Step;
	if (GetWorld()->LineTraceSingleByChannel(G, L + FVector(0, 0, 40.f), L - FVector(0, 0, 400.f), ECC_WorldStatic, Q))
	{
		const float Z = G.ImpactPoint.Z + HalfHeight + Clear;
		SetActorLocation(FVector(L.X, L.Y, FMath::Abs(Z - Was) < 70.f ? Z : FMath::FInterpTo(Was, Z, Dt, 14.f)));
	}
	else { SetActorLocation(FVector(L.X, L.Y, Was)); }
	// Fahrer mitnehmen (unsichtbar), damit er beim Aussteigen am Auto ist
	if (Driver.IsValid()) { Driver->SetActorLocation(GetActorLocation() + FVector(0, 0, 200.f)); }
	TickLook(Dt);
}

void AWCCar::TickLicht(float Dt)
{
	if (HasAuthority())
	{
		const bool bD = Driver.IsValid();
		// Abblendlicht geht bei Dunkelheit, Nebel oder Regen von selbst an (beim Einsteigen oder wenn es dunkel wird), und wieder aus, wenn es nur deshalb an war
		DunkelT -= Dt;
		if (DunkelT <= 0.f || bD != bHadDriver)
		{
			DunkelT = 0.5f; const bool bNow = UWCAutoLicht::Dunkel(GetWorld());
			if (bD && bNow && (!bDunkel || !bHadDriver) && (Lamps & 3) == 0) { SetLamps(Lamps | 1); bAutoHead = true; }
			if (bD && !bNow && bAutoHead && (Lamps & 3) == 1) { SetLamps(Lamps & ~3); }
			if (!bNow || (Lamps & 3) != 1) { bAutoHead = false; }
			bDunkel = bNow;
		}
		bHadDriver = bD;
		// Blinker: beim Abbiegen von selbst (Lenkung eine Weile eingeschlagen), von Hand mit Q/R; nach dem Abbiegen wieder aus
		const float Kmh = FMath::Abs(Speed) * 0.036f; const int32 Side = Steer > 0.f ? 1 : -1;
		const int32 Man = (Lamps & 16) ? -1 : ((Lamps & 32) ? 1 : 0);
		SteerHold = (bD && Kmh > 4.f && Kmh < 75.f && FMath::Abs(Steer) > 0.45f) ? SteerHold + Dt : 0.f;
		StraightT = FMath::Abs(Steer) < 0.15f ? StraightT + Dt : 0.f;
		if (SteerHold > 0.3f) { if (Man == 0) { AutoBlink = (int8)Side; bBlinkTurned = true; } else if (Man == Side) { bBlinkTurned = true; } }
		if (bBlinkTurned && StraightT > 0.7f) { AutoBlink = 0; bBlinkTurned = false; if (Man != 0) { SetLamps(Lamps & ~48); } }
		if (!bD || Man != 0) { AutoBlink = 0; }
		if (!bD) { bBlinkTurned = false; }
		uint8 B = 0;
		if (bD)
		{
			const int32 Mode = Lamps & 3; const bool bStill = FMath::Abs(Speed) < 30.f;
			if (Mode == 1) { B |= UWCAutoLicht::Abblend; } else if (Mode == 2) { B |= UWCAutoLicht::Fern; }
			if (Lamps & 4) { B |= UWCAutoLicht::Nebel; }
			if (bBrake || (Throttle < -0.05f && Speed > 30.f) || (Throttle > 0.05f && Speed < -30.f) || (bStill && FMath::Abs(Throttle) < 0.05f)) { B |= UWCAutoLicht::Bremse; }
			if (Speed < -30.f || (bStill && Throttle < -0.05f)) { B |= UWCAutoLicht::Rueck; }
		}
		if ((Lamps & 64) || Man < 0 || AutoBlink < 0) { B |= UWCAutoLicht::BlinkL; }
		if ((Lamps & 64) || Man > 0 || AutoBlink > 0) { B |= UWCAutoLicht::BlinkR; }
		NetLicht = B;
	}
	if (Licht) { Licht->Set(NetLicht); }
}

void AWCCar::TickLook(float Dt)
{
	// Raeder, Nicken und Wanken: auf jedem Rechner aus der sichtbaren Bewegung
	const FVector D = GetActorLocation() - LastPos; LastPos = GetActorLocation();
	const float Fw = FVector::DotProduct(D, GetActorForwardVector());
	if (Dt > 0.0001f) { SeenSpeed = FMath::FInterpTo(SeenSpeed, FMath::Abs(Fw) / Dt, Dt, 8.f); }
	// Neigung am Hang: Boden vorn/hinten und links/rechts (auf jedem Rechner, nur wenn er faehrt oder noch schraeg steht)
	if (FMath::Abs(Fw) > 0.02f || FMath::Abs(SlopeP) + FMath::Abs(SlopeR) > 0.05f)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(WCCarSlope), false, this); if (Driver.IsValid()) { Q.AddIgnoredActor(Driver.Get()); }
		const FVector C = GetActorLocation() - FVector(0.f, 0.f, HalfHeight), F = GetActorForwardVector(), R = GetActorRightVector();
		auto Gz = [&](const FVector& P, float& Z) { FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 160.f), P - FVector(0, 0, 400.f), ECC_WorldStatic, Q)) { Z = H.ImpactPoint.Z; return true; } return false; };
		float Zf, Zb, Zl, Zr, TP = 0.f, TR = 0.f;
		if (Gz(C + F * HalfL * 0.75f, Zf) && Gz(C - F * HalfL * 0.75f, Zb)) { TP = FMath::RadiansToDegrees(FMath::Atan2(Zf - Zb, HalfL * 1.5f)); }
		if (Gz(C + R * HalfW * 0.8f, Zr) && Gz(C - R * HalfW * 0.8f, Zl)) { TR = FMath::RadiansToDegrees(FMath::Atan2(Zl - Zr, HalfW * 1.6f)); }
		SlopeP = FMath::FInterpTo(SlopeP, FMath::Clamp(TP, -28.f, 28.f), Dt, 9.f); SlopeR = FMath::FInterpTo(SlopeR, FMath::Clamp(TR, -18.f, 18.f), Dt, 9.f);
		if (Model == 0 || Wheels.Num() == 0)
		{
			const FRotator Rt(SlopeP, 0.f, SlopeR); const FVector Pc(0.f, 0.f, -HalfHeight - Clear);
			Mesh->SetRelativeLocationAndRotation(Pc + Rt.RotateVector(MeshBase - Pc), Rt);
		}
	}
	if (Model == 0 || Wheels.Num() == 0 || (FMath::Abs(Fw) < 0.02f && FMath::Abs(NetSteer) < 0.1f && FMath::Abs(LeanP) + FMath::Abs(LeanR) + FMath::Abs(SlopeP) + FMath::Abs(SlopeR) < 0.02f)) { return; }
	TArray<UStaticMeshComponent*> Wh; for (UStaticMeshComponent* C : Wheels) { Wh.Add(C); }
	WCAutoSpin(Wh, Model, -Fw, WheelA, NetSteer);
	const float Acc = Dt > 0.0001f ? (SeenSpeed - LastSpeed) / Dt : 0.f; LastSpeed = SeenSpeed;
	LeanP = FMath::FInterpTo(LeanP, FMath::Clamp(Acc * 0.0022f, -2.2f, 1.6f), Dt, 5.f);
	LeanR = FMath::FInterpTo(LeanR, FMath::Clamp(-NetSteer * SeenSpeed * 0.00006f, -3.f, 3.f), Dt, 5.f);
	{
		const FRotator Rt(LeanP + SlopeP, 0.f, LeanR + SlopeR); const FVector Pc(0.f, 0.f, -HalfHeight - Clear);
		Mesh->SetRelativeLocationAndRotation(Pc + Rt.RotateVector(MeshBase - Pc), Rt);
	}
	for (UStaticMeshComponent* C : Wh) { if (C) { C->SetRelativeRotation(FRotator(-LeanP, 0.f, -LeanR).Quaternion() * C->GetRelativeRotation().Quaternion()); } }
}
