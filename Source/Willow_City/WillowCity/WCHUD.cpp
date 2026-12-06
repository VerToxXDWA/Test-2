#include "WCHUD.h"
#include "WCWorld.h"
#include "WCOrte.h"
#include "WCWetter.h"
#include "WCAutoLicht.h"
#include "WCNpc.h"
#include "WCTraffic.h"
#include "WCLandVerkehr.h"
#include "UObject/UObjectIterator.h"
#include "HAL/PlatformMemory.h"
#include "Components/TextRenderComponent.h"
#include "RHIStats.h"
#include "RHI.h"
#include "RenderTimer.h"
#include "Components/PointLightComponent.h"
#include "UnrealClient.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Willow_CityCharacter.h"
#include "WCGameState.h"
#include "WCUsbStick.h"
#include "WCDoor.h"
#include "WCWeaponPickup.h"
#include "WCItems.h"
#include "WCStory.h"
#include "WCKampf.h"
#include "WCGegner.h"
#include "EngineUtils.h"
#include "WCCar.h"
#include "WCAutos.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Texture2D.h"

#include "Kismet/KismetSystemLibrary.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"

static TAutoConsoleVariable<int32> CVarWCAutoTour(TEXT("wc.AutoTour"), 0,
	TEXT("Willow City Test-Rundgang: stellt die Figur alle paar Sekunden an eine andere Stelle (Wache, Laden-Tür, Laden innen, Gasse, Straße)."));

static TAutoConsoleVariable<float> CVarWCUIScale(TEXT("wc.UIScale"), 0.f,
	TEXT("Willow City: Größe von Schrift und Menüs. 0 = automatisch (iPhone 1,6x, Mac 1x)."));

// Auf dem Handy ist der Bildschirm klein: Schrift, Menues und Anzeigen deutlich groesser
static float WCTextScale()
{
	const float Manual = CVarWCUIScale.GetValueOnGameThread();
	if (Manual > 0.f) { return Manual; }
	return (PLATFORM_IOS || PLATFORM_ANDROID) ? 1.6f : 1.f;
}

static TAutoConsoleVariable<int32> CVarWCWeaponTest(TEXT("wc.WeaponTest"), 0,
	TEXT("Willow City Test: zeigt alle Waffen nacheinander (locker und im Anschlag) aus seitlicher Kamera und speichert Bilder (nur mit -WCTour)."));

static TAutoConsoleVariable<int32> CVarWCCafeTest(TEXT("wc.CafeTest"), 0, TEXT("Willow City Test: Cafe ansehen und mit der Figur wirklich durchlaufen (nur mit -WCTour)."));

static TAutoConsoleVariable<int32> CVarWCNetTest(TEXT("wc.NetTest"), 0,
	TEXT("Willow City Koop-Test: stellt Host und Mitspieler gegenüber, startet die Story, wechselt Waffen und schießt (nur mit -WCTour)."));

static TAutoConsoleVariable<int32> CVarWCStoryTest(TEXT("wc.StoryTest"), 0,
	TEXT("Willow City Test: spielt Kapitel 1 automatisch von vorne bis COMING SOON durch (nur mit Startparameter -WCTour)."));

static TAutoConsoleVariable<int32> CVarWCSafeTest(TEXT("wc.SafeTest"), 0, TEXT("Willow City: am Mac so tun, als gaebe es eine Dynamic Island (Rand links/rechts wie auf dem iPhone)."));

static TAutoConsoleVariable<int32> CVarWCTouchUI(TEXT("wc.TouchUI"), -1,
	TEXT("Willow City: Touch-Steuerung. -1 = automatisch (bei Berührung an, bei Tastatur/Maus aus), 1 = immer an (am Mac steuert dann die Maus wie ein Finger), 0 = immer aus."));

void AWCHUD::DrawCenteredText(const FString& Text, float Y, const FLinearColor& Color, float Scale)
{
	UFont* Font = GEngine->GetMediumFont();
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	// Schatten fuer Lesbarkeit
	DrawText(Text, FLinearColor(0, 0, 0, 0.7f * Color.A), (Canvas->ClipX - W) * 0.5f + 2.f, Y + 2.f, Font, Scale);
	DrawText(Text, Color, (Canvas->ClipX - W) * 0.5f, Y, Font, Scale);
}

void AWCHUD::BeginPlay()
{
	Super::BeginPlay();
	// Start: auf dem iPhone mit Touch-Steuerung, am Mac ohne
	bTouchMode = (PLATFORM_IOS || PLATFORM_ANDROID) != 0;
	ApplySettings();
	if (GetWorld()->GetNetMode() != NM_Client) { if (AWCGameState* G = GetWorld()->GetGameState<AWCGameState>()) { G->Zerstoerung = FMath::Clamp((int32)Setting(TEXT("Zerstoerung"), 0.f), 0, 3); } }
	// Hauptmenue beim Start (nicht beim automatischen Test-Rundgang und nicht bei Mitspielern)
	if (!FParse::Param(FCommandLine::Get(), TEXT("WCTour")) && GetWorld()->GetNetMode() != NM_Client)
	{
		SetMenu(1);
	}

	// Alle Tastatur- und Maustasten merken, um "Tastatur/Maus benutzt" zu erkennen
	TArray<FKey> All;
	EKeys::GetAllKeys(All);
	for (const FKey& K : All)
	{
		if (!K.IsGamepadKey() && !K.IsTouch() && !K.IsAxis1D() && !K.IsAxis2D() && !K.IsAxis3D() && K.IsValid()
			&& K != EKeys::AnyKey)
		{
			KeyboardMouseKeys.Add(K);
		}
	}
}

// ======================================================================
// Eingabegeraet erkennen: Touch -> Touch-Steuerung zeigen, Tastatur/Maus -> ausblenden
// ======================================================================

void AWCHUD::UpdateInputDevice()
{
	APlayerController* PC = PlayerOwner;
	if (!PC || CVarWCTouchUI.GetValueOnGameThread() >= 0)
	{
		return; // Handbetrieb ueber wc.TouchUI 0/1
	}
	if (!bTouchMode)
	{
		for (int32 f = 0; f < 5; ++f)
		{
			float X, Y; bool bPressed = false;
			PC->GetInputTouchState((ETouchIndex::Type)f, X, Y, bPressed);
			if (bPressed)
			{
				bTouchMode = true;
				return;
			}
		}
		return;
	}
	// Touch-Modus: sobald eine Taste/Maustaste gedrueckt oder die Maus bewegt wird -> aus
	float MX = 0.f, MY = 0.f;
	PC->GetInputMouseDelta(MX, MY);
	bool bKeyboardMouse = FMath::Abs(MX) + FMath::Abs(MY) > 0.5f;
	for (int32 i = 0; !bKeyboardMouse && i < KeyboardMouseKeys.Num(); ++i)
	{
		bKeyboardMouse = PC->WasInputKeyJustPressed(KeyboardMouseKeys[i]);
	}
#if PLATFORM_IOS || PLATFORM_ANDROID
	// Auf dem Handy erzeugen Beruehrungen keine Maus - nur echte Tastatur/Maus zaehlt
#endif
	if (bKeyboardMouse)
	{
		bTouchMode = false;
		ReleaseAllTouch();
	}
}

