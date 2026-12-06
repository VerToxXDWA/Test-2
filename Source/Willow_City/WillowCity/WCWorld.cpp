// Willow City: Spielwelt. Masse in Zentimetern, X = Osten (Strasse entlang), Y = Norden, Z = oben.
// Strasse:   Asphalt Y -700..700, Gehwege bis +/-1200 (Oberkante 15 cm).
// Wache:     W.C.P.D. auf der Nordseite, X -2600..-400.
// Halle:     Arena X 1200..4800, Y 1400..4200, Boxring in der Mitte (3000, 2800).

#include "WCWorld.h"
#include "EngineUtils.h"
#include "WCItems.h"
#include "WCLife.h"
#include "WCTraffic.h"
#include "WCLandVerkehr.h"
#include "WCUsbStick.h"
#include "WCDoor.h"
#include "WCWeaponPickup.h"
#include "WCNpc.h"
#include "WCCar.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "WCGameState.h"
#include "Components/SceneComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/TextureCube.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Math/RandomStream.h"
#include "HAL/PlatformTime.h"
#include "Engine/Texture2D.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Modules/ModuleManager.h"
#include <initializer_list>

static const FName WCGenTag(TEXT("WCGen"));
static const float WC_SW = 15.f;    // Oberkante Gehweg / Hof
static const float WC_HF = 16.f;    // Oberkante Hallenboden
static const float WC_RF = 118.f;   // Oberkante Ringboden
static const FVector WC_RC(3000.f, 2800.f, 0.f); // Ringmitte

// ----------------------------------------------------------------------
// Einfarbige Materialien (Farbe, Rauheit, Metall, Leuchtfarbe, Leuchtstaerke)
// ----------------------------------------------------------------------
struct FWCSolid { const TCHAR* Key; FLinearColor Color; float Rough; float Metal; FLinearColor Emissive; float EmissiveStrength; };
static const FWCSolid GSolids[] = {
	{ TEXT("GlassDark"),    FLinearColor(0.015f, 0.018f, 0.022f), 0.06f, 0.6f, FLinearColor::Black, 0.f },
	{ TEXT("WindowLit"),    FLinearColor(0.05f, 0.04f, 0.03f),    0.2f,  0.f,  FLinearColor(1.f, 0.62f, 0.3f), 0.45f },
	{ TEXT("WindowLitCool"),FLinearColor(0.05f, 0.05f, 0.05f),    0.2f,  0.f,  FLinearColor(0.7f, 0.85f, 1.f), 0.3f },
	{ TEXT("WindowTV"),     FLinearColor(0.03f, 0.03f, 0.05f),    0.2f,  0.f,  FLinearColor(0.35f, 0.45f, 1.f), 0.35f },
	{ TEXT("LampHead"),     FLinearColor(0.2f, 0.2f, 0.2f),       0.3f,  0.f,  FLinearColor(1.f, 0.7f, 0.4f), 12.f },
	{ TEXT("RopeRed"),      FLinearColor(0.45f, 0.02f, 0.02f),    0.55f, 0.f,  FLinearColor::Black, 0.f },
	{ TEXT("PadRed"),       FLinearColor(0.5f, 0.03f, 0.03f),     0.4f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("PadBlue"),      FLinearColor(0.02f, 0.06f, 0.4f),     0.4f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("PadWhite"),     FLinearColor(0.7f, 0.7f, 0.68f),      0.45f, 0.f,  FLinearColor::Black, 0.f },
	{ TEXT("RingSkirt"),    FLinearColor(0.02f, 0.03f, 0.08f),    0.85f, 0.f,  FLinearColor::Black, 0.f },
	{ TEXT("Paint"),        FLinearColor(0.75f, 0.75f, 0.72f),    0.7f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("PaintRed"),     FLinearColor(0.5f, 0.04f, 0.03f),     0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("CarBlack"),     FLinearColor(0.01f, 0.01f, 0.012f),   0.18f, 0.3f, FLinearColor::Black, 0.f },
	{ TEXT("CarWhite"),     FLinearColor(0.75f, 0.76f, 0.78f),    0.2f,  0.3f, FLinearColor::Black, 0.f },
	{ TEXT("CarRust"),      FLinearColor(0.22f, 0.12f, 0.08f),    0.6f,  0.2f, FLinearColor::Black, 0.f },
	{ TEXT("Rubber"),       FLinearColor(0.02f, 0.02f, 0.02f),    0.9f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("PoliceRed"),    FLinearColor(0.3f, 0.f, 0.f),         0.2f,  0.f,  FLinearColor(1.f, 0.05f, 0.02f), 2.5f },
	{ TEXT("PoliceBlue"),   FLinearColor(0.f, 0.f, 0.3f),         0.2f,  0.f,  FLinearColor(0.05f, 0.2f, 1.f), 2.5f },
	{ TEXT("ExitGreen"),    FLinearColor(0.f, 0.2f, 0.05f),       0.3f,  0.f,  FLinearColor(0.1f, 1.f, 0.3f), 10.f },
	{ TEXT("PlasticBlack"), FLinearColor(0.03f, 0.03f, 0.03f),    0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("WindowFrame"),  FLinearColor(0.12f, 0.12f, 0.12f),    0.5f,  0.2f, FLinearColor::Black, 0.f },
	{ TEXT("WindowBlind"),  FLinearColor(0.3f, 0.27f, 0.22f),     0.8f,  0.f,  FLinearColor(1.f, 0.75f, 0.45f), 0.18f },
	{ TEXT("ShopInterior"), FLinearColor(0.08f, 0.07f, 0.06f),    0.9f,  0.f,  FLinearColor(1.f, 0.82f, 0.6f), 0.35f },
	{ TEXT("ShopGlass"),    FLinearColor(0.01f, 0.012f, 0.015f),  0.03f, 0.f,  FLinearColor::Black, 0.f },
	{ TEXT("ShopLit"),      FLinearColor(0.04f, 0.04f, 0.04f),    0.1f,  0.f,  FLinearColor(1.f, 0.85f, 0.65f), 1.2f },
	{ TEXT("SignPanel"),    FLinearColor(0.03f, 0.03f, 0.035f),   0.4f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("Grate"),        FLinearColor(0.05f, 0.05f, 0.05f),    0.6f,  0.8f, FLinearColor::Black, 0.f },
	{ TEXT("AwningRed"),    FLinearColor(0.35f, 0.03f, 0.03f),    0.9f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("AwningGreen"),  FLinearColor(0.03f, 0.18f, 0.08f),    0.9f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("AwningBlue"),   FLinearColor(0.03f, 0.06f, 0.22f),    0.9f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("AwningStripe"), FLinearColor(0.4f, 0.38f, 0.33f),     0.9f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("NeonPink"),     FLinearColor(0.2f, 0.f, 0.1f),        0.3f,  0.f,  FLinearColor(1.f, 0.1f, 0.5f), 4.f },
	{ TEXT("NeonCyan"),     FLinearColor(0.f, 0.15f, 0.2f),       0.3f,  0.f,  FLinearColor(0.1f, 0.9f, 1.f), 4.f },
	{ TEXT("CarBlue"),      FLinearColor(0.02f, 0.05f, 0.15f),    0.2f,  0.3f, FLinearColor::Black, 0.f },
	{ TEXT("CarGray"),      FLinearColor(0.2f, 0.2f, 0.21f),      0.25f, 0.4f, FLinearColor::Black, 0.f },
	{ TEXT("CarRed"),       FLinearColor(0.3f, 0.02f, 0.02f),     0.2f,  0.3f, FLinearColor::Black, 0.f },
	{ TEXT("Chrome"),       FLinearColor(0.8f, 0.8f, 0.8f),       0.15f, 1.f,  FLinearColor::Black, 0.f },
	{ TEXT("Headlight"),    FLinearColor(0.8f, 0.8f, 0.8f),       0.1f,  0.f,  FLinearColor(1.f, 0.95f, 0.85f), 0.5f },
	{ TEXT("Taillight"),    FLinearColor(0.3f, 0.f, 0.f),         0.1f,  0.f,  FLinearColor(1.f, 0.f, 0.f), 0.3f },
	{ TEXT("Puddle"),       FLinearColor(0.01f, 0.01f, 0.012f),   0.02f, 0.f,  FLinearColor::Black, 0.f },
	{ TEXT("TrafficRed"),   FLinearColor(0.3f, 0.f, 0.f),         0.2f,  0.f,  FLinearColor(1.f, 0.05f, 0.f), 30.f },
	{ TEXT("TrafficOff"),   FLinearColor(0.02f, 0.02f, 0.02f),    0.2f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("SignGreen"),    FLinearColor(0.02f, 0.15f, 0.06f),    0.4f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("MailYellow"),   FLinearColor(0.6f, 0.4f, 0.02f),      0.4f,  0.2f, FLinearColor::Black, 0.f },
	{ TEXT("TrashBag"),     FLinearColor(0.012f, 0.012f, 0.014f), 0.25f, 0.f,  FLinearColor::Black, 0.f },
	{ TEXT("Paper"),        FLinearColor(0.6f, 0.58f, 0.52f),     0.9f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("Leaf"),         FLinearColor(0.25f, 0.12f, 0.04f),    0.85f, 0.f,  FLinearColor::Black, 0.f },
	{ TEXT("PlasticWhite"), FLinearColor(0.6f, 0.6f, 0.58f),      0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("Brass"),        FLinearColor(0.55f, 0.4f, 0.15f),     0.35f, 1.f,  FLinearColor::Black, 0.f },
	{ TEXT("ClockFace"),    FLinearColor(0.7f, 0.68f, 0.6f),      0.5f,  0.3f, FLinearColor::Black, 0.f },
	{ TEXT("LampGlobe"),    FLinearColor(0.8f, 0.75f, 0.65f),     0.2f,  0.f,  FLinearColor(1.f, 0.72f, 0.42f), 3.f },
	{ TEXT("DoorWood"),     FLinearColor(0.09f, 0.045f, 0.02f),   0.45f, 0.f,  FLinearColor::Black, 0.f },
	{ TEXT("GlassShop"),    FLinearColor(0.02f, 0.025f, 0.03f),   0.05f, 0.f,  FLinearColor(0.6f, 0.75f, 0.85f), 0.15f },
	{ TEXT("Star"),         FLinearColor(0.f, 0.f, 0.f),          1.f,   0.f,  FLinearColor(0.85f, 0.9f, 1.f), 40.f },
	{ TEXT("StarMoon"),     FLinearColor(0.3f, 0.3f, 0.32f),      1.f,   0.f,  FLinearColor(0.9f, 0.92f, 1.f), 12.f },
	{ TEXT("ProdRed"),      FLinearColor(0.5f, 0.05f, 0.04f),     0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("ProdBlue"),     FLinearColor(0.04f, 0.12f, 0.5f),     0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("ProdYellow"),   FLinearColor(0.7f, 0.55f, 0.05f),     0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("ProdGreen"),    FLinearColor(0.06f, 0.35f, 0.1f),     0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("ProdWhite"),    FLinearColor(0.75f, 0.75f, 0.72f),    0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("ProdOrange"),   FLinearColor(0.7f, 0.25f, 0.03f),     0.5f,  0.f,  FLinearColor::Black, 0.f },
	{ TEXT("FridgeGlow"),   FLinearColor(0.05f, 0.06f, 0.08f),    0.1f,  0.f,  FLinearColor(0.7f, 0.85f, 1.f), 3.f },
	{ TEXT("MetalDark"),    FLinearColor(0.08f, 0.08f, 0.085f),   0.45f, 0.9f, FLinearColor::Black, 0.f },
};

// Kachel-Materialien (aus den Willow-Texturen, mit Farbton)
struct FWCTiled { const TCHAR* Key; const TCHAR* Base; FLinearColor Tint; };
static const FWCTiled GTiled[] = {
	{ TEXT("Asphalt"),      TEXT("Asphalt"),  FLinearColor(1.f, 1.f, 1.f) },
	{ TEXT("Concrete"),     TEXT("Concrete"), FLinearColor(1.f, 1.f, 1.f) },
	{ TEXT("ConcreteDark"), TEXT("Concrete"), FLinearColor(0.45f, 0.45f, 0.47f) },
	{ TEXT("Paving"),       TEXT("Paving"),   FLinearColor(1.f, 1.f, 1.f) },
	{ TEXT("Brick"),        TEXT("Brick"),    FLinearColor(1.f, 1.f, 1.f) },
	{ TEXT("BrickDark"),    TEXT("Brick"),    FLinearColor(0.55f, 0.5f, 0.5f) },
	{ TEXT("BrickYellow"),  TEXT("Brick"),    FLinearColor(1.6f, 1.6f, 1.3f) },
	{ TEXT("Plaster"),      TEXT("Plaster"),  FLinearColor(1.f, 1.f, 1.f) },
	{ TEXT("PlasterGray"),  TEXT("Plaster"),  FLinearColor(0.75f, 0.8f, 0.85f) },
	{ TEXT("Wood"),         TEXT("Wood"),     FLinearColor(1.f, 1.f, 1.f) },
	{ TEXT("Canvas"),       TEXT("Canvas"),   FLinearColor(1.f, 1.f, 1.f) },
	{ TEXT("Metal"),        TEXT("Metal"),    FLinearColor(1.f, 1.f, 1.f) },
	{ TEXT("MetalGreen"),   TEXT("Metal"),    FLinearColor(0.12f, 0.28f, 0.16f) },
	{ TEXT("Stone"),        TEXT("Concrete"), FLinearColor(1.3f, 1.22f, 1.05f) },
	{ TEXT("BrickOld"),     TEXT("Brick"),    FLinearColor(0.95f, 0.7f, 0.6f) },
	{ TEXT("BrickRed"),     TEXT("Brick"),    FLinearColor(1.3f, 0.85f, 0.75f) },
	{ TEXT("Crate"),        TEXT("Wood"),     FLinearColor(1.15f, 1.05f, 0.85f) },
};

// Was auf den Sticks gespeichert ist. Zusammen ergeben sie die Spur zur Wahrheit ueber Willow City.
static const TCHAR* GStickFiles[] = {
	TEXT("Datei: KAMERA_HALLE_0214.mp4 - zwei Männer tragen Kühlboxen in die Umkleide."),
	TEXT("Datei: lieferschein_47.pdf - 40 Kühlboxen an das Willow General Hospital."),
	TEXT("Datei: sprachmemo_boxer.m4a - \"Die haben uns vor dem Kampf was gespritzt.\""),
	TEXT("Datei: funkprotokoll_wcpd.txt - Einsatz in der Arena wurde \"von oben\" abgebrochen."),
	TEXT("Datei: stadtplan_markiert.jpg - drei rote Kreuze: Arena, Krankenhaus, Willow Mart."),
	TEXT("Datei: mail_an_c.eml - \"Halle bis Freitag räumen. Keine Zeugen.\""),
	TEXT("Datei: foto_0091.jpg - Mister C. vor dem Hintereingang des Krankenhauses."),
	TEXT("Datei: dienstplan_nacht.xlsx - Officer Miller hatte in der Nacht frei. Angeblich."),
	TEXT("Datei: probe_7_notiz.txt - \"Probe 7 reagiert nicht mehr auf Licht. Nur auf Lärm.\""),
	TEXT("Datei: verschlüsselt.zip - Passwortgeschützt. Hinweis: \"Ringrichter\"."),
};

AWCWorld::AWCWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	// Repliziert, damit Mitspieler die Welt auch bekommen, wenn sie erst zur Laufzeit gebaut wird.
	// Gebaut wird sie auf jeder Maschine selbst (OnConstruction), uebertragen wird nur der Actor.
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UTextureCube> Gray(TEXT("/Engine/EngineResources/GrayLightTextureCube.GrayLightTextureCube"));
	SkyCube = Gray.Object;
	CubeMesh = Cube.Object;
	SphereMesh = Sphere.Object;
	CylinderMesh = Cylinder.Object;
}

FTransform AWCWorld::GetSpawnTransform() const
{
	const FTransform Local(FRotator(0.f, 180.f, 0.f), City(-21.f, -9.f, 0.16f) + FVector(0.f, 0.f, 100.f)); // Gehweg zwischen Wache und Park
	return Local * GetActorTransform();
}

// ======================================================================
// Bau-Helfer
// ======================================================================

template<class T>
T* AWCWorld::NewPart(const FName& Tag)
{
	T* C = NewObject<T>(this, NAME_None, RF_Transactional);
	C->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	C->ComponentTags.Add(WCGenTag);
	if (!Tag.IsNone())
	{
		C->ComponentTags.Add(Tag);
	}
	if (USceneComponent* SC = Cast<USceneComponent>(C))
	{
		SC->SetupAttachment(Root);
	}
	C->RegisterComponent();
	return C;
}

UMaterialInterface* AWCWorld::Mat(FName Key)
{
	if (const TObjectPtr<UMaterialInterface>* Override = MaterialOverrides.Find(Key))
	{
		if (*Override)
		{
			return *Override;
		}
	}
	if (const TObjectPtr<UMaterialInterface>* Cached = MatCache.Find(Key))
	{
		return *Cached;
	}

	UMaterialInterface* Result = nullptr;
	static const TCHAR* Fallback = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	for (const FWCTiled& T : GTiled)
	{
		if (Key == FName(T.Key))
		{
			if (UMaterialInterface* Fab = FabSurface(T.Base, T.Tint))
			{
				Result = Fab;
				break;
			}
			const FString Path = FString::Printf(TEXT("/Game/WillowCity/Materials/MI_WC_%s.MI_WC_%s"), T.Base, T.Base);
			UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Base && T.Tint.Equals(FLinearColor::White))
			{
				Result = Base;
			}
			else
			{
				UMaterialInterface* Parent = Base ? Base : LoadObject<UMaterialInterface>(nullptr, Fallback);
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Parent, this);
				MID->SetVectorParameterValue(TEXT("Tint"), T.Tint);
				MID->SetVectorParameterValue(TEXT("Color"), T.Tint * 0.5f);
				Result = MID;
			}
			break;
		}
	}

	if (!Result)
	{
		for (const FWCSolid& S : GSolids)
		{
			if (Key == FName(S.Key))
			{
				UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Parent)
				{
					Parent = LoadObject<UMaterialInterface>(nullptr, Fallback);
				}
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Parent, this);
				MID->SetVectorParameterValue(TEXT("Color"), S.Color);
				MID->SetScalarParameterValue(TEXT("Roughness"), S.Rough);
				MID->SetScalarParameterValue(TEXT("Metallic"), S.Metal);
				MID->SetVectorParameterValue(TEXT("Emissive"), S.Emissive);
				MID->SetScalarParameterValue(TEXT("EmissiveStrength"), S.EmissiveStrength);
				Result = MID;
				break;
			}
		}
	}

	if (!Result)
	{
		Result = LoadObject<UMaterialInterface>(nullptr, Fallback);
	}
	MatCache.Add(Key, Result);
	return Result;
}

UMaterialInterface* AWCWorld::FabSurface(const FString& Base, const FLinearColor& Tint)
{
	// Sucht fotogescannte Oberflaechen, die ueber Fab / Megascans ins Projekt geholt wurden,
	// und legt ihre Texturen auf das Willow-Weltmaterial (keine verzerrten Kacheln auf grossen Flaechen).
	if (!bUseFabSurfaces)
	{
		return nullptr;
	}
	TArray<FString> Words;
	if (Base == TEXT("Asphalt"))      { Words = { TEXT("asphalt"), TEXT("road") }; }
	else if (Base == TEXT("Brick"))   { Words = { TEXT("brick") }; }
	else if (Base == TEXT("Concrete")){ Words = { TEXT("concrete") }; }
	else if (Base == TEXT("Paving"))  { Words = { TEXT("sidewalk"), TEXT("paving"), TEXT("pavement"), TEXT("tiles") }; }
	else if (Base == TEXT("Plaster")) { Words = { TEXT("plaster"), TEXT("stucco") }; }
	else if (Base == TEXT("Wood"))    { Words = { TEXT("wood_floor"), TEXT("plank"), TEXT("wood") }; }
	else if (Base == TEXT("Canvas"))  { Words = { TEXT("canvas"), TEXT("fabric") }; }
	else if (Base == TEXT("Metal"))   { Words = { TEXT("metal"), TEXT("steel") }; }
	else { return nullptr; }

	IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	FARFilter Filter;
	Filter.PackagePaths.Add(FName(TEXT("/Game/Fab")));
	Filter.PackagePaths.Add(FName(TEXT("/Game/Megascans")));
	Filter.bRecursivePaths = true;
	Filter.ClassPaths.Add(UTexture2D::StaticClass()->GetClassPathName());
	TArray<FAssetData> Assets;
	AR.GetAssets(Filter, Assets);
	if (Assets.Num() == 0)
	{
		return nullptr;
	}

	auto EndsAny = [](const FString& Name, std::initializer_list<const TCHAR*> Suffixes)
	{
		for (const TCHAR* S : Suffixes)
		{
			if (Name.EndsWith(S)) { return true; }
		}
		return false;
	};

	for (const FString& Word : Words)
	{
		FString Folder;
		FSoftObjectPath BC, N, Rough;
		bool bORM = false;
		for (const FAssetData& A : Assets)
		{
			const FString Path = A.PackagePath.ToString();
			const FString Name = A.AssetName.ToString();
			if (!Path.Contains(Word) && !Name.Contains(Word))
			{
				continue;
			}
			if (!Folder.IsEmpty() && Path != Folder)
			{
				continue;
			}
			bool bUsed = true;
			if (EndsAny(Name, { TEXT("_D"), TEXT("_B"), TEXT("_BC"), TEXT("_BaseColor"), TEXT("_Albedo"), TEXT("_Diffuse"), TEXT("_Color") }) && BC.IsNull())
			{
				BC = A.GetSoftObjectPath();
			}
			else if (EndsAny(Name, { TEXT("_N"), TEXT("_Normal"), TEXT("_NormalMap") }) && N.IsNull())
			{
				N = A.GetSoftObjectPath();
			}
			else if (EndsAny(Name, { TEXT("_ORM"), TEXT("_ORDp"), TEXT("_ORD"), TEXT("_ARM"), TEXT("_ORMH") }) && Rough.IsNull())
			{
				Rough = A.GetSoftObjectPath();
				bORM = true;
			}
			else if (EndsAny(Name, { TEXT("_R"), TEXT("_Roughness") }) && Rough.IsNull())
			{
				Rough = A.GetSoftObjectPath();
			}
			else
			{
				bUsed = false;
			}
			if (bUsed && Folder.IsEmpty())
			{
				Folder = Path;
			}
		}
		if (BC.IsNull() || N.IsNull())
		{
			continue;
		}
		const TCHAR* ParentPath = bORM
			? TEXT("/Game/WillowCity/Materials/M_WC_TriplanarORM.M_WC_TriplanarORM")
			: TEXT("/Game/WillowCity/Materials/M_WC_Triplanar.M_WC_Triplanar");
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, ParentPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		UTexture2D* TexBC = Cast<UTexture2D>(BC.TryLoad());
		UTexture2D* TexN = Cast<UTexture2D>(N.TryLoad());
		UTexture2D* TexR = Rough.IsNull() ? nullptr : Cast<UTexture2D>(Rough.TryLoad());
		if (!Parent || !TexBC || !TexN)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Parent, this);
		MID->SetTextureParameterValue(TEXT("BaseColor"), TexBC);
		MID->SetTextureParameterValue(TEXT("Normal"), TexN);
		if (TexR)
		{
			MID->SetTextureParameterValue(TEXT("Roughness"), TexR);
		}
		// Megascans-Oberflaechen sind meist 2 x 2 m gross
		MID->SetScalarParameterValue(TEXT("TileSize"), Base == TEXT("Brick") ? 180.f : 220.f);
		MID->SetVectorParameterValue(TEXT("Tint"), Tint);
		if (Base == TEXT("Metal"))
		{
			MID->SetScalarParameterValue(TEXT("Metallic"), 0.85f);
		}
		UE_LOG(LogTemp, Log, TEXT("Willow City: Fab-Oberflaeche fuer %s gefunden in %s"), *Base, *Folder);
		return MID;
	}
	return nullptr;
}


