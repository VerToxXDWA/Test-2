// Willow City auf Greyford: ein umgezogenes Gebaeude (siehe WCOrt.h)

#include "WCOrt.h"
#include "WCOrte.h"
#include "WCGameState.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

FTransform AWCOrt::OrtTransform(int32 InArt) { return WCOrte::Transform(InArt); }

void AWCOrt::Bauen()
{
	// Pflaster unter dem Haus bis an Greyfords Gehweg (Oberkante wie der alte Gehweg, 17 cm)
	auto Platte = [this](float X0, float Y0, float X1, float Y1)
	{
		const FVector A = City(X0, Y0), B = City(X1, Y1);
		Box(FVector((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, 17.f - 20.f), FVector(FMath::Abs(B.X - A.X), FMath::Abs(B.Y - A.Y), 40.f), TEXT("Paving"));
	};
	switch (Art)
	{
	case WCOrte::Wcpd: Platte(-49.f, -44.f, -23.f, -7.4f); BuildWcpd(); break;
	case WCOrte::Cafe: Platte(34.5f, -24.f, 49.5f, -7.4f); BuildCafe(); break;
	case WCOrte::Markt: Platte(-36.f, 57.6f, -20.f, 76.f); BuildMarkt(); break;
	case WCOrte::Motors:
	{
		Platte(-133.f, -45.f, -95.f, -7.4f);
		// Enes' Autohaus (in der alten Karte aus land.txt, Zeile "P SM_Land_P_autohaus")
		if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/WillowCity/Land/SM_Land_P_autohaus.SM_Land_P_autohaus"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UStaticMeshComponent* Mc = NewPart<UStaticMeshComponent>(); Mc->SetStaticMesh(M);
			Mc->SetRelativeLocation(City(-113.97f, -25.45f, 0.f)); Mc->SetRelativeRotation(FRotator(0.f, -175.8f, 0.f));
			Mc->SetCollisionProfileName(TEXT("BlockAll")); Mc->SetCachedMaxDrawDistance(50000.f);
			// Leuchtschrift/Scheiben wie im Land: Material mit Tag-Nacht-Schalter
			for (int32 i = 0; i < Mc->GetNumMaterials(); ++i) { if (UMaterialInterface* Mi = Mc->GetMaterial(i)) { if (Mi->GetName().Contains(TEXT("Land_Flat"))) { Mc->SetMaterial(i, GlowMid(Mi)); } } }
		}
		else { UE_LOG(LogTemp, Error, TEXT("WC_ORT Autohaus-Modell fehlt")); }
		BuildAutohaus();
		break;
	}
	case WCOrte::Arena:
	{
		// Vorplatz wie in der alten Karte, darunter ein Sockel fuer das unebene Gelaende, Rampe zur Strasse
		Box(FVector(3000.f, 2750.f, 15.f - 17.5f), FVector(4800.f, 4300.f, 35.f), TEXT("Paving"));
		Box(FVector(3000.f, 2750.f, -20.f - 150.f), FVector(4800.f, 4300.f, 300.f), TEXT("ConcreteDark"));
		BoxR(FVector(3000.f, 420.f, -6.f), FVector(1400.f, 380.f, 30.f), TEXT("Asphalt"), FRotator(0.f, 0.f, -3.5f));
		Point(FVector(3000.f, 900.f, 560.f), 24.f, 1200.f, 5200.f, false); // Schrift ueber dem Hallentor
		BuildArena();
		break;
	}
	default: break;
	}
}

void AWCOrt::OnConstruction(const FTransform& Transform)
{
	AActor::OnConstruction(Transform);
	TArray<UActorComponent*> Old;
	GetComponents(Old);
	for (UActorComponent* C : Old) { if (C && C->ComponentHasTag(TEXT("WCGen"))) { C->DestroyComponent(); } }
	IsmCache.Reset(); MatCache.Reset(); Drehteller.Reset(); BulbMids.Reset(); GlowMids.Reset();
	PoliceRed.Reset(); PoliceBlue.Reset(); PoliceRedMesh.Reset(); PoliceBlueMesh.Reset();
	if (!CubeMesh || !CylinderMesh || !SphereMesh) { return; }
	Bauen();
}

