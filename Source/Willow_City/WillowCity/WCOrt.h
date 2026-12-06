// Willow City auf Greyford: eines der umgezogenen Gebaeude (W.C.P.D., Cafe, Markt, Willow Motors, Box-Arena).
// Baut mit denselben Bau-Funktionen wie die alte Stadt (in alten Willow-Koordinaten); die Actor-Lage (WCOrte::Transform)
// setzt das Ganze an den neuen Platz. Tueren, Figuren, Waffen und Licht wie in der alten Stadt.

#pragma once

#include "CoreMinimal.h"
#include "WCWorld.h"
#include "WCOrt.generated.h"

UCLASS()
class WILLOW_CITY_API AWCOrt : public AWCWorld
{
	GENERATED_BODY()

public:
	/** 0 W.C.P.D., 1 Cafe, 2 Markt, 3 Willow Motors, 4 Box-Arena */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow")
	int32 Art = 0;

	/** Wohin der Ort gehoert (fuer das Einsetz-Skript) */
	UFUNCTION(BlueprintCallable, Category="Willow")
	static FTransform OrtTransform(int32 InArt);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Bauen();
	void OrtLichter(float Dt);
	float TagUhr = 0.f;
};
