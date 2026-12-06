// Willow City: Wetter, neuer Look und Grafik-Stufen (siehe WCWetter.h).
// Der Server waehlt das Wetter und die Ueberblendung (Serverzeit), jeder Rechner zeigt es gleich an.
// Billig fuers iPhone: Regen sind zwei Zylinder mit einem durchsichtigen Material um die Kamera, keine Partikel;
// nasse Strassen ueber eine Material-Parameter-Sammlung (Naesse), die die Stadt- und Landmaterialien lesen.

#include "WCWetter.h"
#include "WCWorld.h"
#include "WCGameState.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Scalability.h"

static TAutoConsoleVariable<int32> CVarWCWetter(TEXT("wc.Wetter"), -1, TEXT("Willow City: Wetter -1 Zufaellig, 0 Klar, 1 Nebel, 2 Regen. Gilt beim Gastgeber."));
static TAutoConsoleVariable<int32> CVarWCNeuerLook(TEXT("wc.NeuerLook"), 1, TEXT("Willow City: 1 = neuer Look mit Wetter, 0 = Bild wie vorher (zum Vergleichen)."));
static TAutoConsoleVariable<int32> CVarWCStil(TEXT("wc.Stil"), 1, TEXT("Willow City: 1 = Nebelstadt (Enes' Vorlage: trueb, neblig, nass, matte Farben), 0 = heller Look."));
static TAutoConsoleVariable<float> CVarWCStilNebel(TEXT("wc.StilNebel"), 0.5f, TEXT("Willow City: Dichte des Bodennebels bei dichtem Nebel (Stil Nebelstadt); bei leichtem Nebel, Regen und klarem Wetter entsprechend weniger."));
static TAutoConsoleVariable<float> CVarWCStilFalloff(TEXT("wc.StilFalloff"), 0.6f, TEXT("Willow City: Hoehen-Abfall des Bodennebels (0.6 = ueber etwa 40 m nur noch duenner Dunst)."));
static TAutoConsoleVariable<int32> CVarWCWetterTest(TEXT("wc.WetterTest"), -1, TEXT("Willow City: Wetter fest zum Testen: 0 Klar, 1 Bewoelkt, 2 leichter Nebel, 3 dichter Nebel, 4 Regen, 5 Regen und Nebel (-1 aus)."));

struct FWCTyp { float Wolken, Nebel, Regen; };
static const FWCTyp GTyp[] = { { 0.12f, 1.f, 0.f }, { 0.72f, 1.4f, 0.f }, { 0.5f, 3.2f, 0.f }, { 0.82f, 8.f, 0.f }, { 0.96f, 1.9f, 1.f }, { 1.f, 5.f, 0.85f } };
static const TCHAR* GTypName[] = { TEXT("Klar"), TEXT("Bewoelkt"), TEXT("Leichter Nebel"), TEXT("Dichter Nebel"), TEXT("Regen"), TEXT("Regen und Nebel") };
static int32 GWCGrafik = -1;

AWCWetter::AWCWetter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(2.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AWCWetter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCWetter, Von); DOREPLIFETIME(AWCWetter, Nach); DOREPLIFETIME(AWCWetter, VonSt); DOREPLIFETIME(AWCWetter, NachSt); DOREPLIFETIME(AWCWetter, Start); DOREPLIFETIME(AWCWetter, Dauer);
}

AWCWetter* AWCWetter::Find(const UWorld* World)
{
	if (!World) { return nullptr; }
	for (TActorIterator<AWCWetter> It(const_cast<UWorld*>(World)); It; ++It) { return *It; }
	return nullptr;
}

FWCWetterLage AWCWetter::LageIn(const UWorld* World)
{
	const AWCWetter* W = CVarWCNeuerLook.GetValueOnGameThread() > 0 ? Find(World) : nullptr;
	return W ? W->Cur : FWCWetterLage();
}

bool AWCWetter::StilAn() { return CVarWCNeuerLook.GetValueOnGameThread() > 0 && CVarWCStil.GetValueOnGameThread() > 0; }

const TCHAR* AWCWetter::TypName(int32 Typ) { return GTypName[FMath::Clamp(Typ, 0, 5)]; }