UInstancedStaticMeshComponent* AWCWorld::Ism(UStaticMesh* Mesh, FName MatKey, bool bCollide, const FVector& Pos, bool bTiny)
{
	// Sparmodus: Bauteile in Zellen (12000 cm) aufteilen, damit weit entfernte Zellen
	// ganz weggelassen werden koennen, und kleine Dinge frueh ausblenden.
	int32 CX = 0, CY = 0;
	if (bPerformanceMode)
	{
		CX = FMath::FloorToInt(Pos.X / 12000.f);
		CY = FMath::FloorToInt(Pos.Y / 12000.f);
	}
	const bool bTinyKey = bPerformanceMode && bTiny && !bCollide;
	const FString Key = FString::Printf(TEXT("%s|%s|%d|%d|%d|%d"), *GetNameSafe(Mesh), *MatKey.ToString(), bCollide ? 1 : 0, CX, CY, bTinyKey ? 1 : 0);
	if (UInstancedStaticMeshComponent** Found = IsmCache.Find(Key))
	{
		return *Found;
	}
	UInstancedStaticMeshComponent* C = NewPart<UInstancedStaticMeshComponent>();
	C->SetStaticMesh(Mesh);
	C->SetMaterial(0, Mat(MatKey));
	if (bCollide)
	{
		C->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
	}
	if (bPerformanceMode)
	{
		const FString M = MatKey.ToString();
		static const TCHAR* NoShadow[] = { TEXT("Window"), TEXT("Glass"), TEXT("Neon"), TEXT("Lamp"), TEXT("Police"), TEXT("Shop"),
			TEXT("Headlight"), TEXT("Taillight"), TEXT("Traffic"), TEXT("Star"), TEXT("Exit"), TEXT("Puddle"), TEXT("Paint"),
			TEXT("Paper"), TEXT("Leaf"), TEXT("Grate") };
		bool bShadow = bCollide;
		for (const TCHAR* N : NoShadow)
		{
			if (M.StartsWith(N)) { bShadow = false; break; }
		}
		C->SetCastShadow(bShadow);
		if (bTinyKey)
		{
			C->SetCullDistances(4000, 5000);
		}
		else if (!bCollide && !M.StartsWith(TEXT("Star")))
		{
			C->SetCullDistances(14000, 16000);
		}
	}
	IsmCache.Add(Key, C);
	return C;
}

void AWCWorld::Box(const FVector& Center, const FVector& Size, FName MatKey, float Yaw, bool bCollide)
{
	Ism(CubeMesh, MatKey, bCollide, Center, Size.GetMax() < 60.f)->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Center, Size / 100.f), false);
}

void AWCWorld::Cyl(const FVector& Center, float Diameter, float Length, FName MatKey, const FRotator& Rot, bool bCollide)
{
	Ism(CylinderMesh, MatKey, bCollide, Center, FMath::Max(Diameter, Length) < 60.f)->AddInstance(FTransform(Rot, Center, FVector(Diameter, Diameter, Length) / 100.f), false);
}






void AWCWorld::Text(const FString& Str, const FVector& Pos, float Yaw, float Size, const FColor& Color)
{
	UTextRenderComponent* T = NewPart<UTextRenderComponent>();
	T->SetRelativeLocation(Pos);
	T->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	T->SetText(FText::FromString(Str));
	T->SetWorldSize(Size);
	T->SetTextRenderColor(Color);
	T->SetHorizontalAlignment(EHTA_Center);
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

UPointLightComponent* AWCWorld::Point(const FVector& Pos, float Candela, float Radius, float Kelvin, bool bShadows)
{
	UPointLightComponent* L = NewPart<UPointLightComponent>();
	L->SetMobility(EComponentMobility::Movable);
	L->SetRelativeLocation(Pos);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candela);
	L->SetAttenuationRadius(Radius);
	L->SetUseTemperature(true);
	L->SetTemperature(Kelvin);
	L->SetCastShadows(bShadows && !bPerformanceMode);
	L->SetSourceRadius(0.f);
	if (CurHouse >= 0) { L->ComponentTags.Add(FName(*FString::Printf(TEXT("WCIn%d"), CurHouse))); }
	if (bPerformanceMode)
	{
		// Lichter in der Ferne ausblenden: spart viel GPU, besonders auf dem iPhone
		L->MaxDrawDistance = 5000.f;
		L->MaxDistanceFadeRange = 1000.f;
		L->bAffectTranslucentLighting = false;
	}
	return L;
}

void AWCWorld::Spot(const FVector& Pos, const FRotator& Rot, float Candela, float Radius, float Kelvin, float Outer, bool bShadows)
{
	USpotLightComponent* L = NewPart<USpotLightComponent>();
	L->SetMobility(EComponentMobility::Movable);
	L->SetRelativeLocation(Pos);
	L->SetRelativeRotation(Rot);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candela);
	L->SetAttenuationRadius(Radius);
	L->SetUseTemperature(true);
	L->SetTemperature(Kelvin);
	L->SetOuterConeAngle(Outer);
	L->SetInnerConeAngle(Outer * 0.45f);
	L->SetCastShadows(bShadows);
	L->SetSourceRadius(0.f);
	if (CurHouse >= 0) { L->ComponentTags.Add(FName(*FString::Printf(TEXT("WCIn%d"), CurHouse))); }
	if (bPerformanceMode)
	{
		L->MaxDrawDistance = 7000.f;
		L->MaxDistanceFadeRange = 1200.f;
		L->bAffectTranslucentLighting = false;
	}
}




void AWCWorld::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Alte Bauteile entfernen (z. B. nach einer Aenderung im Editor)
	TArray<UActorComponent*> Old;
	GetComponents(Old);
	for (UActorComponent* C : Old)
	{
		if (C && C->ComponentHasTag(WCGenTag))
		{
			C->DestroyComponent();
		}
	}
	IsmCache.Reset();
	MatCache.Reset();
	PoliceRed.Reset();
	PoliceBlue.Reset();
	PoliceRedMesh.Reset();
	PoliceBlueMesh.Reset();

	if (!CubeMesh || !CylinderMesh || !SphereMesh)
	{
		return;
	}

	BuildEnvironment();
	BuildNewCity();
	BuildLand();
	BuildStadtRand();
	BuildAutohaus();
	BuildWcpd();
	BuildMarkt();
	BuildCafe();
	BuildArena();
}

void AWCWorld::BuildEnvironment()
{
	// Nacht im Retro-Look: kuehles Mondlicht, schwarzer Himmel mit Sternen,
	// dunkelblauer Nebel verschluckt die ferne Stadt (wie bei alten Konsolen).
	UDirectionalLightComponent* Moon = NewPart<UDirectionalLightComponent>();
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetRelativeRotation(FRotator(-SunElevation, SunAzimuth, 0.f));
	Moon->SetIntensity(0.9f);
	Moon->SetLightColor(FLinearColor(0.55f, 0.65f, 1.f));
	Moon->SetCastShadows(true);
	Moon->SetLightSourceAngle(0.5f);
	Moon->ComponentTags.Add(TEXT("WCSun"));
	Moon->SetForwardShadingPriority(1); // Mondlicht gewinnt im Forward-Renderer (iPhone) gegen das Aufhelllicht
	if (bPerformanceMode)
	{
		Moon->SetDynamicShadowDistanceMovableLight(9000.f);
		Moon->SetDynamicShadowCascades(2);
	}

	// Aufhelllicht von der Gegenseite statt teurem Himmelslicht (keine Schatten)
	UDirectionalLightComponent* Fill = NewPart<UDirectionalLightComponent>();
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetRelativeRotation(FRotator(-25.f, SunAzimuth + 180.f, 0.f));
	Fill->SetIntensity(0.25f);
	Fill->SetLightColor(FLinearColor(0.35f, 0.4f, 0.6f));
	Fill->SetCastShadows(false);
	Fill->ComponentTags.Add(TEXT("WCFill"));
	Fill->SetAffectTranslucentLighting(false);

	if (!bPerformanceMode)
	{
		USkyLightComponent* SkyLight = NewPart<USkyLightComponent>();
		SkyLight->SetMobility(EComponentMobility::Movable);
		SkyLight->bRealTimeCapture = true;
		SkyLight->SetIntensity(0.4f);
		SkyLight->RecaptureSky();
	}

	if (bVolumetricClouds && !bPerformanceMode)
	{
		UVolumetricCloudComponent* Clouds = NewPart<UVolumetricCloudComponent>();
		if (UMaterialInterface* CloudMat = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Clouds->SetMaterial(CloudMat);
		}
	}

	// Sterne: kleine leuchtende Kugeln weit oben (ein einziger Zeichenaufruf)
	FRandomStream SR(9001);
	UInstancedStaticMeshComponent* Stars = Ism(SphereMesh, TEXT("Star"), false);
	Stars->SetCastShadow(false);
	for (int32 i = 0; i < NumStars; ++i)
	{
		const float Yaw = SR.FRandRange(0.f, 2.f * PI);
		const float Elev = FMath::Asin(SR.FRandRange(0.2f, 1.f));
		const float Dist = 180000.f;
		const FVector P(FMath::Cos(Elev) * FMath::Cos(Yaw) * Dist, FMath::Cos(Elev) * FMath::Sin(Yaw) * Dist, FMath::Sin(Elev) * Dist);
		const float S = SR.FRandRange(2.f, 5.5f);
		Stars->AddInstance(FTransform(FRotator::ZeroRotator, P, FVector(S)), false);
	}
	// Mond
	BuildSky();

	UExponentialHeightFogComponent* Fog = NewPart<UExponentialHeightFogComponent>();
	Fog->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
	Fog->SetFogDensity(FogDensity);
	Fog->SetFogHeightFalloff(0.25f);
	Fog->SetStartDistance(600.f);
	Fog->SetFogInscatteringColor(FLinearColor(0.025f, 0.035f, 0.07f));
	Fog->SetFogMaxOpacity(1.f);
	Fog->SetVolumetricFog(bVolumetricFog && !bPerformanceMode);

	// Retro-Bild: schlichte Belichtung, etwas entsaettigt, keine Koernung/Farbsaeume/Bewegungsunschaerfe
	UPostProcessComponent* PP = NewPart<UPostProcessComponent>();
	PP->bUnbound = true;
	FPostProcessSettings& S = PP->Settings;
	S.bOverride_AutoExposureMethod = true;        S.AutoExposureMethod = AEM_Basic;
	S.bOverride_AutoExposureMinBrightness = true; S.AutoExposureMinBrightness = -0.8f;
	S.bOverride_AutoExposureMaxBrightness = true; S.AutoExposureMaxBrightness = 0.4f;
	S.bOverride_AutoExposureBias = true;          S.AutoExposureBias = -0.3f;
	S.bOverride_AutoExposureSpeedUp = true;       S.AutoExposureSpeedUp = 2.f;
	S.bOverride_AutoExposureSpeedDown = true;     S.AutoExposureSpeedDown = 1.f;
	S.bOverride_BloomIntensity = true;            S.BloomIntensity = 0.12f;
	S.bOverride_VignetteIntensity = true;         S.VignetteIntensity = 0.5f;
	S.bOverride_FilmGrainIntensity = true;        S.FilmGrainIntensity = 0.f;
	S.bOverride_SceneFringeIntensity = true;      S.SceneFringeIntensity = 0.f;
	S.bOverride_MotionBlurAmount = true;          S.MotionBlurAmount = 0.f;
	S.bOverride_AmbientOcclusionIntensity = true; S.AmbientOcclusionIntensity = bPerformanceMode ? 0.f : 0.4f;
	S.bOverride_ColorSaturation = true;           S.ColorSaturation = FVector4(0.85f, 0.85f, 0.9f, 0.8f);
	S.bOverride_ColorContrast = true;             S.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.1f);
	S.bOverride_ColorGainShadows = true;          S.ColorGainShadows = FVector4(0.9f, 0.97f, 1.12f, 1.f); // kuehle Schatten
	S.bOverride_ColorGainHighlights = true;       S.ColorGainHighlights = FVector4(1.08f, 1.f, 0.88f, 1.f); // warme Lichter
}




// Strassenraster: Querstrassen (entlang Y) und Laengsstrassen (entlang X). Willow Ave ist Y = 0.
static const float GCrossX[] = { -32000.f, -24000.f, -16000.f, -8000.f, 8000.f, 16000.f, 24000.f, 32000.f };
static const float GLongY[] = { -27000.f, -18000.f, -9000.f, 0.f, 9000.f, 18000.f, 27000.f };
static const float WC_Road = 350.f;   // halbe Fahrbahnbreite (0.5x duenner)
static const float WC_FrontOff = 950.f; // Hausfront ab Strassenmitte

static bool NearCross(float X, float Margin)
{
	for (float C : GCrossX) { if (FMath::Abs(X - C) < Margin) { return true; } }
	return false;
}
static bool NearLong(float Y, float Margin)
{
	for (float C : GLongY) { if (FMath::Abs(Y - C) < Margin) { return true; } }
	return false;
}

void AWCWorld::BuildLamp(const FVector& Base, bool bAlongY, float ArmDir, bool bLight, bool bShadow)
{
	// Mast, Arm zur Strasse, Leuchtkopf. bAlongY: Arm zeigt in Y-Richtung (Laengsstrasse)
	const FVector Arm = bAlongY ? FVector(0.f, ArmDir, 0.f) : FVector(ArmDir, 0.f, 0.f);
	Cyl(Base + FVector(0, 0, 375.f), 16.f, 750.f, TEXT("MetalDark"));
	Box(Base + Arm * 100.f + FVector(0, 0, 730.f), bAlongY ? FVector(12, 200, 10) : FVector(200, 12, 10), TEXT("MetalDark"), 0.f, false);
	Box(Base + Arm * 195.f + FVector(0, 0, 723.f), bAlongY ? FVector(34, 64, 12) : FVector(64, 34, 12), bLight ? FName(TEXT("LampHead")) : FName(TEXT("PlasticBlack")), 0.f, false);
	if (bLight)
	{
		Spot(Base + Arm * 195.f + FVector(0, 0, 713.f), FRotator(-90.f, 0.f, 0.f), 320.f, 2400.f, 2900.f, 68.f, bShadow);
	}
}