void AWCHUD::TickAutoTour(AWillow_CityCharacter* Hero, float Dt)
{
	// Nur fuer automatische Tests: braucht den Startparameter -WCTour UND wc.AutoTour 1. Im normalen Spiel nie aktiv.
	static const bool bTourAllowed = FParse::Param(FCommandLine::Get(), TEXT("WCTour"));
	// In jedem Test: Tastatur und Maus des Spielers abschalten (wer nebenbei tippt, soll das Spiel nicht pausieren)
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() > 0)
	{
		if (bInventory && CVarWCCafeTest.GetValueOnGameThread() != 11) { SetInventory(false); }
		if (Hero && Hero->InputEnabled()) { Hero->DisableInput(PlayerOwner); }
		PlayerOwner->FlushPressedKeys();
		if (PlayerOwner->IsPaused()) { PlayerOwner->SetPause(false); }
	}
	// Tag-Nacht-Test: gleiche Blicke zu mehreren Uhrzeiten, dann laeuft die Uhr
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 10 && Hero)
	{
		if (MenuPage > 0 && MenuPage != 2 && MenuPage != 4) { SetMenu(0); }
		if (bPauseMenu) { SetPauseMenu(false); }
		static float T10 = 0.f; static int32 Last10 = -1; static bool bShot10 = true; static bool bDone10 = false;
		T10 += Dt; if (T10 < 6.f || bDone10) { return; }
		if (!TestCam)
		{
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
			TestCam->GetCameraComponent()->SetFieldOfView(80.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		auto C = [](float X, float Y, float Z) { return WCOrte::MapCity(X, Y, Z); };
		struct FV { const TCHAR* N; FVector A, B; };
		const FV V[] = { { TEXT("boulevard"), C(-50, -3, 3), C(20, 1, 4) }, { TEXT("luft"), C(70, -80, 45), C(0, 0, 0) }, { TEXT("wache"), C(-22, 4, 5), C(-36, -18, 4) }, { TEXT("cafe"), C(50, -2, 4), C(41, -17, 3) }, { TEXT("cafe_innen"), WCOrte::House(0).At(0.f, -2.6f, 1.8f), WCOrte::House(0).At(0.5f, 2.f, 1.2f) }, { TEXT("sonne_ost"), C(0, 0, 4), C(0, 0, 4) }, { TEXT("rathaus_innen"), C(-33, 18, 2.4f), C(-24, 24, 2.f) }, { TEXT("halle"), FVector(1500.f, -500.f, 350.f), FVector(3000.f, 1500.f, 350.f) } };
		const float Hr[] = { 5.8f, 7.f, 13.f, 18.6f, 19.7f, 21.f, 0.f };
		const int32 NV = UE_ARRAY_COUNT(V), NH = UE_ARRAY_COUNT(Hr), I = (int32)((T10 - 6.f) / 2.6f);
		IConsoleVariable* Cm = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.DayMinutes")); IConsoleVariable* Ch = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.Hour"));
		if (I >= NV * NH)
		{
			static float Mt = 0.f; static int32 Ms = 0; Mt += Dt;
			if (Ms == 0) { Ms = 1; Cm->Set(30.f, ECVF_SetByConsole); }
			if (Mt > 0.2f && Ms == 1) { Ms = 2; SetMenu(2); }
			if (MenuPage != 2 && Ms >= 2 && Mt < 3.f) { SetMenu(2); }
			if (Mt > 2.f && Ms == 2) { Ms = 3; FScreenshotRequest::RequestScreenshot(TEXT("D_99_menue.png"), true, false); }
			if (Mt > 3.f && Mt < 6.f && MenuPage != 4) { SetMenu(4); }
			if (Mt > 4.5f && Ms == 3) { Ms = 4; FScreenshotRequest::RequestScreenshot(TEXT("D_98_credits.png"), true, false); }
			if (Mt > 6.f) { bDone10 = true; UE_LOG(LogTemp, Log, TEXT("WC_TAG fertig")); }
			return;
		}
		if (I != Last10)
		{
			Last10 = I; bShot10 = false; Cm->Set(0.f, ECVF_SetByConsole); Ch->Set(Hr[I / NV], ECVF_SetByConsole);
			const FV& W = V[I % NV]; FRotator R = (W.B - W.A).Rotation();
			if (FCString::Strcmp(W.N, TEXT("sonne_ost")) == 0) { R = FRotator(14.f, 110.f + 180.f * FMath::Clamp((Hr[I / NV] - 6.f) / 14.f, 0.f, 1.f) + 180.f, 0.f); if (Hr[I / NV] < 6.f || Hr[I / NV] > 20.f) { R.Yaw = 20.f; } }
			TestCam->SetActorLocationAndRotation(W.A, R); PlayerOwner->SetViewTarget(TestCam);
		}
		if (!bShot10 && FMath::Fmod(T10 - 6.f, 2.6f) > 2.f) { bShot10 = true; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("D_%02d_%s.png"), FMath::RoundToInt(Hr[I / NV]) * 10 + I / NV, V[I % NV].N), false, false); }
		return;
	}
	// Anzeigetest: Minimap an mehreren Orten, Waffe unten rechts, Inventar, Touch-Layout
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 11 && Hero)
	{
		if (MenuPage > 0) { SetMenu(0); }
		if (bPauseMenu) { SetPauseMenu(false); }
		static float T11 = 0.f; static int32 L11 = -1; static bool bS11 = true;
		T11 += Dt; if (T11 < 6.f) { return; }
		struct FS { const TCHAR* N; FVector P; float Yaw; int32 What; };   // What: 0 nur Ort, 1.. Waffe Nr., 100 Inventar, 200 Touch
		const FS S[] = { { TEXT("start"), WCOrte::MapCity(-21, -9, .17f), 180, 0 }, { TEXT("kreuzung"), WCOrte::MapCity(8.4f, -8.4f, .17f), -90, 0 }, { TEXT("park"), WCOrte::MapCity(20, -8.4f, .17f), 90, 0 }, { TEXT("markt"), WCOrte::MapCity(-28, 56.4f, .17f), -90, 0 }, { TEXT("tanke"), WCOrte::MapCity(64.6f, -25.4f, .17f), 0, 0 }, { TEXT("landstrasse"), FVector(-38000.f, 100.f, 2.f), 0, 0 }, { TEXT("halle"), FVector(3000.f, 300.f, 2.f), 90, 0 },
			{ TEXT("w1"), WCOrte::MapCity(-21, -9, .17f), 180, 1 }, { TEXT("w2"), WCOrte::MapCity(-21, -9, .17f), 180, 2 }, { TEXT("w3"), WCOrte::MapCity(-21, -9, .17f), 180, 3 }, { TEXT("w4"), WCOrte::MapCity(-21, -9, .17f), 180, 4 }, { TEXT("w5"), WCOrte::MapCity(-21, -9, .17f), 180, 5 }, { TEXT("w6"), WCOrte::MapCity(-21, -9, .17f), 180, 6 }, { TEXT("w7"), WCOrte::MapCity(-21, -9, .17f), 180, 7 }, { TEXT("w8"), WCOrte::MapCity(-21, -9, .17f), 180, 8 }, { TEXT("inventar"), WCOrte::MapCity(-21, -9, .17f), 180, 100 }, { TEXT("touch"), WCOrte::MapCity(-21, -9, .17f), 180, 200 }, { TEXT("touch_inventar"), WCOrte::MapCity(-21, -9, .17f), 180, 300 } };
		static const TCHAR* Ids[] = { TEXT("Shotgun"), TEXT("M1911"), TEXT("PolicePistol"), TEXT("MakarovPM"), TEXT("M4"), TEXT("AK47"), TEXT("AR70"), TEXT("Tommy") };
		const int32 I = (int32)((T11 - 6.f) / 2.2f);
		if (I >= (int32)UE_ARRAY_COUNT(S)) { static bool bD = false; if (!bD) { bD = true; UE_LOG(LogTemp, Log, TEXT("WC_ANZEIGE fertig")); } return; }
		if (I != L11)
		{
			L11 = I; bS11 = false;
			if (bInventory) { SetInventory(false); }
			Hero->SetActorLocation(S[I].P + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics); PlayerOwner->SetControlRotation(FRotator(-8.f, S[I].Yaw, 0.f));
			if (I == 0) { for (const TCHAR* N : Ids) { Hero->PickupItem(N); } Hero->PickupItem(TEXT("ShellBox")); Hero->PickupItem(TEXT("AmmoBox")); }
			if (S[I].What >= 1 && S[I].What <= 8) { for (int32 k = 0; k < Hero->GetInventory().Num(); ++k) { if (Hero->GetInventory()[k].Id == FName(Ids[S[I].What - 1])) { Hero->EquipEntry(k); } } }
			if (S[I].What >= 200) { CVarWCTouchUI->Set(1, ECVF_SetByConsole); }
			if (S[I].What == 100 || S[I].What == 300) { SetInventory(true); }
		}
		if (!bS11 && FMath::Fmod(T11 - 6.f, 2.2f) > 1.6f) { bS11 = true; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("A_%02d_%s.png"), I, S[I].N), true, false); }
		return;
	}
	// Koop-Kampf: Gegner 1 und 3 greifen den Mitspieler an, beide Rechner schreiben auf, was sie sehen
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 15 && Hero)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static float T15 = 0.f, L15 = 0.f, Pic15 = 0.f; static int32 S15 = 0, N15 = 0; static float Join = 0.f; T15 += Dt; L15 += Dt; Pic15 += Dt;
		const bool bCl = GetWorld()->GetNetMode() == NM_Client;
		if (!bCl)
		{
			AWillow_CityCharacter* Other = nullptr; for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It) { if (*It != Hero && It->GetPlayerState()) { Other = *It; } }
			if (Other) { Join += Dt; }
			if (Other && Join > 8.f && S15 == 0) { S15 = 1; Hero->SetActorLocation(WCOrte::Map(FVector(3300.f, 1650.f, 115.f)), false, nullptr, ETeleportType::TeleportPhysics); Other->PutAt(WCOrte::Map(FVector(2500.f, 1900.f, 115.f))); }
			if (S15 == 1 && Join > 10.f) { S15 = 2; AWCKampf::Spawn(GetWorld(), 1, WCOrte::Map(FVector(2900.f, 1980.f, 130.f)), 180.f, 0); }
			if (S15 == 2 && Join > 17.f) { S15 = 3; for (TActorIterator<AWCGegner> It(GetWorld()); It; ++It) { It->Destroy(); } Other->ServerRevive(); Other->PutAt(WCOrte::Map(FVector(2500.f, 1900.f, 115.f))); AWCKampf::Spawn(GetWorld(), 3, WCOrte::Map(FVector(2800.f, 1950.f, 130.f)), 180.f, 0); }
			if (L15 > 1.f && Other) { L15 = 0.f; int32 Ge = 0; for (TActorIterator<AWCGegner> It(GetWorld()); It; ++It) { ++Ge; } UE_LOG(LogTemp, Log, TEXT("WC_KOOPKAMPF Gastgeber sieht Mitspieler: Leben %.0f Blutung %d gepackt %d geworfen %d, Gegner %d"), Other->GetHealth(), Other->GetBleed(), Other->IsGrabbed() ? 1 : 0, Other->IsThrown() ? 1 : 0, Ge); }
		}
		else
		{
			PlayerOwner->SetControlRotation(FRotator(-10.f, 10.f, 0.f));
			int32 Ge = 0, Kd = 0; for (TActorIterator<AWCGegner> It(GetWorld()); It; ++It) { ++Ge; Kd = It->Kind; }
			if (L15 > 1.f) { L15 = 0.f; UE_LOG(LogTemp, Log, TEXT("WC_KOOPKAMPF Mitspieler selbst: Leben %.0f Blutung %d gepackt %d geworfen %d, sieht %d Gegner (Zahl %d) an %.0f,%.0f"), Hero->GetHealth(), Hero->GetBleed(), Hero->IsGrabbed() ? 1 : 0, Hero->IsThrown() ? 1 : 0, Ge, Kd, Hero->GetActorLocation().X, Hero->GetActorLocation().Y); }
			if (Ge > 0 && Pic15 > 0.8f && N15 < 16) { Pic15 = 0.f; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Y_%02d.png"), N15++), true, false); }
			static float Se = 0.f; if (Ge > 0) { Se += Dt; } if (Se > 18.f) { UE_LOG(LogTemp, Log, TEXT("WC_KOOPKAMPF fertig")); Se = -1.e6f; }
		}
		return;
	}
	// Storytest: Kapitel 1 vom Chef bis zum Ende, Wege werden abgekuerzt, Kampf per Schaden gewonnen
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 16 && Hero)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static float T16 = 0.f, P16 = 0.f; static int32 S16 = -1, Old = -1; T16 += Dt; P16 += Dt; if (T16 < 5.f) { return; }
		AWCStory* St = AWCStory::Get(GetWorld()); static float Adv = 0.f; Adv += Dt; static bool bE16 = false; if (bE16) { return; }
		const int32 Now = (int32)St->GetState(); if (Now != Old) { Old = Now; P16 = 0.f; UE_LOG(LogTemp, Log, TEXT("WC_STORY2 Zustand %d, Ziel: %s"), Now, *St->GetObjective()); FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Z_%02d.png"), Now), true, false); }
		if (S16 < 0) { S16 = 0; St->StartChapter(); return; }
		if (St->HasDialogue()) { if (Adv > 0.5f) { Adv = 0.f; St->Advance(); } return; }
		if (P16 < 1.5f) { return; }
		switch (St->GetState())
		{
		case EWCStoryState::Station: St->Talk(TEXT("CHEF")); P16 = 0.f; break;
		case EWCStoryState::Drive: { FVector M; St->GetMarker(M); UE_LOG(LogTemp, Log, TEXT("WC_STORY2 Pfeil auf %.0f,%.0f (Streifenwagen bei %.0f,%.0f)"), M.X, M.Y, WCOrte::MapCity(-30, -5).X, WCOrte::MapCity(-30, -5).Y); Hero->SetActorLocation(WCOrte::Map(FVector(3000.f, 1000.f, 115.f)), false, nullptr, ETeleportType::TeleportPhysics); P16 = 0.f; break; }
		case EWCStoryState::Arena: { static int32 K = 0; Hero->SetActorLocation(WCOrte::Map(FVector(4300.f, 3250.f, 115.f)), false, nullptr, ETeleportType::TeleportPhysics); St->Talk(K == 0 ? TEXT("SECURITY1") : (K == 1 ? TEXT("SECURITY2") : TEXT("LOCKER"))); ++K; P16 = 0.f; break; }
		case EWCStoryState::Fight: for (TActorIterator<AWCGegner> It(GetWorld()); It; ++It) { if (!It->IsDead() && P16 > 4.f) { UGameplayStatics::ApplyDamage(*It, 300.f, PlayerOwner, Hero, nullptr); } } if (P16 > 4.5f) { P16 = 1.6f; } break;
		case EWCStoryState::ComingSoon: if (P16 > 4.f) { bE16 = true; UE_LOG(LogTemp, Log, TEXT("WC_STORY2 fertig")); } break;
		default: break;
		}
		return;
	}
	// Bergtest: jedes Auto einzeln die steile Nordstrasse hinauf (22 s), dann quer eine Boeschung hoch (8 s); Bilder und Werte je Auto
	// Koop-Test der neuen Sachen: Gastgeber faehrt den Streifenwagen per Touch-Gas am Autohaus vorbei, Licht/Nebel/Sirene an; Mitspieler steht daneben und schreibt auf, was er sieht
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 23)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static TWeakObjectPtr<AWillow_CityCharacter> H23; if (Hero) { H23 = Hero; } AWillow_CityCharacter* Hr = H23.Get(); if (!Hr) { return; }
		static float T23 = 0.f, Lg23 = 0.f; static int32 Ph23 = 0; T23 += Dt; Lg23 += Dt;
		if (GetWorld()->GetNetMode() != NM_Client && GetWorld()->GetNumPlayerControllers() < 2) { T23 = FMath::Min(T23, 7.f); }   // Gastgeber wartet auf den Mitspieler
		if (T23 < 8.f) { return; }
		AWCWorld* Wo = WCOrte::Haupt(GetWorld());
		const AGameStateBase* GS = GetWorld()->GetGameState(); const double St = GS ? GS->GetServerWorldTimeSeconds() : 0.0;
		const bool bClient = GetWorld()->GetNetMode() == NM_Client;
		if (Ph23 == 0)
		{
			Ph23 = 1; const FVector L = LayoutOf(TEXT("Fire")); UE_LOG(LogTemp, Log, TEXT("WC_KOOP2 %s Knopf-Anordnung Fire gespeichert: %.3f %.3f %.2f"), bClient ? TEXT("Mitspieler") : TEXT("Gastgeber"), L.X, L.Y, L.Z);
			if (!bClient) { SetLayout(TEXT("Fire"), FVector(0.02f, -0.01f, 1.1f)); }
		}
		if (!bClient)
		{
			AWCCar* K = Cast<AWCCar>(PlayerOwner->GetPawn());
			if (!K && T23 > 12.f && Ph23 == 1)
			{
				for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->Model == 0 && !It->HasDriver()) { K = *It; break; } }
				if (K) { K->SetActorLocationAndRotation(WCOrte::MapCity(-60.f, 2.5f, 1.5f), FRotator(0.f, 180.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics); K->Settle(); Hr->SetActorLocation(K->GetActorLocation() + FVector(0, 0, 300), false, nullptr, ETeleportType::TeleportPhysics); K->Enter(Hr); K->SetLamps(1 | 4 | 8); Ph23 = 2; }
			}
			// Mitspieler an den Strassenrand vor dem Autohaus stellen
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { APlayerController* Pc = It->Get(); if (Pc && Pc != PlayerOwner && Pc->GetPawn() && T23 < 14.f) { Pc->GetPawn()->SetActorLocation(WCOrte::MapCity(-104.f, 7.f, 1.2f), false, nullptr, ETeleportType::TeleportPhysics); } }
			if (K && Ph23 == 2) { K->TouchInput = FVector2D(0.f, T23 < 22.f ? -1.f : 1.f); if (T23 > 26.f) { K->TouchInput = FVector2D::ZeroVector; } }
			if (Lg23 > 2.f) { Lg23 = 0.f; UE_LOG(LogTemp, Log, TEXT("WC_KOOP2 Gastgeber Zeit %.1f Teller %.1f %.1f %.1f Auto %.0f km/h Licht %d"), St, Wo ? Wo->TellerYaw(0) : -1.f, Wo ? Wo->TellerYaw(1) : -1.f, Wo ? Wo->TellerYaw(2) : -1.f, K ? K->GetSpeedKmh() : 0.f, K ? (int32)K->Lamps : -1); }
			if (T23 > 34.f) { static bool bD = false; if (!bD) { bD = true; SetLayout(TEXT("Fire"), FVector(0.f, 0.f, 1.f)); UE_LOG(LogTemp, Log, TEXT("WC_KOOP2 fertig")); } }
		}
		else if (Lg23 > 2.f)
		{
			Lg23 = 0.f; AWCCar* Seen = nullptr; for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->Model == 0 && (It->HasDriver() || It->Lamps)) { Seen = *It; } }
			UE_LOG(LogTemp, Log, TEXT("WC_KOOP2 Mitspieler Zeit %.1f Teller %.1f %.1f %.1f, sieht Streifenwagen %s %.0f km/h Licht %d"), St, Wo ? Wo->TellerYaw(0) : -1.f, Wo ? Wo->TellerYaw(1) : -1.f, Wo ? Wo->TellerYaw(2) : -1.f, Seen ? TEXT("ja") : TEXT("nein"), Seen ? Seen->GetSpeedKmh() : 0.f, Seen ? (int32)Seen->Lamps : -1);
			static int32 Pi = 0; if (Pi++ % 3 == 1) { PlayerOwner->SetControlRotation(FRotator(-5.f, 90.f, 0.f)); FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("K2_%02d.png"), Pi), true, false); }
		}
		return;
	}
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 22)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static TWeakObjectPtr<AWillow_CityCharacter> H22; if (Hero) { H22 = Hero; } AWillow_CityCharacter* Hr = H22.Get(); if (!Hr) { return; }
		static float T22 = 0.f, Ph = 0.f, S0 = 0.f, Z0 = 0.f, MaxV = 0.f; static int32 Car = -1, Step = -1, Stuck = 0; static bool bPic = false; static AWCCar* K = nullptr; static FVector P0, Last;
		T22 += Dt; if (T22 < 6.f) { return; }
		const TArray<FWCLandRoad>& Rs = AWCLandVerkehr::Roads(); const FWCLandRoad* R = nullptr; for (const FWCLandRoad& Q : Rs) { if (Q.Name == TEXT("nord")) { R = &Q; } } if (!R) { return; }
		const float SStart = 140000.f;
		if (Step < 0 || (Step == 0 && Ph > 22.f) || (Step == 1 && Ph > 8.f))
		{
			if (K && Step >= 0)
			{
				const FVector L = K->GetActorLocation();
				if (Step == 0) { float Best = 1e12f, Sb = 0.f; for (int32 k = 0; k < R->P.Num(); ++k) { const float D = FVector::DistSquared2D(R->P[k], L); if (D < Best) { Best = D; Sb = R->S[k]; } } UE_LOG(LogTemp, Log, TEXT("WC_BERG %d %s Strasse: %.0f m bergauf, %.0f m hoeher, bis %.0f km/h, %d x stehen geblieben"), Car, K->GetCarName(), (Sb - S0) / 100.f, (L.Z - Z0) / 100.f, MaxV, Stuck); }
				else { UE_LOG(LogTemp, Log, TEXT("WC_BERG %d %s Boeschung: %.0f m weit, %.1f m hoeher, bis %.0f km/h"), Car, K->GetCarName(), FVector::Dist2D(L, P0) / 100.f, (L.Z - Z0) / 100.f, MaxV); }
			}
			if (Step == 1 && K) { if (K->HasDriver()) { K->ExitCar(); } K->SetActorEnableCollision(false); K->SetActorHiddenInGame(true); K->SetActorLocation(K->GetActorLocation() + FVector(0, 0, -50000.f)); }   // getestetes Auto aus dem Weg
			if (Step == 1 || Step < 0) { ++Car; Step = 0; } else { Step = 1; }
			if (Car >= WCAutos().Num()) { static bool bD = false; if (!bD) { bD = true; if (K && K->HasDriver()) { K->ExitCar(); } UE_LOG(LogTemp, Log, TEXT("WC_BERG fertig")); } return; }
			if (K && K->HasDriver() && (Step == 0)) { K->ExitCar(); }
			if (Step == 0) { K = nullptr; for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->Model == Car) { K = *It; break; } } if (!K) { Step = 1; Ph = 100.f; return; } }
			FVector F; FVector P = AWCLandVerkehr::At(*R, SStart, 1.f, 210.f, &F); FRotator Rot = F.Rotation();
			if (Step == 1)
			{
				// Boeschung: 20 m neben der Strasse, Blick zur hoeheren Seite
				const FVector Side = FVector::CrossProduct(F, FVector::UpVector).GetSafeNormal(); float Za = -1e9f, Zb = -1e9f; FHitResult Hg;
				const FVector A = P + Side * 5000.f, B2 = P - Side * 5000.f;
				if (GetWorld()->LineTraceSingleByChannel(Hg, A + FVector(0, 0, 50000), A - FVector(0, 0, 50000), ECC_WorldStatic)) { Za = Hg.ImpactPoint.Z; }
				if (GetWorld()->LineTraceSingleByChannel(Hg, B2 + FVector(0, 0, 50000), B2 - FVector(0, 0, 50000), ECC_WorldStatic)) { Zb = Hg.ImpactPoint.Z; }
				const FVector Up = Za > Zb ? Side : -Side; P = P + Up * 1700.f; Rot = Up.Rotation();
				if (GetWorld()->LineTraceSingleByChannel(Hg, P + FVector(0, 0, 50000), P - FVector(0, 0, 50000), ECC_WorldStatic)) { P.Z = Hg.ImpactPoint.Z; }
			}
			K->SetActorLocationAndRotation(P + FVector(0, 0, 150), FRotator(0.f, Rot.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics); K->Settle();
			if (!K->HasDriver()) { Hr->SetActorLocation(P + FVector(0, 0, 400), false, nullptr, ETeleportType::TeleportPhysics); K->Enter(Hr); }
			Ph = 0.f; bPic = false; Stuck = 0; MaxV = 0.f; P0 = K->GetActorLocation(); Last = P0; Z0 = P0.Z; S0 = SStart;
			return;
		}
		Ph += Dt; if (!K) { return; }
		const FVector L = K->GetActorLocation(); const float Vn = K->GetSpeedKmh(); MaxV = FMath::Max(MaxV, Vn);
		if (Step == 0)
		{
			float Best = 1e12f, Sb = 0.f; for (int32 k = 0; k < R->P.Num(); ++k) { const float D = FVector::DistSquared2D(R->P[k], L); if (D < Best) { Best = D; Sb = R->S[k]; } }
			const FVector Goal = AWCLandVerkehr::At(*R, Sb + 2000.f + Vn * 6.f, 1.f, 210.f);
			const float Err = FMath::FindDeltaAngleDegrees(K->GetActorRotation().Yaw, (Goal - L).Rotation().Yaw);
			K->TouchInput = FVector2D(FMath::Clamp(Err / 18.f, -1.f, 1.f), Vn < 75.f ? -1.f : 0.f);
		}
		else { K->TouchInput = FVector2D(0.f, -1.f); }
		static float Lc = 0.f; Lc += Dt; if (Lc > 1.f) { Lc = 0.f; if (Ph > 3.f && FVector::Dist2D(L, Last) < 150.f) { ++Stuck; } Last = L; }
		if (!bPic && Ph > (Step == 0 ? 9.f : 4.f)) { bPic = true; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("M_%02d_%s.png"), Car, Step == 0 ? TEXT("berg") : TEXT("boeschung")), true, false); }
		return;
	}
	// Landstrassen abfahren: Autopilot folgt der rechten Spur bis zum Rand, je Strasse; Mitspieler schreibt auf, was er sieht
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 20)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static TWeakObjectPtr<AWillow_CityCharacter> H20; if (Hero) { H20 = Hero; } AWillow_CityCharacter* Hr = H20.Get(); if (!Hr) { return; }
		static float T20 = 0.f, Lg = 0.f, Rt = 0.f, MaxDev = 0.f, Dist = 0.f, MinCar = 1e9f; static int32 Rd = -1, Pic = 0, Stuck = 0; static AWCCar* K20 = nullptr; static FVector Last; T20 += Dt; Lg += Dt; if (T20 < 6.f) { return; }
		const TArray<FWCLandRoad>& Rs = AWCLandVerkehr::Roads();
		if (GetWorld()->GetNetMode() == NM_Client)
		{
			if (Lg > 2.f) { Lg = 0.f; static int32 KP = 0; if (KP++ % 6 == 0) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("K_%03d.png"), KP), true, false); } float Near = 1e9f; for (TActorIterator<AWCTrafficCar> It(GetWorld()); It; ++It) { Near = FMath::Min(Near, (float)FVector::Dist(It->GetActorLocation(), Hr->GetActorLocation())); } UE_LOG(LogTemp, Log, TEXT("WC_LANDKOOP Mitspieler selbst bei %.0f,%.0f, naechster Landwagen %.0f m"), (Hr->GetActorLocation().X + 60000.f) / 100.f, -Hr->GetActorLocation().Y / 100.f, Near / 100.f); for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->HasDriver() || It->GetSpeedKmh() > 2.f) { UE_LOG(LogTemp, Log, TEXT("WC_LANDKOOP Mitspieler sieht %s bei %.0f,%.0f mit %.0f km/h"), It->GetCarName(), (It->GetActorLocation().X + 60000.f) / 100.f, -It->GetActorLocation().Y / 100.f, It->GetSpeedKmh()); } } }
			return;
		}
		if (Rd < 0) { for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->Model == 13) { K20 = *It; } } if (!K20 || Rs.Num() == 0) { return; } Rd = 0; FString Nur; if (FParse::Value(FCommandLine::Get(), TEXT("WCNur="), Nur)) { for (int32 i = 0; i < Rs.Num(); ++i) { if (Rs[i].Name == Nur) { Rd = i; } } } Rt = -1.f; }
		if (Rd >= Rs.Num()) { static bool bD = false; if (!bD) { bD = true; UE_LOG(LogTemp, Log, TEXT("WC_RUNDFAHRT fertig")); } return; }
		const FWCLandRoad& R = Rs[Rd];
		if (Rt < 0.f)
		{
			FVector F; const FVector P = AWCLandVerkehr::At(R, 800.f, 1.f, 210.f, &F); K20->SetActorLocationAndRotation(P + FVector(0, 0, 120), F.Rotation(), false, nullptr, ETeleportType::TeleportPhysics); K20->Settle();
			if (!K20->HasDriver()) { Hr->SetActorLocation(P + FVector(0, 0, 400), false, nullptr, ETeleportType::TeleportPhysics); K20->Enter(Hr); }
			Rt = 0.f; MaxDev = 0.f; Dist = 0.f; MinCar = 1e9f; Last = K20->GetActorLocation(); Stuck = 0; return;
		}
		Rt += Dt;
		// naechster Punkt der Linie, Ziel 22 m voraus auf der rechten Spur
		const FVector L = K20->GetActorLocation(); float Best = 1e12f, Sb = 0.f;
		for (int32 k = 0; k < R.P.Num(); ++k) { const float D = FVector::DistSquared2D(R.P[k], L); if (D < Best) { Best = D; Sb = R.S[k]; } }
		FVector F; const FVector Lane = AWCLandVerkehr::At(R, Sb, 1.f, 210.f, &F); const float Dev = FVector::Dist2D(Lane, L); MaxDev = FMath::Max(MaxDev, Rt > 3.f ? Dev : 0.f);
		const FVector Goal = AWCLandVerkehr::At(R, Sb + 2200.f + K20->GetSpeedKmh() * 8.f, 1.f, 210.f);
		const float Err = FMath::FindDeltaAngleDegrees(K20->GetActorRotation().Yaw, (Goal - L).Rotation().Yaw);
		FVector F2; AWCLandVerkehr::At(R, Sb + 6000.f, 1.f, 0.f, &F2); const float Curve = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(F, F2), -1.f, 1.f)));
		float VWant = FMath::Clamp(110.f - Curve * 1.6f, 45.f, 110.f); const float Vn = K20->GetSpeedKmh();
		for (TActorIterator<AWCTrafficCar> It(GetWorld()); It; ++It) { const FVector D = It->GetActorLocation() - L; const float Fw = FVector::DotProduct(D, K20->GetActorForwardVector()); if (Fw > 0.f && Fw < 4500.f && FMath::Abs(FVector::DotProduct(D, K20->GetActorRightVector())) < 260.f) { VWant = FMath::Min(VWant, FMath::Max(0.f, (Fw - 900.f) / 100.f * 2.f)); } } // wie ein Fahrer: Abstand halten
		K20->TouchInput = FVector2D(FMath::Clamp(Err / 18.f, -1.f, 1.f), Vn < VWant ? -1.f : (Vn > VWant + 12.f ? 0.6f : 0.f));
		Dist += FVector::Dist2D(L, Last); Last = L;
		// Mitspieler faehrt im Test mit: alle 1,5 s 25 m hinter den Wagen auf die Gegenspur, damit er die ganze Runde sieht
		static float Fl = 0.f; Fl += Dt; if (Fl > 1.5f) { Fl = 0.f; for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { APlayerController* Pc = It->Get(); APawn* Pw = Pc ? Pc->GetPawn() : nullptr; if (Pw && Pc != PlayerOwner && Pw != Hr) { const FVector Bk = AWCLandVerkehr::At(R, FMath::Max(0.f, Sb - 2500.f), 1.f, -210.f); Pw->SetActorLocation(Bk + FVector(0, 0, 250), false, nullptr, ETeleportType::TeleportPhysics); } } }
		for (TActorIterator<AWCTrafficCar> It(GetWorld()); It; ++It) { MinCar = FMath::Min(MinCar, (float)FVector::Dist(It->GetActorLocation(), L)); }
		if (Lg > 4.f) { Lg = 0.f; if (Vn < 5.f) { ++Stuck; } FHitResult Hb; FCollisionQueryParams Qb(SCENE_QUERY_STAT(WCRund), false, K20); GetWorld()->SweepSingleByChannel(Hb, L + FVector(0, 0, 30), L + FVector(0, 0, 30) + K20->GetActorForwardVector() * 600.f, FQuat(K20->GetActorRotation()), ECC_WorldDynamic, FCollisionShape::MakeBox(FVector(50, 90, 40)), Qb); UE_LOG(LogTemp, Log, TEXT("WC_RUNDFAHRT %s %.0f/%.0f m, %.0f km/h, Abweichung %.1f m, Hoehe %.0f m, bei %.0f,%.0f, vorn %s %s"), *R.Name, Sb / 100.f, R.Len / 100.f, Vn, Dev / 100.f, L.Z / 100.f, (L.X + 60000.f) / 100.f, -L.Y / 100.f, Hb.bBlockingHit ? *GetNameSafe(Hb.GetActor()) : TEXT("frei"), Hb.bBlockingHit ? *GetNameSafe(Hb.GetComponent() ? (UObject*)Hb.GetComponent() : nullptr) : TEXT("")); if (Pic++ % 3 == 0) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("J_%s_%02d.png"), *R.Name, Pic), true, false); } }
		if (Sb > R.Len - 22000.f || Rt > 260.f || Stuck > 4)
		{
			UE_LOG(LogTemp, Log, TEXT("WC_RUNDFAHRT %s %s: %.0f m in %.0f s (%.0f km/h im Schnitt), groesste Abweichung %.1f m, naechster Landwagen %.0f m"), *R.Name, Sb > R.Len - 22000.f ? TEXT("bis zum Rand") : TEXT("NICHT angekommen"), Dist / 100.f, Rt, Dist / 100.f / Rt * 3.6f, MaxDev / 100.f, MinCar / 100.f);
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("J_%s_ende.png"), *R.Name), true, false); ++Rd; Rt = -1.f;
		}
		return;
	}
	// Landfahrt: mit dem M5 die Suedstrasse hinunter (lenkt selbst zur Strassenmitte nach den Strassenlinien), dann FPS an fuenf Stellen
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 19)
	{
		static TWeakObjectPtr<AWillow_CityCharacter> H19; if (Hero) { H19 = Hero; } AWillow_CityCharacter* Hr = H19.Get(); if (!Hr) { return; }
		if (MenuPage > 0) { SetMenu(0); }
		static float T19 = 0.f, Lg = 0.f; static AWCCar* K19 = nullptr; static int32 Ph = 0; static float Fr = 0.f, Ft = 0.f; static int32 Fn = 0, Sp = 0; T19 += Dt; Lg += Dt; if (T19 < 6.f) { return; }
		static const FVector2D Path[] = { FVector2D(0, -120), FVector2D(0, -350), FVector2D(-130, -900), FVector2D(70, -1500), FVector2D(-50, -2200), FVector2D(170, -2900) }; static int32 Wp = 1;
		if (Ph == 0)
		{
			for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->Model == 16) { K19 = *It; } }
			if (!K19) { return; }
			K19->SetActorLocationAndRotation(WCOrte::MapCity(1.5f, -120.f, 1.5f), FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics); K19->Settle(); Hr->SetActorLocation(K19->GetActorLocation() + FVector(0, 300, 50), false, nullptr, ETeleportType::TeleportPhysics); K19->Enter(Hr); Ph = 1; Lg = 0.f; return;
		}
		if (Ph == 1)
		{
			const FVector L = K19->GetActorLocation(); const FVector2D Me((L.X + 60000.f) / 100.f, -L.Y / 100.f);
			if (Wp < 6 && FVector2D::Distance(Me, Path[Wp]) < 60.f) { ++Wp; }
			const FVector2D Goal = Path[FMath::Min(Wp, 5)]; const FVector G = WCOrte::MapCity(Goal.X, Goal.Y); const float Want = (G - L).Rotation().Yaw, Err = FMath::FindDeltaAngleDegrees(K19->GetActorRotation().Yaw, Want);
			K19->TouchInput = FVector2D(FMath::Clamp(Err / 25.f, -1.f, 1.f), K19->GetSpeedKmh() < 95.f ? -1.f : 0.f);
			if (Lg > 1.f) { Lg = 0.f; FHitResult H; GetWorld()->LineTraceSingleByChannel(H, L, L - FVector(0, 0, 3000), ECC_WorldStatic); UE_LOG(LogTemp, Log, TEXT("WC_LANDFAHRT x=%.0f y=%.0f z=%.1f m, %.0f km/h, Boden %.0f cm unter der Mitte, Ziel %d"), Me.X, Me.Y, L.Z / 100.f, K19->GetSpeedKmh(), H.bBlockingHit ? L.Z - H.ImpactPoint.Z : -1.f, Wp); if (++Sp % 6 == 3) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("H_%02d.png"), Sp), true, false); } }
			if (Wp >= 5 || T19 > 110.f) { K19->TouchInput = FVector2D::ZeroVector; UE_LOG(LogTemp, Log, TEXT("WC_LANDFAHRT angekommen nach %.0f s"), T19 - 6.f); K19->RequestExit(); Ph = 2; Lg = 0.f; }
			return;
		}
		// FPS: Stadt, Wald, Wueste, Dorf, Berge
		static const FVector2D Fp[] = { FVector2D(-21, -9), FVector2D(-1250, 380), FVector2D(-380, -2030), FVector2D(2090, 40), FVector2D(110, 1900) };
		if (Fn >= 5) { static bool bD = false; if (!bD) { bD = true; UE_LOG(LogTemp, Log, TEXT("WC_LANDFAHRT fertig")); } return; }
		if (Ph == 2) { const FVector C = WCOrte::MapCity(Fp[Fn].X, Fp[Fn].Y); FHitResult H; GetWorld()->LineTraceSingleByChannel(H, C + FVector(0, 0, 60000), C - FVector(0, 0, 60000), ECC_Visibility); Hr->SetActorLocation(H.ImpactPoint + FVector(0, 0, 110), false, nullptr, ETeleportType::TeleportPhysics); PlayerOwner->SetViewTarget(Hr); PlayerOwner->SetControlRotation(FRotator(-6.f, 60.f * Fn, 0.f)); Ph = 3; Lg = 0.f; Fr = 0.f; Ft = 0.f; return; }
		if (Lg > 3.f) { Fr += 1.f; Ft += Dt; }
		if (Lg > 8.f) { UE_LOG(LogTemp, Log, TEXT("WC_LANDFPS %d: %.1f FPS"), Fn, Fr / FMath::Max(Ft, 0.01f)); FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("H_f%d.png"), Fn), true, false); ++Fn; Ph = 2; }
		return;
	}
	// Blicke aus Saved/blick.txt: je Zeile "Name x y Hoehe Gier Neigung" (Stadt-Meter, Gier 0 = Osten, 90 = Norden); Name mit "figur" = Figur dort hinstellen, normale Kamera mit Anzeige
	static TWeakObjectPtr<AWillow_CityCharacter> H21; if (Hero) { H21 = Hero; }
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 21 && H21.IsValid())
	{
		Hero = H21.Get();
		static float T21 = 0.f; static int32 L21 = -1; static bool bS21 = false; static TArray<FString> Zeilen; static double R21 = 0.0; const double Rn = FPlatformTime::Seconds(); T21 += R21 > 0.0 ? FMath::Min((float)(Rn - R21), 0.1f) : 0.f; R21 = Rn;
		if (Zeilen.Num() == 0) { FString Txt; FFileHelper::LoadFileToString(Txt, *(FPaths::ProjectSavedDir() / TEXT("blick.txt"))); Txt.ParseIntoArrayLines(Zeilen); if (Zeilen.Num() == 0) { Zeilen.Add(TEXT("leer 0 0 2 0 0")); } }
		if (T21 < 8.f) { return; }
		const int32 I = (int32)((T21 - 8.f) / 3.f);
		if (I >= Zeilen.Num()) { static bool bD = false; if (!bD) { bD = true; UE_LOG(LogTemp, Log, TEXT("WC_BLICK fertig")); } return; }
		TArray<FString> W; Zeilen[I].ParseIntoArrayWS(W); while (W.Num() < 6) { W.Add(TEXT("0")); }
		if (I != L21)
		{
			// Anzeige-Seiten: menue = Einstellungen, pause, karte = grosse Karte, knoepfe = Touch anpassen
			if (MenuPage > 0) { SetMenu(0); } if (bPauseMenu) { SetPauseMenu(false); } if (bFullMap) { ToggleFullMap(); } if (bTouchEdit) { bTouchEdit = false; PlayerOwner->SetPause(false); }
			if (W[0].StartsWith(TEXT("hauptmenue"))) { SetMenu(1); } else if (W[0].StartsWith(TEXT("menue"))) { SetMenu(2); } else if (W[0].StartsWith(TEXT("credits"))) { SetMenu(4); } else if (W[0].StartsWith(TEXT("koop"))) { SetMenu(3); } else if (W[0].StartsWith(TEXT("pause"))) { SetPauseMenu(true); } else if (W[0].StartsWith(TEXT("karte"))) { ToggleFullMap(); MapZoom = FCString::Atof(*W[3]) > 0.f ? FCString::Atof(*W[3]) : MapZoom; } else if (W[0].StartsWith(TEXT("knoepfe"))) { bTouchEdit = true; bEditCar = W[0].Contains(TEXT("auto")); }
			L21 = I; bS21 = false;
			// Zusaetze im Namen: "@w4" = Wetter fest (wc.WetterTest), "@h22" = Uhrzeit, "@g1" = Grafik-Stufe, "@l9" = Autolichter fest (wc.LichtTest), "@s0" = Stil (wc.Stil), "@n5" = Grund-Nebel im Stil
			if (W[0].Find(TEXT("@l"), ESearchCase::CaseSensitive) == INDEX_NONE) { if (IConsoleVariable* Cl = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.LichtTest"))) { Cl->Set(-1, ECVF_SetByConsole); } }   // ohne "@l": echte Lichter
			for (const TCHAR* Tk : { TEXT("@w"), TEXT("@h"), TEXT("@g"), TEXT("@l"), TEXT("@s"), TEXT("@n"), TEXT("@f") })
			{
				const int32 Pk = W[0].Find(Tk, ESearchCase::CaseSensitive); if (Pk == INDEX_NONE) { continue; }   // "@G" (Greyford-Meter) ist nicht "@g" (Grafik)
				const float Vk = FCString::Atof(*W[0].Mid(Pk + 2));
				if (Tk[1] == TEXT('g')) { AWCWetter::SetGrafik(GetWorld(), (int32)Vk); continue; }
				if (IConsoleVariable* Cv = IConsoleManager::Get().FindConsoleVariable(Tk[1] == TEXT('w') ? TEXT("wc.WetterTest") : Tk[1] == TEXT('l') ? TEXT("wc.LichtTest") : Tk[1] == TEXT('s') ? TEXT("wc.Stil") : Tk[1] == TEXT('n') ? TEXT("wc.StilNebel") : Tk[1] == TEXT('f') ? TEXT("wc.StilFalloff") : TEXT("wc.Hour"))) { Cv->Set(Vk, ECVF_SetByConsole); }
			}
			const float X = FCString::Atof(*W[1]), Y = FCString::Atof(*W[2]), Hh = FCString::Atof(*W[3]), Yaw = FCString::Atof(*W[4]), Pitch = FCString::Atof(*W[5]);
			// "@G" im Namen: x/y in Greyford-Metern, sonst alte Willow-Meter (auf Greyford an den neuen Platz der Gebaeude verschoben)
			const FVector C = W[0].Contains(TEXT("@G"), ESearchCase::CaseSensitive) ? WCOrte::G(X, Y, 0.f) : WCOrte::MapCity(X, Y, 0.f); FHitResult Gh; float Gz = 0.f;
			if (GetWorld()->LineTraceSingleByChannel(Gh, C + FVector(0, 0, 80000.f), C - FVector(0, 0, 80000.f), ECC_Visibility)) { Gz = Gh.ImpactPoint.Z; }
			if (W[0].StartsWith(TEXT("reihe")))
			{
				// vier Wagen nebeneinander vor der Kamera (Autolichter): "@m5" = ab Modell 5, "@r180" = Drehung zur Kamera (180 Front, 0 Heck)
				// "@c1" = nur ein Wagen (Nahaufnahme), "@d650" = Abstand zur Kamera in cm
				const int32 Pm = W[0].Find(TEXT("@m")), Pr = W[0].Find(TEXT("@r")), Pc = W[0].Find(TEXT("@c")), Pd = W[0].Find(TEXT("@d"));
				const int32 M0 = Pm != INDEX_NONE ? FCString::Atoi(*W[0].Mid(Pm + 2)) : 0; const float Rel = Pr != INDEX_NONE ? FCString::Atof(*W[0].Mid(Pr + 2)) : 180.f;
				const int32 Nc = Pc != INDEX_NONE ? FMath::Clamp(FCString::Atoi(*W[0].Mid(Pc + 2)), 1, 4) : 4; const float Dc = Pd != INDEX_NONE ? FCString::Atof(*W[0].Mid(Pd + 2)) : 1800.f;
				const FRotator CamR(0.f, -Yaw, 0.f); const FVector Fw = CamR.Vector(), Rt = FRotationMatrix(CamR).GetUnitAxis(EAxis::Y);
				static TArray<TWeakObjectPtr<AWCCar>> Reihe; Reihe.SetNum(4);
				for (int32 k = 0; k < 4; ++k)
				{
					AWCCar* Cr = Reihe[k].Get();
					if (!WCAutos().IsValidIndex(M0 + k) || k >= Nc) { if (Cr) { Cr->SetActorLocation(FVector(C.X, C.Y, Gz - 5000.f), false, nullptr, ETeleportType::TeleportPhysics); } continue; }
					if (!Cr) { FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Cr = GetWorld()->SpawnActor<AWCCar>(AWCCar::StaticClass(), FTransform::Identity, SP); Reihe[k] = Cr; }
					if (!Cr) { continue; }
					Cr->Model = (uint8)(M0 + k); Cr->ApplyModel();
					const FVector Pk = C + Fw * Dc + Rt * (k - (Nc - 1) * 0.5f) * (M0 + k >= 20 ? 800.f : 640.f); FHitResult Hk; float Zk = Gz;
					if (GetWorld()->LineTraceSingleByChannel(Hk, Pk + FVector(0, 0, 5000.f), Pk - FVector(0, 0, 5000.f), ECC_Visibility)) { Zk = Hk.ImpactPoint.Z; }
					Cr->SetActorLocationAndRotation(FVector(Pk.X, Pk.Y, Zk + 150.f), FRotator(0.f, -Yaw + Rel, 0.f), false, nullptr, ETeleportType::TeleportPhysics); Cr->Settle();
				}
			}
			if (W[0].StartsWith(TEXT("auto")))
			{
				// Auto an die Stelle, einsteigen, Licht nach Bits (1 Abblend, 2 Fern, 4 Nebel, 8 Sirene)
				AWCCar* Best = nullptr; for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->Model == 0 && !It->HasDriver()) { Best = *It; break; } }
				if (AWCCar* Cur = Cast<AWCCar>(PlayerOwner->GetPawn())) { Best = Cur; }
				if (Best)
				{
					Best->SetActorLocationAndRotation(FVector(C.X, C.Y, Gz + 150.f), FRotator(0.f, -Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics); Best->Settle();
					if (!Best->HasDriver()) { Hero->SetActorLocation(FVector(C.X, C.Y, Gz + 400.f), false, nullptr, ETeleportType::TeleportPhysics); Best->Enter(Hero); }
					Best->SetLamps((uint8)FCString::Atoi(*W[5]));
				}
			}
			else if (W[0].StartsWith(TEXT("figur")) || W[0].StartsWith(TEXT("lauf")))
			{
				if (W[0].StartsWith(TEXT("lauf"))) { for (TActorIterator<AWCDoor> It(GetWorld()); It; ++It) { if (!It->IsOpen() && FVector::Dist2D(It->GetActorLocation(), C) < 900.f) { It->Toggle(); } } }   // Tuer vorher oeffnen (wie mit dem Hand-Knopf)
				Hero->SetActorLocation(FVector(C.X, C.Y, Gz + 100.f), false, nullptr, ETeleportType::TeleportPhysics); PlayerOwner->SetControlRotation(FRotator(Pitch, -Yaw, 0.f)); PlayerOwner->SetViewTarget(Hero);
			}
			else
			{
				if (!TestCam) { FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP); TestCam->GetCameraComponent()->SetFieldOfView(75.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false; }
				TestCam->SetActorLocationAndRotation(FVector(C.X, C.Y, Gz + Hh * 100.f), FRotator(Pitch, -Yaw, 0.f)); PlayerOwner->SetViewTarget(TestCam);
				Hero->SetActorLocation(FVector(C.X, C.Y, Gz + 8000.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
			UE_LOG(LogTemp, Log, TEXT("WC_BLICK %s Boden %.1f m"), *W[0], Gz / 100.f);
		}
		if (W[0].StartsWith(TEXT("verkehr")) && TestCam)
		{
			// Kamera faehrt hinter einem Wagen des Verkehrs mit ("@k3" = vierter Wagen): Licht, Bremse, Blinker vor dem Abbiegen
			// "@kb": ein Wagen, der gerade blinkt (Stadt, vor dem Abbiegen), sonst der erste
			const int32 Pk = W[0].Find(TEXT("@k")); int32 Kn = Pk != INDEX_NONE ? FCString::Atoi(*W[0].Mid(Pk + 2)) : 0;
			const bool bKb = W[0].Contains(TEXT("@kb")); bool bHatB = false;
			if (bKb) { for (TActorIterator<AWCTrafficCar> It(GetWorld()); It; ++It) { bHatB |= (It->Licht & (UWCAutoLicht::BlinkL | UWCAutoLicht::BlinkR)) != 0; } }
			for (TActorIterator<AWCTrafficCar> It(GetWorld()); It; ++It)
			{
				if (bKb ? (bHatB && !(It->Licht & (UWCAutoLicht::BlinkL | UWCAutoLicht::BlinkR))) : Kn-- > 0) { continue; }
				const FVector Kp = It->GetActorLocation(), Kf = It->GetActorForwardVector(), Cp = Kp - Kf * 1100.f + FVector(0.f, 0.f, 330.f);
				TestCam->SetActorLocationAndRotation(Cp, (Kp + Kf * 300.f - Cp).Rotation());
				if (!bS21 && FMath::Fmod(T21 - 8.f, 3.f) > 2.3f) { const FVector2D Gk = WCOrte::ToG(Kp); UE_LOG(LogTemp, Log, TEXT("WC_BLICK %s: %s Licht %d, %.0f km/h bei G %.0f,%.0f Hoehe %.1f m"), *W[0], *It->GetName(), (int32)It->Licht, It->Speed * 0.036f, Gk.X, Gk.Y, Kp.Z / 100.f); }
				break;
			}
		}
		const bool bLauf = W[0].StartsWith(TEXT("lauf"));
		if (bLauf && FMath::Fmod(T21 - 8.f, 3.f) < 2.2f) { Hero->AddMovementInput(FRotator(0.f, -FCString::Atof(*W[4]), 0.f).Vector(), 1.f); }
		if (!bS21 && FMath::Fmod(T21 - 8.f, 3.f) > 2.3f) { bS21 = true; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("B_%02d_%s.png"), I, *W[0]), W[0].StartsWith(TEXT("figur")) || bLauf || W[0].StartsWith(TEXT("auto")) || W[0].StartsWith(TEXT("menue")) || W[0].StartsWith(TEXT("hauptmenue")) || W[0].StartsWith(TEXT("pause")) || W[0].StartsWith(TEXT("karte")) || W[0].StartsWith(TEXT("knoepfe")), false); if (bLauf) { const FVector Hp = Hero->GetActorLocation(); UE_LOG(LogTemp, Log, TEXT("WC_BLICK %s Figur am Ende bei %.1f,%.1f"), *W[0], (Hp.X + 60000.f) / 100.f, -Hp.Y / 100.f); } }
		return;
	}
	// Landtest: jeder Ort, Landstrassen, Weltrand (Bilder), dann zu Fuss auf dem Gelaende stehen
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 18 && Hero)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static float T18 = 0.f; static int32 L18 = -1; static bool bS18 = false; T18 += Dt; if (T18 < 8.f) { return; }
		if (!TestCam) { FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP); TestCam->GetCameraComponent()->SetFieldOfView(70.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false; }
		struct FV { const TCHAR* N; float X, Y, R, H; };   // Ort, Abstand, Hoehe der Kamera
		static const FV V[] = { { TEXT("tanke_sued"), 34, -640, 40, 12 }, { TEXT("motel"), -70, -1230, 48, 14 }, { TEXT("autokino"), 170, -1780, 70, 20 }, { TEXT("geisterstadt"), -400, -2065, 60, 14 }, { TEXT("mine"), 430, -2350, 40, 12 }, { TEXT("schrottplatz"), 60, -2660, 55, 18 }, { TEXT("diner_sued"), 205, -2960, 35, 9 },
			{ TEXT("tanke_west"), -640, 62, 40, 12 }, { TEXT("markt_west"), -1260, -50, 40, 12 }, { TEXT("huette"), -1165, 350, 22, 6 }, { TEXT("see"), -1620, 640, 150, 30 }, { TEXT("zeltplatz"), -1440, 600, 20, 6 }, { TEXT("rangerturm"), -1265, 965, 28, 10 }, { TEXT("saegewerk"), -2200, 235, 60, 16 }, { TEXT("wohnwagen"), -2775, -150, 50, 14 }, { TEXT("funkmast"), -1850, -260, 45, 25 },
			{ TEXT("rasthof_nord"), 125, 720, 35, 9 }, { TEXT("berghuette"), -225, 1512, 22, 7 }, { TEXT("seilbahn"), 185, 2135, 40, 16 }, { TEXT("skihuette"), 30, 2745, 28, 9 },
			{ TEXT("tanke_ost"), 1010, 16, 40, 12 }, { TEXT("hof1"), 1655, 360, 60, 18 }, { TEXT("dorf"), 2110, 62, 90, 25 }, { TEXT("kirche"), 2200, 190, 45, 14 }, { TEXT("hof2"), 2585, -365, 60, 18 }, { TEXT("truckstop"), 3010, -165, 70, 20 }, { TEXT("kraftwerk"), 1345, 1060, 160, 55 }, { TEXT("umspannwerk"), 190, 190, 40, 14 },
			{ TEXT("strasse_west"), -1600, -60, -1, 3 }, { TEXT("strasse_sued"), 70, -1500, -1, 3 }, { TEXT("strasse_nord"), 130, 1600, -1, 3 }, { TEXT("strasse_ost"), 2100, 60, -1, 3 }, { TEXT("rand_nord"), 13, 3448, 30, 8 }, { TEXT("rand_west"), -3446, 118, 30, 8 }, { TEXT("rand_sued"), 102, -3446, 30, 8 }, { TEXT("rand_ost"), 3444, -103, 30, 8 }, { TEXT("hoch_stadt"), 0, 0, 900, 420 } };
		const int32 NV = UE_ARRAY_COUNT(V), I = (int32)((T18 - 8.f) / 3.f);
		if (I >= NV) { static bool bD = false; if (!bD) { bD = true; UE_LOG(LogTemp, Log, TEXT("WC_LANDTEST fertig")); } return; }
		if (I != L18)
		{
			L18 = I; bS18 = false; const FV& v = V[I]; const FVector C = WCOrte::MapCity(v.X, v.Y, 0.f);
			FHitResult Hh; float Gz = 0.f; if (GetWorld()->LineTraceSingleByChannel(Hh, C + FVector(0, 0, 80000.f), C - FVector(0, 0, 80000.f), ECC_Visibility)) { Gz = Hh.ImpactPoint.Z; }
			FVector Eye, At;
			if (v.R < 0.f) { const FVector2D Dir = FVector2D(v.X, v.Y).GetSafeNormal(); Eye = WCOrte::MapCity(v.X - Dir.X * 30.f, v.Y - Dir.Y * 30.f, 0.f); Eye.Z = Gz + v.H * 100.f; At = WCOrte::MapCity(v.X + Dir.X * 300.f, v.Y + Dir.Y * 300.f, 0.f); At.Z = Gz + 100.f; }
			else { Eye = C + FVector(-0.62f, 0.78f, 0.f) * v.R * 100.f; Eye.Z = Gz + v.H * 100.f; At = C; At.Z = Gz + 300.f; }
			TestCam->SetActorLocationAndRotation(Eye, (At - Eye).Rotation()); PlayerOwner->SetViewTarget(TestCam);
			Hero->SetActorLocation(C + FVector(0.f, 0.f, 8000.f), false, nullptr, ETeleportType::TeleportPhysics); // Figur in der Naehe, damit Lichter und Details laden
			UE_LOG(LogTemp, Log, TEXT("WC_LANDTEST %s Boden %.1f m"), v.N, Gz / 100.f);
		}
		if (!bS18 && FMath::Fmod(T18 - 8.f, 3.f) > 2.3f) { bS18 = true; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("G_%02d_%s.png"), I, V[I].N), false, false); }
		return;
	}
	// Bewegungstest: Filmstreifen von der Seite (Biss, Schlag, Packen, Flug, Landung, Zucken)
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 17 && Hero)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static float T17 = 0.f, P17 = 0.f, Pc17 = 0.f, Start17 = -1.f; static int32 S17 = 0, N17 = 0; static TWeakObjectPtr<AWCGegner> G17; static bool bE17 = false; T17 += Dt; if (T17 < 6.f || bE17) { return; } P17 += Dt; Pc17 += Dt;
		const FVector Mid = WCOrte::Map(FVector(2600.f, 1850.f, 115.f));
		if (!TestCam) { FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP); TestCam->GetCameraComponent()->SetFieldOfView(48.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false; }
		if (!G17.IsValid() && S17 < 3) { Hero->ServerRevive(); Hero->SetActorLocation(Mid, false, nullptr, ETeleportType::TeleportPhysics); Hero->SetActorRotation(FRotator(0.f, 90.f, 0.f)); G17 = AWCKampf::Spawn(GetWorld(), S17 + 1, Mid + FVector(0.f, S17 == 0 ? 330.f : 250.f, 20.f), -90.f, 0); P17 = 0.f; N17 = 0; Start17 = -1.f; }
		const FVector Lk = S17 == 3 ? Mid : Hero->GetActorLocation() + FVector(0.f, 40.f, -15.f);
		TestCam->SetActorLocationAndRotation(Lk + FVector(-560.f, -60.f, 70.f), FRotator(-5.f, 5.f, 0.f)); PlayerOwner->SetViewTarget(TestCam);
		if (S17 < 3 && G17.IsValid())
		{
			const bool bGo = S17 == 2 ? (Hero->IsGrabbed() || Start17 >= 0.f) : (G17->GetLast().Len() > 0 || FVector::Dist2D(G17->GetActorLocation(), Hero->GetActorLocation()) < (S17 == 0 ? 320.f : 160.f));
			if (bGo && Start17 < 0.f) { Start17 = P17; Pc17 = 1.f; }
			const int32 Max = S17 == 2 ? 26 : 16;
			if (Start17 >= 0.f && Pc17 > (S17 == 2 ? 0.13f : 0.11f) && N17 < Max) { Pc17 = 0.f; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("F_%d_%02d.png"), S17 + 1, N17++), false, false); }
			if (N17 >= Max || P17 > 9.f) { G17->Destroy(); G17 = nullptr; ++S17; P17 = 0.f; }
		}
		else if (S17 == 3)
		{
			// Zucken in Ruhe: drei ruhende Gegner
			if (N17 != 0 && !G17.IsValid()) { N17 = 0; Pc17 = 0.f; Hero->SetActorLocation(WCOrte::Map(FVector(1700.f, 1500.f, 115.f)), false, nullptr, ETeleportType::TeleportPhysics); for (int32 k = 0; k < 3; ++k) { G17 = AWCKampf::Spawn(GetWorld(), k + 1, Mid + FVector(0.f, -130.f + k * 130.f, 20.f), 180.f, k, 1.f); } }
			if (Pc17 > 0.16f && P17 > 1.f && N17 < 12) { Pc17 = 0.f; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("F_4_%02d.png"), N17++), false, false); }
			if (N17 >= 12) { bE17 = true; UE_LOG(LogTemp, Log, TEXT("WC_FILM fertig")); }
		}
		return;
	}
	// Kampftest: Nummern ansehen, jeden Typ einzeln angreifen lassen (Biss, Schlag, Wurf, Blutung), dann die drei Runden kaempfen
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 14 && Hero)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static float T14 = 0.f, P14 = 0.f, Pic = 0.f; static int32 St14 = -1, N14 = 0; static TArray<TWeakObjectPtr<AWCGegner>> G14; static float H0 = 100.f; static int32 B0 = 0; static FString Seen;
		T14 += Dt; if (T14 < 6.f) { return; }
		P14 += Dt; Pic += Dt;
		const FVector Mid = WCOrte::Map(FVector(2600.f, 1950.f, 115.f));
		auto Next = [&](int32 S) { St14 = S; P14 = 0.f; Pic = 0.f; N14 = 0; Seen.Empty(); H0 = Hero->GetHealth(); B0 = Hero->GetBleed(); for (auto& G : G14) { if (G.IsValid()) { G->Destroy(); } } G14.Reset(); };
		if (!TestCam) { FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP); TestCam->GetCameraComponent()->SetFieldOfView(65.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false; }
		if (St14 < 0)
		{
			// Aufstellung: alle drei nebeneinander, ruhend
			Next(0); Hero->SetActorLocation(WCOrte::Map(FVector(2600.f, 1600.f, 115.f)), false, nullptr, ETeleportType::TeleportPhysics);
			for (int32 k = 0; k < 3; ++k) { G14.Add(AWCKampf::Spawn(GetWorld(), k + 1, WCOrte::Map(FVector(2780.f + k * 130.f, 1960.f, 130.f)), -90.f, k, 1.f)); }
			TestCam->SetActorLocationAndRotation(WCOrte::Map(FVector(2910.f, 1560.f, 190.f)), FRotator(-5.f, 90.f, 0.f)); PlayerOwner->SetViewTarget(TestCam); return;
		}
		if (St14 == 0)
		{
			if (P14 > 2.f && N14 == 0) { N14 = 1; FScreenshotRequest::RequestScreenshot(TEXT("X_00_aufstellung.png"), true, false); }
			if (P14 > 2.6f && N14 == 1) { N14 = 2; TestCam->SetActorLocationAndRotation(WCOrte::Map(FVector(2780.f, 1790.f, 165.f)), FRotator(-4.f, 90.f, 0.f)); }
			if (P14 > 3.4f && N14 == 2) { N14 = 3; FScreenshotRequest::RequestScreenshot(TEXT("X_01_nah.png"), true, false); }
			if (P14 > 4.f) { PlayerOwner->SetViewTarget(Hero); Next(1); }
			return;
		}
		if (St14 >= 1 && St14 <= 3)
		{
			if (G14.Num() == 0) { Hero->ServerRevive(); Hero->SetActorLocation(Mid, false, nullptr, ETeleportType::TeleportPhysics); PlayerOwner->SetControlRotation(FRotator(-8.f, 0.f, 0.f)); G14.Add(AWCKampf::Spawn(GetWorld(), St14, Mid + FVector(520.f, 60.f, 20.f), 180.f, 0)); H0 = 100.f; }
			AWCGegner* G = G14[0].Get();
			if (G && G->GetLast().Len() && !Seen.Contains(G->GetLast())) { Seen += G->GetLast() + TEXT(" "); FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("X_%d_%s.png"), St14, *G->GetLast()), true, false); }
			if (Pic > 0.9f && N14 < 14) { Pic = 0.f; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("X_t%d_%02d.png"), St14, N14++), true, false); }
			if (Hero->IsThrown() && !Seen.Contains(TEXT("geworfen"))) { Seen += TEXT("geworfen "); }
			static float Far14 = 0.f; if (P14 < 0.1f) { Far14 = 0.f; } Far14 = FMath::Max(Far14, (float)FVector::Dist2D(Hero->GetActorLocation(), Mid));
			if (P14 > (St14 == 3 ? 11.f : 9.f) || Hero->IsPlayerDead())
			{
				UE_LOG(LogTemp, Log, TEXT("WC_KAMPFTEST Gegner %d: %s Leben %.0f -> %.0f, Blutung %d, weitester Abstand %.0f cm"), St14, *Seen, H0, Hero->GetHealth(), Hero->GetBleed(), Far14);
				Next(St14 + 1);
			}
			return;
		}
		if (St14 == 4)
		{
			// Blutung tickt, dann Verband
			if (N14 == 0) { N14 = 1; Hero->ServerRevive(); Hero->AddBleed(3); H0 = Hero->GetHealth(); Hero->SetActorLocation(Mid, false, nullptr, ETeleportType::TeleportPhysics); }
			if (P14 > 5.f && N14 == 1) { N14 = 2; UE_LOG(LogTemp, Log, TEXT("WC_KAMPFTEST Blutung 3: Leben %.0f -> %.0f in 5 s, Verbaende %d"), H0, Hero->GetHealth(), Hero->CountItem(TEXT("Bandage"))); FScreenshotRequest::RequestScreenshot(TEXT("X_40_blutung.png"), true, false); }
			if (P14 > 5.6f && P14 < 8.4f) { if (N14 == 2) { N14 = 3; Hero->SetBandaging(true); } if (P14 > 6.8f && N14 == 3) { N14 = 4; FScreenshotRequest::RequestScreenshot(TEXT("X_41_verband.png"), true, false); } }
			if (P14 > 8.6f) { Hero->SetBandaging(false); UE_LOG(LogTemp, Log, TEXT("WC_KAMPFTEST nach Verband: Blutung %d, Leben %.0f, Verbaende %d"), Hero->GetBleed(), Hero->GetHealth(), Hero->CountItem(TEXT("Bandage"))); Next(5); }
			return;
		}
		if (St14 == 5)
		{
			// Nahkampf gegen Typ 1
			if (G14.Num() == 0) { Hero->ServerRevive(); Hero->SetActorLocation(Mid, false, nullptr, ETeleportType::TeleportPhysics); G14.Add(AWCKampf::Spawn(GetWorld(), 1, Mid + FVector(300.f, 0.f, 20.f), 180.f, 0)); }
			AWCGegner* G = G14[0].Get();
			if (G && !G->IsDead()) { const FVector D = G->GetActorLocation() - Hero->GetActorLocation(); PlayerOwner->SetControlRotation(FRotator(-5.f, D.Rotation().Yaw, 0.f)); if (D.Size2D() < 170.f) { Hero->MeleePressed(); } if (Pic > 0.7f && N14 < 6) { Pic = 0.f; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("X_5_faust%d.png"), N14++), true, false); } }
			if (!G || G->IsDead() || P14 > 12.f) { UE_LOG(LogTemp, Log, TEXT("WC_KAMPFTEST Nahkampf: Gegner %s nach %.1f s, Leben %.0f, Blutung %d"), (!G || G->IsDead()) ? TEXT("besiegt") : TEXT("lebt"), P14, Hero->GetHealth(), Hero->GetBleed()); Next(6); Hero->ServerRevive(); AWCKampf::Get(GetWorld(), true)->Start(); }
			return;
		}
		// Runden: mit der Waffe auf den naechsten Gegner schiessen
		static bool bEnd14 = false; if (bEnd14) { return; }
		AWCKampf* K = AWCKampf::Get(GetWorld(), false);
		AWCGegner* Best = nullptr; for (TActorIterator<AWCGegner> It(GetWorld()); It; ++It) { if (!It->IsDead() && (!Best || FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation()) < FVector::Dist(Best->GetActorLocation(), Hero->GetActorLocation()))) { Best = *It; } }
		if (Best && !Hero->IsThrown()) { const FVector Eye = PlayerOwner->PlayerCameraManager->GetCameraLocation(); PlayerOwner->SetControlRotation((Best->GetActorLocation() + FVector(0, 0, 25.f) - Eye).Rotation()); if (FVector::Dist(Best->GetActorLocation(), Hero->GetActorLocation()) < 700.f) { if (Hero->GetAmmo() > 0) { Hero->FirePressed(); Hero->FireReleased(); } else { Hero->ReloadPressed(); } } }
		if (Pic > 3.f && N14 < 16) { Pic = 0.f; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("X_6_runde%02d.png"), N14++), true, false); }
		static int32 Died = 0; if (Hero->IsPlayerDead()) { ++Died; if (Died == 1) { FScreenshotRequest::RequestScreenshot(TEXT("X_7_tot.png"), true, false); } if (Died == 60) { UE_LOG(LogTemp, Log, TEXT("WC_KAMPFTEST in Runde %d gestorben, nochmal"), K ? K->Round : 0); } if (Died > 90) { Died = 0; Hero->PickupItem(TEXT("AmmoBox")); Hero->ServerRevive(); } }
		if ((K && K->IsWon()) || P14 > 150.f) { UE_LOG(LogTemp, Log, TEXT("WC_KAMPFTEST Runden: %s nach %.0f s, Runde %d, Leben %.0f, Blutung %d"), K && K->IsWon() ? TEXT("gewonnen") : TEXT("nicht fertig"), P14, K ? K->Round : 0, Hero->GetHealth(), Hero->GetBleed()); UE_LOG(LogTemp, Log, TEXT("WC_KAMPFTEST fertig")); bEnd14 = true; }
		return;
	}
	// Koop-Fahrt: der Mitspieler laeuft zum naechsten Auto, steigt ein und faehrt; beide schreiben auf, was sie sehen
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 13)
	{
		if (MenuPage > 0) { SetMenu(0); }
		static float T13 = 0.f, Lg = 0.f; static bool bShot13 = false; T13 += Dt; Lg += Dt;
		const bool bCl = GetWorld()->GetNetMode() == NM_Client;
		AWCCar* Mine = Cast<AWCCar>(GetOwningPawn());
		if (bCl && Hero && T13 > 5.f)
		{
			AWCCar* Best = nullptr; for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->Model > 0 && (!Best || FVector::Dist2D(It->GetActorLocation(), Hero->GetActorLocation()) < FVector::Dist2D(Best->GetActorLocation(), Hero->GetActorLocation()))) { Best = *It; } }
			if (Best) { const FVector D = (Best->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D(); Hero->AddMovementInput(D, 1.f); if (FVector::Dist2D(Best->GetActorLocation(), Hero->GetActorLocation()) < 420.f) { Hero->ServerEnterCar(Best); } }
		}
		if (bCl && Mine) { static float Dv = 0.f; Dv += Dt; Mine->TouchInput = Dv < 5.f ? FVector2D(0.f, -0.7f) : FVector2D(0.f, 1.f); if (Dv > 7.f) { Mine->TouchInput = FVector2D::ZeroVector; Mine->RequestExit(); } }
		if (Lg > 0.5f)
		{
			Lg = 0.f;
			for (TActorIterator<AWCCar> It(GetWorld()); It; ++It)
			{
				if ((bCl && *It == Mine) || (!bCl && It->HasDriver())) { UE_LOG(LogTemp, Log, TEXT("WC_KOOPAUTO %s %s x=%.0f y=%.0f v=%.0f km/h Raeder=%.0f"), bCl ? TEXT("Mitspieler") : TEXT("Gastgeber"), It->GetCarName(), It->GetActorLocation().X, It->GetActorLocation().Y, It->GetSpeedKmh(), It->NetSteer); }
			}
			if (bCl && Hero && T13 > 25.f) { UE_LOG(LogTemp, Log, TEXT("WC_KOOPAUTO zu Fuss x=%.0f y=%.0f sichtbar=%d"), Hero->GetActorLocation().X, Hero->GetActorLocation().Y, Hero->IsHidden() ? 0 : 1); if (T13 > 28.f) { UE_LOG(LogTemp, Log, TEXT("WC_KOOPAUTO fertig")); } }
		}
		return;
	}
	// Autotest: jeden Wagen ansehen, dann wirklich fahren (0-100, Vollbremsung, Kurve)
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 12)
	{
		if (MenuPage > 0) { SetMenu(0); }
		if (bPauseMenu) { SetPauseMenu(false); }
		static float T12 = 0.f; static int32 Step12 = -1; static int32 Ph = 0; static float Pt = 0.f, T100 = 0.f, D0 = 0.f, VMax = 0.f, Yaw0 = 0.f; static FVector P0; static TArray<AWCCar*> L12; static bool bS12 = false; static TWeakObjectPtr<AWillow_CityCharacter> Me12;
		T12 += Dt; if (T12 < 6.f) { return; }
		if (Hero) { Me12 = Hero; }
		if (L12.Num() == 0) { for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { L12.Add(*It); } L12.Sort([](const AWCCar& A, const AWCCar& B) { return A.Model < B.Model; }); for (int32 k = L12.Num() - 1; k > 0; --k) { if (L12[k]->Model == L12[k - 1]->Model) { L12.RemoveAt(k); } } }
		if (!TestCam)
		{
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
			TestCam->GetCameraComponent()->SetFieldOfView(55.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		const int32 NL = L12.Num(), I = (int32)((T12 - 6.f) / 1.6f);
		if (I < NL)
		{
			if (I != Step12) { Step12 = I; bS12 = false; AWCCar* K = L12[I]; const FVector D = (K->GetActorForwardVector() * 1.f + K->GetActorRightVector() * (FMath::Abs(K->GetActorLocation().X) > 0.f ? -0.85f : 0.85f) + FVector(0, 0, 0.42f)).GetSafeNormal(); const FVector C0 = K->GetActorLocation() - FVector(0, 0, 10.f); const FVector E = C0 + D * (K->HalfL * 3.1f); TestCam->SetActorLocationAndRotation(E, (C0 - E).Rotation()); PlayerOwner->SetViewTarget(TestCam); }
			if (!bS12 && FMath::Fmod(T12 - 6.f, 1.6f) > 1.1f) { bS12 = true; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("K_%02d.png"), (int32)L12[I]->Model), true, false); }
			return;
		}
		static int32 Dr = 0;
		if (Dr >= NL) { static bool bD = false; if (!bD) { bD = true; UE_LOG(LogTemp, Log, TEXT("WC_AUTOTEST fertig")); } return; }
		AWCCar* K = L12[Dr]; Pt += Dt;
		if (Ph == 0)
		{
			// auf die lange Landstrasse stellen und einsteigen
			K->SetActorLocationAndRotation((WCOrte::Aktiv() ? WCOrte::G(-1450.f, 286.5f, 2.f) : FVector(-48500.f, 150.f, 200.f)), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics); K->Settle();
			if (Me12.IsValid() && !K->HasDriver()) { Me12->SetActorLocation(K->GetActorLocation() + FVector(0.f, 250.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics); K->Enter(Me12.Get()); }
			Ph = 1; Pt = 0.f; T100 = 0.f; VMax = 0.f; return;
		}
		if (Ph == 1)
		{
			if (Pt < 0.4f) { P0 = K->GetActorLocation(); K->TouchInput = FVector2D::ZeroVector; return; }
			K->TouchInput = FVector2D(FMath::Clamp(-(K->GetActorLocation().Y - (WCOrte::Aktiv() ? WCOrte::G(0.f, 286.5f).Y : 150.f)) * 0.002f - K->GetActorRotation().Yaw * 0.06f, -0.3f, 0.3f), -1.f);
			const float V = K->GetSpeedKmh(); VMax = FMath::Max(VMax, V);
			if (T100 <= 0.f && V >= 100.f) { T100 = Pt - 0.4f; }
			if (Pt > 3.0f && Pt - Dt <= 3.0f) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("K_f%02d.png"), (int32)K->Model), true, false); }
			if ((T100 > 0.f && Pt > T100 + 0.5f) || Pt > 17.f || K->GetActorLocation().X > -6000.f) { Ph = 2; D0 = K->GetActorLocation().X; VMax = V; Pt = 0.f; }
			return;
		}
		if (Ph == 2)
		{
			K->TouchInput = FVector2D(0.f, 1.f);
			if (K->GetSpeedKmh() < 3.f || Pt > 14.f) { UE_LOG(LogTemp, Log, TEXT("WC_AUTOTEST %d %s: 0-100 %.1f s, Bremsweg aus %.0f km/h %.1f m in %.1f s, Spur %.0f cm"), (int32)K->Model, K->GetCarName(), T100, VMax, (K->GetActorLocation().X - D0) / 100.f, Pt, K->GetActorLocation().Y - (WCOrte::Aktiv() ? WCOrte::G(0.f, 286.5f).Y : 150.f)); Ph = 3; Pt = 0.f; Yaw0 = 0.f; }
			return;
		}
		// Kurve: langsam voll einschlagen, Wendekreis und Seitenhalt
		static float LastYaw = 0.f; static float MinX = 1e9f, MaxX = -1e9f;
		if (Pt - Dt <= 0.f) { LastYaw = K->GetActorRotation().Yaw; MinX = 1e9f; MaxX = -1e9f; K->SetActorLocation(FVector(K->GetActorLocation().X, K->GetActorLocation().Y, K->GetActorLocation().Z)); }
		K->TouchInput = FVector2D(1.f, K->GetSpeedKmh() > 14.f ? 0.f : -0.5f);
		Yaw0 += FMath::UnwindDegrees(K->GetActorRotation().Yaw - LastYaw); LastYaw = K->GetActorRotation().Yaw; MinX = FMath::Min(MinX, (float)K->GetActorLocation().X); MaxX = FMath::Max(MaxX, (float)K->GetActorLocation().X);
		if (FMath::Abs(Yaw0) > 300.f || Pt > 14.f)
		{
			UE_LOG(LogTemp, Log, TEXT("WC_AUTOTEST %d %s: Drehung %.0f Grad in %.1f s, Wendekreis %.1f m"), (int32)K->Model, K->GetCarName(), Yaw0, Pt, (MaxX - MinX) / 100.f);
			K->TouchInput = FVector2D::ZeroVector; K->RequestExit(); K->SetActorLocation((WCOrte::Aktiv() ? WCOrte::G(-575.f + (Dr % 20) * 13.f, -50.f + (Dr / 20) * 15.f, 2.f) : FVector(-100000.f, -60000.f + Dr * 2500.f, 200.f)), false, nullptr, ETeleportType::TeleportPhysics); ++Dr; Ph = 0; Pt = 0.f;
		}
		return;
	}
	// Stadttest: jedes Haus ansehen und durch die Tuer hineinlaufen, Gehwege, Park, Strasse zur Halle
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 4 && Hero)
	{
		if (MenuPage > 0) { SetMenu(0); }
		if (bPauseMenu) { SetPauseMenu(false); }
		static float T4 = 0.f; static int32 Step4 = -1; static float Walk4 = 0.f; static bool bTele = false; static bool bShot4 = false;
		T4 += Dt;
		auto C = [](float X, float Y, float Z) { return WCOrte::MapCity(X, Y, Z); };
		if (!TestCam)
		{
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
			TestCam->GetCameraComponent()->SetFieldOfView(80.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		struct FV { const TCHAR* N; FVector A, B; };
		const FV V[] = { { TEXT("luft"), C(70, -80, 60), C(0, 0, 0) }, { TEXT("boulevard"), C(-50, -4, 3), C(20, 1, 2) }, { TEXT("rathaus"), C(-18, 3, 3), C(-28, 18, 4.5f) }, { TEXT("krankenhaus"), C(42, 2, 4), C(28, 16, 4.5f) }, { TEXT("feuerwehr"), C(4, -18, 4), C(-12, -28, 4) }, { TEXT("wache"), C(-22, 4, 5), C(-36, -18, 4) }, { TEXT("cafe"), C(50, -2, 4), C(41, -17, 3) }, { TEXT("markt"), C(-14, 48, 4), C(-28, 62, 3) }, { TEXT("schule"), C(12, 48, 4), C(28, 62, 4) }, { TEXT("bank"), C(56, 8, 5), C(72, 24, 5) }, { TEXT("tankstelle"), C(56, -36, 4), C(72, -24, 2) },
			{ TEXT("wohn_west"), C(-56, 8, 5), C(-72, 24, 5) }, { TEXT("wohn_sued"), C(42, -48, 5), C(28, -64, 5) }, { TEXT("stadt_west"), C(-56, -36, 4), C(-72, -22, 4) }, { TEXT("stadt_sued"), C(-14, -48, 4), C(-28, -64, 4) }, { TEXT("park"), C(33, -10, 4), C(18, -26, 0.5f) }, { TEXT("kreuzung"), C(14, 12, 7), C(-2, -2, 0) }, { TEXT("strasse_halle"), C(96, 3, 4), FVector(-30000.f, 0.f, 200.f) }, { TEXT("halle_fern"), FVector(-6000.f, -500.f, 500.f), FVector(3000.f, 1800.f, 400.f) }, { TEXT("halle"), FVector(1500.f, -500.f, 350.f), FVector(3000.f, 1500.f, 350.f) }, { TEXT("start"), C(-19, -10, 2.4f), C(-36, -8, 2) } };
		const int32 NV4 = UE_ARRAY_COUNT(V); const int32 I = (int32)((T4 - 6.f) / 2.6f);
		if (T4 < 6.f) { return; }
		if (I < NV4)
		{
			static int32 Last = -1;
			if (I != Last) { Last = I; bShot4 = false; TestCam->SetActorLocationAndRotation(V[I].A, (V[I].B - V[I].A).Rotation()); PlayerOwner->SetViewTarget(TestCam); }
			if (!bShot4 && FMath::Fmod(T4 - 6.f, 2.6f) > 1.9f) { bShot4 = true; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("T_%02d_%s.png"), I, V[I].N), false, false); }
			return;
		}
		// Laufen: Start (hingestellt), dann Punkte der Reihe nach zu Fuss
		struct FW { const TCHAR* N; FVector P; bool bTele; };
		const FW Wk[] = { { TEXT("Rathaus Start"), C(-28, 9, .17f), true }, { TEXT("Rathaus Stufen"), C(-28, 13.6f, .62f), false }, { TEXT("Rathaus Tür"), C(-28, 16, .77f), false }, { TEXT("Rathaus links"), C(-34, 18, .77f), false }, { TEXT("Rathaus hinten"), C(-34, 27, .77f), false },
			{ TEXT("Krankenhaus Start"), C(32.5f, 12.6f, .17f), true }, { TEXT("Krankenhaus Tür davor"), C(28, 13.2f, .17f), false }, { TEXT("Krankenhaus innen"), C(28, 17.2f, .33f), false }, { TEXT("Krankenhaus rechts"), C(34, 18, .33f), false },
			{ TEXT("Schule Start"), C(28, 56.6f, .17f), true }, { TEXT("Schule innen"), C(28, 61, .33f), false }, { TEXT("Bank Start"), C(64.6f, 22.67f, .17f), true }, { TEXT("Bank innen"), C(70, 22.67f, .33f), false }, { TEXT("Tankstelle Start"), C(64.6f, -25.4f, .17f), true }, { TEXT("Tankstelle innen"), C(72.4f, -25.4f, .33f), false },
			{ TEXT("Wohnblock West Start"), C(-64.6f, 24, .17f), true }, { TEXT("Wohnblock West innen"), C(-70.5f, 24, .33f), false }, { TEXT("Wohnblock Süd Start"), C(28, -56.4f, .17f), true }, { TEXT("Wohnblock Süd innen"), C(28, -61.5f, .33f), false }, { TEXT("Stadthaus West Start"), C(-64.6f, -20.5f, .17f), true }, { TEXT("Stadthaus West innen"), C(-70.2f, -20.5f, .33f), false }, { TEXT("Stadthaus Süd Start"), C(-29.5f, -56.4f, .17f), true }, { TEXT("Stadthaus Süd innen"), C(-29.5f, -61.2f, .33f), false },
			{ TEXT("Wache Start"), C(-21, -9, .17f), true }, { TEXT("Wache Gehweg"), C(-24, -6.6f, .17f), false }, { TEXT("Wache Gehweg 2"), C(-36, -6.6f, .17f), false }, { TEXT("Wache Vorplatz"), C(-36, -9.5f, .17f), false }, { TEXT("Wache Tür"), C(-36, -17.4f, .57f), false }, { TEXT("Cafe Start"), C(42, -8.4f, .17f), true }, { TEXT("Cafe innen"), C(41.9f, -14.8f, .17f), false }, { TEXT("Markt Start"), C(-28, 56.4f, .17f), true }, { TEXT("Markt innen"), C(-28, 61.4f, .17f), false },
			{ TEXT("Park Start"), C(20, -8.4f, .17f), true }, { TEXT("Park Brunnen"), C(20, -19.2f, .22f), false }, { TEXT("Park Bank"), C(15.6f, -19.4f, .2f), false }, { TEXT("Zebra Start"), C(8.4f, 8.4f, .17f), true }, { TEXT("Zebra hinüber"), C(8.4f, -8.4f, .17f), false }, { TEXT("Halle Start"), WCOrte::Map(FVector(3000.f, 300.f, 2.f)), true }, { TEXT("Halle Tor"), WCOrte::Map(FVector(3000.f, 1700.f, 16.f)), false } };
		if (Step4 < 0)
		{
			TArray<FTransform> Sp; AWCWorld::GetHideSpots(Sp); int32 Bad = 0;
			for (int32 s = 0; s < Sp.Num(); ++s)
			{
				const FVector L = Sp[s].GetLocation(); FHitResult H; FCollisionQueryParams Q; Q.AddIgnoredActor(Hero);
				for (TActorIterator<AActor> It(GetWorld()); It; ++It) { if (It->GetClass()->GetName().Contains(TEXT("Stick")) || It->GetClass()->GetName().Contains(TEXT("Usb"))) { Q.AddIgnoredActor(*It); } }
				const bool bFloor = GetWorld()->LineTraceSingleByChannel(H, L + FVector(0, 0, 8), L - FVector(0, 0, 60), ECC_Visibility, Q);
				const bool bIn = GetWorld()->OverlapAnyTestByChannel(L + FVector(0, 0, 5), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(2.f), Q);
				bool bStand = false; for (int32 a = 0; a < 16 && !bStand; ++a) { const FVector D = FVector(FMath::Cos(a * 0.3927f), FMath::Sin(a * 0.3927f), 0.f) * 110.f; bStand = !GetWorld()->OverlapAnyTestByChannel(L + D + FVector(0, 0, 130), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(35.f, 80.f), Q); }
				const bool bOk = bFloor && H.Distance < 14.f && !bIn && bStand; Bad += bOk ? 0 : 1;
				if (!bOk) { UE_LOG(LogTemp, Log, TEXT("WC_VERSTECK schlecht %d: Boden %s Abstand %.0f, in Wand %s, Platz daneben %s, trifft %s (%.1f, %.1f)"), s, bFloor ? TEXT("ja") : TEXT("nein"), H.Distance - 8.f, bIn ? TEXT("ja") : TEXT("nein"), bStand ? TEXT("ja") : TEXT("nein"), *GetNameSafe(H.GetActor()), (L.X + 60000.f) / 100.f, -L.Y / 100.f); }
			}
			UE_LOG(LogTemp, Log, TEXT("WC_VERSTECK %d Stellen, %d schlecht"), Sp.Num(), Bad);
		}
		if (Step4 < 0) { PlayerOwner->SetViewTarget(Hero); Step4 = 0; Walk4 = 0.f; bTele = false; for (TActorIterator<AWCDoor> It(GetWorld()); It; ++It) { if (!It->MeshPath.IsEmpty() && !It->IsOpen()) { It->Toggle(); } } return; }
		if (Step4 >= (int32)UE_ARRAY_COUNT(Wk)) { return; }
		const FVector G = Wk[Step4].P;
		if (Wk[Step4].bTele && !bTele) { bTele = true; Walk4 = 0.f; Hero->SetActorLocation(G + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics); return; }
		FVector D = G - Hero->GetActorLocation(); const float Foot = Hero->GetActorLocation().Z - 97.f; D.Z = 0.f; Walk4 += Dt;
		const bool bAt = D.Size() < 45.f && FMath::Abs(Foot - G.Z) < 45.f;
		if ((Wk[Step4].bTele && Walk4 > 0.9f) || (!Wk[Step4].bTele && (bAt || Walk4 > 10.f)))
		{
			if (!Wk[Step4].bTele) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("T_w%02d.png"), Step4), false, false); }
			UE_LOG(LogTemp, Log, TEXT("WC_STADTTEST %s %s: Rest %.0f cm, Hoehe %.0f (soll %.0f)"), bAt ? TEXT("OK") : TEXT("FEST"), Wk[Step4].N, D.Size(), Foot, G.Z);
			++Step4; Walk4 = 0.f; bTele = false;
			if (Step4 >= (int32)UE_ARRAY_COUNT(Wk)) { UE_LOG(LogTemp, Log, TEXT("WC_STADTTEST fertig")); }
			return;
		}
		PlayerOwner->SetControlRotation(FRotator(-10.f, D.Rotation().Yaw, 0.f));
		if (!Wk[Step4].bTele) { Hero->AddMovementInput(D.GetSafeNormal(), 0.6f); }
		return;
	}
	// Verkehrstest: an Strasse und Kreuzung zusehen, einem Wagen folgen, sich einem Wagen in den Weg stellen
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 5)
	{
		if (MenuPage > 0) { SetMenu(0); }
		if (bPauseMenu) { SetPauseMenu(false); }
		const float P5 = TourClock; TourClock += Dt;
		auto A5 = [&](float T) { return TourClock > T && P5 <= T; };
		static TWeakObjectPtr<AWCTrafficCar> Car; static float MinGap = 1.e6f; static bool bStand = false;
		if (!TestCam && TourClock > 6.f)
		{
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
			TestCam->GetCameraComponent()->SetFieldOfView(80.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false; PlayerOwner->SetViewTarget(TestCam);
		}
		if (!TestCam) { return; }
		auto Nearest = [&]() { AWCTrafficCar* B = nullptr; float BD = MAX_flt; for (TActorIterator<AWCTrafficCar> It(GetWorld()); It; ++It) { const float D = FVector::Dist2D(It->GetActorLocation(), WCOrte::MapCity(0.f, 0.f)); if (D < BD) { BD = D; B = *It; } } return B; };
		if (A5(7.f) || A5(22.f) || A5(37.f) || A5(52.f)) { Car = Nearest(); }
		const int32 Seg = (int32)((TourClock - 7.f) / 15.f);
		if (Seg < 4 && Car.IsValid())
		{
			const FVector F = Car->GetActorForwardVector(), L = Car->GetActorLocation();
			TestCam->SetActorLocationAndRotation(L + (Seg % 2 == 0 ? -F * 850.f : F * 900.f) + FVector(-F.Y, F.X, 0.f) * (Seg % 2 == 0 ? 120.f : 380.f) + FVector(0, 0, Seg % 2 == 0 ? 320.f : 190.f), FRotator::ZeroRotator);
			TestCam->SetActorRotation((L + F * (Seg % 2 == 0 ? 700.f : 0.f) - TestCam->GetActorLocation()).Rotation());
		}
		else if (TourClock < 97.f) { const bool bX = TourClock < 82.f; TestCam->SetActorLocationAndRotation(bX ? WCOrte::MapCity(16.f, 14.f, 9.f) : WCOrte::MapCity(-44.f, 7.f, 3.2f), FRotator::ZeroRotator); TestCam->SetActorRotation(((bX ? WCOrte::MapCity(0.f, 0.f, 0.f) : WCOrte::MapCity(30.f, -2.f, 0.6f)) - TestCam->GetActorLocation()).Rotation()); }
		else if (Hero)
		{
			// Spieler stellt sich 22 m vor den naechsten fahrenden Wagen: er muss anhalten
			if (A5(97.5f))
			{
				Car = nullptr; float BD = MAX_flt;
				for (TActorIterator<AWCTrafficCar> It(GetWorld()); It; ++It) { if (!It->bTurn && It->Len - It->S > 2500.f && It->Speed > 350.f) { const float D = FVector::Dist2D(It->GetActorLocation(), WCOrte::MapCity(0.f, 0.f)); if (D < BD) { BD = D; Car = *It; } } }
				if (Car.IsValid()) { Hero->SetActorLocation(Car->GetActorLocation() + Car->GetActorForwardVector() * 1500.f + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics); bStand = true; }
				UE_LOG(LogTemp, Log, TEXT("WC_VERKEHRTEST im Weg: %s"), Car.IsValid() ? TEXT("ja") : TEXT("kein Wagen"));
			}
			if (bStand && Car.IsValid())
			{
				const float D = FVector::Dist2D(Hero->GetActorLocation(), Car->GetActorLocation()); MinGap = FMath::Min(MinGap, D);
				const FVector F = Car->GetActorForwardVector(), M = (Hero->GetActorLocation() + Car->GetActorLocation()) * 0.5f;
				TestCam->SetActorLocation(M + FVector(-F.Y, F.X, 0.f) * -700.f + FVector(0, 0, 320.f)); TestCam->SetActorRotation((M - TestCam->GetActorLocation()).Rotation());
				if (A5(109.f)) { UE_LOG(LogTemp, Log, TEXT("WC_VERKEHRTEST Abstand zum Spieler %.0f cm (kleinster %.0f), Tempo %.0f"), D, MinGap, Car->Speed); }
			}
		}
		for (float T : { 12.f, 19.f, 27.f, 34.f, 42.f, 49.f, 57.f, 64.f, 70.f, 78.f, 86.f, 94.f, 108.f }) { if (A5(T)) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("V_%03d.png"), (int32)T), false, false); } }
		if (A5(111.f)) { UE_LOG(LogTemp, Log, TEXT("WC_VERKEHR fertig")); }
		return;
	}
	// Lebenstest: zusehen, was die Figuren von selbst tun (Kamera folgt abwechselnd jemandem, der etwas tut)
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 6)
	{
		if (MenuPage > 0) { SetMenu(0); }
		if (bPauseMenu) { SetPauseMenu(false); }
		static int32 Shot = 0; static float Next = 12.f; static TWeakObjectPtr<AWCNpc> Star; static bool bTook = true; static TMap<FString, int32> Count; static uint8 Want = 0;
		TourClock += Dt;
		if (!TestCam)
		{
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
			TestCam->GetCameraComponent()->SetFieldOfView(75.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false;
			PlayerOwner->SetViewTarget(TestCam);
			for (TActorIterator<AWCDoor> It(GetWorld()); It; ++It) { break; }
		}
		if (TourClock > Next && Shot < 44)
		{
			// naechstes Motiv: reihum Laufen, Tippen, Reden, Greifen, Trinken, Akte, Becher, Passant
			Want = (Want + 1) % 8; TArray<AWCNpc*> C;
			for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It)
			{
				if (It->Life == 0) { continue; }
				const bool bOk = Want == 0 ? It->GetAct() == EWCAct::Walk : Want == 1 ? It->GetAct() == EWCAct::Type : Want == 2 ? It->GetAct() == EWCAct::Talk : Want == 3 ? It->GetAct() == EWCAct::Reach : Want == 4 ? It->GetAct() == EWCAct::Drink : Want == 5 ? It->GetCarry() == 1 : Want == 6 ? It->GetCarry() == 2 : It->Life == 2;
				if (bOk) { C.Add(*It); }
			}
			if (C.Num() > 0) { Star = C[FMath::RandRange(0, C.Num() - 1)]; Next = TourClock + 3.2f; bTook = false; } else { Next = TourClock + 0.3f; }
		}
		if (Star.IsValid())
		{
			const FVector A = Star->GetActorLocation() + FVector(0.f, 0.f, 25.f); const FRotator R(0.f, Star->GetActorRotation().Yaw + (Want == 0 || Want == 7 ? 200.f : 40.f), 0.f);
			FVector Cp = A + R.Vector() * 260.f + FVector(0.f, 0.f, 50.f);
			FHitResult Hit; FCollisionQueryParams Q; Q.AddIgnoredActor(Star.Get());
			if (GetWorld()->LineTraceSingleByChannel(Hit, A, Cp, ECC_Visibility, Q)) { Cp = Hit.ImpactPoint + (A - Cp).GetSafeNormal() * 25.f; }
			TestCam->SetActorLocationAndRotation(Cp, (A - Cp).Rotation());
			if (!bTook && TourClock > Next - 1.2f)
			{
				bTook = true;
				static const TCHAR* WN[] = { TEXT("laufen"), TEXT("tippen"), TEXT("reden"), TEXT("greifen"), TEXT("trinken"), TEXT("akte"), TEXT("becher"), TEXT("passant") };
				FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("L_%02d_%s.png"), Shot, WN[Want]), false, false); ++Shot;
				UE_LOG(LogTemp, Log, TEXT("WC_LEBEN Bild %d %s bei %s"), Shot - 1, WN[Want], *A.ToCompactString());
			}
		}
		if (TourClock > 220.f)
		{
			int32 N[6] = {}, Far = 0, Sit = 0, All = 0;
			for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It) { if (It->Life == 0) { continue; } ++All; ++N[(int32)It->GetAct()]; if (It->bSitting) { ++Sit; } }
			UE_LOG(LogTemp, Log, TEXT("WC_LEBEN am Ende: %d Figuren, %d sitzen, stehen %d, laufen %d, tippen %d, reden %d, greifen %d, trinken %d"), All, Sit, N[0], N[1], N[2], N[3], N[4], N[5]);
			UE_LOG(LogTemp, Log, TEXT("WC_LEBEN fertig")); CVarWCCafeTest->Set(0, ECVF_SetByConsole);
		}
		return;
	}
	// Leistungsmessung: feste Blickpunkte, je 5 s; Schilder-Rundgang: jedes Schild der Stadt von vorn
	if (bTourAllowed && PlayerOwner && (CVarWCCafeTest.GetValueOnGameThread() == 7 || CVarWCCafeTest.GetValueOnGameThread() == 8))
	{
		if (MenuPage > 0) { SetMenu(0); }
		if (bPauseMenu) { SetPauseMenu(false); }
		const bool bPerf = CVarWCCafeTest.GetValueOnGameThread() == 7;
		struct FV { FString N; FVector From, To; };
		static TArray<FV> V; static int32 Idx = -1; static float T = 0.f; static TArray<float> Ms, Gt, Rt, Gp; static int64 Dc = 0, Tri = 0; static int32 AB = 1; static TArray<float> MsA, GpA;
		TourClock += Dt;
		if (TourClock < 8.f) { return; }
		if (!TestCam)
		{
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
			TestCam->GetCameraComponent()->SetFieldOfView(80.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false;
			const FWCHouse& W = WCOrte::House(1); const FWCHouse& M = WCOrte::House(2); const FWCHouse& C = WCOrte::House(0);
			if (bPerf)
			{
				PlayerOwner->ConsoleCommand(TEXT("t.MaxFPS 0")); PlayerOwner->ConsoleCommand(TEXT("r.VSync 0")); PlayerOwner->ConsoleCommand(TEXT("stat unit")); PlayerOwner->ConsoleCommand(TEXT("r.ScreenPercentage 200"));
				V = { { TEXT("Start"), WCOrte::MapCity(-19.f, -8.6f, 1.9f), WCOrte::MapCity(-36.f, -14.f, 2.6f) }, { TEXT("Strasse_lang"), WCOrte::MapCity(-60.f, 0.f, 2.2f), WCOrte::MapCity(60.f, 0.f, 2.6f) },
					{ TEXT("WCPD_aussen"), W.At(15.5f, -24.5f, 6.2f), W.At(0, -5, 3.5f) }, { TEXT("WCPD_Halle"), W.At(1.2f, -6.5f, 2.1f), W.At(-1.5f, 2, 2.2f) }, { TEXT("WCPD_Buero2"), W.At(3, -2, 6.5f), W.At(7, -5.2f, 5.2f) },
					{ TEXT("Markt_aussen"), M.At(9.8f, -14.8f, 4.2f), M.At(0, -3, 2.5f) }, { TEXT("Markt_innen"), M.At(-5.1f, -3.7f, 2.35f), M.At(1, 1, 1) }, { TEXT("Cafe_innen"), C.At(3.2f, -3.3f, 1.9f), C.At(-2.5f, 1.5f, 1) },
					{ TEXT("Halle"), FVector(1500.f, 1700.f, 260.f), FVector(3000.f, 2800.f, 150.f) }, { TEXT("Dachblick"), WCOrte::MapCity(60.f, 70.f, 32.f), WCOrte::MapCity(0.f, 0.f, 0.f) } };
			}
			else
			{
				TMap<FString, int32> Seen;
				for (TObjectIterator<UTextRenderComponent> It; It; ++It)
				{
					if (It->GetWorld() != GetWorld()) { continue; }
					const FString S = It->Text.ToString(); const FVector L = It->GetComponentLocation();
					const FString Key = FString::Printf(TEXT("%s_%d"), *S, FMath::RoundToInt(It->GetComponentRotation().Yaw / 90.f));
					if ((L.Size2D() > 17000.f && FVector::Dist2D(L, WCOrte::MapCity(0.f, 0.f)) > 17000.f) || Seen.FindOrAdd(Key)++ > 0) { continue; }
					V.Add({ S.Replace(TEXT(" "), TEXT("_")).Replace(TEXT("."), TEXT("")).Replace(TEXT("'"), TEXT("")).Replace(TEXT("/"), TEXT("")), L + It->GetForwardVector() * FMath::Max(90.f, It->WorldSize * 7.f), L });
				}
				UE_LOG(LogTemp, Log, TEXT("WC_SCHILDER %d verschiedene"), V.Num());
			}
		}
		const float Len = bPerf ? 5.f : 1.2f;
		if (bPerf && Idx >= 0 && AB == 0 && T > Len)
		{
			// A (alte Einstellungen) fertig, jetzt B (neue) am selben Blickpunkt im selben Lauf
			AB = 1; MsA = Ms; GpA = Gp; Ms.Reset(); Gt.Reset(); Rt.Reset(); Gp.Reset(); T = 0.f;
			for (TActorIterator<AWCWorld> It(GetWorld()); It; ++It) { It->bBudgetOff = false; }
			PlayerOwner->ConsoleCommand(TEXT("r.SSR.Quality 0")); PlayerOwner->ConsoleCommand(TEXT("r.ReflectionMethod 0"));
		}
		if (Idx < 0 || T > Len)
		{
			if (bPerf && Idx >= 0 && Ms.Num() > 5)
			{
				auto Avg = [](const TArray<float>& A) { float S = 0.f; for (float F : A) { S += F; } return A.Num() ? S / A.Num() : 0.f; };
				TArray<float> So = Ms; So.Sort();
				UE_LOG(LogTemp, Log, TEXT("WC_AB %-13s vorher %.1f FPS (GPU %.1f ms)  nachher %.1f FPS (GPU %.1f ms)"), *V[Idx].N, 1000.f / FMath::Max(Avg(MsA), 0.01f), Avg(GpA), 1000.f / Avg(Ms), Avg(Gp));
				UE_LOG(LogTemp, Log, TEXT("WC_PERF %-13s FPS=%.1f  ms=%.1f  langsamste1%%=%.1f  Game=%.1f Render=%.1f GPU=%.1f  DrawCalls=%lld  Dreiecke=%lldk"), *V[Idx].N, 1000.f / Avg(Ms), Avg(Ms), So[FMath::Clamp((int32)(So.Num() * 0.99f), 0, So.Num() - 1)], Avg(Gt), Avg(Rt), Avg(Gp), Dc / Ms.Num(), Tri / Ms.Num() / 1000);
			}
			++Idx; T = 0.f; Ms.Reset(); Gt.Reset(); Rt.Reset(); Gp.Reset(); Dc = Tri = 0;
			if (Idx >= V.Num())
			{
				const FPlatformMemoryStats Mem = FPlatformMemory::GetStats();
				UE_LOG(LogTemp, Log, TEXT("WC_PERF Speicher=%llu MB, Bauteile=%d"), Mem.UsedPhysical / 1048576, [&]() { int32 N = 0; for (TActorIterator<AWCWorld> It(GetWorld()); It; ++It) { TArray<UPrimitiveComponent*> A; It->GetComponents(A); N += A.Num(); } return N; }());
				UE_LOG(LogTemp, Log, TEXT("WC_MESS fertig")); Idx = 0; CVarWCCafeTest->Set(0, ECVF_SetByConsole); return;
			}
			TestCam->SetActorLocationAndRotation(V[Idx].From, (V[Idx].To - V[Idx].From).Rotation()); PlayerOwner->SetViewTarget(TestCam);
			if (bPerf) { AB = 0; for (TActorIterator<AWCWorld> It(GetWorld()); It; ++It) { It->bBudgetOff = true; } PlayerOwner->ConsoleCommand(TEXT("r.SSR.Quality 1")); PlayerOwner->ConsoleCommand(TEXT("r.ReflectionMethod 2")); }
		}
		const float PT = T; T += Dt;
		if (bPerf && T > 2.f)
		{
			Ms.Add(Dt * 1000.f); Gt.Add(FPlatformTime::ToMilliseconds(GGameThreadTime)); Rt.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime)); Gp.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
			Dc += GNumDrawCallsRHI[0]; Tri += GNumPrimitivesDrawnRHI[0];
		}
		if (bPerf && (Idx == 0 || Idx == 3 || Idx == 6) && T > 4.6f && PT <= 4.6f) { PlayerOwner->ConsoleCommand(TEXT("ProfileGPU")); }
		const float ShotAt = bPerf ? 1.6f : 0.8f;
		if (T > ShotAt && PT <= ShotAt) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s_%02d_%s.png"), bPerf ? TEXT("P") : TEXT("Z"), Idx, *V[Idx].N), bPerf, false); }
		return;
	}
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() == 9)
	{
		// Pruefung "Story aus": Menue ansehen, Story-Befehl absetzen, vor den Chef stellen und ansprechen
		const float P9 = TourClock; TourClock += FMath::Max(Dt, 0.001f);
		auto At9 = [&](float T) { return TourClock > T && P9 <= T; };
		if (At9(3.f)) { SetMenu(1); }
		if (At9(5.f)) { FScreenshotRequest::RequestScreenshot(TEXT("N_1_menue.png"), true, false); }
		if (At9(6.f)) { SetMenu(0); AWCStory::Command(GetWorld(), GetOwningPawn(), 0); }
		if (At9(7.f) && Hero) { Hero->SetActorLocation(WCOrte::House(1).At(-5.6f, 6.45f, 0.f) + FVector(0.f, 0.f, 98.f), false, nullptr, ETeleportType::TeleportPhysics); Hero->SetActorRotation(FRotator(0.f, 0.f, 0.f)); }
		if (TourClock > 7.f) { PlayerOwner->SetControlRotation(FRotator(-8.f, 0.f, 0.f)); }
		if (At9(9.f) && Hero) { UE_LOG(LogTemp, Log, TEXT("WC_STORYAUS Ansprechbar=%s"), *Hero->GetFocusedTalk().ToString()); AWCStory::Command(GetWorld(), Hero, 2, TEXT("CHEF")); }
		if (At9(11.f))
		{
			FScreenshotRequest::RequestScreenshot(TEXT("N_2_chef.png"), true, false);
			AWCStory* S9 = nullptr; for (TActorIterator<AWCStory> It(GetWorld()); It; ++It) { S9 = *It; }
			UE_LOG(LogTemp, Log, TEXT("WC_STORYAUS aktiv=%d Dialog=%d"), S9 && S9->IsActive() ? 1 : 0, S9 && S9->HasDialogue() ? 1 : 0);
		}
		if (At9(13.f)) { UE_LOG(LogTemp, Log, TEXT("WC_STORYAUS fertig")); }
		return;
	}
	if (bTourAllowed && PlayerOwner && CVarWCCafeTest.GetValueOnGameThread() > 0)
	{
		TickCafeTest(Hero, Dt);
		return;
	}
	if (bTourAllowed && PlayerOwner && CVarWCWeaponTest.GetValueOnGameThread() > 0)
	{
		TickWeaponTest(Hero, Dt);
		return;
	}
	if (bTourAllowed && PlayerOwner && CVarWCNetTest.GetValueOnGameThread() > 0)
	{
		TickNetTest(Hero, Dt);
		return;
	}
	if (bTourAllowed && PlayerOwner && CVarWCStoryTest.GetValueOnGameThread() > 0)
	{
		TickStoryTest(Hero, Dt);
		return;
	}
	if (!bTourAllowed || !PlayerOwner || CVarWCAutoTour.GetValueOnGameThread() == 0)
	{
		return;
	}
	// Im Auto: 6 s Gas geben (leicht lenken), dann aussteigen
	if (AWCCar* TourCar = Cast<AWCCar>(GetOwningPawn()))
	{
		TourClock += FMath::Max(Dt, 0.016f);
		TourCar->TouchInput = TourClock < 7.f ? FVector2D(0.15f, -1.f) : FVector2D::ZeroVector;
		if (TourClock > 8.f) { TourCar->RequestExit(); }
		return;
	}
	if (!Hero)
	{
		return;
	}
	struct FSpot { FVector Pos; float Yaw; float Pitch; };
	const FSpot Spots[] = {
		{ WCOrte::House(1).At(-4.4f, 2.6f, 0.f) + FVector(0.f, 0.f, 98.f), 45.f, -14.f },  // 0 Besprechungsraum: sitzende Beamte
		{ WCOrte::House(1).At(3.6f, -2.2f, 4.6f) + FVector(0.f, 0.f, 98.f), 215.f, -14.f }, // 1 Obergeschoss: Buero 2, Beamte an Enes' Computern
		{ WCOrte::MapCity(-21.f, -9.f, 1.14f), 20.f, 0.f },      // 2 M1911 zielen
		{ WCOrte::MapCity(-21.f, -9.f, 1.14f), 40.f, 0.f },      // 3 Dienstpistole zielen
		{ WCOrte::MapCity(-21.f, -9.f, 1.14f), 60.f, 0.f },      // 4 Makarov PM zielen
		{ FVector(2200.f, 2100.f, 130.f), 45.f, -8.f },    // 5 Arena: Zombie-Modus starten
		{ FVector(2200.f, 2100.f, 130.f), 45.f, -8.f },    // 6 Arena: Zombies kommen, schiessen
		{ WCOrte::House(1).At(-4.9f, -2.4f, 4.6f) + FVector(0.f, 0.f, 100.f), 0.f, -8.f },    // 7 Story: Start im Buero (Kapitel-Text)
		{ WCOrte::House(1).At(-4.7f, 5.3f, 0.f) + FVector(0.f, 0.f, 98.f), 30.f, -8.f },   // 8 Story: Chef im Besprechungsraum
		{ WCOrte::MapCity(-30.f, -7.f, 1.15f), -90.f, -10.f },   // 9 Story: einsteigen und losfahren
		{ FVector(4480.f, 3330.f, 140.f), 90.f, -6.f },    // 10 Story: Arena, Security, Miller, Boxer
	};
	const int32 Num = UE_ARRAY_COUNT(Spots);
	if (bPauseMenu)
	{
		SetPauseMenu(false); // Test-Rundgang laeuft ohne Pause
	}
	TourClock += FMath::Max(Dt, 0.016f);
	if (TourStep < 0)
	{
		TourStep = FMath::Clamp(CVarWCAutoTour.GetValueOnGameThread(), 1, Num) - 2; // wc.AutoTour N: ab Station N
		TourClock = 100.f;
	}
	if (TourClock > (TourStep == 10 ? 45.f : 8.f))
	{
		TourClock = 0.f;
		TourStep = (TourStep + 1 + Num) % Num;
		const FSpot& S = Spots[TourStep];
		Hero->AimReleased();
		Hero->FireReleased();
		if (FVector::Dist(Hero->GetActorLocation(), S.Pos) > 300.f) { Hero->SetActorLocation(S.Pos, false, nullptr, ETeleportType::TeleportPhysics); }
		Hero->SetActorRotation(FRotator(0.f, S.Yaw, 0.f));
		PlayerOwner->SetControlRotation(FRotator(S.Pitch, S.Yaw, 0.f));
		UE_LOG(LogTemp, Log, TEXT("WC_TOUR %d"), TourStep);
	}
	auto At = [&](float T) { return TourClock > T && TourClock - FMath::Max(Dt, 0.016f) <= T; };
	static const TCHAR* Pistols[] = { TEXT("M1911"), TEXT("PolicePistol"), TEXT("MakarovPM") };
	if (TourStep >= 2 && TourStep <= 4 && At(0.5f)) { Hero->PickupItem(Pistols[TourStep - 2]); }
	if (TourStep >= 2 && TourStep <= 4 && At(4.f)) { Hero->AimPressed(); }
	if (TourStep == 5 && At(0.5f)) { Hero->ServerStartZombies(); Hero->SelectWeapon(0); }
	if (TourStep == 6 && (At(2.f) || At(4.f) || At(6.f))) { Hero->AimPressed(); Hero->FirePressed(); Hero->FireReleased(); }
	AWCStory* St = AWCStory::Get(GetWorld());
	if (TourStep == 7 && At(0.5f)) { St->StartChapter(); }
	if (TourStep == 8 && At(0.5f)) { while (St->HasDialogue()) { St->Advance(); } St->Talk(TEXT("CHEF")); }
	if (TourStep == 8 && At(4.f)) { St->Advance(); }
	if (TourStep == 9 && At(0.5f)) { while (St->HasDialogue()) { St->Advance(); } if (Hero->GetFocusedCar()) { Hero->ServerEnterCar(Hero->GetFocusedCar()); } }
	if (TourStep == 10 && At(0.5f))
	{
		for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { It->RequestExit(); }
	}
	if (TourStep == 10 && At(1.f)) { St->DebugSkipToArena(); }
	if (TourStep == 10 && At(2.f)) { St->Talk(TEXT("SECURITY1")); }
	if (TourStep == 10 && At(5.f)) { while (St->HasDialogue()) { St->Advance(); } St->Talk(TEXT("SECURITY2")); }
	if (TourStep == 10 && At(8.f)) { while (St->HasDialogue()) { St->Advance(); } St->Talk(TEXT("LOCKER")); }
	if (TourStep == 10 && At(11.f)) { while (St->HasDialogue()) { St->Advance(); } }
	if (TourStep == 10 && TourClock > 20.f && St->HasDialogue() && FMath::Fmod(TourClock, 2.f) < Dt) { St->Advance(); }
}

