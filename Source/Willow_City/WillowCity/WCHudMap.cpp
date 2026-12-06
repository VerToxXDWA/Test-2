// Willow City: Cartoon-Minimap und Zeichnungen der Anzeige.
// Karte und Symbole sind fertige Bilder (kein Kamerabild), die Karte wird rund ausgeschnitten und dreht sich mit dem Spieler.

#include "WCHUD.h"
#include "WCOrte.h"
#include "WCWorld.h"
#include "WCCar.h"
#include "WCItems.h"
#include "WCTraffic.h"
#include "Willow_CityCharacter.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

UTexture2D* AWCHUD::UiTex(const FString& Name)
{
	if (const TObjectPtr<UTexture2D>* T = UiCache.Find(Name)) { return *T; }
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/WillowCity/UI/T_UI_%s.T_UI_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!T) { UE_LOG(LogTemp, Warning, TEXT("WC_ANZEIGE Bild fehlt: %s"), *Name); }
	UiCache.Add(Name, T);
	return T;
}

void AWCHUD::DrawUi(const FString& Name, const FVector2D& C, float W, float H, float Deg, float Alpha)
{
	UTexture2D* T = UiTex(Name);
	if (!T || !Canvas || !T->GetResource()) { return; }
	FCanvasTileItem Item(FVector2D(C.X - W * 0.5f, C.Y - H * 0.5f), T->GetResource(), FVector2D(W, H), FLinearColor(1.f, 1.f, 1.f, Alpha));
	Item.BlendMode = SE_BLEND_Translucent; Item.Rotation = FRotator(0.f, Deg, 0.f); Item.PivotPoint = FVector2D(0.5f, 0.5f);
	Canvas->DrawItem(Item);
}

FName AWCHUD::EquippedId(AWillow_CityCharacter* Hero) const
{
	if (!Hero) { return NAME_None; }
	const int32 i = Hero->GetEquippedIndex(FMath::Clamp(Hero->GetCurrentWeapon(), 0, 2));
	return Hero->GetInventory().IsValidIndex(i) ? Hero->GetInventory()[i].Id : NAME_None;
}

