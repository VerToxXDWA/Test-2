// Willow City: Tag-Nacht-Zyklus. Der Server gibt die Uhrzeit vor (AWCGameState::DayHour), jeder Rechner zeigt sie an.
// Billig fuers Handy: ein einziges gerichtetes Licht ist Sonne und Mond, der Himmel ist eine Kuppel mit Verlauf.

#include "WCWorld.h"
#include "WCWetter.h"
#include "WCGameState.h"
#include "WCTraffic.h"
#include "WCCar.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/TextureCube.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

static TAutoConsoleVariable<float> CVarWCDayMinutes(TEXT("wc.DayMinutes"), 30.f, TEXT("Willow City: Minuten fuer einen ganzen Tag (0 = Zeit steht). Gilt beim Server."));
static TAutoConsoleVariable<float> CVarWCOldCam(TEXT("wc.OldCam"), 0.f, TEXT("Willow City: Blick wie durch eine alte Kamera, 0 aus bis 1 stark."));
static TAutoConsoleVariable<float> CVarWCHell(TEXT("wc.Hell"), 0.4f, TEXT("Willow City: Helligkeit, 0 = wie gebaut bis 1 = viel heller (Schatten aufgehellt)."));
static TAutoConsoleVariable<float> CVarWCHour(TEXT("wc.Hour"), -1.f, TEXT("Willow City: Uhrzeit setzen (0 bis 24). Gilt beim Server."));

// Uhrzeit, Hauptlicht, Farbe, Aufhellung, Farbe, Nebelfarbe, Nebeldichte, Himmel oben, Himmel unten, hellste Belichtung, Sterne, Laternen
struct FWCDayKey { float H, L; FLinearColor LC; float F; FLinearColor FC, Fog; float D; FLinearColor Top, Hor; float EV, Star, Lamp; };
static const FWCDayKey GDay[] = {
	{ 0.f,   0.9f,  { .55f, .65f, 1.f }, 0.25f, { .35f, .4f, .6f },  { .025f, .035f, .07f }, 1.f,   { 0, 0, 0 },          { 0, 0, 0 },          0.4f, 1.f,  1.f },
	{ 4.8f,  0.9f,  { .55f, .65f, 1.f }, 0.25f, { .35f, .4f, .6f },  { .025f, .035f, .07f }, 1.f,   { 0, 0, 0 },          { 0, 0, 0 },          0.4f, 1.f,  1.f },
	{ 5.5f,  0.25f, { .6f, .6f, .9f },   0.4f,  { .42f, .42f, .6f }, { .06f, .055f, .09f },  .9f,   { .012f, .018f, .06f }, { .16f, .09f, .10f }, 0.4f, .35f, 1.f },
	{ 6.f,   0.f,   { 1.f, .5f, .3f },   0.6f,  { .5f, .45f, .55f }, { .15f, .11f, .12f },   .75f,  { .03f, .05f, .14f }, { .40f, .20f, .14f }, 0.5f, .1f,  1.f },
	{ 6.6f,  1.5f,  { 1.f, .6f, .36f },  1.0f,  { .56f, .52f, .62f }, { .34f, .25f, .22f },  .6f,   { .08f, .14f, .32f }, { .72f, .42f, .26f }, 1.f,  0.f,  .4f },
	{ 7.4f,  2.6f,  { 1.f, .76f, .55f }, 1.6f,  { .56f, .62f, .75f }, { .46f, .42f, .41f },  .5f,   { .11f, .23f, .52f }, { .66f, .56f, .48f }, 1.6f, 0.f,  0.f },
	{ 9.f,   3.6f,  { 1.f, .88f, .74f }, 1.9f,  { .55f, .66f, .88f }, { .50f, .58f, .68f },  .45f,  { .12f, .29f, .66f }, { .56f, .66f, .78f }, 2.2f, 0.f,  0.f },
	{ 13.f,  4.0f,  { 1.f, .95f, .86f }, 2.2f,  { .52f, .66f, .95f }, { .52f, .64f, .78f },  .42f,  { .12f, .32f, .76f }, { .56f, .70f, .86f }, 2.5f, 0.f,  0.f },
	{ 17.f,  3.6f,  { 1.f, .86f, .68f }, 1.9f,  { .55f, .64f, .85f }, { .54f, .57f, .60f },  .45f,  { .12f, .28f, .64f }, { .62f, .64f, .68f }, 2.2f, 0.f,  0.f },
	{ 18.8f, 2.4f,  { 1.f, .62f, .34f }, 1.3f,  { .56f, .48f, .56f }, { .50f, .33f, .24f },  .5f,   { .10f, .15f, .38f }, { .88f, .46f, .22f }, 1.4f, 0.f,  0.f },
	{ 19.5f, 1.1f,  { 1.f, .48f, .24f }, 0.85f,  { .54f, .42f, .55f }, { .34f, .19f, .16f },  .65f,  { .06f, .08f, .22f }, { .72f, .30f, .15f }, 0.9f, 0.f,  .45f },
	{ 20.f,  0.f,   { 1.f, .42f, .25f }, 0.55f, { .46f, .38f, .55f }, { .17f, .11f, .13f },  .8f,   { .03f, .04f, .13f }, { .42f, .16f, .12f }, .55f, .1f,  1.f },
	{ 20.7f, 0.35f, { .55f, .6f, .95f }, 0.35f,  { .40f, .40f, .6f }, { .065f, .06f, .10f },  .92f,  { .01f, .012f, .04f }, { .12f, .06f, .08f }, .4f,  .5f,  1.f },
	{ 21.5f, 0.9f,  { .55f, .65f, 1.f }, 0.25f, { .35f, .4f, .6f },  { .025f, .035f, .07f }, 1.f,   { 0, 0, 0 },          { 0, 0, 0 },          0.4f, 1.f,  1.f },
	{ 24.f,  0.9f,  { .55f, .65f, 1.f }, 0.25f, { .35f, .4f, .6f },  { .025f, .035f, .07f }, 1.f,   { 0, 0, 0 },          { 0, 0, 0 },          0.4f, 1.f,  1.f } };