// Cafe-Test: feste Kameras (Bilder) und echter Gang durch Tuer, Treppe und Raeume (Laufen per Eingabe, kein Teleport zwischen den Punkten)
void AWCHUD::TickCafeTest(AWillow_CityCharacter* Hero, float Dt)
{
	if (!Hero) { return; }
	if (MenuPage > 0) { SetMenu(0); }
	if (bPauseMenu) { SetPauseMenu(false); }
	const float Prev = TourClock; TourClock += FMath::Max(Dt, 0.001f);
	auto At = [&](float T) { return TourClock > T && Prev <= T; };
	const int32 Mode = FMath::Clamp(CVarWCCafeTest.GetValueOnGameThread(), 1, 3); // 1 Cafe, 2 W.C.P.D., 3 Markt
	const FWCHouse& House = WCOrte::House(Mode - 1);
	const TCHAR* Pre = Mode == 1 ? TEXT("C") : (Mode == 2 ? TEXT("W") : TEXT("M"));
	auto P = [&](float X, float Y, float Z) { return House.At(X, Y, Z); };
	if (At(1.f))
	{
		UE_LOG(LogTemp, Log, TEXT("WC_TOUR 0"));
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
		TestCam->GetCameraComponent()->SetFieldOfView(75.f); TestCam->GetCameraComponent()->bConstrainAspectRatio = false;
		Hero->SetActorLocation((Mode == 1 ? P(-0.8f, -5.6f, 0.f) : (Mode == 2 ? P(0.f, -12.6f, -0.36f) : P(0.f, -6.3f, 0.f))) + FVector(0, 0, 110.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	struct FV { const TCHAR* N; FVector From, To; };
	TArray<FV> Views;
	if (Mode == 1) { Views = {
		{ TEXT("0_aussen"), P(7.5f, -11.5f, 3.2f), P(0, -3.5f, 3.2f) }, { TEXT("1_strasse"), P(-8.5f, -7.5f, 1.6f), P(-1, -4, 2.2f) },
		{ TEXT("2_gastraum"), P(3.2f, -3.3f, 1.9f), P(-2.5f, 1.5f, 1.0f) }, { TEXT("3_theke"), P(-0.4f, -3.0f, 1.8f), P(-2.5f, 2.6f, 1.2f) },
		{ TEXT("4_treppe"), P(0.6f, -2.6f, 1.7f), P(4.2f, 2.f, 1.9f) }, { TEXT("5_oben"), P(2.0f, -3.3f, 5.3f), P(-3.0f, 0.5f, 4.4f) },
		{ TEXT("6_buero"), P(-1.1f, 1.9f, 5.2f), P(-4.2f, 3.4f, 4.3f) }, { TEXT("7_hinten"), P(6.5f, 10.f, 4.f), P(0, 3.f, 3.f) } }; }
	else if (Mode == 2) { Views = {
		{ TEXT("00_aussen"), P(15.5f, -24.5f, 6.2f), P(0.0f, -5.0f, 3.5f) },
		{ TEXT("01_front"), P(0.0f, -20.0f, 1.8f), P(0.0f, -8.0f, 4.0f) },
		{ TEXT("02_halle"), P(1.2f, -6.5f, 2.1f), P(-1.5f, 2.0f, 2.2f) },
		{ TEXT("03_empfang"), P(-3.2f, -5.2f, 2.0f), P(-7.0f, 0.0f, 1.2f) },
		{ TEXT("04_empfang_sitz"), P(-4.5f, 0.5f, 1.8f), P(-6.9f, -1.3f, 0.9f) },
		{ TEXT("05_wachtische"), P(5.3f, -1.4f, 1.8f), P(8.6f, 0.7f, 0.9f) },
		{ TEXT("06_warten"), P(3.6f, -6.4f, 1.9f), P(8.0f, -3.0f, 0.6f) },
		{ TEXT("07_besprechung"), P(-4.0f, 1.9f, 2.3f), P(-7.2f, 5.0f, 0.9f) },
		{ TEXT("08_chef"), P(-4.4f, 4.2f, 1.8f), P(-6.9f, 6.4f, 1.2f) },
		{ TEXT("09_arsenal"), P(4.6f, 4.3f, 1.9f), P(9.9f, 5.6f, 1.3f) },
		{ TEXT("10_arsenal2"), P(8.0f, 6.4f, 1.8f), P(9.9f, 3.7f, 1.4f) },
		{ TEXT("11_treppe"), P(0.0f, -1.2f, 1.9f), P(0.0f, 5.0f, 2.6f) },
		{ TEXT("12_galerie"), P(1.9f, -0.8f, 6.6f), P(-1.0f, -6.0f, 3.6f) },
		{ TEXT("13_flur"), P(-1.5f, 0.0f, 6.4f), P(-10.0f, 0.0f, 5.8f) },
		{ TEXT("14_buero1"), P(-3.2f, -2.1f, 6.45f), P(-7.5f, -5.0f, 5.2f) },
		{ TEXT("15_buero2"), P(3.0f, -2.0f, 6.5f), P(7.0f, -5.2f, 5.2f) },
		{ TEXT("16_buero3"), P(-3.7f, 2.0f, 6.4f), P(-7.2f, 5.6f, 5.2f) },
		{ TEXT("17_buero4"), P(3.9f, 2.0f, 6.4f), P(7.2f, 5.6f, 5.2f) },
		{ TEXT("18_hinten"), P(-13.0f, 14.0f, 4.0f), P(0.0f, 6.0f, 4.0f) },
		{ TEXT("19_strasse"), P(-24.0f, -17.0f, 2.0f), P(0.0f, -5.0f, 4.0f) },
		{ TEXT("20_sitz_besprechung"), P(-9.9f, 2.6f, 1.2f), P(-6.9f, 3.4f, 0.7f) },
		{ TEXT("21_sitz_wache"), P(9.6f, -2.2f, 1.4f), P(8.3f, 0.6f, 0.7f) },
		{ TEXT("22_sitz_empfang"), P(-4.2f, -0.2f, 1.3f), P(-6.2f, -1.1f, 0.6f) },
		{ TEXT("23_sitz_buero3"), P(-4.6f, 6.6f, 5.8f), P(-7.2f, 5.5f, 5.2f) },
		{ TEXT("24_sitz_buero2"), P(9.8f, -3.0f, 5.9f), P(8.3f, -5.4f, 5.1f) },
		{ TEXT("25_schild"), P(6.5f, -18.5f, 1.2f), P(6.5f, -13.0f, 0.9f) },
		{ TEXT("26_giebel"), P(0.0f, -20.0f, 4.0f), P(0.0f, -10.0f, 8.0f) },
		{ TEXT("27_gewehre"), P(8.9f, 6.2f, 1.6f), P(10.65f, 6.28f, 1.45f) },
		{ TEXT("28_pistolen"), P(9.7f, 4.9f, 1.6f), P(9.7f, 3.56f, 1.45f) },
		{ TEXT("29_munition"), P(8.9f, 4.5f, 1.1f), P(10.1f, 4.4f, 0.05f) },
		{ TEXT("30_munition_nah"), P(9.45f, 4.75f, 0.45f), P(9.9f, 4.25f, 0.05f) },
		{ TEXT("31_empfang_bildschirm"), P(-6.7f, 0.4f, 2.3f), P(-6.7f, -2.0f, 1.2f) } }; }
	else { Views = {
		{ TEXT("0_aussen"), P(9.8f, -14.8f, 4.2f), P(0.0f, -3.0f, 2.5f) },
		{ TEXT("1_tuer"), P(1.0f, -9.0f, 1.8f), P(0.0f, -4.4f, 2.0f) },
		{ TEXT("2_gaenge"), P(-5.1f, -3.7f, 2.35f), P(1.0f, 1.0f, 1.0f) },
		{ TEXT("3_kasse"), P(5.0f, 1.4f, 2.15f), P(3.0f, -3.5f, 1.0f) },
		{ TEXT("4_theke"), P(-2.6f, -0.6f, 1.9f), P(-3.6f, 3.6f, 1.2f) },
		{ TEXT("5_kuehl"), P(2.0f, -1.0f, 1.9f), P(5.3f, 1.6f, 1.2f) },
		{ TEXT("6_hinten"), P(8.0f, 11.0f, 3.5f), P(2.0f, 4.0f, 2.0f) },
		{ TEXT("7_strasse"), P(-15.0f, -10.0f, 1.8f), P(0.0f, -4.0f, 2.5f) },
		{ TEXT("8_waren_gang"), P(-0.4f, -0.6f, 1.5f), P(-1.6f, 0.9f, 0.9f) },
		{ TEXT("9_waren_gang3"), P(1.85f, 0.2f, 1.5f), P(0.75f, 1.3f, 0.9f) },
		{ TEXT("10_obst"), P(-3.7f, -1.6f, 1.75f), P(-3.7f, -3.0f, 0.8f) },
		{ TEXT("11_brot"), P(-3.9f, -2.9f, 1.5f), P(-5.5f, -2.9f, 0.9f) },
		{ TEXT("12_kuehl_nah"), P(4.1f, 0.9f, 1.5f), P(5.4f, 1.3f, 1.1f) },
		{ TEXT("13_kaese"), P(-3.5f, 2.2f, 1.7f), P(-3.5f, 3.1f, 1.0f) } }; }
	const int32 NV = Views.Num();
	for (int32 i = 0; i < NV; ++i)
	{
		if (At(3.f + i * 2.5f) && TestCam) { TestCam->SetActorLocationAndRotation(Views[i].From, (Views[i].To - Views[i].From).Rotation()); PlayerOwner->SetViewTarget(TestCam); }
		if (At(4.8f + i * 2.5f)) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s_%s.png"), Pre, Views[i].N), false, false); }
	}
	if (Mode == 2 && At(5.f))
	{
		const FVector C = House.At(9.9f, 4.5f, 0.2f);
		for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
		{
			if (It->GetWorld() != GetWorld() || !It->IsRegistered() || !It->IsVisible()) { continue; }
			const FBox B = It->Bounds.GetBox();
			if (B.IsInside(C) && B.GetSize().Size() < 900.f) { UE_LOG(LogTemp, Log, TEXT("WC_HIER %s %s groesse=%s mitte=%s"), *GetNameSafe(It->GetOwner()), *It->GetName(), *B.GetSize().ToCompactString(), *B.GetCenter().ToCompactString()); if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(*It)) { UE_LOG(LogTemp, Log, TEXT("WC_HIER   Modell %s Skala %s"), *GetNameSafe(S->GetStaticMesh()), *S->GetComponentScale().ToCompactString()); } }
		}
	}
	const float T0 = 4.f + NV * 2.5f;
	if (TourClock < T0) { return; }
	if (At(T0)) { PlayerOwner->SetViewTarget(Hero); CafeStep = 0; CafeTime = 0.f; for (TActorIterator<AWCDoor> It(GetWorld()); It; ++It) { if (!It->MeshPath.IsEmpty() && !It->IsOpen()) { It->Toggle(); } } UE_LOG(LogTemp, Log, TEXT("WC_CAFETEST Tueren auf")); }
	if (TourClock < T0 + 1.5f) { return; }
	TArray<TPair<const TCHAR*, FVector>> Way;
	if (Mode == 1) { Way = {
		{ TEXT("Eingang innen"), P(-0.8f, -2.7f, 0.0f) },
		{ TEXT("Gang"), P(-0.15f, -2.2f, 0.0f) },
		{ TEXT("Gastraum Mitte"), P(-0.15f, -0.2f, 0.0f) },
		{ TEXT("WC-Tür davor"), P(1.32f, 0.8f, 0.0f) },
		{ TEXT("im WC"), P(1.32f, 2.5f, 0.0f) },
		{ TEXT("zurueck"), P(1.32f, 0.7f, 0.0f) },
		{ TEXT("vor Treppe"), P(2.9f, -0.4f, 0.0f) },
		{ TEXT("Treppe Antritt"), P(3.0f, -1.3f, 0.0f) },
		{ TEXT("Treppe unten"), P(4.16f, -1.0f, 0.0f) },
		{ TEXT("Podest"), P(4.16f, 3.0f, 1.83f) },
		{ TEXT("Podest links"), P(2.97f, 3.0f, 1.83f) },
		{ TEXT("oben"), P(2.97f, -0.6f, 3.65f) },
		{ TEXT("oben vorn"), P(2.9f, -1.0f, 3.65f) },
		{ TEXT("OG Gang"), P(1.7f, -0.6f, 3.65f) },
		{ TEXT("OG Mitte"), P(0.3f, 0.6f, 3.65f) },
		{ TEXT("Bürotür davor"), P(-1.75f, 0.6f, 3.65f) },
		{ TEXT("im Büro"), P(-1.75f, 2.4f, 3.65f) },
		{ TEXT("Büro raus"), P(-1.75f, 0.6f, 3.65f) },
		{ TEXT("am Sofa vorbei"), P(-0.4f, 0.2f, 3.65f) },
		{ TEXT("vorn"), P(-0.4f, -3.3f, 3.65f) },
		{ TEXT("Balkontür davor"), P(-2.45f, -3.35f, 3.65f) },
		{ TEXT("Balkon"), P(-2.6f, -4.45f, 3.65f) } }; }
	else if (Mode == 2) { Way = {
		{ TEXT("Treppe vor der Tür"), P(0.0f, -9.0f, 0.0f) },
		{ TEXT("Halle"), P(0.0f, -5.5f, 0.0f) },
		{ TEXT("Halle Mitte"), P(0.0f, -3.0f, 0.0f) },
		{ TEXT("neben Treppe"), P(-2.2f, -0.1f, 0.0f) },
		{ TEXT("vor Besprechung"), P(-2.4f, 2.65f, 0.0f) },
		{ TEXT("in der Tür Besprechung"), P(-4.5f, 2.65f, 0.0f) },
		{ TEXT("Besprechung hinten"), P(-4.4f, 6.4f, 0.0f) },
		{ TEXT("beim Chef"), P(-5.9f, 6.5f, 0.0f) },
		{ TEXT("Besprechung zurück"), P(-4.4f, 6.4f, 0.0f) },
		{ TEXT("Durchgang Empfang"), P(-4.0f, 2.1f, 0.0f) },
		{ TEXT("hinter Empfang"), P(-4.0f, 0.5f, 0.0f) },
		{ TEXT("am Empfangsplatz"), P(-6.7f, 0.3f, 0.0f) },
		{ TEXT("Empfang raus"), P(-4.0f, 0.3f, 0.0f) },
		{ TEXT("Halle links"), P(-3.9f, -1.3f, 0.0f) },
		{ TEXT("Halle Mitte 2"), P(-1.5f, -2.2f, 0.0f) },
		{ TEXT("Wartebereich"), P(5.0f, -3.2f, 0.0f) },
		{ TEXT("Wachtische"), P(5.9f, 0.4f, 0.0f) },
		{ TEXT("vor Arsenal"), P(4.93f, 2.5f, 0.0f) },
		{ TEXT("im Arsenal"), P(4.93f, 4.7f, 0.0f) },
		{ TEXT("vor dem Gitter"), P(6.95f, 4.45f, 0.0f) },
		{ TEXT("durchs Gitter"), P(8.5f, 5.33f, 0.0f) },
		{ TEXT("an den Waffen"), P(9.4f, 5.9f, 0.0f) },
		{ TEXT("an den Pistolen"), P(9.6f, 4.4f, 0.0f) },
		{ TEXT("zum Gitter zurück"), P(8.5f, 5.33f, 0.0f) },
		{ TEXT("durchs Gitter zurück"), P(6.95f, 4.45f, 0.0f) },
		{ TEXT("Arsenal Tür innen"), P(4.93f, 4.7f, 0.0f) },
		{ TEXT("Arsenal raus"), P(4.93f, 2.4f, 0.0f) },
		{ TEXT("neben Treppe rechts"), P(4.0f, 0.5f, 0.0f) },
		{ TEXT("vor Treppe"), P(0.0f, -0.5f, 0.0f) },
		{ TEXT("Podest"), P(0.0f, 5.4f, 2.3f) },
		{ TEXT("Podest rechts"), P(2.3f, 5.5f, 2.3f) },
		{ TEXT("oben"), P(2.0f, 0.8f, 4.6f) },
		{ TEXT("Flur"), P(0.0f, 0.0f, 4.6f) },
		{ TEXT("vor Büro 1"), P(-3.7f, 0.0f, 4.6f) },
		{ TEXT("Büro 1"), P(-3.7f, -2.2f, 4.6f) },
		{ TEXT("Büro 1 raus"), P(-3.7f, -0.1f, 4.6f) },
		{ TEXT("vor Büro 3"), P(-4.1f, 0.0f, 4.6f) },
		{ TEXT("Büro 3"), P(-4.1f, 2.4f, 4.6f) },
		{ TEXT("Büro 3 raus"), P(-4.1f, 0.1f, 4.6f) },
		{ TEXT("Flur links"), P(-9.0f, 0.0f, 4.6f) },
		{ TEXT("vor Büro 2"), P(3.7f, 0.0f, 4.6f) },
		{ TEXT("Büro 2"), P(3.7f, -2.2f, 4.6f) },
		{ TEXT("Büro 2 raus"), P(3.7f, -0.1f, 4.6f) },
		{ TEXT("vor Büro 4"), P(4.1f, 0.0f, 4.6f) },
		{ TEXT("Büro 4"), P(4.1f, 2.4f, 4.6f) },
		{ TEXT("Büro 4 raus"), P(4.1f, 0.1f, 4.6f) },
		{ TEXT("Flur rechts"), P(9.0f, 0.0f, 4.6f) },
		{ TEXT("Galerie"), P(0.0f, 0.0f, 4.6f) },
		{ TEXT("linke Treppe oben"), P(-2.0f, 0.8f, 4.6f) },
		{ TEXT("linkes Podest"), P(-2.3f, 5.5f, 2.3f) },
		{ TEXT("Podest Mitte"), P(0.0f, 5.5f, 2.3f) },
		{ TEXT("unten"), P(0.0f, -0.4f, 0.0f) },
		{ TEXT("raus"), P(0.0f, -9.0f, 0.0f) } }; }
	else { Way = {
		{ TEXT("Tür innen"), P(0.0f, -3.2f, 0.0f) },
		{ TEXT("vor Gang 2"), P(-0.4f, -2.0f, 0.0f) },
		{ TEXT("Gang 2 hinten"), P(-0.4f, 2.45f, 0.0f) },
		{ TEXT("vor Theke"), P(-2.7f, 2.43f, 0.0f) },
		{ TEXT("Gang 1 vorn"), P(-2.7f, -1.8f, 0.0f) },
		{ TEXT("Obst"), P(-1.9f, -2.0f, 0.0f) },
		{ TEXT("Gang 3 vorn"), P(1.85f, -1.4f, 0.0f) },
		{ TEXT("Gang 3 hinten"), P(1.85f, 2.9f, 0.0f) },
		{ TEXT("Kühlregal"), P(4.4f, 2.9f, 0.0f) },
		{ TEXT("Kühlregal vorn"), P(4.4f, -0.9f, 0.0f) },
		{ TEXT("zwischen Kassen"), P(3.5f, -1.2f, 0.0f) },
		{ TEXT("Kühlregal zurück"), P(4.4f, 2.6f, 0.0f) },
		{ TEXT("vor Hintertür"), P(4.2f, 3.5f, 0.0f) },
		{ TEXT("Hof"), P(4.2f, 6.2f, -0.15f) },
		{ TEXT("Hintertür rein"), P(4.2f, 3.5f, 0.0f) },
		{ TEXT("Gang 3"), P(1.85f, 2.9f, 0.0f) },
		{ TEXT("Gang 3 vorn 2"), P(1.85f, -1.5f, 0.0f) },
		{ TEXT("Eingang"), P(0.0f, -2.2f, 0.0f) },
		{ TEXT("raus"), P(0.0f, -6.3f, 0.0f) } }; }
	if (CafeStep >= Way.Num()) { return; }
	const FVector Goal = Way[CafeStep].Value; FVector D = Goal - Hero->GetActorLocation(); const float Foot = Hero->GetActorLocation().Z - 97.f; D.Z = 0.f;
	CafeTime += Dt;
	if (CafeTime > 9.f || (D.Size() < 45.f && FMath::Abs(Foot - Goal.Z) < 60.f))
	{
		const bool bOk = D.Size() < 45.f && FMath::Abs(Foot - Goal.Z) < 60.f;
		UE_LOG(LogTemp, Log, TEXT("WC_CAFETEST %s %s: Rest %.0f cm, Hoehe %.0f (soll %.0f), %.1f s"), bOk ? TEXT("OK") : TEXT("FEST"), Way[CafeStep].Key, D.Size(), Foot, Goal.Z, CafeTime);
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s_w%02d.png"), Pre, CafeStep), false, false);
		if (!bOk) { Hero->SetActorLocation(Goal + FVector(0, 0, 110.f), false, nullptr, ETeleportType::TeleportPhysics); }
		++CafeStep; CafeTime = 0.f;
		if (CafeStep >= Way.Num()) { UE_LOG(LogTemp, Log, TEXT("WC_CAFETEST fertig")); }
		return;
	}
	PlayerOwner->SetControlRotation(FRotator(-12.f, D.Rotation().Yaw, 0.f));
	Hero->AddMovementInput(D.GetSafeNormal(), 0.6f);
}

// Waffen-Test: jede Waffe locker und im Anschlag, Kamera seitlich vorne rechts, Bilder nach Saved/Screenshots
void AWCHUD::TickWeaponTest(AWillow_CityCharacter* Hero, float Dt)
{
	if (!Hero) { return; }
	if (MenuPage > 0) { SetMenu(0); }
	if (bPauseMenu) { SetPauseMenu(false); }
	const float Step = FMath::Max(Dt, 0.016f);
	const float Prev = TourClock;
	TourClock += Step;
	auto At = [&](float T) { return TourClock > T && Prev <= T; };
	static const TCHAR* Ids[] = { TEXT("Shotgun"), TEXT("M1911"), TEXT("PolicePistol"), TEXT("MakarovPM"), TEXT("M4"), TEXT("AK47"), TEXT("AR70"), TEXT("Tommy") };
	const FVector Spot = WCOrte::MapCity(-21.f, -9.f, 0.16f) + FVector(0.f, 0.f, 98.f);
	if (At(1.f))
	{
		UE_LOG(LogTemp, Log, TEXT("WC_TOUR 0"));
		Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
		Hero->SetActorRotation(FRotator::ZeroRotator);
	}
	PlayerOwner->SetControlRotation(FRotator(0.f, 0.f, 0.f));
	if (At(1.2f))
	{
		PlayerOwner->ConsoleCommand(TEXT("r.ScreenPercentage 100"));
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TestCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
		for (const FVector& L : { FVector(160, 170, 60), FVector(120, -170, 60) })
		{
			AActor* A = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Hero->GetActorLocation() + L), SP);
			UPointLightComponent* PL = NewObject<UPointLightComponent>(A); A->SetRootComponent(PL); PL->RegisterComponent();
			PL->SetWorldLocation(Hero->GetActorLocation() + L); PL->SetIntensityUnits(ELightUnits::Candelas); PL->SetIntensity(25.f); PL->SetAttenuationRadius(600.f); PL->SetCastShadows(false);
		}
	}
	// Nahaufnahmen: r = von rechts, l = von links, v = schraeg vorne
	auto Cam = [&](const FVector& Off)
	{
		if (!TestCam) { return; }
		const FVector C = Hero->GetActorLocation() + FVector(34.f, 0.f, 44.f);
		TestCam->SetActorLocationAndRotation(C + Off, (-Off).Rotation());
		TestCam->GetCameraComponent()->SetFieldOfView(50.f);
		TestCam->GetCameraComponent()->bConstrainAspectRatio = false;
		PlayerOwner->SetViewTarget(TestCam);
	};
	const FVector OffR(0.f, 135.f, 8.f), OffL(0.f, -135.f, 8.f), OffF(105.f, -85.f, 25.f);
	for (int32 i = 0; i < UE_ARRAY_COUNT(Ids); ++i)
	{
		const float T0 = 3.f + i * 7.f;
		auto Shot = [&](float T, const TCHAR* Tag, const FVector& Off)
		{
			if (At(T0 + T - 0.4f)) { Cam(Off); }
			if (At(T0 + T))
			{
				const FVector2D E = Hero->GetHoldError();
				UE_LOG(LogTemp, Log, TEXT("WC_HOLD %s %s: Abweichung rechts %.1f cm, links %.1f cm"), Ids[i], Tag, E.X, E.Y);
				FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("H_%d_%s_%s.png"), i, Ids[i], Tag), false, false);
			}
		};
		if (At(T0)) { Hero->AimReleased(); Hero->PickupItem(Ids[i]); }
		Shot(1.6f, TEXT("locker_r"), OffR); Shot(2.4f, TEXT("locker_l"), OffL);
		if (At(T0 + 2.8f)) { Hero->AimPressed(); }
		Shot(4.4f, TEXT("ziel_r"), OffR); Shot(5.2f, TEXT("ziel_l"), OffL); Shot(6.0f, TEXT("ziel_v"), OffF);
	}
	if (At(3.f + UE_ARRAY_COUNT(Ids) * 7.f + 1.f)) { UE_LOG(LogTemp, Log, TEXT("WC_WEAPONTEST fertig")); }
}