void AWCHUD::DrawMinimap(float SX, float SY)
{
	const APawn* Me = GetOwningPawn();
	UTexture2D* Map = UiTex(TEXT("Map"));
	if (!Me || !Canvas || !Map || !Map->GetResource()) { return; }
	const bool bTouch = IsTouchUIEnabled();
	const bool bCar = Me->IsA(AWCCar::StaticClass());
	const float R = SY * (bTouch ? 0.135f : 0.118f);
	const FVector2D C((bTouch ? SX * 0.05f : SY * 0.03f) + R * 1.16f + SafeX, SY * 0.035f + R * 1.16f);
	MiniC = C; MiniR = R * 1.05f;
	// Stadt-Meter: x Osten, y Norden (wie in Enes' Datei); auf der Greyford-Karte Greyfords Meter
	const bool bG = WCOrte::Aktiv();
	auto ToCity = [bG](const FVector& V) { return bG ? WCOrte::ToG(V) : FVector2D((V.X + 60000.f) / 100.f, -V.Y / 100.f); };
	const FVector2D P0 = ToCity(Me->GetActorLocation());
	const bool bLand = bG || FMath::Abs(P0.X) > 100.f || FMath::Abs(P0.Y) > 86.f;
	// Karte je nach Ort: alte Innenstadt (Cartoon), neue Stadt (Stadtplan +-640 m), sonst das Land; Greyford: Stadt +-1600 m, Land +-19,8 km
	const bool bStadt = bLand && (bG ? FMath::Abs(P0.X) < 1450.f && FMath::Abs(P0.Y) < 1450.f : FMath::Abs(P0.X) < 600.f && FMath::Abs(P0.Y) < 600.f);
	UTexture2D* LandMap = bLand ? UiTex(bG ? (bStadt ? TEXT("GStadt") : TEXT("GLand")) : (bStadt ? TEXT("Stadt") : TEXT("Land"))) : nullptr;
	if (LandMap && LandMap->GetResource()) { Map = LandMap; }
	const float M = Map == LandMap && LandMap ? (bStadt ? (bCar ? 160.f : 100.f) : (bCar ? 320.f : 200.f)) : (bCar ? 100.f : 62.f);   // so viele Meter bis zum Rand
	const float Half = Map == LandMap && LandMap ? (bG ? (bStadt ? 1600.f : 19800.f) : (bStadt ? 640.f : 5090.f)) : 110.f;
	const FVector2D P = ToCity(Me->GetActorLocation());
	const float Yaw = FMath::DegreesToRadians(bCar ? Me->GetActorRotation().Yaw : (PlayerOwner ? PlayerOwner->GetControlRotation().Yaw : 0.f));
	const FVector2D H(FMath::Cos(Yaw), -FMath::Sin(Yaw)), Ri(H.Y, -H.X);   // Blickrichtung zeigt nach oben
	// Karte als runder Faecher; ueber den Rand hinaus laeuft Wiese bzw. die Strasse weiter
	const int32 Seg = 48;
	TArray<FCanvasUVTri> Tris; Tris.Reserve(Seg);
	auto Uv = [&](const FVector2D& D) { const FVector2D W = P + Ri * (D.X * M) - H * (D.Y * M); return FVector2D((W.X + Half) / (2.f * Half), (Half - W.Y) / (2.f * Half)); };
	for (int32 i = 0; i < Seg; ++i)
	{
		const float A0 = 2.f * PI * i / Seg, A1 = 2.f * PI * (i + 1) / Seg;
		const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0)), D1(FMath::Cos(A1), FMath::Sin(A1));
		FCanvasUVTri T; T.V0_Pos = C; T.V1_Pos = C + D0 * R; T.V2_Pos = C + D1 * R; T.V0_UV = Uv(FVector2D::ZeroVector); T.V1_UV = Uv(D0); T.V2_UV = Uv(D1);
		T.V0_Color = T.V1_Color = T.V2_Color = FLinearColor::White; Tris.Add(T);
	}
	DrawDisc(C, R * 1.04f, FLinearColor(0.10f, 0.09f, 0.14f, 1.f), 48);
	FCanvasTriangleItem Fan(Tris, Map->GetResource()); Fan.BlendMode = SE_BLEND_Opaque; Canvas->DrawItem(Fan);

	auto Scr = [&](const FVector2D& W, bool& bIn, float Edge)
	{
		const FVector2D D = W - P; FVector2D S(FVector2D::DotProduct(D, Ri) / M, -FVector2D::DotProduct(D, H) / M);
		bIn = S.Size() <= Edge; if (!bIn) { S = S.GetSafeNormal() * Edge; }
		return C + S * R;
	};
	// Autos als kleine Punkte
	auto Dot = [&](const FVector& W, const FLinearColor& Col) { bool bIn; const FVector2D S = Scr(ToCity(W), bIn, 0.93f); if (bIn) { DrawDisc(S, R * 0.052f, FLinearColor(0.10f, 0.09f, 0.14f, 1.f), 12); DrawDisc(S, R * 0.034f, Col, 12); } };
	for (TActorIterator<AWCTrafficCar> It(GetWorld()); It; ++It) { Dot(It->GetActorLocation(), FLinearColor(1.f, 0.35f, 0.16f)); }
	for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (*It != Me) { Dot(It->GetActorLocation(), FLinearColor(0.16f, 0.4f, 1.f)); } }
	// Orte
	struct FPoi { const TCHAR* N; float X, Y; bool bPin; };
	static const FPoi Poi[] = { { TEXT("P_Wohnung"), -74, 24, false }, { TEXT("P_Wohnung"), 28, -65, false }, { TEXT("P_Wohnung"), -74, -22, false }, { TEXT("P_Wohnung"), -28, -65, false }, { TEXT("P_Park"), 20, -24, false }, { TEXT("P_Schule"), 28, 65, false }, { TEXT("P_Bank"), 74, 24, false }, { TEXT("P_Tankstelle"), 74, -24, false }, { TEXT("P_Rathaus"), -28, 22, false }, { TEXT("P_Krankenhaus"), 28, 22, false }, { TEXT("P_Feuerwehr"), -16, -28, false }, { TEXT("P_Markt"), -28, 65, false }, { TEXT("P_Cafe"), 41, -18, false }, { TEXT("P_Wcpd"), -37, -24, true }, { TEXT("P_Arena"), 630, -28, true }, { TEXT("P_Autohaus"), -114, -25, false },
		{ TEXT("P_Tankstelle"), 34, -640, false }, { TEXT("P_Wohnung"), -88, -1554, false }, { TEXT("P_Cafe"), 290, -4186, false }, { TEXT("P_Tankstelle"), -640, 62, false }, { TEXT("P_Markt"), -1616, -64, false }, { TEXT("P_Wohnung"), -1459, 438, false }, { TEXT("P_Park"), -1789, 1365, false }, { TEXT("P_Cafe"), 125, 721, false }, { TEXT("P_Wohnung"), 42, 3882, false }, { TEXT("P_Tankstelle"), 1125, 18, false }, { TEXT("P_Markt"), 2984, 88, false }, { TEXT("P_Cafe"), 4257, -233, false } };
	// Greyford: die umgezogenen Gebaeude und Greyfords eigene Orte (Greyford-Meter)
	static const FPoi PoiG[] = { { TEXT("P_Wcpd"), -380, 252, true }, { TEXT("P_Cafe"), -335, 261, false }, { TEXT("P_Markt"), -450, 268, false }, { TEXT("P_Autohaus"), -530, 255, false },
		{ TEXT("P_Arena"), 3480, -138, true }, { TEXT("P_Krankenhaus"), -823, 136, false }, { TEXT("P_Schule"), -627, 508, false }, { TEXT("P_Rathaus"), -100, 165, false },
		{ TEXT("P_Feuerwehr"), 410, 147, false }, { TEXT("P_Park"), 16, 528, false } };
	for (const FPoi& O : bG ? TArrayView<const FPoi>(PoiG) : TArrayView<const FPoi>(Poi))
	{
		bool bIn; const FVector2D S = Scr(FVector2D(O.X, O.Y), bIn, 0.90f);
		if (!bIn && !O.bPin) { continue; }
		const float Z = R * (bIn ? 0.34f : 0.27f);
		DrawUi(O.N, S, Z, Z, 0.f, 1.f);
	}
	// Mitspieler (gruen, am Rand festgehalten)
	for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == Me || !It->GetPlayerState()) { continue; }
		bool bIn; const FVector2D S = Scr(ToCity(It->GetActorLocation()), bIn, 0.90f);
		DrawUi(TEXT("P_Freund"), S, R * 0.24f, R * 0.24f, It->GetActorRotation().Yaw - FMath::RadiansToDegrees(Yaw));
	}
	DrawUi(TEXT("P_Ich"), C, R * 0.27f, R * 0.27f);
	const float Rw = R * 2.f / 0.875f;
	DrawUi(TEXT("MapRing"), C, Rw, Rw);
	// Norden
	const FVector2D N(Ri.Y, -H.Y); const FVector2D NP = C + N.GetSafeNormal() * R * 1.07f;
	DrawDisc(NP, R * 0.125f, FLinearColor(0.10f, 0.09f, 0.14f, 1.f), 20); DrawDisc(NP, R * 0.095f, FLinearColor(0.88f, 0.16f, 0.14f, 1.f), 20);
	UFont* F = GEngine->GetSmallFont(); float TW, TH; const float TS = FMath::Max(0.6f, R / 110.f); GetTextSize(TEXT("N"), TW, TH, F, TS);
	DrawText(TEXT("N"), FLinearColor::White, NP.X - TW * 0.5f, NP.Y - TH * 0.5f, F, TS);
}

