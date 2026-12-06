// Willow City: Autolichter (siehe WCAutoLicht.h)

#include "WCAutoLicht.h"
#include "WCWetter.h"
#include "WCGameState.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/Package.h"
#include "HAL/IConsoleManager.h"
#include "StaticMeshResources.h"

static TAutoConsoleVariable<int32> CVarLichtTest(TEXT("wc.LichtTest"), -1, TEXT("Test: alle Autos zeigen diese Leuchten (1 Abblend, 2 Fern, 4 Nebel, 8 Bremse, 16 Rueckfahr, 32/64 Blinker L/R), -1 aus"));

namespace
{
	// Gruppe: Farbe (mit Leuchtkraft)
	enum { GHead, GFern, GTail, GBrake, GRueck, GBlinkL, GBlinkR, GNebel, GNum };
	const FLinearColor GFarbe[GNum] = { { 30.f, 28.f, 24.f }, { 3.2f, 3.1f, 2.7f }, { 5.f, 0.08f, 0.04f }, { 16.f, 0.25f, 0.08f }, { 22.f, 22.f, 22.f }, { 16.f, 4.2f, 0.05f }, { 16.f, 4.2f, 0.05f }, { 24.f, 18.f, 9.f } };

	// Aussehen der echten Lampenformen (M_WC_LampeForm: unlit, deckend, HDR): aus, Abblend, Fern, Standlicht, Ruecklicht, Bremslicht, Blinker, Rueckfahrlicht
	enum { LAus, LAbblend, LFern, LStand, LRueck, LBremse, LBlink, LRueckfahr, LNum };
	// nicht zu hell, sonst macht der Tonemapper aus Rot und Orange Weiss; die Saettigung heller Lichter haelt WCWetter (ColorSaturationHighlights)
	const FLinearColor LFarbe[LNum] = { { 0.f, 0.f, 0.f }, { 1.3f, 1.2f, 0.95f }, { 2.6f, 2.4f, 1.9f }, { 0.35f, 0.32f, 0.25f }, { 0.2f, 0.f, 0.f }, { 0.7f, 0.f, 0.f }, { 0.75f, 0.2f, 0.f }, { 1.2f, 1.2f, 1.2f } };
	const TCHAR* const SlotName[8] = { TEXT("Head"), TEXT("RotL"), TEXT("RotR"), TEXT("BlinkVL"), TEXT("BlinkVR"), TEXT("BlinkHL"), TEXT("BlinkHR"), TEXT("Rueck") };

	UMaterialInterface* LookMat(int32 Lk)
	{
		static TArray<UMaterialInstanceDynamic*> Cache;
		if (Cache.Num() == 0)
		{
			// unlit + masked: die Lampe ersetzt die Farbe darunter (additiv wurde Rot ueber dem Glas rosa, Orange blass)
			UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Autos/M_WC_LampeForm.M_WC_LampeForm"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Base) { return nullptr; }
			for (int32 i = 0; i < LNum; ++i)
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, GetTransientPackage()); D->AddToRoot();
				D->SetVectorParameterValue(TEXT("Farbe"), LFarbe[i]); D->SetScalarParameterValue(TEXT("Sicht"), i == LAus ? 0.f : 1.f); Cache.Add(D);
			}
		}
		return Cache.IsValidIndex(Lk) ? Cache[Lk] : nullptr;
	}

	UMaterialInterface* LampMat(int32 Gr)
	{
		static TArray<UMaterialInstanceDynamic*> Cache;
		if (Cache.Num() == 0)
		{
			UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Wetter/M_WC_Lampe.M_WC_Lampe"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Base) { return nullptr; }
			for (int32 i = 0; i < GNum; ++i)
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, GetTransientPackage()); D->AddToRoot();
				D->SetVectorParameterValue(TEXT("Farbe"), GFarbe[i]); Cache.Add(D);
			}
		}
		return Cache.IsValidIndex(Gr) ? Cache[Gr] : nullptr;
	}
}