// Koop-Test: laeuft auf Host und Client gleichzeitig, sobald zwei Spieler da sind
void AWCHUD::TickNetTest(AWillow_CityCharacter* Hero, float Dt)
{
	if (MenuPage > 0) { SetMenu(0); }
	if (bPauseMenu) { SetPauseMenu(false); }
	AGameStateBase* GS = GetWorld()->GetGameState();
	if (!Hero || !GS || GS->PlayerArray.Num() < 2) { TourClock = 0.f; return; }
	const float Step = FMath::Max(Dt, 0.016f);
	const float Prev = TourClock;
	TourClock += Step;
	auto At = [&](float T) { return TourClock > T && Prev <= T; };
	const bool bHost = GetWorld()->GetNetMode() != NM_Client;
	if (bHost && At(2.f))
	{
		int32 i = 0;
		for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It, ++i)
		{
			const bool bMe = It->IsLocallyControlled();
			const FVector Pos = bMe ? WCOrte::MapCity(-20.f, -7.4f, 1.15f) : WCOrte::MapCity(-20.f, -10.6f, 1.15f) + FVector((i - 1) * 120.f, 0.f, 0.f);
			It->SetActorLocation(Pos, false, nullptr, ETeleportType::TeleportPhysics);
			It->SetActorRotation(FRotator(0.f, bMe ? 90.f : -90.f, 0.f));
		}
		UE_LOG(LogTemp, Log, TEXT("WC_NETTEST Host: Spieler aufgestellt (%d)"), i);
	}
	// eigene Blickrichtung: zum anderen Spieler
	if (TourClock > 3.f) { PlayerOwner->SetControlRotation(FRotator(-6.f, Hero->GetActorLocation().Y < 1000.f ? 90.f : -90.f, 0.f)); }
	if (bHost && At(5.f)) { AWCStory::Command(GetWorld(), Hero, 0); UE_LOG(LogTemp, Log, TEXT("WC_NETTEST Host: Kapitel 1 gestartet")); }
	if (!bHost && At(8.f)) { Hero->PickupItem(TEXT("AK47")); UE_LOG(LogTemp, Log, TEXT("WC_NETTEST Client: AK-47 genommen, Waffe=%d"), Hero->GetCurrentWeapon()); }
	if (bHost && At(9.f)) { Hero->PickupItem(TEXT("M1911")); UE_LOG(LogTemp, Log, TEXT("WC_NETTEST Host: M1911 genommen, Waffe=%d"), Hero->GetCurrentWeapon()); }
	if ((bHost && At(12.f)) || (!bHost && At(14.f))) { Hero->AimPressed(); }
	if ((bHost && (At(13.f) || At(13.6f))) || (!bHost && (At(15.f) || At(15.4f)))) { Hero->FirePressed(); Hero->FireReleased(); UE_LOG(LogTemp, Log, TEXT("WC_NETTEST %s: Schuss"), bHost ? TEXT("Host") : TEXT("Client")); }
	if (!bHost && At(18.f))
	{
		if (AWCStory* St = AWCStory::Get(GetWorld()))
		{
			UE_LOG(LogTemp, Log, TEXT("WC_NETTEST Client sieht Story: state=%d Ziel='%s' Dialog='%s: %s'"), (int32)St->GetState(), *St->GetObjective(), *St->GetSpeaker(), *St->GetText());
			AWCStory::Command(GetWorld(), Hero, 1);
		}
		else { UE_LOG(LogTemp, Warning, TEXT("WC_NETTEST Client: keine Story-Replik!")); }
	}
	if (At(21.f))
	{
		AWCStory* St = AWCStory::Get(GetWorld());
		UE_LOG(LogTemp, Log, TEXT("WC_NETTEST %s Story nach Weiter: state=%d Dialog='%s'"), bHost ? TEXT("Host") : TEXT("Client"), St ? (int32)St->GetState() : -1, St ? *St->GetText() : TEXT("-"));
		for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It) { UE_LOG(LogTemp, Log, TEXT("WC_NETTEST %s sieht %s"), bHost ? TEXT("Host") : TEXT("Client"), *It->DebugNetState()); }
	}
}

