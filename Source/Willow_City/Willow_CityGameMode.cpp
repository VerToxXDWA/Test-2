// Copyright Epic Games, Inc. All Rights Reserved.

#include "Willow_CityGameMode.h"
#include "Willow_CityCharacter.h"
#include "UObject/ConstructorHelpers.h"

AWillow_CityGameMode::AWillow_CityGameMode()
{
	// set default pawn class to our Blueprinted character
	// UE 5.8: Die Vorlagen-Figur ist ein reiner Blueprint; wir nehmen direkt unsere C++-Figur.
	DefaultPawnClass = AWillow_CityCharacter::StaticClass();
}
