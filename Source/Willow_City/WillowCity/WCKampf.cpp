#include "WCKampf.h"
#include "WCOrte.h"
#include "WCGegner.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

AWCKampf::AWCKampf() { PrimaryActorTick.bCanEverTick = true; bReplicates = true; bAlwaysRelevant = true; }

void AWCKampf::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCKampf, Round); DOREPLIFETIME(AWCKampf, Left); DOREPLIFETIME(AWCKampf, bWon);
}

AWCKampf* AWCKampf::Get(UWorld* World, bool bCreate)
{
	for (TActorIterator<AWCKampf> It(World); It; ++It) { return *It; }
	return bCreate && World->GetNetMode() != NM_Client ? World->SpawnActor<AWCKampf>() : nullptr;
}

AWCGegner* AWCKampf::Spawn(UWorld* World, int32 Kind, const FVector& At, float Yaw, int32 Slot, float Wake)
{
	const FTransform T(FRotator(0.f, Yaw, 0.f), At);
	AWCGegner* G = World->SpawnActorDeferred<AWCGegner>(AWCGegner::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (G) { G->Kind = (uint8)Kind; G->Slot = Slot; G->WakeRadius = Wake; G->FinishSpawning(T); }
	return G;
}

void AWCKampf::Start() { if (IsRunning()) { return; } Reset_(); Round = 1; Wait = 2.5f; }

void AWCKampf::Reset_()
{
	for (auto& A : Alive) { if (A.IsValid()) { A->Destroy(); } }
	Alive.Reset(); Round = 0; Left = 0; bWon = false; Wait = 0.f;
}

void AWCKampf::SpawnRound()
{
	// Runde 1: zwei Beisser, Runde 2: Beisser und Schlaeger, Runde 3: Werfer mit Hilfe; je Mitspieler einer mehr
	static const int32 R[3][4] = { { 1, 1, 0, 0 }, { 1, 1, 2, 0 }, { 2, 2, 3, 0 } };
	static const FVector At[] = { FVector(3500.f, 3900.f, 130.f), FVector(2500.f, 3900.f, 130.f), FVector(3700.f, 2400.f, 130.f), FVector(2250.f, 2900.f, 130.f), FVector(3000.f, 3950.f, 130.f), FVector(3750.f, 3100.f, 130.f) };
	const AGameStateBase* GS = GetWorld()->GetGameState(); const int32 Extra = FMath::Max(0, (GS ? GS->PlayerArray.Num() : 1) - 1);
	int32 k = 0; Alive.Reset();
	auto Put = [&](int32 Kind) { if (AWCGegner* G = Spawn(GetWorld(), Kind, WCOrte::Map(At[k % UE_ARRAY_COUNT(At)]), WCOrte::MapYaw(At[k % UE_ARRAY_COUNT(At)], -90.f), k)) { Alive.Add(G); } ++k; };
	for (int32 i = 0; i < 4; ++i) { if (R[Round - 1][i]) { Put(R[Round - 1][i]); } }
	for (int32 i = 0; i < Extra; ++i) { Put(FMath::Min(Round, 2)); }
	UE_LOG(LogTemp, Log, TEXT("WC_KAMPF Runde %d, %d Gegner"), Round, Alive.Num());
}

void AWCKampf::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!HasAuthority() || Round == 0 || bWon) { return; }
	if (Wait > 0.f) { Wait -= Dt; if (Wait <= 0.f) { SpawnRound(); } return; }
	Alive.RemoveAll([](const TWeakObjectPtr<AWCGegner>& A) { return !A.IsValid() || A->IsDead(); });
	Left = Alive.Num();
	if (Left == 0) { if (Round >= 3) { bWon = true; UE_LOG(LogTemp, Log, TEXT("WC_KAMPF gewonnen")); } else { ++Round; Wait = 3.5f; } }
}
