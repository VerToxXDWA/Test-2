// Willow City: Verkehr auf den Landstrassen. Wenige Autos, schneller als in der Stadt, fahren rechts auf den Strassenlinien
// aus land.txt hin und her (gewendet wird nur, wo es keiner sieht). Wo eine Strasse an eine andere stoesst, biegen sie ab (mit Blinker). Der Server steuert, Mitspieler sehen AWCTrafficCar-Kopien.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCLandVerkehr.generated.h"

class AWCTrafficCar;

struct FWCLandRoad { FString Name; TArray<FVector> P; TArray<float> S; float Len = 0.f; bool bStadt = false; };

UCLASS()
class WILLOW_CITY_API AWCLandVerkehr : public AActor
{
	GENERATED_BODY()
public:
	AWCLandVerkehr();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	/** Strassenlinien in Unreal-Koordinaten (cm) */
	static const TArray<FWCLandRoad>& Roads();
	/** Punkt und Richtung auf einer Strasse bei Weg S (cm), Versatz nach rechts (cm, in Fahrtrichtung Dir) */
	static FVector At(const FWCLandRoad& R, float S, float Dir, float Right, FVector* Fwd = nullptr);
	struct FCar { TWeakObjectPtr<AWCTrafficCar> A; int32 Road = 0; float S = 0.f, Dir = 1.f, V = 0.f, Cruise = 2400.f, Wait = 0.f;
		/** Abbiegen an Kreuzungen: naechste Strasse (-1 keine), Einstieg, Richtung, Blinker (0 keiner, 1 links, 2 rechts), weicher Uebergang */
		int32 Next = -1; float NS = 0.f, NDir = 1.f; uint8 BSide = 0; FVector Off = FVector::ZeroVector; float OffYaw = 0.f; };
	TArray<FCar> Cars;
	UPROPERTY(EditAnywhere, Category="Willow") int32 NumCars = 8;
	UPROPERTY(EditAnywhere, Category="Willow") int32 NumCarsMobile = 4;
	/** Greyford-Karte: Stadt- und Landstrassen zusammen */
	UPROPERTY(EditAnywhere, Category="Willow") int32 NumCarsGreyford = 22;
	UPROPERTY(EditAnywhere, Category="Willow") int32 NumCarsMobileGreyford = 10;
	static int32 PickRoad(int32 Seed);
private:
	float LogT = 0.f;
};
