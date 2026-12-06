// Willow City: Stadtrand an den vier Ausfahrten (Plan aus Tools/blender/plan_stadt.py -> WCStadtPlan.inl).
// Enes' Wohnhaeuser stehen dicht an dicht, dazwischen Gassen und eine Hintergasse mit zweiter Zeile; Gehwege und Enes' Laternen,
// die nach aussen duenner werden, damit die Stadt nicht abrupt in die Landstrasse uebergeht.

#include "WCWorld.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"

struct FWCRandHaus { const TCHAR* N; float X, Y, Rot; };
struct FWCRandPlatte { float X, Y, Z, L, B, Dir; int32 M; };
struct FWCRandLampe { float X, Y, Yaw; int32 Licht; };
#include "WCStadtPlan.inl"

void AWCWorld::BuildStadtRand()
{
#if PLATFORM_IOS || PLATFORM_ANDROID
	const float Cull = 30000.f;
#else
	const float Cull = 45000.f;
#endif
	// Haeuser: je Art ein gebuendelter Zeichenaufruf mit Kollision
	TMap<FString, UHierarchicalInstancedStaticMeshComponent*> Arten;
	int32 Doors = 0, N = 0;
	for (const FWCRandHaus& H : GRandHaus)
	{
		UHierarchicalInstancedStaticMeshComponent*& C = Arten.FindOrAdd(H.N);
		if (!C)
		{
			const FString P = FString::Printf(TEXT("/Game/WillowCity/CityHouses/SM_Bld_%s.SM_Bld_%s"), H.N, H.N);
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *P, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M) { UE_LOG(LogTemp, Error, TEXT("WC_STADTRAND Modell fehlt: %s"), H.N); continue; }
			C = NewPart<UHierarchicalInstancedStaticMeshComponent>();
			C->SetStaticMesh(M); C->SetCollisionProfileName(TEXT("BlockAll")); C->SetCullDistances(Cull * 0.85f, Cull);
		}
		C->AddInstance(FTransform(FRotator(0.f, -H.Rot, 0.f), City(H.X, H.Y, 0.16f)), false); ++N;
		// Haustuer wie bei Enes' Haeusern in der Stadt (nur vordere Zeile, die hintere liegt an der Gasse und bleibt zu)
		const bool bApt = FString(H.N).StartsWith(TEXT("Apartment"));
		if ((N % 2) == 1)
		{
			const float HX = bApt ? -0.86f : 0.79f, HY = bApt ? -5.88f : -5.38f, W = bApt ? 1.72f : 1.42f, R = FMath::DegreesToRadians(H.Rot);
			USceneComponent* D = NewPart<USceneComponent>(TEXT("WCDoor"));
			D->SetRelativeLocation(City(H.X + HX * FMath::Cos(R) - HY * FMath::Sin(R), H.Y + HX * FMath::Sin(R) + HY * FMath::Cos(R), 0.19f));
			D->SetRelativeRotation(FRotator(0.f, -H.Rot, 0.f));
			D->SetRelativeScale3D(FVector(W, 0.05f, 2.24f));
			D->ComponentTags.Add(TEXT("WCDoorA-95"));
			D->ComponentTags.Add(FName(*FString::Printf(TEXT("WCDoorMCityHouses/SM_Bld_%s_Door"), H.N)));
			D->ComponentTags.Add(TEXT("WCDoorF100"));
			++Doors;
		}
	}
	// Gehwege (Platten) und Gassen (Pflaster)
	for (const FWCRandPlatte& P : GRandPlatte)
	{
		const bool bWeg = P.M == 0;
		Box(City(P.X, P.Y, bWeg ? 0.0f : -0.05f), FVector(P.L * 100.f, P.B * 100.f, bWeg ? 30.f : 24.f), bWeg ? TEXT("Paving") : TEXT("Stone"), -P.Dir, true);
	}
	// Laternen: Enes' Modell; Licht an jeder zweiten in Stadtnaehe (iPhone), aussen ohne
	int32 Li = 0, k = 0;
	for (const FWCRandLampe& L : GRandLampe)
	{
		if (UStaticMeshComponent* M = PlaceMesh(TEXT("/Game/WillowCity/CityHouses/SM_Infra_Lamp1.SM_Infra_Lamp1"), City(L.X, L.Y, 0.f), L.Yaw))
		{
			M->SetCollisionProfileName(TEXT("BlockAll")); M->SetCachedMaxDrawDistance(14000.f);
		}
		if (L.Licht && (k++ % 2) == 0)
		{
			const FVector Head = City(L.X, L.Y, 4.4f) - FRotator(0.f, L.Yaw, 0.f).Vector() * 70.f;
			Point(Head, 42.f, 1300.f, 3000.f, false); ++Li;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("WC_STADTRAND %d Haeuser in %d Arten, %d Tueren, %d Platten, %d Laternen (%d mit Licht)"), N, Arten.Num(), Doors, (int32)UE_ARRAY_COUNT(GRandPlatte), (int32)UE_ARRAY_COUNT(GRandLampe), Li);
}