void AWCWorld::BuildSky()
{
	// Mond: Kugel, die mit der Uhrzeit wandert
	UStaticMeshComponent* M = NewPart<UStaticMeshComponent>(TEXT("WCMoon"));
	M->SetStaticMesh(SphereMesh); M->SetMaterial(0, Mat(TEXT("StarMoon")));
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false);
	M->SetRelativeLocation(FRotator(SunElevation, SunAzimuth + 180.f, 0.f).Vector() * 170000.f); M->SetRelativeScale3D(FVector(60.f));
	if (SkyCube)
	{
		USkyLightComponent* K = NewPart<USkyLightComponent>(TEXT("WCAmbient"));
		K->SetMobility(EComponentMobility::Movable);
		K->bRealTimeCapture = false; K->SourceType = SLS_SpecifiedCubemap; K->bLowerHemisphereIsBlack = false;
		K->SetCastShadows(false); K->SetCubemap(SkyCube); K->SetIntensity(0.f); K->SetVisibility(false);
	}
	if (UMaterialInterface* Sky = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Sky.M_WC_Sky"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UStaticMeshComponent* D = NewPart<UStaticMeshComponent>(TEXT("WCSky"));
		D->SetStaticMesh(SphereMesh); D->SetMaterial(0, Sky);
		D->SetCollisionEnabled(ECollisionEnabled::NoCollision); D->SetCastShadow(false);
		D->SetRelativeLocation(FVector(-30000.f, 0.f, 0.f)); D->SetRelativeScale3D(FVector(9000.f));
	}
}

