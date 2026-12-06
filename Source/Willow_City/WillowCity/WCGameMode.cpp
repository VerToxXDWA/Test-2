#include "WCGameMode.h"
#include "Willow_CityCharacter.h"
#include "WCGameState.h"
#include "WCHUD.h"
#include "WCWorld.h"
#include "WCOrte.h"
#include "WCWetter.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "Willow_City.h"

AWCGameMode::AWCGameMode()
{
	GameStateClass = AWCGameState::StaticClass();
	HUDClass = AWCHUD::StaticClass();

	// Figur und Steuerung aus der Third-Person-Vorlage (Manny/Quinn mit Animationen)
	// UE 5.8: Die Vorlagen-Figur ist ein reiner Blueprint; wir nehmen direkt unsere C++-Figur.
	DefaultPawnClass = AWillow_CityCharacter::StaticClass();
}

void AWCGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	UWorld* World = GetWorld();

	// Welt bauen, falls sie noch nicht in der Map liegt
	// Hauptwelt (auf der Greyford-Karte: AWCGreyford, nicht eines der umgezogenen Gebaeude)
	AWCWorld* WCWorld = WCOrte::Haupt(World);
	if (!WCWorld)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		WCWorld = World->SpawnActor<AWCWorld>(AWCWorld::StaticClass(), FTransform::Identity, P);
		UE_LOG(LogWillow_City, Log, TEXT("Willow City: Welt automatisch gebaut."));
	}
	if (WCWorld)
	{
		WCWorld->NumSticks = NumSticks;
	}
	// Wetter (im Koop vom Gastgeber gesteuert)
	if (!AWCWetter::Find(World))
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		World->SpawnActor<AWCWetter>(AWCWetter::StaticClass(), FTransform::Identity, P);
	}

	// Startpunkte fuer bis zu 4 Spieler
	int32 Starts = 0;
	// Startpunkte, die noch in der Karte gespeichert sind, liegen in der alten Stadt (jetzt draussen an der Halle): nur die an der Wache gelten
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		if (WCWorld && FVector::Dist2D(It->GetActorLocation(), WCOrte::Spawn(WCWorld).GetLocation()) > 3000.f) { It->Destroy(); continue; }
		Starts++;
	}
	if (Starts < 4 && WCWorld)
	{
		const FTransform Base = WCOrte::Spawn(WCWorld);
		for (int32 i = Starts; i < 4; ++i)
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Offset = Base.GetRotation().RotateVector(FVector(-120.f * (i / 2), (i % 2 == 0 ? -90.f : 90.f), 0.f));
			World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Base.GetLocation() + Offset, Base.Rotator(), P);
		}
	}
}
