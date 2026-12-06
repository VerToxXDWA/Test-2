// Willow City: Autoverkehr. Der Server faehrt die Wagen rechts durch das Strassennetz, biegt an Kreuzungen zufaellig ab,
// haelt vor Spielern, Figuren und anderen Wagen. Weit weg vom Spieler werden sie anderswo neu eingesetzt.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCTraffic.generated.h"

UCLASS()
class WILLOW_CITY_API AWCTrafficCar : public AActor
{
	GENERATED_BODY()
public:
	AWCTrafficCar();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** 0 Streifenwagen, 1.. Zivilfarben */
	UPROPERTY(Replicated) uint8 Skin = 1;
	UPROPERTY(Replicated) FVector_NetQuantize10 NetPos;
	UPROPERTY(Replicated) float NetYaw = 0.f;
	float Speed = 0.f, Cruise = 1000.f, FarT = 0.f, StuckT = 0.f;
	int32 NX = 0, NY = 0, Dir = 0;        // naechste Kreuzung und Fahrtrichtung (0 +X, 1 +Y, 2 -X, 3 -Y)
	int32 Net = 0;                         // Strassennetz: 0 alte Innenstadt, 1 Downtown
	bool bTurn = false; int32 OutDir = 0; float S = 0.f, Len = 1.f;
	FVector A = FVector::ZeroVector, B = FVector::ZeroVector, C = FVector::ZeroVector;
	float HalfZ = 70.f;
	float Driven = 0.f; int32 Turns = 0;
	float HalfL = 230.f, WheelA = 0.f, LastYaw = 0.f;
	FVector LastPos = FVector::ZeroVector;
	bool bLit = false;
	/** Leuchten fuer alle sichtbar (UWCAutoLicht-Bits): Licht bei Dunkelheit, Bremslicht, Blinker vor dem Abbiegen */
	UPROPERTY(Replicated) uint8 Licht = 0;
	/** schon vor der Kreuzung gewuerfelte Richtung (zum Blinken), -1 noch offen */
	int32 NextOut = -1;
	UPROPERTY(Transient) TObjectPtr<class UWCAutoLicht> Lamp;
	UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Wheels;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UBoxComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Mesh;
	void Place(const FVector& P, float Yaw);
};

UCLASS()
class WILLOW_CITY_API AWCTraffic : public AActor
{
	GENERATED_BODY()
public:
	AWCTraffic();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	/** Anzahl Wagen: Rechner / Handy */
	UPROPERTY(EditAnywhere, Category="Willow") int32 NumCars = 16;
	UPROPERTY(EditAnywhere, Category="Willow") int32 NumCarsMobile = 9;
	TArray<TWeakObjectPtr<AWCTrafficCar>> Cars;
private:
	static FVector DirV(int32 D) { return D == 0 ? FVector(1, 0, 0) : D == 1 ? FVector(0, 1, 0) : D == 2 ? FVector(-1, 0, 0) : FVector(0, -1, 0); }
	static FVector RightV(int32 D) { const FVector F = DirV(D); return FVector(-F.Y, F.X, 0); }
	static FVector Cross(int32 Net, int32 X, int32 Y);
	static bool Valid(int32 Net, int32 X, int32 Y);
	void StartLine(AWCTrafficCar& K, const FVector* From);
	bool Spawn(AWCTrafficCar& K, float MinD, float MaxD);
	void Drive(AWCTrafficCar& K, float Dt);
	TMap<int32, TWeakObjectPtr<AWCTrafficCar>> Lock;
	float LogT = 0.f, DunkelT = 0.f;
	bool bDunkel = false;
	int32 RollOut(const AWCTrafficCar& K) const;
};
