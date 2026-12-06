// Willow City auf Greyford: Plaetze der umgezogenen Gebaeude (siehe WCOrte.h)

#include "WCOrte.h"
#include "WCOrt.h"
#include "WCGreyford.h"
#include "EngineUtils.h"
#include "Engine/World.h"

static FBox2D AltBox(float X0, float Y0, float X1, float Y1)
{
	const FVector A = AWCWorld::City(X0, Y0), B = AWCWorld::City(X1, Y1);
	return FBox2D(FVector2D(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y)), FVector2D(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y)));
}

// Neue Plaetze (Greyford-Blender-Meter): der freie Block an der Route 9 westlich der Innenstadt, Gehweg-Kante bei y = 276;
// die Arena 3,5 km draussen an der Hauptachse Ost (Strassenmitte y = -110, Gelaende 25 m hoch).
// Bezug alt = Gehweg vor dem Haus (Willow y = -8.4), damit die Haeuser genau an Greyfords Gehweg stehen.
static const FWCOrtPlatz GPlaetze[WCOrte::Anzahl] = {
	{ TEXT("W.C.P.D."), AltBox(-50.f, -50.f, -22.f, -1.f), AWCWorld::City(-36.f, -8.4f), WCOrte::G(-380.f, 276.f), 0.f },
	{ TEXT("Cafe"), AltBox(33.f, -30.f, 51.f, -1.f), AWCWorld::City(41.96f, -8.4f), WCOrte::G(-335.f, 276.f), 0.f },
	{ TEXT("Markt"), AltBox(-37.f, 52.f, -19.f, 80.f), AWCWorld::City(-28.f, 56.4f), WCOrte::G(-450.f, 276.f), 180.f },
	{ TEXT("Willow Motors"), AltBox(-135.f, -47.f, -93.f, -1.f), AWCWorld::City(-113.97f, -8.4f), WCOrte::G(-530.f, 276.f), 0.f },
	{ TEXT("Box-Arena"), FBox2D(FVector2D(0.f, -700.f), FVector2D(6000.f, 5000.f)), FVector(3000.f, 0.f, 0.f), WCOrte::G(3480.f, -110.f, 25.3f), 0.f },
};

bool WCOrte::Aktiv()
{
	static TWeakObjectPtr<UWorld> Last; static bool bG = false;
	UWorld* W = GWorld.GetReference();
	if (W != Last.Get()) { Last = W; bG = W && W->GetMapName().Contains(TEXT("Greyford_Leicht")); }
	return bG;
}

const FWCOrtPlatz& WCOrte::Platz(int32 i) { return GPlaetze[FMath::Clamp(i, 0, Anzahl - 1)]; }

FTransform WCOrte::Transform(int32 i)
{
	const FWCOrtPlatz& P = Platz(i); const FRotator R(0.f, P.Yaw, 0.f);
	return FTransform(R, P.B - R.RotateVector(P.A));
}

int32 WCOrte::Finde(const FVector& Alt)
{
	for (int32 i = 0; i < Anzahl; ++i) { if (GPlaetze[i].Alt.IsInside(FVector2D(Alt.X, Alt.Y))) { return i; } }
	return -1;
}

FVector WCOrte::Map(const FVector& P)
{
	if (!Aktiv()) { return P; }
	const int32 i = Finde(P);
	return i < 0 ? P : Transform(i).TransformPosition(P);
}

float WCOrte::MapYaw(const FVector& P, float Yaw)
{
	if (!Aktiv()) { return Yaw; }
	const int32 i = Finde(P);
	return i < 0 ? Yaw : Yaw + GPlaetze[i].Yaw;
}

const FWCHouse& WCOrte::House(int32 Which)
{
	const FWCHouse& H = AWCWorld::House(Which);
	if (!Aktiv()) { return H; }
	static FWCHouse M[3]; const int32 k = FMath::Clamp(Which, 0, 2);
	const int32 i = Finde(H.O);
	M[k] = H;
	if (i >= 0) { M[k].O = Map(H.O); if (FMath::Abs(FMath::Abs(GPlaetze[i].Yaw) - 180.f) < 1.f) { M[k].bTurned = !H.bTurned; } }
	return M[k];
}

AWCWorld* WCOrte::Haupt(const UWorld* W)
{
	if (!W) { return nullptr; }
	AWCWorld* Any = nullptr;
	for (TActorIterator<AWCWorld> It(const_cast<UWorld*>(W)); It; ++It)
	{
		if (It->IsA<AWCGreyford>()) { return *It; }
		if (!It->IsA<AWCOrt>() && !Any) { Any = *It; }
	}
	return Any;
}

FTransform WCOrte::Spawn(const AWCWorld* Haupt)
{
	if (Aktiv()) { return FTransform(FRotator(0.f, 180.f, 0.f), MapCity(-24.f, -8.4f, 0.17f) + FVector(0.f, 0.f, 100.f)); }
	return Haupt ? Haupt->GetSpawnTransform() : FTransform::Identity;
}