// ---------- Willow Motors (Gebaeude aus Tools/blender/places.py "autohaus", hier die drehenden Teller und Enes' Autos) ----------
#include "WCAutos.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

static const float GAhX = -113.97f, GAhY = -25.45f, GAhRot = 175.8f;   // wie in land.py
static FVector AhAt(float X, float Y, float Z)
{
	const float R = FMath::DegreesToRadians(GAhRot);
	return AWCWorld::City(GAhX + X * FMath::Cos(R) - Y * FMath::Sin(R), GAhY + X * FMath::Sin(R) + Y * FMath::Cos(R), Z);
}

void AWCWorld::BuildAutohaus()
{
	// drei Teller im Ausstellungsraum: Corvette, BMW M5 CS, Mercedes SL 65; draussen auf dem Hof Charger und Q7
	struct FTeller { float X, Y; int32 Model; };
	static const FTeller Teller[] = { { -8.8f, -1.2f, 15 }, { 0.f, -1.2f, 16 }, { 8.8f, -1.2f, 7 } };
	UStaticMesh* Disc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	for (const FTeller& T : Teller)
	{
		if (!WCAutos().IsValidIndex(T.Model)) { continue; }
		USceneComponent* Turn = NewPart<USceneComponent>(); Turn->SetMobility(EComponentMobility::Movable);
		Turn->SetRelativeLocation(AhAt(T.X, T.Y, 0.13f));
		if (Disc)
		{
			UStaticMeshComponent* D = NewObject<UStaticMeshComponent>(this); D->SetMobility(EComponentMobility::Movable); D->SetupAttachment(Turn); D->SetStaticMesh(Disc);
			D->SetRelativeScale3D(FVector(6.1f, 6.1f, 0.06f)); D->SetRelativeLocation(FVector(0.f, 0.f, 3.f)); D->SetMaterial(0, Mat(TEXT("Metal"))); D->SetCollisionProfileName(TEXT("BlockAll")); D->SetCachedMaxDrawDistance(9000.f); D->RegisterComponent();
		}
		UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(this); Body->SetMobility(EComponentMobility::Movable); Body->SetupAttachment(Turn); Body->SetStaticMesh(WCAutoMesh(T.Model, TEXT("")));
		Body->SetRelativeLocation(FVector(0.f, 0.f, 6.f)); Body->SetCollisionProfileName(TEXT("BlockAll")); Body->SetCachedMaxDrawDistance(12000.f); Body->RegisterComponent();
		TArray<UStaticMeshComponent*> Wh; WCAutoWheels(this, Body, T.Model, Wh);
		Drehteller.Add(Turn);
	}
	struct FHof { float X, Y, Yaw; int32 Model; };
	static const FHof Hof[] = { { -6.5f, -12.6f, 160.f, 1 }, { 6.5f, -12.6f, 20.f, 12 } };
	for (const FHof& H : Hof)
	{
		if (!WCAutos().IsValidIndex(H.Model)) { continue; }
		UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(this); Body->SetupAttachment(GetRootComponent()); Body->SetStaticMesh(WCAutoMesh(H.Model, TEXT("")));
		Body->SetRelativeLocation(AhAt(H.X, H.Y, 0.02f)); Body->SetRelativeRotation(FRotator(0.f, -(GAhRot + H.Yaw), 0.f));
		Body->SetCollisionProfileName(TEXT("BlockAll")); Body->SetCachedMaxDrawDistance(14000.f); Body->RegisterComponent();
		TArray<UStaticMeshComponent*> Wh; WCAutoWheels(this, Body, H.Model, Wh);
	}
	UE_LOG(LogTemp, Log, TEXT("WC_AUTOHAUS Willow Motors: %d Drehteller"), Drehteller.Num());
}

