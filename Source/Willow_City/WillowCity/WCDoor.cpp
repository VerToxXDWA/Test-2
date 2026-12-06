#include "WCDoor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AWCDoor::AWCDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetMobility(EComponentMobility::Movable);
	RootComponent = Hinge;

	// Tuerblatt mit Kollision
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Hinge);
	Panel->SetStaticMesh(Cube.Object);
	Panel->SetCollisionProfileName(TEXT("BlockAll"));
	Panel->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// Zierteile ohne Kollision: Fuellungen / Rahmen, Klinken bzw. Drueckerstangen, Scharniere
	for (int32 i = 0; i < 12; ++i)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(FName(*FString::Printf(TEXT("Part%d"), i)));
		C->SetupAttachment(Hinge);
		C->SetStaticMesh(Cube.Object);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		Parts.Add(C);
	}
}

void AWCDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCDoor, bOpen);
	DOREPLIFETIME(AWCDoor, DoorSize);
	DOREPLIFETIME(AWCDoor, Style);
	DOREPLIFETIME(AWCDoor, OpenAngle);
	DOREPLIFETIME(AWCDoor, bLid);
	DOREPLIFETIME(AWCDoor, MeshPath);
	DOREPLIFETIME(AWCDoor, MeshScale);
}

void AWCDoor::BeginPlay()
{
	Super::BeginPlay();
	InitialYaw = GetActorRotation().Yaw;
	InitialPitch = GetActorRotation().Pitch;
	if (bLid) { SwingTime = 0.5f; }
	ApplyShape();
}

