// Willow City: Kampf in der Boxarena. Drei Runden Gegner (Zahlen 1 bis 3), der Server steuert.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCKampf.generated.h"

class AWCGegner;

UCLASS()
class WILLOW_CITY_API AWCKampf : public AActor
{
	GENERATED_BODY()
public:
	AWCKampf();
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	static AWCKampf* Get(UWorld* World, bool bCreate);
	void Start();
	void Reset_();
	bool IsRunning() const { return Round > 0 && !bWon; }
	bool IsWon() const { return bWon; }
	UPROPERTY(Replicated) int32 Round = 0;
	UPROPERTY(Replicated) int32 Left = 0;
	UPROPERTY(Replicated) bool bWon = false;
	static AWCGegner* Spawn(UWorld* World, int32 Kind, const FVector& At, float Yaw, int32 Slot, float Wake = 0.f);
private:
	void SpawnRound();
	TArray<TWeakObjectPtr<AWCGegner>> Alive;
	float Wait = 0.f;
};
