// Willow City: Gegner (Testversion). Rote Figur mit Zahl auf der Brust:
// 1 Beisser (schnell, schwach, springt an und beisst: Blutung), 2 Schlaeger (schlaegt, beisst ab und zu),
// 3 Werfer (stark, langsam, packt den Spieler und schmeisst ihn). Der Server steuert, Mitspieler sehen Kopien.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WCGegner.generated.h"

class AWillow_CityCharacter;

UCLASS()
class WILLOW_CITY_API AWCGegner : public ACharacter
{
	GENERATED_BODY()

public:
	AWCGegner();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 1, 2 oder 3 (vor dem Spawn setzen) */
	UPROPERTY(ReplicatedUsing=OnRep_Kind) uint8 Kind = 1;
	int32 Slot = 0;
	/** ruht, bis jemand naeher als das kommt (0 = greift sofort an) */
	float WakeRadius = 0.f;
	bool IsDead() const { return bDead; }
	float GetHealth() const { return Health; }
	const FString& GetLast() const { return Last; }

protected:
	enum class EDo : uint8 { Chase, Windup, Lunge, Hold, Recover, Stagger };
	UFUNCTION() void OnRep_Kind();
	UFUNCTION() void OnRep_Dead();
	UFUNCTION(NetMulticast, Unreliable) void MultiAnim(uint8 What);
	void Play(const TCHAR* Seq, float Rate, float Start = 0.f);
	/** Bewegungen per Code auf einer Kopie der Figur: Biss, Schlag, Packen, Werfen, Zucken */
	void ApplyFx(float Dt);
	UPROPERTY(Transient) TObjectPtr<class UPoseableMeshComponent> Pose;
	uint8 Fx = 0; float FxT = 0.f, TwT = 0.f, TwWait = 1.f, Rnd = 0.f; FVector TwA = FVector::ZeroVector, TwB = FVector::ZeroVector;
	void SetDo(EDo D, float Time) { Do = D; DoT = Time; }
	AWillow_CityCharacter* Nearest() const;

	UPROPERTY(ReplicatedUsing=OnRep_Dead) bool bDead = false;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UTextRenderComponent> Number;
	EDo Do = EDo::Chase; float DoT = 0.f, Cool = 0.f, Seek = 0.f, Stuck = 0.f, Health = 60.f, MaxHealth = 60.f, Speed = 300.f, Base = 1.f;
	uint8 Att = 0; int32 Count = 0;
	FString Last;
	TWeakObjectPtr<AWillow_CityCharacter> Target;
	FVector LastPos = FVector::ZeroVector;
};
