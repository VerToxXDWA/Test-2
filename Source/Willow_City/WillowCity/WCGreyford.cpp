// Willow City auf Greyford: Hauptwelt (siehe WCGreyford.h)

#include "WCGreyford.h"
#include "WCOrte.h"
#include "WCOrt.h"
#include "WCLife.h"
#include "WCNpc.h"
#include "WCCar.h"
#include "WCUsbStick.h"
#include "WCGameState.h"
#include "WCLandVerkehr.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformTime.h"

AWCGreyford::AWCGreyford()
{
	NumSticks = 10;
}

const TArray<FString>& AWCGreyford::Daten()
{
	static TArray<FString> L; static bool bDone = false;
	if (!bDone)
	{
		bDone = true;
		const FString Path = FPaths::ProjectContentDir() / TEXT("WillowCity/LandData/greyford.txt");
		if (!FFileHelper::LoadFileToStringArray(L, *Path)) { UE_LOG(LogTemp, Error, TEXT("WC_GREYFORD Datei fehlt: %s"), *Path); }
	}
	return L;
}

void AWCGreyford::OnConstruction(const FTransform& Transform)
{
	AActor::OnConstruction(Transform);
	TArray<UActorComponent*> Old;
	GetComponents(Old);
	for (UActorComponent* C : Old) { if (C && C->ComponentHasTag(TEXT("WCGen"))) { C->DestroyComponent(); } }
	IsmCache.Reset(); MatCache.Reset(); ZParts.Reset(); ZLevels.Reset(); ZLights.Reset(); ZLightLv.Reset(); ZIndex.Reset(); ZShown = -1;
	if (!CubeMesh || !CylinderMesh || !SphereMesh) { return; }
	BuildEnvironment();
	// Himmelskuppel: in Willow 4,5 km Halbmesser um die alte Stadt; Greyfords Land reicht ~20 km weit -> groessere Kuppel um Greyford,
	// sonst sieht man auf den Landstrassen von aussen auf die Kuppel (schwarzer Himmel)
	{
		TInlineComponentArray<UStaticMeshComponent*> Sm(this);
		for (UStaticMeshComponent* C : Sm) { if (C && C->ComponentHasTag(TEXT("WCSky"))) { C->SetRelativeLocation(WCOrte::G(0.f, 0.f) - GetActorLocation()); C->SetRelativeScale3D(FVector(62000.f)); } }
	}
	// Zerstoerung (Stufe 1-3 mit der Story): Brand in Greyfords Haeusern, Rauch, Wracks; Zeilen in Greyford-Metern
	int32 Nz = 0;
	for (const FString& Ln : Daten())
	{
		if (!Ln.StartsWith(TEXT("Z"))) { continue; }
		TArray<FString> A; Ln.ParseIntoArrayWS(A);
		if (A.Num() >= 7) { AddZerst(A); ++Nz; }
	}
	UE_LOG(LogTemp, Log, TEXT("WC_GREYFORD Himmel und %d Zerstoerungs-Zeilen gebaut"), Nz);
}

void AWCGreyford::BeginPlay()
{
	OnConstruction(GetActorTransform());   // gekochte Spiele bauen beim Start
	AActor::BeginPlay();
	Budget.Reset();
	BeginDay();
	if (HasAuthority())
	{
		GetWorld()->SpawnActor<AWCLandVerkehr>(AWCLandVerkehr::StaticClass(), FTransform::Identity);
		AutosParken();
		Passanten();
	}
	UE_LOG(LogTemp, Log, TEXT("WC_GREYFORD Willow City auf Greyford gestartet"));
}

void AWCGreyford::Tick(float DeltaSeconds)
{
	AActor::Tick(DeltaSeconds);
	TickDay(DeltaSeconds);
	TickZerst(DeltaSeconds);
	if (HasAuthority())
	{
		TickNpcDoors(DeltaSeconds);
		if (!bSticks) { bSticks = true; Sticks(); }   // erst wenn alle Orte gebaut sind (ihre Verstecke)
	}
}

