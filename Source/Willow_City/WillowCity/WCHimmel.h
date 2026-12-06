// Willow City: nur Himmel, Licht, Nebel und Bild (Tag und Nacht mit Daemmerung, Sterne, Wolken) fuer eigene Karten
// wie Enes' Meshy-Welt "Greyford". Baut keine Stadt und setzt keine Figuren, Autos oder Sticks.

#pragma once

#include "CoreMinimal.h"
#include "WCWorld.h"
#include "WCHimmel.generated.h"

UCLASS()
class WILLOW_CITY_API AWCHimmel : public AWCWorld
{
	GENERATED_BODY()

public:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
};