UWCAutoLicht* UWCAutoLicht::Ensure(UWCAutoLicht* Old, AActor* Owner, UStaticMeshComponent* BodyMesh, float CullDist)
{
	if (!Owner || !BodyMesh || !BodyMesh->GetStaticMesh()) { return Old; }
	if (Old && Old->Src == BodyMesh->GetStaticMesh()) { return Old; }
	if (Old) { for (UInstancedStaticMeshComponent* I : Old->G) { if (I) { I->DestroyComponent(); } } if (Old->Form) { Old->Form->DestroyComponent(); } Old->DestroyComponent(); }   // auch die Leuchten selbst, sonst bleiben sie beim Modellwechsel in der Luft haengen
	UWCAutoLicht* L = NewObject<UWCAutoLicht>(Owner);
	L->SetupAttachment(BodyMesh); L->SetUsingAbsoluteScale(true); L->RegisterComponent(); L->SetWorldScale3D(FVector::OneVector);
	L->Src = BodyMesh->GetStaticMesh();
	if (!L->BuildForm(BodyMesh, CullDist)) { L->Build(BodyMesh, CullDist); }
	return L;
}

namespace
{
	// gemessene Lage der Leuchten je Modell (Tools/make_autolicht.py)
	struct FLampLage { const TCHAR* Mesh; float P[18]; };
	const FLampLage GLage[] = {
#include "WCAutoLicht.inl"
	};
}

bool UWCAutoLicht::BuildForm(UStaticMeshComponent* M, float CullDist)
{
	// SM_Auto_<Key> -> SM_AutoLampe_<Key> im selben Ordner
	const FString Name = M->GetStaticMesh()->GetName();
	if (!(Name.StartsWith(TEXT("SM_Auto_")) || Name == TEXT("SM_PoliceCar")) || !LookMat(0)) { return false; }
	const FString Key = Name == TEXT("SM_PoliceCar") ? FString(TEXT("Police")) : Name.RightChop(8), LName = TEXT("SM_AutoLampe_") + Key;
	UStaticMesh* LM = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/WillowCity/Autos/%s.%s"), *LName, *LName), nullptr, LOAD_NoWarn | LOAD_Quiet);
	AActor* Owner = GetOwner();
	if (!LM || !Owner) { return false; }
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetupAttachment(M); C->SetStaticMesh(LM); C->SetRelativeTransform(FTransform::Identity);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetVisibility(false); C->SetCanEverAffectNavigation(false);
	C->SetCullDistance(CullDist); C->bAffectDistanceFieldLighting = false; C->SetAffectDynamicIndirectLighting(false); C->bReceivesDecals = false;
	C->RegisterComponent(); Form = C;
	int32 Tri[16] = {};
	if (const FStaticMeshRenderData* RD = LM->GetRenderData())
	{
		if (RD->LODResources.Num() > 0) { for (const FStaticMeshSection& Sec : RD->LODResources[0].Sections) { if (Sec.MaterialIndex >= 0 && Sec.MaterialIndex < 16) { Tri[Sec.MaterialIndex] += Sec.NumTriangles; } } }
	}
	FString Info;
	for (int32 i = 0; i < 8; ++i)
	{
		SlotIdx[i] = LM->GetMaterialIndex(FName(SlotName[i]));
		bHat[i] = SlotIdx[i] >= 0 && SlotIdx[i] < 16 && Tri[SlotIdx[i]] > 2;   // leere Slots haben nur ein winziges Platzhalter-Dreieck
		if (SlotIdx[i] >= 0) { C->SetMaterial(SlotIdx[i], LookMat(LAus)); }
		Info += FString::Printf(TEXT(" %s:%d"), SlotName[i], SlotIdx[i] >= 0 && SlotIdx[i] < 16 ? Tri[SlotIdx[i]] : -1);
	}
	FMemory::Memset(Look, 255, sizeof(Look)); Shown = -1;
	UE_LOG(LogTemp, Log, TEXT("WC_AUTOLICHT %s %s: echte Lampenformen%s"), *Owner->GetName(), *LName, *Info);
	return true;
}

