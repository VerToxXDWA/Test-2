// Willow City: einfache Figur (Beamte/Personal) mit Standard-Aussehen (Manny/Quinn aus der Vorlage).
// Steht mit Leerlauf-Animation herum oder geht langsam zwischen zwei Punkten hin und her. Keine schwere KI.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WCNpc.generated.h"

/** Was die Figur gerade sichtbar tut */
UENUM()
enum class EWCAct : uint8 { Idle, Walk, Type, Talk, Reach, Drink };

UCLASS()
class WILLOW_CITY_API AWCNpc : public ACharacter
{
	GENERATED_BODY()

public:
	AWCNpc();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Zweiter Punkt fuer den Rundgang (Null = steht nur) */
	UPROPERTY(EditAnywhere, Category="Willow")
	FVector PatrolTarget = FVector::ZeroVector;

	/** Sitzt auf einem Stuhl (eigene Sitzpose, keine Animation noetig) */
	UPROPERTY(ReplicatedUsing=OnRep_Sit, EditAnywhere, Category="Willow")
	bool bSitting = false;

	/** Ansprechbar fuer die Story (z. B. CHEF, MILLER, KOLLEGIN); leer = nicht ansprechbar */
	UPROPERTY(Replicated, EditAnywhere, Category="Willow")
	FName TalkId;

	/** Zu einem Punkt gehen (fuer Szenen); bVanish = am Ziel verschwinden */
	void WalkTo(const FVector& Where, bool bVanish);
	bool HasArrived() const { return bArrived; }
	/** Ueber Zwischenpunkte gehen (um Ring, Tribuene und Waende herum); bVanish = am letzten Punkt verschwinden */
	void WalkRoute(const TArray<FVector>& Points, bool bVanish);

	// ----- Eigenes Leben (nicht gescriptet): jede Figur wuerfelt selbst, was sie als Naechstes tut -----
	/** 0 = aus, 1 = Beamter (W.C.P.D.), 2 = Passant */
	UPROPERTY(Replicated)
	uint8 Life = 0;
	bool IsWalkingLife() const { return Life > 0 && Act == EWCAct::Walk; }
	EWCAct GetAct() const { return Act; }
	uint8 GetCarry() const { return Carry; }
	bool IsFree() const { return Life > 0 && Act != EWCAct::Walk && !Partner.IsValid() && Act != EWCAct::Reach; }
	/** Server: jemand spricht diese Figur an */
	void BeTalkedTo(AWCNpc* From, float Seconds);
	FVector GetFoot() const { return Foot; }

	/** 0 = Manny, 1 = Quinn */
	UPROPERTY(Replicated, EditAnywhere, Category="Willow")
	int32 Variant = 0;

protected:
	UFUNCTION() void OnRep_Sit();
	UFUNCTION() void OnRep_Act();
	UPROPERTY(ReplicatedUsing=OnRep_Act) EWCAct Act = EWCAct::Idle;
	/** 0 nichts, 1 Akte, 2 Becher (beides aus Enes' W.C.P.D.-Modell) */
	UPROPERTY(ReplicatedUsing=OnRep_Act) uint8 Carry = 0;
	UPROPERTY(Replicated) FVector_NetQuantize10 NetPos;
	UPROPERTY(Replicated) float NetYaw = 0.f;
	void LifeBegin();
	void LifeTick(float Dt);
	void LifeVisual(float Dt);
	void Think();
	void Arrive();
	void GoNode(int32 Node, uint8 Plan);
	void StandUp();
	void SitDown();
	void SetAct(EWCAct A, float Seconds);
	bool Blocked(const FVector& Dir) const;
	UPROPERTY(Transient) TObjectPtr<class UPoseableMeshComponent> GestBody;
	UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Prop;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> WalkAnim;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> IdleAnim;
	TWeakObjectPtr<AWCNpc> Partner;
	TArray<FVector> Way;
	FVector Foot = FVector::ZeroVector;
	float Yaw = 0.f, WantYaw = 0.f, ActT = 0.f, SpeedL = 130.f, BlockT = 0.f, GhostT = 0.f, Lane = 14.f, AnimT = 0.f;
	int32 Node = 0, GoalNode = 0, Seat = INDEX_NONE, HomeNode = 0;
	float HomeYaw = 0.f;
	uint8 Plan = 0, LastPlan = 0;
	bool bOverlay = false, bAnimWalk = false, bAnimInit = false, bBlk = false, bLetPass = false;
	float PushT = 0.f;
	void ApplySitPose();
	UPROPERTY(Transient) TObjectPtr<class UPoseableMeshComponent> SitBody;
	int32 SitFrames = 0;
	FVector Home = FVector::ZeroVector;
	FVector WalkTarget = FVector::ZeroVector;
	bool bWalking = false;
	bool bArrived = false;
	bool bVanishAtTarget = false;
	bool bToTarget = true;
	float WaitTime = 0.f;
	TArray<FVector> Route;
	FVector StuckCheckPos = FVector::ZeroVector;
	float StuckTime = 0.f;
};