void AWCDoor::ApplyShape()
{
	// Scharnier im Ursprung, das Tuerblatt erstreckt sich entlang +X, Hoehe entlang +Z
	const float W = DoorSize.X, T = DoorSize.Y, H = DoorSize.Z;

	// Enes' eigenes Tuerblatt: Modell sichtbar, der unsichtbare Quader macht nur die Kollision
	if (!MeshPath.IsEmpty())
	{
		for (UStaticMeshComponent* C : Parts) { C->SetVisibility(false); }
		Panel->SetRelativeLocation(FVector(W * 0.5f, 0.f, H * 0.5f));
		Panel->SetRelativeScale3D(FVector(W, T, H) / 100.f);
		if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *MeshPath))
		{
			Panel->SetVisibility(false);
			Parts[0]->SetStaticMesh(M);
			Parts[0]->EmptyOverrideMaterials();
			Parts[0]->SetRelativeScale3D(FVector(MeshScale));
			Parts[0]->SetRelativeLocation(FVector::ZeroVector);
			Parts[0]->SetVisibility(true);
		}
		return;
	}

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	auto Mat = [&](const FLinearColor& C, float Rough, float Metal, const FLinearColor& E, float ES)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), C);
		M->SetScalarParameterValue(TEXT("Roughness"), Rough);
		M->SetScalarParameterValue(TEXT("Metallic"), Metal);
		M->SetVectorParameterValue(TEXT("Emissive"), E);
		M->SetScalarParameterValue(TEXT("EmissiveStrength"), ES);
		return M;
	};
	UMaterialInterface* Wood = Mat(FLinearColor(0.09f, 0.045f, 0.02f), 0.5f, 0.f, FLinearColor::Black, 0.f);
	UMaterialInterface* WoodDark = Mat(FLinearColor(0.06f, 0.03f, 0.014f), 0.6f, 0.f, FLinearColor::Black, 0.f);
	UMaterialInterface* Steel = Mat(FLinearColor(0.07f, 0.07f, 0.075f), 0.35f, 0.9f, FLinearColor::Black, 0.f);
	UMaterialInterface* Brass = Mat(FLinearColor(0.55f, 0.4f, 0.15f), 0.3f, 1.f, FLinearColor::Black, 0.f);
	UMaterialInterface* Glass = Mat(FLinearColor(0.015f, 0.02f, 0.025f), 0.04f, 0.5f, FLinearColor(0.6f, 0.7f, 0.8f), 0.04f);

	int32 Used = 0;
	auto Part = [&](const FVector& Center, const FVector& Size, UMaterialInterface* M)
	{
		if (!Parts.IsValidIndex(Used)) { return; }
		UStaticMeshComponent* C = Parts[Used++];
		C->SetRelativeLocation(Center);
		C->SetRelativeScale3D(Size / 100.f);
		C->SetMaterial(0, M);
		C->SetVisibility(true);
	};

	Panel->SetRelativeLocation(FVector(W * 0.5f, 0.f, H * 0.5f));
	if (Style == 1)
	{
		// Glastuer: duenne dunkle Scheibe, Metallrahmen, Drueckerstange auf beiden Seiten
		Panel->SetRelativeScale3D(FVector(W, 2.f, H) / 100.f);
		Panel->SetMaterial(0, Glass);
		Part(FVector(4.f, 0.f, H * 0.5f), FVector(8.f, T, H), Steel);           // Scharnierseite
		Part(FVector(W - 4.f, 0.f, H * 0.5f), FVector(8.f, T, H), Steel);       // Schlossseite
		Part(FVector(W * 0.5f, 0.f, H - 5.f), FVector(W, T, 10.f), Steel);      // oben
		Part(FVector(W * 0.5f, 0.f, 14.f), FVector(W, T, 28.f), Steel);         // Sockel
		for (float S : { -1.f, 1.f })
		{
			Part(FVector(W * 0.5f + 8.f, S * (T * 0.5f + 5.f), 102.f), FVector(W - 34.f, 3.f, 3.f), Steel);      // Drueckerstange
			Part(FVector(18.f, S * (T * 0.5f + 3.f), 102.f), FVector(3.f, 5.f, 8.f), Steel);                     // Halter
			Part(FVector(W - 10.f, S * (T * 0.5f + 3.f), 102.f), FVector(3.f, 5.f, 8.f), Steel);
		}
	}
	else if (Style == 3)
	{
		// Stahltuer (Arsenal): graues Blech, Drueckerplatte, Sichtfenster mit Gitter
		UMaterialInterface* Grey = Mat(FLinearColor(0.12f, 0.125f, 0.13f), 0.45f, 0.8f, FLinearColor::Black, 0.f);
		Panel->SetRelativeScale3D(FVector(W, T, H) / 100.f);
		Panel->SetMaterial(0, Grey);
		for (float S : { -1.f, 1.f })
		{
			Part(FVector(W * 0.5f, S * (T * 0.5f + 0.6f), H * 0.75f), FVector(26.f, 1.2f, 36.f), Glass);
			Part(FVector(W - 14.f, S * (T * 0.5f + 1.f), 105.f), FVector(10.f, 2.f, 26.f), Steel);
		}
	}
	else if (Style == 4)
	{
		// Gittertuer des Waffenschranks: Rahmen + dunkles Gitter
		UMaterialInterface* Mesh = Mat(FLinearColor(0.02f, 0.02f, 0.022f), 0.5f, 0.9f, FLinearColor::Black, 0.f);
		Panel->SetRelativeScale3D(FVector(W, 1.f, H) / 100.f);
		Panel->SetMaterial(0, Glass);
		Part(FVector(2.f, 0.f, H * 0.5f), FVector(4.f, T, H), Steel);
		Part(FVector(W - 2.f, 0.f, H * 0.5f), FVector(4.f, T, H), Steel);
		Part(FVector(W * 0.5f, 0.f, 2.f), FVector(W, T, 4.f), Steel);
		Part(FVector(W * 0.5f, 0.f, H - 2.f), FVector(W, T, 4.f), Steel);
		for (float GX = 15.f; GX < W - 8.f; GX += 15.f) { Part(FVector(GX, 0.f, H * 0.5f), FVector(1.f, T * 0.6f, H - 8.f), Mesh); }
	}
	else if (Style == 5)
	{
		// Kofferraumdeckel: flach, schwarz lackiert, kleines Schloss
		Panel->SetRelativeScale3D(FVector(W, T, H) / 100.f);
		Panel->SetMaterial(0, Mat(FLinearColor(0.012f, 0.012f, 0.014f), 0.25f, 0.4f, FLinearColor::Black, 0.f));
		Part(FVector(W - 4.f, 0.f, H * 0.5f), FVector(4.f, 12.f, H + 1.f), Steel);
	}
	else if (Style == 2)
	{
		// Alte Wachen-Tuer: dunkelgruenes Holz, oben Glasfenster mit Sprosse, unten Fuellung, Messinggriff
		UMaterialInterface* Green = Mat(FLinearColor(0.02f, 0.06f, 0.035f), 0.45f, 0.f, FLinearColor::Black, 0.f);
		UMaterialInterface* GreenDark = Mat(FLinearColor(0.012f, 0.04f, 0.022f), 0.5f, 0.f, FLinearColor::Black, 0.f);
		Panel->SetRelativeScale3D(FVector(W, T, H) / 100.f);
		Panel->SetMaterial(0, Green);
		for (float S : { -1.f, 1.f })
		{
			Part(FVector(W * 0.5f, S * (T * 0.5f + 0.6f), H * 0.68f), FVector(W - 26.f, 1.2f, H * 0.42f), Glass);     // Glas oben
			Part(FVector(W * 0.5f, S * (T * 0.5f + 1.2f), H * 0.68f), FVector(4.f, 1.f, H * 0.42f), GreenDark);       // Sprosse
			Part(FVector(W * 0.5f, S * (T * 0.5f + 0.6f), H * 0.22f), FVector(W - 26.f, 1.2f, H * 0.28f), GreenDark); // Fuellung unten
			Part(FVector(W - 14.f, S * (T * 0.5f + 4.f), 105.f), FVector(4.f, 4.f, 30.f), Brass);                   // Stossgriff
		}
		for (float Z : { 30.f, H - 30.f })
		{
			Part(FVector(0.5f, 0.f, Z), FVector(3.f, T + 3.f, 12.f), Brass);
		}
	}
	else
	{
		// Holztuer: Blatt mit je zwei Fuellungen pro Seite, Klinke mit Rosette, drei Scharniere
		Panel->SetRelativeScale3D(FVector(W, T, H) / 100.f);
		Panel->SetMaterial(0, Wood);
		for (float S : { -1.f, 1.f })
		{
			Part(FVector(W * 0.5f, S * (T * 0.5f + 0.6f), H * 0.70f), FVector(W - 30.f, 1.2f, H * 0.38f), WoodDark);
			Part(FVector(W * 0.5f, S * (T * 0.5f + 0.6f), H * 0.25f), FVector(W - 30.f, 1.2f, H * 0.30f), WoodDark);
			Part(FVector(W - 10.f, S * (T * 0.5f + 1.5f), 102.f), FVector(5.f, 3.f, 9.f), Brass);                 // Rosette
			Part(FVector(W - 16.f, S * (T * 0.5f + 5.f), 104.f), FVector(14.f, 2.5f, 2.5f), Brass);             // Klinke
		}
		for (float Z : { 25.f, H * 0.5f, H - 25.f })
		{
			Part(FVector(0.5f, 0.f, Z), FVector(3.f, T + 3.f, 10.f), Steel);
		}
	}
	for (int32 i = Used; i < Parts.Num(); ++i)
	{
		Parts[i]->SetVisibility(false);
	}
}

void AWCDoor::Toggle()
{
	if (HasAuthority())
	{
		bOpen = !bOpen;
	}
}

void AWCDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Target = bOpen ? 1.f : 0.f;
	if (ShakeTime > 0.f && !bOpen)
	{
		ShakeTime -= DeltaSeconds;
		const float J = FMath::Sin(ShakeTime * 90.f) * 1.5f * (ShakeTime / 0.35f);
		SetActorRotation(FRotator(0.f, InitialYaw + J, 0.f));
	}
	if (!FMath::IsNearlyEqual(Alpha, Target))
	{
		Alpha = FMath::FInterpConstantTo(Alpha, Target, DeltaSeconds, 1.f / FMath::Max(SwingTime, 0.05f));
		const float Eased = Alpha * Alpha * (3.f - 2.f * Alpha); // weich anfahren und abbremsen
		SetActorRotation(bLid ? FRotator(InitialPitch + OpenAngle * Eased, InitialYaw, 0.f) : FRotator(0.f, InitialYaw + OpenAngle * Eased, 0.f));
	}
}