float AWCWetter::Jetzt() const
{
	const AGameStateBase* GS = GetWorld()->GetGameState();
	return GS ? (float)GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

void AWCWetter::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) { return; }
	Mpc = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/WillowCity/Wetter/MPC_WC_Wetter.MPC_WC_Wetter"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Rm = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Wetter/M_WC_Regen.M_WC_Regen"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	auto Make = [&](float R, float H) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetupAttachment(RootComponent); M->SetStaticMesh(Cyl); if (Rm) { M->SetMaterial(0, Rm); }
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->bNeverDistanceCull = true; M->SetVisibility(false);
		M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); M->SetWorldScale3D(FVector(R / 50.f, R / 50.f, H / 100.f));
		M->RegisterComponent(); return M;
	};
	if (Cyl && Rm) { RegenNah = Make(450.f, 3000.f); RegenFern = Make(1500.f, 4000.f); }
	Look = NewObject<UPostProcessComponent>(this); Look->SetupAttachment(RootComponent); Look->bUnbound = true; Look->Priority = 2.f; Look->RegisterComponent();
	UE_LOG(LogTemp, Log, TEXT("WC_WETTER bereit (Regen %s, Sammlung %s)"), RegenNah ? TEXT("ja") : TEXT("nein"), Mpc ? TEXT("ja") : TEXT("nein"));
}

void AWCWetter::Wechsel(int32 Typ, float Sekunden, float Staerke)
{
	Von = Nach; VonSt = NachSt; Nach = (uint8)FMath::Clamp(Typ, 0, 5); NachSt = Staerke; Start = Jetzt(); Dauer = FMath::Max(0.01f, Sekunden);
	UE_LOG(LogTemp, Log, TEXT("WC_WETTER Wechsel zu %s (Staerke %.2f, %.0f s)"), GTypName[Nach], Staerke, Sekunden);
}

void AWCWetter::TickServer(float Dt)
{
	const int32 Test = CVarWCWetterTest.GetValueOnGameThread();
	if (Test != LetzterTest)
	{
		LetzterTest = Test;
		if (Test >= 0) { Wechsel(Test, 0.01f, 1.f); Von = Nach; return; }
		LetzterModus = -98;
	}
	if (Test >= 0) { return; }
	const int32 Modus = CVarWCWetter.GetValueOnGameThread();
	const bool bErst = LetzterModus == -99;
	if (Modus != LetzterModus) { LetzterModus = Modus; Naechste = Jetzt(); }
	if (Jetzt() < Naechste) { return; }
	int32 T = 0;
	if (Modus == 0) { T = 0; }
	else if (Modus == 1) { T = FMath::FRand() < 0.6f ? 2 : 3; }
	else if (Modus == 2) { T = FMath::FRand() < 0.6f ? 4 : 5; }
	else if (StilAn()) { const float R = FMath::FRand() * 100.f; T = R < 26.f ? 0 : (R < 44.f ? 1 : (R < 62.f ? 2 : (R < 76.f ? 3 : (R < 90.f ? 4 : 5)))); }   // Nebelstadt: Nebel oefter, aber auch klare Tage
	else { const float R = FMath::FRand() * 100.f; T = R < 34.f ? 0 : (R < 56.f ? 1 : (R < 70.f ? 2 : (R < 78.f ? 3 : (R < 92.f ? 4 : 5)))); }
	Wechsel(T, bErst ? 0.01f : FMath::FRandRange(60.f, 100.f), Modus == 0 ? 1.f : FMath::FRandRange(0.75f, 1.3f));
	if (bErst) { Von = Nach; VonSt = NachSt; }
	Naechste = Jetzt() + FMath::FRandRange(240.f, 540.f);
}