void AWCOrt::BeginPlay()
{
	// gekochte Spiele bauen beim Start (wie AWCWorld); die Lage kommt immer aus der Tabelle
	SetActorTransform(WCOrte::Transform(Art));
	OnConstruction(GetActorTransform());
	AActor::BeginPlay();
	SetActorTickEnabled(true);

	TArray<UPointLightComponent*> Lights; GetComponents(Lights);
	for (UPointLightComponent* L : Lights)
	{
		if (L->ComponentHasTag(TEXT("WCPoliceRed"))) { PoliceRed.Add(L); }
		if (L->ComponentHasTag(TEXT("WCPoliceBlue"))) { PoliceBlue.Add(L); }
	}
	TArray<UStaticMeshComponent*> Meshes; GetComponents(Meshes);
	for (UStaticMeshComponent* M : Meshes)
	{
		if (M->ComponentHasTag(TEXT("WCPoliceRedMesh"))) { PoliceRedMesh.Add(M); }
		if (M->ComponentHasTag(TEXT("WCPoliceBlueMesh"))) { PoliceBlueMesh.Add(M); }
	}
	// Licht-Budget wie in der alten Stadt; Lage der Lampen in alten Willow-Koordinaten (die Kamera wird zurueckgerechnet)
	Budget.Reset();
	TArray<ULocalLightComponent*> Locals; GetComponents(Locals);
	for (ULocalLightComponent* L : Locals)
	{
		if (L->ComponentHasTag(TEXT("WCPoliceRed")) || L->ComponentHasTag(TEXT("WCPoliceBlue")) || L->ComponentHasTag(TEXT("WCZerst"))) { continue; }
		FWCBudgetLight B; B.L = L; B.Base = L->Intensity; B.Pos = L->GetRelativeLocation(); B.Radius = L->AttenuationRadius;
		for (int32 h = 0; h < 3; ++h) { if (L->ComponentHasTag(FName(*FString::Printf(TEXT("WCIn%d"), h)))) { B.House = h; } }
		const bool bArena = Art == WCOrte::Arena && B.Pos.X > 1100.f && B.Pos.X < 4900.f && B.Pos.Y > 1300.f && B.Pos.Y < 4300.f;
		B.Kind = B.House >= 0 || bArena ? 0 : (L->ComponentHasTag(TEXT("WCRoom")) ? 2 : 1);
		B.Stagger = 0.15f + 0.7f * FMath::Frac(Budget.Num() * 0.618034f);
		Budget.Add(B);
	}
	BeginDay();
	if (HasAuthority())
	{
		SpawnDoors();
		SpawnPickups();
		NumPedestrians = 0; NumPedestriansMobile = 0;   // Passanten setzt die Hauptwelt (Greyfords Gehwege)
		SpawnNpcs();
	}
	UE_LOG(LogTemp, Log, TEXT("WC_ORT %s gebaut bei %s, %d Lampen"), *FString(WCOrte::Platz(Art).Name), *GetActorLocation().ToString(), Budget.Num());
}

void AWCOrt::Tick(float DeltaSeconds)
{
	AActor::Tick(DeltaSeconds);
	// Tageszeit von der Hauptwelt (die zaehlt die Uhr); hier nur Fenster, Schilder und Lampen umschalten
	TagUhr -= DeltaSeconds;
	if (TagUhr <= 0.f)
	{
		TagUhr = 0.25f;
		const AWCWorld* H = WCOrte::Haupt(GetWorld());
		float Hour = H ? H->GetHour() : -1.f;
		if (Hour < 0.f) { if (const AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>()) { Hour = GS->DayHour; } }
		if (Hour >= 0.f) { ShownHour = Hour; ApplyDay(Hour); }
	}
	OrtLichter(DeltaSeconds);
	TickAutohaus();
	PoliceClock = FMath::Fmod(PoliceClock + DeltaSeconds, 1.f);
	const float T = PoliceClock;
	const bool bRed = (T < 0.07f) || (T > 0.14f && T < 0.21f);
	const bool bBlue = (T > 0.5f && T < 0.57f) || (T > 0.64f && T < 0.71f);
	for (UPointLightComponent* L : PoliceRed) { if (L) { L->SetIntensity(bRed ? 35.f : 0.f); } }
	for (UPointLightComponent* L : PoliceBlue) { if (L) { L->SetIntensity(bBlue ? 45.f : 0.f); } }
	for (UStaticMeshComponent* M : PoliceRedMesh) { if (M) { M->SetVisibility(bRed); } }
	for (UStaticMeshComponent* M : PoliceBlueMesh) { if (M) { M->SetVisibility(bBlue); } }
}