void AWCHUD::DrawHealth(AWillow_CityCharacter* Hero, float SX, float SY, float UI, float Dt)
{
	if (!Hero) { return; }
	const bool bTouch = IsTouchUIEnabled();
	const float Hp = FMath::Clamp(Hero->GetHealth() / 100.f, 0.f, 1.f);
	ShownHealth = FMath::FInterpTo(ShownHealth, Hp, Dt, 5.f);
	const int32 B = Hero->GetBleed(); HurtPulse += Dt * (2.2f + B * 0.8f);
	const float Pulse = 0.5f + 0.5f * FMath::Sin(HurtPulse * 2.6f);
	const bool bLow = Hp < 0.3f || B > 0;
	const float Ty = SY - 62.f * UI;   // Position fuer Hinweise unten in der Mitte
	// Panel oben links: Gesundheit und Ausdauer zusammen
	{
		const float PX = 24.f * UI + SafeX, PY = 24.f * UI, PW = 210.f * UI, PH = 78.f * UI, Pd = 14.f * UI;
		RoundRect(PX, PY, PW, PH, 12.f * UI, FLinearColor(0.11f, 0.12f, 0.13f, 0.55f));
		const float Ra = Hero->GetStaminaRatio();
		auto Bar = [&](float Y, const TCHAR* Label, float Frac, const FLinearColor& Col, const FString& Val)
		{
			const float Sz = 12.f * UI;
			Txt(Label, PX + Pd, Y, 0, Sz, FLinearColor(0.80f, 0.82f, 0.85f, 0.9f));
			const FVector2D VS = TxtSize(Val, 0, Sz);
			Txt(Val, PX + PW - Pd - VS.X, Y, 0, Sz, FLinearColor(0.95f, 0.96f, 0.97f, 0.95f));
			const float BY = Y + Sz * 1.5f, BW = PW - 2.f * Pd, BH = 4.f * UI;
			RoundRect(PX + Pd, BY, BW, BH, BH * 0.5f, FLinearColor(1.f, 1.f, 1.f, 0.14f));
			if (Frac > 0.01f) { RoundRect(PX + Pd, BY, FMath::Max(BH, BW * Frac), BH, BH * 0.5f, Col); }
		};
		const FLinearColor HpCol = bLow ? FLinearColor(0.95f, 0.42f + 0.10f * Pulse, 0.38f, 0.95f) : FLinearColor(0.95f, 0.96f, 0.97f, 0.95f);
		const FLinearColor StCol = Ra < 0.25f ? FLinearColor(0.95f, 0.70f, 0.40f, 0.95f) : FLinearColor(0.70f, 0.74f, 0.78f, 0.9f);
		Bar(PY + 12.f * UI, TEXT("Gesundheit"), ShownHealth, HpCol, FString::Printf(TEXT("%d"), FMath::CeilToInt(Hp * 100.f)));
		Bar(PY + 44.f * UI, TEXT("Ausdauer"), Ra, StCol, FString::Printf(TEXT("%d"), FMath::RoundToInt(Ra * 100.f)));
		// Blutung: ein bis drei kleine Tropfen neben dem Panel
		for (int32 i = 0; i < B; ++i)
		{
			const FVector2D Dp(PX + PW + (14.f + i * 15.f) * UI, PY + 22.f * UI); const float R = 4.6f * UI; const FLinearColor Dc(0.90f, 0.30f, 0.26f, 0.60f + 0.30f * Pulse);
			TArray<FCanvasUVTri> T; FCanvasUVTri Tr; Tr.V0_Pos = Dp + FVector2D(0.f, -R * 2.3f); Tr.V1_Pos = Dp + FVector2D(R * 0.94f, -R * 0.3f); Tr.V2_Pos = Dp + FVector2D(-R * 0.94f, -R * 0.3f); Tr.V0_Color = Tr.V1_Color = Tr.V2_Color = Dc; T.Add(Tr);
			FCanvasTriangleItem It(T, GWhiteTexture); It.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(It); DrawDisc(Dp, R, Dc, 16);
		}
	}
	if (B > 0)
	{
		const TCHAR* Nm = B == 1 ? TEXT("leichte Blutung") : (B == 2 ? TEXT("starke Blutung") : TEXT("schwere Blutung"));
		const int32 Vb = Hero->CountItem(TEXT("Bandage"));
		DrawCenteredText(Vb > 0 ? (bTouch ? FString::Printf(TEXT("%s  -  Kreuz halten (%d)"), Nm, Vb) : FString::Printf(TEXT("%s  -  [H] halten (%d)"), Nm, Vb)) : FString(Nm), Ty - 26.f * UI, FLinearColor(0.70f, 0.42f, 0.38f, 0.45f + 0.2f * Pulse), UI * 0.72f);
		// leiser roter Puls am Rand, staerker je nach Blutung
		const float A = (0.03f + 0.045f * B) * (0.35f + 0.65f * Pulse), E = SY * 0.10f;
		for (int32 k = 0; k < 6; ++k) { const float S0 = E * (1.f - k / 6.f); const FLinearColor Rd(0.36f, 0.f, 0.f, A * 0.30f); DrawRect(Rd, 0, 0, SX, S0); DrawRect(Rd, 0, SY - S0, SX, S0); DrawRect(Rd, 0, S0, S0, SY - 2 * S0); DrawRect(Rd, SX - S0, S0, S0, SY - 2 * S0); }
	}
	if (Hero->GetBandage() > 0.01f)
	{
		const float BW = 220.f * UI, BX = (SX - BW) * 0.5f, BY = SY * 0.62f;
		DrawCenteredText(TEXT("Verband anlegen ..."), BY - 30.f * UI, FLinearColor(1, 1, 1, 0.95f), UI); DrawRect(FLinearColor(0, 0, 0, 0.6f), BX - 2, BY - 2, BW + 4, 12.f * UI + 4); DrawRect(FLinearColor(0.9f, 0.9f, 0.86f, 0.95f), BX, BY, BW * FMath::Min(1.f, Hero->GetBandage()), 12.f * UI);
	}
	if (Hero->IsGrabbed()) { DrawCenteredText(TEXT("GEPACKT!"), SY * 0.32f, FLinearColor(1.f, 0.2f, 0.12f, 1.f), UI * 1.8f); }
}