// Automatischer Durchlauf von Kapitel 1 (Chef -> Fahrt -> Arena -> Security -> Miller -> Boxer -> Funk -> COMING SOON)
void AWCHUD::TickStoryTest(AWillow_CityCharacter* Hero, float Dt)
{
	const float Step = FMath::Max(Dt, 0.016f);
	const float Prev = TourClock;
	TourClock += Step;
	auto At = [&](float T) { return TourClock > T && Prev <= T; };
	AWCStory* St = AWCStory::Get(GetWorld());
	if (!St) { return; }
	if (MenuPage > 0) { SetMenu(0); }
	if (bPauseMenu) { SetPauseMenu(false); }
	auto Put = [&](const FVector& Pos, float Yaw, float Pitch)
	{
		if (!Hero) { return; }
		Hero->SetActorLocation(Pos, false, nullptr, ETeleportType::TeleportPhysics);
		Hero->SetActorRotation(FRotator(0.f, Yaw, 0.f));
		PlayerOwner->SetControlRotation(FRotator(Pitch, Yaw, 0.f));
	};
	for (float T : { 1.8f, 3.8f, 9.6f, 10.9f, 14.f, 22.f, 25.f, 29.f, 33.f, 40.f, 46.f, 52.f, 60.f, 70.f, 80.f })
	{
		if (At(T)) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("S_%03d.png"), FMath::RoundToInt(T * 10.f)), true, false); }
	}
	// Im Auto: kurz fahren, dann aussteigen und an die Halle
	if (AWCCar* Car = Cast<AWCCar>(GetOwningPawn()))
	{
		// Wirklich zur Kampfhalle fahren: Gas, rechtzeitig bremsen, stehen, aussteigen (Zeit steht solange)
		static float PrevX = -1.e6f; static float DriveT = 0.f;
		const FVector CL = Car->GetActorLocation();
		const float V = PrevX < -1.e5f ? 0.f : (CL.X - PrevX) / FMath::Max(Dt, 0.001f);
		PrevX = CL.X; DriveT += Dt;
		const float Turn = FMath::Clamp(-(CL.Y - 520.f) * 0.004f - FRotator::NormalizeAxis(Car->GetActorRotation().Yaw) * 0.03f, -0.6f, 0.6f);
		if (DriveT < 30.f && CL.X < 1100.f) { Car->TouchInput = FVector2D(Turn, -1.f); TourClock = FMath::Min(TourClock, 18.f); }
		else if (DriveT < 30.f && V > 120.f) { Car->TouchInput = FVector2D(0.f, 1.f); TourClock = FMath::Min(TourClock, 18.f); }
		else
		{
			Car->TouchInput = FVector2D::ZeroVector;
			UE_LOG(LogTemp, Log, TEXT("WC_STORYTEST gefahren bis X=%.0f Y=%.0f in %.1f s"), CL.X, CL.Y, DriveT);
			Car->RequestExit(); UE_LOG(LogTemp, Log, TEXT("WC_STORYTEST ausgestiegen"));
			TourClock = 18.5f;
		}
		if (DriveT > 2.f && DriveT - Dt <= 2.f) { FScreenshotRequest::RequestScreenshot(TEXT("S_150_fahrt.png"), true, false); }
		if (DriveT > 4.5f && DriveT - Dt <= 4.5f) { FScreenshotRequest::RequestScreenshot(TEXT("S_160_fahrt.png"), true, false); }
		return;
	}
	if (!Hero) { return; }
	// Kamera in Ruhe lassen, auch wenn jemand die Maus bewegt
	{
		const FVector HL = Hero->GetActorLocation();
		const bool bUp = HL.Z > 500.f, bHall = HL.X > 1500.f;
		FRotator View(-8.f, 90.f, 0.f);
		if (bUp) { View = FRotator(-10.f, 0.f, 0.f); }
		else if (St->GetState() == EWCStoryState::ComingSoon) { View = FRotator(14.f, 90.f, 0.f); if (bHall && HL.Y > 2000.f) { Put(FVector(3000.f, 1750.f, 140.f), 90.f, 14.f); } }
		else if (!bHall && HL.Y > 1000.f) { View = FRotator(-8.f, 30.f, 0.f); }
		PlayerOwner->SetControlRotation(View);
	}
	if (At(1.f)) { UE_LOG(LogTemp, Log, TEXT("WC_TOUR 0")); St->StartChapter(); Put(WCOrte::House(1).At(-4.9f, -2.4f, 4.6f) + FVector(0.f, 0.f, 100.f), 0.f, -8.f); }
	if (At(3.f)) { while (St->HasDialogue()) { St->Advance(); } Put(WCOrte::House(1).At(-4.7f, 5.3f, 0.f) + FVector(0.f, 0.f, 98.f), 30.f, -8.f); St->Talk(TEXT("CHEF")); }
	if (TourClock > 4.f && TourClock < 10.f && St->HasDialogue() && FMath::Fmod(TourClock, 1.f) < Step) { St->Advance(); }
	if (At(10.f))
	{
		UE_LOG(LogTemp, Log, TEXT("WC_STORYTEST nach Chef: state=%d"), (int32)St->GetState());
		Put(WCOrte::MapCity(-30.f, -7.f, 1.15f), -90.f, -10.f);
	}
	if (At(11.f))
	{
		AWCCar* Car = Hero->GetFocusedCar();
		UE_LOG(LogTemp, Log, TEXT("WC_STORYTEST Auto im Blick: %s"), Car ? TEXT("ja") : TEXT("nein"));
		if (!Car) { for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (!Car || FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation()) < FVector::Dist(Car->GetActorLocation(), Hero->GetActorLocation())) { Car = *It; } } }
		if (Car) { Hero->ServerEnterCar(Car); }
	}
	if (At(20.f)) { Put(FVector(3000.f, 1450.f, 140.f), 90.f, -6.f); }
	if (At(23.f))
	{
		UE_LOG(LogTemp, Log, TEXT("WC_STORYTEST an der Halle: state=%d"), (int32)St->GetState());
		Put(FVector(4480.f, 3330.f, 140.f), 90.f, -6.f);
		St->Talk(TEXT("SECURITY1"));
	}
	if (At(27.f)) { while (St->HasDialogue()) { St->Advance(); } St->Talk(TEXT("SECURITY2")); }
	if (At(31.f)) { while (St->HasDialogue()) { St->Advance(); } St->Talk(TEXT("LOCKER")); }
	if (At(34.f)) { while (St->HasDialogue()) { St->Advance(); } UE_LOG(LogTemp, Log, TEXT("WC_STORYTEST Umkleide: state=%d"), (int32)St->GetState()); }
	// ab hier: Dialoge alle 1,5 s weiterklicken, bis COMING SOON
	if (TourClock > 36.f && St->HasDialogue() && FMath::Fmod(TourClock, 1.5f) < Step) { St->Advance(); }
	if (St->GetState() == EWCStoryState::ComingSoon && St->GetComingSoon() > 6.f && !bStoryTestDone)
	{
		bStoryTestDone = true;
		UE_LOG(LogTemp, Log, TEXT("WC_STORYTEST OK nach %.0f s"), TourClock);
		FScreenshotRequest::RequestScreenshot(TEXT("S_999_ende.png"), true, false);
	}
	if (TourClock > 160.f && !bStoryTestDone)
	{
		bStoryTestDone = true;
		UE_LOG(LogTemp, Warning, TEXT("WC_STORYTEST FEHLER: haengt in state=%d, Ziel=%s"), (int32)St->GetState(), *St->GetObjective());
	}
}

void AWCHUD::SetMenu(int32 Page)
{
	MenuPage = Page;
	if (Page == 0) { UpdateMenuCam(false); }
	UE_LOG(LogTemp, Log, TEXT("WC_MENU page=%d"), Page);
	APlayerController* PC = PlayerOwner;
	if (!PC) { return; }
	const bool bOpen = Page > 0;
	// Hauptmenue vom Start: Stadt laeuft im Hintergrund weiter (Verkehr, Tageszeit), die Figur hoert solange nicht auf Tasten
	const bool bLive = bOpen && !bSettingsFromPause && GetWorld()->GetNetMode() != NM_Client;
	PC->SetPause(bOpen && !bLive);
	if (APawn* Pw = PC->GetPawn()) { if (bOpen) { Pw->DisableInput(PC); } else { Pw->EnableInput(PC); } }
	PC->SetShowMouseCursor(bOpen);
	if (bOpen)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
	PC->FlushPressedKeys();
}

static FString WCClockStr(UWorld* W)
{
	if (const AWCWorld* Wo = WCOrte::Haupt(W))
	{
		const int32 Min = FMath::FloorToInt(FMath::Max(0.f, Wo->GetHour()) * 60.f) % 1440;
		return FString::Printf(TEXT("%02d:%02d"), Min / 60, Min % 60);
	}
	return FString(TEXT("--:--"));
}

bool AWCHUD::MenuButton(const FString& Label, float X, float Y, float W, float H, float MX, float MY, bool bClick, float U)
{
	const bool bHover = MX >= X && MX <= X + W && MY >= Y && MY <= Y + H;
	const FLinearColor Light(0.95f, 0.96f, 0.97f, 1.f);
	if (MenuStyle == 1)
	{
		// Handy: App-Zeile, Text links
		RoundRect(X, Y, W, H, FMath::Min(14.f * U, H * 0.3f), bHover ? FLinearColor(1.f, 1.f, 1.f, 0.18f) : FLinearColor(1.f, 1.f, 1.f, 0.08f));
		const float Sz = FMath::Clamp(H * 0.34f, 10.f, 40.f);
		Txt(Label, X + 16.f * U, Y + H * 0.5f - TxtSize(Label, 0, Sz).Y * 0.5f, 0, Sz, Light);
	}
	else
	{
		// Computer: Schaltflaeche im Fenster, Zeiger darauf = blau
		RoundRect(X, Y, W, H, FMath::Min(8.f * U, H * 0.25f), bHover ? SRgb(0.27f, 0.46f, 0.80f) : SRgb(0.20f, 0.23f, 0.29f, 0.97f));
		Txt(Label, X + W * 0.5f, Y + H * 0.5f, 0, FMath::Clamp(H * 0.32f, 10.f, 52.f), Light, true, false);
	}
	return bHover && bClick;
}

