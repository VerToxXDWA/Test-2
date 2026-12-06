#include "WCWeaponPickup.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "WCItems.h"

void AWCWeaponPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCWeaponPickup, ItemId);
}

AWCWeaponPickup::AWCWeaponPickup()
{
	bReplicates = true;
	Grab = CreateDefaultSubobject<UBoxComponent>(TEXT("Grab"));
	RootComponent = Grab;
	Grab->SetBoxExtent(FVector(45.f, 10.f, 12.f));
	Grab->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Grab->SetCollisionResponseToAllChannels(ECR_Ignore);
	Grab->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Grab);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AWCWeaponPickup::BeginPlay()
{
	Super::BeginPlay();
	const FWCItemDef* Def = WCFindItem(ItemId);
	UStaticMesh* M = (Def && Def->Mesh[0]) ? LoadObject<UStaticMesh>(nullptr, Def->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (M)
	{
		Mesh->SetStaticMesh(M);
		if (Def->Slot >= 0 && M->GetBoundingBox().GetSize().X < 5.f) { Mesh->SetRelativeScale3D(FVector(100.f)); } // Thompson kam in Metern statt Zentimetern
		if (Def->Slot == 1) { Grab->SetBoxExtent(FVector(14.f, 10.f, 10.f)); }
		if (Def->Slot == -1)
		{
			// Enes' Munition: Boden des Modells liegt im Ursprung, Greifkasten in Modellgroesse
			const FVector X = M->GetBoundingBox().GetExtent();
			Grab->SetBoxExtent(FVector(FMath::Max(X.X, 9.f) + 4.f, FMath::Max(X.Y, 9.f) + 4.f, X.Z + 2.f));
			Mesh->SetRelativeLocation(FVector(0.f, 0.f, -15.f));
			Mesh->SetCastShadow(false);
			Mesh->SetCachedMaxDrawDistance(3500.f);
		}
	}
	else if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		// Munitionskiste (oder Ersatz, falls ein Modell fehlt)
		Mesh->SetStaticMesh(Cube);
		const bool bBox = Def && Def->Slot < 0;
		const bool bButton = Def && Def->Slot == -3;
		Mesh->SetRelativeScale3D(bBox ? FVector(0.4f, 0.25f, 0.22f) : FVector(0.85f, 0.05f, 0.15f));
		if (bBox) { Grab->SetBoxExtent(FVector(22.f, 15.f, 13.f)); }
		const bool bBand = ItemId == FName(TEXT("Bandage"));
		if (bBand) { Mesh->SetRelativeScale3D(FVector(0.16f, 0.12f, 0.07f)); Grab->SetBoxExtent(FVector(14.f, 12.f, 8.f)); Mesh->SetRelativeLocation(FVector(0.f, 0.f, -4.f)); }
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
			MID->SetVectorParameterValue(TEXT("Color"), bButton ? FLinearColor(0.5f, 0.02f, 0.02f) : (bBand ? FLinearColor(0.62f, 0.60f, 0.55f) : FLinearColor(0.08f, 0.13f, 0.06f)));
			if (bButton) { MID->SetVectorParameterValue(TEXT("Emissive"), FLinearColor(1.f, 0.05f, 0.03f)); MID->SetScalarParameterValue(TEXT("EmissiveStrength"), 1.5f); }
			MID->SetScalarParameterValue(TEXT("Roughness"), 0.7f);
			Mesh->SetMaterial(0, MID);
		}
	}
}

void AWCWeaponPickup::MarkTaken()
{
	bTaken = true;
	Mesh->SetVisibility(false);
	Grab->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