// wie AWCWorld::TickLights, nur mit der Kamera in alten Willow-Koordinaten (die Haeuser kennen nur ihre alte Lage)
void AWCOrt::OrtLichter(float Dt)
{
	if (!bPerformanceMode || Budget.Num() == 0) { return; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager) { return; }
	LightClock -= Dt;
	if (LightClock <= 0.f)
	{
		LightClock = 0.12f;
		const FTransform& AT = GetActorTransform();
		const FVector Cam = AT.InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation());
		const FVector View = AT.InverseTransformVectorNoScale(PC->PlayerCameraManager->GetCameraRotation().Vector());
		static const FVector2D Half[3] = { FVector2D(4.4f, 4.2f), FVector2D(11.f, 7.5f), FVector2D(6.f, 4.5f) };
		float Outside[3]; bool bIn[3];
		for (int32 h = 0; h < 3; ++h)
		{
			const FWCHouse& Hs = House(h);
			const FVector2D D(FMath::Max(0.f, FMath::Abs(Cam.X - Hs.O.X) - Half[h].X * 100.f * Hs.S), FMath::Max(0.f, FMath::Abs(Cam.Y - Hs.O.Y) - Half[h].Y * 100.f * Hs.S));
			Outside[h] = D.Size(); bIn[h] = Outside[h] < 1.f && Cam.Z < Hs.O.Z + 1300.f;
		}
		const bool bInside = bIn[0] || bIn[1] || bIn[2];
		const float Lamp = LampF;
		TArray<TPair<float, int32>> Rank;
		for (int32 i = 0; i < Budget.Num(); ++i)
		{
			FWCBudgetLight& B = Budget[i];
			B.bWant = bBudgetOff;
			if (bBudgetOff) { continue; }
			const FVector D = B.Pos - Cam;
			float Dist = D.Size();
			if (Dist > 5000.f + B.Radius) { continue; }
			if (Lamp < B.Stagger && (B.Kind == 1 || (B.Kind == 2 && D.Size2D() > 1400.f) || (B.House >= 0 && !bIn[B.House]))) { continue; }
			if (B.House >= 0)
			{
				if (!bIn[B.House] && (Outside[B.House] > 2600.f || bInside)) { continue; }
				if (bIn[B.House] && FMath::Abs(D.Z + (D.Z > 0.f ? -120.f : 120.f)) > 330.f) { Dist += 900.f; }
			}
			else if (bInside && Dist > 1400.f) { continue; }
			if (FVector::DotProduct(D.GetSafeNormal(), View) < -0.2f && Dist > B.Radius * 1.1f) { continue; }
			Rank.Add(TPair<float, int32>(FMath::Max(0.f, Dist - B.Radius * 0.6f) - (B.bOn ? 150.f : 0.f), i));
		}
		Rank.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
		for (int32 k = 0; k < Rank.Num() && k < MaxLights(); ++k) { Budget[Rank[k].Value].bWant = true; }
	}
	for (FWCBudgetLight& B : Budget)
	{
		if (!B.L) { continue; }
		const float Target = B.bWant ? 1.f : 0.f;
		if (B.F == Target && B.bOn == B.bWant) { continue; }
		B.F = FMath::FInterpConstantTo(B.F, Target, Dt, 3.5f);
		B.bOn = B.F > 0.001f;
		B.L->SetVisibility(B.bOn);
		if (B.bOn) { B.L->SetIntensity(B.Base * B.F); }
	}
}
