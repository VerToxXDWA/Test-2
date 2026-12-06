// Willow City auf Enes' Greyford-Karte (L_Greyford_Leicht, im Spiel heisst die Stadt weiter "Willow City"):
// W.C.P.D., Cafe, Markt, Willow Motors und die Box-Arena stehen dort an neuen Plaetzen. Der ganze Code rechnet weiter
// in den alten Willow-Koordinaten; Map() verschiebt einen Punkt aus einem dieser Orte an seinen neuen Platz.
// In der alten Willow-Karte (Sicherung) aendert Map() nichts.

#pragma once

#include "CoreMinimal.h"
#include "WCWorld.h"

class UWorld;

struct FWCOrtPlatz
{
	const TCHAR* Name;
	/** Bereich in alten Willow-Unreal-Koordinaten (cm) */
	FBox2D Alt;
	/** Bezugspunkt alt (Willow, Unreal) und neu (Greyford, Unreal), Drehung in Unreal-Grad */
	FVector A, B;
	float Yaw;
};

namespace WCOrte
{
	enum { Wcpd = 0, Cafe = 1, Markt = 2, Motors = 3, Arena = 4, Anzahl = 5 };
	/** Greyford-Blender-Meter -> Unreal (wie beim Import der Karte) */
	inline FVector G(float X, float Y, float Z = 0.f) { return FVector(-62100.f + X * 100.f, 12900.f - Y * 100.f, Z * 100.f); }
	/** Unreal -> Greyford-Blender-Meter (nur X/Y) */
	inline FVector2D ToG(const FVector& V) { return FVector2D((V.X + 62100.f) / 100.f, (12900.f - V.Y) / 100.f); }
	/** Laeuft gerade Willow City auf der Greyford-Karte? */
	WILLOW_CITY_API bool Aktiv();
	WILLOW_CITY_API const FWCOrtPlatz& Platz(int32 i);
	/** Willow-Koordinaten des Orts i -> Greyford */
	WILLOW_CITY_API FTransform Transform(int32 i);
	/** In welchem Ort liegt ein alter Willow-Punkt? -1 = in keinem */
	WILLOW_CITY_API int32 Finde(const FVector& Alt);
	/** Alter Willow-Punkt -> Platz in der aktuellen Karte (unveraendert, wenn nicht Greyford oder in keinem Ort) */
	WILLOW_CITY_API FVector Map(const FVector& P);
	WILLOW_CITY_API float MapYaw(const FVector& P, float Yaw);
	inline FVector MapCity(float X, float Y, float Z = 0.f) { return Map(AWCWorld::City(X, Y, Z)); }
	/** Wache (1), Cafe (0), Markt (2) an ihrem aktuellen Platz (180-Grad-Drehung = umgedreht) */
	WILLOW_CITY_API const FWCHouse& House(int32 Which);
	/** Die Welt mit Himmel, Tag und Zerstoerung (nicht einer der verschobenen Orte) */
	WILLOW_CITY_API AWCWorld* Haupt(const UWorld* W);
	/** Startplatz der Spieler (Gehweg vor der Wache) */
	WILLOW_CITY_API FTransform Spawn(const AWCWorld* Haupt);
}
