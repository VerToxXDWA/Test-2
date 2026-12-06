// Willow City: ein kleiner USB-Stick mit einer Story-Datei. Klein, ohne Leuchtrahmen, nur eine schwach blinkende LED.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCUsbStick.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;

UCLASS()
class WILLOW_CITY_API AWCUsbStick : public AActor
{
	GENERATED_BODY()

public:
	AWCUsbStick();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Nur auf dem Server: Stick wird aufgehoben */
	void Collect(APawn* ByPawn);

	/** Was auf dem Stick gespeichert ist (wird beim Finden angezeigt) */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category="Willow")
	FString FileText;

	/** Farbe des Gehaeuses (0..3) */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category="Willow")
	int32 ColorIndex = 0;

	/** Sekunden zwischen zwei LED-Blinkern */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow")
	float BlinkInterval = 4.f;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Grab;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Plug;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Led;

	float BlinkClock = 0.f;
};