void AWCWorld::BuildStreet()
{
	const float MinX = GCrossX[0] - 1500.f, MaxX = GCrossX[UE_ARRAY_COUNT(GCrossX) - 1] + 1500.f;
	const float MinY = GLongY[0] - 1500.f, MaxY = GLongY[UE_ARRAY_COUNT(GLongY) - 1] + 1500.f;

	// Asphalt unter der ganzen Stadt, weites Land (12x groesser) drumherum
	Box(FVector((MinX + MaxX) * 0.5f, (MinY + MaxY) * 0.5f, -10.f), FVector(MaxX - MinX, MaxY - MinY, 20.f), TEXT("Asphalt"));
	Box(FVector(0, 0, -80), FVector(1200000, 1200000, 40), TEXT("ConcreteDark"));

	// Gehweg-Inseln mit Bordsteinen: eine pro Block
	TArray<float> Xs = { MinX + 800.f };
	for (float C : GCrossX) { Xs.Add(C); }
	Xs.Add(MaxX - 800.f);
	TArray<float> Ys = { MinY + 800.f };
	for (float C : GLongY) { Ys.Add(C); }
	Ys.Add(MaxY - 800.f);
	for (int32 i = 0; i + 1 < Xs.Num(); ++i)
	{
		for (int32 j = 0; j + 1 < Ys.Num(); ++j)
		{
			const bool bOuter = i == 0 || j == 0 || i + 2 == Xs.Num() || j + 2 == Ys.Num();
			if (bOuter)
			{
				continue; // ausserhalb der Stadt: nur Asphalt / Land
			}
			const float X0 = Xs[i] + WC_Road, X1 = Xs[i + 1] - WC_Road;
			const float Y0 = Ys[j] + WC_Road, Y1 = Ys[j + 1] - WC_Road;
			const FVector C((X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f, WC_SW - 17.5f);
			Box(C, FVector(X1 - X0, Y1 - Y0, 35.f), TEXT("Paving"));
			Box(FVector(C.X, Y0 + 12.f, 7.5f), FVector(X1 - X0, 24, 17), TEXT("Concrete"), 0.f, false);
			Box(FVector(C.X, Y1 - 12.f, 7.5f), FVector(X1 - X0, 24, 17), TEXT("Concrete"), 0.f, false);
			Box(FVector(X0 + 12.f, C.Y, 7.5f), FVector(24, Y1 - Y0, 17), TEXT("Concrete"), 0.f, false);
			Box(FVector(X1 - 12.f, C.Y, 7.5f), FVector(24, Y1 - Y0, 17), TEXT("Concrete"), 0.f, false);
		}
	}

	// Markierungen der Laengsstrassen (Mittellinie gestrichelt, Randlinien), Laternen
	for (float Y : GLongY)
	{
		for (float X = MinX + 300.f; X < MaxX - 300.f; X += 600.f)
		{
			if (NearCross(X, 550.f)) { continue; }
			Box(FVector(X, Y, 0.3f), FVector(300, 12, 0.6f), TEXT("Paint"), 0.f, false);
			Box(FVector(X, Y + 315.f, 0.3f), FVector(600, 10, 0.6f), TEXT("Paint"), 0.f, false);
			Box(FVector(X, Y - 315.f, 0.3f), FVector(600, 10, 0.6f), TEXT("Paint"), 0.f, false);
		}
		int32 k = 0;
		for (float X = MinX + 1000.f; X < MaxX - 1000.f; X += 2000.f, ++k)
		{
			if (NearCross(X, 950.f)) { continue; }
			const float Side = (k % 2 == 0) ? 1.f : -1.f;
			const bool bNear = IsNear(X, Y);
			const bool bShadow = Y == 0.f && FMath::Abs(X) < 2600.f && Side > 0.f;
			BuildLamp(FVector(X, Y + Side * 580.f, WC_SW), true, -Side, bNear, bShadow);
		}
	}
	// Querstrassen
	for (float X : GCrossX)
	{
		for (float Y = MinY + 300.f; Y < MaxY - 300.f; Y += 600.f)
		{
			if (NearLong(Y, 550.f)) { continue; }
			Box(FVector(X, Y, 0.3f), FVector(12, 300, 0.6f), TEXT("Paint"), 0.f, false);
			Box(FVector(X + 315.f, Y, 0.3f), FVector(10, 600, 0.6f), TEXT("Paint"), 0.f, false);
			Box(FVector(X - 315.f, Y, 0.3f), FVector(10, 600, 0.6f), TEXT("Paint"), 0.f, false);
		}
		int32 k = 0;
		for (float Y = MinY + 1000.f; Y < MaxY - 1000.f; Y += 2000.f, ++k)
		{
			if (NearLong(Y, 950.f)) { continue; }
			const float Side = (k % 2 == 0) ? 1.f : -1.f;
			BuildLamp(FVector(X + Side * 580.f, Y, WC_SW), false, -Side, IsNear(X, Y), false);
		}
	}

	// Zebrastreifen an allen Kreuzungen
	for (float X : GCrossX)
	{
		for (float Y : GLongY)
		{
			for (float S : { -1.f, 1.f })
			{
				for (float D = -600.f; D <= 600.f; D += 100.f)
				{
					Box(FVector(X + S * 1000.f, Y + D, 0.35f), FVector(320, 50, 0.7f), TEXT("Paint"), 0.f, false);
					Box(FVector(X + D, Y + S * 1000.f, 0.35f), FVector(50, 320, 0.7f), TEXT("Paint"), 0.f, false);
				}
			}
		}
	}
	// Zebrastreifen vor der Wache
	for (float Y = -600.f; Y <= 600.f; Y += 100.f)
	{
		Box(FVector(-1500, Y, 0.35f), FVector(320, 50, 0.7f), TEXT("Paint"), 0.f, false);
	}
}

void AWCWorld::BuildArena()
{
	const float X0 = 1200.f, X1 = 4800.f, Y0 = 1400.f, Y1 = 4200.f, H = 900.f, T = 40.f;

	// Waende mit Tor (600 x 400) zur Strasse
	Box(FVector((X0 + 2700.f) * 0.5f, Y0 + T * 0.5f, WC_SW + H * 0.5f), FVector(2700.f - X0, T, H), TEXT("Brick"));
	Box(FVector((3300.f + X1) * 0.5f, Y0 + T * 0.5f, WC_SW + H * 0.5f), FVector(X1 - 3300.f, T, H), TEXT("Brick"));
	Box(FVector(3000, Y0 + T * 0.5f, WC_SW + 400.f + (H - 400.f) * 0.5f), FVector(600, T, H - 400.f), TEXT("Brick"));
	Box(FVector((X0 + X1) * 0.5f, Y1 - T * 0.5f, WC_SW + H * 0.5f), FVector(X1 - X0, T, H), TEXT("Brick"));
	Box(FVector(X0 + T * 0.5f, (Y0 + Y1) * 0.5f, WC_SW + H * 0.5f), FVector(T, Y1 - Y0, H), TEXT("Brick"));
	Box(FVector(X1 - T * 0.5f, (Y0 + Y1) * 0.5f, WC_SW + H * 0.5f), FVector(T, Y1 - Y0, H), TEXT("Brick"));
	Box(FVector((X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f, WC_SW + H + 20.f), FVector(X1 - X0, Y1 - Y0, 40), TEXT("ConcreteDark"));
	Box(FVector((X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f, WC_HF - 0.5f), FVector(X1 - X0 - 2 * T, Y1 - Y0 - 2 * T, 1), TEXT("Wood"));

	// Schild und Licht ueber dem Tor
	Text(TEXT("ARENA"), FVector(3000, Y0 - 6.f, WC_SW + 520.f), -90.f, 110.f, FColor(255, 70, 50));
	Spot(FVector(3000, Y0 - 70.f, WC_SW + 470.f), FRotator(-80.f, -90.f, 0.f), 220.f, 1200.f, 3200.f, 55.f, true);
	Box(FVector(3000, Y0 + T + 4.f, WC_SW + 440.f), FVector(70, 6, 24), TEXT("ExitGreen"), 0.f, false);

	// Boxring
	Box(FVector(WC_RC.X, WC_RC.Y, WC_HF + (WC_RF - 2.f - WC_HF) * 0.5f), FVector(810, 810, WC_RF - 2.f - WC_HF), TEXT("RingSkirt"));
	Box(FVector(WC_RC.X, WC_RC.Y, WC_RF - 1.f), FVector(810, 810, 2), TEXT("Canvas"));
	const float P = 305.f;
	for (int32 i = 0; i < 4; ++i)
	{
		const float SX = (i == 0 || i == 3) ? -1.f : 1.f;
		const float SY = (i < 2) ? -1.f : 1.f;
		const FVector Corner(WC_RC.X + SX * P, WC_RC.Y + SY * P, 0.f);
		Cyl(FVector(Corner.X, Corner.Y, WC_RF + 75.f), 16.f, 150.f, TEXT("Metal"));
		const FName Pad = i == 0 ? FName(TEXT("PadRed")) : (i == 2 ? FName(TEXT("PadBlue")) : FName(TEXT("PadWhite")));
		Box(FVector(Corner.X - SX * 12.f, Corner.Y - SY * 12.f, WC_RF + 72.f), FVector(22, 22, 128), Pad, SX * SY > 0 ? 45.f : -45.f, false);
	}
	for (float Z : { WC_RF + 40.f, WC_RF + 80.f, WC_RF + 120.f })
	{
		Cyl(FVector(WC_RC.X, WC_RC.Y - P, Z), 5.f, 2 * P, TEXT("RopeRed"), FRotator(90.f, 0.f, 0.f), false);
		Cyl(FVector(WC_RC.X, WC_RC.Y + P, Z), 5.f, 2 * P, TEXT("RopeRed"), FRotator(90.f, 0.f, 0.f), false);
		Cyl(FVector(WC_RC.X - P, WC_RC.Y, Z), 5.f, 2 * P, TEXT("RopeRed"), FRotator(90.f, 90.f, 0.f), false);
		Cyl(FVector(WC_RC.X + P, WC_RC.Y, Z), 5.f, 2 * P, TEXT("RopeRed"), FRotator(90.f, 90.f, 0.f), false);
	}
	// Unsichtbare Seil-Kollision: halten einen im Ring, man kann aber drueberklettern
	for (int32 i = 0; i < 4; ++i)
	{
		UBoxComponent* B = NewPart<UBoxComponent>(TEXT("WCRingRopes"));
		const bool bAlongX = i < 2;
		const float Sign = (i % 2 == 0) ? -1.f : 1.f;
		B->SetRelativeLocation(bAlongX ? FVector(WC_RC.X, WC_RC.Y + Sign * P, WC_RF + 65.f) : FVector(WC_RC.X + Sign * P, WC_RC.Y, WC_RF + 65.f));
		B->SetBoxExtent(bAlongX ? FVector(P + 5.f, 5.f, 65.f) : FVector(5.f, P + 5.f, 65.f));
		B->SetCollisionProfileName(TEXT("BlockAll"));
		B->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		B->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); // Blick auf USB-Sticks im Ring nicht blockieren
		B->SetHiddenInGame(true);
	}
	// Umkleide (hinten rechts in der Halle): Waende, Tuer, Boxer drin, zwei Security davor
	{
		const float UX0 = 4300.f, UX1 = X1 - T, UY0 = 3600.f, UY1 = Y1 - T;
		Box(FVector(UX0 + 10.f, (UY0 + UY1) * 0.5f, WC_HF + 200.f), FVector(20, UY1 - UY0, 400), TEXT("BrickDark"));
		Box(FVector((UX0 + 4420.f) * 0.5f, UY0 + 10.f, WC_HF + 200.f), FVector(4420.f - UX0, 20, 400), TEXT("BrickDark"));
		Box(FVector((4540.f + UX1) * 0.5f, UY0 + 10.f, WC_HF + 200.f), FVector(UX1 - 4540.f, 20, 400), TEXT("BrickDark"));
		Box(FVector(4480.f, UY0 + 10.f, WC_HF + 218.f + 91.f), FVector(120, 20, 182), TEXT("BrickDark"));
		Box(FVector((UX0 + UX1) * 0.5f, (UY0 + UY1) * 0.5f, WC_HF + 400.f), FVector(UX1 - UX0, UY1 - UY0, 20), TEXT("ConcreteDark"));
		AddDoor(FVector(4430.f, UY0 + 10.f, WC_HF), 0.f, FVector(100.f, 5.f, 210.f), 3, 95.f);
		Box(FVector(4480.f, UY0 - 2.f, WC_HF + 245.f), FVector(120, 4, 24), TEXT("SignPanel"), 0.f, false);
		Text(TEXT("UMKLEIDE"), FVector(4480.f, UY0 - 5.f, WC_HF + 245.f), -90.f, 13.f, FColor(220, 220, 225));
		for (int32 k = 0; k < 4; ++k) { Box(FVector(UX1 - 30.f, UY0 + 80.f + k * 110.f, WC_HF + 100.f), FVector(50, 100, 200), TEXT("MetalGreen")); } // Spinde
		Point(FVector((UX0 + UX1) * 0.5f, (UY0 + UY1) * 0.5f, WC_HF + 340.f), 15.f, 600.f, 3000.f, false);
		AddNpc(FVector(4500.f, 3880.f, WC_HF + 96.f), -90.f, FVector::ZeroVector, false, TEXT("BOXER"));
		AddNpc(FVector(4330.f, 3420.f, WC_HF + 96.f), 60.f, FVector::ZeroVector, false, TEXT("SECURITY1"));
		AddNpc(FVector(4640.f, 3440.f, WC_HF + 96.f), 120.f, FVector::ZeroVector, false, TEXT("SECURITY2"));
	}

	// Grosser roter Knopf am Ring: startet den Zombie-Modus
	// (vorerst abgeschaltet - Wellen-Code bleibt im Projekt, Schalter WC_ZOMBIE_MODE)
#if WC_ZOMBIE_MODE
	Box(FVector(WC_RC.X - 470.f, WC_RC.Y - 470.f, WC_HF + 50.f), FVector(40, 40, 100), TEXT("MetalDark"));
	AddPickup(TEXT("ZombieStart"), FVector(WC_RC.X - 470.f, WC_RC.Y - 470.f, WC_HF + 112.f), FRotator::ZeroRotator);
	Text(TEXT("ZOMBIE-MODUS"), FVector(WC_RC.X - 470.f, WC_RC.Y - 492.f, WC_HF + 150.f), -90.f, 12.f, FColor(255, 60, 40));
#endif
	// Treppe zum Ring
	for (int32 k = 1; k <= 3; ++k)
	{
		const float Top = WC_HF + 34.f * k;
		Box(FVector(WC_RC.X, WC_RC.Y - 405.f - 40.f * (4 - k) + 20.f, (WC_HF + Top) * 0.5f), FVector(140, 40, Top - WC_HF), TEXT("MetalDark"));
	}

	// Tribuenen links und rechts
	for (int32 i = 0; i < 4; ++i)
	{
		const float Top = WC_HF + 45.f * (i + 1);
		const float W = 800.f - 200.f * i;
		Box(FVector(1340.f + W * 0.5f, 2800.f, (WC_HF + Top) * 0.5f), FVector(W, 1600, Top - WC_HF), TEXT("ConcreteDark"));
		Box(FVector(4660.f - W * 0.5f, 2800.f, (WC_HF + Top) * 0.5f), FVector(W, 1600, Top - WC_HF), TEXT("ConcreteDark"));
		// Sitzkanten aus Holz
		Box(FVector(1340.f + W - 15.f, 2800.f, Top + 2.f), FVector(30, 1600, 4), TEXT("Wood"), 0.f, false);
		Box(FVector(4660.f - W + 15.f, 2800.f, Top + 2.f), FVector(30, 1600, 4), TEXT("Wood"), 0.f, false);
	}

	// Kampfrichtertisch mit Stuehlen
	Box(FVector(2300, 2150, WC_HF + 74.f), FVector(180, 70, 4), TEXT("Wood"));
	for (float DX : { -80.f, 80.f })
	{
		for (float DY : { -28.f, 28.f })
		{
			Box(FVector(2300 + DX, 2150 + DY, WC_HF + 36.f), FVector(5, 5, 72), TEXT("MetalDark"), 0.f, false);
		}
	}
	for (float DX : { -45.f, 45.f })
	{
		Box(FVector(2300 + DX, 2085, WC_HF + 45.f), FVector(42, 42, 4), TEXT("PlasticBlack"));
		Box(FVector(2300 + DX, 2064, WC_HF + 72.f), FVector(42, 4, 50), TEXT("PlasticBlack"));
		Box(FVector(2300 + DX, 2085, WC_HF + 22.f), FVector(36, 36, 44), TEXT("MetalDark"), 0.f, false);
	}

	for (float Bx : { -60.f, 0.f, 55.f }) { AddPickup(TEXT("Bandage"), FVector(2300.f + Bx, 2150.f + (Bx > 10.f ? 14.f : -8.f), WC_HF + 76.f + 8.f), FRotator(0.f, Bx, 0.f)); } // Verbaende auf dem Kampfrichtertisch
	// Kisten in der Ecke, Muelleimer
	Box(FVector(4600, 1580, WC_HF + 50.f), FVector(100, 100, 100), TEXT("Crate"), 8.f);
	Box(FVector(4480, 1560, WC_HF + 40.f), FVector(80, 80, 80), TEXT("Crate"), -5.f);
	Cyl(FVector(1400, 1550, WC_HF + 45.f), 50.f, 90.f, TEXT("PlasticBlack"));

	// Licht: Traverse ueber dem Ring mit vier Scheinwerfern, schwaches Hallenlicht
	const float TrussZ = WC_SW + 780.f;
	Box(FVector(WC_RC.X, WC_RC.Y - 330.f, TrussZ), FVector(700, 30, 30), TEXT("MetalDark"), 0.f, false);
	Box(FVector(WC_RC.X, WC_RC.Y + 330.f, TrussZ), FVector(700, 30, 30), TEXT("MetalDark"), 0.f, false);
	Box(FVector(WC_RC.X - 330.f, WC_RC.Y, TrussZ), FVector(30, 700, 30), TEXT("MetalDark"), 0.f, false);
	Box(FVector(WC_RC.X + 330.f, WC_RC.Y, TrussZ), FVector(30, 700, 30), TEXT("MetalDark"), 0.f, false);
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector Pos(WC_RC.X + ((i & 1) ? 300.f : -300.f), WC_RC.Y + ((i & 2) ? 300.f : -300.f), TrussZ - 25.f);
		const FRotator Rot = (FVector(WC_RC.X, WC_RC.Y, WC_RF) - Pos).Rotation();
		Box(Pos + FVector(0, 0, 8), FVector(30, 30, 30), TEXT("LampHead"), 0.f, false);
		Spot(Pos, Rot, 900.f, 2200.f, 5200.f, 32.f, true);
	}
	for (const FVector& Pos : { FVector(2000, 2100, WC_SW + 820.f), FVector(4000, 2100, WC_SW + 820.f), FVector(2000, 3600, WC_SW + 820.f), FVector(4000, 3600, WC_SW + 820.f) })
	{
		Point(Pos, 60.f, 2400.f, 3800.f, false);
	}
}

void AWCWorld::GetHideSpots(TArray<FTransform>& Out)
{
	auto Add = [&Out](float X, float Y, float Z, float Yaw) { Out.Add(FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, Z + 0.5f))); };
	// Halle
	Add(1290, 2600, WC_HF, 30);         // hinter der linken Tribuene
	Add(4710, 3000, WC_HF, 110);        // hinter der rechten Tribuene
	Add(1400, 3400, WC_HF + 180.f, 75); // oberste Reihe links
	Add(2585, 3200, WC_HF, 0);          // am Fuss des Rings, Ecke
	Add(WC_RC.X + 280.f, WC_RC.Y + 285.f, WC_RF, 200); // im Ring in der blauen Ecke
	Add(2330, 2160, WC_HF + 76.f, 15);  // auf dem Kampfrichtertisch
	Add(2280, 2170, WC_HF, 260);        // unter dem Kampfrichtertisch
	Add(4710, 1560, WC_HF, 90);         // hinter den Kisten
	Add(2640, 1470, WC_HF, 170);        // hinter dem Tor, innen
	// In Enes' Stadt (Blender-Meter)
	auto C = [&Out](float X, float Y, float Z, float Yaw) { Out.Add(FTransform(FRotator(0.f, Yaw, 0.f), City(X, Y, Z) + FVector(0.f, 0.f, 0.5f))); };
	C(16.f, -19.9f, 0.2f, 20);        // hinter einer Parkbank
	C(24.f, -20.5f, 0.64f, 80);       // auf einer Parkbank
	C(20.f, -27.05f, 0.62f, 140);     // auf dem Brunnenrand
	C(12.9f, -12.1f, 0.2f, 300);      // hinter einem Parkbaum
	C(27.1f, -35.9f, 0.2f, 60);       // hinter dem Parkbaum hinten rechts
	C(-30.6f, 14.1f, 0.62f, 10);      // Rathaus, hinter einer Saeule
	C(-28.f, 31.f, 0.17f, 200);       // hinter dem Rathaus
	C(24.5f, 11.8f, 0.17f, 45);       // Krankenhaus, am Vordach
	C(39.f, 30.6f, 0.17f, 270);       // hinter dem Krankenhaus
	C(63.6f, -21.5f, 0.16f, 90);      // Tankstelle, hinter der Zapfsaeule
	C(84.5f, -24.f, 0.17f, 180);      // hinter der Tankstelle
	C(37.f, 73.f, 0.17f, 15);         // hinter der Schule
	C(84.f, 24.f, 0.17f, 120);        // hinter der Bank
	C(-16.f, -38.6f, 0.17f, 250);     // neben der Feuerwehr
	C(-83.5f, -22.f, 0.17f, 30);      // hinter dem Stadthaus West
	C(-83.f, 24.f, 0.17f, 310);       // hinter dem Wohnblock West
	C(-28.f, -72.5f, 0.17f, 70);      // hinter dem Stadthaus Sued
	C(28.f, -73.f, 0.17f, 160);       // hinter dem Wohnblock Sued
	C(7.2f, -7.4f, 0.17f, 0);         // an der Ampel
	C(46.5f, -10.6f, 0.17f, 220);     // hinter dem Alleebaum
}

void AWCWorld::BeginPlay()
{
	// Gekochte Spiele (iPhone, fertige Mac-App) fuehren OnConstruction nicht aus und speichern die
	// erzeugten Bauteile nicht mit: dann wird die Stadt hier beim Start gebaut.
	{
		int32 Generated = 0;
		TArray<UActorComponent*> Comps;
		GetComponents(Comps);
		for (UActorComponent* C : Comps) { if (C && C->ComponentHasTag(WCGenTag)) { ++Generated; } }
		if (Generated < 50)
		{
			OnConstruction(GetActorTransform());
			UE_LOG(LogTemp, Log, TEXT("WC_WORLD beim Start gebaut (%d Bauteile vorher)"), Generated);
		}
	}
	Super::BeginPlay();

	// Blaulicht-Lampen wiederfinden (im Editor-Spiel werden Listen nicht kopiert)
	PoliceRed.Reset();
	PoliceBlue.Reset();
	TArray<UPointLightComponent*> Lights;
	GetComponents(Lights);
	for (UPointLightComponent* L : Lights)
	{
		if (L->ComponentHasTag(TEXT("WCPoliceRed"))) { PoliceRed.Add(L); }
		if (L->ComponentHasTag(TEXT("WCPoliceBlue"))) { PoliceBlue.Add(L); }
	}
	PoliceRedMesh.Reset();
	PoliceBlueMesh.Reset();
	TArray<UStaticMeshComponent*> Meshes;
	GetComponents(Meshes);
	for (UStaticMeshComponent* M : Meshes)
	{
		if (M->ComponentHasTag(TEXT("WCPoliceRedMesh"))) { PoliceRedMesh.Add(M); }
		if (M->ComponentHasTag(TEXT("WCPoliceBlueMesh"))) { PoliceBlueMesh.Add(M); }
	}

	Budget.Reset();
	TArray<ULocalLightComponent*> Locals;
	GetComponents(Locals);
	for (ULocalLightComponent* L : Locals)
	{
		if (L->ComponentHasTag(TEXT("WCPoliceRed")) || L->ComponentHasTag(TEXT("WCPoliceBlue")) || L->ComponentHasTag(TEXT("WCZerst"))) { continue; }
		FWCBudgetLight B; B.L = L; B.Base = L->Intensity; B.Pos = L->GetComponentLocation(); B.Radius = L->AttenuationRadius;
		for (int32 h = 0; h < 3; ++h) { if (L->ComponentHasTag(FName(*FString::Printf(TEXT("WCIn%d"), h)))) { B.House = h; } }
		// Arena immer, Laternen nur nachts, Zimmer der neuen Haeuser tagsueber nur wenn jemand drin ist
		const bool bArena = B.Pos.X > 1100.f && B.Pos.X < 4900.f && B.Pos.Y > 1300.f && B.Pos.Y < 4300.f;
		B.Kind = B.House >= 0 || bArena ? 0 : (L->ComponentHasTag(TEXT("WCRoom")) ? 2 : 1);
		B.Stagger = 0.15f + 0.7f * FMath::Frac(Budget.Num() * 0.618034f);
		Budget.Add(B);
	}
	BeginDay();
	UE_LOG(LogTemp, Log, TEXT("WC_LICHT %d Lampen, Budget %d"), Budget.Num(), MaxLights());

	if (HasAuthority())
	{
		SpawnSticks();
		SpawnDoors();
		SpawnPickups();
		SpawnNpcs();
		GetWorld()->SpawnActor<AWCTraffic>(AWCTraffic::StaticClass(), FTransform::Identity);
		GetWorld()->SpawnActor<AWCLandVerkehr>(AWCLandVerkehr::StaticClass(), FTransform::Identity);
		SpawnCars();
	}
}