void AWCWorld::BeginDay()
{
	TArray<UActorComponent*> All; GetComponents(All);
	int32 Lamps = 0, Cars = 0, Panes = 0;
	for (UActorComponent* C : All)
	{
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(C)) { (L->ComponentHasTag(TEXT("WCFill")) ? FillC : SunC) = L; continue; }
		if (USkyLightComponent* K = Cast<USkyLightComponent>(C)) { SkyC = K; continue; }
		if (UExponentialHeightFogComponent* F = Cast<UExponentialHeightFogComponent>(C)) { FogC = F; continue; }
		if (UPostProcessComponent* P = Cast<UPostProcessComponent>(C)) { PPC = P; continue; }
		UStaticMeshComponent* M = Cast<UStaticMeshComponent>(C);
		if (!M || !M->GetStaticMesh()) { continue; }
		if (M->ComponentHasTag(TEXT("WCMoon"))) { MoonC = M; continue; }
		if (M->GetStaticMesh() == SphereMesh && M->GetMaterial(0) == Mat(TEXT("Star"))) { StarsC = M; continue; }
		if (M->ComponentHasTag(TEXT("WCSky"))) { SkyM = M->CreateDynamicMaterialInstance(0); continue; }
		const FString N = M->GetStaticMesh()->GetName();
		// Wache, Cafe, Markt: Leuchten (Schilder, Lampen) nur nachts, wie Land und Autos; tagsueber kein Schimmern
		if (N.StartsWith(TEXT("SM_Wcpd_")) || N.StartsWith(TEXT("SM_Cafe_")) || N.StartsWith(TEXT("SM_Markt_"))) { for (int32 i = 0; i < M->GetNumMaterials(); ++i) { if (UMaterialInterface* Mi = M->GetMaterial(i)) { if (Mi->GetName().EndsWith(TEXT("_Bulb"))) { const TObjectPtr<UMaterialInstanceDynamic>* F = GlowMids.Find(Mi); UMaterialInstanceDynamic* D = F ? F->Get() : nullptr; if (!D) { D = UMaterialInstanceDynamic::Create(Mi, this); GlowMids.Add(Mi, D); BulbMids.Add(D); } M->SetMaterial(i, D); } } } continue; }
		if (N.StartsWith(TEXT("SM_Land_K_Feuer")) || N == TEXT("SM_Land_K_Fensterfeuer")) { continue; }   // Feuer leuchtet auch am Tag
		if (N.StartsWith(TEXT("SM_Land_"))) { for (int32 i = 0; i < M->GetNumMaterials(); ++i) { if (UMaterialInterface* Mi = M->GetMaterial(i)) { if (Mi->GetName().Contains(TEXT("Land_Flat"))) { M->SetMaterial(i, GlowMid(Mi)); } } } continue; }
		const bool bLamp = N.StartsWith(TEXT("SM_Infra_Lamp")), bCar = N.StartsWith(TEXT("SM_Car_")), bHaus = N.StartsWith(TEXT("SM_Bld_"));
		if (!bLamp && !bCar && !bHaus) { continue; }
		for (int32 i = 0; i < M->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Mi = M->GetMaterial(i); if (!Mi) { continue; }
			const bool bGlass = Mi->GetName().Contains(TEXT("Glass"));
			if (bHaus != bGlass) { continue; }   // Haeuser: nur die Scheiben; Lampen und Autos: nur der Lack mit den Leuchten
			TObjectPtr<UMaterialInstanceDynamic>& D = bLamp ? LampM : (bCar ? CarM : PaneM);
			if (!D) { D = UMaterialInstanceDynamic::Create(Mi, this); }
			M->SetMaterial(i, D); ++(bLamp ? Lamps : (bCar ? Cars : Panes));
		}
	}
	if (PPC)
	{
		if (UMaterialInterface* Cm = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_OldCam.M_WC_OldCam"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { CamM = UMaterialInstanceDynamic::Create(Cm, this); PPC->AddOrUpdateBlendable(CamM, 1.f); }
	}
	UE_LOG(LogTemp, Log, TEXT("WC_TAG Laternen %d, Autos %d, Scheiben %d, Himmel %s, Mond %s"), Lamps, Cars, Panes, SkyM ? TEXT("ja") : TEXT("nein"), MoonC ? TEXT("ja") : TEXT("nein"));
	if (AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>()) { ShownHour = GS->DayHour; ApplyDay(ShownHour); }
}

void AWCWorld::TickDay(float Dt)
{
	AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>();
	if (!GS || !GetWorld()->IsGameWorld()) { return; }
	if (HasAuthority())
	{
		GS->DayMinutes = FMath::Max(0.f, CVarWCDayMinutes.GetValueOnGameThread());
		const float Set = CVarWCHour.GetValueOnGameThread();
		if (Set >= 0.f) { GS->DayHour = FMath::Fmod(Set, 24.f); CVarWCHour->Set(-1.f, ECVF_SetByConsole); ShownHour = -1.f; }
		if (GS->DayMinutes > 0.f) { GS->DayHour = FMath::Fmod(GS->DayHour + Dt * 24.f / (60.f * GS->DayMinutes), 24.f); }
	}
	if (CamM && PPC) { const float St = FMath::Clamp(CVarWCOldCam.GetValueOnGameThread(), 0.f, 1.f), He = FMath::Clamp(CVarWCHell.GetValueOnGameThread(), 0.f, 1.f); if (!FMath::IsNearlyEqual(St, CamS) || !FMath::IsNearlyEqual(He, CamH)) { CamS = St; CamH = He; CamM->SetScalarParameterValue(TEXT("Strength"), St); CamM->SetScalarParameterValue(TEXT("Hell"), He); PPC->AddOrUpdateBlendable(CamM, St > 0.01f || He > 0.01f ? 1.f : 0.f); } }
	// Mitspieler zaehlen selbst weiter und ziehen sanft nach
	float H = GS->DayHour;
	if (!HasAuthority() && ShownHour >= 0.f)
	{
		const float Next = ShownHour + (GS->DayMinutes > 0.f ? Dt * 24.f / (60.f * GS->DayMinutes) : 0.f);
		const float Diff = FMath::UnwindDegrees((H - Next) * 15.f) / 15.f;
		H = FMath::Abs(Diff) > 0.3f ? H : FMath::Fmod(Next + Diff * FMath::Min(1.f, Dt * 1.5f) + 24.f, 24.f);
	}
	const bool bJump = ShownHour < 0.f; ShownHour = H;
	DayClock -= Dt;
	if (DayClock > 0.f && !bJump) { return; }
	DayClock = 0.1f;
	static double NextLog = 0.0; const double Now = FPlatformTime::Seconds();
	static uint64 Frame0 = 0; static double FpsT0 = 0.0;   // echte Bilder pro Sekunde aus dem Bildzaehler
	if (Now > NextLog) { const float Fps = FpsT0 > 0.0 ? (float)(GFrameCounter - Frame0) / (float)(Now - FpsT0) : 0.f; Frame0 = GFrameCounter; FpsT0 = Now; NextLog = Now + 5.0; UE_LOG(LogTemp, Log, TEXT("WC_UHR %s %.3f Tag=%.1f Minuten Laternen=%.2f FPS=%.0f Figur=%s"), HasAuthority() ? TEXT("Server") : TEXT("Mitspieler"), H, GS->DayMinutes, LampF, Fps, GetWorld()->GetFirstPlayerController() && GetWorld()->GetFirstPlayerController()->GetPawn() ? *GetWorld()->GetFirstPlayerController()->GetPawn()->GetActorLocation().ToString() : TEXT("-")); }
	ApplyDay(H);
}

