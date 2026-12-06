// Willow City: fahrbare Autos (Streifenwagen und Enes' Modelle, Werte in WCAutos.h): Anzug, Bremse und Haftung je Wagen.
// W/S bzw. Pfeiltasten (oder Touch-Joystick), A/D lenken, Leertaste Handbremse, E aussteigen.
// Gefahren wird auf dem Server, Clients schicken nur Gas/Lenkung.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "WCCar.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class AWillow_CityCharacter;

UCLASS()
class WILLOW_CITY_API AWCCar : public APawn
{
	GENERATED_BODY()

public:
	AWCCar();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server: Fahrer steigt ein / aus */
	void Enter(AWillow_CityCharacter* Who);
	void ExitCar();
	bool HasDriver() const { return Driver.IsValid(); }

	/** Touch-Joystick (von der Anzeige gesetzt) */
	FVector2D TouchInput = FVector2D::ZeroVector;
	float GetSpeedKmh() const { return (HasAuthority() ? FMath::Abs(Speed) : SeenSpeed) * 0.036f; }
	/** Nummer in WCAutos() */
	UPROPERTY(ReplicatedUsing=OnRep_Model) uint8 Model = 0;
	UPROPERTY(Replicated) float NetSteer = 0.f;
	/** eigener Abgleich: Unreal schickt Bewegungen nicht an den, der selbst faehrt */
	UPROPERTY(Replicated) FVector_NetQuantize10 NetLoc;
	UPROPERTY(Replicated) float NetYaw = 0.f;
	UPROPERTY(Replicated) float NetSpeed = 0.f;
	float SinceNet = 0.f; FVector LastNet = FVector::ZeroVector;
	UFUNCTION() void OnRep_Model() { ApplyModel(); }
	void ApplyModel();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	const TCHAR* GetCarName() const;
	/** einmal auf den Boden setzen */
	void Settle();
	float HalfL = 260.f, HalfW = 95.f;
	bool bLit = false;
	UStaticMeshComponent* GetMesh() const { return Mesh; }
	/** Aussteigen (auch von der Touch-Anzeige) */
	void RequestExit() { if (HasAuthority()) { ExitCar(); } else { ServerExit(); } }
	/** Touch: Handbremse-Knopf; Umsehen mit dem Finger (Kamera dreht sich um den Wagen und kehrt langsam zurueck) */
	bool bTouchHand = false;
	void AddLook(float DYaw, float DPitch);
	/** Licht fuer alle sichtbar: Bit 0-1 Scheinwerfer (0 aus, 1 Abblendlicht, 2 Fernlicht), Bit 2 Nebelscheinwerfer, Bit 3 Sirene/Blaulicht,
	 *  Bit 4 Blinker links, Bit 5 Blinker rechts, Bit 6 Warnblinker */
	UPROPERTY(ReplicatedUsing=OnRep_Lamps) uint8 Lamps = 0;
	UFUNCTION() void OnRep_Lamps() { ApplyLamps(); }
	void SetLamps(uint8 L);
	bool IsPolice() const { return Model == 0; }
	void CycleLights() { SetLamps((Lamps & ~3) | (((Lamps & 3) + 1) % 3)); }
	void ToggleFog() { SetLamps(Lamps ^ 4); }
	void ToggleSiren() { if (IsPolice()) { SetLamps(Lamps ^ 8); } }
	/** Blinker (Q links, R rechts, H Warnblinker; auch Touch); gehen nach dem Abbiegen von selbst aus */
	void BlinkLeft() { SetLamps((Lamps & ~32) ^ 16); }
	void BlinkRight() { SetLamps((Lamps & ~16) ^ 32); }
	void ToggleHazard() { SetLamps(Lamps ^ 64); }
	/** was die Leuchten am Modell gerade zeigen (UWCAutoLicht-Bits, vom Server) */
	UPROPERTY(Replicated) uint8 NetLicht = 0;

protected:
	UFUNCTION(Server, Unreliable) void ServerInput(float InThrottle, float InSteer, bool bInBrake);
	UFUNCTION(Server, Reliable) void ServerExit();
	UFUNCTION(Server, Reliable) void ServerLamps(uint8 L);
	void ApplyLamps();
	/** echte Lichtquellen nur am eigenen Wagen (Scheinwerfer, Nebel); Blaulicht bei jedem Streifenwagen mit Sirene */
	UPROPERTY(Transient) TArray<TObjectPtr<class USpotLightComponent>> Heads;
	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> Blues;
	float LookYaw = 0.f, LookPitch = 0.f, LookIdle = 0.f, SirenT = 0.f;
	bool bHeadsLocal = false;
	/** Leuchten am Modell (fuer alle sichtbar, keine Lichtquellen) */
	UPROPERTY(Transient) TObjectPtr<class UWCAutoLicht> Licht;
	/** Server: Blinker beim Abbiegen, Licht bei Dunkelheit */
	float SteerHold = 0.f, StraightT = 0.f, DunkelT = 0.f; int8 AutoBlink = 0; bool bBlinkTurned = false, bDunkel = false, bAutoHead = false, bHadDriver = false;
	void TickLicht(float Dt);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Cam;

	TWeakObjectPtr<AWillow_CityCharacter> Driver;
	float Throttle = 0.f, Steer = 0.f;
	bool bBrake = false;
	float Speed = 0.f;
	float HalfHeight = 70.f;
	/** seitliches Rutschen (cm/s), Lenkeinschlag (Grad), Anzeige */
	float Slide = 0.f, SteerDeg = 0.f, WheelA = 0.f, SeenSpeed = 0.f, LeanP = 0.f, LeanR = 0.f, LastSpeed = 0.f;
	/** Karosserie schwebt so hoch ueber dem Boden (Bodenfreiheit der Kollision); Neigung am Hang; Grundlage des Modells */
	static constexpr float Clear = 48.f;
	float SlopeP = 0.f, SlopeR = 0.f; FVector MeshBase = FVector::ZeroVector;
	FVector LastPos = FVector::ZeroVector;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	void TickLook(float Dt);
};
