// Willow City: Instanzen (siehe WCInstanzen.h)

#include "WCInstanzen.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AWCInstanzen::AWCInstanzen()
{
	PrimaryActorTick.bCanEverTick = false;
	H = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("H"));
	RootComponent = H;
	H->SetMobility(EComponentMobility::Static);
}

void AWCInstanzen::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (H && (H->GetStaticMesh() != Mesh || H->GetInstanceCount() != Orte.Num())) { Aufbauen(); }
}

void AWCInstanzen::Aufbauen()
{
	if (!H) { return; }
	H->ClearInstances();
	H->SetStaticMesh(Mesh);
	H->SetCollisionEnabled(bKollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (!bKollision) { H->SetCollisionProfileName(TEXT("NoCollision")); }
	H->SetCullDistances(Sichtweite > 0.f ? (int32)(Sichtweite * 0.85f) : 0, (int32)Sichtweite);
	if (Mesh && Orte.Num() > 0) { H->AddInstances(Orte, false, true); }
}
