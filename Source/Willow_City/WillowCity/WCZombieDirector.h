// Willow City: Zombie-Wellen in der Arena-Halle (nur auf dem Server).
// Anzahl = min((3 + Welle*2) * (1 + (Spieler-1)/2), 30); naechste Welle 3,5 s nach der letzten, erste nach 2,5 s.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCZombieDirector.generated.h"

class AWCZombie;

UCLASS()
class WILLOW_CITY_API AWCZombieDirector : public AActor
{
	GENERATED_BODY()

public:
	AWCZombieDirector();
	virtual void Tick(float DeltaSeconds) override;

	void StartWaves();
	void StopAndClear();

	/** Halle (Innenmasse) */
	FBox Area = FBox(FVector(1260.f, 1460.f, 20.f), FVector(4740.f, 4140.f, 20.f));

protected:
	void SpawnWave();
	TArray<TWeakObjectPtr<AWCZombie>> Alive;
	float Timer = 0.f;
	bool bRunning = false;
	bool bWaitingForNext = false;
};
