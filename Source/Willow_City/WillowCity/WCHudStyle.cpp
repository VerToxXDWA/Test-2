// Willow City: Stil der Anzeige. Graue, halbtransparente Flaechen mit weichen Ecken, Schrift Inter,
// Titel in einer edlen Schrift. Schriften liegen als Dateien in Content/WillowCity/Fonts (freie Lizenzen, siehe CREDITS.md).

#include "WCHUD.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"


static TSharedPtr<const FCompositeFont> WCComposite(int32 Kind)
{
	static TSharedPtr<const FCompositeFont> F[2];
	if (!F[Kind].IsValid())
	{
		static const TCHAR* Files[2] = { TEXT("Inter-500.ttf"), TEXT("CinzelDecorative-Bold.ttf") };
		const FString Path = FPaths::ProjectContentDir() / TEXT("WillowCity/Fonts") / Files[Kind];
		F[Kind] = MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}
	return F[Kind];
}

FSlateFontInfo AWCHUD::Fnt(int32 Kind, float Size) const
{
	return FSlateFontInfo(WCComposite(FMath::Clamp(Kind, 0, 1)), FMath::Max(4.f, Size));
}

int32 AWCHUD::TitleKind() const { return 1; }   // Titel immer in Cinzel Decorative (Enes' Wahl)

FVector2D AWCHUD::TxtSize(const FString& S, int32 Kind, float Size) const
{
	if (!FSlateApplication::IsInitialized()) { return FVector2D(S.Len() * Size * 0.6f, Size * 1.3f); }
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, Fnt(Kind, Size));
}

void AWCHUD::Txt(const FString& S, float X, float Y, int32 Kind, float Size, const FLinearColor& C, bool bCenter, bool bGlow)
{
	if (!Canvas || S.IsEmpty()) { return; }
	const FSlateFontInfo F = Fnt(Kind, Size);
	UFont* Host = GEngine->GetMediumFont();   // die Zeichenfunktion braucht eine Laufzeit-Schrift als Traeger, die eigentliche Schrift kommt aus F
	if (!Host || Host->FontCacheType != EFontCacheType::Runtime) { return; }
	const FVector2D Sz = TxtSize(S, Kind, Size);
	const FVector2D P(bCenter ? X - Sz.X * 0.5f : X, bCenter ? Y - Sz.Y * 0.5f : Y);
	if (false && bGlow)
	{
		// leichtes Gluehen: dieselbe Schrift weich versetzt dahinter (nicht blendend)
		for (const FVector2D& O : { FVector2D(-1.5f, 0.f), FVector2D(1.5f, 0.f), FVector2D(0.f, -1.5f), FVector2D(0.f, 1.5f) })
		{
			FCanvasTextItem G(P + O * FMath::Max(1.f, Size / 22.f), FText::FromString(S), F, FLinearColor(C.R, C.G, C.B, C.A * 0.18f)); G.Font = Host; Canvas->DrawItem(G);
		}
	}
	FCanvasTextItem Sh(P + FVector2D(2.f, 2.f), FText::FromString(S), F, FLinearColor(0.f, 0.f, 0.f, 0.35f * C.A)); Sh.Font = Host; Canvas->DrawItem(Sh);
	FCanvasTextItem It(P, FText::FromString(S), F, C); It.Font = Host; Canvas->DrawItem(It);
}

