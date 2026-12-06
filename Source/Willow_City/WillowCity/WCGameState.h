// Willow City: gemeinsamer Spielstand fuer alle Spieler (Koop).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "WCGameState.generated.h"

UCLASS()
class WILLOW_CITY_API AWCGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: ein Stick wurde gefunden */
	void RegisterFind(const FString& Who, const FString& FileText);

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow")
	int32 SticksTotal = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow")
	int32 SticksFound = 0;

	/** Letzte Fund-Meldung (fuer alle sichtbar) */
	UPROPERTY(ReplicatedUsing=OnRep_LastFind, BlueprintReadOnly, Category="Willow")
	FString LastFindText;

	/** Alle gefundenen Dateien in Reihenfolge */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow")
	TArray<FString> FoundFiles;

	// ---------- Tageszeit (der Server gibt sie vor) ----------
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow") float DayHour = 19.f;
	/** Minuten fuer einen ganzen Tag, 0 = Zeit steht */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow") float DayMinutes = 30.f;
	/** Zerstoerung im freien Spiel (Gastgeber stellt ein, 0-3); in der Story kommt sie aus dem Fortschritt */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow") int32 Zerstoerung = 0;

	// ---------- Zombie-Modus ----------
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow") bool bZombieMode = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow") int32 Wave = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow") int32 Score = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow") int32 ZombiesLeft = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Willow") float NextWaveIn = 0.f;
	/** Kurze Einblendung fuer alle (z. B. "MISTER C. KOMMT!") */
	UPROPERTY(ReplicatedUsing=OnRep_Toast, BlueprintReadOnly, Category="Willow") FString Toast;
	float ToastLocalTime = -100.f;
	void ShowToast(const FString& Text) { Toast = Text; OnRep_Toast(); }
	UFUNCTION() void OnRep_Toast();

	/** Lokale Zeit, zu der die letzte Meldung kam */
	float LastFindLocalTime = -100.f;

protected:
	UFUNCTION()
	void OnRep_LastFind();
};
