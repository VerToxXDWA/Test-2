// Willow City: viele gleiche Teile (Baeume, parkende Autos der Meshy-Welt Greyford) als Instanzen eines Modells.
// Spart Zeichenaufrufe und Speicher; mit LODs und Sichtweite laeuft das auch auf dem iPhone. Die Orte kommen aus Tools/import_greyford_leicht.py.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCInstanzen.generated.h"

UCLASS()
class WILLOW_CITY_API AWCInstanzen : public AActor
{
	GENERATED_BODY()

public:
	AWCInstanzen();
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WC") TObjectPtr<class UStaticMesh> Mesh;
	/** Orte in Weltkoordinaten */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WC") TArray<FTransform> Orte;
	/** ab hier ausgeblendet (cm), 0 = immer */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WC") float Sichtweite = 150000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WC") bool bKollision = false;

	/** Instanzen neu setzen (nach dem Aendern von Mesh/Orte) */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "WC") void Aufbauen();

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UHierarchicalInstancedStaticMeshComponent> H;
};
