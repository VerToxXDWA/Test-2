#include "WCGameState.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"

void AWCGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCGameState, SticksTotal);
	DOREPLIFETIME(AWCGameState, Zerstoerung);
	DOREPLIFETIME(AWCGameState, SticksFound);
	DOREPLIFETIME(AWCGameState, LastFindText);
	DOREPLIFETIME(AWCGameState, FoundFiles);
	DOREPLIFETIME(AWCGameState, DayHour);
	DOREPLIFETIME(AWCGameState, DayMinutes);
	DOREPLIFETIME(AWCGameState, bZombieMode);
	DOREPLIFETIME(AWCGameState, Wave);
	DOREPLIFETIME(AWCGameState, Score);
	DOREPLIFETIME(AWCGameState, ZombiesLeft);
	DOREPLIFETIME(AWCGameState, NextWaveIn);
	DOREPLIFETIME(AWCGameState, Toast);
}

void AWCGameState::RegisterFind(const FString& Who, const FString& FileText)
{
	SticksFound++;
	FoundFiles.Add(FileText);
	LastFindText = FString::Printf(TEXT("%s hat einen USB-Stick gefunden (%d/%d)\n%s"), *Who, SticksFound, SticksTotal, *FileText);
	OnRep_LastFind();
}

void AWCGameState::OnRep_Toast()
{
	ToastLocalTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void AWCGameState::OnRep_LastFind()
{
	LastFindLocalTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}
