// Willow City: Zombie (Sprinter, Laeufer, Brueller, Boss "Mister C."). Server steuert, Clients sehen Kopien.
// Standard-Figur mit kranker, grau-gruener Haut und zerrissener Kleidung, schlurfend, umzingelt den Spieler.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WCZombie.generated.h"

UENUM()
enum class EWCZombieType : uint8 { Sprinter, Laeufer, Brueller, Boss };

UCLASS()
class WILLOW_CITY_API AWCZombie : public ACharacter
{
	GENERATED_BODY()

public:
	AWCZombie();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Vor dem Spawn setzen */
	UPROPERTY(Replicated) EWCZombieType Type = EWCZombieType::Laeufer;
	/** Platz im Kreis um den Spieler (verteilt die Zombies) */
	int32 Slot = 0;

	bool IsDead() const { return bDead; }

protected:
	void ApplyType();
	void Die();
	UFUNCTION() void OnRep_Dead();

	UPROPERTY(ReplicatedUsing=OnRep_Dead) bool bDead = false;
	float Health = 4.f;
	float Damage = 10.f;
	float AttackCooldown = 0.f;
	float HitFlash = 0.f;
	float RepathTimer = 0.f;
	TWeakObjectPtr<APawn> Target;
};
