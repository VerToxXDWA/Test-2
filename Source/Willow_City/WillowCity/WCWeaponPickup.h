// Willow City: eine Waffe zum Aufheben (M4 im Kofferraum des Streifenwagens und im Arsenal der Wache).
// Aufheben mit E / Hand-Knopf. Hat man die M4 schon, wird nur Munition aufgefuellt.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCWeaponPickup.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

UCLASS()
class WILLOW_CITY_API AWCWeaponPickup : public AActor
{
	GENERATED_BODY()

public:
	AWCWeaponPickup();
	virtual void BeginPlay() override;

	/** Lokal: die Waffe wurde genommen (Modell ausblenden) */
	void MarkTaken();
	bool IsTaken() const { return bTaken; }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Welcher Gegenstand (siehe WCItems.h) */
	UPROPERTY(Replicated, EditAnywhere, Category="Willow")
	FName ItemId = TEXT("M4");

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Grab;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	bool bTaken = false;
};