// Enes' Autos stehen fahrbar am Strassenrand (Stellen aus seiner Stadtdatei), zwei Streifenwagen vor der Wache
void AWCWorld::SpawnCars()
{
	struct FPark { int32 M; float X, Y, Yaw; };
	static const FPark Park[] = { { 0, -30, -5, 0 }, { 0, -40, -5, 0 }, { 14, -14, -5, 0 }, { 13, 16, -5, 0 }, { 11, 36, -5, 0 }, { 15, -22, 5, 180 }, { 12, 14, 5, 180 }, { 16, 40, 5, 180 }, { 2, 5, -22, -90 }, { 17, 5, 22, -90 }, { 5, -5, 30, 90 }, { 3, -5, -20, 90 },
		{ 18, -22, 53, 180 }, { 1, 24, 53, 180 }, { 6, 61, 16, -90 }, { 7, 61, -16, -90 }, { 8, -61, 18, 90 }, { 10, -18, -53, 0 }, { 4, 40, -53, 0 }, { 9, -61, -20, 90 }, { 19, 38, 53, 180 }, { 20, -33, -53, 0 }, { 21, 32, 43, 0 } };
	int32 N = 0;
	for (const FPark& K : Park)
	{
		const FTransform T(FRotator(0.f, K.Yaw, 0.f), GetActorTransform().TransformPosition(City(K.X, K.Y) + FVector(0.f, 0.f, 90.f)));
		AWCCar* C = GetWorld()->SpawnActorDeferred<AWCCar>(AWCCar::StaticClass(), T, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!C) { continue; }
		C->Model = (uint8)K.M; C->FinishSpawning(T); C->Settle(); ++N;
	}
	UE_LOG(LogTemp, Log, TEXT("WC_AUTO %d fahrbare Wagen"), N);
}

void AWCWorld::SpawnSticks()
{
	TArray<FTransform> Spots;
	GetHideSpots(Spots);
	// Dazu alle Verstecke aus der grossen Stadt (Gassen, Durchgaenge, Kisten, Laden)
	TArray<USceneComponent*> Comps;
	GetComponents(Comps);
	for (USceneComponent* C : Comps)
	{
		if (C && C->ComponentHasTag(TEXT("WCHide")))
		{
			Spots.Add(C->GetRelativeTransform());
		}
	}

	// Jede Runde andere Verstecke
	FRandomStream R((int32)(FPlatformTime::Cycles() & 0x7fffffff));
	for (int32 i = Spots.Num() - 1; i > 0; --i)
	{
		Spots.Swap(i, R.RandRange(0, i));
	}
	TArray<int32> Files;
	for (int32 i = 0; i < (int32)UE_ARRAY_COUNT(GStickFiles); ++i) { Files.Add(i); }
	for (int32 i = Files.Num() - 1; i > 0; --i) { Files.Swap(i, R.RandRange(0, i)); }

	const int32 Count = FMath::Clamp(NumSticks, 0, Spots.Num());
	for (int32 i = 0; i < Count; ++i)
	{
		const FTransform T = Spots[i] * GetActorTransform();
		AWCUsbStick* Stick = GetWorld()->SpawnActorDeferred<AWCUsbStick>(AWCUsbStick::StaticClass(), T, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Stick)
		{
			Stick->FileText = GStickFiles[Files[i % Files.Num()]];
			Stick->ColorIndex = R.RandRange(0, 3);
			Stick->FinishSpawning(T);
		}
	}
	if (AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>())
	{
		GS->SticksTotal += Count;
	}
	UE_LOG(LogTemp, Log, TEXT("Willow City: %d USB-Sticks versteckt (aus %d Verstecken)"), Count, Spots.Num());
}

int32 AWCWorld::MaxLights() const
{
#if PLATFORM_IOS || PLATFORM_ANDROID
	return LightBudgetMobile;
#else
	return LightBudget;
#endif
}

// Licht-Budget: nur die Lampen brennen, die am Standort der Kamera zaehlen (naechste zuerst, richtiges Haus, richtiges Stockwerk). Weich geblendet.
void AWCWorld::TickLights(float Dt)
{
	if (!bPerformanceMode || Budget.Num() == 0) { return; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager) { return; }
	LightClock -= Dt;
	if (LightClock <= 0.f)
	{
		LightClock = 0.12f;
		const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
		const FVector View = PC->PlayerCameraManager->GetCameraRotation().Vector();
		static const FVector2D Half[3] = { FVector2D(4.4f, 4.2f), FVector2D(11.f, 7.5f), FVector2D(6.f, 4.5f) };
		float Outside[3]; bool bIn[3];
		for (int32 h = 0; h < 3; ++h)
		{
			const FWCHouse& H = House(h);
			const FVector2D D(FMath::Max(0.f, FMath::Abs(Cam.X - H.O.X) - Half[h].X * 100.f * H.S), FMath::Max(0.f, FMath::Abs(Cam.Y - H.O.Y) - Half[h].Y * 100.f * H.S));
			Outside[h] = D.Size(); bIn[h] = Outside[h] < 1.f && Cam.Z < H.O.Z + 1300.f;
		}
		const bool bInside = bIn[0] || bIn[1] || bIn[2];
		TArray<TPair<float, int32>> Rank;
		for (int32 i = 0; i < Budget.Num(); ++i)
		{
			FWCBudgetLight& B = Budget[i];
			B.bWant = bBudgetOff;
			if (bBudgetOff) { continue; }
			const FVector D = B.Pos - Cam;
			float Dist = D.Size();
			if (Dist > 5000.f + B.Radius) { continue; }
			if (LampF < B.Stagger && (B.Kind == 1 || (B.Kind == 2 && D.Size2D() > 1400.f) || (B.House >= 0 && !bIn[B.House]))) { continue; }
			if (B.House >= 0)
			{
				// Innenlicht: von aussen nur aus der Naehe (beleuchtete Fenster), drinnen nur das eigene Haus
				if (!bIn[B.House] && (Outside[B.House] > 2600.f || bInside)) { continue; }
				if (bIn[B.House] && FMath::Abs(D.Z + (D.Z > 0.f ? -120.f : 120.f)) > 330.f) { Dist += 900.f; } // anderes Stockwerk zaehlt weniger
			}
			else if (bInside && Dist > 1400.f) { continue; }
			// hinter der Kamera und ausserhalb der Reichweite: kostet nur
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

void AWCWorld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TickDay(DeltaSeconds);
	TickLights(DeltaSeconds);
	TickAutohaus();
	TickZerst(DeltaSeconds);
	if (HasAuthority()) { TickNpcDoors(DeltaSeconds); }

	// Blaulicht: zweimal rot, zweimal blau
	PoliceClock = FMath::Fmod(PoliceClock + DeltaSeconds, 1.f);
	const float T = PoliceClock;
	const bool bRed = (T < 0.07f) || (T > 0.14f && T < 0.21f);
	const bool bBlue = (T > 0.5f && T < 0.57f) || (T > 0.64f && T < 0.71f);
	for (UPointLightComponent* L : PoliceRed) { if (L) { L->SetIntensity(bRed ? 35.f : 0.f); } }
	for (UPointLightComponent* L : PoliceBlue) { if (L) { L->SetIntensity(bBlue ? 45.f : 0.f); } }
	for (UStaticMeshComponent* M : PoliceRedMesh) { if (M) { M->SetVisibility(bRed); } }
	for (UStaticMeshComponent* M : PoliceBlueMesh) { if (M) { M->SetVisibility(bBlue); } }
}

void AWCWorld::BoxR(const FVector& Center, const FVector& Size, FName MatKey, const FRotator& Rot, bool bCollide)
{
	Ism(CubeMesh, MatKey, bCollide)->AddInstance(FTransform(Rot, Center, Size / 100.f), false);
}







UStaticMeshComponent* AWCWorld::PlaceMesh(const TCHAR* Path, const FVector& Pos, float Yaw, float Scale)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!M)
	{
		return nullptr;
	}
	UStaticMeshComponent* C = NewPart<UStaticMeshComponent>();
	C->SetStaticMesh(M);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(true);
	C->SetRelativeScale3D(FVector(Scale));
	C->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	C->SetRelativeLocation(Pos);
	C->SetCachedMaxDrawDistance(6000.f);
	return C;
}

void AWCWorld::ColBox(const FVector& Center, const FVector& Extent, float Yaw)
{
	UBoxComponent* Col = NewPart<UBoxComponent>();
	Col->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	Col->SetRelativeLocation(Center);
	Col->SetBoxExtent(Extent);
	Col->SetCollisionProfileName(TEXT("BlockAll"));
	Col->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Col->SetHiddenInGame(true);
}

void AWCWorld::AddNpc(const FVector& Pos, float Yaw, const FVector& Patrol, bool bSit, FName TalkId)
{
	USceneComponent* N = NewPart<USceneComponent>(TEXT("WCNpc"));
	if (!TalkId.IsNone()) { N->ComponentTags.Add(FName(*(FString(TEXT("WCTalk_")) + TalkId.ToString()))); }
	if (bSit) { N->ComponentTags.Add(TEXT("WCNpcSit")); }
	N->SetRelativeLocation(Pos);
	N->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	if (!Patrol.IsZero())
	{
		N->ComponentTags.Add(FName(*FString::Printf(TEXT("WCNpcP_%d_%d_%d"), FMath::RoundToInt(Patrol.X), FMath::RoundToInt(Patrol.Y), FMath::RoundToInt(Patrol.Z))));
	}
}

void AWCWorld::SpawnNpcs()
{
	TArray<USceneComponent*> Comps;
	GetComponents(Comps);
	int32 Index = 0;
	for (USceneComponent* C : Comps)
	{
		if (!C || !C->ComponentHasTag(TEXT("WCNpc")))
		{
			continue;
		}
		FVector Patrol = FVector::ZeroVector;
		for (const FName& Tag : C->ComponentTags)
		{
			FString T = Tag.ToString();
			if (T.StartsWith(TEXT("WCNpcP_")))
			{
				TArray<FString> P; T.Mid(7).ParseIntoArray(P, TEXT("_"));
				if (P.Num() == 3) { Patrol = FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])); }
			}
		}
		const FTransform Rel = C->GetRelativeTransform();
		const FTransform W = FTransform(Rel.GetRotation(), Rel.GetLocation()) * GetActorTransform();
		AWCNpc* N = GetWorld()->SpawnActorDeferred<AWCNpc>(AWCNpc::StaticClass(), W, this, nullptr, C->ComponentHasTag(TEXT("WCNpcSit")) ? ESpawnActorCollisionHandlingMethod::AlwaysSpawn : ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (N)
		{
			N->Variant = (Index++ % 3 == 1) ? 1 : 0;
			N->bSitting = C->ComponentHasTag(TEXT("WCNpcSit"));
			for (const FName& Tag : C->ComponentTags)
			{
				const FString TS = Tag.ToString();
				if (TS.StartsWith(TEXT("WCTalk_"))) { N->TalkId = FName(*TS.Mid(7)); }
			}
			if (N->TalkId == FName(TEXT("KOLLEGIN"))) { N->Variant = 1; }
			// Wer in der Wache ist, lebt sein eigenes Leben. Mit Story bleiben Chef und Miller auf ihrem Platz.
			const FWCHouse& HW = House(1); const FVector RL = C->GetRelativeLocation();
			const bool bStation = FMath::Abs(RL.X - HW.O.X) < 1250.f && FMath::Abs(RL.Y - HW.O.Y) < 880.f;
			const bool bStoryRole = WC_STORY_MODE && (N->TalkId == FName(TEXT("CHEF")) || N->TalkId == FName(TEXT("MILLER")));
			if (bStation && !bStoryRole) { N->Life = 1; }
			N->PatrolTarget = Patrol.IsZero() ? FVector::ZeroVector : GetActorTransform().TransformPosition(Patrol);
			// Sitzende nicht aus Enes' Stuehlen herausschieben (die Stuehle haben Kollision)
			if (N->bSitting) { N->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
			N->FinishSpawning(W);
			if (N->bSitting) { N->SetActorLocationAndRotation(W.GetLocation(), W.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics); }
		}
	}
	// Passanten auf den Gehwegen (Anzahl je Geraet)
#if PLATFORM_IOS || PLATFORM_ANDROID
	const int32 Walkers = NumPedestriansMobile;
#else
	const int32 Walkers = NumPedestrians;
#endif
	const FWCLife& G = FWCLife::Get();
	for (int32 k = 0; k < Walkers; ++k)
	{
		const FTransform W(FRotator(0.f, FMath::FRandRange(-180.f, 180.f), 0.f), G.Nodes[G.RandomNode(WCA_Street)].P + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-30.f, 30.f), 97.f));
		if (AWCNpc* N = GetWorld()->SpawnActorDeferred<AWCNpc>(AWCNpc::StaticClass(), W, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			N->Variant = k % 2; N->Life = 2; N->FinishSpawning(W);
		}
	}
}

// Server: Tueren gehen vor laufenden Figuren auf und hinter ihnen wieder zu (nur, was eine Figur geoeffnet hat)
void AWCWorld::TickNpcDoors(float Dt)
{
	DoorClock -= Dt;
	if (DoorClock > 0.f) { return; }
	DoorClock = 0.2f;
	TArray<FVector> Walk;
	for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It) { if (It->IsWalkingLife()) { Walk.Add(It->GetActorLocation() + It->GetActorForwardVector() * 60.f); } }
	for (TActorIterator<AWCDoor> It(GetWorld()); It; ++It)
	{
		if (It->MeshPath.IsEmpty()) { continue; }
		const FVector M = It->GetActorLocation() + FVector(0.f, 0.f, 97.f);
		bool bNear = false;
		for (const FVector& P : Walk) { if (FMath::Abs(P.Z - M.Z) < 150.f && FVector::Dist2D(P, M) < 230.f) { bNear = true; break; } }
		const TWeakObjectPtr<AWCDoor> Key(*It);
		if (bNear)
		{
			if (!It->IsOpen()) { It->Toggle(); NpcDoors.Add(Key, 0.f); }
			else if (float* T = NpcDoors.Find(Key)) { *T = 0.f; }
		}
		else if (float* T = NpcDoors.Find(Key))
		{
			*T += 0.2f;
			bool bPlayer = false;
			for (FConstPlayerControllerIterator P = GetWorld()->GetPlayerControllerIterator(); P; ++P) { const APawn* Pw = P->Get() ? P->Get()->GetPawn() : nullptr; if (Pw && FVector::Dist(Pw->GetActorLocation(), M) < 260.f) { bPlayer = true; } }
			if (!It->IsOpen()) { NpcDoors.Remove(Key); }
			else if (*T > 2.f && !bPlayer) { It->Toggle(); NpcDoors.Remove(Key); }
		}
	}
}

void AWCWorld::AddHide(const FVector& Pos, float Yaw)
{
	if (!IsNear(Pos.X, Pos.Y))
	{
		return;
	}
	USceneComponent* H = NewPart<USceneComponent>(TEXT("WCHide"));
	H->SetRelativeLocation(Pos + FVector(0.f, 0.f, 0.5f));
	H->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
}

void AWCWorld::AddDoubleFrame(const FVector& Center, float Yaw, float W, float H, FName FrameMat)
{
	const FRotator R(0.f, Yaw, 0.f);
	Box(Center + R.RotateVector(FVector(-W * 0.5f - 4.f, 0.f, H * 0.5f + 4.f)), FVector(8.f, 36.f, H + 8.f), FrameMat, Yaw, false);
	Box(Center + R.RotateVector(FVector(W * 0.5f + 4.f, 0.f, H * 0.5f + 4.f)), FVector(8.f, 36.f, H + 8.f), FrameMat, Yaw, false);
	Box(Center + R.RotateVector(FVector(0.f, 0.f, H + 4.f)), FVector(W + 16.f, 36.f, 8.f), FrameMat, Yaw, false);
	Box(Center + R.RotateVector(FVector(0.f, 0.f, 0.8f)), FVector(W, 36.f, 1.6f), TEXT("MetalDark"), Yaw, false);
}

void AWCWorld::AddPickup(FName Id, const FVector& Pos, const FRotator& Rot)
{
	USceneComponent* P = NewPart<USceneComponent>(TEXT("WCPickupM4"));
	P->ComponentTags.Add(FName(*(FString(TEXT("WCItem_")) + Id.ToString())));
	P->SetRelativeLocation(Pos);
	P->SetRelativeRotation(Rot);
	if (GetWorld() && !GetWorld()->IsGameWorld())
	{
		Box(Pos, FVector(85.f, 6.f, 18.f), TEXT("PlasticBlack"), Rot.Yaw, false); // Vorschau im Editor
	}
}

void AWCWorld::SpawnPickups()
{
	TArray<USceneComponent*> Comps;
	GetComponents(Comps);
	for (USceneComponent* C : Comps)
	{
		if (C && C->ComponentHasTag(TEXT("WCPickupM4")))
		{
			const FTransform Rel = C->GetRelativeTransform();
			const FTransform World = FTransform(Rel.GetRotation(), Rel.GetLocation()) * GetActorTransform();
			FName Id = TEXT("M4");
			for (const FName& Tag : C->ComponentTags)
			{
				const FString T = Tag.ToString();
				if (T.StartsWith(TEXT("WCItem_"))) { Id = FName(*T.Mid(7)); }
			}
			AWCWeaponPickup* P = GetWorld()->SpawnActorDeferred<AWCWeaponPickup>(AWCWeaponPickup::StaticClass(), World, this);
			if (P)
			{
				P->ItemId = Id;
				P->FinishSpawning(World);
			}
		}
	}
}

void AWCWorld::AddDoor(const FVector& Hinge, float Yaw, const FVector& Size, int32 Style, float OpenAngle, bool bFrame, bool bLid)
{
	// Zarge (fester Rahmen) um die Oeffnung
	const FRotator R(0.f, Yaw, 0.f);
	const FName FrameMat = Style == 1 ? FName(TEXT("MetalDark")) : FName(TEXT("DoorWood"));
	const float W = Size.X, H = Size.Z;
	if (bFrame)
	{
	Box(Hinge + R.RotateVector(FVector(-4.f, 0.f, H * 0.5f + 4.f)), FVector(8.f, 36.f, H + 8.f), FrameMat, Yaw, false);
	Box(Hinge + R.RotateVector(FVector(W + 4.f, 0.f, H * 0.5f + 4.f)), FVector(8.f, 36.f, H + 8.f), FrameMat, Yaw, false);
	Box(Hinge + R.RotateVector(FVector(W * 0.5f, 0.f, H + 4.f)), FVector(W + 16.f, 36.f, 8.f), FrameMat, Yaw, false);
	Box(Hinge + R.RotateVector(FVector(W * 0.5f, 0.f, 0.8f)), FVector(W, 36.f, 1.6f), TEXT("MetalDark"), Yaw, false); // Schwelle
	}

	// Im Editor (ohne Spiel) eine Vorschau des Tuerblatts zeigen; im Spiel kommt die echte, bewegliche Tuer
	if (GetWorld() && !GetWorld()->IsGameWorld())
	{
		Box(Hinge + R.RotateVector(FVector(W * 0.5f, 0.f, H * 0.5f)), FVector(W, Size.Y, H), Style == 1 ? FName(TEXT("GlassDark")) : (Style == 2 ? FName(TEXT("MetalGreen")) : FName(TEXT("DoorWood"))), Yaw, false);
	}

	USceneComponent* D = NewPart<USceneComponent>(TEXT("WCDoor"));
	D->SetRelativeLocation(Hinge);
	D->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	D->SetRelativeScale3D(Size / 100.f);
	D->ComponentTags.Add(FName(*FString::Printf(TEXT("WCDoorS%d"), Style)));
	D->ComponentTags.Add(FName(*FString::Printf(TEXT("WCDoorA%d"), FMath::RoundToInt(OpenAngle))));
	if (bLid) { D->ComponentTags.Add(TEXT("WCDoorLid")); }
}

void AWCWorld::SpawnDoors()
{
	TArray<USceneComponent*> Comps;
	GetComponents(Comps);
	for (USceneComponent* C : Comps)
	{
		if (!C || !C->ComponentHasTag(TEXT("WCDoor")))
		{
			continue;
		}
		int32 Style = 0;
		float Angle = 95.f;
		FString DoorMesh; float DoorScale = 1.f;
		for (const FName& Tag : C->ComponentTags)
		{
			const FString T = Tag.ToString();
			if (T.StartsWith(TEXT("WCDoorS"))) { Style = FCString::Atoi(*T.Mid(7)); }
			else if (T.StartsWith(TEXT("WCDoorA"))) { Angle = (float)FCString::Atoi(*T.Mid(7)); }
			else if (T.StartsWith(TEXT("WCDoorM"))) { const FString N = T.Mid(7); DoorMesh = TEXT("/Game/WillowCity/") + N + TEXT(".") + FPaths::GetBaseFilename(N); }
			else if (T.StartsWith(TEXT("WCDoorF"))) { DoorScale = FCString::Atoi(*T.Mid(7)) / 100.f; }
		}
		const FTransform Rel = C->GetRelativeTransform();
		const FTransform T(Rel.GetRotation(), Rel.GetLocation());
		const FTransform World = T * GetActorTransform();
		AWCDoor* Door = GetWorld()->SpawnActorDeferred<AWCDoor>(AWCDoor::StaticClass(), World, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Door)
		{
			Door->DoorSize = Rel.GetScale3D() * 100.f;
			Door->Style = Style;
			Door->OpenAngle = Angle;
			Door->MeshPath = DoorMesh; Door->MeshScale = DoorScale;
			Door->bLid = C->ComponentHasTag(TEXT("WCDoorLid"));
			Door->FinishSpawning(World);
		}
	}
}

void AWCWorld::Window(float X, float Bottom, float Front, float Dir, FName GlassMat, FName FrameMat, bool bSillCollides)
{
	// Glas leicht vor der Fassade, Rahmen mit Tiefe davor: Sturz, Bank, Laibungen, Sprossen
	const float Z = Bottom + 95.f;
	Box(FVector(X, Front + Dir * 1.5f, Z), FVector(130, 3, 182), GlassMat, 0.f, false);
	Box(FVector(X, Front + Dir * 6.f, Bottom + 196.f), FVector(166, 12, 18), FrameMat, 0.f, false);
	Box(FVector(X, Front + Dir * 8.f, Bottom - 5.f), FVector(170, 16, 8), FrameMat, 0.f, bSillCollides);
	Box(FVector(X - 72.f, Front + Dir * 5.f, Z), FVector(14, 10, 192), FrameMat, 0.f, false);
	Box(FVector(X + 72.f, Front + Dir * 5.f, Z), FVector(14, 10, 192), FrameMat, 0.f, false);
	Box(FVector(X, Front + Dir * 3.f, Z), FVector(5, 5, 182), TEXT("WindowFrame"), 0.f, false);
	Box(FVector(X, Front + Dir * 3.f, Z + 45.f), FVector(130, 5, 5), TEXT("WindowFrame"), 0.f, false);
}

