// Willow City: Wegenetz und Plaetze fuer die Figuren (Beamte, Passanten). Alle Punkte stammen aus dem Lauftest.
// Nichts ist gescriptet: wer wann was tut, wuerfelt jede Figur selbst (siehe AWCNpc::Think).
#pragma once
#include "CoreMinimal.h"

enum : uint8 { WCA_Wcpd = 1, WCA_Cafe = 2, WCA_Markt = 4, WCA_Street = 8 };
struct FWCLifeNode { FVector P; uint8 Area; TArray<int32> L; bool bPass = false; /* Tuer, Treppe, Durchgang: hier bleibt niemand stehen */ };
/** Sitzplatz: Standort der sitzenden Figur (Kapselmitte), Blickrichtung, Knoten zum Aufstehen */
struct FWCLifeSeat { FVector Sit; float Yaw; int32 Node; bool bDesk; };

class FWCLife
{
public:
	static const FWCLife& Get();
	TArray<FWCLifeNode> Nodes;
	TArray<FWCLifeSeat> Seats;
	TArray<int32> Files, Coffee, Toilet, Shop;
	TArray<float> FilesYaw; float CoffeeYaw = 0.f;
	int32 Nearest(const FVector& P, uint8 Areas = 255) const;
	int32 RandomNode(uint8 Areas) const;
	bool Path(int32 A, int32 B, TArray<FVector>& Out) const;
private:
	explicit FWCLife(bool bGreyford);
	void Greyford();
	TMap<FName, int32> Names;
	int32 Add(FName N, const FVector& P, uint8 Area);
	void Link(std::initializer_list<FName> Chain);
};
