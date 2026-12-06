// Willow City: schlichte Anzeige (Ausdauer, Sticks, Hinweise, Munition) und Touch-Steuerung fuers iPhone.
// Alles wird direkt gezeichnet, ohne extra Assets.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "WCHUD.generated.h"

class AWillow_CityCharacter;

UCLASS()
class WILLOW_CITY_API AWCHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void BeginPlay() override;

	/** Pausenmenue (ESC): Spiel anhalten, Maus frei / weiterspielen, Maus wieder einfangen */
	void TogglePauseMenu();
	void SetPauseMenu(bool bOpen);
	bool IsPauseMenuOpen() const { return bPauseMenu; }

	/** Inventar (I / Tab / Taschen-Knopf): Waffen, Gegenstaende, USB-Sticks */
	void ToggleInventory();
	void SetInventory(bool bOpen);

protected:
	void DrawCenteredText(const FString& Text, float Y, const FLinearColor& Color, float Scale);
	void DrawWeapon(AWillow_CityCharacter* Hero, float SX, float SY, float UI);
	/** Cartoon-Minimap oben links (WCHudMap.cpp): dreht sich mit dem Spieler */
	void DrawMinimap(float SX, float SY);
	/** Lebensleiste unten in der Mitte, Blutung, Verband, Ausdauer (WCHudMap.cpp) */
	void DrawHealth(AWillow_CityCharacter* Hero, float SX, float SY, float UI, float Dt);
	float ShownHealth = 100.f, HurtPulse = 0.f;
	/** Zeichnung aus /Game/WillowCity/UI, z. B. "AK47" oder "P_Cafe" */
	class UTexture2D* UiTex(const FString& Name);
	void DrawUi(const FString& Name, const FVector2D& C, float W, float H, float Deg = 0.f, float Alpha = 1.f);
	UPROPERTY(Transient) TMap<FString, TObjectPtr<class UTexture2D>> UiCache;
	FName EquippedId(AWillow_CityCharacter* Hero) const;
	void DrawDeath(AWillow_CityCharacter* Hero, float SX, float SY, float UI);
	void DrawZombieHud(AWillow_CityCharacter* Hero, float SX, float SY, float UI);

	// ---------- Touch-Steuerung ----------
	enum class ETouchRole : uint8 { None, Stick, Look, Button };
	struct FFinger
	{
		bool bDown = false;
		ETouchRole Role = ETouchRole::None;
		int32 Button = -1;
		FVector2D Start = FVector2D::ZeroVector;
		FVector2D Pos = FVector2D::ZeroVector;
		FVector2D Last = FVector2D::ZeroVector;
	};
	struct FTouchButton
	{
		FName Id;
		FVector2D Center;
		float Radius = 50.f;
		bool bPressed = false;
		float Anim = 0.f; // 0 = normal, 1 = gedrueckt
	};

	bool IsTouchUIEnabled() const;
	void UpdateInputDevice();
	void ReleaseAllTouch();
	void DrawPauseMenu(float SX, float SY, float U);
	bool bTouchMode = false;
	bool bPauseMenu = false;
	bool bInventory = false;
	// Hauptmenue: 0 = zu, 1 = Hauptmenue, 2 = Einstellungen, 3 = Online-Koop
	int32 MenuPage = 0;
	void SetMenu(int32 Page);
	void DrawMainMenu(float SX, float SY, float U);
	bool MenuButton(const FString& Label, float X, float Y, float W, float H, float MX, float MY, bool bClick, float U);
	void DrawStory(float SX, float SY, float U);
	void StartStoryMode();
	void StartZombieMode();
	FString JoinAddress;
	int32 InvHover = -1;
	int32 InvTab = 0;   // Inventar-Reiter: 0 Waffen, 1 Munition, 2 Sammelstuecke, 3 Gegenstaende
	void DrawInventory(AWillow_CityCharacter* Hero, float SX, float SY, float U);
	bool PollClick(float& MX, float& MY);
	int32 PauseHover = -1;
	TArray<FKey> KeyboardMouseKeys;
	void TickAutoTour(AWillow_CityCharacter* Hero, float Dt);
	void TickStoryTest(AWillow_CityCharacter* Hero, float Dt);
	void TickNetTest(AWillow_CityCharacter* Hero, float Dt);
	void TickWeaponTest(AWillow_CityCharacter* Hero, float Dt);
	void TickCafeTest(AWillow_CityCharacter* Hero, float Dt);
	int32 CafeStep = 0;
	float CafeTime = 0.f;
	void DrawReloadSpinner(const FVector2D& C, float R, float Progress);
	bool bStoryTestDone = false;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> TestCam;
	/** Hauptmenue: Kamera kreist schraeg ueber der Wache */
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> MenuCam;
	void UpdateMenuCam(bool bOn);
	float NetDebugClock = 0.f;
	float TourClock = 0.f;
	int32 TourStep = -1;
	void LayoutTouch(float SX, float SY, float U, bool bCar = false);
	void UpdateTouch(AWillow_CityCharacter* Hero, float SX, float SY, float U, float Dt);
	void PressButton(AWillow_CityCharacter* Hero, int32 Index, bool bDown);
	void DrawTouch(AWillow_CityCharacter* Hero, float SX, float SY, float U, float Dt);
	void DrawDisc(const FVector2D& C, float R, const FLinearColor& Color, int32 Segments = 40);
	void DrawRing(const FVector2D& C, float R, const FLinearColor& Color, float Thickness, int32 Segments = 48);
	/** Graue, halbtransparente Flaeche mit weichen Ecken (neuer Stil) */
	void RoundRect(float X, float Y, float W, float H, float R, const FLinearColor& Color);
	/** Farbe so angeben, wie sie auf dem Bildschirm aussehen soll (sRGB 0..1) */
	static FLinearColor SRgb(float R, float G, float B, float A = 1.f) { return FLinearColor(FMath::Pow(R, 2.2f), FMath::Pow(G, 2.2f), FMath::Pow(B, 2.2f), A); }
	/** Menue-Stil: 0 = Computer (Lobby, Hauptmenue), 1 = Handy (Pause) */
	int32 MenuStyle = 0;
	/** Handy: Rahmen mit Statusleiste; liefert den nutzbaren Bildschirmbereich */
	void DrawPhoneFrame(float SX, float SY, float U, const FString& TimeStr, float& IX, float& IY, float& IW, float& IH);
	/** Computer: Monitorrand, Bildschirmtoenung und Taskleiste */
	void DrawMonitorFrame(float SX, float SY, float U, const FString& TimeStr);
	/** Computer: Fenster mit Titelleiste */
	void DrawMonitorWindow(float X, float Y, float W, float H, float U, const FString& Title);
	void DrawIcon(FName Id, const FVector2D& C, float S, const FLinearColor& Color, AWillow_CityCharacter* Hero);

	static const int32 MaxFingers = 6;
	FFinger Fingers[MaxFingers];
	TArray<FTouchButton> Buttons;
	// ---------- Einstellungen (gespeichert in GameUserSettings, Abschnitt WillowCity) ----------
	static float Setting(const TCHAR* Key, float Def);
	static void SetSetting(const TCHAR* Key, float V);
	void ApplySettings();
	bool bSettingsFromPause = false;
	// ---------- grosse Karte (Minimap antippen / Taste M) ----------
	bool bFullMap = false; FVector2D MapView = FVector2D::ZeroVector; float MapZoom = 1.f; float MapPinch = 0.f; bool bMapDrag = false; FVector2D MapLast = FVector2D::ZeroVector;
	FVector2D MiniC = FVector2D::ZeroVector; float MiniR = 0.f;
	/** Karten-Meter (x Osten, y Norden) eines Punkts: alte Stadt bzw. Greyford */
	static FVector2D MapXY(const FVector& V);
	void ToggleFullMap();
	void DrawFullMap(float SX, float SY, float U);
	// ---------- Touch: eigene Anordnung, Auto-Knoepfe, Laufsperre ----------
	bool bCarLayout = false;
	bool bTouchEdit = false, bEditCar = false; int32 EditSel = -1, EditFinger = -1; FVector2D EditLast = FVector2D::ZeroVector;
	void DrawTouchEdit(float SX, float SY, float U);
	TMap<FName, FVector> LayoutCache;
	FVector LayoutOf(FName Id);
	void SetLayout(FName Id, const FVector& V);
	bool bRunLock = false; float RunHold = 0.f;
	void DrawButtonLabel(const FString& Text, const FVector2D& C, float R, const FLinearColor& Col);
	// ---------- Stil: graue transparente Flaechen, Schrift Inter, Schriften aus Content/WillowCity/Fonts ----------
	/** 0 = Inter (Standard), 1 = Cinzel Decorative, 2 = Great Vibes */
	struct FSlateFontInfo Fnt(int32 Kind, float Size) const;
	FVector2D TxtSize(const FString& S, int32 Kind, float Size) const;
	void Txt(const FString& S, float X, float Y, int32 Kind, float Size, const FLinearColor& C, bool bCenter = false, bool bGlow = false);
	int32 TitleKind() const;
	/** Abstand zur Dynamic Island / abgerundeten Ecken (links und rechts im Querformat) */
	float SafeX = 0.f;
	FVector2D StickRest = FVector2D::ZeroVector;
	FVector2D StickCenter = FVector2D::ZeroVector;
	FVector2D StickVector = FVector2D::ZeroVector;
	float StickRadius = 110.f;
	bool bStickActive = false;
	float StaminaAlpha = 0.f;
};