void AWCWetter::Tick(float Dt)
{
	Super::Tick(Dt);
	if (HasAuthority()) { TickServer(Dt); }
	// Lage aus Von/Nach und Serverzeit (auf allen Rechnern gleich)
	const float A = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((Jetzt() - Start) / FMath::Max(0.01f, Dauer), 0.f, 1.f));
	auto Get = [](int32 T, float S) { FWCTyp t = GTyp[FMath::Clamp(T, 0, 5)]; t.Nebel = 1.f + (t.Nebel - 1.f) * S; t.Wolken = FMath::Clamp(t.Wolken * (0.85f + 0.15f * S), 0.f, 1.f); t.Regen = FMath::Clamp(t.Regen * S, 0.f, 1.f); return t; };
	const FWCTyp V = Get(Von, VonSt), N = Get(Nach, NachSt);
	Cur.Wolken = FMath::Lerp(V.Wolken, N.Wolken, A); Cur.Nebel = FMath::Lerp(V.Nebel, N.Nebel, A); Cur.Regen = FMath::Lerp(V.Regen, N.Regen, A);
	// Strassen werden im Regen nass und trocknen danach langsam (etwa 5 Minuten); im Test sofort
	if (CVarWCWetterTest.GetValueOnGameThread() >= 0 || Dauer <= 0.02f) { Cur.Naesse = Cur.Regen > 0.1f ? 1.f : 0.f; }
	else if (Cur.Regen > 0.15f) { Cur.Naesse = FMath::Min(1.f, Cur.Naesse + Dt * Cur.Regen / 45.f); }
	else { Cur.Naesse = FMath::Max(0.f, Cur.Naesse - Dt / 300.f); }
	// Stil Nebelstadt: Himmel etwas trueber; der Nebel kommt und geht mit dem Wetter (Bodennebel in TickBild)
	if (StilAn()) { Cur.Wolken = FMath::Max(Cur.Wolken, 0.4f); }
	if (GetNetMode() != NM_DedicatedServer) { TickBild(Dt); }
	LogT -= Dt;
	if (LogT <= 0.f) { LogT = 10.f; UE_LOG(LogTemp, Log, TEXT("WC_WETTER %s %s->%s %.0f%% Wolken=%.2f Nebel=%.2f Regen=%.2f Naesse=%.2f Grafik=%d"), HasAuthority() ? TEXT("Server") : TEXT("Mitspieler"), GTypName[Von], GTypName[Nach], A * 100.f, Cur.Wolken, Cur.Nebel, Cur.Regen, Cur.Naesse, GetGrafik()); }
}