void UWCAutoLicht::SetForm(uint8 Bits, bool bPh)
{
	uint8 L[8];
	const bool bTail = (Bits & (Abblend | Fern | Stand)) != 0, bBrems = (Bits & Bremse) != 0;
	L[0] = (Bits & Fern) ? LFern : (Bits & Abblend) ? LAbblend : (Bits & Stand) ? LStand : LAus;
	for (int32 s = 0; s < 2; ++s)
	{
		const bool bBl = (Bits & (s == 0 ? BlinkL : BlinkR)) != 0;
		// ohne orangen Blinker hinten (amerikanische Wagen): das Rot blinkt
		if (bBl && !bHat[5 + s]) { L[1 + s] = bPh ? LBremse : (bBrems ? LAus : (bTail ? LRueck : LAus)); }
		else { L[1 + s] = bBrems ? LBremse : (bTail ? LRueck : LAus); }
		L[3 + s] = (bBl && bPh) ? LBlink : LAus;
		L[5 + s] = (bBl && bPh) ? LBlink : LAus;
	}
	L[7] = (Bits & Rueck) ? LRueckfahr : LAus;
	bool bAny = false;
	for (int32 i = 0; i < 8; ++i)
	{
		bAny |= L[i] != LAus && bHat[i];
		if (L[i] != Look[i] && SlotIdx[i] >= 0) { Form->SetMaterial(SlotIdx[i], LookMat(L[i])); Look[i] = L[i]; }
	}
	if (Form->IsVisible() != bAny) { Form->SetVisibility(bAny); }
}

void UWCAutoLicht::Build(UStaticMeshComponent* M, float CullDist)
{
	AActor* Owner = GetOwner(); UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Owner || !Sphere || !LampMat(0)) { return; }
	// Punkte im Modell-Raum (X vorn, Y rechts); die Leuchten selbst ohne die Skalierung des Modells
	const FBox B = M->GetStaticMesh()->GetBoundingBox(); const FVector Sc = M->GetComponentScale();
	const float Xf = B.Max.X, Xr = B.Min.X, Z0 = B.Min.Z, H = FMath::Max(40.f, B.Max.Z - B.Min.Z), Hw = FMath::Max(40.f, B.GetExtent().Y);
	const float K = FMath::Clamp(Hw * FMath::Abs(Sc.Y) / 85.f, 0.8f, 1.4f);
	float Pt[18] = { Xf - 3.f, Hw * 0.66f, Z0 + 0.45f * H, Xf - 2.f, Hw * 0.56f, Z0 + 0.15f * H, Xf - 3.f, Hw * 0.86f, Z0 + 0.45f * H,
	                 Xr + 3.f, Hw * 0.70f, Z0 + 0.55f * H, Xr + 3.f, Hw * 0.40f, Z0 + 0.48f * H, Xr + 3.f, Hw * 0.86f, Z0 + 0.55f * H };
	const FString Name = M->GetStaticMesh()->GetName();
	for (const FLampLage& L : GLage) { if (Name == L.Mesh) { FMemory::Memcpy(Pt, L.P, sizeof(Pt)); break; } }
	const FTransform Mt = M->GetComponentTransform(), Me(M->GetComponentQuat(), M->GetComponentLocation());
	auto Add = [&](int32 Gr, int32 Pi, float Sy, const FVector& S)
	{
		while (G.Num() <= Gr) { G.Add(nullptr); }
		if (!G[Gr])
		{
			UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(Owner);
			I->SetupAttachment(this); I->SetStaticMesh(Sphere); I->SetMaterial(0, LampMat(Gr));
			I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->SetCastShadow(false); I->SetVisibility(false);
			I->SetCullDistances(0, (int32)CullDist); I->bAffectDistanceFieldLighting = false; I->SetAffectDynamicIndirectLighting(false);
			I->RegisterComponent(); G[Gr] = I;
		}
		const FVector P(Pt[Pi * 3], Sy * Pt[Pi * 3 + 1], Pt[Pi * 3 + 2]);
		G[Gr]->AddInstance(FTransform(FQuat::Identity, Me.InverseTransformPosition(Mt.TransformPosition(P)), S * K), false);
	};
	for (int32 s = -1; s <= 1; s += 2)
	{
		const float Sy = (float)s;
		Add(GHead, 0, Sy, FVector(0.07f, 0.30f, 0.18f));
		Add(GFern, 0, Sy, FVector(0.09f, 0.42f, 0.27f));
		Add(GNebel, 1, Sy, FVector(0.07f, 0.17f, 0.11f));
		Add(s < 0 ? GBlinkL : GBlinkR, 2, Sy, FVector(0.08f, 0.18f, 0.15f));
		Add(GTail, 3, Sy, FVector(0.07f, 0.26f, 0.14f));
		Add(GBrake, 3, Sy, FVector(0.08f, 0.30f, 0.17f));
		Add(GRueck, 4, Sy, FVector(0.07f, 0.13f, 0.10f));
		Add(s < 0 ? GBlinkL : GBlinkR, 5, Sy, FVector(0.08f, 0.18f, 0.15f));
	}
	Shown = -1;
	if (G.IsValidIndex(GHead) && G[GHead] && G[GHead]->GetInstanceCount() > 0)
	{
		FTransform T0; G[GHead]->GetInstanceTransform(0, T0, true);
		UE_LOG(LogTemp, Log, TEXT("WC_AUTOLICHT %s %s: Scheinwerfer Welt %s Skala %s, Wagen %s, Modell %s, Material %s"), *Owner->GetName(), *Name, *T0.GetLocation().ToString(), *T0.GetScale3D().ToString(), *Owner->GetActorLocation().ToString(), *M->GetComponentLocation().ToString(), *GetNameSafe(G[GHead]->GetMaterial(0)));
	}
}