// Enes' Autos am Strassenrand (Plaetze aus greyford.txt), die zwei Streifenwagen vor der Wache wie frueher
void AWCGreyford::AutosParken()
{
	struct FP { int32 M; FVector P; float Yaw; };
	TArray<FP> Park;
	for (const float X : { -30.f, -40.f }) { const FVector A = AWCWorld::City(X, -5.f); Park.Add({ 0, WCOrte::Map(A), WCOrte::MapYaw(A, 0.f) }); }
	for (const FString& Ln : Daten())
	{
		if (!Ln.StartsWith(TEXT("C "))) { continue; }
		TArray<FString> A; Ln.ParseIntoArrayWS(A); if (A.Num() < 5) { continue; }
		Park.Add({ FCString::Atoi(*A[1]), WCOrte::G(FCString::Atof(*A[2]), FCString::Atof(*A[3])), -FCString::Atof(*A[4]) });
	}
	int32 N = 0;
	for (const FP& K : Park)
	{
		const FTransform T(FRotator(0.f, K.Yaw, 0.f), K.P + FVector(0.f, 0.f, 90.f));
		AWCCar* C = GetWorld()->SpawnActorDeferred<AWCCar>(AWCCar::StaticClass(), T, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!C) { continue; }
		C->Model = (uint8)K.M; C->FinishSpawning(T); C->Settle(); ++N;
	}
	UE_LOG(LogTemp, Log, TEXT("WC_AUTO %d fahrbare Wagen (Greyford)"), N);
}

void AWCGreyford::Passanten()
{
#if PLATFORM_IOS || PLATFORM_ANDROID
	const int32 Walkers = NumPedestriansMobile;
#else
	const int32 Walkers = NumPedestrians;
#endif
	const FWCLife& G = FWCLife::Get();
	int32 N = 0;
	for (int32 k = 0; k < Walkers; ++k)
	{
		const int32 Node = G.RandomNode(WCA_Street); if (!G.Nodes.IsValidIndex(Node)) { break; }
		const FTransform W(FRotator(0.f, FMath::FRandRange(-180.f, 180.f), 0.f), G.Nodes[Node].P + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-30.f, 30.f), 97.f));
		if (AWCNpc* Np = GetWorld()->SpawnActorDeferred<AWCNpc>(AWCNpc::StaticClass(), W, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Np->Variant = k % 2; Np->Life = 2; Np->FinishSpawning(W); ++N;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("WC_GREYFORD %d Passanten"), N);
}

void AWCGreyford::Sticks()
{
	// Verstecke: Arena und Haeuser der alten Liste (an ihren neuen Platz verschoben) und die Verstecke der Orte selbst
	TArray<FTransform> Spots, Alt;
	GetHideSpots(Alt);
	for (const FTransform& T : Alt) { const int32 i = WCOrte::Finde(T.GetLocation()); if (i >= 0) { Spots.Add(T * WCOrte::Transform(i)); } }
	for (TActorIterator<AWCOrt> It(GetWorld()); It; ++It)
	{
		TArray<USceneComponent*> Comps; It->GetComponents(Comps);
		for (USceneComponent* C : Comps) { if (C && C->ComponentHasTag(TEXT("WCHide"))) { Spots.Add(C->GetRelativeTransform() * It->GetActorTransform()); } }
	}
	FRandomStream R((int32)(FPlatformTime::Cycles() & 0x7fffffff));
	for (int32 i = Spots.Num() - 1; i > 0; --i) { Spots.Swap(i, R.RandRange(0, i)); }
	// dieselben Dateien wie in der alten Stadt (WCWorld.cpp, GStickFiles), in gemischter Reihenfolge
	static const TCHAR* Files[] = {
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
	const int32 Count = FMath::Clamp(NumSticks, 0, Spots.Num());
	TArray<int32> F; for (int32 i = 0; i < (int32)UE_ARRAY_COUNT(Files); ++i) { F.Add(i); }
	for (int32 i = F.Num() - 1; i > 0; --i) { F.Swap(i, R.RandRange(0, i)); }
	for (int32 i = 0; i < Count; ++i)
	{
		AWCUsbStick* Stick = GetWorld()->SpawnActorDeferred<AWCUsbStick>(AWCUsbStick::StaticClass(), Spots[i], this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Stick) { Stick->FileText = Files[F[i % F.Num()]]; Stick->ColorIndex = R.RandRange(0, 3); Stick->FinishSpawning(Spots[i]); }
	}
	if (AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>()) { GS->SticksTotal += Count; }
	UE_LOG(LogTemp, Log, TEXT("Willow City: %d USB-Sticks versteckt (aus %d Verstecken, Greyford)"), Count, Spots.Num());
}