static FName PickWindow(FRandomStream& R)
{
	const float Roll = R.FRand();
	// Meist dunkles Glas, nur wenige Wohnungen schwach warm beleuchtet
	return Roll < 0.12f ? FName(TEXT("WindowLit")) : (Roll < 0.15f ? FName(TEXT("WindowTV")) : (Roll < 0.18f ? FName(TEXT("WindowLitCool")) : (Roll < 0.24f ? FName(TEXT("WindowBlind")) : FName(TEXT("GlassDark")))));
}

void AWCWorld::BuildWindows(float X0, float X1, float FacadeY, float Dir, float Height, int32 Seed, bool bShopFloor)
{
	FRandomStream R(Seed);
	const FName Frame = R.FRand() < 0.5f ? FName(TEXT("ConcreteDark")) : FName(TEXT("Concrete"));
	for (float Z = WC_SW + 120.f + (bShopFloor ? 330.f : 0.f); Z + 200.f < WC_SW + Height - 60.f; Z += 330.f)
	{
		for (float X = X0 + 150.f; X < X1 - 110.f; X += 230.f)
		{
			Window(X, Z, FacadeY, Dir, PickWindow(R), Frame);
		}
	}
}

void AWCWorld::BuildFireEscape(float FX, float Front, float Dir, float H)
{
	for (float Z = WC_SW + 330.f + 120.f; Z < WC_SW + H - 250.f; Z += 330.f)
	{
		const float PZ = Z - 125.f; // Podesthoehe
		Box(FVector(FX, Front + Dir * 62.f, PZ), FVector(300, 110, 5), TEXT("Grate"), 0.f, true);
		Box(FVector(FX, Front + Dir * 115.f, PZ + 95.f), FVector(300, 4, 4), TEXT("MetalDark"), 0.f, false);
		Box(FVector(FX - 150.f, Front + Dir * 62.f, PZ + 95.f), FVector(4, 110, 4), TEXT("MetalDark"), 0.f, false);
		Box(FVector(FX + 150.f, Front + Dir * 62.f, PZ + 95.f), FVector(4, 110, 4), TEXT("MetalDark"), 0.f, false);
		if (!bPerformanceMode)
		{
			for (float PX = -150.f; PX <= 150.f; PX += 50.f)
			{
				Box(FVector(FX + PX, Front + Dir * 115.f, PZ + 48.f), FVector(3, 3, 95), TEXT("MetalDark"), 0.f, false);
			}
		}
		if (PZ > WC_SW + 400.f)
		{
			BoxR(FVector(FX - 40.f, Front + Dir * 62.f, PZ - 165.f), FVector(397, 60, 5), TEXT("Grate"), FRotator(56.f, 0.f, 0.f), false);
		}
	}
	// letzte Leiter nach unten (hochgezogen)
	Box(FVector(FX + 120.f, Front + Dir * 100.f, WC_SW + 380.f), FVector(4, 40, 260), TEXT("MetalDark"), 0.f, false);
}

void AWCWorld::BuildBackSide(float X0, float X1, float Back, float Dir, float H, FRandomStream& R)
{
	// Rueckseite zur Gasse: wenige dunkle Fenster, Hintertuer, Klimageraete, manchmal Feuertreppe
	const float W = X1 - X0;
	const int32 NumWin = R.RandRange(2, 6);
	for (int32 i = 0; i < NumWin; ++i)
	{
		const float WX = X0 + R.FRandRange(120.f, W - 120.f);
		const float WZ = WC_SW + 450.f + 330.f * R.RandRange(0, FMath::Max(0, (int32)((H - 600.f) / 330.f)));
		if (WZ + 200.f > WC_SW + H) { continue; }
		Box(FVector(WX, Back + Dir * 1.5f, WZ), FVector(110, 3, 150), R.FRand() < 0.15f ? FName(TEXT("WindowLit")) : FName(TEXT("GlassDark")), 0.f, false);
	}
	const float DX = X0 + R.FRandRange(150.f, FMath::Max(160.f, W - 150.f));
	Box(FVector(DX, Back + Dir * 3.f, WC_SW + 110.f), FVector(110, 6, 220), TEXT("DoorWood"), 0.f, false);
	Box(FVector(DX, Back + Dir * 40.f, WC_SW + 250.f), FVector(150, 80, 8), TEXT("MetalDark"), 0.f, false);
	for (int32 i = 0; i < R.RandRange(1, 3); ++i)
	{
		const float AX = X0 + R.FRandRange(100.f, W - 100.f);
		const float AZ = WC_SW + R.FRandRange(300.f, FMath::Max(320.f, H - 200.f));
		Box(FVector(AX, Back + Dir * 30.f, AZ), FVector(80, 60, 60), TEXT("Metal"), 0.f, false);
	}
	if (H > 900.f && W > 700.f && R.FRand() < 0.3f)
	{
		BuildFireEscape(X0 + W * R.FRandRange(0.35f, 0.65f), Back, Dir, H);
	}
}

void AWCWorld::BuildBuilding(float X0, float X1, float Front, float Dir, float H, FName WallMat, int32 Seed, bool bShop, float Depth, bool bSimple)
{
	FRandomStream R(Seed);
	const float W = X1 - X0;
	const float CX = (X0 + X1) * 0.5f;

	// Baukoerper
	Box(FVector(CX, Front - Dir * Depth * 0.5f, WC_SW + H * 0.5f), FVector(W, Depth, H), WallMat);

	if (bSimple)
	{
		// Weit weg (im Nebel): nur Fensterflaechen und ein Dachrand
		for (float Z = WC_SW + 120.f; Z + 200.f < WC_SW + H - 60.f; Z += 330.f)
		{
			for (float X = X0 + 150.f; X < X1 - 110.f; X += 230.f)
			{
				Box(FVector(X, Front + Dir * 1.5f, Z + 95.f), FVector(130, 3, 182), PickWindow(R), 0.f, false);
			}
		}
		Box(FVector(CX, Front, WC_SW + H + 45.f), FVector(W, 25, 90), WallMat, 0.f, false);
		return;
	}

	// Sockel, Geschossbaender, Kranzgesims, Bruestung auf dem Dach
	Box(FVector(CX, Front + Dir * 5.f, WC_SW + 45.f), FVector(W + 6.f, 10, 90), TEXT("ConcreteDark"), 0.f, false);
	for (float Z = WC_SW + 330.f; Z < WC_SW + H - 200.f; Z += 330.f)
	{
		Box(FVector(CX, Front + Dir * 4.f, Z + 100.f), FVector(W, 8, 12), TEXT("Concrete"), 0.f, false);
	}
	Box(FVector(CX, Front + Dir * 14.f, WC_SW + H - 25.f), FVector(W + 24.f, 28, 34), TEXT("Concrete"), 0.f, false);
	Box(FVector(CX, Front, WC_SW + H + 45.f), FVector(W, 25, 90), WallMat, 0.f, false);

	// Fallrohr an der Kante
	Cyl(FVector(X0 + 18.f, Front + Dir * 9.f, WC_SW + H * 0.5f), 10.f, H, TEXT("MetalDark"), FRotator::ZeroRotator, false);

	// Fenster
	BuildWindows(X0, X1, Front, Dir, H, Seed * 7 + 3, bShop);

	// Erdgeschoss: Laden mit Schaufenster, Markise und Schild
	if (bShop)
	{
		static const TCHAR* Names[] = { TEXT("SPÄTKAUF"), TEXT("PIZZA ROMA"), TEXT("PFANDHAUS"), TEXT("WASCHSALON"),
			TEXT("APOTHEKE"), TEXT("BAR 77"), TEXT("ELEKTRO KUHN"), TEXT("DINER"), TEXT("KIOSK"), TEXT("FRISEUR"),
			TEXT("LIQUOR"), TEXT("24/7"), TEXT("VIDEOTHEK"), TEXT("WOK EXPRESS") };
		static const TCHAR* Awnings[] = { TEXT("AwningRed"), TEXT("AwningGreen"), TEXT("AwningBlue"), TEXT("AwningStripe") };
		const int32 NumNames = UE_ARRAY_COUNT(Names);
		const float ShopW = FMath::Min(W - 160.f, 560.f);
		const float SX = CX + R.FRandRange(-0.2f, 0.2f) * (W - ShopW);
		const bool bLit = R.FRand() < 0.55f;
		if (bLit)
		{
			// Innenraum: warme Rueckwand, davor Regale mit Waren, oben ein Lichtstreifen, vorne die dunkle Scheibe
			Box(FVector(SX, Front + Dir * 1.f, WC_SW + 150.f), FVector(ShopW, 2, 240), TEXT("ShopInterior"), 0.f, false);
			static const TCHAR* Goods[] = { TEXT("ProdRed"), TEXT("ProdBlue"), TEXT("ProdYellow"), TEXT("ProdGreen"), TEXT("ProdWhite"), TEXT("ProdOrange") };
			for (float SZ : { 70.f, 135.f, 200.f })
			{
				Box(FVector(SX, Front + Dir * 4.f, WC_SW + SZ - 4.f), FVector(ShopW - 20.f, 5, 4), TEXT("MetalDark"), 0.f, false);
				for (float GX = SX - ShopW * 0.5f + 30.f; GX < SX + ShopW * 0.5f - 30.f; GX += R.FRandRange(40.f, 80.f))
				{
					const float GH = R.FRandRange(18.f, 40.f);
					Box(FVector(GX, Front + Dir * 4.f, WC_SW + SZ + GH * 0.5f - 2.f), FVector(R.FRandRange(18.f, 32.f), 4, GH), Goods[R.RandRange(0, 5)], 0.f, false);
				}
			}
			Box(FVector(SX, Front + Dir * 4.f, WC_SW + 262.f), FVector(ShopW - 40.f, 4, 5), TEXT("ShopLit"), 0.f, false);
			// Glas ist hier nur angedeutet (Sprossen), damit man hineinsieht
			for (float MX = SX - ShopW * 0.5f + ShopW / 3.f; MX < SX + ShopW * 0.5f - 10.f; MX += ShopW / 3.f)
			{
				Box(FVector(MX, Front + Dir * 7.f, WC_SW + 150.f), FVector(6, 4, 240), TEXT("MetalDark"), 0.f, false);
			}
		}
		else
		{
			Box(FVector(SX, Front + Dir * 1.5f, WC_SW + 150.f), FVector(ShopW, 3, 240), TEXT("GlassDark"), 0.f, false);
		}
		Box(FVector(SX, Front + Dir * 6.f, WC_SW + 276.f), FVector(ShopW + 30.f, 12, 16), TEXT("MetalDark"), 0.f, false);
		Box(FVector(SX - ShopW * 0.5f - 6.f, Front + Dir * 6.f, WC_SW + 140.f), FVector(12, 12, 280), TEXT("MetalDark"), 0.f, false);
		Box(FVector(SX + ShopW * 0.5f + 6.f, Front + Dir * 6.f, WC_SW + 140.f), FVector(12, 12, 280), TEXT("MetalDark"), 0.f, false);
		BoxR(FVector(SX, Front + Dir * 70.f, WC_SW + 300.f), FVector(ShopW + 40.f, 140, 5), Awnings[R.RandRange(0, 3)], FRotator(0.f, 0.f, Dir * 16.f), false);
		const FString Name = Names[(Seed + R.RandRange(0, NumNames - 1)) % NumNames];
		Box(FVector(SX, Front + Dir * 4.f, WC_SW + 365.f), FVector(ShopW * 0.8f, 8, 60), TEXT("SignPanel"), 0.f, false);
		Text(Name, FVector(SX, Front + Dir * 9.f, WC_SW + 365.f), Dir < 0.f ? -90.f : 90.f, 40.f, bLit ? FColor(255, 235, 200) : FColor(150, 150, 150));
		if (bLit && R.FRand() < 0.5f)
		{
			Point(FVector(SX, Front + Dir * 120.f, WC_SW + 200.f), 30.f, 700.f, 4500.f, false);
		}
		if (R.FRand() < 0.3f)
		{
			const float NX = R.FRand() < 0.5f ? X0 + 70.f : X1 - 70.f;
			Box(FVector(NX, Front + Dir * 45.f, WC_SW + 620.f), FVector(14, 60, 320), R.FRand() < 0.5f ? FName(TEXT("NeonPink")) : FName(TEXT("NeonCyan")), 0.f, false);
		}
	}
	else
	{
		// Hauseingang
		const float DX = CX + R.FRandRange(-0.3f, 0.3f) * (W - 200.f);
		Box(FVector(DX, Front + Dir * 3.f, WC_SW + 115.f), FVector(120, 6, 230), TEXT("DoorWood"), 0.f, false);
		Box(FVector(DX, Front + Dir * 5.f, WC_SW + 245.f), FVector(150, 10, 20), TEXT("Stone"), 0.f, false);
	}

	// Feuertreppe an manchen hohen Haeusern (Strassenseite)
	if (H > 900.f && W > 650.f && R.FRand() < 0.35f)
	{
		BuildFireEscape(X0 + W * R.FRandRange(0.45f, 0.65f), Front, Dir, H);
	}

	// Rueckseite zur Gasse
	BuildBackSide(X0, X1, Front - Dir * Depth, -Dir, H, R);

	// Dachaufbauten: Lueftung, Klimageraete, Wassertank
	const float RoofZ = WC_SW + H;
	for (int32 i = 0; i < 1 + R.RandRange(0, 2); ++i)
	{
		const float AX = X0 + R.FRandRange(100.f, W - 100.f);
		const float AY = Front - Dir * R.FRandRange(200.f, Depth - 200.f);
		Box(FVector(AX, AY, RoofZ + 45.f), FVector(150, 100, 90), TEXT("Metal"), R.FRandRange(0.f, 90.f), false);
	}
	if (R.FRand() < 0.3f)
	{
		const float TX = CX + R.FRandRange(-W * 0.3f, W * 0.3f);
		const float TY = Front - Dir * Depth * 0.5f;
		for (float LX : { -100.f, 100.f })
		{
			for (float LY : { -100.f, 100.f })
			{
				Box(FVector(TX + LX, TY + LY, RoofZ + 100.f), FVector(10, 10, 200), TEXT("MetalDark"), 0.f, false);
			}
		}
		Cyl(FVector(TX, TY, RoofZ + 200.f + 170.f), 300.f, 340.f, TEXT("Crate"), FRotator::ZeroRotator, false);
		Cyl(FVector(TX, TY, RoofZ + 200.f + 360.f), 320.f, 40.f, TEXT("MetalDark"), FRotator::ZeroRotator, false);
	}
}

void AWCWorld::BuildGap(float X0, float X1, float Front, float Dir, float Depth, FRandomStream& R, bool bNear)
{
	// Durchgang zwischen zwei Haeusern (Abkuerzung Strasse -> Gasse): Muellsaecke, Kisten, manchmal ein Zaun
	const float CX = (X0 + X1) * 0.5f;
	const float W = X1 - X0;
	if (!bNear)
	{
		return;
	}
	for (int32 k = 0; k < R.RandRange(2, 5); ++k)
	{
		const float S = R.FRandRange(45.f, 70.f);
		const FVector P(CX + R.FRandRange(-W * 0.35f, W * 0.35f), Front - Dir * R.FRandRange(100.f, Depth - 100.f), WC_SW + S * 0.35f);
		Ism(SphereMesh, TEXT("TrashBag"), false, P, true)->AddInstance(FTransform(FRotator(R.FRandRange(-20.f, 20.f), R.FRandRange(0.f, 360.f), 0.f), P, FVector(S, S * 0.85f, S * 0.75f) / 100.f), false);
	}
	if (R.FRand() < 0.6f)
	{
		const FVector P(X0 + 60.f, Front - Dir * R.FRandRange(400.f, Depth - 400.f), WC_SW + 45.f);
		Box(P, FVector(90, 90, 90), TEXT("Crate"), R.FRandRange(-10.f, 10.f));
		AddHide(FVector(P.X + 70.f, P.Y, WC_SW), R.FRandRange(0.f, 360.f));
	}
	if (R.FRand() < 0.4f)
	{
		// Zaun zum Drueberklettern (2 m hoch, duenn)
		const float FY = Front - Dir * Depth * 0.5f;
		Box(FVector(CX, FY, WC_SW + 100.f), FVector(W, 8, 200), TEXT("Grate"));
		Box(FVector(CX, FY, WC_SW + 202.f), FVector(W, 10, 6), TEXT("MetalDark"), 0.f, false);
	}
}

void AWCWorld::BuildRow(float X0, float X1, float Front, float Dir, float Depth, int32 Seed, const TArray<FVector2D>& Reserved)
{
	static const FName Mats[] = { TEXT("Brick"), TEXT("BrickDark"), TEXT("PlasterGray"), TEXT("BrickYellow"), TEXT("Plaster"), TEXT("BrickRed"), TEXT("BrickOld") };
	FRandomStream R(Seed);
	float X = X0;
	int32 B = 0;
	while (X < X1 - 300.f)
	{
		// Reservierte Bereiche (Wache, Halle, Laden) auslassen
		bool bSkipped = false;
		for (const FVector2D& Res : Reserved)
		{
			if (X >= Res.X - 1.f && X < Res.Y)
			{
				X = Res.Y;
				bSkipped = true;
				break;
			}
		}
		if (bSkipped) { continue; }

		float Width = R.FRandRange(900.f, 1700.f);
		for (const FVector2D& Res : Reserved)
		{
			if (X < Res.X && X + Width > Res.X) { Width = Res.X - X; }
		}
		if (X1 - (X + Width) < 700.f) { Width = X1 - X; }
		if (Width < 300.f) { X += Width; continue; }

		const float CX = X + Width * 0.5f;
		const float CY = Front - Dir * Depth * 0.5f;
		const bool bNear = IsNear(CX, CY);
		const float H = bNear ? R.FRandRange(700.f, 2000.f) : R.FRandRange(600.f, 1500.f);
		const bool bShop = R.FRand() < 0.4f;
		BuildBuilding(X, X + Width, Front, Dir, H, Mats[R.RandRange(0, UE_ARRAY_COUNT(Mats) - 1)], Seed * 31 + B++, bShop, Depth, !bNear);
		X += Width;

		// Manchmal eine Luecke (260-450) als Abkuerzung zur Gasse
		if (X < X1 - 1200.f && R.FRand() < 0.35f)
		{
			const float Gap = R.FRandRange(260.f, 450.f);
			BuildGap(X, X + Gap, Front, Dir, Depth, R, bNear);
			X += Gap;
		}
	}
}

void AWCWorld::BuildAlley(float X0, float X1, float Y, int32 Seed, bool bNear)
{
	// Dunkle Hintergasse (600 breit): Asphalt, Container, Kisten, Muellsaecke, Pfuetzen, hoechstens eine schwache Lampe
	FRandomStream R(Seed);
	Box(FVector((X0 + X1) * 0.5f, Y, WC_SW + 0.5f), FVector(X1 - X0, 600.f, 1.f), TEXT("Asphalt"), 0.f, false);
	const int32 Count = bNear ? R.RandRange(3, 6) : 1;
	for (int32 i = 0; i < Count; ++i)
	{
		const float X = R.FRandRange(X0 + 300.f, X1 - 300.f);
		const float S = R.FRand() < 0.5f ? 1.f : -1.f;
		const float DY = Y + S * 210.f;
		const float Roll = R.FRand();
		if (Roll < 0.45f)
		{
			// Muellcontainer (man kann draufklettern)
			Box(FVector(X, DY, WC_SW + 65.f), FVector(200, 110, 130), R.FRand() < 0.5f ? FName(TEXT("MetalGreen")) : FName(TEXT("MetalDark")));
			Box(FVector(X, DY, WC_SW + 132.f), FVector(206, 116, 5), TEXT("MetalGreen"), 0.f, false);
			AddHide(FVector(X + 135.f, DY, WC_SW), R.FRandRange(0.f, 360.f));
		}
		else if (Roll < 0.75f)
		{
			Box(FVector(X, DY, WC_SW + 50.f), FVector(100, 100, 100), TEXT("Crate"), R.FRandRange(-15.f, 15.f));
			if (R.FRand() < 0.5f)
			{
				Box(FVector(X + 20.f, DY, WC_SW + 140.f), FVector(80, 80, 80), TEXT("Crate"), R.FRandRange(-15.f, 15.f));
			}
			AddHide(FVector(X, DY - S * 80.f, WC_SW), R.FRandRange(0.f, 360.f));
		}
		if (bNear)
		{
			for (int32 k = 0; k < R.RandRange(1, 4); ++k)
			{
				const float SZ = R.FRandRange(45.f, 70.f);
				const FVector P(X + R.FRandRange(-200.f, 200.f), Y + S * R.FRandRange(150.f, 260.f), WC_SW + SZ * 0.35f);
				Ism(SphereMesh, TEXT("TrashBag"), false, P, true)->AddInstance(FTransform(FRotator(0.f, R.FRandRange(0.f, 360.f), 0.f), P, FVector(SZ, SZ * 0.85f, SZ * 0.75f) / 100.f), false);
			}
			const float PS = R.FRandRange(80.f, 220.f);
			Box(FVector(X + R.FRandRange(-300.f, 300.f), Y + R.FRandRange(-150.f, 150.f), WC_SW + 1.2f), FVector(PS, PS * 0.6f, 0.4f), TEXT("Puddle"), R.FRandRange(0.f, 180.f), false);
		}
	}
	// Eine schwache Lampe ueber einer Hintertuer
	if (bNear && R.FRand() < 0.7f)
	{
		const float LX = R.FRandRange(X0 + 400.f, X1 - 400.f);
		const float S = R.FRand() < 0.5f ? 1.f : -1.f;
		Box(FVector(LX, Y + S * 285.f, WC_SW + 300.f), FVector(30, 20, 14), TEXT("LampGlobe"), 0.f, false);
		Point(FVector(LX, Y + S * 250.f, WC_SW + 280.f), 14.f, 800.f, 2600.f, false);
	}
}