void UWCAutoLicht::Set(uint8 Bits)
{
	if (CVarLichtTest.GetValueOnGameThread() >= 0) { Bits = (uint8)CVarLichtTest.GetValueOnGameThread(); }
	const bool bPh = BlinkPhase(GetWorld());
	if (Form) { SetForm(Bits, bPh); return; }
	int32 V = 0;
	if (Bits & (Abblend | Fern)) { V |= 1 << GHead; }
	if (Bits & Fern) { V |= 1 << GFern; }
	if (Bits & (Abblend | Fern | Stand)) { V |= 1 << GTail; }
	if (Bits & Bremse) { V |= 1 << GBrake; }
	if (Bits & Rueck) { V |= 1 << GRueck; }
	if ((Bits & BlinkL) && bPh) { V |= 1 << GBlinkL; }
	if ((Bits & BlinkR) && bPh) { V |= 1 << GBlinkR; }
	if (Bits & Nebel) { V |= 1 << GNebel; }
	if (V == Shown) { return; }
	for (int32 i = 0; i < G.Num(); ++i) { if (G[i] && (((V ^ Shown) >> i) & 1 || Shown < 0)) { G[i]->SetVisibility((V >> i) & 1); } }
	Shown = V;
}

bool UWCAutoLicht::Dunkel(const UWorld* World)
{
	const AWCGameState* GS = World ? World->GetGameState<AWCGameState>() : nullptr;
	const float H = GS ? GS->DayHour : 12.f;
	const FWCWetterLage L = AWCWetter::LageIn(World);
	return H < 6.9f || H > 19.3f || L.Nebel > 2.4f || L.Regen > 0.25f;
}

bool UWCAutoLicht::BlinkPhase(const UWorld* World)
{
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	const double T = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	return CVarLichtTest.GetValueOnGameThread() >= 0 || FMath::Frac(T * 1.5) < 0.5;
}
