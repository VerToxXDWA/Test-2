// Willow City: eine Tuer, die man mit E (bzw. dem Hand-Knopf auf dem iPhone) oeffnet und schliesst.
// Die Tuer dreht sich weich um ihr Scharnier (~0,4 s) und hat Kollision. Im Koop synchron.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCDoor.generated.h"

class UStaticMeshComponent;

UCLASS()
class WILLOW_CITY_API AWCDoor : public AActor
{
	GENERATED_BODY()

public:
	AWCDoor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Nur auf dem Server: auf/zu */
	void Toggle();

	bool IsOpen() const { return bOpen; }
	/** Kurz wackeln (jemand haemmert von innen) */
	void Shake() { ShakeTime = 0.35f; }

	/** Breite, Hoehe, Dicke in cm (vor BeginPlay setzen) */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category="Willow")
	FVector DoorSize = FVector(110.f, 6.f, 220.f);

	/** 0 = Holz, 1 = Glas mit Metallrahmen */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category="Willow")
	int32 Style = 0;

	/** Oeffnungswinkel (Vorzeichen = Richtung) */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category="Willow")
	float OpenAngle = 95.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow")
	float SwingTime = 0.4f;

	/** Klappe: dreht nach oben (Kofferraum) statt zur Seite */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category="Willow")
	bool bLid = false;

	/** Eigenes Tuerblatt-Modell (Scharnier im Ursprung, Blatt entlang +X); leer = Standardtuer */
	UPROPERTY(Replicated)
	FString MeshPath;

	UPROPERTY(Replicated)
	float MeshScale = 1.f;

protected:
	void ApplyShape();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Replicated) bool bOpen = false;
	float Alpha = 0.f; // 0 = zu, 1 = offen
	float InitialYaw = 0.f;
	float InitialPitch = 0.f;
	float ShakeTime = 0.f;
};