void AWCWetter::TickBild(float Dt)
{
	const bool bNeu = CVarWCNeuerLook.GetValueOnGameThread() > 0;
	if (Look && Look->bEnabled != bNeu) { Look->bEnabled = bNeu; }
	if (!bNeu) { for (UStaticMeshComponent* M : { RegenNah.Get(), RegenFern.Get() }) { if (M) { M->SetVisibility(false); } } LookStufe = -1; return; }
	const int32 Stil = StilAn() ? 1 : 0;
	if (GetGrafik() != LookStufe || Stil != LookStil) { LookStil = Stil; ApplyLook(GetGrafik()); }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const bool bRegen = Cur.Regen > 0.02f;
	for (UStaticMeshComponent* M : { RegenNah.Get(), RegenFern.Get() }) { if (M) { if (M->IsVisible() != bRegen) { M->SetVisibility(bRegen); } if (bRegen) { M->SetWorldLocation(Cam); } } }
	// Regenfarbe nach Tageslicht (nachts dunkel, tags hell genug gegen den hellen Himmel; im dichten Nebel gedaempft)
	float Tag = 0.f;
	if (const AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>()) { const float H = GS->DayHour; Tag = (H > 5.5f && H < 20.5f) ? FMath::Clamp(FMath::Sin(PI * (H - 5.5f) / 15.f) * 1.6f, 0.f, 1.f) : 0.f; }
	if (Mpc)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, Mpc, TEXT("Naesse"), Cur.Naesse);   // nass nur bei und nach Regen
		UKismetMaterialLibrary::SetScalarParameterValue(this, Mpc, TEXT("Regen"), Cur.Regen);
		UKismetMaterialLibrary::SetVectorParameterValue(this, Mpc, TEXT("RegenFarbe"), FMath::Lerp(FLinearColor(0.06f, 0.07f, 0.09f), FLinearColor(1.15f, 1.2f, 1.3f), Tag) * (1.f - 0.35f * FMath::Clamp((Cur.Nebel - 2.f) / 4.f, 0.f, 1.f)));
	}
	// Bild: bei Regen und Nebel blasser
	if (Look)
	{
		const float Des = 1.f - 0.12f * Cur.Regen - 0.08f * FMath::Clamp((Cur.Nebel - 1.f) / 6.f, 0.f, 1.f);
		const float S = (LookStil > 0 ? (LookStufe == 0 ? 0.62f : 0.55f) : (LookStufe == 0 ? 0.88f : 0.80f)) * Des;
		Look->Settings.ColorSaturation = FVector4(S, S, S * 1.02f, 1.f);
		// helle Lichter (Bremslicht, Blinker, Ampeln) behalten nachts ihre Farbe: sonst wird Rot rosa und Orange pfirsichfarben
		// nur nachts (dann sind die hellen Stellen Lampen), tags bleibt der Stil wie er ist
		const float Nacht = 1.f - Tag;
		Look->Settings.bOverride_ColorSaturationHighlights = true; Look->Settings.ColorSaturationHighlights = FVector4(1.f, 1.f, 1.f, FMath::Lerp(1.f, FMath::Min(2.f, 1.f / FMath::Max(0.3f, S)), Nacht));
		Look->Settings.bOverride_ColorCorrectionHighlightsMin = true; Look->Settings.ColorCorrectionHighlightsMin = FMath::Lerp(0.5f, 0.06f, Nacht);
		Look->Settings.bOverride_ColorCorrectionHighlightsMax = true; Look->Settings.ColorCorrectionHighlightsMax = FMath::Lerp(1.f, 0.2f, Nacht);
	}
	// Nebel bei Hoch mit Lichtkegeln (volumetrisch), Weite je nach Wetter
	for (TActorIterator<AWCWorld> It(GetWorld()); It; ++It)
	{
		if (UExponentialHeightFogComponent* F = It->FindComponentByClass<UExponentialHeightFogComponent>())
		{
			// Stil Nebelstadt: zweite Nebelschicht als Bodennebel; dicht in den Strassen, ueber etwa 40 m nur Dunst (Hauptmenue, Hochhaeuser)
			// Staerke nach Wetter: klar 0, bewoelkt Dunst, Regen etwas, leichter Nebel mittel, dichter Nebel voll
			const float Nf = LookStil > 0 ? FMath::Sqrt(FMath::Clamp((Cur.Nebel - 1.f) / 7.f, 0.f, 1.f)) : 0.f;
			FExponentialHeightFogData B; B.FogDensity = CVarWCStilNebel.GetValueOnGameThread() * Nf; B.FogHeightFalloff = CVarWCStilFalloff.GetValueOnGameThread(); B.FogHeightOffset = 0.f;
			if (!FMath::IsNearlyEqual(F->SecondFogData.FogDensity, B.FogDensity, 0.002f) || !FMath::IsNearlyEqual(F->SecondFogData.FogHeightFalloff, B.FogHeightFalloff)) { F->SetSecondFogData(B); }
			const float Sd = LookStil > 0 ? 300.f : 600.f;
			if (!FMath::IsNearlyEqual(F->StartDistance, Sd)) { F->SetStartDistance(Sd); }
			if (!FMath::IsNearlyEqual(F->FogHeightFalloff, 0.25f)) { F->SetFogHeightFalloff(0.25f); }
#if PLATFORM_IOS || PLATFORM_ANDROID
			if (F->bEnableVolumetricFog) { F->SetVolumetricFog(false); }
#else
			const bool bVol = LookStufe >= 2 && LookStil <= 0;   // Nebelstadt: so dichter Nebel mit Laternen leuchtet volumetrisch nachts braun auf, daher nur der normale Nebel
			if (F->bEnableVolumetricFog != bVol) { F->SetVolumetricFog(bVol); F->SetVolumetricFogScatteringDistribution(0.55f); F->SetVolumetricFogExtinctionScale(1.4f); }
#endif
		}
		break;
	}
}

// ---------- Grafik-Stufen ----------
static void WCCv(const TCHAR* N, float V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) { C->Set(V, ECVF_SetByConsole); } }

