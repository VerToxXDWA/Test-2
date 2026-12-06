// Willow City: nur unser Himmel (siehe WCHimmel.h)

#include "WCHimmel.h"
#include "Components/ActorComponent.h"

void AWCHimmel::OnConstruction(const FTransform& Transform)
{
	AActor::OnConstruction(Transform);
	TArray<UActorComponent*> Old;
	GetComponents(Old);
	for (UActorComponent* C : Old) { if (C && C->ComponentHasTag(TEXT("WCGen"))) { C->DestroyComponent(); } }
	if (!CubeMesh || !CylinderMesh || !SphereMesh) { return; }
	BuildEnvironment();
}

void AWCHimmel::BeginPlay()
{
	OnConstruction(GetActorTransform());   // gekochte Spiele bauen den Himmel erst beim Start
	AActor::BeginPlay();
	BeginDay();
	UE_LOG(LogTemp, Log, TEXT("WC_HIMMEL nur Himmel gebaut"));
}