void AWCHUD::StartStoryMode()
{
	if (AWillow_CityCharacter* Hero = Cast<AWillow_CityCharacter>(GetOwningPawn()))
	{
		// Start im eigenen Buero (1. Stock, Buero 1)
		Hero->SetActorLocation(WCOrte::House(1).At(-4.9f, -2.4f, 4.6f) + FVector(0.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (PlayerOwner) { PlayerOwner->SetControlRotation(FRotator(-8.f, 0.f, 0.f)); }
	}
	AWCStory::Command(GetWorld(), GetOwningPawn(), 0);
	SetMenu(0);
}

void AWCHUD::StartZombieMode()
{
	if (AWillow_CityCharacter* Hero = Cast<AWillow_CityCharacter>(GetOwningPawn()))
	{
		Hero->SetActorLocation(FVector(2400.f, 2150.f, 140.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (PlayerOwner) { PlayerOwner->SetControlRotation(FRotator(-8.f, 45.f, 0.f)); }
		Hero->ServerStartZombies();
	}
	SetMenu(0);
}

void AWCHUD::UpdateMenuCam(bool bOn)
{
	APlayerController* PC = PlayerOwner; if (!PC) { return; }
	if (!bOn)
	{
		if (MenuCam && PC->GetViewTarget() == MenuCam && PC->GetPawn()) { PC->SetViewTarget(PC->GetPawn()); }
		return;
	}
	if (!MenuCam)
	{
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		MenuCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, SP);
		if (!MenuCam) { return; }
		MenuCam->GetCameraComponent()->SetFieldOfView(62.f); MenuCam->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	// langsam um die W.C.P.D. kreisen, schraeg von oben; die Wache bleibt in der Bildmitte
	const FVector Wache = WCOrte::MapCity(-36.f, -24.2f, 5.f);
	const float A = FMath::DegreesToRadians(150.f + (float)FMath::Fmod(FPlatformTime::Seconds() * 2.5, 360.0));
	const FVector Eye = Wache + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 7400.f + FVector(0.f, 0.f, 5400.f);
	// Blick leicht nach links versetzt, damit die Wache in der Mitte des freien Bildteils rechts vom Menue steht
	const FRotator R = (Wache - Eye).Rotation();
	MenuCam->SetActorLocationAndRotation(Eye, FRotator(R.Pitch, R.Yaw - 9.f, 0.f));
	if (PC->GetViewTarget() != MenuCam) { PC->SetViewTarget(MenuCam); }
}

void AWCHUD::DrawMainMenu(float SX, float SY, float U)
{
	// Einstellungen aus der Pause: Handy; sonst Computer (Lobby)
	UFont* Large = GEngine->GetLargeFont();
	const bool bPhone = bSettingsFromPause && MenuPage == 2;
	MenuStyle = bPhone ? 1 : 0;
	const bool bCity = (MenuPage == 1 || MenuPage == 2 || MenuPage == 4) && !bSettingsFromPause;
	UpdateMenuCam(bCity);
	const bool bSide = bCity && MenuPage == 1;
	const float PanelW = 520.f * U + SafeX;
	const FString Clock = WCClockStr(GetWorld());
	float PIX = 0.f, PIY = 0.f, PIW = 0.f, PIH = 0.f;
	const float TX = bSide ? SafeX + (PanelW - SafeX) * 0.5f : SX * 0.5f;
	const int32 TK = TitleKind(); const FString Title = TK == 2 ? TEXT("Willow City") : TEXT("WILLOW CITY");
	const float TSz = (TK == 2 ? 62.f : 44.f) * U * (bSide ? 0.85f : 1.f);
	const FLinearColor Light(0.95f, 0.96f, 0.97f, 1.f);
	if (bPhone)
	{
		DrawPhoneFrame(SX, SY, U, Clock, PIX, PIY, PIW, PIH);
		Txt(TEXT("Einstellungen"), PIX, PIY, 0, PIW * 0.075f, Light);
	}
	else
	{
		DrawMonitorFrame(SX, SY, U, Clock);
		const float BtnH = 54.f * U, BtnG = 14.f * U, WTop = SY * 0.07f;
		float WW = 460.f * U, WBottom = 0.f;
		if (MenuPage == 1) { const int32 N = 4 + (WC_STORY_MODE ? 1 : 0) + (WC_ZOMBIE_MODE ? 1 : 0); WW = 460.f * U; WBottom = SY * 0.28f + N * (BtnH + BtnG) + 30.f * U; }
		else if (MenuPage == 2) { WW = 980.f * U; WBottom = SY * 0.24f + 7.f * (BtnH + 12.f * U) + 10.f * U + BtnH + 30.f * U; }
		else if (MenuPage == 3) { WW = 520.f * U; WBottom = SY * 0.28f + 3.f * (BtnH + BtnG) + 90.f * U; }
		if (MenuPage != 4) { DrawMonitorWindow(TX - WW * 0.5f, WTop, WW, WBottom - WTop, U, TEXT("Willow City  -  enox Studios")); }
		Txt(Title, TX, SY * 0.14f, TK, TSz, Light, true, false);
		if (MenuPage == 1) { Txt(TEXT("enox Studios"), TX, WBottom - 20.f * U, 0, 13.f * U, FLinearColor(0.72f, 0.75f, 0.78f, 0.85f), true); }
	}
	float MX, MY;
	const bool bClick = PollClick(MX, MY);
	const float W = (bSide ? 360.f : 420.f) * U, H = 54.f * U, X = bSide ? SafeX + (PanelW - SafeX - W) * 0.5f : (SX - W) * 0.5f, Gap = 14.f * U;
	float Y = SY * 0.28f;
	auto Btn = [&](const FString& L) { const bool b = MenuButton(L, X, Y, W, H, MX, MY, bClick, U); Y += H + Gap; return b; };
	if (MenuPage == 1)
	{
#if WC_STORY_MODE
		if (Btn(TEXT("Story - Kapitel 1"))) { StartStoryMode(); } else
#endif
#if WC_ZOMBIE_MODE
		if (Btn(TEXT("Zombie-Modus"))) { StartZombieMode(); } else
#endif
		if (Btn(TEXT("Freies Spiel (Stadt)"))) { SetMenu(0); }
		else if (Btn(TEXT("Online-Koop"))) { MenuPage = 3; }
		else if (Btn(TEXT("Einstellungen"))) { MenuPage = 2; }
		else if (Btn(TEXT("Beenden"))) { UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false); }
	}
	else if (MenuPage == 2)
	{
		// Einstellungen in zwei Spalten; alles wird gespeichert
		const float W2 = bPhone ? PIW : 430.f * U, H2 = (bPhone ? 46.f : 54.f) * U, G2 = (bPhone ? 8.f : 12.f) * U, XL = bPhone ? PIX : SX * 0.5f - W2 - 16.f * U, XR = bPhone ? PIX : SX * 0.5f + 16.f * U; float YL = bPhone ? PIY + PIW * 0.17f : SY * 0.24f, YR = bPhone ? -1.f : SY * 0.24f;
		auto L = [&](const FString& T) { const bool b = MenuButton(T, XL, YL, W2, H2, MX, MY, bClick, U); YL += H2 + G2; return b; };
		auto R = [&](const FString& T) { if (bPhone) { const bool b = MenuButton(T, XR, YL, W2, H2, MX, MY, bClick, U); YL += H2 + G2; return b; } const bool b = MenuButton(T, XR, YR, W2, H2, MX, MY, bClick, U); YR += H2 + G2; return b; };
		const int32 V = CVarWCTouchUI.GetValueOnGameThread();
		const int32 Gs = AWCWetter::GetGrafik();
		IConsoleVariable* Wv = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.Wetter"));
		const int32 Wm = Wv ? Wv->GetInt() : -1;
		const AWCWetter* Wtr = AWCWetter::Find(GetWorld());
		const FString Wt0 = (GetWorld()->GetNetMode() != NM_Client) ? FString::Printf(TEXT("Wetter: %s"), Wm < 0 ? TEXT("Zufällig") : (Wm == 0 ? TEXT("Klar") : (Wm == 1 ? TEXT("Nebel") : TEXT("Regen")))) : FString::Printf(TEXT("Wetter: %s (Gastgeber)"), Wtr ? AWCWetter::TypName(Wtr->GetTyp()) : TEXT("-"));
		IConsoleVariable* Dv = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.DayMinutes"));
		IConsoleVariable* Cv = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.OldCam"));
		IConsoleVariable* Hv = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.Hell"));
		const bool bHost = GetWorld()->GetNetMode() != NM_Client;
		const AWCGameState* Ds = GetWorld()->GetGameState<AWCGameState>();
		const float Dm = bHost && Dv ? Dv->GetFloat() : (Ds ? Ds->DayMinutes : 30.f);
		const FString Dt0 = Dm <= 0.f ? FString(TEXT("Tag: Uhr steht")) : FString::Printf(TEXT("Ganzer Tag: %d Minuten"), FMath::RoundToInt(Dm));
		const float St = Cv ? Cv->GetFloat() : 0.f, He = Hv ? Hv->GetFloat() : 0.4f;
		const float Se = Setting(TEXT("LookSens"), 1.5f);
		const bool bInv = Setting(TEXT("InvertY"), 0.f) > 0.5f, bFix = Setting(TEXT("StickFixed"), 1.f) > 0.5f;
		if (L(FString::Printf(TEXT("Helligkeit: %d %%"), FMath::RoundToInt(He * 100.f))))
		{
			const float N = He > 0.95f ? 0.f : FMath::Min(1.f, FMath::RoundToFloat(He * 5.f + 1.f) / 5.f);
			if (Hv) { Hv->Set(N, ECVF_SetByConsole); } SetSetting(TEXT("Hell"), N);
		}
		else if (L(FString::Printf(TEXT("Alte Kamera: %s"), St < 0.05f ? TEXT("Aus") : (St < 0.5f ? TEXT("Leicht") : (St < 0.85f ? TEXT("Mittel") : TEXT("Stark"))))))
		{
			const float N = St < 0.05f ? 0.35f : (St < 0.5f ? 0.7f : (St < 0.85f ? 1.f : 0.f));
			if (Cv) { Cv->Set(N, ECVF_SetByConsole); } SetSetting(TEXT("OldCam2"), N);
		}
		else if (L(FString::Printf(TEXT("Grafik: %s"), Gs == 0 ? TEXT("Niedrig") : (Gs == 1 ? TEXT("Mittel") : TEXT("Hoch")))))
		{
			AWCWetter::SetGrafik(GetWorld(), (Gs + 1) % 3);
		}
		else if (L(FString::Printf(TEXT("Stil: %s"), AWCWetter::StilAn() ? TEXT("Nebelstadt") : TEXT("Hell"))))
		{
			const int32 N = AWCWetter::StilAn() ? 0 : 1;
			if (IConsoleVariable* Sv = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.Stil"))) { Sv->Set(N, ECVF_SetByConsole); } SetSetting(TEXT("Stil"), (float)N);
		}
		else if (L(bHost ? Dt0 : Dt0 + TEXT(" (Gastgeber)")))
		{
			if (bHost && Dv) { Dv->Set(Dm <= 0.f ? 10.f : (Dm < 20.f ? 30.f : (Dm < 45.f ? 60.f : (Dm < 90.f ? 120.f : 0.f))), ECVF_SetByConsole); }
		}
		else if (L(Wt0))
		{
			if ((GetWorld()->GetNetMode() != NM_Client) && Wv) { const int32 N = Wm >= 2 ? -1 : Wm + 1; Wv->Set(N, ECVF_SetByConsole); SetSetting(TEXT("Wetter"), (float)N); }
		}
		else if (L(TEXT("Credits"))) { MenuPage = 4; }
		else if (R(FString::Printf(TEXT("Touch-Steuerung: %s"), V < 0 ? TEXT("Automatisch") : (V > 0 ? TEXT("An") : TEXT("Aus")))))
		{
			CVarWCTouchUI->Set(V < 0 ? 1 : (V > 0 ? 0 : -1), ECVF_SetByConsole);
		}
		else if (R(FString::Printf(TEXT("Kamera-Tempo: %s"), Se < 0.9f ? TEXT("Langsam") : (Se < 1.3f ? TEXT("Normal") : (Se < 1.9f ? TEXT("Schnell") : TEXT("Sehr schnell"))))))
		{
			SetSetting(TEXT("LookSens"), Se < 0.9f ? 1.f : (Se < 1.3f ? 1.5f : (Se < 1.9f ? 2.2f : 0.7f)));
		}
		else if (R(FString::Printf(TEXT("Kamera hoch/runter: %s"), bInv ? TEXT("Umgekehrt") : TEXT("Normal")))) { SetSetting(TEXT("InvertY"), bInv ? 0.f : 1.f); }
		else if (R(FString::Printf(TEXT("Laufstick: %s"), bFix ? TEXT("Fest") : TEXT("Schwebend")))) { SetSetting(TEXT("StickFixed"), bFix ? 0.f : 1.f); }
		else if (R(FString::Printf(TEXT("Stadt-Zerstörung: %s"), Ds && Ds->Zerstoerung > 0 ? *FString::Printf(TEXT("Stufe %d"), Ds->Zerstoerung) : TEXT("Aus"))) && bHost)
		{
			if (AWCGameState* G = GetWorld()->GetGameState<AWCGameState>()) { G->Zerstoerung = (G->Zerstoerung + 1) % 4; SetSetting(TEXT("Zerstoerung"), (float)G->Zerstoerung); }
		}
		else if (R(TEXT("Touch-Knöpfe anpassen"))) { bTouchEdit = true; bEditCar = false; EditSel = -1; EditFinger = -1; ReleaseAllTouch(); SetMenu(0); if (PlayerOwner) { PlayerOwner->SetPause(true); PlayerOwner->SetShowMouseCursor(true); } }
		Y = FMath::Max(YL, YR) + 10.f * U;
		if (MenuButton(TEXT("Zurück"), bPhone ? PIX : (SX - W) * 0.5f, Y, bPhone ? W2 : W, bPhone ? H2 : H, MX, MY, bClick, U)) { if (bSettingsFromPause) { bSettingsFromPause = false; SetMenu(0); } else { MenuPage = 1; } }
	}
	else if (MenuPage == 4)
	{
		// Ersteller und Lizenz jedes Automodells, genau wie in den Dateien
		static const TCHAR* Cr[][3] = {
#include "WCCredits.inl"
		};
		const int32 Nc = UE_ARRAY_COUNT(Cr); const float TS2 = FMath::Max(0.75f, U * 1.05f), LH = FMath::Min(34.f * U, SY * 0.60f / Nc), X0 = SX * 0.17f;
		RoundRect(X0 - 24.f * U, SY * 0.20f, SX - 2.f * X0 + 48.f * U, LH * (Nc + 2) + 20.f * U, 16.f * U, FLinearColor(0.11f, 0.12f, 0.13f, 0.80f));
		Txt(TEXT("Willow City  -  ein Spiel von enox Studios  ·  Entwicklung: enox  ·  © 2026 enox Studios"), SX * 0.5f, SY * 0.20f - 34.f * U, 0, 20.f * U, FLinearColor(0.95f, 0.96f, 0.97f, 1.f), true);
		DrawText(TEXT("CREDITS  -  Fahrzeugmodelle (für das Spiel verkleinert und angepasst)"), FLinearColor(0.72f, 0.75f, 0.78f, 1.f), X0, SY * 0.20f + 8.f * U, GEngine->GetMediumFont(), TS2);
		for (int32 i = 0; i < Nc; ++i)
		{
			const float Ly = SY * 0.20f + 10.f * U + LH * (i + 1.4f);
			DrawText(Cr[i][0], FLinearColor(1, 1, 1, 0.95f), X0, Ly, GEngine->GetSmallFont(), TS2);
			DrawText(Cr[i][1], FLinearColor(0.80f, 0.82f, 0.85f, 0.95f), X0 + (SX - 2.f * X0) * 0.56f, Ly, GEngine->GetSmallFont(), TS2);
			DrawText(Cr[i][2], FLinearColor(0.72f, 0.75f, 0.78f, 0.95f), X0 + (SX - 2.f * X0) * 0.78f, Ly, GEngine->GetSmallFont(), TS2);
		}
		Y = SY * 0.20f + LH * (Nc + 2) + 40.f * U;
		if (Btn(TEXT("Zurück"))) { MenuPage = 2; }
	}
	else if (MenuPage == 3)
	{
		// Online-Koop (LAN / direkte IP). Raum-Codes uebers Internet brauchen Epic Online Services (vorbereitet).
		if (Btn(TEXT("Spiel hosten (bis 4 Spieler)")))
		{
			if (PlayerOwner) { PlayerOwner->ConsoleCommand(TEXT("open /Game/GreyfordLeicht/L_Greyford_Leicht?listen")); }   // Willow City (Greyford-Karte)
		}
		// IP-Adresse eintippen (Ziffern und Punkte)
		if (APlayerController* PC = PlayerOwner)
		{
			static const FKey Digits[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
			static const FKey Pad[] = { EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
			for (int32 i = 0; i < 10; ++i)
			{
				if (PC->WasInputKeyJustPressed(Digits[i]) || PC->WasInputKeyJustPressed(Pad[i])) { JoinAddress.AppendChar(TEXT('0') + i); }
			}
			if (PC->WasInputKeyJustPressed(EKeys::Period) || PC->WasInputKeyJustPressed(EKeys::Decimal)) { JoinAddress.AppendChar(TEXT('.')); }
			if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && JoinAddress.Len() > 0) { JoinAddress.LeftChopInline(1); }
		}
		RoundRect(X, Y, W, H, FMath::Min(12.f * U, H * 0.3f), FLinearColor(0.11f, 0.12f, 0.13f, 0.70f));
		const FString Shown = JoinAddress.IsEmpty() ? FString(TEXT("IP-Adresse eintippen ...")) : JoinAddress;
		float AW, AH; GetTextSize(Shown, AW, AH, Large, FMath::Max(0.7f, U * 1.1f));
		DrawText(Shown, FLinearColor(1, 1, 1, JoinAddress.IsEmpty() ? 0.4f : 0.95f), X + (W - AW) * 0.5f, Y + (H - AH) * 0.5f, Large, FMath::Max(0.7f, U * 1.1f));
		Y += H + Gap;
		if (Btn(TEXT("Beitreten")) && !JoinAddress.IsEmpty())
		{
			if (PlayerOwner) { PlayerOwner->ClientTravel(JoinAddress, ETravelType::TRAVEL_Absolute); }
		}
		else if (Btn(TEXT("Zurück"))) { MenuPage = 1; }
		DrawCenteredText(TEXT("Im selben WLAN: Host-IP eintippen. Übers Internet: kommt mit Epic Online Services."), Y + 10.f * U, FLinearColor(1, 1, 1, 0.5f), FMath::Max(0.6f, U * 0.8f));
	}
}

void AWCHUD::DrawStory(float SX, float SY, float U)
{
	AWCStory* Story = nullptr;
	for (TActorIterator<AWCStory> It(GetWorld()); It; ++It) { Story = *It; break; }
	UFont* Font = GEngine->GetMediumFont();
	const float TS = FMath::Max(0.7f, U * 1.15f);
	// Fahranzeige
	if (AWCCar* Car = Cast<AWCCar>(GetOwningPawn()))
	{
		if (IsTouchUIEnabled())
		{
			// iPhone: Tempo und Wagen oben in der Mitte, keine Tastatur-Hinweise
			DrawCenteredText(FString::Printf(TEXT("%d km/h"), FMath::RoundToInt(Car->GetSpeedKmh())), 26.f * U, FLinearColor(1, 1, 1, 0.95f), TS * 1.3f);
			DrawCenteredText(Car->GetCarName(), 26.f * U + 46.f * TS, FLinearColor(1.f, 0.78f, 0.35f, 0.9f), TS * 0.8f);
		}
		else
		{
			DrawText(Car->GetCarName(), FLinearColor(1.f, 0.78f, 0.35f, 0.95f), SX - 420.f * U, SY - 122.f * U, Font, TS);
			DrawText(FString::Printf(TEXT("%d km/h"), FMath::RoundToInt(Car->GetSpeedKmh())), FLinearColor(1, 1, 1, 0.9f), SX - 220.f * U, SY - 80.f * U, GEngine->GetLargeFont(), TS * 1.2f);
			DrawCenteredText(Car->IsPolice() ? TEXT("W/S Gas/Bremse   A/D lenken   Leertaste Handbremse   L Licht   N Nebel   K Sirene   rechte Maus umsehen   [E] Aussteigen") : TEXT("W/S Gas/Bremse   A/D lenken   Leertaste Handbremse   L Licht   N Nebel   rechte Maus umsehen   [E] Aussteigen"), SY - 40.f * U, FLinearColor(1, 1, 1, 0.55f), TS * 0.8f);
		}
	}
	if (!WC_STORY_MODE || !Story || !Story->IsActive()) // Story abgeschaltet: kein Ziel, kein Pfeil, kein Dialog
	{
		return;
	}
	// Ziel oben links
	if (!Story->GetObjective().IsEmpty())
	{
		DrawText(TEXT("ZIEL"), FLinearColor(1.f, 0.78f, 0.35f, 0.95f), 40.f * U, 70.f * U, Font, TS * 0.85f);
		DrawText(Story->GetObjective(), FLinearColor(1, 1, 1, 0.9f), 40.f * U, 96.f * U, Font, TS);
	}
	// Markierung: Raute ueber dem Ziel bzw. Pfeil am Bildrand
	FVector M;
	if (Story->GetMarker(M) && PlayerOwner)
	{
		FVector2D P;
		APawn* Me = GetOwningPawn();
		const bool bOn = UGameplayStatics::ProjectWorldToScreen(PlayerOwner, M + FVector(0, 0, 120.f), P, false) && P.X > 0 && P.Y > 0 && P.X < SX && P.Y < SY;
		const float Dist = Me ? FVector::Dist(Me->GetActorLocation(), M) / 100.f : 0.f;
		const FLinearColor C(1.f, 0.78f, 0.35f, 0.95f);
		if (bOn)
		{
			const float R = 12.f * U;
			DrawLine(P.X, P.Y - R, P.X + R, P.Y, C, 3.f); DrawLine(P.X + R, P.Y, P.X, P.Y + R, C, 3.f);
			DrawLine(P.X, P.Y + R, P.X - R, P.Y, C, 3.f); DrawLine(P.X - R, P.Y, P.X, P.Y - R, C, 3.f);
			DrawText(FString::Printf(TEXT("%d m"), FMath::RoundToInt(Dist)), C, P.X - 18.f * U, P.Y + 16.f * U, Font, TS * 0.8f);
		}
		else if (Me)
		{
			// Richtung relativ zur Blickrichtung -> Pfeil am Rand
			const FRotator ViewRot = PlayerOwner->GetControlRotation();
			const FVector To = (M - Me->GetActorLocation()).GetSafeNormal2D();
			const float Ang = FMath::DegreesToRadians(FRotator::NormalizeAxis(To.Rotation().Yaw - ViewRot.Yaw));
			const FVector2D Dir(FMath::Sin(Ang), -FMath::Cos(Ang));
			const FVector2D Ctr(SX * 0.5f, SY * 0.5f);
			const FVector2D Tip = Ctr + Dir * FMath::Min(SX, SY) * 0.42f;
			const FVector2D Side(-Dir.Y, Dir.X);
			DrawLine(Tip.X, Tip.Y, Tip.X - Dir.X * 26.f * U + Side.X * 14.f * U, Tip.Y - Dir.Y * 26.f * U + Side.Y * 14.f * U, C, 4.f);
			DrawLine(Tip.X, Tip.Y, Tip.X - Dir.X * 26.f * U - Side.X * 14.f * U, Tip.Y - Dir.Y * 26.f * U - Side.Y * 14.f * U, C, 4.f);
			DrawText(FString::Printf(TEXT("%d m"), FMath::RoundToInt(Dist)), C, Tip.X - 20.f * U - Dir.X * 50.f * U, Tip.Y - Dir.Y * 50.f * U, Font, TS * 0.8f);
		}
	}
	// Hinweise
	if (AWillow_CityCharacter* Hero = Cast<AWillow_CityCharacter>(GetOwningPawn()))
	{
		if (!Story->HasDialogue())
		{
			if (!Hero->GetFocusedTalk().IsNone()) { DrawCenteredText(Hero->GetFocusedTalk() == FName(TEXT("LOCKER")) ? TEXT("[E] Untersuchen") : TEXT("[E] Sprechen"), SY * 0.62f, FLinearColor(1, 0.85f, 0.5f, 0.95f), TS); }
			else if (Hero->GetFocusedCar()) { DrawCenteredText(TEXT("[E] Einsteigen"), SY * 0.62f, FLinearColor(1, 0.85f, 0.5f, 0.95f), TS); }
		}
	}
	// Dialogfeld unten: Sprecher + Text, E / Klick / Tippen = weiter
	if (Story->HasDialogue())
	{
		const float W = FMath::Min(SX - 80.f * U, 1300.f * U), H = 150.f * U, X = (SX - W) * 0.5f, Y = SY - H - 40.f * U;
		DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.88f), X, Y, W, H);
		const FLinearColor E(0.85f, 0.9f, 1.f, 0.4f);
		DrawLine(X, Y, X + W, Y, E, 2.f); DrawLine(X, Y + H, X + W, Y + H, E, 2.f);
		const FString Sp = Story->GetSpeaker();
		if (!Sp.IsEmpty()) { DrawText(Sp, FLinearColor(1.f, 0.78f, 0.35f, 1.f), X + 24.f * U, Y + 16.f * U, Font, TS); }
		DrawText(Story->GetText(), FLinearColor(1, 1, 1, 0.95f), X + 24.f * U, Y + 56.f * U, Font, TS * 1.05f);
		DrawText(TEXT("[E] / Tippen: weiter"), FLinearColor(1, 1, 1, 0.45f), X + W - 230.f * U, Y + H - 34.f * U, GEngine->GetSmallFont(), TS * 0.8f);
		float MX, MY;
		if (PollClick(MX, MY) && MY >= Y && MY <= Y + H) { AWCStory::Command(GetWorld(), GetOwningPawn(), 1); }
	}
}

void AWCHUD::ReleaseAllTouch()
{
	AWillow_CityCharacter* Hero = Cast<AWillow_CityCharacter>(GetOwningPawn());
	for (int32 f = 0; f < MaxFingers; ++f)
	{
		if (Fingers[f].bDown && Fingers[f].Role == ETouchRole::Button)
		{
			PressButton(Hero, Fingers[f].Button, false);
		}
		Fingers[f] = FFinger();
	}
	bStickActive = false;
	StickVector = FVector2D::ZeroVector;
}

// ======================================================================
// Pausenmenue (ESC)
// ======================================================================

void AWCHUD::TogglePauseMenu()
{
	if (MenuPage > 0)
	{
		if (MenuPage > 1) { MenuPage = 1; } // ESC im Untermenue: zurueck
		return;
	}
	if (bInventory)
	{
		SetInventory(false); // ESC schliesst zuerst das Inventar
		return;
	}
	SetPauseMenu(!bPauseMenu);
}

void AWCHUD::ToggleInventory()
{
	if (bPauseMenu)
	{
		return;
	}
	SetInventory(!bInventory);
}

void AWCHUD::SetInventory(bool bOpen)
{
	APlayerController* PC = PlayerOwner;
	if (!PC)
	{
		return;
	}
	bInventory = bOpen;
	InvHover = -1;
	ReleaseAllTouch();
	PC->SetPause(bOpen);
	PC->SetShowMouseCursor(bOpen);
	if (bOpen)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
	PC->FlushPressedKeys();
}

bool AWCHUD::PollClick(float& MX, float& MY)
{
	APlayerController* PC = PlayerOwner;
	MX = MY = -1.f;
	if (!PC)
	{
		return false;
	}
	PC->GetMousePosition(MX, MY);
	bool bClick = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	for (int32 f = 0; f < 5 && !bClick; ++f)
	{
		float TX, TY; bool bPressed = false;
		PC->GetInputTouchState((ETouchIndex::Type)f, TX, TY, bPressed);
		if (bPressed && !Fingers[f].bDown) { MX = TX; MY = TY; bClick = true; }
		Fingers[f].bDown = bPressed;
	}
	return bClick;
}

void AWCHUD::DrawInventory(AWillow_CityCharacter* Hero, float SX, float SY, float U)
{
	const FLinearColor Panel(0.11f, 0.12f, 0.13f, 0.90f), Chip(1.f, 1.f, 1.f, 0.08f), ChipHover(1.f, 1.f, 1.f, 0.16f);
	const FLinearColor Light(0.92f, 0.93f, 0.95f, 0.95f), Dark(0.10f, 0.11f, 0.12f, 0.98f);
	const FLinearColor T1(0.95f, 0.96f, 0.97f, 0.98f), T2(0.72f, 0.75f, 0.78f, 0.95f), Row(1.f, 1.f, 1.f, 0.05f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), 0.f, 0.f, SX, SY);
	const float PW = FMath::Min(SX - 40.f, 1100.f * U), PH = FMath::Min(SY - 40.f, 720.f * U);
	const float PX = (SX - PW) * 0.5f, PY = (SY - PH) * 0.5f, Pd = 28.f * U;
	RoundRect(PX, PY, PW, PH, 18.f * U, Panel);
	Txt(TEXT("Inventar"), PX + Pd, PY + Pd - 4.f * U, 0, 24.f * U, T1);

	float MX, MY;
	const bool bClick = PollClick(MX, MY);
	InvHover = -1;
	const TArray<AWillow_CityCharacter::FInvEntry>& Inv = Hero->GetInventory();
	auto In = [&](float X, float Y, float W, float H) { return MX >= X && MX <= X + W && MY >= Y && MY <= Y + H; };

	// Schliessen
	{
		const FString L(TEXT("Schließen  (I)")); const FVector2D S = TxtSize(L, 0, 13.f * U);
		const float W = S.X + 28.f * U, H = 34.f * U, X = PX + PW - Pd - W, Y = PY + Pd - 6.f * U;
		const bool bH = In(X, Y, W, H);
		RoundRect(X, Y, W, H, 10.f * U, bH ? ChipHover : Chip);
		Txt(L, X + 14.f * U, Y + (H - S.Y) * 0.5f, 0, 13.f * U, T1);
		if (bClick && bH) { SetInventory(false); return; }
	}
	// Reiter
	static const TCHAR* TabNames[4] = { TEXT("Waffen"), TEXT("Munition"), TEXT("Sammelstücke"), TEXT("Gegenstände") };
	float TX = PX + Pd; const float TY = PY + Pd + 44.f * U;
	for (int32 t = 0; t < 4; ++t)
	{
		const FVector2D S = TxtSize(TabNames[t], 0, 14.f * U); const float W = S.X + 32.f * U, H = 36.f * U;
		const bool bH = In(TX, TY, W, H);
		RoundRect(TX, TY, W, H, H * 0.5f, InvTab == t ? Light : (bH ? ChipHover : Chip));
		Txt(TabNames[t], TX + 16.f * U, TY + (H - S.Y) * 0.5f, 0, 14.f * U, InvTab == t ? Dark : T1);
		if (bClick && bH) { InvTab = t; }
		TX += W + 8.f * U;
	}
	const float CX0 = PX + Pd, CY0 = TY + 36.f * U + 22.f * U, CW = PW - 2.f * Pd;
	FString HoverDesc;
	auto IsAmmo = [](const FWCItemDef* D) { return D && (FName(D->Id) == FName(TEXT("ShellBox")) || FName(D->Id) == FName(TEXT("AmmoBox"))); };
	auto WeaponAmmo = [&](int32 i, const FWCItemDef* Def, int32& Ammo, int32& Res)
	{
		const bool bEq = Hero->GetEquippedIndex(Def->Slot) == i;
		Ammo = bEq ? Hero->GetAmmoInSlot(Def->Slot) : Inv[i].Ammo;
		Res = bEq ? Hero->GetReserveInSlot(Def->Slot) : Inv[i].Reserve;
	};

	if (InvTab == 0)
	{
		// Waffen als Kacheln (3 pro Reihe)
		const float TW = (CW - 24.f * U) / 3.f, TH = 170.f * U;
		float GY = CY0; int32 Col = 0; bool bAny = false;
		for (int32 i = 0; i < Inv.Num(); ++i)
		{
			const FWCItemDef* Def = WCFindItem(Inv[i].Id);
			if (!Def || Def->Slot < 0) { continue; }
			bAny = true;
			const float X = CX0 + Col * (TW + 12.f * U), Y = GY;
			const bool bEq = Hero->GetEquippedIndex(Def->Slot) == i, bH = In(X, Y, TW, TH);
			if (bH) { InvHover = i; HoverDesc = Def->Desc; if (bClick) { Hero->EquipEntry(i); } }
			if (bEq) { RoundRect(X - 2.f * U, Y - 2.f * U, TW + 4.f * U, TH + 4.f * U, 14.f * U, Light); }
			RoundRect(X, Y, TW, TH, 12.f * U, bH ? FLinearColor(0.21f, 0.22f, 0.24f, 0.97f) : FLinearColor(0.16f, 0.17f, 0.18f, 0.97f));
			{ const float IH = FMath::Min(100.f * U, (TW - 60.f * U) * 0.5f); DrawUi(Def->Id, FVector2D(X + TW * 0.5f, Y + 10.f * U + IH * 0.5f), IH * 2.f, IH); }
			Txt(Def->Name, X + 14.f * U, Y + TH - 54.f * U, 0, 14.f * U, T1);
			int32 Ammo, Res; WeaponAmmo(i, Def, Ammo, Res);
			Txt(FString::Printf(TEXT("%d / %d  |  %d"), Ammo, Def->Mag, Res), X + 14.f * U, Y + TH - 30.f * U, 0, 12.f * U, T2);
			Txt(FString::Printf(TEXT("%d"), Def->Slot + 1), X + TW - 24.f * U, Y + 10.f * U, 0, 12.f * U, bEq ? T1 : T2);
			if (++Col >= 3) { Col = 0; GY += TH + 12.f * U; }
		}
		if (!bAny) { Txt(TEXT("Noch keine Waffen"), CX0, CY0, 0, 14.f * U, T2); }
	}
	else if (InvTab == 1)
	{
		// Munition: je Waffe Magazin und Reserve, darunter Munitionskisten mit Menge
		const float RH = 44.f * U, C1 = CX0 + CW * 0.50f, C2 = CX0 + CW * 0.72f;
		float Y = CY0;
		Txt(TEXT("Waffe"), CX0 + 16.f * U, Y, 0, 12.f * U, T2); Txt(TEXT("Magazin"), C1, Y, 0, 12.f * U, T2); Txt(TEXT("Reserve"), C2, Y, 0, 12.f * U, T2);
		Y += 24.f * U;
		for (int32 i = 0; i < Inv.Num(); ++i)
		{
			const FWCItemDef* Def = WCFindItem(Inv[i].Id);
			if (!Def || Def->Slot < 0) { continue; }
			int32 Ammo, Res; WeaponAmmo(i, Def, Ammo, Res);
			RoundRect(CX0, Y, CW, RH, 10.f * U, Row);
			const float TyY = Y + (RH - 14.f * U * 1.3f) * 0.5f;
			Txt(Def->Name, CX0 + 16.f * U, TyY, 0, 14.f * U, T1);
			Txt(FString::Printf(TEXT("%d / %d"), Ammo, Def->Mag), C1, TyY, 0, 14.f * U, T1);
			Txt(FString::Printf(TEXT("%d"), Res), C2, TyY, 0, 14.f * U, Res == 0 ? FLinearColor(0.95f, 0.42f, 0.38f, 0.98f) : T1);
			if (In(CX0, Y, CW, RH)) { HoverDesc = Def->Desc; }
			Y += RH + 6.f * U;
		}
		Y += 14.f * U;
		Txt(TEXT("Munitionskisten"), CX0 + 16.f * U, Y, 0, 12.f * U, T2); Txt(TEXT("Menge"), C2, Y, 0, 12.f * U, T2);
		Y += 24.f * U;
		bool bAny = false;
		for (int32 i = 0; i < Inv.Num(); ++i)
		{
			const FWCItemDef* Def = WCFindItem(Inv[i].Id);
			if (!IsAmmo(Def)) { continue; }
			bAny = true;
			RoundRect(CX0, Y, CW, RH, 10.f * U, Row);
			const float TyY = Y + (RH - 14.f * U * 1.3f) * 0.5f;
			Txt(Def->Name, CX0 + 16.f * U, TyY, 0, 14.f * U, T1);
			Txt(FString::Printf(TEXT("× %d"), Inv[i].Count), C2, TyY, 0, 14.f * U, T1);
			if (In(CX0, Y, CW, RH)) { HoverDesc = Def->Desc; }
			Y += RH + 6.f * U;
		}
		if (!bAny) { Txt(TEXT("Keine Munitionskisten"), CX0 + 16.f * U, Y, 0, 14.f * U, T2); }
	}
	else if (InvTab == 2)
	{
		// Sammelstuecke: USB-Sticks
		float Y = CY0;
		if (AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>())
		{
			Txt(TEXT("USB-Sticks"), CX0, Y, 0, 12.f * U, T2); Y += 22.f * U;
			Txt(FString::Printf(TEXT("%d von %d gefunden"), GS->SticksFound, GS->SticksTotal), CX0, Y, 0, 22.f * U, T1); Y += 44.f * U;
			const float RH = 36.f * U;
			for (int32 i = FMath::Max(0, GS->FoundFiles.Num() - 8); i < GS->FoundFiles.Num(); ++i)
			{
				FString Line = GS->FoundFiles[i];
				if (Line.Len() > 80) { Line = Line.Left(78) + TEXT("..."); }
				RoundRect(CX0, Y, CW, RH, 10.f * U, Row);
				Txt(Line, CX0 + 16.f * U, Y + (RH - 13.f * U * 1.3f) * 0.5f, 0, 13.f * U, T1);
				Y += RH + 6.f * U;
			}
			if (GS->FoundFiles.Num() == 0) { Txt(TEXT("Noch nichts gefunden"), CX0, Y, 0, 14.f * U, T2); }
		}
	}
	else
	{
		// Gegenstaende (ohne Munition) mit Menge
		const float RH = 56.f * U, C2 = CX0 + CW * 0.72f;
		float Y = CY0; bool bAny = false;
		Txt(TEXT("Gegenstand"), CX0 + 16.f * U, Y, 0, 12.f * U, T2); Txt(TEXT("Menge"), C2, Y, 0, 12.f * U, T2); Y += 24.f * U;
		for (int32 i = 0; i < Inv.Num(); ++i)
		{
			const FWCItemDef* Def = WCFindItem(Inv[i].Id);
			if (!Def || Def->Slot >= 0 || IsAmmo(Def)) { continue; }
			bAny = true;
			RoundRect(CX0, Y, CW, RH, 10.f * U, Row);
			if (UiTex(Def->Id)) { DrawUi(Def->Id, FVector2D(CX0 + 54.f * U, Y + RH * 0.5f), 92.f * U, 46.f * U); }
			Txt(Def->Name, CX0 + 112.f * U, Y + (RH - 14.f * U * 1.3f) * 0.5f, 0, 14.f * U, T1);
			Txt(FString::Printf(TEXT("× %d"), Inv[i].Count), C2, Y + (RH - 14.f * U * 1.3f) * 0.5f, 0, 14.f * U, T1);
			if (In(CX0, Y, CW, RH)) { HoverDesc = Def->Desc; }
			Y += RH + 6.f * U;
		}
		if (!bAny) { Txt(TEXT("Noch nichts gefunden"), CX0 + 16.f * U, Y, 0, 14.f * U, T2); }
	}

	// Beschreibung unten
	{
		const float DH = 64.f * U, DY = PY + PH - Pd - DH;
		RoundRect(CX0, DY, CW, DH, 12.f * U, Row);
		const FString Desc = HoverDesc.IsEmpty() ? FString(InvTab == 0 ? TEXT("Waffe anklicken bzw. antippen zum Ausrüsten.") : TEXT("")) : HoverDesc;
		TArray<FString> Words; Desc.ParseIntoArray(Words, TEXT(" "));
		FString LineBuf; float LY = DY + 10.f * U;
		for (const FString& W : Words)
		{
			const FString Test = LineBuf.IsEmpty() ? W : LineBuf + TEXT(" ") + W;
			if (TxtSize(Test, 0, 13.f * U).X > CW - 28.f * U && !LineBuf.IsEmpty()) { Txt(LineBuf, CX0 + 14.f * U, LY, 0, 13.f * U, T1); LY += 20.f * U; LineBuf = W; }
			else { LineBuf = Test; }
		}
		if (!LineBuf.IsEmpty()) { Txt(LineBuf, CX0 + 14.f * U, LY, 0, 13.f * U, T1); }
	}
}

void AWCHUD::SetPauseMenu(bool bOpen)
{
	APlayerController* PC = PlayerOwner;
	if (!PC)
	{
		return;
	}
	bPauseMenu = bOpen;
	PauseHover = -1;
	ReleaseAllTouch();
	PC->SetPause(bOpen);
	if (bOpen)
	{
		PC->SetShowMouseCursor(true);
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->FlushPressedKeys();
	}
	else
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
		PC->FlushPressedKeys();
	}
}

void AWCHUD::DrawPauseMenu(float SX, float SY, float U)
{
	APlayerController* PC = PlayerOwner;
	MenuStyle = 1;
	// Maus oder Finger
	float MX = -1.f, MY = -1.f;
	bool bClick = false;
	if (PC)
	{
		PC->GetMousePosition(MX, MY);
		bClick = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
		for (int32 f = 0; f < 5 && !bClick; ++f)
		{
			float TX, TY; bool bPressed = false;
			PC->GetInputTouchState((ETouchIndex::Type)f, TX, TY, bPressed);
			if (bPressed && !Fingers[f].bDown) { MX = TX; MY = TY; bClick = true; }
			Fingers[f].bDown = bPressed;
		}
	}
	// Pause = Handy: der Spieler zieht sein Handy raus, das Menue ist der Bildschirm
	float PIX, PIY, PIW, PIH;
	DrawPhoneFrame(SX, SY, U, WCClockStr(GetWorld()), PIX, PIY, PIW, PIH);
	const FLinearColor Light(0.95f, 0.96f, 0.97f, 1.f), White(1.f, 1.f, 1.f, 1.f);
	Txt(TEXT("Pause"), PIX, PIY, 0, PIW * 0.085f, Light);
	struct FApp { const TCHAR* Name; FLinearColor Col; };
	const FApp Apps[4] = { { TEXT("Weiter"), SRgb(0.20f, 0.72f, 0.42f) }, { TEXT("Einstellungen"), SRgb(0.55f, 0.58f, 0.63f) }, { TEXT("Hauptmenü"), SRgb(0.26f, 0.52f, 0.95f) }, { TEXT("Beenden"), SRgb(0.90f, 0.35f, 0.32f) } };
	auto Tri = [&](const FVector2D& A, const FVector2D& B, const FVector2D& C2)
	{
		TArray<FCanvasUVTri> T; FCanvasUVTri Tr; Tr.V0_Pos = A; Tr.V1_Pos = B; Tr.V2_Pos = C2; Tr.V0_Color = Tr.V1_Color = Tr.V2_Color = White; T.Add(Tr);
		FCanvasTriangleItem It(T, GWhiteTexture); It.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(It);
	};
	PauseHover = -1;
	int32 Clicked = -1;
	float Y = PIY + PIW * 0.18f;
	const float RH = PIW * 0.19f, Gp = PIW * 0.035f;
	for (int32 i = 0; i < 4; ++i)
	{
		const bool bH = MX >= PIX && MX <= PIX + PIW && MY >= Y && MY <= Y + RH;
		RoundRect(PIX, Y, PIW, RH, RH * 0.28f, bH ? FLinearColor(1.f, 1.f, 1.f, 0.18f) : FLinearColor(1.f, 1.f, 1.f, 0.08f));
		const float Sq = RH * 0.62f; const FVector2D IC(PIX + RH * 0.19f + Sq * 0.5f, Y + RH * 0.5f); const float S = Sq * 0.5f, Th = FMath::Max(2.f, S * 0.12f);
		RoundRect(IC.X - S, IC.Y - S, Sq, Sq, Sq * 0.26f, Apps[i].Col);
		if (i == 0) { Tri(IC + FVector2D(-S * 0.30f, -S * 0.45f), IC + FVector2D(-S * 0.30f, S * 0.45f), IC + FVector2D(S * 0.48f, 0.f)); }
		else if (i == 1)
		{
			DrawRing(IC, S * 0.42f, White, Th, 24); DrawDisc(IC, S * 0.16f, White, 16);
			for (int32 k = 0; k < 8; ++k) { const float A = k * PI / 4.f; DrawLine(IC.X + FMath::Cos(A) * S * 0.50f, IC.Y + FMath::Sin(A) * S * 0.50f, IC.X + FMath::Cos(A) * S * 0.72f, IC.Y + FMath::Sin(A) * S * 0.72f, White, Th); }
		}
		else if (i == 2) { Tri(IC + FVector2D(-S * 0.72f, -S * 0.05f), IC + FVector2D(S * 0.72f, -S * 0.05f), IC + FVector2D(0.f, -S * 0.72f)); DrawRect(White, IC.X - S * 0.46f, IC.Y - S * 0.05f, S * 0.92f, S * 0.66f); }
		else { DrawRing(IC, S * 0.48f, White, Th, 24); DrawLine(IC.X, IC.Y - S * 0.78f, IC.X, IC.Y - S * 0.10f, White, Th); }
		const float Sz = RH * 0.30f;
		Txt(Apps[i].Name, PIX + RH * 0.19f + Sq + RH * 0.26f, Y + RH * 0.5f - TxtSize(Apps[i].Name, 0, Sz).Y * 0.5f, 0, Sz, Light);
		if (bH && bClick) { Clicked = i; }
		Y += RH + Gp;
	}
	Txt(TEXT("ESC: weiterspielen"), PIX + PIW * 0.5f, PIY + PIH + PIW * 0.005f, 0, PIW * 0.032f, FLinearColor(1.f, 1.f, 1.f, 0.45f), true);

	if (Clicked == 0)
	{
		SetPauseMenu(false);
	}
	else if (Clicked == 1)
	{
		SetPauseMenu(false);
		bSettingsFromPause = true;
		SetMenu(2);
	}
	else if (Clicked == 2)
	{
		SetPauseMenu(false);
		SetMenu(1);
	}
	else if (Clicked == 3)
	{
		SetPauseMenu(false);
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false); // im Editor: beendet das Testspiel
	}
}

void AWCHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const float SX = Canvas->ClipX;
	const float SY = Canvas->ClipY;
	SafeX = ((PLATFORM_IOS || PLATFORM_ANDROID) || CVarWCSafeTest.GetValueOnGameThread() > 0) ? SX * 0.062f : 0.f;
	const float UI = FMath::Clamp(SY / 1080.f * WCTextScale(), 0.6f, 3.f);
	UFont* Font = GEngine->GetMediumFont();
	const float Dt = GetWorld()->GetDeltaSeconds();
	UpdateInputDevice();
	TickAutoTour(Cast<AWillow_CityCharacter>(GetOwningPawn()), Dt);
	if (FParse::Param(FCommandLine::Get(), TEXT("WCTour")))
	{
		NetDebugClock += Dt;
		if (NetDebugClock > 5.f)
		{
			NetDebugClock = 0.f;
			for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It) { UE_LOG(LogTemp, Log, TEXT("WC_NET %s"), *It->DebugNetState()); }
		}
	}
	if (bPauseMenu)
	{
		DrawPauseMenu(SX, SY, SY / 1080.f * WCTextScale());
		return;
	}
	if (MenuPage > 0)
	{
		DrawMainMenu(SX, SY, SY / 1080.f * WCTextScale());
		return;
	}
	if (bTouchEdit) { DrawTouchEdit(SX, SY, SY / 1080.f); return; }
	if (bFullMap) { DrawFullMap(SX, SY, SY / 1080.f * FMath::Min(WCTextScale(), 1.3f)); return; }
	DrawStory(SX, SY, SY / 1080.f * WCTextScale());
	// Minimap entfernt (Karte weiter ueber Taste M)
	// Karte: Taste M, am Mac auch Klick auf die Minimap
	if (PlayerOwner && !bInventory)
	{
		float CX = 0.f, CY = 0.f; PlayerOwner->GetMousePosition(CX, CY);
		if (PlayerOwner->WasInputKeyJustPressed(EKeys::M) || (!IsTouchUIEnabled() && PlayerOwner->WasInputKeyJustPressed(EKeys::LeftMouseButton) && MiniR > 0.f && FVector2D::Distance(FVector2D(CX, CY), MiniC) < MiniR)) { ToggleFullMap(); return; }
	}
	// Im Auto: Lenk-Stick, Gas, Bremse, Handbremse, Licht, Nebel, Sirene, Aussteigen
	if (AWCCar* Car = Cast<AWCCar>(GetOwningPawn()))
	{
		if (IsTouchUIEnabled())
		{
			const float U = SY / 1080.f;
			LayoutTouch(SX, SY, U, true);
			UpdateTouch(nullptr, SX, SY, U, Dt);
			if (Cast<AWCCar>(GetOwningPawn())) { DrawTouch(nullptr, SX, SY, U, Dt); }
		}
		return;
	}
	if (bInventory)
	{
		if (AWillow_CityCharacter* InvHero = Cast<AWillow_CityCharacter>(GetOwningPawn()))
		{
			DrawInventory(InvHero, SX, SY, SY / 1080.f * WCTextScale());
		}
		return;
	}

	AWillow_CityCharacter* Hero = Cast<AWillow_CityCharacter>(GetOwningPawn());

	// Uhr oben rechts; Fund-Meldung in der Mitte
	if (AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>())
	{
		// Uhrzeit (klein, oben rechts, links neben den Knoepfen)
		if (const AWCWorld* Wo = WCOrte::Haupt(GetWorld()))
		{
			const int32 Min = FMath::FloorToInt(FMath::Max(0.f, Wo->GetHour()) * 60.f) % 1440;
			const FString T = FString::Printf(TEXT("%02d:%02d"), Min / 60, Min % 60);
			const float U0 = SY / 1080.f, Sz = 12.f * UI;
			const FVector2D TS = TxtSize(T, 0, Sz);
			const float Rt = SX - SafeX - (IsTouchUIEnabled() ? 290.f : 100.f) * U0, CY = 56.f * U0;
			RoundRect(Rt - TS.X - 20.f * UI, CY - 15.f * UI, TS.X + 20.f * UI, 30.f * UI, 9.f * UI, FLinearColor(0.11f, 0.12f, 0.13f, 0.55f));
			Txt(T, Rt - TS.X - 10.f * UI, CY - TS.Y * 0.5f, 0, Sz, FLinearColor(0.95f, 0.96f, 0.97f, 0.95f));
			if (!IsTouchUIEnabled() && Cast<AWillow_CityCharacter>(GetOwningPawn()))
			{
				// PC: kleines Rucksack-Symbol mit Tastenhinweis (Inventar: Taste I)
				const FVector2D BC(SX - SafeX - 56.f * U0, CY); const float BR = 24.f * U0;
				RoundRect(BC.X - BR, BC.Y - BR, BR * 2.f, BR * 2.f, BR * 0.32f, FLinearColor(0.11f, 0.12f, 0.13f, 0.55f));
				DrawIcon(TEXT("Bag"), BC, BR * 0.48f, FLinearColor(0.95f, 0.96f, 0.97f, 0.92f), nullptr);
				Txt(TEXT("I"), BC.X + BR * 0.38f, BC.Y + BR * 0.22f, 0, 9.f * UI, FLinearColor(0.80f, 0.82f, 0.85f, 0.9f));
			}
		}

		const float Age = GetWorld()->GetTimeSeconds() - GS->LastFindLocalTime;
		if (Age < 7.f && !GS->LastFindText.IsEmpty())
		{
			const float A = FMath::Clamp(FMath::Min(Age * 3.f, (7.f - Age) * 1.5f), 0.f, 1.f);
			TArray<FString> Lines;
			GS->LastFindText.ParseIntoArrayLines(Lines);
			float Y = SY * 0.16f;
			for (int32 i = 0; i < Lines.Num(); ++i)
			{
				DrawCenteredText(Lines[i], Y, i == 0 ? FLinearColor(1.f, 0.85f, 0.45f, A) : FLinearColor(0.9f, 0.92f, 0.95f, A), UI * (i == 0 ? 1.15f : 1.f));
				Y += 30.f * UI;
			}
		}
	}

	if (!Hero)
	{
		return;
	}

	DrawHealth(Hero, SX, SY, UI, Dt);

	// Hinweise unten
	float HintY = SY - 168.f * UI;
	if (AWCUsbStick* Stick = Hero->GetFocusedStick())
	{
		const float P = Hero->GetInteractProgress();
		DrawCenteredText(P > 0.f ? TEXT("Aufheben ...") : TEXT("[E] halten: USB-Stick aufheben"), HintY, FLinearColor(1, 1, 1, 0.95f), UI);
		if (P > 0.f)
		{
			const float W = 160.f * UI;
			DrawRect(FLinearColor(0, 0, 0, 0.5f), (SX - W) * 0.5f, HintY + 32.f * UI, W, 4.f * UI);
			DrawRect(FLinearColor(1, 1, 1, 0.9f), (SX - W) * 0.5f, HintY + 32.f * UI, W * FMath::Clamp(P, 0.f, 1.f), 4.f * UI);
		}
		HintY -= 34.f * UI;
	}
	if (Hero->GetFocusedPickup())
	{
		const FWCItemDef* PDef = WCFindItem(Hero->GetFocusedPickup()->ItemId);
		const FString PHint = (PDef && PDef->Slot == -3) ? FString::Printf(TEXT("[E] %s"), PDef->Name) : FString::Printf(TEXT("[E] %s nehmen"), PDef ? PDef->Name : TEXT("Gegenstand"));
		DrawCenteredText(PHint, HintY, FLinearColor(1, 0.85f, 0.5f, 0.95f), UI);
		HintY -= 34.f * UI;
	}
	if (AWCDoor* Door = Hero->GetFocusedDoor())
	{
		if (!Hero->GetFocusedStick())
		{
			DrawCenteredText(IsTouchUIEnabled() ? (Door->IsOpen() ? TEXT("Hand-Knopf: Tür schließen") : TEXT("Hand-Knopf: Tür öffnen")) : (Door->IsOpen() ? TEXT("[E] Tür schließen") : TEXT("[E] Tür öffnen")), HintY, FLinearColor(1, 1, 1, 0.9f), UI);
			HintY -= 34.f * UI;
		}
	}
	if (Hero->CanClimbNow())
	{
		DrawCenteredText(IsTouchUIEnabled() ? TEXT("Pfeil-Knopf: Klettern") : TEXT("[Leertaste] Klettern"), HintY, FLinearColor(1, 1, 1, 0.8f), UI * 0.9f);
	}

	if (AWCKampf* Kampf = AWCKampf::Get(GetWorld(), false))
	{
		if (Kampf->IsRunning()) { DrawCenteredText(Kampf->Left > 0 ? FString::Printf(TEXT("RUNDE %d von 3   -   noch %d"), Kampf->Round, Kampf->Left) : FString::Printf(TEXT("RUNDE %d"), Kampf->Round), 34.f * UI, FLinearColor(1.f, 0.35f, 0.25f, 0.95f), UI * 1.25f); }
	}
	DrawWeapon(Hero, SX, SY, UI);
	DrawZombieHud(Hero, SX, SY, UI);
	DrawDeath(Hero, SX, SY, UI);
	if (Hero->IsPlayerDead())
	{
		return; // Todesbildschirm ersetzt die Touch-Steuerung
	}
	if (IsTouchUIEnabled())
	{
		const float U = SY / 1080.f;
		LayoutTouch(SX, SY, U, false);
		UpdateTouch(Hero, SX, SY, U, Dt);
		DrawTouch(Hero, SX, SY, U, Dt);
	}
}

void AWCHUD::DrawZombieHud(AWillow_CityCharacter* Hero, float SX, float SY, float UI)
{
	UFont* Font = GEngine->GetMediumFont();
	UFont* Large = GEngine->GetLargeFont();
	AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>();
	// Roter Rand bei Schaden
	if (Hero->GetDamageFlash() > 0.f)
	{
		// weicher Rand statt harter Balken
		const float A = 0.18f * Hero->GetDamageFlash(), B = SY * 0.13f;
		for (int32 k = 0; k < 8; ++k) { const float Bk = B * (1.f - k / 8.f); const FLinearColor Rd(0.45f, 0.f, 0.f, A / 5.f); DrawRect(Rd, 0, 0, SX, Bk); DrawRect(Rd, 0, SY - Bk, SX, Bk); DrawRect(Rd, 0, Bk, Bk, SY - 2 * Bk); DrawRect(Rd, SX - Bk, Bk, Bk, SY - 2 * Bk); }
	}
	if (!GS || !GS->bZombieMode)
	{
		return;
	}
	// Welle oben Mitte, Punkte oben links (Leben steht unten in der Mitte)
	DrawCenteredText(FString::Printf(TEXT("WELLE %d"), GS->Wave), 28.f * UI, FLinearColor(1.f, 0.78f, 0.35f, 1.f), UI * 1.4f);
	if (GS->ZombiesLeft == 0 && GS->NextWaveIn > 0.05f)
	{
		DrawCenteredText(FString::Printf(TEXT("NÄCHSTE WELLE IN %d"), FMath::CeilToInt(GS->NextWaveIn)), 70.f * UI, FLinearColor(1, 1, 1, 0.9f), UI);
	}
	else
	{
		DrawCenteredText(FString::Printf(TEXT("Zombies: %d"), GS->ZombiesLeft), 70.f * UI, FLinearColor(1, 1, 1, 0.7f), UI * 0.9f);
	}
	DrawText(FString::Printf(TEXT("PUNKTE %d"), GS->Score), FLinearColor(1, 1, 1, 0.9f), 40.f * UI, 30.f * UI, Font, UI);
	const float TAge = GetWorld()->GetTimeSeconds() - GS->ToastLocalTime;
	if (TAge < 3.f && !GS->Toast.IsEmpty())
	{
		DrawCenteredText(GS->Toast, SY * 0.3f, FLinearColor(1.f, 0.2f, 0.15f, FMath::Clamp(3.f - TAge, 0.f, 1.f)), UI * 2.f);
	}
}

void AWCHUD::DrawDeath(AWillow_CityCharacter* Hero, float SX, float SY, float UI)
{
	UFont* Large = GEngine->GetLargeFont();
	AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>();
	// Todesbildschirm
	if (Hero->IsPlayerDead())
	{
		DrawRect(FLinearColor(0.15f, 0.f, 0.f, 0.6f), 0, 0, SX, SY);
		DrawCenteredText(TEXT("DU BIST TOT"), SY * 0.3f, FLinearColor(1.f, 0.25f, 0.2f, 1.f), UI * 2.2f);
		if (GS && GS->bZombieMode) { DrawCenteredText(FString::Printf(TEXT("Welle %d   |   Punkte %d"), GS->Wave, GS->Score), SY * 0.3f + 70.f * UI, FLinearColor(1, 1, 1, 0.9f), UI * 1.1f); }
		const float BW = 260.f * UI, BH = 60.f * UI, BX = (SX - BW) * 0.5f, BY = SY * 0.55f;
		float MX, MY;
		if (PlayerOwner) { PlayerOwner->SetShowMouseCursor(true); }
		const bool bClick = PollClick(MX, MY);
		const bool bHover = MX >= BX && MX <= BX + BW && MY >= BY && MY <= BY + BH;
		RoundRect(BX, BY, BW, BH, 14.f * UI, bHover ? FLinearColor(1.f, 1.f, 1.f, 0.22f) : FLinearColor(0.11f, 0.12f, 0.13f, 0.85f));
		float TW, TH; GetTextSize(TEXT("NOCHMAL"), TW, TH, Large, UI);
		DrawText(TEXT("NOCHMAL"), FLinearColor(1, 1, 1, 0.95f), BX + (BW - TW) * 0.5f, BY + (BH - TH) * 0.5f, Large, UI);
		if (bClick && bHover)
		{
			if (GS && GS->bZombieMode) { Hero->ServerRestartZombies(); } else { Hero->ServerRevive(); }
			if (PlayerOwner) { PlayerOwner->SetShowMouseCursor(false); PlayerOwner->SetInputMode(FInputModeGameOnly()); }
		}
	}
}

void AWCHUD::DrawWeapon(AWillow_CityCharacter* Hero, float SX, float SY, float UI)
{
	UFont* Font = GEngine->GetMediumFont();
	const float CX = SX * 0.5f, CY = SY * 0.5f;
	if (Hero->IsAiming())
	{
		// Fadenkreuz beim Zielen
		const float G = 6.f * UI, L = 10.f * UI, T = FMath::Max(2.f, 2.f * UI);
		const FLinearColor C(1.f, 1.f, 1.f, 0.85f);
		DrawRect(C, CX - G - L, CY - T * 0.5f, L, T);
		DrawRect(C, CX + G, CY - T * 0.5f, L, T);
		DrawRect(C, CX - T * 0.5f, CY - G - L, T, L);
		DrawRect(C, CX - T * 0.5f, CY + G, T, L);
	}
	else
	{
		// Kleiner Punkt in der Bildmitte zum Zielen auf Sticks
		DrawRect(FLinearColor(1, 1, 1, 0.35f), CX - 1.5f, CY - 1.5f, 3.f, 3.f);
	}
	if (Hero->GetHitMarker() > 0.f)
	{
		const float A = Hero->GetHitMarker() / 0.25f;
		DrawLine(CX - 14.f * UI, CY - 14.f * UI, CX - 6.f * UI, CY - 6.f * UI, FLinearColor(1, 0.3f, 0.2f, A), 2.f);
		DrawLine(CX + 14.f * UI, CY - 14.f * UI, CX + 6.f * UI, CY - 6.f * UI, FLinearColor(1, 0.3f, 0.2f, A), 2.f);
		DrawLine(CX - 14.f * UI, CY + 14.f * UI, CX - 6.f * UI, CY + 6.f * UI, FLinearColor(1, 0.3f, 0.2f, A), 2.f);
		DrawLine(CX + 14.f * UI, CY + 14.f * UI, CX + 6.f * UI, CY + 6.f * UI, FLinearColor(1, 0.3f, 0.2f, A), 2.f);
	}
	// Waffe: kleines graues Panel oben rechts unter den Knoepfen (Name klein, Munition gross)
	{
		const float U0 = SY / 1080.f;
		const bool bR = Hero->IsReloading();
		const bool bHasMag = Hero->GetMagSize() > 0;
		const FString WName = Hero->GetWeaponName();
		const FString Cur = bR ? FString(TEXT("Nachladen")) : FString::Printf(TEXT("%d"), Hero->GetAmmo());
		const FString Rest = (bR || !bHasMag) ? FString() : FString::Printf(TEXT("/ %d  |  %d"), Hero->GetMagSize(), Hero->GetReserveAmmo());
		const float NS = 11.f * UI, CSz = (bR ? 14.f : 22.f) * UI, RS = 12.f * UI, Pd = 12.f * UI;
		const FVector2D NSz = TxtSize(WName, 0, NS), CS = TxtSize(Cur, 0, CSz), RSz = TxtSize(Rest, 0, RS);
		const float AmmoW = bHasMag ? CS.X + (Rest.IsEmpty() ? 0.f : 8.f * UI + RSz.X) + (bR ? 28.f * UI : 0.f) : 0.f;
		const float W = FMath::Max(120.f * UI, FMath::Max(NSz.X, AmmoW) + 2.f * Pd);
		const float H = bHasMag ? NSz.Y + CS.Y + 2.f * Pd - 2.f * UI : NSz.Y + 2.f * Pd;
		const float X0 = SX - SafeX - 24.f * U0 - W, Y0 = 96.f * U0;
		RoundRect(X0, Y0, W, H, 12.f * UI, FLinearColor(0.11f, 0.12f, 0.13f, 0.55f));
		Txt(WName, X0 + Pd, Y0 + Pd - 2.f * UI, 0, NS, FLinearColor(0.72f, 0.75f, 0.78f, 0.95f));
		if (bHasMag)
		{
			const float AY = Y0 + Pd - 2.f * UI + NSz.Y;
			Txt(Cur, X0 + Pd, AY, 0, CSz, (!bR && Hero->GetAmmo() == 0) ? FLinearColor(0.95f, 0.42f, 0.38f, 0.98f) : FLinearColor(0.95f, 0.96f, 0.97f, 0.98f));
			if (!Rest.IsEmpty()) { Txt(Rest, X0 + Pd + CS.X + 8.f * UI, AY + CS.Y - RSz.Y - 2.f * UI, 0, RS, FLinearColor(0.72f, 0.75f, 0.78f, 0.95f)); }
		}
		if (bR) { DrawReloadSpinner(FVector2D(X0 + W - 22.f * UI, Y0 + H - 22.f * UI), 8.f * UI, Hero->GetReloadProgress()); }
	}
}

void AWCHUD::DrawReloadSpinner(const FVector2D& C, float R, float Progress)
{
	// Drehender Kreis: ein heller Bogen laeuft rundherum, darunter fuellt sich der Fortschritt
	const float T = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	const float Spin = T * 2.f * PI * 1.4f;
	const int32 Seg = 24;
	DrawRing(C, R, FLinearColor(1.f, 1.f, 1.f, 0.18f), FMath::Max(2.f, R * 0.18f), Seg);
	for (int32 i = 0; i < Seg; ++i)
	{
		const float F0 = (float)i / Seg, F1 = (float)(i + 1) / Seg;
		const bool bDone = F0 < Progress;
		const float Head = FMath::Fmod(F0 - Spin / (2.f * PI) + 10.f, 1.f); // 0..1 hinter dem Kopf
		const float Alpha = bDone ? 0.95f : FMath::Max(0.f, 1.f - Head * 3.f) * 0.9f;
		if (Alpha <= 0.02f) { continue; }
		const float A0 = -PI * 0.5f + F0 * 2.f * PI, A1 = -PI * 0.5f + F1 * 2.f * PI;
		DrawLine(C.X + FMath::Cos(A0) * R, C.Y + FMath::Sin(A0) * R, C.X + FMath::Cos(A1) * R, C.Y + FMath::Sin(A1) * R,
			bDone ? FLinearColor(1.f, 0.78f, 0.35f, Alpha) : FLinearColor(1.f, 1.f, 1.f, Alpha), FMath::Max(2.f, R * 0.2f));
	}
}


// ======================================================================
// Touch-Steuerung (iPhone): schwebender Joystick links, Umsehen rechts, runde Knoepfe unten rechts
// ======================================================================

bool AWCHUD::IsTouchUIEnabled() const
{
	const int32 V = CVarWCTouchUI.GetValueOnGameThread();
	return V < 0 ? bTouchMode : V > 0;
}

// ---------- Einstellungen ----------
float AWCHUD::Setting(const TCHAR* Key, float Def)
{
	float V = Def;
	if (GConfig) { GConfig->GetFloat(TEXT("WillowCity"), Key, V, GGameUserSettingsIni); }
	return V;
}

void AWCHUD::SetSetting(const TCHAR* Key, float V)
{
	if (!GConfig) { return; }
	GConfig->SetFloat(TEXT("WillowCity"), Key, V, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AWCHUD::ApplySettings()
{
	if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.OldCam"))) { C->Set(Setting(TEXT("OldCam2"), 0.f), ECVF_SetByConsole); }   // Enes 6.12.: Bild scharf, "Alte Kamera" nur noch als Option (neuer Schluessel, alter Wert 0,7 gilt nicht mehr)
	if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.Hell"))) { C->Set(Setting(TEXT("Hell"), 0.4f), ECVF_SetByConsole); }
	if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.Stil"))) { C->Set(FMath::RoundToInt(Setting(TEXT("Stil"), 1.f)), ECVF_SetByConsole); }
	if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("wc.Wetter"))) { C->Set(FMath::RoundToInt(Setting(TEXT("Wetter"), -1.f)), ECVF_SetByConsole); }
	if (AWCWetter* W = AWCWetter::Find(GetWorld())) { AWCWetter::SetGrafik(GetWorld(), AWCWetter::GetGrafik()); }   // sonst stellt der Wetter-Actor die Stufe beim Start selbst ein
}

// ---------- Touch-Anordnung: Standardplatz + eigene Verschiebung (Bruchteil der Bildhoehe) und Groesse ----------
FVector AWCHUD::LayoutOf(FName Id)
{
	if (const FVector* V = LayoutCache.Find(Id)) { return *V; }
	const FString K = Id.ToString();
	const FVector V(Setting(*(TEXT("T_") + K + TEXT("_X")), 0.f), Setting(*(TEXT("T_") + K + TEXT("_Y")), 0.f), Setting(*(TEXT("T_") + K + TEXT("_S")), 1.f));
	LayoutCache.Add(Id, V);
	return V;
}