int32 AWCWetter::GetGrafik()
{
	if (GWCGrafik < 0)
	{
#if PLATFORM_IOS || PLATFORM_ANDROID
		float V = 1.f;
#else
		float V = 2.f;
#endif
		if (GConfig) { GConfig->GetFloat(TEXT("WillowCity"), TEXT("Grafik"), V, GGameUserSettingsIni); }
		GWCGrafik = FMath::Clamp(FMath::RoundToInt(V), 0, 2);
	}
	return GWCGrafik;
}

void AWCWetter::SetGrafik(UWorld* World, int32 Stufe)
{
	GWCGrafik = FMath::Clamp(Stufe, 0, 2);
	if (GConfig) { GConfig->SetFloat(TEXT("WillowCity"), TEXT("Grafik"), (float)GWCGrafik, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
	if (AWCWetter* W = Find(World)) { W->ApplyLook(GWCGrafik); }
}

void AWCWetter::ApplyLook(int32 S)
{
	LookStufe = S;
	Scalability::FQualityLevels Q = Scalability::GetQualityLevels();
#if PLATFORM_IOS || PLATFORM_ANDROID
	// iPhone: Forward-Renderer; Stufen aendern Aufloesung, Schatten und Nachbearbeitung
	const int32 L = S >= 2 ? 2 : 1;
	Q.ShadowQuality = L; Q.PostProcessQuality = L; Q.EffectsQuality = 1; Q.TextureQuality = 1;
	Scalability::SetQualityLevels(Q);
	WCCv(TEXT("r.ScreenPercentage"), S == 0 ? 85.f : 100.f);   // Scharf (Enes 6.12.): keine grobe Hochskalierung mehr
#else
	// Mac: Hoch = Lumen (Licht und Spiegelungen), weiche Schatten, TSR; Mittel = Bildschirm-GI und -Spiegelungen, TAA; Niedrig = einfaches Licht, aber scharf (TAA, volle Aufloesung)
	const int32 L = S == 0 ? 1 : 2;
	Q.ShadowQuality = L; Q.GlobalIlluminationQuality = L; Q.ReflectionQuality = L; Q.PostProcessQuality = L; Q.EffectsQuality = L; Q.TextureQuality = 2; Q.ShadingQuality = L; Q.FoliageQuality = L; Q.ViewDistanceQuality = L;
	Scalability::SetQualityLevels(Q);
	WCCv(TEXT("r.DynamicGlobalIlluminationMethod"), S == 2 ? 1.f : (S == 1 ? 2.f : 0.f));
	WCCv(TEXT("r.ReflectionMethod"), S == 2 ? 1.f : (S == 1 ? 2.f : 0.f));
	WCCv(TEXT("r.SSR.Quality"), S == 1 ? 2.f : 0.f);
	WCCv(TEXT("r.AntiAliasingMethod"), S == 2 ? 4.f : 2.f);   // Scharf: immer saubere Kantenglaettung (Hoch TSR, sonst TAA)
	WCCv(TEXT("r.ScreenPercentage"), S == 2 ? 80.f : 100.f);
	WCCv(TEXT("r.Upscale.Quality"), 3.f);
	WCCv(TEXT("r.Shadow.FilterMethod"), S == 2 ? 1.f : 0.f);
	WCCv(TEXT("r.VolumetricFog"), S == 2 ? 1.f : 0.f);
	WCCv(TEXT("r.DefaultFeature.AmbientOcclusion"), S > 0 ? 1.f : 0.f);
#endif
	WCCv(TEXT("r.Tonemapper.Sharpen"), 0.5f);   // leicht nachschaerfen, Bild klar
	if (Look)
	{
		FPostProcessSettings& P = Look->Settings;
		P.bOverride_ColorSaturation = true;            P.ColorSaturation = FVector4(0.8f, 0.8f, 0.82f, 1.f);
		P.bOverride_ColorContrast = true;              P.ColorContrast = FVector4(1.f, 1.f, 1.f, S == 0 ? 1.1f : 1.14f);
		P.bOverride_AutoExposureBias = true;           P.AutoExposureBias = S == 0 ? -0.3f : -0.6f;   // etwas dunkler, satte Schatten
		P.bOverride_ColorGamma = true;                 P.ColorGamma = FVector4(1.f, 1.f, 1.f, S == 0 ? 1.f : 0.96f);
		P.bOverride_ColorGainShadows = true;           P.ColorGainShadows = FVector4(0.93f, 0.98f, 1.07f, 1.f);   // kuehle Schatten
		P.bOverride_ColorGainHighlights = true;        P.ColorGainHighlights = FVector4(1.05f, 1.f, 0.92f, 1.f); // warme Lichter
		if (LookStil > 0)
		{
			// Nebelstadt: kuehl-graugruen, tiefe Schatten, gedaempfte Lichter
			P.ColorContrast = FVector4(1.f, 1.f, 1.f, S == 0 ? 1.18f : 1.22f);
			P.AutoExposureBias = S == 0 ? -0.5f : -0.75f;
			P.ColorGamma = FVector4(1.f, 1.f, 1.f, 0.9f);
			P.ColorGainShadows = FVector4(0.9f, 0.97f, 0.98f, 1.f);
			P.ColorGainHighlights = FVector4(0.98f, 1.f, 0.97f, 1.f);
			P.bOverride_ColorGainMidtones = true; P.ColorGainMidtones = FVector4(0.97f, 1.f, 0.98f, 1.f);
		}
		else { P.bOverride_ColorGainMidtones = false; }
		P.bOverride_ToneCurveAmount = true;            P.ToneCurveAmount = 1.f;
		P.bOverride_FilmGrainIntensity = true;         P.FilmGrainIntensity = S == 0 ? 0.f : 0.04f;   // nur ganz feines Korn
		P.bOverride_FilmGrainIntensityShadows = true;  P.FilmGrainIntensityShadows = 1.f;
		P.bOverride_BloomIntensity = true;             P.BloomIntensity = S == 0 ? 0.12f : 0.3f;
#if PLATFORM_IOS || PLATFORM_ANDROID
		// Handy: Belichtung ruhig nachfuehren (im Nebel mit Lampen pumpte sie sichtbar = Flackern)
		P.bOverride_AutoExposureSpeedUp = true;        P.AutoExposureSpeedUp = 0.6f;
		P.bOverride_AutoExposureSpeedDown = true;      P.AutoExposureSpeedDown = 0.5f;
		P.FilmGrainIntensity = 0.f;   // Korn rauscht auf dem kleinen Bildschirm wie Flimmern
#endif
		P.bOverride_VignetteIntensity = true;          P.VignetteIntensity = 0.15f;   // kaum Vignette
		P.bOverride_SceneFringeIntensity = true;       P.SceneFringeIntensity = 0.f;  // keine Farbraender
		P.bOverride_DepthOfFieldFocalDistance = true;  P.DepthOfFieldFocalDistance = 0.f; // keine Tiefenunschaerfe
		P.bOverride_AmbientOcclusionIntensity = true;  P.AmbientOcclusionIntensity = S == 0 ? 0.f : 0.6f;
		P.bOverride_AmbientOcclusionRadius = true;     P.AmbientOcclusionRadius = 140.f;
#if !(PLATFORM_IOS || PLATFORM_ANDROID)
		P.bOverride_DynamicGlobalIlluminationMethod = true; P.DynamicGlobalIlluminationMethod = S == 2 ? EDynamicGlobalIlluminationMethod::Lumen : (S == 1 ? EDynamicGlobalIlluminationMethod::ScreenSpace : EDynamicGlobalIlluminationMethod::None);
		P.bOverride_ReflectionMethod = true;           P.ReflectionMethod = S == 2 ? EReflectionMethod::Lumen : (S == 1 ? EReflectionMethod::ScreenSpace : EReflectionMethod::None);
		P.bOverride_LumenSceneLightingQuality = true;  P.LumenSceneLightingQuality = 1.f;
		P.bOverride_LumenFinalGatherQuality = true;    P.LumenFinalGatherQuality = 1.f;
#endif
	}
	UE_LOG(LogTemp, Log, TEXT("WC_GRAFIK Stufe %d Stil %d"), S, LookStil);
}
