#include "WCZombieDirector.h"
#include "WCZombie.h"
#include "WCGameState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

AWCZombieDirector::AWCZombieDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
}

void AWCZombieDirector::StartWaves()
{
	StopAndClear();
	bRunning = true;
	bWaitingForNext = true;
	Timer = 2.5f;
	if (AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>())
	{
		GS->Wave = 0;
		GS->Score = 0;
		GS->bZombieMode = true;
		GS->NextWaveIn = Timer;
	}
}

void AWCZombieDirector::StopAndClear()
{
	for (TWeakObjectPtr<AWCZombie>& Z : Alive)
	{
		if (Z.IsValid()) { Z->Destroy(); }
	}
	Alive.Reset();
	bRunning = false;
}

void AWCZombieDirector::SpawnWave()
{
	AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>();
	if (!GS)
	{
		return;
	}
	GS->Wave++;
	const int32 W = GS->Wave;
	const int32 Players = FMath::Max(1, GS->PlayerArray.Num());
	const int32 Count = FMath::Min(FMath::RoundToInt((3 + W * 2) * (1.f + (Players - 1) * 0.5f)), 30);
	bool bBoss = false;
	for (int32 i = 0; i < Count; ++i)
	{
		// Typ: Laeufer am haeufigsten, Sprinter oft, Brueller selten, ab Welle 11 mit 5 % der Boss
		EWCZombieType T = EWCZombieType::Laeufer;
		const float R = FMath::FRand();
		if (W >= 11 && !bBoss && R < 0.05f) { T = EWCZombieType::Boss; bBoss = true; }
		else if (R < 0.12f + W * 0.01f) { T = EWCZombieType::Brueller; }
		else if (R < 0.45f) { T = EWCZombieType::Sprinter; }
		// an den Hallenwaenden verteilt
		FVector P;
		const int32 Wall = FMath::RandRange(0, 3);
		const float A = FMath::FRand();
		P.X = Wall < 2 ? FMath::Lerp(Area.Min.X, Area.Max.X, A) : (Wall == 2 ? Area.Min.X : Area.Max.X);
		P.Y = Wall >= 2 ? FMath::Lerp(Area.Min.Y, Area.Max.Y, A) : (Wall == 0 ? Area.Min.Y : Area.Max.Y);
		P.Z = 16.f + 120.f;
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AWCZombie* Z = GetWorld()->SpawnActorDeferred<AWCZombie>(AWCZombie::StaticClass(), FTransform(FRotator::ZeroRotator, P), this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Z)
		{
			Z->Type = T;
			Z->Slot = i;
			Z->FinishSpawning(FTransform(FRotator::ZeroRotator, P));
			Alive.Add(Z);
		}
	}
	if (bBoss) { GS->ShowToast(TEXT("MISTER C. KOMMT!")); }
}

void AWCZombieDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bRunning)
	{
		return;
	}
	AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>();
	Alive.RemoveAll([](const TWeakObjectPtr<AWCZombie>& Z) { return !Z.IsValid() || Z->IsDead(); });
	if (GS) { GS->ZombiesLeft = Alive.Num(); }
	if (bWaitingForNext)
	{
		Timer -= DeltaSeconds;
		if (GS) { GS->NextWaveIn = FMath::Max(Timer, 0.f); }
		if (Timer <= 0.f)
		{
			bWaitingForNext = false;
			SpawnWave();
		}
	}
	else if (Alive.Num() == 0)
	{
		bWaitingForNext = true;
		Timer = 3.5f;
	}
}
