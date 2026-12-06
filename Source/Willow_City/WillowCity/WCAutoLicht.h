// Willow City: Autolichter fuer alle Wagen, nur als Leuchten (keine Lichtquellen, billig fuers iPhone):
// Abblend- und Fernlicht, Ruecklicht, Bremslicht, Rueckfahrlicht, Blinker links/rechts (Warnblinker = beide), Nebelscheinwerfer.
// Je Modell ein duennes Leuchten-Modell SM_AutoLampe_<Key> (Tools/blender/make_autolampen.py), das genau auf den echten Lampen liegt
// (Form und Lage aus Enes' Original-Modellen); ausgeschaltet ist es unsichtbar, das Auto selbst bleibt unveraendert.
// Fuer Modelle ohne Leuchten-Modell (Streifenwagen) kleine leuchtende Punkte wie bisher.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "WCAutoLicht.generated.h"

UCLASS()
class WILLOW_CITY_API UWCAutoLicht : public USceneComponent
{
	GENERATED_BODY()

public:
	enum : uint8 { Abblend = 1, Fern = 2, Nebel = 4, Bremse = 8, Rueck = 16, BlinkL = 32, BlinkR = 64, Stand = 128 };

	/** Leuchten an die Karosserie haengen (Lage aus den Massen des Modells); bei neuem Modell erneut aufrufen */
	static UWCAutoLicht* Ensure(UWCAutoLicht* Old, AActor* Owner, UStaticMeshComponent* BodyMesh, float CullDist);
	/** Zustand setzen (Bits oben); Blinken laeuft nach Serverzeit, im Koop gleich */
	void Set(uint8 Bits);
	/** dunkel genug fuer Licht: Nacht, Daemmerung, Nebel oder Regen */
	static bool Dunkel(const UWorld* World);
	/** Blink-Takt (an/aus) nach Serverzeit */
	static bool BlinkPhase(const UWorld* World);

	UPROPERTY(Transient) TObjectPtr<class UStaticMesh> Src;

protected:
	UPROPERTY(Transient) TArray<TObjectPtr<class UInstancedStaticMeshComponent>> G;
	/** echte Lampenformen (Slots Head, RotL, RotR, BlinkVL, BlinkVR, BlinkHL, BlinkHR, Rueck) */
	UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Form;
	int32 SlotIdx[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
	bool bHat[8] = {};
	uint8 Look[8] = { 255, 255, 255, 255, 255, 255, 255, 255 };
	bool BuildForm(class UStaticMeshComponent* BodyMesh, float CullDist);
	void SetForm(uint8 Bits, bool bPh);
	int32 Shown = -1;
	void Build(UStaticMeshComponent* BodyMesh, float CullDist);
};
