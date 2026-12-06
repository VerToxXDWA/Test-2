// Willow City: Wetter (Klar, Bewoelkt, leichter/dichter Nebel, Regen, Regen mit Nebel), sanft ueberblendet und im Koop gleich,
// dazu der neue Look (Farben, Koernung, Licht) und die Grafik-Stufen Niedrig / Mittel / Hoch.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCWetter.generated.h"

/** Aktuelle Wetterlage: Wolken 0..1, Nebel als Faktor auf die Nebeldichte, Regen 0..1, Naesse der Strassen 0..1 */
struct FWCWetterLage
{
	float Wolken = 0.f;
	float Nebel = 1.f;
	float Regen = 0.f;
	float Naesse = 0.f;
};

UCLASS()
class WILLOW_CITY_API AWCWetter : public AActor
{
	GENERATED_BODY()

public:
	AWCWetter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static AWCWetter* Find(const UWorld* World);
	/** Wetterlage fuer Tag/Nacht (Himmel, Sonne, Nebel); ohne Wetter-Actor klares Wetter */
	static FWCWetterLage LageIn(const UWorld* World);
	static const TCHAR* TypName(int32 Typ);
	int32 GetTyp() const { return Nach; }

	/** Grafik-Stufe 0 Niedrig, 1 Mittel, 2 Hoch (wird gespeichert und sofort angewendet) */
	static void SetGrafik(UWorld* World, int32 Stufe);
	static int32 GetGrafik();
	/** Stil Nebelstadt an (Einstellung wc.Stil) */
	static bool StilAn();

protected:
	UPROPERTY(Replicated) uint8 Von = 0;
	UPROPERTY(Replicated) uint8 Nach = 0;
	UPROPERTY(Replicated) float VonSt = 1.f;
	UPROPERTY(Replicated) float NachSt = 1.f;
	UPROPERTY(Replicated) float Start = -1000.f;
	UPROPERTY(Replicated) float Dauer = 1.f;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> RegenNah;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> RegenFern;
	UPROPERTY(Transient) TObjectPtr<class UPostProcessComponent> Look;
	UPROPERTY(Transient) TObjectPtr<class UMaterialParameterCollection> Mpc;

	FWCWetterLage Cur;
	float Naechste = 0.f;
	int32 LetzterModus = -99;
	int32 LetzterTest = -1;
	int32 LookStufe = -1;
	int32 LookStil = -1;
	float LogT = 0.f;

	float Jetzt() const;
	void Wechsel(int32 Typ, float Sekunden, float Staerke);
	void TickServer(float Dt);
	void TickBild(float Dt);
	void ApplyLook(int32 Stufe);
};