void AWCWorld::BuildCityBlocks()
{
	// Jeder Block: zwei Hauszeilen zu den Strassen, dazwischen eine 600 breite Gasse
	const int32 NX = UE_ARRAY_COUNT(GCrossX), NY = UE_ARRAY_COUNT(GLongY);
	int32 Seed = 100;
	for (int32 i = 0; i + 1 < NX; ++i)
	{
		for (int32 j = 0; j + 1 < NY; ++j)
		{
			const float Xa = GCrossX[i], Xb = GCrossX[i + 1];
			const float Ya = GLongY[j], Yb = GLongY[j + 1];
			const float RX0 = Xa + WC_FrontOff, RX1 = Xb - WC_FrontOff;
			const float AlleyY = (Ya + Yb) * 0.5f;
			const float Depth = ((Yb - WC_FrontOff) - (Ya + WC_FrontOff) - 600.f) * 0.5f;

			TArray<FVector2D> ResSouth, ResNorth;
			if (Ya == 0.f && Xa < 0.f && Xb > 0.f)
			{
				ResSouth.Add(FVector2D(-2900.f, 5150.f)); // W.C.P.D. mit Vorplatz, Hof mit Container, Arena, Kisten
			}
			if (Yb == 0.f && Xa < 0.f && Xb > 0.f)
			{
				ResNorth.Add(FVector2D(0.f, 1500.f));   // Enes' Markt (begehbar)
				ResNorth.Add(FVector2D(1500.f, 3000.f));  // Enes' Cafe (begehbar)
			}
			// Zeile an der unteren Strasse (Fassade schaut nach -Y)
			BuildRow(RX0, RX1, Ya + WC_FrontOff, -1.f, Depth, Seed++, ResSouth);
			// Zeile an der oberen Strasse (Fassade schaut nach +Y)
			BuildRow(RX0, RX1, Yb - WC_FrontOff, 1.f, Depth, Seed++, ResNorth);
			BuildAlley(Xa + WC_Road + 24.f, Xb - WC_Road - 24.f, AlleyY, Seed++, IsNear((Xa + Xb) * 0.5f, AlleyY));
		}
	}
	// Enes' Gebaeude: Markt (Suedseite, neben dem Cafe) und Cafe
	BuildMarkt();
	BuildCafe();
}

// ----------------------------------------------------------------------
// Enes' Gebaeude aus "Willow City Gemini": Cafe, W.C.P.D., Markt. Nur seine Modelle, keine eigenen Bauteile.
// ----------------------------------------------------------------------
// Ursprung und Drehung der Gebaeude; Blender-Meter (x, y, z) -> Unreal: FBX spiegelt y, danach Drehung des Hauses
static const FWCHouse GCafe = { AWCWorld::City(41.f, -18.f, 0.17f), true, 1.2f };
// 1,1-fach: Figur (84 cm breit) passt durch die 97-cm-Innentueren, Stuehle und Tische bleiben passend gross
static const FWCHouse GWcpd = { AWCWorld::City(-36.f, -24.2f, 0.17f) + FVector(0.f, 0.f, 0.36f * 110.f), true, 1.1f };
// 1,2-fach wie das Cafe: sonst ist der Gang vor der Frischetheke schmaler als die Figur
static const FWCHouse GMarkt = { AWCWorld::City(-28.f, 65.f, 0.17f), false, 1.2f };
const FWCHouse& AWCWorld::House(int32 Which) { return Which == 1 ? GWcpd : (Which == 2 ? GMarkt : GCafe); }

int32 AWCWorld::BuildHouse(const FWCHouse& H, const TCHAR* Name, std::initializer_list<const TCHAR*> Parts, std::initializer_list<FWCLeaf> Leaves)
{
	int32 Found = 0;
	const float HouseYaw = H.bTurned ? 180.f : 0.f;
	for (const TCHAR* Part : Parts)
	{
		UStaticMeshComponent* C = PlaceMesh(*FString::Printf(TEXT("/Game/WillowCity/%s/SM_%s_%s.SM_%s_%s"), Name, Name, Part, Name, Part), H.O, HouseYaw, H.S);
		if (!C) { UE_LOG(LogTemp, Error, TEXT("WC_HOUSE %s: Modell fehlt: %s"), Name, Part); continue; }
		++Found;
		C->SetCachedMaxDrawDistance(FCString::Strcmp(Part, TEXT("Shell")) == 0 || FCString::Strcmp(Part, TEXT("Windows")) == 0 ? 16000.f : 5000.f);
		if (FCString::Strcmp(Part, TEXT("Props")) != 0) { C->SetCollisionProfileName(TEXT("BlockAll")); }
	}
	for (const FWCLeaf& L : Leaves)
	{
		USceneComponent* D = NewPart<USceneComponent>(TEXT("WCDoor"));
		D->SetRelativeLocation(H.At(L.X, L.Y, L.Z));
		D->SetRelativeRotation(FRotator(0.f, HouseYaw - L.Deg, 0.f));
		D->SetRelativeScale3D(FVector(L.W * H.S, 0.05f, L.H * H.S));
		D->ComponentTags.Add(FName(*FString::Printf(TEXT("WCDoorA%d"), FMath::RoundToInt(L.Ang))));
		D->ComponentTags.Add(FName(*FString::Printf(TEXT("WCDoorM%s/SM_%s_Door_%s"), Name, Name, L.N)));
		D->ComponentTags.Add(FName(*FString::Printf(TEXT("WCDoorF%d"), FMath::RoundToInt(H.S * 100.f))));
	}
	UE_LOG(LogTemp, Log, TEXT("WC_HOUSE %s gebaut: %d von %d Teilen, %d Tuerblaetter"), Name, Found, (int32)Parts.size(), (int32)Leaves.size());
	return Found;
}

void AWCWorld::BuildCafe()
{
	const FWCHouse& H = GCafe;
	BuildHouse(H, TEXT("Cafe"), { TEXT("Shell"), TEXT("Windows"), TEXT("FurnGF"), TEXT("FurnUF"), TEXT("Props") }, {
		{ TEXT("GF_Main_LeafL"), -1.54f, -3.88f, 0.01f, 0.73f, 2.58f, 0.f, -95.f }, { TEXT("GF_Main_LeafR"), -0.06f, -3.88f, 0.01f, 0.73f, 2.58f, 180.f, 95.f },
		{ TEXT("GF_BackService_Leaf"), -3.74f, 3.88f, 0.01f, 0.87f, 2.13f, 0.f, 95.f }, { TEXT("GF_WC_Leaf"), 0.96f, 1.72f, 0.01f, 0.72f, 2.08f, 0.f, 95.f },
		{ TEXT("UF_Office_Leaf"), -2.14f, 1.37f, 3.66f, 0.77f, 2.08f, 0.f, -95.f },
		// Balkon: Wand ist 0,24 m dick; Blatt klappt ganz auf und liegt innen knapp vor der Wand
		{ TEXT("UF_Balcony_LeafL"), -3.34f, -3.88f, 3.66f, 0.73f, 2.33f, 0.f, -158.f }, { TEXT("UF_Balcony_LeafR"), -1.86f, -3.88f, 3.66f, 0.73f, 2.33f, 180.f, 158.f } });
	// Licht an den Lampenpositionen aus der Blender-Datei (wenige, wegen iPhone)
	CurHouse = 0;
	Point(H.At(-2.4f, -1.3f, 2.35f), 28.f, 750.f, 3300.f, false);
	Point(H.At(2.0f, -1.6f, 2.4f), 22.f, 700.f, 3300.f, false);
	Point(H.At(3.5f, 1.8f, 3.8f), 16.f, 650.f, 3300.f, false);
	Point(H.At(-2.3f, -1.1f, 5.65f), 24.f, 800.f, 3300.f, false);
	CurHouse = -1;
}

/** Eine Ware im Regal: Sorte, Ort (Blender-Meter im Markt), Drehung in Unreal */
struct FWCWare { int32 N; float X, Y, Z, Yaw; };
#include "WCMarktWaren.inl"

void AWCWorld::BuildMarkt()
{
	// Der Bauzaun "COMING SOON" (SM_Markt_Fence) sperrt die ganze Front samt Tuer ab und bleibt deshalb weg.
	const FWCHouse& H = GMarkt;
	BuildHouse(H, TEXT("Markt"), { TEXT("Shell"), TEXT("Windows"), TEXT("Furn"), TEXT("Props") }, {
		{ TEXT("Front_Main_LeafL"), -1.281f, -4.38f, 0.01f, 1.27f, 2.72f, 0.f, -95.f }, { TEXT("Front_Main_LeafR"), 1.281f, -4.38f, 0.01f, 1.27f, 2.72f, 180.f, 95.f },
		{ TEXT("Back_Service_LeafL"), 3.469f, 4.38f, 0.01f, 0.72f, 2.28f, 0.f, -95.f }, { TEXT("Back_Service_LeafR"), 4.931f, 4.38f, 0.01f, 0.72f, 2.28f, 180.f, 95.f } });
	// Enes' Lebensmittel (willow_city_groceries.blend): unveraendert und lebensgross, je Sorte ein gebuendelter Zeichenaufruf
	{
		TArray<UInstancedStaticMeshComponent*> Sorten;
		for (const TCHAR* N : GWarenNamen)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/WillowCity/Groceries/SM_Groc_%s.SM_Groc_%s"), N, N));
			if (!M) { UE_LOG(LogTemp, Error, TEXT("WC_WAREN Modell fehlt: %s"), N); Sorten.Add(nullptr); continue; }
			UInstancedStaticMeshComponent* C = NewPart<UInstancedStaticMeshComponent>();
			C->SetStaticMesh(M);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetCullDistances(2600, 3000);
			Sorten.Add(C);
		}
		for (const FWCWare& A : GWaren)
		{
			if (Sorten[A.N]) { Sorten[A.N]->AddInstance(FTransform(FRotator(0.f, A.Yaw, 0.f), H.At(A.X, A.Y, A.Z) + FVector(0.f, 0.f, 0.3f)), false); }
		}
		UE_LOG(LogTemp, Log, TEXT("WC_WAREN %d Stueck, %d Sorten"), (int32)UE_ARRAY_COUNT(GWaren), Sorten.Num());
	}
	CurHouse = 2;
	Point(H.At(-2.7f, 0.4f, 3.25f), 26.f, 750.f, 4300.f, false);
	Point(H.At(1.9f, 0.4f, 3.25f), 26.f, 750.f, 4300.f, false);
	Point(H.At(3.4f, -2.7f, 3.25f), 24.f, 650.f, 4300.f, false);
	Point(H.At(-3.6f, -2.7f, 3.25f), 22.f, 650.f, 4300.f, false);
	CurHouse = -1;
	for (float X : { -3.7f, 0.f, 3.7f }) { Point(H.At(X, -5.4f, 3.75f), 6.f, 600.f, 3300.f, false); } // Wandlampen ueber Schild und Markise
	AddHide(H.At(5.3f, -3.6f, 0.01f), 90.f);   // hinter Kasse 2
	AddHide(H.At(-3.6f, 3.65f, 0.01f), 20.f);  // hinter der Frischetheke
	AddHide(H.At(0.f, 6.f, 0.f), 60.f);        // Hof hinter dem Markt
}

void AWCWorld::BuildWcpd()
{
	const FWCHouse& H = GWcpd;
	BuildHouse(H, TEXT("Wcpd"), { TEXT("Shell"), TEXT("Windows"), TEXT("FurnGF"), TEXT("FurnUF"), TEXT("Props") }, {
		{ TEXT("Main_Entrance_LeafL"), -1.681f, -7.32f, 0.01f, 1.67f, 3.57f, 0.f, -95.f }, { TEXT("Main_Entrance_LeafR"), 1.681f, -7.32f, 0.01f, 1.67f, 3.57f, 180.f, 95.f },
		{ TEXT("GF_Briefing_Leaf"), -3.52f, 2.169f, 0.01f, 0.96f, 2.27f, 90.f, 95.f /* zur Halle, sonst versperrt das Blatt den Durchgang zum Empfang */ }, { TEXT("GF_Processing_Leaf"), 4.469f, 3.48f, 0.01f, 0.91f, 2.27f, 0.f, -95.f },
		{ TEXT("UF_Protagonist_Leaf"), -4.181f, -1.12f, 4.61f, 0.96f, 2.27f, 0.f, 95.f }, { TEXT("UF_Kommissar2_Leaf"), 3.219f, -1.12f, 4.61f, 0.96f, 2.27f, 0.f, 95.f },
		{ TEXT("UF_Kommissar3_Leaf"), -4.581f, 1.12f, 4.61f, 0.96f, 2.27f, 0.f, -95.f }, { TEXT("UF_Kommissar4_Leaf"), 3.619f, 1.12f, 4.61f, 0.96f, 2.27f, 0.f, -95.f } });

	// Licht an den Lampen aus der Blender-Datei
	struct FLamp { float X, Y, Z, Cd, R; };
	static const FLamp Lamps[] = { { 0.f, -4.f, 6.2f, 60.f, 1300.f }, { 7.f, -2.2f, 3.6f, 34.f, 900.f }, { -6.8f, -1.8f, 3.6f, 34.f, 900.f }, { -6.8f, 4.3f, 3.6f, 30.f, 850.f },
		{ 7.f, 5.3f, 3.6f, 26.f, 750.f }, { 0.f, 4.5f, 6.8f, 40.f, 1000.f }, { -7.4f, -4.4f, 7.2f, 28.f, 800.f }, { 6.5f, -4.5f, 7.4f, 28.f, 800.f },
		{ -7.f, 4.5f, 7.4f, 26.f, 750.f }, { 7.f, 4.5f, 7.4f, 26.f, 750.f }, { -6.5f, 0.f, 8.1f, 18.f, 700.f }, { 6.5f, 0.f, 8.1f, 18.f, 700.f } };
	CurHouse = 1;
	for (const FLamp& L : Lamps) { Point(H.At(L.X, L.Y, L.Z), L.Cd, L.R, 4000.f, false); }
	CurHouse = -1;
	for (float X : { -2.25f, 2.25f }) { Point(H.At(X, -8.f, 2.86f), 22.f, 600.f, 9000.f, false)->SetLightColor(FLinearColor(0.25f, 0.58f, 1.f)); }

	// Laternen, Praesidiums-Schild und Giebelschrift vor dem Haus
	struct FOut { float X, Y, Z, Cd, R; };
	static const FOut Outs[] = { { -5.2f, -14.2f, 2.95f, 16.f, 700.f }, { 9.6f, -14.2f, 2.95f, 16.f, 700.f }, { -4.7f, -11.3f, 2.95f, 16.f, 700.f }, { 6.5f, -15.1f, 1.7f, 5.f, 320.f }, { 0.f, -12.6f, 9.0f, 26.f, 700.f } };
	for (const FOut& L : Outs) { Point(H.At(L.X, L.Y, L.Z), L.Cd, L.R, 3400.f, false); }

	// Beamte auf Enes' Stuehlen. Deg = Blickrichtung in Blender (0 = +x, 90 = +y); Sitzpose ist fuer 48 cm Sitzhoehe gemacht
	auto Sit = [&](float X, float Y, float Floor, float SeatTop, float Deg, FName Talk = NAME_None)
	{
		AddNpc(H.At(X, Y, Floor) + FVector(0.f, 0.f, 96.f + (SeatTop - Floor) * 100.f * H.S - 48.f), 180.f - Deg, FVector::ZeroVector, true, Talk);
	};
	const float UF = 4.6f;
	Sit(-7.6f, -1.05f, 0.f, 0.5f, -90.f);                                  // Empfang
	Sit(-5.8f, -1.05f, 0.f, 0.5f, -90.f, TEXT("KOLLEGE"));
	Sit(8.55f, -0.3f, 0.f, 0.5f, 180.f, TEXT("KOLLEGIN"));                 // Wachtische
	Sit(8.55f, 1.5f, 0.f, 0.5f, 180.f);
	for (float X : { -8.f, -6.9f, -5.8f }) { Sit(X, 3.05f, 0.f, 0.49f, 90.f); } // Besprechungsraum
	Sit(-8.f, 5.55f, 0.f, 0.49f, -90.f);
	Sit(8.65f, -5.2f, UF, 5.1f, 180.f);                                    // Buero 2 (Buero 1 gehoert der Hauptfigur und bleibt frei)
	Sit(3.9f, -3.9f, UF, 5.09f, -90.f);
	Sit(4.9f, -6.2f, UF, 5.09f, 90.f);
	Sit(-7.2f, 5.65f, UF, 5.1f, -90.f);                                    // Buero 3 und 4
	Sit(7.2f, 5.65f, UF, 5.1f, -90.f);
	auto Stand = [&](float X, float Y, float Deg, FName Talk) { AddNpc(H.At(X, Y, 0.f) + FVector(0.f, 0.f, 97.f), 180.f - Deg, FVector::ZeroVector, false, Talk); };
	Stand(-6.9f, 6.45f, -90.f, TEXT("CHEF"));                              // vor dem Bildschirm im Besprechungsraum
	Stand(4.4f, -1.8f, -150.f, TEXT("MILLER"));                            // Wartebereich

	// Arsenal: Waffenlager mit Gitter-Abtrennung (Waffen-Haelfte Ost vs. Kleidungs-Haelfte West), Gun Cabinet, Westen-Schrank, Sitzbank, Wand-PC & W.C.P.D. Logo
	const float S = 100.f * H.S;
	auto ABox = [&](float X, float Y, float Z, float SX, float SY, float SZ, FName MatKey, bool bCol = true)
	{
		Box(H.At(X, Y, Z), FVector(SX, SY, SZ) * S, MatKey, 0.f, bCol);
	};

	// 1) Gitter-Trennwand bei X = 7.65 (trennt Waffen-Haelfte [7.65..10.7] von Kleidungs-Haelfte [3.8..7.65], Durchgang bei Y = 4.70..5.95)
	for (auto Seg : { TPair<float, float>(3.58f, 4.70f), TPair<float, float>(5.95f, 7.35f) })
	{
		const float YC = (Seg.Key + Seg.Value) * 0.5f;
		const float YL = Seg.Value - Seg.Key;
		ABox(7.65f, YC, 0.45f, 0.08f, YL, 0.90f, TEXT("MetalDark"));           // unterer Sockel
		ABox(7.65f, YC, 0.93f, 0.10f, YL, 0.06f, TEXT("MetalDark"));           // Mittelholm
		ABox(7.65f, YC, 2.38f, 0.08f, YL, 0.06f, TEXT("MetalDark"));           // Querholm
		ABox(7.65f, YC, 3.85f, 0.10f, YL, 0.08f, TEXT("MetalDark"));           // Oberholm
		for (float GY = Seg.Key + 0.08f; GY < Seg.Value - 0.04f; GY += 0.16f)
		{
			ABox(7.65f, GY, 2.38f, 0.03f, 0.03f, 2.90f, TEXT("MetalDark"), false); // Gitterstaebe
		}
	}
	// Durchgangs-Rahmen & Oberlicht-Gitter ueber der Tuer (Y = 4.70..5.95)
	ABox(7.65f, 4.70f, 1.95f, 0.10f, 0.08f, 3.90f, TEXT("MetalDark"));
	ABox(7.65f, 5.95f, 1.95f, 0.10f, 0.08f, 3.90f, TEXT("MetalDark"));
	ABox(7.65f, 5.325f, 2.38f, 0.10f, 1.25f, 0.07f, TEXT("MetalDark"));
	ABox(7.65f, 5.325f, 3.85f, 0.10f, 1.25f, 0.08f, TEXT("MetalDark"));
	for (float GY = 4.82f; GY < 5.90f; GY += 0.16f)
	{
		ABox(7.65f, GY, 3.12f, 0.03f, 0.03f, 1.45f, TEXT("MetalDark"), false);
	}

	// 2) Gun Cabinet (Waffenschrank) an der Ostwand (X = 10.56, Y = 5.45..7.05) + Pistolen-Board (Suedwand) + Munitions-Podest
	ABox(10.63f, 6.25f, 1.20f, 0.06f, 1.66f, 2.30f, TEXT("MetalDark"), false);  // Rueckwand
	ABox(10.42f, 6.25f, 0.25f, 0.44f, 1.66f, 0.50f, TEXT("MetalDark"));         // Unterschrank
	ABox(10.42f, 6.25f, 2.32f, 0.44f, 1.66f, 0.08f, TEXT("MetalDark"));         // Schrankdach
	ABox(10.42f, 5.44f, 1.20f, 0.44f, 0.06f, 2.30f, TEXT("MetalDark"));         // Seitenwand Sued
	ABox(10.42f, 7.06f, 1.20f, 0.44f, 0.06f, 2.30f, TEXT("MetalDark"));         // Seitenwand Nord
	ABox(10.52f, 6.25f, 0.92f, 0.20f, 1.56f, 0.05f, TEXT("Wood"), false);       // Gewehr-Ablageleiste unten
	ABox(10.54f, 6.25f, 1.82f, 0.16f, 1.56f, 0.05f, TEXT("Wood"), false);       // Lauf-Halterung oben
	// Pistolen-Displayboard an der Suedwand (X = 9.00..10.40, Y = 3.58)
	ABox(9.70f, 3.56f, 1.45f, 1.45f, 0.05f, 0.85f, TEXT("MetalDark"), false);
	ABox(9.70f, 3.68f, 1.02f, 1.45f, 0.24f, 0.05f, TEXT("Wood"), false);
	// Munitions-Regal in der Nordost-Ecke + Podest unter den Munitionskisten
	ABox(8.60f, 7.12f, 1.05f, 1.40f, 0.44f, 2.10f, TEXT("MetalDark"));
	ABox(10.05f, 4.45f, 0.06f, 0.95f, 1.00f, 0.12f, TEXT("MetalDark"), false);

	// 3) Sitzbank in der Kleidungs-Haelfte (X = 5.65, Y = 5.15)
	ABox(5.65f, 5.15f, 0.46f, 1.90f, 0.48f, 0.06f, TEXT("Wood"));              // Sitzflaeche Holz
	ABox(4.80f, 5.15f, 0.22f, 0.06f, 0.44f, 0.44f, TEXT("MetalDark"));         // Bankfuss links
	ABox(6.50f, 5.15f, 0.22f, 0.06f, 0.44f, 0.44f, TEXT("MetalDark"));         // Bankfuss rechts

	// 4) Schusssichere-Westen-Schrank an der Nordwand (X = 5.55, Y = 7.05) mit 4 Schutzwesten & Helmen
	ABox(5.55f, 7.26f, 1.12f, 2.10f, 0.06f, 2.24f, TEXT("MetalDark"));         // Rueckwand
	ABox(5.55f, 7.04f, 0.06f, 2.10f, 0.50f, 0.12f, TEXT("MetalDark"));         // Boden
	ABox(5.55f, 7.04f, 2.22f, 2.10f, 0.50f, 0.08f, TEXT("MetalDark"));         // Dach
	ABox(5.55f, 7.04f, 1.84f, 2.02f, 0.46f, 0.04f, TEXT("MetalDark"));         // Helmfach-Boden
	ABox(4.53f, 7.04f, 1.12f, 0.06f, 0.50f, 2.24f, TEXT("MetalDark"));         // Seitenwand West
	ABox(6.57f, 7.04f, 1.12f, 0.06f, 0.50f, 2.24f, TEXT("MetalDark"));         // Seitenwand Ost
	ABox(5.55f, 7.04f, 1.72f, 2.00f, 0.03f, 0.03f, TEXT("Metal"), false);      // Kleiderstange
	for (float VX : { 4.82f, 5.30f, 5.78f, 6.26f })
	{
		ABox(VX, 7.04f, 1.32f, 0.36f, 0.16f, 0.52f, TEXT("CarBlue"), false);    // Schusssichere Weste (Plate Carrier)
		ABox(VX, 6.95f, 1.36f, 0.28f, 0.04f, 0.34f, TEXT("CarBlack"), false);   // Front-Panzerplatte
		ABox(VX, 7.13f, 1.36f, 0.28f, 0.04f, 0.34f, TEXT("CarBlack"), false);   // Ruecken-Panzerplatte
		ABox(VX, 7.04f, 1.98f, 0.24f, 0.26f, 0.20f, TEXT("CarBlack"), false);   // Einsatzhelm oben
	}

	// 5) PC mit Wandhalterung an der Nordwand rechts neben dem Westenschrank (X = 7.08, Y = 7.26)
	ABox(7.08f, 7.28f, 1.48f, 0.14f, 0.03f, 0.16f, TEXT("MetalDark"), false);  // Wandplatte
	ABox(7.08f, 7.18f, 1.48f, 0.06f, 0.20f, 0.06f, TEXT("MetalDark"), false);  // Schwenkarm
	ABox(7.08f, 7.08f, 1.48f, 0.62f, 0.04f, 0.38f, TEXT("CarBlack"), false);   // Monitorgehaeuse
	ABox(7.08f, 7.055f, 1.48f, 0.56f, 0.01f, 0.32f, TEXT("GlassShop"), false); // Bildschirm leuchtend
	ABox(7.08f, 7.12f, 1.12f, 0.55f, 0.26f, 0.04f, TEXT("MetalDark"), false);  // Tastatur-Wandablage

	// 6) W.C.P.D. Logo an der Nordwand ueber dem Westenschrank (X = 5.55, Y = 7.28, Z = 2.78)
	ABox(5.55f, 7.28f, 2.78f, 1.55f, 0.05f, 0.72f, TEXT("CarBlue"), false);    // Blaues Wappenschild
	ABox(5.55f, 7.255f, 2.78f, 1.45f, 0.02f, 0.62f, TEXT("MetalDark"), false); // Innenrahmen
	Text(TEXT("W.C.P.D."), H.At(5.55f, 7.22f, 2.86f), -90.f, 28.f, FColor(235, 195, 65));
	Text(TEXT("WAFFENLAGER"), H.At(5.55f, 7.22f, 2.60f), -90.f, 14.f, FColor(230, 235, 245));

	const struct { const TCHAR* Id; float Y; } Rifles[] = { { TEXT("AK47"), 5.75f }, { TEXT("AR70"), 6.1f }, { TEXT("Tommy"), 6.45f }, { TEXT("M4"), 6.8f } };
	for (const auto& W : Rifles) { AddPickup(W.Id, H.At(10.65f, W.Y, 1.45f) + FVector(9.f, 0.f, 0.f), FRotator(90.f, 90.f, 0.f)); }   // senkrecht an der rechten Wand
	const struct { const TCHAR* Id; float X; } Pistols[] = { { TEXT("M1911"), 9.25f }, { TEXT("PolicePistol"), 9.7f }, { TEXT("MakarovPM"), 10.15f } };
	for (const auto& W : Pistols) { AddPickup(W.Id, H.At(W.X, 3.56f, 1.45f) + FVector(0.f, 8.f, 0.f), FRotator(0.f, 0.f, 0.f)); }      // an der Wand neben der Glasscheibe
	// Enes' Munition: Kiste, Patronenschachtel, lose Patronen (original, siehe Tools/blender/make_ammo.py)
	AddPickup(TEXT("AmmoBox"), H.At(10.25f, 4.25f, 0.12f) + FVector(0.f, 0.f, 15.5f), FRotator(0.f, 12.f, 0.f));
	AddPickup(TEXT("AmmoBox"), H.At(10.3f, 4.75f, 0.12f) + FVector(0.f, 0.f, 15.5f), FRotator(0.f, -8.f, 0.f));
	AddPickup(TEXT("ShellBox"), H.At(9.78f, 4.15f, 0.12f) + FVector(0.f, 0.f, 15.5f), FRotator(0.f, 200.f, 0.f));
	{
		// ein paar lose Patronen daneben (Originalmodelle)
		FRandomStream AR(1921);
		for (int32 k = 0; k < 9; ++k)
		{
			const bool bShell = k < 5;
			if (UStaticMeshComponent* L = PlaceMesh(bShell ? TEXT("/Game/WillowCity/Ammo/SM_Ammo_Shell.SM_Ammo_Shell") : TEXT("/Game/WillowCity/Ammo/SM_Ammo_Luger.SM_Ammo_Luger"), H.At(9.85f, 4.6f, 0.12f) + FVector(AR.FRandRange(-20.f, 20.f), AR.FRandRange(-18.f, 18.f), k == 1 ? 0.6f : (bShell ? 1.8f : 1.1f)), 0.f))
			{
				L->SetRelativeRotation(k == 1 ? FRotator::ZeroRotator : FRotator(90.f, AR.FRandRange(0.f, 360.f), 0.f)); L->SetCastShadow(false); L->SetCachedMaxDrawDistance(1800.f);
			}
		}
	}

	// Verstecke fuer USB-Sticks (frueher Fensterbank, Stufe und Anmeldung der alten Wache)
	AddHide(H.At(-8.9f, 0.8f, 0.01f), 0.f);      // hinter dem Empfang
	AddHide(H.At(0.f, 6.4f, 0.01f), 40.f);       // unter dem Treppenpodest
	AddHide(H.At(-10.2f, 6.8f, 0.01f), 15.f);    // Ecke im Besprechungsraum
	AddHide(H.At(3.9f, -8.2f, 0.f), 270.f);      // Terrasse hinter der Saeule
}