void AWCWorld::ApplyDay(float H)
{
	int32 i = 1; while (i < (int32)UE_ARRAY_COUNT(GDay) - 1 && GDay[i].H < H) { ++i; }
	const FWCDayKey& A = GDay[i - 1]; const FWCDayKey& B = GDay[i];
	const float T = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((H - A.H) / FMath::Max(0.01f, B.H - A.H), 0.f, 1.f));
	auto Lf = [T](float X, float Y) { return FMath::Lerp(X, Y, T); };
	auto Lc = [T](const FLinearColor& X, const FLinearColor& Y) { return FMath::Lerp(X, Y, T); };
	const bool bDay = H >= 6.f && H < 20.f;
	const float Day = (H - 6.f) / 14.f, Night = FMath::Fmod(H + 4.f, 24.f) / 10.f;
	const FRotator SunR(-FMath::Max(4.f, 60.f * FMath::Sin(PI * Day)), SunAzimuth - 90.f + 180.f * Day, 0.f);
	const FRotator MoonR(-(8.f + 30.f * FMath::Sin(PI * FMath::Clamp(Night, 0.f, 1.f))), SunAzimuth - 40.f + 80.f * Night, 0.f);
	LampF = Lf(A.Lamp, B.Lamp);
	// Wetter (WCWetter): Wolken daempfen Sonne und Mond, Himmel und Nebel werden grau, Nebel wird dichter
	const FWCWetterLage Wt = AWCWetter::LageIn(GetWorld()); const float Wk = Wt.Wolken;
	auto Grau = [](const FLinearColor& C, float F) { const float G = (C.R * 0.3f + C.G * 0.59f + C.B * 0.11f) * F; return FLinearColor(G, G * 1.02f, G * 1.06f); };
	const FLinearColor LightCol = FMath::Lerp(Lc(A.LC, B.LC), Grau(Lc(A.LC, B.LC), 1.f), 0.5f * Wk);
	if (SunC) { SunC->SetWorldRotation(bDay ? SunR : MoonR); SunC->SetIntensity(Lf(A.L, B.L) * (1.f - 0.8f * Wk)); SunC->SetLightColor(LightCol); }
	if (FillC) { FillC->SetWorldRotation(FRotator(-25.f, (bDay ? SunR.Yaw : MoonR.Yaw) + 180.f, 0.f)); FillC->SetIntensity(FMath::Max(0.25f, Lf(A.F, B.F) * 0.3f)); FillC->SetLightColor(Lc(A.FC, B.FC)); }
	// Umgebungslicht: feste graue Wuerfelkarte, nur Helligkeit und Farbe aendern sich (nichts wird neu aufgenommen). Nachts aus wie bisher.
	const float Amb = FMath::Max(0.f, Lf(A.F, B.F) - 0.25f);
	if (SkyC) { SkyC->SetVisibility(Amb > 0.01f); SkyC->SetIntensity(Amb * 0.55f * (1.f + 0.5f * Wk)); SkyC->SetLightColor(FMath::Lerp(Lc(A.FC, B.FC), Grau(Lc(A.FC, B.FC), 1.f), 0.6f * Wk)); }
	if (FogC) { FogC->SetFogInscatteringColor(FMath::Lerp(Lc(A.Fog, B.Fog), Grau(Lc(A.Fog, B.Fog), 1.05f), 0.75f * Wk)); FogC->SetFogDensity(FogDensity * Lf(A.D, B.D) * Wt.Nebel); }
	if (PPC) { PPC->Settings.AutoExposureMaxBrightness = Lf(A.EV, B.EV); }
	const float Star = Lf(A.Star, B.Star) * FMath::Clamp(1.f - 1.2f * Wk, 0.f, 1.f);
	if (UMaterialInstanceDynamic* S = Cast<UMaterialInstanceDynamic>(Mat(TEXT("Star")))) { S->SetScalarParameterValue(TEXT("EmissiveStrength"), 40.f * Star); }
	if (UMaterialInstanceDynamic* S = Cast<UMaterialInstanceDynamic>(Mat(TEXT("StarMoon")))) { S->SetScalarParameterValue(TEXT("EmissiveStrength"), 12.f * Star); }
	if (StarsC) { StarsC->SetVisibility(Star > 0.03f); }   // sonst stehen sie tagsueber als schwarze Punkte am Himmel
	if (MoonC) { MoonC->SetWorldLocation(GetActorLocation() - MoonR.Vector() * 170000.f); MoonC->SetVisibility(!bDay && Wk < 0.75f); }
	if (SkyM)
	{
		const FVector D = -SunR.Vector();
		const FLinearColor Top = Lc(A.Top, B.Top), Hor = Lc(A.Hor, B.Hor);
		const float Gl = (Hor.R * 0.3f + Hor.G * 0.59f + Hor.B * 0.11f) * 0.85f + (Top.R * 0.3f + Top.G * 0.59f + Top.B * 0.11f) * 0.15f;
		SkyM->SetVectorParameterValue(TEXT("Top"), FMath::Lerp(Top, FLinearColor(Gl * 0.8f, Gl * 0.82f, Gl * 0.86f), 0.85f * Wk)); SkyM->SetVectorParameterValue(TEXT("Horizon"), FMath::Lerp(Hor, FLinearColor(Gl, Gl * 1.01f, Gl * 1.04f), 0.85f * Wk));
		SkyM->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(D.X, D.Y, D.Z)); SkyM->SetVectorParameterValue(TEXT("SunCol"), bDay ? LightCol * FMath::Min(1.f, Lf(A.L, B.L)) * (1.f - 0.6f * Wk) : FLinearColor::Black);
		// Wolken: tags vom Licht beschienen, in der Daemmerung farbig, nachts fast schwarz; bei Regen dunkler
		const FLinearColor Wc = (Hor * 0.55f + LightCol * FMath::Min(1.f, Lf(A.L, B.L) * 0.35f) * (1.f - 0.5f * Wk) + FLinearColor(Gl, Gl, Gl) * 0.25f) * (1.f - 0.4f * Wt.Regen);
		SkyM->SetScalarParameterValue(TEXT("Wolken"), Wk); SkyM->SetVectorParameterValue(TEXT("WolkenFarbe"), Wc);
	}
	if (LampM) { LampM->SetScalarParameterValue(TEXT("Glow"), LampF); }
	if (CarM) { CarM->SetScalarParameterValue(TEXT("Glow"), FMath::Max(0.04f, LampF)); }
	if (PaneM) { PaneM->SetScalarParameterValue(TEXT("Glow"), 0.10f * LampF); }
	// Enes' Autos: kein Nacht-Leuchten der Lampen-Textur mehr (sah aus wie immer an, Rot/Orange wurden weiss);
	// die Lampen leuchten nur ueber die echten Lampenformen (UWCAutoLicht), wenn sie wirklich an sind. MI_Auto_*_Flat: Glow 0.
	for (auto& K : GlowMids) { if (K.Value) { K.Value->SetScalarParameterValue(TEXT("Glow"), FMath::Max(0.04f, LampF)); } }
	for (UMaterialInstanceDynamic* D : BulbMids) { if (D) { D->SetScalarParameterValue(TEXT("EmissiveStrength"), FMath::Lerp(0.12f, 2.f, LampF)); } }   // Gluehbirnen der Wache/Cafe/Markt: tagsueber fast aus
}

UMaterialInstanceDynamic* AWCWorld::GlowMid(UMaterialInterface* Mi)
{
	if (const TObjectPtr<UMaterialInstanceDynamic>* F = GlowMids.Find(Mi)) { return *F; }
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Mi, this); GlowMids.Add(Mi, D); return D;
}