void AWCHUD::RoundRect(float X, float Y, float W, float H, float R, const FLinearColor& Color)
{
	if (!Canvas || W <= 0.f || H <= 0.f) { return; }
	R = FMath::Clamp(R, 0.f, FMath::Min(W, H) * 0.5f);
	// Umriss mit abgerundeten Ecken, als Faecher vom Mittelpunkt (keine Ueberlappung, daher kein doppeltes Alpha)
	const int32 Arc = 6;
	TArray<FVector2D> Pts; Pts.Reserve(4 * (Arc + 1));
	const FVector2D Cn[4] = { FVector2D(X + W - R, Y + R), FVector2D(X + W - R, Y + H - R), FVector2D(X + R, Y + H - R), FVector2D(X + R, Y + R) };
	for (int32 c = 0; c < 4; ++c)
	{
		for (int32 i = 0; i <= Arc; ++i)
		{
			const float A = (-0.5f + 0.5f * c + 0.5f * i / Arc) * PI;
			Pts.Add(Cn[c] + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R);
		}
	}
	const FVector2D Mid(X + W * 0.5f, Y + H * 0.5f);
	TArray<FCanvasUVTri> Tris; Tris.Reserve(Pts.Num());
	for (int32 i = 0; i < Pts.Num(); ++i)
	{
		FCanvasUVTri T; T.V0_Pos = Mid; T.V1_Pos = Pts[i]; T.V2_Pos = Pts[(i + 1) % Pts.Num()];
		T.V0_Color = T.V1_Color = T.V2_Color = Color;
		Tris.Add(T);
	}
	FCanvasTriangleItem Item(Tris, GWhiteTexture);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AWCHUD::DrawPhoneFrame(float SX, float SY, float U, const FString& TimeStr, float& IX, float& IY, float& IW, float& IH)
{
	DrawRect(FLinearColor(0.002f, 0.003f, 0.005f, 0.62f), 0.f, 0.f, SX, SY);   // Welt dahinter abdunkeln
	const float PH = SY * 0.90f, PW = PH * 0.49f, PX = (SX - PW) * 0.5f, PY = (SY - PH) * 0.5f, B = PW * 0.03f;
	RoundRect(PX, PY, PW, PH, PW * 0.13f, FLinearColor(0.02f, 0.02f, 0.03f, 1.f));
	const float SPx = PX + B, SPy = PY + B, SPw = PW - 2.f * B, SPh = PH - 2.f * B;
	RoundRect(SPx, SPy, SPw, SPh, PW * 0.105f, SRgb(0.10f, 0.14f, 0.21f));
	RoundRect(PX + PW * 0.36f, SPy + PW * 0.03f, PW * 0.28f, PW * 0.07f, PW * 0.035f, FLinearColor(0.f, 0.f, 0.f, 1.f));   // Kamera-Insel
	const float Sz = PW * 0.036f, StY = SPy + PW * 0.035f;
	Txt(TimeStr, SPx + PW * 0.09f, StY, 0, Sz, FLinearColor(0.95f, 0.96f, 0.97f, 1.f));
	for (int32 k = 0; k < 4; ++k)   // Empfang
	{
		const float Bw = PW * 0.014f, Bh = Sz * 0.25f * (k + 1);
		RoundRect(SPx + SPw - PW * 0.23f + k * PW * 0.022f, StY + Sz * 1.1f - Bh, Bw, Bh, Bw * 0.4f, FLinearColor(0.95f, 0.96f, 0.97f, k < 3 ? 1.f : 0.4f));
	}
	RoundRect(SPx + SPw - PW * 0.12f, StY + Sz * 0.2f, PW * 0.055f, Sz * 0.75f, Sz * 0.2f, FLinearColor(0.95f, 0.96f, 0.97f, 1.f));   // Akku
	RoundRect(PX + PW * 0.35f, SPy + SPh - PW * 0.045f, PW * 0.30f, PW * 0.012f, PW * 0.006f, FLinearColor(1.f, 1.f, 1.f, 0.55f));   // Home-Balken
	IX = SPx + PW * 0.05f; IY = SPy + PW * 0.14f; IW = SPw - PW * 0.10f; IH = SPh - PW * 0.14f - PW * 0.09f;
}

void AWCHUD::DrawMonitorFrame(float SX, float SY, float U, const FString& TimeStr)
{
	DrawRect(FLinearColor(0.002f, 0.004f, 0.008f, 0.45f), 0.f, 0.f, SX, SY);   // Bildschirm tont die Stadt dahinter leicht
	const float Bz = 16.f * U, TH = 40.f * U; const FLinearColor Rim(0.02f, 0.02f, 0.03f, 1.f);
	DrawRect(Rim, 0.f, 0.f, SX, Bz); DrawRect(Rim, 0.f, SY - Bz, SX, Bz); DrawRect(Rim, 0.f, Bz, Bz, SY - 2.f * Bz); DrawRect(Rim, SX - Bz, Bz, Bz, SY - 2.f * Bz);
	DrawRect(SRgb(0.08f, 0.09f, 0.11f, 0.94f), Bz, SY - Bz - TH, SX - 2.f * Bz, TH);   // Taskleiste
	RoundRect(Bz + 10.f * U, SY - Bz - TH + 7.f * U, 96.f * U, TH - 14.f * U, 8.f * U, SRgb(0.27f, 0.46f, 0.80f));
	Txt(TEXT("Start"), Bz + 10.f * U + 48.f * U, SY - Bz - TH * 0.5f, 0, 13.f * U, FLinearColor(0.95f, 0.96f, 0.97f, 1.f), true);
	const FVector2D TS = TxtSize(TimeStr, 0, 13.f * U);
	Txt(TimeStr, SX - Bz - 16.f * U - TS.X, SY - Bz - TH * 0.5f - TS.Y * 0.5f, 0, 13.f * U, FLinearColor(0.80f, 0.82f, 0.85f, 1.f));
}

void AWCHUD::DrawMonitorWindow(float X, float Y, float W, float H, float U, const FString& Title)
{
	RoundRect(X, Y + 18.f * U, W, H - 18.f * U, 10.f * U, SRgb(0.13f, 0.15f, 0.19f, 0.97f));   // Fensterkoerper
	RoundRect(X, Y, W, 36.f * U, 10.f * U, SRgb(0.18f, 0.21f, 0.27f));                       // Titelleiste
	const FLinearColor Dots[3] = { SRgb(0.93f, 0.40f, 0.38f), SRgb(0.96f, 0.75f, 0.30f), SRgb(0.35f, 0.78f, 0.40f) };
	for (int32 i = 0; i < 3; ++i) { DrawDisc(FVector2D(X + 20.f * U + i * 18.f * U, Y + 18.f * U), 5.f * U, Dots[i], 16); }
	Txt(Title, X + W * 0.5f, Y + 18.f * U, 0, 12.f * U, FLinearColor(0.80f, 0.82f, 0.85f, 1.f), true);
}