// ----------------------------------------------------------------------
// Enes' Stadt aus willow_city_complete.blend: alles unveraendert, nur aufgestellt.
// Die einfachen Doppel von W.C.P.D., Cafe und Markt bleiben weg, dort stehen seine genauen Einzelmodelle.
// ----------------------------------------------------------------------
void AWCWorld::ParkCar(const TCHAR* Name, const FVector& Pos, float Yaw)
{
	if (UStaticMeshComponent* C = PlaceMesh(*FString::Printf(TEXT("/Game/WillowCity/City/SM_Car_%s.SM_Car_%s"), Name, Name), Pos, Yaw))
	{
		C->SetCachedMaxDrawDistance(12000.f);
		const FVector X = C->GetStaticMesh()->GetBoundingBox().GetExtent();
		ColBox(Pos + FVector(0.f, 0.f, X.Z), X, Yaw);
	}
}

void AWCWorld::BuildNewCity()
{
	int32 Parts = 0, Doors = 0;
	auto Put = [&](const TCHAR* N, const FVector& Pos, float Yaw, bool bCollide, float Cull) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = PlaceMesh(*FString::Printf(TEXT("/Game/WillowCity/CityHouses/SM_%s.SM_%s"), N, N), Pos, Yaw);
		if (!C) { UE_LOG(LogTemp, Error, TEXT("WC_STADT Modell fehlt: %s"), N); return nullptr; }
		++Parts;
		C->SetCachedMaxDrawDistance(Cull);
		if (bCollide) { C->SetCollisionProfileName(TEXT("BlockAll")); }
		return C;
	};
	const FVector O = City(0.f, 0.f);
	Put(TEXT("Infra_Ground"), O, 0.f, true, 60000.f);
	if (UStaticMeshComponent* M = Put(TEXT("Infra_Marks"), O, 0.f, false, 14000.f)) { M->SetCastShadow(false); }
	Put(TEXT("Infra_Trees"), O, 0.f, true, 14000.f);
	Put(TEXT("Infra_Lamps"), O, 0.f, true, 14000.f);
	Put(TEXT("Park"), O, 0.f, true, 14000.f);

	// Haeuser: Standort und Drehung aus der Datei; Glastuer als bewegliches Blatt (Scharnier, Breite in Blender-Metern)
	struct FHaus { const TCHAR* N; float X, Y, Rot, HX, HY, HZ, W; };
	static const FHaus Haus[] = {
		{ TEXT("Rathaus"), -28, 22, 0, -1.16f, -7.38f, 0.48f, 2.32f }, { TEXT("Krankenhaus"), 28, 22, 0, -1.26f, -7.38f, 0.03f, 2.52f }, { TEXT("Feuerwehr"), -16, -28, 90, 0, 0, 0, 0 },
		{ TEXT("Willow_Schule"), 28, 65, 0, -1.06f, -6.38f, 0.03f, 2.12f }, { TEXT("Willow_Bank"), 74, 24, -90, 0.273f, -6.38f, 0.03f, 2.12f }, { TEXT("Tankstelle"), 74, -24, -90, 0.515f, -3.63f, 0.03f, 1.72f },
		{ TEXT("Apartment_West"), -74, 24, 90, -0.86f, -5.88f, 0.03f, 1.72f }, { TEXT("Apartment_South"), 28, -65, 180, -0.86f, -5.88f, 0.03f, 1.72f }, { TEXT("Stadthaus_West"), -74, -22, 90, 0.79f, -5.38f, 0.03f, 1.42f }, { TEXT("Stadthaus_South"), -28, -65, 180, 0.79f, -5.38f, 0.03f, 1.42f } };
	auto Local = [](const FHaus& H, float X, float Y, float Z) { const float R = FMath::DegreesToRadians(H.Rot); return City(H.X + X * FMath::Cos(R) - Y * FMath::Sin(R), H.Y + X * FMath::Sin(R) + Y * FMath::Cos(R), 0.16f + Z); };
	for (const FHaus& H : Haus)
	{
		Put(*FString::Printf(TEXT("Bld_%s"), H.N), City(H.X, H.Y, 0.16f), -H.Rot, true, 60000.f);
		if (H.W > 0.f)
		{
			USceneComponent* D = NewPart<USceneComponent>(TEXT("WCDoor"));
			D->SetRelativeLocation(Local(H, H.HX, H.HY, H.HZ));
			D->SetRelativeRotation(FRotator(0.f, -H.Rot, 0.f));
			D->SetRelativeScale3D(FVector(H.W, 0.05f, 2.24f));
			D->ComponentTags.Add(TEXT("WCDoorA-95"));
			D->ComponentTags.Add(FName(*FString::Printf(TEXT("WCDoorMCityHouses/SM_Bld_%s_Door"), H.N)));
			D->ComponentTags.Add(TEXT("WCDoorF100"));
			++Doors;
		}
	}
	// Licht in den Haeusern (Haus, Ort in Blender-Metern)
	struct FLi { int32 H; float X, Y, Z, Cd, R; };
	static const FLi Li[] = { { 0, -5.5f, 0, 3.9f, 26, 900 }, { 0, 5.5f, 0, 3.9f, 26, 900 }, { 0, 0, -3, 7.6f, 24, 900 }, { 1, -6, 0, 3.1f, 24, 850 }, { 1, 6, 0, 3.1f, 24, 850 }, { 1, 0, 0, 6.6f, 22, 1000 }, { 2, 0, 0, 3.7f, 22, 900 }, { 3, -5, 0, 3.2f, 22, 800 }, { 3, 5, 0, 3.2f, 22, 800 },
		{ 4, 0, 0, 3.f, 24, 900 }, { 4, 0, 0, 6.4f, 16, 800 }, { 5, 0, 0, 3.1f, 22, 700 }, { 5, 0, -8.5f, 4.0f, 34, 900 }, { 6, 0, 0, 2.8f, 16, 750 }, { 7, 0, 0, 2.8f, 16, 750 }, { 8, 0, 0, 2.9f, 15, 650 }, { 9, 0, 0, 2.9f, 15, 650 } };
	for (const FLi& L : Li) { if (UPointLightComponent* Pl = Point(Local(Haus[L.H], L.X, L.Y, L.Z), L.Cd, L.R, L.H == 1 || L.H == 5 ? 5200.f : 3800.f, false)) { Pl->ComponentTags.Add(TEXT("WCRoom")); } }
	// Schilder: ein wenig Licht von vorn (die Schrift selbst ist von Enes)
	Point(City(-28.f, 8.8f, 9.4f), 16.f, 900.f, 3400.f, false); Point(City(28.f, 6.6f, 5.4f), 12.f, 800.f, 5200.f, false); Point(City(-4.2f, -28.f, 5.6f), 12.f, 900.f, 3400.f, false); Point(City(28.f, 54.4f, 5.6f), 14.f, 900.f, 3400.f, false); Point(City(63.f, 25.5f, 4.4f), 16.f, 900.f, 3400.f, false); Point(City(58.f, -24.f, 5.2f), 10.f, 800.f, 3400.f, false);
	Point(FVector(3000.f, 900.f, 560.f), 24.f, 1200.f, 5200.f, false); // Schrift ueber dem Hallentor
	// Laternen der Stadt (Lampenkoepfe aus der Datei)
	for (float X : { -44.8f, -24.8f, -9.8f, 10.2f, 25.2f, 45.2f }) { for (float Y : { -7.2f, 7.2f }) { Point(City(X, Y, 4.5f), 42.f, 1300.f, 3000.f, false); } }
	for (float Y : { -35.f, -16.f, 16.f, 35.f }) { for (float X : { -7.2f, 7.2f }) { Point(City(X, Y, 4.5f), 42.f, 1300.f, 3000.f, false); } }

	// ---------- Strasse zur Kampfhalle am Stadtrand (Asphalt, Mittellinie und Laternen sind Enes' Teile)
	if (UStaticMeshComponent* A = Put(TEXT("Infra_Asphalt"), FVector(-22150.f, 0.f, 0.f), 0.f, true, 90000.f)) { A->SetRelativeScale3D(FVector(573.f / 184.f, 12.f / 156.f, 1.f)); }
	for (float X : { -42000.f, -24600.f, -7200.f }) { if (UStaticMeshComponent* D = Put(TEXT("Infra_Dashes"), FVector(X, 0.f, 0.f), 0.f, false, 30000.f)) { D->SetCastShadow(false); } }
	int32 k = 0;
	for (float X = -49000.f; X < 4000.f; X += 3800.f, ++k)
	{
		const float S = k % 2 ? 1.f : -1.f;
		Put(TEXT("Infra_Lamp1"), FVector(X, S * 720.f, 0.f), S > 0.f ? 90.f : -90.f, true, 14000.f);
		Point(FVector(X, S * 650.f, 440.f), 42.f, 1300.f, 3000.f, false);
	}
	// Vorplatz der Halle (das Land drumherum kommt aus BuildLand)
	Box(FVector(3000.f, 2750.f, WC_SW - 17.5f), FVector(4800.f, 4300.f, 35.f), TEXT("Paving"));
#if 0 // Geminis 12x-Map (Boden, Landstrassen, Waelder): ersetzt durch die grosse Map
	// Land und Vorplatz der Halle (12x groessere Map, Landstrassen & Waelder)
	Box(FVector(-30000.f, 0.f, -22.f), FVector(1200000.f, 1200000.f, 40.f), TEXT("ConcreteDark"));

	// Landstrassen in alle 4 Richtungen (0.5x duennere Breite = 700cm) + Leitplanken & Leitpfosten
	Box(FVector(78000.f, 0.f, -10.f), FVector(90000.f, 700.f, 20.f), TEXT("Asphalt"));
	Box(FVector(-106100.f, 0.f, -10.f), FVector(73800.f, 700.f, 20.f), TEXT("Asphalt")); // endet am Stadtrand (-69200), lag sonst gleich hoch auf dem Boulevard und flimmerte wie Wasser
	Box(FVector(0.f, 72000.f, -10.f), FVector(700.f, 90000.f, 20.f), TEXT("Asphalt"));
	Box(FVector(0.f, -72000.f, -10.f), FVector(700.f, 90000.f, 20.f), TEXT("Asphalt"));
	for (float Side : { -410.f, 410.f })
	{
		Box(FVector(78000.f, Side, 38.f), FVector(86000.f, 14.f, 65.f), TEXT("Metal"), 0.f, true);
		Box(FVector(Side, 72000.f, 38.f), FVector(14.f, 86000.f, 65.f), TEXT("Metal"), 0.f, true);
		Box(FVector(Side, -72000.f, 38.f), FVector(14.f, 86000.f, 65.f), TEXT("Metal"), 0.f, true);
	}
	for (int32 i = 0; i < 30; ++i)
	{
		const float RX = 36000.f + i * 2800.f;
		Box(FVector(RX, 0.f, 0.3f), FVector(320.f, 12.f, 0.6f), TEXT("Paint"), 0.f, false);
		Cyl(FVector(RX, 420.f, 45.f), 10.f, 90.f, TEXT("PlasticWhite"), FRotator::ZeroRotator, false);
		Cyl(FVector(RX, -420.f, 45.f), 10.f, 90.f, TEXT("PlasticWhite"), FRotator::ZeroRotator, false);
	}
	// Waelder rund um Willow City und entlang der Landstrassen
	FRandomStream ForestRng(1337);
	for (int32 t = 0; t < 180; ++t)
	{
		const float Ang = ForestRng.FRandRange(0.f, 2.f * PI);
		const float Dist = ForestRng.FRandRange(36000.f, 115000.f);
		const float TX = FMath::Cos(Ang) * Dist;
		const float TY = FMath::Sin(Ang) * Dist;
		if (FMath::Abs(TX) < 1200.f || FMath::Abs(TY) < 1200.f) { continue; }
		const float Sc = ForestRng.FRandRange(1.0f, 1.8f);
		Cyl(FVector(TX, TY, 160.f * Sc), 36.f * Sc, 320.f * Sc, TEXT("Wood"), FRotator::ZeroRotator, true);
		Box(FVector(TX, TY, 340.f * Sc), FVector(240.f * Sc, 240.f * Sc, 220.f * Sc), TEXT("MetalGreen"), ForestRng.FRandRange(0.f, 90.f), false);
		Box(FVector(TX, TY, 490.f * Sc), FVector(160.f * Sc, 160.f * Sc, 180.f * Sc), TEXT("MetalGreen"), ForestRng.FRandRange(0.f, 90.f), false);
	}

#endif
	// ---------- Geparkte Autos: Enes' Fahrzeuge an ihren Stellen aus der Datei, am Bordstein statt auf der Spur
	// Autos: nur Enes' Modelle, alle fahrbar (SpawnCars). Die Block-Autos der Stadtdatei werden nicht mehr aufgestellt.
	UE_LOG(LogTemp, Log, TEXT("WC_STADT %d Teile, %d Tueren"), Parts, Doors);
}