void AWCWorld::TickAutohaus()
{
	if (Drehteller.Num() == 0) { return; }
	// nur drehen, wenn jemand in der Naehe ist (spart auf dem iPhone); Winkel aus der Serverzeit, damit alle dasselbe sehen
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Me || FVector::DistSquared2D(Me->GetActorLocation(), GetActorTransform().TransformPosition(AhAt(0.f, 0.f, 0.f))) > FMath::Square(25000.f)) { return; }
	const AGameStateBase* GS = GetWorld()->GetGameState();
	const double T = GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Drehteller.Num(); ++i) { if (Drehteller[i]) { Drehteller[i]->SetRelativeRotation(FRotator(0.f, (float)FMath::Fmod(T * 9.0 + i * 120.0, 360.0), 0.f)); } }
}

// ---------- Zerstoerung: Stufe 1 nach dem Einsatz in der Halle, 2 wenn die Meldungen kommen, 3 am Ende von Kapitel 1 ----------
#include "WCStory.h"
#include "WCGameState.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"

void AWCWorld::AddZerst(const TArray<FString>& A)
{
	if (A[0] == TEXT("ZL") && A.Num() >= 7)
	{
		UPointLightComponent* L = NewPart<UPointLightComponent>(); L->SetMobility(EComponentMobility::Movable);
		L->SetRelativeLocation(City(FCString::Atof(*A[2]), FCString::Atof(*A[3]), FCString::Atof(*A[4]))); L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(FCString::Atof(*A[5])); L->SetAttenuationRadius(FCString::Atof(*A[6])); L->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f)); L->SetCastShadows(false);
		L->SetVisibility(false); L->ComponentTags.Add(TEXT("WCZerst")); L->bAffectTranslucentLighting = false;
		ZLights.Add(L); ZLightLv.Add(FCString::Atoi(*A[1]));
		return;
	}
	if (A.Num() < 8) { return; }
	const int32 Lv = FCString::Atoi(*A[1]); const FString& K = A[2];
	const float X = FCString::Atof(*A[3]), Y = FCString::Atof(*A[4]), Z = FCString::Atof(*A[5]), Yaw = FCString::Atof(*A[6]), S = FCString::Atof(*A[7]);
	if (K.StartsWith(TEXT("Wrack:")))
	{
		// ausgebranntes Auto aus Enes' Modellen: dunkel, ohne Raeder, manchmal umgekippt (S = Rollwinkel)
		const int32 Model = FCString::Atoi(*K.RightChop(6)); UStaticMesh* M = WCAutoMesh(Model, TEXT(""));
		if (!M || !WCAutos().IsValidIndex(Model)) { return; }
		const FWCAuto& Au = WCAutos()[Model];
		UStaticMeshComponent* C = NewPart<UStaticMeshComponent>(); C->SetStaticMesh(M); C->SetMobility(EComponentMobility::Movable);
		const float Lift = S > 150.f ? Au.H * 100.f : (S > 60.f ? Au.W * 50.f : -8.f);
		C->SetRelativeLocation(City(X, Y, Z) + FVector(0.f, 0.f, Lift)); C->SetRelativeRotation(FRotator(0.f, -Yaw, S));
		for (int32 m = 0; m < C->GetNumMaterials(); ++m) { C->SetMaterial(m, Mat(TEXT("ConcreteDark"))); }
		C->SetCollisionProfileName(TEXT("BlockAll")); C->SetCachedMaxDrawDistance(16000.f); C->SetVisibility(false); C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ZParts.Add(C); ZLevels.Add(Lv);
		return;
	}
	const FString Key = FString::Printf(TEXT("%d:%s"), Lv, *K);
	int32* Idx = ZIndex.Find(Key);
	if (!Idx)
	{
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/WillowCity/Land/SM_Land_K_%s.SM_Land_K_%s"), *K, *K), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M) { UE_LOG(LogTemp, Error, TEXT("WC_ZERST Modell fehlt: %s"), *K); return; }
		UHierarchicalInstancedStaticMeshComponent* H = NewPart<UHierarchicalInstancedStaticMeshComponent>(); H->SetStaticMesh(M); H->SetRelativeLocation(City(0.f, 0.f));
		const bool bSoft = K.StartsWith(TEXT("Feuer")) || K.StartsWith(TEXT("Rauch")) || K == TEXT("Brandfleck") || K == TEXT("Fensterfeuer");
		H->SetCollisionProfileName(bSoft ? TEXT("NoCollision") : TEXT("BlockAll")); H->SetCastShadow(!bSoft);
		const bool bFar = K.StartsWith(TEXT("Rauch")) || K.Contains(TEXT("feuer")) || K.StartsWith(TEXT("Feuer"));   // Brand und Rauch sieht man von weit
		H->SetCullDistances(bFar ? 100000 : 18000, bFar ? 120000 : 22000);
		H->SetVisibility(false); H->SetCollisionEnabled(ECollisionEnabled::NoCollision); H->ComponentTags.Add(bSoft ? FName(TEXT("WCZSoft")) : FName(TEXT("WCZHard")));
		Idx = &ZIndex.Add(Key, ZParts.Num()); ZParts.Add(H); ZLevels.Add(Lv);
	}
	if (UHierarchicalInstancedStaticMeshComponent* H = Cast<UHierarchicalInstancedStaticMeshComponent>(ZParts[*Idx].Get()))
	{
		H->AddInstance(FTransform(FRotator(0.f, -Yaw, 0.f), FVector(X * 100.f, -Y * 100.f, Z * 100.f), FVector(S)), false);
	}
}

