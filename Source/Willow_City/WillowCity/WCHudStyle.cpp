// Willow City: Stil der Anzeige. Menues und Touch-Knoepfe im Computer-Look (gedaempftes gruenes Neon, Computer-Schrift),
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
		static const TCHAR* Files[2] = { TEXT("DroidSansMono.ttf"), TEXT("CinzelDecorative-Bold.ttf") };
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
	if (bGlow)
	{
		// leichtes Gluehen: dieselbe Schrift weich versetzt dahinter (nicht blendend)
		for (const FVector2D& O : { FVector2D(-1.5f, 0.f), FVector2D(1.5f, 0.f), FVector2D(0.f, -1.5f), FVector2D(0.f, 1.5f) })
		{
			FCanvasTextItem G(P + O * FMath::Max(1.f, Size / 22.f), FText::FromString(S), F, FLinearColor(C.R, C.G, C.B, C.A * 0.18f)); G.Font = Host; Canvas->DrawItem(G);
		}
	}
	FCanvasTextItem Sh(P + FVector2D(2.f, 2.f), FText::FromString(S), F, FLinearColor(0.f, 0.f, 0.f, 0.55f * C.A)); Sh.Font = Host; Canvas->DrawItem(Sh);
	FCanvasTextItem It(P, FText::FromString(S), F, C); It.Font = Host; Canvas->DrawItem(It);
}