void AWCWorld::BuildVan(const FVector& Pos, float Yaw)
{
	// Lieferwagen im Retro-Stil: Fahrerhaus + Kastenaufbau
	const FRotator R(0.f, Yaw, 0.f);
	auto At = [&](float X, float Y, float Z) { return Pos + R.RotateVector(FVector(X, Y, Z)); };
	Box(At(-60, 0, 150), FVector(380, 200, 230), TEXT("CarWhite"), Yaw);
	Box(At(190, 0, 110), FVector(140, 196, 150), TEXT("CarWhite"), Yaw);
	BoxR(At(258, 0, 165), FVector(6, 180, 60), TEXT("GlassDark"), FRotator(-20.f, Yaw, 0.f), false);
	for (float SY : { -99.f, 99.f })
	{
		Box(At(195, SY, 160), FVector(90, 3, 50), TEXT("GlassDark"), Yaw, false);
		Box(At(262, SY * 0.72f, 70), FVector(4, 30, 16), TEXT("Headlight"), Yaw, false);
		Box(At(-252, SY * 0.8f, 80), FVector(4, 20, 30), TEXT("Taillight"), Yaw, false);
	}
	Box(At(263, 0, 40), FVector(10, 200, 26), TEXT("PlasticBlack"), Yaw, false);
	for (float X : { -170.f, 190.f })
	{
		for (float Y : { -88.f, 88.f })
		{
			Cyl(At(X, Y, 36), 72.f, 26.f, TEXT("Rubber"), FRotator(0.f, Yaw, 90.f), false);
		}
	}
	Text(TEXT("WILLOW DELIVERY"), At(-60, -101, 170), Yaw - 90.f, 28.f, FColor(40, 40, 50));
	Text(TEXT("WILLOW DELIVERY"), At(-60, 101, 170), Yaw + 90.f, 28.f, FColor(40, 40, 50));
}

bool AWCWorld::BuildPoliceModel(const FVector& Pos, float Yaw, bool bActive)
{
	UStaticMesh* PM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/WillowCity/Vehicles/SM_PoliceCar.SM_PoliceCar"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!PM)
	{
		return false;
	}
	UStaticMeshComponent* C = NewPart<UStaticMeshComponent>();
	C->SetStaticMesh(PM);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(true);
	const FBox Local = PM->GetBoundingBox();
	const FVector Ext = Local.GetSize();
	const bool bAlongY = Ext.Y > Ext.X;
	const float Len = FMath::Max(Ext.X, Ext.Y);
	const float Scale = 520.f / FMath::Max(Len, 1.f); // ca. 5,2 m lang
	const FRotator Rot(0.f, Yaw + (bAlongY ? 90.f : 0.f), 0.f);
	const FVector Center = Rot.RotateVector(Local.GetCenter() * Scale);
	C->SetRelativeScale3D(FVector(Scale));
	C->SetRelativeRotation(Rot);
	C->SetRelativeLocation(Pos - FVector(Center.X, Center.Y, 0.f) + FVector(0.f, 0.f, -Local.Min.Z * Scale));

	// Kollision als Kiste in Autogroesse (man kann aufs Dach klettern)
	const FRotator CarRot(0.f, Yaw, 0.f);
	const float Height = Ext.Z * Scale;
	const float Width = (bAlongY ? Ext.X : Ext.Y) * Scale;
	UBoxComponent* Col = NewPart<UBoxComponent>();
	Col->SetRelativeRotation(CarRot);
	Col->SetRelativeLocation(Pos + FVector(0.f, 0.f, Height * 0.45f));
	Col->SetBoxExtent(FVector(Len * Scale * 0.46f, Width * 0.42f, Height * 0.45f));
	Col->SetCollisionProfileName(TEXT("BlockAll"));
	Col->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Col->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); // Kofferraum und Inhalt bleiben anklickbar
	Col->SetHiddenInGame(true);

	// Blaulicht nur beim Einsatzwagen vor der Wache, geparkte Streifenwagen bleiben dunkel
	if (bActive)
	{
		// Kofferraum (Heck = -X des Modells): Klappe nach oben, darin liegt die M4
		const float L = Len * Scale;
		const float Deck = Height * 0.6f;
		const FVector Back = CarRot.RotateVector(FVector(-1.f, 0.f, 0.f));
		const FVector HingeP = Pos + Back * (L * 0.5f - 120.f) + FVector(0.f, 0.f, Deck + 3.f);
		Box(Pos + Back * (L * 0.5f - 65.f) + FVector(0.f, 0.f, Deck - 4.f), FVector(100.f, Width * 0.7f, 8.f), TEXT("PlasticBlack"), Yaw, false);
		AddDoor(HingeP, Yaw + 180.f, FVector(105.f, Width * 0.75f, 4.f), 5, 70.f, false, true);
		AddPickupM4(Pos + Back * (L * 0.5f - 65.f) + FVector(0.f, 0.f, Deck + 4.f), FRotator(0.f, Yaw + 90.f, 90.f));

		const FVector Side = CarRot.RotateVector(FVector(0.f, 1.f, 0.f));
		const FVector Roof = Pos + FVector(0.f, 0.f, Height - 4.f);
		AddPoliceFlashers(Roof - Side * 35.f, Roof + Side * 35.f, Yaw);
	}
	return true;
}

void AWCWorld::AddPoliceFlashers(const FVector& RedPos, const FVector& BluePos, float Yaw)
{
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bRed = i == 0;
		const FVector P = bRed ? RedPos : BluePos;
		UStaticMeshComponent* M = NewPart<UStaticMeshComponent>(bRed ? FName(TEXT("WCPoliceRedMesh")) : FName(TEXT("WCPoliceBlueMesh")));
		M->SetStaticMesh(CubeMesh);
		M->SetMaterial(0, Mat(bRed ? TEXT("PoliceRed") : TEXT("PoliceBlue")));
		M->SetRelativeLocation(P);
		M->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
		M->SetRelativeScale3D(FVector(0.16f, 0.22f, 0.07f));
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
		M->SetVisibility(false);
		// kleines, schwaches Licht (kein grosser Schein)
		UPointLightComponent* L = Point(P + FVector(0.f, 0.f, 15.f), 0.f, 450.f, 6500.f, false);
		L->SetUseTemperature(false);
		L->SetLightColor(bRed ? FLinearColor(1.f, 0.05f, 0.02f) : FLinearColor(0.05f, 0.2f, 1.f));
		L->ComponentTags.Add(bRed ? FName(TEXT("WCPoliceRed")) : FName(TEXT("WCPoliceBlue")));
		(bRed ? PoliceRed : PoliceBlue).Add(L);
		(bRed ? PoliceRedMesh : PoliceBlueMesh).Add(M);
	}
}

void AWCWorld::BuildCar(const FVector& Pos, float Yaw, FName BodyMat, bool bPolice)
{
	const bool bActivePolice = bPolice && FVector::Dist2D(Pos, FVector(-3250.f, 500.f, 0.f)) < 50.f;
	if (bPolice && BuildPoliceModel(Pos, Yaw, bActivePolice))
	{
		return;
	}
	const FRotator R(0.f, Yaw, 0.f);
	auto At = [&](float X, float Y, float Z) { return Pos + R.RotateVector(FVector(X, Y, Z)); };

	// Unterbau (dunkel, Radkaesten), Karosserie, Motorhaube und Kofferraum leicht geneigt
	Box(At(0, 0, 32), FVector(400, 150, 26), TEXT("Rubber"), Yaw, false);
	Box(At(0, 0, 62), FVector(450, 182, 46), BodyMat, Yaw);
	BoxR(At(160, 0, 88), FVector(140, 178, 10), BodyMat, FRotator(-5.f, Yaw, 0.f), false);
	BoxR(At(-180, 0, 89), FVector(100, 178, 10), BodyMat, FRotator(4.f, Yaw, 0.f), false);
	// Kabine: Scheiben, schraege Front- und Heckscheibe, Dach, Saeulen
	Box(At(-35, 0, 112), FVector(190, 160, 44), TEXT("GlassDark"), Yaw);
	BoxR(At(77, 0, 110), FVector(70, 158, 4), TEXT("GlassDark"), FRotator(-38.f, Yaw, 0.f), false);
	BoxR(At(-145, 0, 110), FVector(55, 158, 4), TEXT("GlassDark"), FRotator(45.f, Yaw, 0.f), false);
	Box(At(-35, 0, 136), FVector(200, 158, 6), bPolice ? FName(TEXT("CarWhite")) : BodyMat, Yaw, false);
	for (float SY : { -79.f, 79.f })
	{
		Box(At(-35, SY, 112), FVector(8, 4, 44), BodyMat, Yaw, false);
	}
	// Stossstangen, Kennzeichen, Lichter, Spiegel
	Box(At(231, 0, 46), FVector(16, 186, 22), TEXT("PlasticBlack"), Yaw, false);
	Box(At(-231, 0, 46), FVector(16, 186, 22), TEXT("PlasticBlack"), Yaw, false);
	Box(At(240, 0, 48), FVector(2, 52, 12), TEXT("Paint"), Yaw, false);
	Box(At(-240, 0, 48), FVector(2, 52, 12), TEXT("Paint"), Yaw, false);
	for (float SY : { -68.f, 68.f })
	{
		Box(At(226, SY, 70), FVector(6, 36, 12), TEXT("Headlight"), Yaw, false);
		Box(At(-226, SY, 72), FVector(6, 34, 12), TEXT("Taillight"), Yaw, false);
		Box(At(55, SY * 1.4f, 100), FVector(16, 14, 10), BodyMat, Yaw, false);
	}
	// Raeder mit Felgen
	for (float X : { -145.f, 145.f })
	{
		for (float Y : { -80.f, 80.f })
		{
			Cyl(At(X, Y, 33), 66.f, 24.f, TEXT("Rubber"), FRotator(0.f, Yaw, 90.f), false);
			Cyl(At(X, Y * 1.16f, 33), 40.f, 2.f, TEXT("Chrome"), FRotator(0.f, Yaw, 90.f), false);
		}
	}
	if (bPolice)
	{
		Box(At(10, 0, 62), FVector(200, 184, 30), TEXT("CarWhite"), Yaw, false);
		Text(TEXT("W.C.P.D."), At(10, -93, 62), Yaw - 90.f, 22.f, FColor(20, 30, 80));
		Text(TEXT("W.C.P.D."), At(10, 93, 62), Yaw + 90.f, 22.f, FColor(20, 30, 80));
		Box(At(-35, 0, 143), FVector(26, 120, 8), TEXT("PlasticBlack"), Yaw, false);
		Box(At(-35, -30, 149), FVector(24, 50, 8), TEXT("TrafficOff"), Yaw, false);
		Box(At(-35, 30, 149), FVector(24, 50, 8), TEXT("TrafficOff"), Yaw, false);
		if (bActivePolice)
		{
			AddPoliceFlashers(At(-35, -30, 156), At(-35, 30, 156), Yaw);
		}
	}
}

void AWCWorld::BuildProps()
{
	// Streifenwagen vor der Wache, Wrack, geparkte Autos
	BuildCar(FVector(-3250, 500, 0), 0.f, TEXT("CarBlack"), true); // hinter dem fahrbaren Streifenwagen, sonst faehrt man beim Start auf
	BuildCar(FVector(2400, -560, 0), 3.f, TEXT("CarRust"), false);
	BuildCar(FVector(-4300, 520, 0), 180.f, TEXT("CarBlue"), false);
	BuildCar(FVector(-5000, -520, 0), 0.f, TEXT("CarGray"), false);
	BuildCar(FVector(4300, 520, 0), 180.f, TEXT("CarRed"), false);
	BuildCar(FVector(5600, -520, 0), 2.f, TEXT("CarWhite"), false);

	// Container (Muell) neben der Halle - man kann draufklettern
	Box(FVector(1020, 1700, WC_SW + 65.f), FVector(200, 110, 130), TEXT("MetalGreen"));
	Box(FVector(1020, 1700, WC_SW + 132.f), FVector(206, 116, 5), TEXT("MetalGreen"));
	Box(FVector(1020, 1643, WC_SW + 110.f), FVector(210, 6, 10), TEXT("MetalDark"), 0.f, false);

	// Kisten draussen: grosse Kiste, darauf eine kleinere (zweimal klettern)
	Box(FVector(5000, 1650, WC_SW + 55.f), FVector(200, 200, 110), TEXT("Crate"));
	Box(FVector(5045, 1695, WC_SW + 110.f + 50.f), FVector(100, 100, 100), TEXT("Crate"));
	Box(FVector(4870, 1820, WC_SW + 8.f), FVector(120, 100, 16), TEXT("Wood"), 12.f); // Palette

	// Betonsperren auf der Strasse
	Box(FVector(-3500, 12, 40), FVector(300, 60, 80), TEXT("Concrete"), 4.f);
	Box(FVector(-3180, -12, 40), FVector(300, 60, 80), TEXT("Concrete"), -6.f);

	// Baenke auf dem suedlichen Gehweg
	for (float X : { -2000.f, 3400.f }) // 2500 war mitten auf der Cafe-Terrasse
	{
		const float Y = -1050.f;
		Box(FVector(X, Y, WC_SW + 45.f), FVector(180, 45, 5), TEXT("Wood"));
		Box(FVector(X, Y - 20.f, WC_SW + 75.f), FVector(180, 5, 35), TEXT("Wood"));
		Box(FVector(X - 80.f, Y, WC_SW + 22.f), FVector(6, 40, 44), TEXT("MetalDark"), 0.f, false);
		Box(FVector(X + 80.f, Y, WC_SW + 22.f), FVector(6, 40, 44), TEXT("MetalDark"), 0.f, false);
	}

	// Muelltonne, Hydrant
	Cyl(FVector(650, 1150, WC_SW + 45.f), 55.f, 90.f, TEXT("MetalDark"));
	Cyl(FVector(650, 1150, WC_SW + 92.f), 60.f, 6.f, TEXT("MetalDark"), FRotator::ZeroRotator, false);
	Cyl(FVector(600, -1080, WC_SW + 35.f), 22.f, 70.f, TEXT("PaintRed"));
	Cyl(FVector(600, -1080, WC_SW + 72.f), 26.f, 8.f, TEXT("PaintRed"), FRotator::ZeroRotator, false);

	// Lieferwagen wie im Referenzvideo, einer vor dem Willow Mart
	BuildVan(FVector(1900, -540, 0), 180.f);
	BuildVan(FVector(-6200, 540, 0), 0.f);
	BuildVan(FVector(8000 + 540, -3500, 0), 90.f); // stand vorher in einem Haus

	// Geparkte Autos an den Strassen in der Naehe der Mitte
	static const TCHAR* CarMats[] = { TEXT("CarBlack"), TEXT("CarBlue"), TEXT("CarGray"), TEXT("CarRed"), TEXT("CarWhite"), TEXT("CarRust") };
	FRandomStream CR(777);
	for (float Y : GLongY)
	{
		for (float X = -16000.f; X < 16000.f; X += CR.FRandRange(900.f, 2600.f))
		{
			if (NearCross(X, 1700.f) || !IsNear(X, Y) || (Y == 0.f && FMath::Abs(X) < 7000.f)) { continue; }
			if (CR.FRand() < 0.45f) { continue; }
			const float Side = CR.FRand() < 0.5f ? 1.f : -1.f;
			BuildCar(FVector(X, Y + Side * 550.f, 0.f), (Side > 0.f ? 180.f : 0.f) + CR.FRandRange(-4.f, 4.f), CarMats[CR.RandRange(0, 5)], CR.FRand() < 0.06f);
		}
	}
	for (float X : GCrossX)
	{
		for (float Y = -16000.f; Y < 16000.f; Y += CR.FRandRange(1200.f, 3000.f))
		{
			if (NearLong(Y, 1700.f) || !IsNear(X, Y) || CR.FRand() < 0.5f) { continue; }
			const float Side = CR.FRand() < 0.5f ? 1.f : -1.f;
			BuildCar(FVector(X + Side * 550.f, Y, 0.f), (Side > 0.f ? -90.f : 90.f) + CR.FRandRange(-4.f, 4.f), CarMats[CR.RandRange(0, 5)], false);
		}
	}

	BuildStreetDetails();
}

void AWCWorld::BuildStreetDetails()
{
	FRandomStream R(4242);

	// Pfuetzen (spiegeln Laternen und Blaulicht)
	for (int32 i = 0; i < 18; ++i)
	{
		const float X = R.FRandRange(-6500.f, 6500.f);
		const float Y = R.FRand() < 0.75f ? R.FRandRange(-600.f, 600.f) : R.FRandRange(760.f, 1150.f) * (R.FRand() < 0.5f ? -1.f : 1.f);
		const float Z = FMath::Abs(Y) > 700.f ? WC_SW + 0.25f : 0.25f;
		const float SX = R.FRandRange(90.f, 320.f);
		Box(FVector(X, Y, Z), FVector(SX, SX * R.FRandRange(0.35f, 0.8f), 0.4f), TEXT("Puddle"), R.FRandRange(0.f, 180.f), false);
		Box(FVector(X + SX * 0.3f, Y + 20.f, Z), FVector(SX * 0.45f, SX * 0.3f, 0.4f), TEXT("Puddle"), R.FRandRange(0.f, 180.f), false);
	}

	// Gullys am Bordstein, Kanaldeckel
	for (float X = -6600.f; X < 6600.f; X += 1400.f)
	{
		Box(FVector(X, 688, 0.3f), FVector(80, 28, 0.6f), TEXT("Grate"), 0.f, false);
		Box(FVector(X + 600.f, -688, 0.3f), FVector(80, 28, 0.6f), TEXT("Grate"), 0.f, false);
	}
	for (float X : { -5200.f, -2400.f, 300.f, 3100.f, 6000.f })
	{
		Cyl(FVector(X, R.FRandRange(-300.f, 300.f), 0.4f), 70.f, 0.8f, TEXT("MetalDark"), FRotator::ZeroRotator, false);
	}

	// Ampeln am Zebrastreifen
	for (float Side : { -1.f, 1.f })
	{
		const float Y = Side * 760.f;
		Cyl(FVector(-1830, Y, WC_SW + 200.f), 12.f, 400.f, TEXT("MetalDark"));
		Box(FVector(-1830, Y - Side * 14.f, WC_SW + 360.f), FVector(30, 22, 80), TEXT("PlasticBlack"), 0.f, false);
		Cyl(FVector(-1830, Y - Side * 26.f, WC_SW + 384.f), 16.f, 2.f, TEXT("TrafficRed"), FRotator(90.f, 90.f, 0.f), false);
		Cyl(FVector(-1830, Y - Side * 26.f, WC_SW + 360.f), 16.f, 2.f, TEXT("TrafficOff"), FRotator(90.f, 90.f, 0.f), false);
		Cyl(FVector(-1830, Y - Side * 26.f, WC_SW + 336.f), 16.f, 2.f, TEXT("TrafficOff"), FRotator(90.f, 90.f, 0.f), false);
	}

	// Strassenschilder
	for (float X : { -3900.f, 900.f, 4600.f })
	{
		Cyl(FVector(X, 760, WC_SW + 140.f), 7.f, 280.f, TEXT("Metal"), FRotator::ZeroRotator, true);
		Box(FVector(X, 760, WC_SW + 285.f), FVector(110, 3, 26), TEXT("SignGreen"), 0.f, false);
		Text(TEXT("WILLOW AVE"), FVector(X, 757, WC_SW + 285.f), -90.f, 14.f, FColor(240, 240, 240));
	}

	// Stromkasten, Briefkasten
	Box(FVector(-4100, 1120, WC_SW + 60.f), FVector(70, 35, 120), TEXT("MetalGreen"));
	Box(FVector(3300, -1140, WC_SW + 55.f), FVector(45, 40, 110), TEXT("MailYellow"));

	// Muellsaecke an den Hauswaenden und Papier auf dem Boden
	for (int32 i = 0; i < 9; ++i)
	{
		const bool bNorth = R.FRand() < 0.5f;
		const float X = R.FRandRange(-6500.f, 6500.f);
		if (bNorth && X > -2950.f && X < 5100.f) { continue; } // vor Wache und Halle nicht
		if (!bNorth && X > 0.f && X < 3150.f) { continue; }  // nicht vor Markt und Cafe
		const float Y = bNorth ? 1250.f : -1250.f;
		for (int32 k = 0; k < 3 + R.RandRange(0, 3); ++k)
		{
			const float S = R.FRandRange(45.f, 70.f);
			Ism(SphereMesh, TEXT("TrashBag"), false)->AddInstance(FTransform(FRotator(R.FRandRange(-20.f, 20.f), R.FRandRange(0.f, 360.f), 0.f),
				FVector(X + R.FRandRange(-90.f, 90.f), Y - (bNorth ? 1.f : -1.f) * R.FRandRange(10.f, 60.f), WC_SW + S * 0.35f), FVector(S, S * 0.85f, S * 0.75f) / 100.f), false);
		}
	}
	for (int32 i = 0; i < 70; ++i)
	{
		const float Y = R.FRandRange(-1150.f, 1150.f);
		const float Z = FMath::Abs(Y) > 712.f ? WC_SW + 0.3f : 0.3f;
		Box(FVector(R.FRandRange(-6500.f, 6500.f), Y, Z), FVector(R.FRandRange(10.f, 28.f), R.FRandRange(8.f, 20.f), 0.3f), R.FRand() < 0.7f ? FName(TEXT("Paper")) : FName(TEXT("Leaf")), R.FRandRange(0.f, 180.f), false);
	}
}

// fuer WCDay.cpp
template USkyLightComponent* AWCWorld::NewPart<USkyLightComponent>(const FName&);
template UStaticMeshComponent* AWCWorld::NewPart<UStaticMeshComponent>(const FName&);
template UHierarchicalInstancedStaticMeshComponent* AWCWorld::NewPart<UHierarchicalInstancedStaticMeshComponent>(const FName&);
template UBoxComponent* AWCWorld::NewPart<UBoxComponent>(const FName&);
template USceneComponent* AWCWorld::NewPart<USceneComponent>(const FName&);
template UPointLightComponent* AWCWorld::NewPart<UPointLightComponent>(const FName&);
