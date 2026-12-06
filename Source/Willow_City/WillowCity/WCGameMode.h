// Willow City: Spielregeln. Baut die Welt automatisch, falls sie in der Map fehlt, und sorgt fuer Startpunkte (Koop bis 4 Spieler).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WCGameMode.generated.h"

UCLASS()
class WILLOW_CITY_API AWCGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWCGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	/** Anzahl USB-Sticks pro Runde */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow")
	int32 NumSticks = 10;
};