void AWCWorld::SetZerstoerung(int32 Level)
{
	if (Level == ZShown) { return; }
	ZShown = Level;
	for (int32 i = 0; i < ZParts.Num(); ++i)
	{
		UPrimitiveComponent* C = ZParts[i]; if (!C) { continue; }
		const bool bOn = ZLevels[i] <= Level && ZLevels[i] > 0;
		C->SetVisibility(bOn);
		C->SetCollisionEnabled(bOn && !C->ComponentHasTag(TEXT("WCZSoft")) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	UE_LOG(LogTemp, Log, TEXT("WC_ZERST Stufe %d (%d Teile, %d Feuerlichter)"), Level, ZParts.Num(), ZLights.Num());
}

static TAutoConsoleVariable<int32> CVarWCZerst(TEXT("wc.Zerstoerung"), -1, TEXT("Willow City Test: Zerstoerungsstufe erzwingen (0-3), -1 = aus der Story bzw. Einstellung."));

void AWCWorld::TickZerst(float Dt)
{
	// Stufe: Test-Wert, sonst Story-Fortschritt, sonst Einstellung des Gastgebers (im Koop fuer alle gleich)
	int32 L = CVarWCZerst.GetValueOnGameThread();
	if (L >= 0 && HasAuthority()) { if (AWCGameState* G = GetWorld()->GetGameState<AWCGameState>()) { G->Zerstoerung = L; } }   // Test: auch fuer Mitspieler
	if (L < 0)
	{
		L = 0;
		AWCStory* Story = nullptr; for (TActorIterator<AWCStory> It(GetWorld()); It; ++It) { Story = *It; break; }
		if (Story && Story->IsActive())
		{
			switch (Story->GetState())
			{
			case EWCStoryState::Arena: case EWCStoryState::WaitMiller: case EWCStoryState::MillerAtDoor: L = 1; break;
			case EWCStoryState::BoxerOut: case EWCStoryState::Radio: case EWCStoryState::Fight: L = 2; break;
			case EWCStoryState::ComingSoon: case EWCStoryState::Done: L = 3; break;
			default: L = 0; break;
			}
		}
		else if (const AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>()) { L = FMath::Clamp(GS->Zerstoerung, 0, 3); }
	}
	SetZerstoerung(L);
	// Feuerlicht: nur die naechsten paar flackern als echtes Licht (iPhone)
	ZClock += Dt; if (ZLights.Num() == 0 || ZShown <= 0) { for (UPointLightComponent* Lg : ZLights) { if (Lg && Lg->IsVisible()) { Lg->SetVisibility(false); } } return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	TArray<TPair<float, int32>> Near;
	for (int32 i = 0; i < ZLights.Num(); ++i) { if (ZLights[i] && ZLightLv[i] <= ZShown) { Near.Add(TPair<float, int32>(FVector::DistSquared(ZLights[i]->GetComponentLocation(), Cam), i)); } }
	Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
	TSet<int32> On; for (int32 k = 0; k < Near.Num() && k < 5 && Near[k].Key < FMath::Square(9000.f); ++k) { On.Add(Near[k].Value); }
	for (int32 i = 0; i < ZLights.Num(); ++i)
	{
		UPointLightComponent* Lg = ZLights[i]; if (!Lg) { continue; }
		const bool bOn = On.Contains(i); if (Lg->IsVisible() != bOn) { Lg->SetVisibility(bOn); }
		if (bOn) { const float F = 0.7f + 0.3f * FMath::Sin(ZClock * 13.f + i * 1.7f) * FMath::Sin(ZClock * 7.3f + i); Lg->SetIntensity(110.f * F); }
	}
}
