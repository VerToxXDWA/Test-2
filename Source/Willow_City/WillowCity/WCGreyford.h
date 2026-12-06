// Willow City auf Enes' Greyford-Karte: die Hauptwelt. Himmel, Tag und Nacht, Wetter-Licht, Zerstoerung der Stadt,
// Verkehr auf Greyfords Strassen, Passanten auf den Gehwegen, Enes' Autos am Strassenrand und die USB-Sticks.
// Liegt bei (-2100, 12900, 0): dann sind City(x, y) dieses Actors genau Greyfords Blender-Meter (Daten in greyford.txt).
// Die Gebaeude selbst sind AWCOrt-Actors in der Karte.

#pragma once

#include "CoreMinimal.h"
#include "WCWorld.h"
#include "WCGreyford.generated.h"

UCLASS()
class WILLOW_CITY_API AWCGreyford : public AWCWorld
{
	GENERATED_BODY()

public:
	AWCGreyford();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Zeilen aus Content/WillowCity/LandData/greyford.txt (einmal gelesen) */
	static const TArray<FString>& Daten();

private:
	void AutosParken();
	void Passanten();
	void Sticks();
	bool bSticks = false;
};