void AWCHUD::SetLayout(FName Id, const FVector& V)
{
	LayoutCache.Add(Id, V);
	const FString K = Id.ToString();
	if (GConfig)
	{
		GConfig->SetFloat(TEXT("WillowCity"), *(TEXT("T_") + K + TEXT("_X")), V.X, GGameUserSettingsIni);
		GConfig->SetFloat(TEXT("WillowCity"), *(TEXT("T_") + K + TEXT("_Y")), V.Y, GGameUserSettingsIni);
		GConfig->SetFloat(TEXT("WillowCity"), *(TEXT("T_") + K + TEXT("_S")), V.Z, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void AWCHUD::LayoutTouch(float SX, float SY, float U, bool bCar)
{
	struct FDef { const TCHAR* Id; float X; float Y; float R; };
	// zu Fuss: 0 Schiessen, 1 Zielen, 2 Springen/Klettern, 3 Interagieren, 4 Nachladen, 5 Sprint, ...
	const FDef Foot[] = {
		{ TEXT("Fire"),     SX - 150.f * U, SY - 170.f * U, 84.f * U },
		{ TEXT("Aim"),      SX - 335.f * U, SY - 110.f * U, 52.f * U },
		{ TEXT("Jump"),     SX - 95.f * U,  SY - 340.f * U, 40.f * U },
		{ TEXT("Interact"), SX - 220.f * U, SY - 355.f * U, 38.f * U },
		{ TEXT("Reload"),   SX - 310.f * U, SY - 265.f * U, 44.f * U },
		{ TEXT("Sprint"),   SX - 345.f * U, SY - 385.f * U, 44.f * U },
		{ TEXT("Weapon"),   SX - 248.f * U, 56.f * U,       24.f * U },
		{ TEXT("Bag"),      SX - 120.f * U, 56.f * U,       24.f * U },
		{ TEXT("Melee"),    SX - 410.f * U, SY - 235.f * U, 36.f * U },
		{ TEXT("Bandage"),  SX - 184.f * U, 56.f * U,       24.f * U },
		{ TEXT("Menu"),     SX - 56.f * U,  56.f * U,       24.f * U },
	};
	// im Auto: Gas, Bremse (im Stand rueckwaerts), Handbremse, Licht, Nebel, Sirene, Aussteigen, Menue
	const FDef Drive[] = {
		{ TEXT("CarGas"),   SX - 175.f * U, SY - 215.f * U, 100.f * U },
		{ TEXT("CarBrake"), SX - 395.f * U, SY - 150.f * U, 78.f * U },
		{ TEXT("CarHand"),  SX - 345.f * U, SY - 365.f * U, 58.f * U },
		{ TEXT("CarExit"),  SX - 120.f * U, 150.f * U,      52.f * U },
		{ TEXT("CarLight"), SX - 245.f * U, 150.f * U,      48.f * U },
		{ TEXT("CarFog"),   SX - 365.f * U, 150.f * U,      48.f * U },
		{ TEXT("CarSiren"), SX - 485.f * U, 150.f * U,      48.f * U },
		{ TEXT("Menu"),     SX - 600.f * U, 150.f * U,      42.f * U },
		{ TEXT("CarBlinkL"), SX - 950.f * U, 150.f * U,     44.f * U },
		{ TEXT("CarWarn"),  SX - 835.f * U, 150.f * U,      44.f * U },
		{ TEXT("CarBlinkR"), SX - 720.f * U, 150.f * U,     44.f * U },
	};
	const FDef* D = bCar ? Drive : Foot; const int32 N = bCar ? UE_ARRAY_COUNT(Drive) : UE_ARRAY_COUNT(Foot);
	auto Safe = [&](float X) { return X < SX * 0.5f ? X + SafeX : X - SafeX; };   // weg von Dynamic Island und runden Ecken
	if (bCar != bCarLayout || Buttons.Num() != N) { ReleaseAllTouch(); Buttons.SetNum(N); bCarLayout = bCar; }
	for (int32 i = 0; i < N; ++i)
	{
		const FName Id = D[i].Id; const FVector L = LayoutOf(bCar && Id == TEXT("Menu") ? FName(TEXT("CarMenu")) : Id);
		Buttons[i].Id = Id;
		Buttons[i].Center = FVector2D(FMath::Clamp(Safe(D[i].X) + L.X * SY, 0.f, SX), FMath::Clamp(D[i].Y + L.Y * SY, 0.f, SY));
		Buttons[i].Radius = D[i].R * FMath::Clamp(L.Z, 0.5f, 2.f);
	}
	const FVector SL = LayoutOf(bCar ? TEXT("CarStick") : TEXT("Stick"));
	StickRadius = 115.f * U * FMath::Clamp(SL.Z, 0.5f, 2.f);
	StickRest = FVector2D(FMath::Clamp(250.f * U + SafeX + SL.X * SY, 0.f, SX), FMath::Clamp(SY - 230.f * U + SL.Y * SY, 0.f, SY));
}

void AWCHUD::PressButton(AWillow_CityCharacter* Hero, int32 Index, bool bDown)
{
	if (!Buttons.IsValidIndex(Index)) { return; }
	FTouchButton& B = Buttons[Index];
	B.bPressed = bDown;
	const FName Id = B.Id;
	if (Id == TEXT("Menu")) { if (bDown) { ReleaseAllTouch(); SetPauseMenu(true); } return; }
	if (AWCCar* Car = Cast<AWCCar>(GetOwningPawn()))
	{
		if (!bDown) { return; }
		if (Id == TEXT("CarExit")) { ReleaseAllTouch(); Car->RequestExit(); }
		else if (Id == TEXT("CarLight")) { Car->CycleLights(); }
		else if (Id == TEXT("CarFog")) { Car->ToggleFog(); }
		else if (Id == TEXT("CarSiren")) { Car->ToggleSiren(); }
		else if (Id == TEXT("CarBlinkL")) { Car->BlinkLeft(); }
		else if (Id == TEXT("CarBlinkR")) { Car->BlinkRight(); }
		else if (Id == TEXT("CarWarn")) { Car->ToggleHazard(); }
		return;
	}
	if (!Hero) { return; }
	if (Id == TEXT("Fire"))          { bDown ? Hero->FirePressed() : Hero->FireReleased(); }
	else if (Id == TEXT("Weapon"))   { if (bDown) { Hero->NextWeapon(); } }
	else if (Id == TEXT("Bag"))      { if (bDown) { ToggleInventory(); } }
	else if (Id == TEXT("Melee"))    { if (bDown) { Hero->MeleePressed(); } }
	else if (Id == TEXT("Bandage"))  { Hero->SetBandaging(bDown); }
	else if (Id == TEXT("Aim"))      { if (bDown) { Hero->IsAiming() ? Hero->AimReleased() : Hero->AimPressed(); } }
	else if (Id == TEXT("Jump"))     { bDown ? Hero->DoJumpStart() : Hero->DoJumpEnd(); }
	else if (Id == TEXT("Interact")) { bDown ? Hero->InteractPressed() : Hero->InteractReleased(); }
	else if (Id == TEXT("Reload"))   { if (bDown) { Hero->ReloadPressed(); } }
	else if (Id == TEXT("Sprint"))   { if (bDown) { Hero->SetSprint(!Hero->WantsSprint()); } }
}

void AWCHUD::UpdateTouch(AWillow_CityCharacter* Hero, float SX, float SY, float U, float Dt)
{
	APlayerController* PC = PlayerOwner;
	AWCCar* Car = Cast<AWCCar>(GetOwningPawn());
	if (!PC || (!Hero && !Car))
	{
		return;
	}
	bStickActive = false;
	StickVector = FVector2D::ZeroVector;
	const bool bFixed = Setting(TEXT("StickFixed"), 1.f) > 0.5f;
	const float Sens = Setting(TEXT("LookSens"), 1.5f), InvY = Setting(TEXT("InvertY"), 0.f) > 0.5f ? -1.f : 1.f;

	for (int32 f = 0; f < MaxFingers; ++f)
	{
		float X = 0.f, Y = 0.f;
		bool bPressed = false;
#if PLATFORM_IOS || PLATFORM_ANDROID
		PC->GetInputTouchState((ETouchIndex::Type)f, X, Y, bPressed);
#else
		if (f == 0 && CVarWCTouchUI.GetValueOnGameThread() > 0)
		{
			PC->SetShowMouseCursor(true);
			PC->GetMousePosition(X, Y);
			bPressed = PC->IsInputKeyDown(EKeys::LeftMouseButton);
		}
#endif
		FFinger& F = Fingers[f];
		const FVector2D P(X, Y);
		if (bPressed && !F.bDown)
		{
			// Neuer Finger: Minimap? Knopf? Laufstick? Sonst Umsehen
			F.bDown = true;
			F.Start = F.Pos = F.Last = P;
			F.Role = ETouchRole::None;
			F.Button = -1;
			if (MiniR > 0.f && FVector2D::Distance(P, MiniC) < MiniR) { ToggleFullMap(); return; }
			for (int32 i = 0; i < Buttons.Num(); ++i)
			{
				if (Buttons[i].Id == TEXT("CarSiren") && !(Car && Car->IsPolice())) { continue; }
				if (FVector2D::Distance(P, Buttons[i].Center) <= Buttons[i].Radius * 1.15f)
				{
					F.Role = ETouchRole::Button;
					F.Button = i;
					PressButton(Hero, i, true);
					break;
				}
			}
			if (F.Role == ETouchRole::None)
			{
				bool bStickTaken = false;
				for (int32 o = 0; o < MaxFingers; ++o) { if (o != f && Fingers[o].bDown && Fingers[o].Role == ETouchRole::Stick) { bStickTaken = true; } }
				const bool bOnStick = bFixed ? FVector2D::Distance(P, StickRest) < StickRadius * 1.5f : (P.X < SX * 0.4f && P.Y > SY * 0.3f);
				if (bOnStick && !bStickTaken)
				{
					F.Role = ETouchRole::Stick;
					StickCenter = bFixed ? StickRest : P;   // fest: bleibt an seinem Platz; schwebend: dort, wo der Daumen hinkommt (wandert nicht mit)
					if (bRunLock) { bRunLock = false; RunHold = 0.f; }   // Antippen loest die Laufsperre
				}
				else
				{
					F.Role = ETouchRole::Look;
				}
			}
		}
		else if (!bPressed && F.bDown)
		{
			if (F.Role == ETouchRole::Button)
			{
				PressButton(Hero, F.Button, false);
			}
			if (F.Role == ETouchRole::Stick) { RunHold = 0.f; }
			F = FFinger();
			continue;
		}
		if (!F.bDown)
		{
			continue;
		}
		F.Last = F.Pos;
		F.Pos = P;

		if (F.Role == ETouchRole::Stick)
		{
			FVector2D D = (P - StickCenter) / FMath::Max(StickRadius, 1.f);
			if (D.Size() > 1.f) { D = D.GetSafeNormal(); }   // Stick bleibt stehen, der Ausschlag ist begrenzt
			const float Dead = 0.12f;
			const float Len = D.Size();
			StickVector = Len < Dead ? FVector2D::ZeroVector : D * ((Len - Dead) / (1.f - Dead) / FMath::Max(Len, 0.001f));
			bStickActive = true;
			if (Hero)
			{
				// Laufsperre: Stick ganz nach oben schieben und kurz halten
				if (D.Y < -0.9f && FMath::Abs(D.X) < 0.35f) { RunHold += Dt; if (RunHold > 0.9f && !bRunLock) { bRunLock = true; } } else { RunHold = 0.f; }
				Hero->DoMove(StickVector.X, -StickVector.Y);
			}
		}
		else if (F.Role == ETouchRole::Look)
		{
			const FVector2D Delta = (F.Pos - F.Last) / FMath::Max(U, 0.1f);
			if (Hero)
			{
				const float S = (Hero->IsAiming() ? 0.05f : 0.09f) * Sens;
				Hero->DoLook(Delta.X * S, Delta.Y * S * InvY);
			}
			else if (Car) { Car->AddLook(Delta.X * 0.14f * Sens, -Delta.Y * 0.1f * Sens * InvY); }
		}
	}
	if (Hero && bRunLock && !bStickActive) { Hero->DoMove(0.f, 1.f); StickVector = FVector2D(0.f, -1.f); }
	if (!Hero) { bRunLock = false; }
	if (Car)
	{
		bool bGas = false, bBrake = false, bHand = false;
		for (const FTouchButton& B : Buttons) { if (B.bPressed) { bGas |= B.Id == TEXT("CarGas"); bBrake |= B.Id == TEXT("CarBrake"); bHand |= B.Id == TEXT("CarHand"); } }
		Car->TouchInput = FVector2D(StickVector.X, bGas ? -1.f : (bBrake ? 1.f : 0.f));
		Car->bTouchHand = bHand;
	}

	for (FTouchButton& B : Buttons)
	{
		B.Anim = FMath::FInterpTo(B.Anim, B.bPressed ? 1.f : 0.f, Dt, 22.f);
	}
}

void AWCHUD::DrawDisc(const FVector2D& C, float R, const FLinearColor& Color, int32 Segments)
{
	if (!Canvas || R <= 0.f)
	{
		return;
	}
	TArray<FCanvasUVTri> Tris;
	Tris.Reserve(Segments);
	for (int32 i = 0; i < Segments; ++i)
	{
		const float A0 = 2.f * PI * i / Segments, A1 = 2.f * PI * (i + 1) / Segments;
		FCanvasUVTri T;
		T.V0_Pos = C; T.V1_Pos = C + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R; T.V2_Pos = C + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R;
		T.V0_Color = T.V1_Color = T.V2_Color = Color;
		Tris.Add(T);
	}
	FCanvasTriangleItem Item(Tris, GWhiteTexture);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AWCHUD::DrawRing(const FVector2D& C, float R, const FLinearColor& Color, float Thickness, int32 Segments)
{
	for (int32 i = 0; i < Segments; ++i)
	{
		const float A0 = 2.f * PI * i / Segments, A1 = 2.f * PI * (i + 1) / Segments;
		const FVector2D P0 = C + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R;
		const FVector2D P1 = C + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R;
		DrawLine(P0.X, P0.Y, P1.X, P1.Y, Color, Thickness);
	}
}

void AWCHUD::DrawIcon(FName Id, const FVector2D& C, float S, const FLinearColor& Col, AWillow_CityCharacter* Hero)
{
	// Einfache weisse Symbole aus Linien und Rechtecken (S = halbe Symbolgroesse)
	const float T = FMath::Max(2.f, S * 0.12f);
	auto Rect = [&](float X, float Y, float W, float H) { DrawRect(Col, C.X + X * S, C.Y + Y * S, W * S, H * S); };
	auto Line = [&](float X0, float Y0, float X1, float Y1) { DrawLine(C.X + X0 * S, C.Y + Y0 * S, C.X + X1 * S, C.Y + Y1 * S, Col, T); };
	if (Id == TEXT("Fire"))
	{
		// Pistole seitlich: Schlitten, Lauf, schraeger Griff, Abzugsbuegel
		Rect(-0.75f, -0.42f, 1.45f, 0.32f);
		Rect(-0.75f, -0.12f, 1.25f, 0.14f);
		Line(-0.55f, 0.0f, -0.72f, 0.62f);
		Line(-0.3f, 0.0f, -0.47f, 0.62f);
		Line(-0.72f, 0.62f, -0.47f, 0.62f);
		Line(-0.22f, 0.02f, -0.22f, 0.24f);
		Line(-0.22f, 0.24f, 0.05f, 0.24f);
		Line(0.05f, 0.24f, 0.08f, 0.02f);
	}
	else if (Id == TEXT("Aim"))
	{
		DrawRing(C, S * 0.55f, Col, T, 24);
		Line(-0.85f, 0.f, -0.3f, 0.f); Line(0.3f, 0.f, 0.85f, 0.f);
		Line(0.f, -0.85f, 0.f, -0.3f); Line(0.f, 0.3f, 0.f, 0.85f);
		Rect(-0.06f, -0.06f, 0.12f, 0.12f);
	}
	else if (Id == TEXT("Jump"))
	{
		const bool bClimb = Hero && Hero->CanClimbNow();
		Line(0.f, -0.7f, 0.f, 0.55f);
		Line(0.f, -0.7f, -0.45f, -0.25f);
		Line(0.f, -0.7f, 0.45f, -0.25f);
		if (bClimb)
		{
			Rect(-0.6f, 0.55f, 1.2f, 0.12f); // Kante zum Hochziehen
		}
	}
	else if (Id == TEXT("Interact"))
	{
		// Hand: Handflaeche, vier Finger, Daumen
		Rect(-0.42f, -0.05f, 0.84f, 0.65f);
		for (int32 i = 0; i < 4; ++i)
		{
			const float FX = -0.42f + i * 0.22f;
			Rect(FX, -0.62f + (i == 0 || i == 3 ? 0.12f : 0.f), 0.17f, 0.6f);
		}
		Line(0.42f, 0.25f, 0.7f, -0.12f);
	}
	else if (Id == TEXT("Reload"))
	{
		// Kreispfeil (dreht sich beim Nachladen)
		const float Rot = (Hero && Hero->IsReloading() && GetWorld()) ? -GetWorld()->GetRealTimeSeconds() * 2.f * PI * 1.4f : 0.f;
		const int32 Seg = 14;
		for (int32 i = 0; i < Seg; ++i)
		{
			const float A0 = Rot - PI * 0.15f + 1.6f * PI * i / Seg, A1 = Rot - PI * 0.15f + 1.6f * PI * (i + 1) / Seg;
			Line(FMath::Cos(A0) * 0.55f, FMath::Sin(A0) * 0.55f, FMath::Cos(A1) * 0.55f, FMath::Sin(A1) * 0.55f);
		}
		const float AE = Rot - PI * 0.15f;
		const FVector2D E(FMath::Cos(AE) * 0.55f, FMath::Sin(AE) * 0.55f);
		Line(E.X, E.Y, E.X - 0.32f, E.Y - 0.05f);
		Line(E.X, E.Y, E.X + 0.02f, E.Y + 0.32f);
	}
	else if (Id == TEXT("Bag"))
	{
		// Rucksack: Koerper, Klappe, Henkel, Vordertasche
		Line(-0.5f, -0.2f, -0.5f, 0.65f); Line(0.5f, -0.2f, 0.5f, 0.65f); Line(-0.5f, 0.65f, 0.5f, 0.65f);
		Line(-0.5f, -0.2f, -0.34f, -0.6f); Line(-0.34f, -0.6f, 0.34f, -0.6f); Line(0.34f, -0.6f, 0.5f, -0.2f);
		Line(-0.15f, -0.6f, -0.15f, -0.82f); Line(-0.15f, -0.82f, 0.15f, -0.82f); Line(0.15f, -0.82f, 0.15f, -0.6f);
		Line(-0.3f, 0.18f, 0.3f, 0.18f); Line(-0.3f, 0.18f, -0.3f, 0.5f); Line(0.3f, 0.18f, 0.3f, 0.5f); Line(-0.3f, 0.5f, 0.3f, 0.5f);
	}
	else if (Id == TEXT("Melee"))
	{
		// Faust
		for (int32 i = 0; i < 4; ++i) { Rect(-0.52f + i * 0.26f, -0.42f, 0.22f, 0.5f); }
		Rect(-0.52f, 0.12f, 1.0f, 0.36f); Line(-0.52f, 0.08f, 0.1f, 0.2f);
	}
	else if (Id == TEXT("Bandage"))
	{
		Rect(-0.16f, -0.55f, 0.32f, 1.1f); Rect(-0.55f, -0.16f, 1.1f, 0.32f);
	}
	else if (Id == TEXT("Weapon"))
	{
		// Waffe wechseln: zwei Pfeile im Kreis
		Line(-0.6f, -0.25f, 0.5f, -0.25f); Line(0.5f, -0.25f, 0.25f, -0.5f);
		Line(0.6f, 0.25f, -0.5f, 0.25f);   Line(-0.5f, 0.25f, -0.25f, 0.5f);
	}
	else if (Id == TEXT("Menu"))
	{
		for (int32 k = 0; k < 3; ++k) { Rect(-0.55f, -0.45f + k * 0.38f, 1.1f, 0.16f); }
	}
	else if (Id == TEXT("CarLight") || Id == TEXT("CarFog"))
	{
		// Scheinwerfer: Lampe links, Strahlen nach rechts (Nebel: Strahlen nach unten geneigt und kurz)
		Rect(-0.7f, -0.4f, 0.42f, 0.8f); DrawRing(C + FVector2D(-0.28f * S, 0.f), S * 0.4f, Col, T, 16);
		for (int32 k = 0; k < 3; ++k) { const float Yb = -0.38f + k * 0.38f; if (Id == TEXT("CarFog")) { Line(0.2f, Yb, 0.6f, Yb + 0.22f); } else { Line(0.2f, Yb, 0.8f, Yb); } }
	}
	else if (Id == TEXT("CarBlinkL") || Id == TEXT("CarBlinkR"))
	{
		// Blinker: Pfeil nach links bzw. rechts
		const float Sg = Id == TEXT("CarBlinkL") ? -1.f : 1.f;
		Line(-0.55f * Sg, 0.f, 0.6f * Sg, 0.f); Line(0.6f * Sg, 0.f, 0.15f * Sg, -0.45f); Line(0.6f * Sg, 0.f, 0.15f * Sg, 0.45f);
	}
	else if (Id == TEXT("CarWarn"))
	{
		// Warnblinker: Dreieck im Dreieck
		Line(0.f, -0.65f, 0.65f, 0.5f); Line(0.65f, 0.5f, -0.65f, 0.5f); Line(-0.65f, 0.5f, 0.f, -0.65f);
		Line(0.f, -0.2f, 0.28f, 0.28f); Line(0.28f, 0.28f, -0.28f, 0.28f); Line(-0.28f, 0.28f, 0.f, -0.2f);
	}
	else if (Id == TEXT("CarSiren"))
	{
		Rect(-0.6f, 0.3f, 1.2f, 0.22f); Rect(-0.38f, -0.25f, 0.76f, 0.55f);
		Line(-0.75f, -0.6f, -0.55f, -0.4f); Line(0.75f, -0.6f, 0.55f, -0.4f); Line(0.f, -0.8f, 0.f, -0.5f);
	}
	else if (Id == TEXT("Sprint"))
	{
		Line(-0.55f, -0.45f, -0.1f, 0.f); Line(-0.1f, 0.f, -0.55f, 0.45f);
		Line(0.05f, -0.45f, 0.5f, 0.f);   Line(0.5f, 0.f, 0.05f, 0.45f);
	}
}

void AWCHUD::DrawButtonLabel(const FString& Text, const FVector2D& C, float R, const FLinearColor& Col)
{
	float Size = R * 0.42f; const FVector2D Sz = TxtSize(Text, 0, Size);
	if (Sz.X > R * 1.6f) { Size *= R * 1.6f / Sz.X; }
	Txt(Text, C.X, C.Y, 0, Size, Col, true, false);
}

void AWCHUD::DrawTouch(AWillow_CityCharacter* Hero, float SX, float SY, float U, float Dt)
{
	AWCCar* Car = Cast<AWCCar>(GetOwningPawn());
	// Neuer Stil: graue, halbtransparente Flaechen, weisse Symbole, aktiv = hell gefuellt
	const FLinearColor Fill(0.11f, 0.12f, 0.13f, 0.5f);
	const FLinearColor Outline(1.f, 1.f, 1.f, 0.12f);
	const FLinearColor Icon(0.95f, 0.96f, 0.97f, 0.92f);
	const FLinearColor Accent(1.f, 1.f, 1.f, 1.f);
	const FLinearColor Dark(0.10f, 0.11f, 0.12f, 0.95f);

	// Laufstick (im Auto: Lenkung links/rechts). Fest: immer am selben Platz
	const FVector2D SC = bStickActive ? StickCenter : StickRest;
	const float StickA = bStickActive || bRunLock ? 1.f : 0.45f;
	DrawDisc(SC, StickRadius, FLinearColor(Fill.R, Fill.G, Fill.B, Fill.A * StickA));
	DrawRing(SC, StickRadius, FLinearColor(Outline.R, Outline.G, Outline.B, Outline.A * StickA), FMath::Max(1.5f, 2.f * U));
	if (Car) { DrawLine(SC.X - StickRadius * 0.8f, SC.Y, SC.X + StickRadius * 0.8f, SC.Y, FLinearColor(1, 1, 1, 0.2f), 2.f); }
	else { DrawRing(SC, StickRadius * 0.55f, FLinearColor(Outline.R, Outline.G, Outline.B, 0.15f * StickA), 1.f, 32); }
	const FVector2D Thumb = SC + FVector2D(StickVector.X, Car ? 0.f : StickVector.Y) * StickRadius * 0.72f;
	DrawDisc(Thumb, StickRadius * 0.4f, FLinearColor(0.90f, 0.92f, 0.94f, 0.35f * StickA + 0.12f));
	if (bRunLock || RunHold > 0.f)
	{
		// Schloss ueber dem Stick: Laufsperre (Fortschritt beim Halten)
		const FVector2D L = SC + FVector2D(0.f, -StickRadius * 1.32f); const float S = StickRadius * 0.2f;
		const FLinearColor LC = bRunLock ? Accent : FLinearColor(1, 1, 1, 0.3f + 0.6f * FMath::Clamp(RunHold / 0.9f, 0.f, 1.f));
		DrawRect(LC, L.X - S, L.Y - S * 0.2f, S * 2.f, S * 1.5f);
		DrawRing(FVector2D(L.X, L.Y - S * 0.35f), S * 0.62f, LC, FMath::Max(1.5f, 2.5f * U), 16);
	}

	for (int32 i = 0; i < Buttons.Num(); ++i)
	{
		const FTouchButton& B = Buttons[i];
		if (B.Id == TEXT("CarSiren") && !(Car && Car->IsPolice())) { continue; }
		const float Scale = 1.f - 0.08f * B.Anim; // gedrueckt: etwas kleiner und heller
		const float R = B.Radius * Scale;
		bool bActive = false;
		bool bDim = false;
		if (Hero && !Car)
		{
			if (B.Id == TEXT("Interact")) { bActive = Hero->CanInteract(); bDim = !bActive; }
			if (B.Id == TEXT("Aim"))      { bActive = Hero->IsAiming(); }
			if (B.Id == TEXT("Sprint"))   { bActive = Hero->WantsSprint(); }
			if (B.Id == TEXT("Jump"))     { bActive = Hero->CanClimbNow(); }
			if (B.Id == TEXT("Reload"))   { bActive = Hero->IsReloading(); bDim = Hero->GetAmmo() >= Hero->GetMagSize() && !Hero->IsReloading(); }
			if (B.Id == TEXT("Bandage"))  { bActive = Hero->GetBleed() > 0; bDim = Hero->CountItem(TEXT("Bandage")) <= 0; }
			if (B.Id == TEXT("Fire"))     { bDim = Hero->GetAmmo() <= 0 && !Hero->IsReloading(); }
		}
		if (Car)
		{
			if (B.Id == TEXT("CarLight")) { bActive = (Car->Lamps & 3) != 0; }
			if (B.Id == TEXT("CarFog"))   { bActive = (Car->Lamps & 4) != 0; }
			if (B.Id == TEXT("CarSiren")) { bActive = (Car->Lamps & 8) != 0; }
			if (B.Id == TEXT("CarBlinkL")) { bActive = (Car->NetLicht & 32) != 0 && UWCAutoLicht::BlinkPhase(GetWorld()); }
			if (B.Id == TEXT("CarBlinkR")) { bActive = (Car->NetLicht & 64) != 0 && UWCAutoLicht::BlinkPhase(GetWorld()); }
			if (B.Id == TEXT("CarWarn"))  { bActive = (Car->Lamps & 64) != 0; }
		}
		const float DimA = bDim ? 0.45f : 1.f;
		const bool bBig = B.Id == TEXT("Fire") || B.Id == TEXT("CarGas");
		FLinearColor F = bBig ? FLinearColor(0.90f, 0.92f, 0.94f, 0.50f) : Fill;
		F.A = (F.A + 0.25f * B.Anim) * DimA;
		if (bActive || (bBig && B.Anim > 0.3f)) { F = FLinearColor(0.92f, 0.93f, 0.95f, 0.85f * DimA); }
		if (bBig) { DrawDisc(B.Center, R, F); DrawRing(B.Center, R, FLinearColor(1.f, 1.f, 1.f, 0.55f * DimA), FMath::Max(1.5f, 2.f * U)); }
		else { RoundRect(B.Center.X - R, B.Center.Y - R, 2.f * R, 2.f * R, R * 0.32f, F); }
		FLinearColor IC = (bActive || bBig) ? Dark : Icon;   // helle Flaeche: dunkles Symbol
		IC.A *= DimA;
		if (B.Id == TEXT("CarGas")) { DrawButtonLabel(TEXT("GAS"), B.Center, R, IC); }
		else if (B.Id == TEXT("CarBrake")) { DrawButtonLabel(TEXT("BREMSE"), B.Center, R, IC); }
		else if (B.Id == TEXT("CarHand")) { DrawButtonLabel(TEXT("HAND"), B.Center, R, IC); }
		else if (B.Id == TEXT("CarExit")) { DrawButtonLabel(TEXT("RAUS"), B.Center, R, IC); }
		else if (B.Id == TEXT("CarLight")) { DrawIcon(B.Id, B.Center, R * 0.48f, IC, Hero); if (Car && (Car->Lamps & 3) == 2) { DrawButtonLabel(TEXT("FERN"), B.Center + FVector2D(0.f, R * 1.35f), R * 0.7f, Accent); } }
		else if (B.Id == TEXT("Fire")) { DrawIcon(B.Id, B.Center + FVector2D(0.f, -R * 0.12f), R * 0.40f, IC, Hero); DrawButtonLabel(TEXT("Schießen"), B.Center + FVector2D(0.f, R * 0.58f), R * 0.8f, IC); }
		else { DrawIcon(B.Id, B.Center, R * 0.48f, IC, Hero); }
	}
}

void AWCHUD::DrawTouchEdit(float SX, float SY, float U)
{
	// Bearbeiten: Knopf antippen und ziehen = verschieben; ausgewaehlten Knopf mit - / + kleiner/groesser
	APlayerController* PC = PlayerOwner; if (!PC) { return; }
	LayoutTouch(SX, SY, U, bEditCar);
	DrawRect(FLinearColor(0.07f, 0.08f, 0.09f, 0.55f), 0, 0, SX, SY);
	float X = 0.f, Y = 0.f; bool bDown = false;
#if PLATFORM_IOS || PLATFORM_ANDROID
	PC->GetInputTouchState(ETouchIndex::Touch1, X, Y, bDown);
#else
	PC->GetMousePosition(X, Y); bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
#endif
	const FVector2D P(X, Y);
	// Leiste oben
	const float BW = 230.f * U, BH = 70.f * U, Gap = 14.f * U; float BX = (SX - 5.f * BW - 4.f * Gap) * 0.5f; const float BY = 26.f * U;
	const bool bTap = bDown && EditFinger < 0;
	int32 Hit = -1;
	const FString Labels[] = { TEXT("Kleiner"), TEXT("Größer"), bEditCar ? TEXT("Zu Fuß zeigen") : TEXT("Auto zeigen"), TEXT("Zurücksetzen"), TEXT("Fertig") };
	for (int32 k = 0; k < 5; ++k) { if (MenuButton(Labels[k], BX, BY, BW, BH, X, Y, bTap, U)) { Hit = k; } BX += BW + Gap; }
	// Teile: Knoepfe und Stick
	struct FPart { FName Id; FVector2D C; float R; };
	TArray<FPart> Parts;
	for (const FTouchButton& B : Buttons) { Parts.Add({ bEditCar && B.Id == TEXT("Menu") ? FName(TEXT("CarMenu")) : B.Id, B.Center, B.Radius }); }
	Parts.Add({ bEditCar ? FName(TEXT("CarStick")) : FName(TEXT("Stick")), StickRest, StickRadius });
	if (bTap && Hit < 0)
	{
		EditSel = -1;
		for (int32 i = 0; i < Parts.Num(); ++i) { if (FVector2D::Distance(P, Parts[i].C) <= Parts[i].R * 1.1f) { EditSel = i; } }
		EditFinger = 0; EditLast = P;
	}
	else if (bTap) { EditFinger = 0; }
	if (bDown && EditFinger == 0 && Hit < 0 && Parts.IsValidIndex(EditSel) && EditLast != P)
	{
		FVector L = LayoutOf(Parts[EditSel].Id); L.X += (P.X - EditLast.X) / SY; L.Y += (P.Y - EditLast.Y) / SY; LayoutCache.Add(Parts[EditSel].Id, L);
	}
	if (bDown) { EditLast = P; }
	if (!bDown && EditFinger == 0) { EditFinger = -1; if (Parts.IsValidIndex(EditSel)) { SetLayout(Parts[EditSel].Id, LayoutOf(Parts[EditSel].Id)); } }
	if (Hit == 0 || Hit == 1) { if (Parts.IsValidIndex(EditSel)) { FVector L = LayoutOf(Parts[EditSel].Id); L.Z = FMath::Clamp(L.Z + (Hit == 0 ? -0.1f : 0.1f), 0.5f, 2.f); SetLayout(Parts[EditSel].Id, L); } }
	else if (Hit == 2) { bEditCar = !bEditCar; EditSel = -1; }
	else if (Hit == 3) { for (const FPart& Pt : Parts) { SetLayout(Pt.Id, FVector(0.f, 0.f, 1.f)); } EditSel = -1; }
	else if (Hit == 4) { bTouchEdit = false; EditSel = -1; SetMenu(2); return; }
	// zeichnen
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		const bool bSel = i == EditSel;
		DrawDisc(Parts[i].C, Parts[i].R, bSel ? FLinearColor(0.92f, 0.93f, 0.95f, 0.55f) : FLinearColor(0.11f, 0.12f, 0.13f, 0.6f));
		DrawRing(Parts[i].C, Parts[i].R, bSel ? FLinearColor(1.f, 1.f, 1.f, 1.f) : FLinearColor(1.f, 1.f, 1.f, 0.4f), FMath::Max(2.f, 3.f * U));
		const FName Id = Parts[i].Id;
		if (Id == TEXT("Stick") || Id == TEXT("CarStick")) { DrawButtonLabel(bEditCar ? TEXT("LENKEN") : TEXT("LAUFEN"), Parts[i].C, Parts[i].R * 0.8f, FLinearColor::White); }
		else if (Id == TEXT("CarGas")) { DrawButtonLabel(TEXT("GAS"), Parts[i].C, Parts[i].R, FLinearColor::White); }
		else if (Id == TEXT("CarBrake")) { DrawButtonLabel(TEXT("BREMSE"), Parts[i].C, Parts[i].R, FLinearColor::White); }
		else if (Id == TEXT("CarHand")) { DrawButtonLabel(TEXT("HAND"), Parts[i].C, Parts[i].R, FLinearColor::White); }
		else if (Id == TEXT("CarExit")) { DrawButtonLabel(TEXT("RAUS"), Parts[i].C, Parts[i].R, FLinearColor::White); }
		else { DrawIcon(Id == TEXT("CarMenu") ? FName(TEXT("Menu")) : Id, Parts[i].C, Parts[i].R * 0.48f, FLinearColor::White, nullptr); }
	}
	DrawCenteredText(TEXT("Knopf antippen und ziehen zum Verschieben. Ausgewählten Knopf mit Kleiner/Größer anpassen."), SY - 60.f * U, FLinearColor(1, 1, 1, 0.8f), FMath::Max(0.7f, U * 1.1f));
}

// ======================================================================
// Grosse Karte: Minimap antippen oder Taste M. Ziehen = verschieben, zwei Finger / Mausrad = zoomen
// ======================================================================

struct FWCMapOrt { const TCHAR* Icon; const TCHAR* Name; float X, Y; };
static const FWCMapOrt GMapOrte[] = {
	{ TEXT("P_Wcpd"), TEXT("W.C.P.D."), -37, -24 }, { TEXT("P_Rathaus"), TEXT("Rathaus"), -28, 22 }, { TEXT("P_Krankenhaus"), TEXT("Krankenhaus"), 28, 22 }, { TEXT("P_Feuerwehr"), TEXT("Feuerwehr"), -16, -28 },
	{ TEXT("P_Schule"), TEXT("Schule"), 28, 65 }, { TEXT("P_Bank"), TEXT("Bank"), 74, 24 }, { TEXT("P_Tankstelle"), TEXT("Tankstelle"), 74, -24 }, { TEXT("P_Markt"), TEXT("Markt"), -28, 65 },
	{ TEXT("P_Cafe"), TEXT("Café"), 41, -18 }, { TEXT("P_Park"), TEXT("Park"), 20, -24 }, { TEXT("P_Wohnung"), TEXT("Wohnblock West"), -74, 24 }, { TEXT("P_Wohnung"), TEXT("Wohnblock Süd"), 28, -65 },
	{ TEXT("P_Arena"), TEXT("Kampfhalle"), 630, -28 }, { nullptr, TEXT("Downtown"), 0, 300 }, { TEXT("P_Rathaus"), TEXT("Stadtverwaltung"), -215, -175 }, { nullptr, TEXT("Parkhaus"), -215, -250 }, { TEXT("P_Park"), TEXT("Stadtpark"), 232, 478 }, { TEXT("P_Autohaus"), TEXT("Willow Motors"), -114, -25 },
	{ TEXT("P_Tankstelle"), TEXT("Desert Fuel"), -60, -608 }, { TEXT("P_Wohnung"), TEXT("Sandy Motel"), -38, -1541 }, { nullptr, TEXT("Autokino"), 96, -2479 }, { nullptr, TEXT("Geisterstadt"), -566, -2920 },
	{ nullptr, TEXT("Mine"), 608, -3323 }, { nullptr, TEXT("Schrottplatz"), 89, -3760 }, { TEXT("P_Cafe"), TEXT("Rosie's Diner"), 276, -4186 },
	{ TEXT("P_Tankstelle"), TEXT("Pine Gas"), -629, 24 }, { TEXT("P_Markt"), TEXT("Markt West"), -1616, -112 }, { TEXT("P_Wohnung"), TEXT("Hütte"), -1459, 438 }, { nullptr, TEXT("See"), -2291, 905 },
	{ nullptr, TEXT("Zeltplatz"), -2033, 847 }, { TEXT("P_Park"), TEXT("Ranger-Turm"), -1789, 1365 }, { nullptr, TEXT("Sägewerk"), -3116, 267 }, { nullptr, TEXT("Wohnwagen"), -3924, -212 }, { nullptr, TEXT("Funkmast"), -2616, -368 },
	{ TEXT("P_Cafe"), TEXT("Snow Inn"), 88, 726 }, { nullptr, TEXT("Berghütte"), -317, 2127 }, { nullptr, TEXT("Seilbahn"), 262, 3019 }, { TEXT("P_Wohnung"), TEXT("Skihütte"), 73, 3889 },
	{ TEXT("P_Tankstelle"), TEXT("Farm Gas"), 1127, 6 }, { nullptr, TEXT("Hof"), 2341, 509 }, { TEXT("P_Markt"), TEXT("Maple Village"), 2984, 88 }, { nullptr, TEXT("Kirche"), 3111, 269 }, { nullptr, TEXT("Hof"), 3656, -516 },
	{ TEXT("P_Cafe"), TEXT("Truck Stop"), 4258, -248 }, { nullptr, TEXT("Kraftwerk"), 1902, 1499 }, { nullptr, TEXT("Umspannwerk"), 430, 250 },
};

// Greyford: Orte auf der grossen Karte (Greyford-Meter)
static const FWCMapOrt GMapOrteG[] = {
	{ TEXT("P_Wcpd"), TEXT("W.C.P.D."), -380, 252 }, { TEXT("P_Cafe"), TEXT("Café"), -335, 261 }, { TEXT("P_Markt"), TEXT("Willow Mart"), -450, 268 }, { TEXT("P_Autohaus"), TEXT("Willow Motors"), -530, 255 },
	{ TEXT("P_Arena"), TEXT("Box-Arena"), 3480, -138 }, { TEXT("P_Krankenhaus"), TEXT("Krankenhaus"), -823, 136 }, { TEXT("P_Schule"), TEXT("Schule"), -627, 508 }, { TEXT("P_Rathaus"), TEXT("Rathaus"), -100, 165 },
	{ TEXT("P_Feuerwehr"), TEXT("Feuerwehr"), 410, 147 }, { TEXT("P_Park"), TEXT("Park am See"), 16, 528 }, { nullptr, TEXT("Kirche"), 105, -213 }, { nullptr, TEXT("Diner"), -161, -101 }, { nullptr, TEXT("Motel"), 334, -97 },
	{ nullptr, TEXT("Supermarkt"), 1120, 136 }, { nullptr, TEXT("Industriegebiet"), 400, 600 }, { nullptr, TEXT("Klinik"), -921, -104 }, { nullptr, TEXT("Gemeindezentrum"), -253, -580 },
};

FVector2D AWCHUD::MapXY(const FVector& V) { return WCOrte::Aktiv() ? WCOrte::ToG(V) : FVector2D((V.X + 60000.f) / 100.f, -V.Y / 100.f); }

void AWCHUD::ToggleFullMap()
{
	bFullMap = !bFullMap;
	ReleaseAllTouch();
	bMapDrag = false; MapPinch = 0.f;
	if (bFullMap)
	{
		if (const APawn* Me = GetOwningPawn()) { MapView = MapXY(Me->GetActorLocation()); }
		const bool bCity = WCOrte::Aktiv() ? FMath::Abs(MapView.X) < 1450.f && FMath::Abs(MapView.Y) < 1450.f : FMath::Abs(MapView.X) < 100.f && FMath::Abs(MapView.Y) < 86.f;
		MapZoom = WCOrte::Aktiv() ? (bCity ? 1.2f : 0.1f) : (bCity ? 4.f : 0.35f);
	}
	if (PlayerOwner) { PlayerOwner->FlushPressedKeys(); }
}

void AWCHUD::DrawFullMap(float SX, float SY, float U)
{
	APlayerController* PC = PlayerOwner; if (!PC || !Canvas) { return; }
	DrawRect(FLinearColor(0.10f, 0.09f, 0.14f, 1.f), 0, 0, SX, SY);
	// Massstab: MapZoom * (SY / 1080) Pixel je Meter
	const float Px = MapZoom * SY / 1080.f; const FVector2D C(SX * 0.5f, SY * 0.5f);
	auto ToScr = [&](float X, float Y) { return C + FVector2D((X - MapView.X) * Px, (MapView.Y - Y) * Px); };
	auto Tile = [&](UTexture2D* T, float Half)
	{
		if (!T || !T->GetResource()) { return; }
		const FVector2D A = ToScr(-Half, Half), B = ToScr(Half, -Half);
		FCanvasTileItem It(A, T->GetResource(), B - A, FLinearColor::White); It.BlendMode = SE_BLEND_Opaque; Canvas->DrawItem(It);
	};
	const bool bG = WCOrte::Aktiv();
	if (bG) { Tile(UiTex(TEXT("GLand")), 19800.f); if (MapZoom > 0.06f) { Tile(UiTex(TEXT("GStadt")), 1600.f); } }
	else
	{
		Tile(UiTex(TEXT("Land")), 5090.f);
		if (MapZoom > 0.25f) { Tile(UiTex(TEXT("Stadt")), 640.f); }
		if (MapZoom > 0.9f) { Tile(UiTex(TEXT("Map")), 110.f); }
	}
	// Orte mit Namen (in der Stadt erst beim Hineinzoomen)
	UFont* Fnt = GEngine->GetSmallFont(); const float TS = FMath::Max(0.7f, U * 1.25f);
	for (const FWCMapOrt& O : bG ? TArrayView<const FWCMapOrt>(GMapOrteG) : TArrayView<const FWCMapOrt>(GMapOrte))
	{
		const bool bCity = bG ? FMath::Abs(O.X) < 700.f && FMath::Abs(O.Y) < 700.f : FMath::Abs(O.X) < 100.f && FMath::Abs(O.Y) < 86.f;
		if (bCity && MapZoom < (bG ? 0.5f : 1.6f)) { continue; }
		const FVector2D S = ToScr(O.X, O.Y); if (S.X < -100.f || S.Y < -100.f || S.X > SX + 100.f || S.Y > SY + 100.f) { continue; }
		const float Z = 54.f * U;
		if (O.Icon) { DrawUi(O.Icon, S, Z, Z); } else { DrawDisc(S, 10.f * U, FLinearColor(0.10f, 0.09f, 0.14f, 1.f), 16); DrawDisc(S, 7.f * U, FLinearColor(1.f, 0.78f, 0.35f, 1.f), 16); }
		float TW, TH; GetTextSize(O.Name, TW, TH, Fnt, TS);
		const float Ty = S.Y + (O.Icon ? Z * 0.55f : 12.f * U);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), S.X - TW * 0.5f - 6.f * U, Ty - 2.f * U, TW + 12.f * U, TH + 4.f * U);
		DrawText(O.Name, FLinearColor(1.f, 0.96f, 0.86f, 1.f), S.X - TW * 0.5f, Ty, Fnt, TS);
	}
	// Mitspieler und ich
	const APawn* Me = GetOwningPawn();
	for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == Me || !It->GetPlayerState() || It->IsHidden()) { continue; }
		DrawUi(TEXT("P_Freund"), ToScr(MapXY(It->GetActorLocation()).X, MapXY(It->GetActorLocation()).Y), 46.f * U, 46.f * U, It->GetActorRotation().Yaw + 90.f);
	}
	if (Me)
	{
		const float Yaw = Me->IsA(AWCCar::StaticClass()) ? Me->GetActorRotation().Yaw : PC->GetControlRotation().Yaw;
		DrawUi(TEXT("P_Ich"), ToScr(MapXY(Me->GetActorLocation()).X, MapXY(Me->GetActorLocation()).Y), 52.f * U, 52.f * U, Yaw + 90.f);
	}
	// Bedienung: Knoepfe rechts
	float MX = -1.f, MY = -1.f; bool bClick = false;
	PC->GetMousePosition(MX, MY); bClick = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	int32 NDown = 0; FVector2D T0, T1;
	for (int32 f = 0; f < 5; ++f)
	{
		float TX, TY; bool bP = false; PC->GetInputTouchState((ETouchIndex::Type)f, TX, TY, bP);
		if (bP) { if (NDown == 0) { T0 = FVector2D(TX, TY); } else if (NDown == 1) { T1 = FVector2D(TX, TY); } ++NDown; if (!Fingers[f].bDown) { MX = TX; MY = TY; bClick = true; } }
		Fingers[f].bDown = bP;
	}
	const float BW = 150.f * U, BH = 64.f * U, BX = SX - BW - 30.f * U - SafeX; float BY = 30.f * U;
	bool bUsed = false;
	if (MenuButton(TEXT("X"), BX, BY, BW, BH, MX, MY, bClick, U)) { ToggleFullMap(); return; } BY += BH + 14.f * U;
	if (MenuButton(TEXT("+"), BX, BY, BW, BH, MX, MY, bClick, U)) { MapZoom = FMath::Min(MapZoom * 1.6f, 12.f); bUsed = true; } BY += BH + 14.f * U;
	if (MenuButton(TEXT("-"), BX, BY, BW, BH, MX, MY, bClick, U)) { MapZoom = FMath::Max(MapZoom / 1.6f, bG ? 0.03f : 0.13f); bUsed = true; } BY += BH + 14.f * U;
	if (MenuButton(TEXT("Ich"), BX, BY, BW, BH, MX, MY, bClick, U)) { if (Me) { MapView = MapXY(Me->GetActorLocation()); } bUsed = true; }
	const bool bOnButtons = MX > BX - 10.f * U;
	// Verschieben / Zoomen
	if (NDown >= 2)
	{
		const float D = FVector2D::Distance(T0, T1);
		if (MapPinch > 0.f) { MapZoom = FMath::Clamp(MapZoom * D / MapPinch, bG ? 0.03f : 0.13f, 12.f); }
		MapPinch = D; bMapDrag = false;
	}
	else
	{
		MapPinch = 0.f;
		const bool bDown = NDown == 1 || PC->IsInputKeyDown(EKeys::LeftMouseButton);
		const FVector2D P = NDown == 1 ? T0 : FVector2D(MX, MY);
		if (bDown && !bUsed && !(bClick && bOnButtons))
		{
			if (bMapDrag) { MapView -= FVector2D(P.X - MapLast.X, -(P.Y - MapLast.Y)) / Px; }
			bMapDrag = !bOnButtons || bMapDrag; MapLast = P;
		}
		else { bMapDrag = false; }
	}
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) { MapZoom = FMath::Min(MapZoom * 1.25f, 12.f); }
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) { MapZoom = FMath::Max(MapZoom / 1.25f, bG ? 0.03f : 0.13f); }
	const float Lim = bG ? 19800.f : 5090.f; MapView.X = FMath::Clamp(MapView.X, -Lim, Lim); MapView.Y = FMath::Clamp(MapView.Y, -Lim, Lim);
	if (PC->WasInputKeyJustPressed(EKeys::M) || PC->WasInputKeyJustPressed(EKeys::Escape)) { ToggleFullMap(); return; }
	DrawCenteredText(TEXT("KARTE  -  ziehen zum Verschieben, zwei Finger oder Mausrad zum Zoomen"), SY - 46.f * U, FLinearColor(1, 1, 1, 0.75f), FMath::Max(0.7f, U * 1.1f));
}
