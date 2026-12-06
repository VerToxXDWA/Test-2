// Copyright Epic Games, Inc. All Rights Reserved.
// Willow City: realistischere Bewegung, Ausdauer, Klettern und Aufheben von USB-Sticks.

#include "Willow_CityCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputActionValue.h"
#include "Net/UnrealNetwork.h"
#include "WCUsbStick.h"
#include "Willow_City.h"
#include "WCHUD.h"
#include "WCDoor.h"
#include "WCWeaponPickup.h"
#include "WCItems.h"
#include "WCZombieDirector.h"
#include "WCZombie.h"
#include "WCGegner.h"
#include "WCPose.h"
#include "WCKampf.h"
#include "WCWorld.h"
#include "WCOrte.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "WCGameState.h"
#include "WCStory.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "WCNpc.h"
#include "WCCar.h"
#include "Components/PoseableMeshComponent.h"
#include "TwoBoneIK.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimInstance.h"

DEFINE_LOG_CATEGORY(LogTemplateCharacter);

AWillow_CityCharacter::AWillow_CityCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 300.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	BuildWeapon();

	// UE 5.8: Eingabe-Assets aus /Game/Input direkt laden (kein Vorlagen-Blueprint mehr noetig)
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> IMCDefault(TEXT("/Game/Input/IMC_Default.IMC_Default"));
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> IMCMouse(TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"));
	static ConstructorHelpers::FObjectFinder<UInputAction> IAJump(TEXT("/Game/Input/Actions/IA_Jump.IA_Jump"));
	static ConstructorHelpers::FObjectFinder<UInputAction> IAMove(TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	static ConstructorHelpers::FObjectFinder<UInputAction> IALook(TEXT("/Game/Input/Actions/IA_Look.IA_Look"));
	static ConstructorHelpers::FObjectFinder<UInputAction> IAMouseLook(TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"));
	if (IMCDefault.Succeeded()) { DefaultMappingContext = IMCDefault.Object; }
	if (IMCMouse.Succeeded()) { MouseLookMappingContext = IMCMouse.Object; }
	if (IAJump.Succeeded()) { JumpAction = IAJump.Object; }
	if (IAMove.Succeeded()) { MoveAction = IAMove.Object; }
	if (IALook.Succeeded()) { LookAction = IALook.Object; }
	if (IAMouseLook.Succeeded()) { MouseLookAction = IAMouseLook.Object; }

	ApplyRealisticSettings();
}

void AWillow_CityCharacter::ApplyRealisticSettings()
{
	// Werte so gewaehlt, dass Beschleunigen, Bremsen und Drehen Gewicht haben
	// (der Blueprint kann sie ueberschreiben, darum wird das in BeginPlay noch einmal gesetzt).
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->RotationRate = FRotator(0.f, 380.f, 0.f);
	Move->MaxWalkSpeed = JogSpeed;
	Move->MinAnalogWalkSpeed = 30.f;
	Move->MaxAcceleration = 1150.f;
	Move->BrakingDecelerationWalking = 950.f;
	Move->GroundFriction = 7.f;
	Move->bUseSeparateBrakingFriction = true;
	Move->BrakingFriction = 3.5f;
	Move->JumpZVelocity = 420.f;
	Move->AirControl = 0.12f;
	Move->BrakingDecelerationFalling = 400.f;
	Move->GravityScale = 1.15f;
	Move->MaxStepHeight = 40.f;
	Move->SetWalkableFloorAngle(46.f);
	Move->bCanWalkOffLedgesWhenCrouching = false;

	// Kamera ueber die Schulter, leicht nachziehend wie eine Handkamera
	// Klar hinter und ueber der Figur (die Figur ist immer zu sehen)
	CameraBoom->TargetArmLength = CameraDistance;
	CameraBoom->SocketOffset = CameraOffset;
	CameraBoom->TargetOffset = FVector(0.f, 0.f, 0.f);
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 11.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 18.f;
	CameraBoom->ProbeSize = 10.f;
	FollowCamera->SetFieldOfView(78.f);
}

void AWillow_CityCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyRealisticSettings();
	Stamina = MaxStamina;
	AmmoInMag = MagSize;
	WMag[1] = MagSize; WAmmo[1] = MagSize; WReserve[1] = ReserveAmmo;

	// Maennliche Spielfigur (Manny aus der Vorlage). Gleiches Skelett wie Quinn.
	// (Ohne Mesh sieht man die Figur nicht - das war frueher die "Ego-Perspektive".)
	USkeletalMeshComponent* Body = GetMesh();
	if (Body)
	{
		if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")))
		{
			Body->SetSkeletalMeshAsset(SK);
			Body->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
			Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
			if (UClass* Anim = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")))
			{
				Body->SetAnimInstanceClass(Anim);
			}
		}
		ApplyOutfit();
	}
	if (Body)
	{
		Body->SetOwnerNoSee(false);
		Body->SetHiddenInGame(false);
		Body->SetVisibility(true, true);
	}
	AttachWeapon();
	BuildLongGuns();
	// Start-Ausruestung: Schrotflinte (1) und Makarov (2)
	Inventory.Reset();
	Equipped[0] = Equipped[1] = Equipped[2] = -1;
	PickupItem(TEXT("Bandage")); PickupItem(TEXT("Bandage")); // zwei Verbaende dabei
	PickupItem(TEXT("Shotgun")); // Pistolen-Platz bleibt leer, bis eine Pistole aufgehoben wird
	if (Body)
	{
		MeshBaseRot = Body->GetRelativeRotation();
		MeshBaseLoc = Body->GetRelativeLocation();
	}
	LastYaw = GetActorRotation().Yaw;
}

// Gefuehl: Neigen in Kurven, Kamera-Wippen beim Laufen, Einfedern nach der Landung,
// Rueckstoss und Nachlade-Bewegung der Pistole. Alles ohne zusaetzliche Animationen.
void AWillow_CityCharacter::TickFeel(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.f)
	{
		return;
	}
	const float Speed = GetVelocity().Size2D();
	const float Yaw = GetActorRotation().Yaw;
	const float YawRate = FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / DeltaSeconds;
	LastYaw = Yaw;

	// In die Kurve legen (staerker bei hohem Tempo)
	const float TargetLean = bClimbing ? 0.f : FMath::Clamp(YawRate * 0.02f * (Speed / FMath::Max(SprintSpeed, 1.f)), -9.f, 9.f);
	Lean = FMath::FInterpTo(Lean, TargetLean, DeltaSeconds, 6.f);
	LandDip = FMath::FInterpTo(LandDip, 0.f, DeltaSeconds, 7.f);
	Recoil = FMath::FInterpTo(Recoil, 0.f, DeltaSeconds, 14.f);

	if (USkeletalMeshComponent* Body = GetMesh())
	{
		FRotator R = MeshBaseRot;
		R.Pitch += Lean; // nach Yaw -90 ist Pitch die Achse entlang der Laufrichtung
		Body->SetRelativeRotation(R);
		Body->SetRelativeLocation(MeshBaseLoc - FVector(0.f, 0.f, LandDip * 6.f));
	}

	// Pistole: Rueckstoss nach hinten/oben, beim Nachladen gesenkt und gekippt
	if (WeaponRoot)
	{
		const float ReloadA = ReloadTimer > 0.f ? FMath::Sin(PI * (1.f - ReloadTimer / FMath::Max(ReloadTime, 0.01f))) : 0.f;
		FRotator WR = WeaponRotation;
		WR.Roll += ReloadA * 55.f;
		WR.Pitch += Recoil * 18.f;
		WeaponRoot->SetRelativeRotation(WR);
		WeaponRoot->SetRelativeLocation(WeaponOffset + FVector(Recoil * 4.f, 0.f, -ReloadA * 6.f));

	}

	// Kamera: leichtes Wippen beim Laufen, Absinken nach der Landung, kleiner FOV-Stoss beim Schuss
	if (IsLocallyControlled() && CameraBoom && GetCharacterMovement()->IsMovingOnGround())
	{
		const float Amp = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 650.f), FVector2D(0.f, 3.2f), Speed) * (bAiming ? 0.3f : 1.f);
		BobPhase += DeltaSeconds * FMath::GetMappedRangeValueClamped(FVector2D(150.f, 650.f), FVector2D(7.f, 13.f), Speed);
		CameraBoom->TargetOffset = FVector(0.f, FMath::Sin(BobPhase * 0.5f) * Amp * 0.6f, FMath::Abs(FMath::Sin(BobPhase)) * Amp - LandDip * 18.f);
	}
	else if (CameraBoom)
	{
		CameraBoom->TargetOffset = FMath::VInterpTo(CameraBoom->TargetOffset, FVector(0.f, 0.f, -LandDip * 18.f), DeltaSeconds, 6.f);
	}
	if (IsLocallyControlled() && FollowCamera && Recoil > 0.01f)
	{
		FollowCamera->SetFieldOfView(FollowCamera->FieldOfView + Recoil * 1.5f);
	}
}

// ======================================================================
// Waffe: Makarov aus Bausteinen
// ======================================================================

void AWillow_CityCharacter::BuildWeapon()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	WeaponRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRoot"));
	WeaponRoot->SetupAttachment(GetMesh());

	// Teile: Name, Mesh (0 = Wuerfel, 1 = Zylinder), Lage (cm, X = Lauf nach vorn, Z = oben), Groesse (cm), Drehung
	struct FPart { const TCHAR* Name; int32 Mesh; FVector Pos; FVector Size; FRotator Rot; };
	const FPart Parts[] = {
		{ TEXT("Slide"),   0, FVector(3.f, 0.f, 2.6f),    FVector(16.f, 2.7f, 3.0f),  FRotator::ZeroRotator },
		{ TEXT("Frame"),   0, FVector(3.5f, 0.f, 0.4f),   FVector(14.f, 2.5f, 1.6f),  FRotator::ZeroRotator },
		{ TEXT("Grip"),    0, FVector(-2.8f, 0.f, -4.6f), FVector(3.6f, 2.9f, 9.5f),  FRotator(-12.f, 0.f, 0.f) },
		{ TEXT("Guard"),   0, FVector(1.6f, 0.f, -1.6f),  FVector(5.0f, 1.0f, 0.8f),  FRotator::ZeroRotator },
		{ TEXT("Trigger"), 0, FVector(1.2f, 0.f, -0.8f),  FVector(0.6f, 0.6f, 1.6f),  FRotator::ZeroRotator },
		{ TEXT("Muzzle"),  1, FVector(11.2f, 0.f, 2.6f),  FVector(1.4f, 1.4f, 0.8f),  FRotator(90.f, 0.f, 0.f) },
		{ TEXT("Hammer"),  0, FVector(-5.4f, 0.f, 3.0f),  FVector(1.2f, 1.2f, 1.6f),  FRotator(-20.f, 0.f, 0.f) },
	};
	for (const FPart& P : Parts)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(FName(*FString::Printf(TEXT("Makarov_%s"), P.Name)));
		C->SetupAttachment(WeaponRoot);
		C->SetStaticMesh(P.Mesh == 0 ? Cube.Object : Cyl.Object);
		C->SetRelativeLocation(P.Pos);
		C->SetRelativeRotation(P.Rot);
		C->SetRelativeScale3D(P.Size / 100.f);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetGenerateOverlapEvents(false);
		WeaponParts.Add(C);
	}

	MuzzleFlash = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlash"));
	MuzzleFlash->SetupAttachment(WeaponRoot);
	MuzzleFlash->SetRelativeLocation(FVector(14.f, 0.f, 2.6f));
	MuzzleFlash->SetIntensity(0.f);
	MuzzleFlash->SetAttenuationRadius(450.f);
	MuzzleFlash->SetLightColor(FLinearColor(1.f, 0.7f, 0.35f));
	MuzzleFlash->SetCastShadows(false);

	MuzzleFlashMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MuzzleFlashMesh"));
	MuzzleFlashMesh->SetupAttachment(WeaponRoot);
	MuzzleFlashMesh->SetStaticMesh(Cube.Object);
	MuzzleFlashMesh->SetRelativeLocation(FVector(15.f, 0.f, 2.6f));
	MuzzleFlashMesh->SetRelativeRotation(FRotator(0.f, 0.f, 45.f));
	MuzzleFlashMesh->SetRelativeScale3D(FVector(0.06f, 0.035f, 0.035f));
	MuzzleFlashMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MuzzleFlashMesh->SetCastShadow(false);
	MuzzleFlashMesh->SetVisibility(false);
}

void AWillow_CityCharacter::AttachWeapon()
{
	if (!WeaponRoot || !GetMesh())
	{
		return;
	}
	WeaponRoot->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
	WeaponRoot->SetRelativeLocation(WeaponOffset);
	WeaponRoot->SetRelativeRotation(WeaponRotation);

	// Farben im Retro-Look: dunkles Metall, braune Griffschalen, leuchtendes Muendungsfeuer
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	auto MakeMat = [&](const FLinearColor& Color, float Rough, float Metal, const FLinearColor& Emissive, float Strength)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), Color);
		M->SetScalarParameterValue(TEXT("Roughness"), Rough);
		M->SetScalarParameterValue(TEXT("Metallic"), Metal);
		M->SetVectorParameterValue(TEXT("Emissive"), Emissive);
		M->SetScalarParameterValue(TEXT("EmissiveStrength"), Strength);
		return M;
	};
	UMaterialInstanceDynamic* Steel = MakeMat(FLinearColor(0.04f, 0.04f, 0.045f), 0.35f, 0.9f, FLinearColor::Black, 0.f);
	UMaterialInstanceDynamic* Wood = MakeMat(FLinearColor(0.16f, 0.06f, 0.025f), 0.6f, 0.f, FLinearColor::Black, 0.f);
	for (UStaticMeshComponent* C : WeaponParts)
	{
		if (C)
		{
			C->SetMaterial(0, C->GetName().Contains(TEXT("Grip")) ? Wood : Steel);
		}
	}
	if (MuzzleFlashMesh)
	{
		MuzzleFlashMesh->SetMaterial(0, MakeMat(FLinearColor(1.f, 0.6f, 0.2f), 1.f, 0.f, FLinearColor(1.f, 0.65f, 0.25f), 60.f));
	}
}

void AWillow_CityCharacter::UseNearestDoor(const FVector& Near)
{
	AWCDoor* Best = nullptr;
	float BestD = 400.f;
	const FVector From = Near.IsZero() ? GetActorLocation() : Near;
	for (TActorIterator<AWCDoor> It(GetWorld()); It; ++It)
	{
		const float D = FVector::Dist(It->GetActorLocation(), From);
		if (D < BestD) { BestD = D; Best = *It; }
	}
	if (Best && !Best->IsOpen())
	{
		DoorUseTarget = Best;
		DoorUseTime = 0.f;
		bDoorToggled = false;
	}
}

void AWillow_CityCharacter::ApplyOutfit()
{
	// Schlichtes Outfit ueber Materialfarben: dunkle Jacke (Hauptmaterial), dunkle Jeans-Toene an den Gelenken
	USkeletalMeshComponent* Body = GetMesh();
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Body || !Base)
	{
		return;
	}
	const FLinearColor Colors[] = { FLinearColor(0.02f, 0.022f, 0.028f), FLinearColor(0.025f, 0.035f, 0.07f), FLinearColor(0.08f, 0.05f, 0.035f) };
	const int32 Num = FMath::Max(Body->GetNumMaterials(), 2);
	if (OutfitMats.Num() != Num)
	{
		OutfitMats.Reset();
		for (int32 i = 0; i < Num; ++i)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
			M->SetVectorParameterValue(TEXT("Color"), Colors[FMath::Min(i, 2)]);
			M->SetScalarParameterValue(TEXT("Roughness"), 0.95f);
			M->SetScalarParameterValue(TEXT("Metallic"), 0.f);
			M->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.f);
			OutfitMats.Add(M);
		}
	}
	for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
	{
		Body->SetMaterial(i, OutfitMats[i]);
		if (PoseBody) { PoseBody->SetMaterial(i, OutfitMats[i]); }
	}
}

void AWillow_CityCharacter::TickDoorUse(float DeltaSeconds)
{
	if (DoorUseTime < 0.f)
	{
		return;
	}
	AWCDoor* Door = DoorUseTarget.Get();
	if (!Door)
	{
		DoorUseTime = -1.f;
		return;
	}
	DoorUseTime += DeltaSeconds;
	// Zur Tuermitte drehen
	const FVector DoorMid = Door->GetActorLocation() + Door->GetActorRotation().RotateVector(FVector(Door->DoorSize.X * 0.5f, 0.f, 0.f));
	FVector To = DoorMid - GetActorLocation();
	To.Z = 0.f;
	const FRotator Want = To.Rotation();
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Want.Yaw, 0.f), DeltaSeconds, 12.f));
	// kleiner Schritt hin, wenn noch etwas Abstand ist
	if (DoorUseTime < 0.35f && To.Size() > 110.f)
	{
		AddMovementInput(To.GetSafeNormal(), 0.35f);
	}
	// Druecken: Oberkoerper kurz nach vorn
	const float Push = FMath::Sin(FMath::Clamp(DoorUseTime / 0.8f, 0.f, 1.f) * PI);
	if (USkeletalMeshComponent* Body = GetMesh())
	{
		FRotator R = Body->GetRelativeRotation();
		R.Roll = -Push * 7.f;
		Body->SetRelativeRotation(R);
	}
	if (!bDoorToggled && DoorUseTime >= 0.28f)
	{
		bDoorToggled = true;
		ServerToggleDoor(Door);
	}
	if (DoorUseTime >= 0.8f)
	{
		DoorUseTime = -1.f;
	}
}

void AWillow_CityCharacter::FirePressed()
{
	bFireHeld = true;
	if (bPlayerDead || bClimbing || FireCooldown > 0.f || PumpTimer > 0.f)
	{
		return;
	}
	// Waehrend des Nachladens wird nicht geschossen
	if (ReloadTimer > 0.f)
	{
		return;
	}
	if (WAmmo[CurrentWeapon] <= 0)
	{
		ReloadPressed();
		return;
	}
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC)
	{
		return;
	}
	WAmmo[CurrentWeapon]--;
	// Werte je Waffe: Kugeln, Streuung, Schaden, Takt, Rueckstoss
	int32 Pellets = 1; float Spread = 0.6f; float Dmg = Damage; float Interval = FireInterval; float Kick = 0.6f;
	Dmg = WDamage[CurrentWeapon];
	Interval = WInterval[CurrentWeapon];
	if (CurrentWeapon == 0) { Pellets = 8; Spread = 4.5f; Kick = 2.6f; PumpTimer = 0.9f; }
	else if (CurrentWeapon == 2) { Spread = 1.2f; Kick = 0.35f; }
	FireCooldown = Interval;

	FVector CamLoc; FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);
	const FVector Dir = CamRot.Vector();
	const FVector Start = CamLoc + Dir * (CameraBoom ? CameraBoom->TargetArmLength + 40.f : 100.f);
	ServerFire(Start, Dir, Pellets, Spread, Dmg);

	// Rueckstoss (Schrotflinte stark)
	AddControllerPitchInput(-FMath::FRandRange(0.6f, 1.f) * Kick);
	AddControllerYawInput(FMath::FRandRange(-0.3f, 0.3f) * Kick);
}

void AWillow_CityCharacter::FireReleased()
{
	bFireHeld = false;
}

FString AWillow_CityCharacter::GetWeaponName() const
{
	const int32 S = FMath::Max(CurrentWeapon, 0);
	if (Inventory.IsValidIndex(Equipped[S]))
	{
		if (const FWCItemDef* D = WCFindItem(Inventory[Equipped[S]].Id)) { return FString(D->Name).ToUpper(); }
	}
	return TEXT("");
}

void AWillow_CityCharacter::SelectWeapon(int32 Slot)
{
	if (Slot < 0 || Slot > 2 || Equipped[Slot] < 0 || Slot == CurrentWeapon)
	{
		return;
	}
	CurrentWeapon = Slot;
	ReloadTimer = 0.f;
	PumpTimer = 0.f;
	FireCooldown = 0.35f; // kurz zum Wechseln
	UpdateWeaponVisibility();
}

void AWillow_CityCharacter::NextWeapon()
{
	for (int32 k = 1; k <= 3; ++k)
	{
		const int32 Next = (FMath::Max(CurrentWeapon, 0) + k) % 3;
		if (Equipped[Next] >= 0) { SelectWeapon(Next); return; }
	}
}

void AWillow_CityCharacter::SaveSlotAmmo(int32 Slot)
{
	if (Inventory.IsValidIndex(Equipped[Slot]))
	{
		Inventory[Equipped[Slot]].Ammo = WAmmo[Slot];
		Inventory[Equipped[Slot]].Reserve = WReserve[Slot];
	}
}

void AWillow_CityCharacter::PickupItem(FName Id)
{
	const FWCItemDef* Def = WCFindItem(Id);
	if (!Def)
	{
		return;
	}
	for (int32 i = 0; i < Def->Slot; ++i) {}
	if (Def->Slot < 0)
	{
		// Gegenstand (z. B. Munitionskiste): zaehlen; Munitionskiste fuellt alle Reserven auf
		bool bFound = false;
		for (FInvEntry& E : Inventory) { if (E.Id == Id) { E.Count++; bFound = true; } }
		if (!bFound) { FInvEntry E; E.Id = Id; Inventory.Add(E); }
		if (Id == FName(TEXT("ShellBox")))
		{
			SaveSlotAmmo(0);
			for (FInvEntry& E : Inventory) { if (const FWCItemDef* D = WCFindItem(E.Id)) { if (D->Slot == 0) { E.Reserve = FMath::Max(E.Reserve, D->Reserve); } } }
			if (Inventory.IsValidIndex(Equipped[0])) { WReserve[0] = Inventory[Equipped[0]].Reserve; }
		}
		if (Id == FName(TEXT("AmmoBox")))
		{
			for (int32 S = 0; S < 3; ++S) { SaveSlotAmmo(S); }
			for (FInvEntry& E : Inventory)
			{
				if (const FWCItemDef* D = WCFindItem(E.Id)) { if (D->Slot >= 0) { E.Reserve = FMath::Max(E.Reserve, D->Reserve); } }
			}
			for (int32 S = 0; S < 3; ++S) { if (Inventory.IsValidIndex(Equipped[S])) { WReserve[S] = Inventory[Equipped[S]].Reserve; } }
		}
		return;
	}
	for (int32 i = 0; i < Inventory.Num(); ++i)
	{
		if (Inventory[i].Id == Id)
		{
			// schon vorhanden: nur Munition auffuellen
			SaveSlotAmmo(Def->Slot);
			Inventory[i].Reserve = FMath::Max(Inventory[i].Reserve, Def->Reserve);
			Inventory[i].Ammo = Def->Mag;
			EquipEntry(i);
			return;
		}
	}
	FInvEntry E;
	E.Id = Id;
	E.Ammo = Def->Mag;
	E.Reserve = Def->Reserve;
	EquipEntry(Inventory.Add(E));
}

void AWillow_CityCharacter::EquipEntry(int32 Index)
{
	if (!Inventory.IsValidIndex(Index))
	{
		return;
	}
	const FWCItemDef* Def = WCFindItem(Inventory[Index].Id);
	if (!Def || Def->Slot < 0)
	{
		return;
	}
	const int32 S = Def->Slot;
	SaveSlotAmmo(S);
	Equipped[S] = Index;
	WAmmo[S] = Inventory[Index].Ammo;
	WReserve[S] = Inventory[Index].Reserve;
	WMag[S] = Def->Mag;
	WDamage[S] = Def->Damage;
	WInterval[S] = Def->Interval;
	WAuto[S] = Def->bAuto;
	bHasM4 = Equipped[2] >= 0;
	// Modell tauschen
	UStaticMesh* M = Def->Mesh[0] ? LoadObject<UStaticMesh>(nullptr, Def->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	// Manche Modelle kamen in Metern statt Zentimetern (z. B. Thompson: 0,9 cm lang) -> hochskalieren
	const float MeshScale = (M && M->GetBoundingBox().GetSize().X < 5.f) ? 100.f : 1.f;
	if (S == 2 && RifleMesh) { RifleMesh->SetStaticMesh(M); RifleMesh->SetRelativeScale3D(FVector(MeshScale)); RifleMesh->SetRelativeLocation(FVector(Def->Grip, 0.f, -3.f)); RifleFore = Def->Fore; }
	if (S == 1 && PistolMesh) { PistolMesh->SetStaticMesh(M); PistolMesh->SetRelativeScale3D(FVector(MeshScale)); PistolMesh->SetRelativeLocation(FVector(Def->Grip, 0.f, -1.f)); }
	ReloadTimer = 0.f;
	PumpTimer = 0.f;
	CurrentWeapon = -1; // erzwingt Wechsel
	SelectWeapon(S);
}

void AWillow_CityCharacter::BuildLongGuns()
{
	// Langwaffen haengen an der rechten Hand (Lauf nach vorn), Schrotflinte aus Fab, M4 vorerst aus Bausteinen
	LongGunRoot = NewObject<USceneComponent>(this, TEXT("LongGunRoot"));
	LongGunRoot->SetupAttachment(GetCapsuleComponent());
	LongGunRoot->RegisterComponent();
	LongGunRoot->SetRelativeLocation(FVector(28.f, 14.f, 22.f));

	// Sichtbare Kopie der Figur, deren Arme an die Waffe gelegt werden (Original laeuft unsichtbar weiter)
	if (USkeletalMeshComponent* Body = GetMesh())
	{
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		PoseBody = NewObject<UPoseableMeshComponent>(this, TEXT("PoseBody"));
		PoseBody->SetupAttachment(Body);
		PoseBody->SetSkinnedAssetAndUpdate(Body->GetSkeletalMeshAsset());
		PoseBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PoseBody->RegisterComponent();
		for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
		{
			PoseBody->SetMaterial(i, Body->GetMaterial(i));
		}
	}

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	auto MakeMat = [&](const FLinearColor& C, float Rough, float Metal)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base ? Base : LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")), this);
		M->SetVectorParameterValue(TEXT("Color"), C);
		M->SetScalarParameterValue(TEXT("Roughness"), Rough);
		M->SetScalarParameterValue(TEXT("Metallic"), Metal);
		M->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.f);
		return M;
	};
	auto MakeComp = [&](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, Name);
		C->SetupAttachment(LongGunRoot);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->RegisterComponent();
		return C;
	};
	UStaticMesh* SG = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/WillowCity/Weapons/SM_Shotgun.SM_Shotgun"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* SP = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/WillowCity/Weapons/SM_Shotgun_Pump.SM_Shotgun_Pump"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (SG)
	{
		// Modell ist 1 m lang, Mitte im Ursprung: Griff (ca. 18 cm hinter der Mitte) in die Hand
		// Das Schrotflinten-Modell liegt mit dem Schaft bei +X: umdrehen, damit die Muendung nach vorn zeigt
		ShotgunMesh = MakeComp(TEXT("Shotgun"), SG);
		ShotgunMesh->SetRelativeLocationAndRotation(FVector(18.f, 0.f, -2.f), FRotator(0.f, 180.f, 0.f));
		if (SP)
		{
			ShotgunPump = MakeComp(TEXT("ShotgunPump"), SP);
			ShotgunPump->SetRelativeLocationAndRotation(FVector(18.f, 0.f, -2.f), FRotator(0.f, 180.f, 0.f));
		}
	}
	else if (Cube)
	{
		// Ersatz aus Bausteinen, falls das Modell fehlt
		ShotgunMesh = MakeComp(TEXT("Shotgun"), Cube);
		ShotgunMesh->SetRelativeLocation(FVector(30.f, 0.f, 2.f));
		ShotgunMesh->SetRelativeScale3D(FVector(0.9f, 0.04f, 0.06f));
		ShotgunMesh->SetMaterial(0, MakeMat(FLinearColor(0.05f, 0.05f, 0.05f), 0.4f, 0.8f));
	}
	// Gewehr-Platz: Modell wird beim Ausruesten gesetzt (M4, AK-47, AR70, Thompson)
	RifleMesh = MakeComp(TEXT("Rifle"), nullptr);
	RifleMesh->SetRelativeLocation(FVector(12.f, 0.f, -4.f));
	M4Parts.Add(RifleMesh);
	// Pistolen-Modell (M1911, Dienstpistole, Makarov PM) sitzt an der Hand wie die Klotz-Makarov
	if (WeaponRoot)
	{
		PistolMesh = NewObject<UStaticMeshComponent>(this, TEXT("PistolModel"));
		PistolMesh->SetupAttachment(WeaponRoot);
		PistolMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PistolMesh->SetCastShadow(false);
		PistolMesh->SetRelativeLocation(FVector(4.f, 0.f, -1.f));
		PistolMesh->RegisterComponent();
	}
	if (false)
	{
		// M4-Platzhalter: Gehaeuse, Lauf, Magazin, Schaft, Griff, Tragegriff
		struct FP { const TCHAR* N; FVector Pos; FVector Size; FLinearColor C; };
		const FP Parts[] = {
			{ TEXT("M4_Body"),   FVector(10.f, 0.f, 3.f),   FVector(30.f, 4.f, 7.f),  FLinearColor(0.03f, 0.03f, 0.03f) },
			{ TEXT("M4_Barrel"), FVector(42.f, 0.f, 4.f),   FVector(36.f, 3.f, 3.f),  FLinearColor(0.02f, 0.02f, 0.02f) },
			{ TEXT("M4_Hand"),   FVector(32.f, 0.f, 3.5f),  FVector(20.f, 5.f, 6.f),  FLinearColor(0.04f, 0.04f, 0.04f) },
			{ TEXT("M4_Mag"),    FVector(12.f, 0.f, -6.f),  FVector(6.f, 3.f, 14.f),  FLinearColor(0.05f, 0.05f, 0.05f) },
			{ TEXT("M4_Stock"),  FVector(-18.f, 0.f, 1.f),  FVector(24.f, 4.f, 8.f),  FLinearColor(0.03f, 0.03f, 0.03f) },
			{ TEXT("M4_Grip"),   FVector(0.f, 0.f, -5.f),   FVector(4.f, 3.f, 10.f),  FLinearColor(0.03f, 0.03f, 0.03f) },
			{ TEXT("M4_Carry"),  FVector(12.f, 0.f, 9.f),   FVector(14.f, 2.f, 3.f),  FLinearColor(0.03f, 0.03f, 0.03f) },
		};
		for (const FP& P : Parts)
		{
			UStaticMeshComponent* C = MakeComp(P.N, Cube);
			C->SetRelativeLocation(P.Pos);
			C->SetRelativeScale3D(P.Size / 100.f);
			C->SetMaterial(0, MakeMat(P.C, 0.5f, 0.6f));
			M4Parts.Add(C);
		}
	}
	UpdateWeaponVisibility();
}

// Griffpunkte, an den Modellen ausgemessen (cm ab Modellmitte, Lauf nach +X): Pistolengriff, Griffneigung, Auflage der linken Hand
struct FWCGunHold { const TCHAR* Id; float GX, GZ, Tilt, FX, FZ; int32 Left; }; // Left: 0 = Handschutz von unten, 1 = senkrechter Vordergriff, 2 = Pistole beidhaendig
static const FWCGunHold GGunHolds[] = {
	{ TEXT("Shotgun"), -22.5f, 0.6f, 50.f, 14.f, 1.8f, 0 },
	{ TEXT("M4"), -12.9f, -9.6f, 26.f, 15.f, -0.8f, 0 },
	{ TEXT("AK47"), -18.4f, -2.8f, 24.f, 11.f, 3.2f, 0 },
	{ TEXT("AR70"), -19.f, -3.f, 25.f, 10.f, 4.6f, 0 },
	{ TEXT("Tommy"), -7.3f, -2.7f, 14.f, 26.2f, -0.7f, 1 },
	{ TEXT("M1911"), -7.f, -1.9f, 16.f, 0.f, 0.f, 2 },
	{ TEXT("PolicePistol"), -5.5f, -1.f, 18.f, 0.f, 0.f, 2 },
	{ TEXT("MakarovPM"), -4.9f, -1.7f, 12.f, 0.f, 0.f, 2 },
};
static const FWCGunHold& WCGunHold(FName Id)
{
	for (const FWCGunHold& H : GGunHolds) { if (Id == FName(H.Id)) { return H; } }
	return GGunHolds[0];
}

void AWillow_CityCharacter::TickLongGunPose(float DeltaSeconds)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !PoseBody || !LongGunRoot)
	{
		return;
	}
	const bool bPistol = CurrentWeapon == 1;
	UStaticMeshComponent* Gun = bPistol ? PistolMesh.Get() : (CurrentWeapon == 0 ? ShotgunMesh.Get() : RifleMesh.Get());
	const bool bHold = !bClimbing && Gun && Gun->GetStaticMesh() && !bGrabbed && !bThrown && MeleeCool <= 0.12f && !(FxT >= 0.f && FxKind == 4); // beim Packen, Werfen und Schlagen sieht man die Bewegung
	if (PistolMesh && PistolMesh->GetAttachParent() != LongGunRoot)
	{
		PistolMesh->AttachToComponent(LongGunRoot, FAttachmentTransformRules::KeepRelativeTransform);
		PistolMesh->SetRelativeRotation(FRotator::ZeroRotator);
	}
	const bool bFx = FxActive();
	LongGunRoot->SetHiddenInGame(!bHold, true);
	Body->SetVisibility(!bHold && !bFx, false);
	Body->bCastHiddenShadow = false;
	PoseBody->SetVisibility(bHold || bFx);
	if (!bHold)
	{
		if (bFx)
		{
			for (int32 i = 0; i < OutfitMats.Num(); ++i) { if (PoseBody->GetMaterial(i) != OutfitMats[i]) { PoseBody->SetMaterial(i, OutfitMats[i]); } }
			PoseBody->CopyPoseFromSkeletalComponent(Body); ApplyFx(DeltaSeconds);
		}
		return;
	}

	const FWCGunHold& H = WCGunHold(GetEquippedId(CurrentWeapon));
	const FVector MeshBase(-H.GX, 0.f, -H.GZ);   // Griffmitte liegt im Ursprung von LongGunRoot
	float PumpBack = 0.f;
	if (CurrentWeapon == 0 && PumpTimer > 0.f)
	{
		const float T = 1.f - PumpTimer / 0.9f;
		PumpBack = T > 0.35f ? FMath::Sin(PI * FMath::Clamp((T - 0.35f) / 0.6f, 0.f, 1.f)) * 9.f : 0.f;
	}
	Gun->SetRelativeLocation(MeshBase);
	if (ShotgunPump) { ShotgunPump->SetRelativeLocation(MeshBase + FVector(13.f - PumpBack, 0.f, 4.6f)); } // im Modell haengt die Pumpe unter dem Rohr: aufs Rohr setzen

	AimBlend = FMath::FInterpTo(AimBlend, bAiming ? 1.f : 0.f, DeltaSeconds, 12.f);
	const float AimPitch = Controller ? FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch) : 0.f;
	const float Pitch = FMath::Clamp(AimPitch, -40.f, 40.f);
	const float ReloadA = ReloadTimer > 0.f ? FMath::Sin(PI * GetReloadProgress()) : 0.f;
	const FVector Fwd = GetActorForwardVector(), Right = GetActorRightVector(), Up = FVector::UpVector;

	for (int32 i = 0; i < OutfitMats.Num(); ++i)
	{
		if (PoseBody->GetMaterial(i) != OutfitMats[i]) { PoseBody->SetMaterial(i, OutfitMats[i]); }
	}
	PoseBody->CopyPoseFromSkeletalComponent(Body);
	if (bFx) { ApplyFx(DeltaSeconds); }
	auto Bone = [&](const TCHAR* N) { return PoseBody->GetBoneTransformByName(FName(N), EBoneSpaces::WorldSpace); };
	auto Turn = [&](const TCHAR* N, const FQuat& Q)
	{
		FTransform T = Bone(N);
		T.SetRotation((Q * T.GetRotation()).GetNormalized());
		PoseBody->SetBoneTransformByName(FName(N), T, EBoneSpaces::WorldSpace);
	};
	// Schuetzenstand: Oberkoerper nach rechts drehen (linke Schulter nach vorn), Kopf schaut weiter nach vorn
	if (!bPistol)
	{
		const FQuat Blade(Up, FMath::DegreesToRadians(FMath::Lerp(30.f, 44.f, AimBlend)));
		Turn(TEXT("spine_03"), Blade);
		Turn(TEXT("neck_01"), Blade.Inverse());
	}
	const FVector ShR = Bone(TEXT("upperarm_r")).GetLocation(), ShL = Bone(TEXT("upperarm_l")).GetLocation();
	const FVector HeadP = Bone(TEXT("head")).GetLocation(), ShMid = (ShR + ShL) * 0.5f;

	FRotator GunRot = FMath::Lerp(FRotator(bPistol ? -38.f : -24.f, bPistol ? 0.f : -14.f, 0.f), FRotator(Pitch, 0.f, 0.f), AimBlend);
	GunRot.Yaw += GetActorRotation().Yaw;
	GunRot.Pitch += Recoil * 6.f;
	GunRot.Roll = ReloadA * 25.f;
	const FVector Axis = GunRot.Vector();
	FVector Root;
	if (bPistol)
	{
		const FVector Low = ShMid + Fwd * 33.f - Up * 24.f;
		const FVector High = HeadP + Axis * 44.f - Up * 6.f;
		Root = FMath::Lerp(Low, High, AimBlend) - Axis * Recoil * 4.f - Up * ReloadA * 6.f;
	}
	else
	{
		const FBox MB = Gun->GetStaticMesh()->GetBoundingBox();
		const FTransform Rel = Gun->GetRelativeTransform();
		const float RearX = FMath::Min((float)Rel.TransformPosition(FVector(MB.Min.X, 0, 0)).X, (float)Rel.TransformPosition(FVector(MB.Max.X, 0, 0)).X);
		// vor der Schulter, neben dem Kopf (nicht durch den Hals)
		const FVector Pocket = ShR + Fwd * FMath::Lerp(20.f, 11.f, AimBlend) + Right * 3.5f + Up * FMath::Lerp(-9.f, 4.f, AimBlend);
		Root = Pocket - Axis * (RearX + Recoil * 4.f) - Up * ReloadA * 6.f;
	}
	LongGunRoot->SetWorldLocationAndRotation(Root, GunRot);
	const FTransform GunW(GunRot.Quaternion(), Root);
	const FVector GX = GunW.GetUnitAxis(EAxis::X), GY = GunW.GetUnitAxis(EAxis::Y), GZ = GunW.GetUnitAxis(EAxis::Z);

	// Hand aus den echten Knochen ausrichten: F = Handgelenk -> Mittelfinger, A = kleiner Finger -> Zeigefinger
	auto Arm = [&](bool bR, FVector F, FVector A, FVector Wrist, const FVector& Pole, const FVector& Curl, const FVector& IndexCurl) -> float
	{
		const FString Sx = bR ? TEXT("_r") : TEXT("_l");
		auto N = [&](const TCHAR* B) { return FName(*(FString(B) + Sx)); };
		F.Normalize();
		A = (A - F * (A | F)).GetSafeNormal();
		FTransform TU = PoseBody->GetBoneTransformByName(N(TEXT("upperarm")), EBoneSpaces::WorldSpace);
		FTransform TL = PoseBody->GetBoneTransformByName(N(TEXT("lowerarm")), EBoneSpaces::WorldSpace);
		FTransform TH = PoseBody->GetBoneTransformByName(N(TEXT("hand")), EBoneSpaces::WorldSpace);
		AnimationCore::SolveTwoBoneIK(TU, TL, TH, Pole, Wrist, false, 1.0, 1.0);
		PoseBody->SetBoneTransformByName(N(TEXT("upperarm")), TU, EBoneSpaces::WorldSpace);
		PoseBody->SetBoneTransformByName(N(TEXT("lowerarm")), TL, EBoneSpaces::WorldSpace);
		PoseBody->SetBoneTransformByName(N(TEXT("hand")), TH, EBoneSpaces::WorldSpace);
		auto Loc = [&](const TCHAR* B) { return PoseBody->GetBoneTransformByName(N(B), EBoneSpaces::WorldSpace).GetLocation(); };
		const FVector HandP = Loc(TEXT("hand"));
		const FVector F0 = (Loc(TEXT("middle_01")) - HandP).GetSafeNormal();
		const FVector A0 = (Loc(TEXT("index_01")) - Loc(TEXT("pinky_01"))).GetSafeNormal();
		const FQuat Q = FRotationMatrix::MakeFromXY(F, A).ToQuat() * FRotationMatrix::MakeFromXY(F0, A0).ToQuat().Inverse();
		TH = PoseBody->GetBoneTransformByName(N(TEXT("hand")), EBoneSpaces::WorldSpace);
		TH.SetRotation((Q * TH.GetRotation()).GetNormalized());
		PoseBody->SetBoneTransformByName(N(TEXT("hand")), TH, EBoneSpaces::WorldSpace);
		// Finger um die Querachse zur Handflaeche kruemmen
		const FVector K = bR ? -A : A;
		for (const TCHAR* Fi : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
		{
			const FVector& C = FCString::Strcmp(Fi, TEXT("index")) == 0 ? IndexCurl : Curl;
			// Zielrichtung jedes Glieds direkt vorgeben (unabhaengig von der Fingerhaltung der Laufanimation)
			float Sum = 0.f;
			for (int32 g = 1; g <= 3; ++g)
			{
				Sum += C[g - 1];
				const FName BN(*FString::Printf(TEXT("%s_%02d%s"), Fi, g, *Sx));
				FTransform T = PoseBody->GetBoneTransformByName(BN, EBoneSpaces::WorldSpace);
				FVector Cur;
				if (g < 3) { Cur = PoseBody->GetBoneTransformByName(FName(*FString::Printf(TEXT("%s_%02d%s"), Fi, g + 1, *Sx)), EBoneSpaces::WorldSpace).GetLocation() - T.GetLocation(); }
				else { Cur = T.GetUnitAxis(EAxis::X) * (bR ? -1.f : 1.f); }
				const FVector Want = F.RotateAngleAxis(Sum, K);
				T.SetRotation((FQuat::FindBetweenNormals(Cur.GetSafeNormal(), Want) * T.GetRotation()).GetNormalized());
				PoseBody->SetBoneTransformByName(BN, T, EBoneSpaces::WorldSpace);
			}
		}
		return FVector::Dist(HandP, Wrist);
	};
	// Rechte Hand: Faust um den Pistolengriff, Zeigefinger zum Abzug
	const float TiltR = FMath::DegreesToRadians(H.Tilt);
	const FVector GripUp = GZ * FMath::Cos(TiltR) + GX * FMath::Sin(TiltR), GripF = GX * FMath::Cos(TiltR) - GZ * FMath::Sin(TiltR);
	const FVector FR = (GripF * 0.9f - GY * 0.43f).GetSafeNormal();
	const float ErrR = Arm(true, FR, GripUp, Root - FR * 7.5f + GY * 2.6f, ShR + Right * 35.f - Up * 60.f - Fwd * 15.f, FVector(55, 80, 45), FVector(12, 45, 25));
	// Linke Hand
	float ErrL = 0.f;
	const FVector PoleL = ShL - Right * 12.f - Up * 60.f + Fwd * 10.f;
	if (H.Left == 2)
	{
		const FVector FL = (GripF * 0.8f + GY * 0.6f).GetSafeNormal();
		ErrL = Arm(false, FL, GripUp, Root + GX * 2.2f - GripUp * 1.2f - FL * 7.5f - GY * 3.2f, PoleL, FVector(50, 70, 40), FVector(50, 70, 40));
	}
	else
	{
		const FVector Fore = Root + GX * (H.FX - H.GX - PumpBack) + GZ * (H.FZ - H.GZ);
		if (H.Left == 1)
		{
			const FVector FL = (GX * 0.9f + GY * 0.43f).GetSafeNormal();
			ErrL = Arm(false, FL, GZ, Fore - FL * 7.5f - GY * 2.6f, PoleL, FVector(55, 80, 45), FVector(55, 80, 45));
		}
		else
		{
			const FVector FL = (GX * 0.6f + GY * 0.8f).GetSafeNormal();
			ErrL = Arm(false, FL, (GX * 0.8f - GY * 0.6f), Fore - FL * 6.5f - GZ * 2.6f, PoleL, FVector(35, 60, 35), FVector(35, 60, 35));
		}
	}
	HoldErrR = ErrR; HoldErrL = ErrL;
}

void AWillow_CityCharacter::UpdateWeaponVisibility()
{
	if (WeaponRoot)
	{
		WeaponRoot->SetVisibility(CurrentWeapon == 1, true);
		const bool bModel = PistolMesh && PistolMesh->GetStaticMesh() != nullptr;
		for (UStaticMeshComponent* C : WeaponParts) { if (C) { C->SetVisibility(false); } } // Klotz-Makarov entfernt
		if (PistolMesh) { PistolMesh->SetVisibility(CurrentWeapon == 1 && bModel); }
		if (MuzzleFlashMesh) { MuzzleFlashMesh->SetVisibility(false); }
	}
	if (ShotgunMesh) { ShotgunMesh->SetVisibility(CurrentWeapon == 0); }
	if (ShotgunPump) { ShotgunPump->SetVisibility(CurrentWeapon == 0); }
	for (UStaticMeshComponent* C : M4Parts) { if (C) { C->SetVisibility(CurrentWeapon == 2 && Equipped[2] >= 0); } }
	if (MuzzleFlash && LongGunRoot && WeaponRoot)
	{
		// Muendungsfeuer an die aktive Waffe
		if (CurrentWeapon == 1)
		{
			MuzzleFlash->AttachToComponent(LongGunRoot, FAttachmentTransformRules::KeepRelativeTransform);
			MuzzleFlash->SetRelativeLocation(FVector(17.f, 0.f, 6.f));
			MuzzleFlashMesh->AttachToComponent(LongGunRoot, FAttachmentTransformRules::KeepRelativeTransform);
			MuzzleFlashMesh->SetRelativeLocation(FVector(18.f, 0.f, 6.f));
		}
		else
		{
			const float Tip = CurrentWeapon == 0 ? 70.f : 62.f;
			MuzzleFlash->AttachToComponent(LongGunRoot, FAttachmentTransformRules::KeepRelativeTransform);
			MuzzleFlash->SetRelativeLocation(FVector(Tip, 0.f, 3.f));
			MuzzleFlashMesh->AttachToComponent(LongGunRoot, FAttachmentTransformRules::KeepRelativeTransform);
			MuzzleFlashMesh->SetRelativeLocation(FVector(Tip + 1.f, 0.f, 3.f));
		}
	}
}

void AWillow_CityCharacter::ServerFire_Implementation(const FVector& Start, const FVector& Dir, int32 Pellets, float SpreadDeg, float Dmg)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WCShot), true, this);
	FVector FirstImpact = Start + Dir.GetSafeNormal() * 12000.f;
	bool bHitPawn = false;
	const int32 N = FMath::Clamp(Pellets, 1, 12);
	for (int32 i = 0; i < N; ++i)
	{
		const FVector D = N > 1 || SpreadDeg > 0.f ? FMath::VRandCone(Dir.GetSafeNormal(), FMath::DegreesToRadians(SpreadDeg)) : Dir.GetSafeNormal();
		FHitResult Hit;
		const FVector End = Start + D * (N > 1 ? 4000.f : 12000.f); // Schrot traegt nicht weit
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			if (i == 0) { FirstImpact = Hit.ImpactPoint; }
			if (AActor* A = Hit.GetActor())
			{
				UGameplayStatics::ApplyPointDamage(A, Dmg, D, Hit, Controller, this, nullptr);
				bHitPawn |= Cast<APawn>(A) != nullptr;
			}
			if (UPrimitiveComponent* Prim = Hit.GetComponent())
			{
				if (Prim->IsSimulatingPhysics())
				{
					Prim->AddImpulseAtLocation(D * 25000.f / N, Hit.ImpactPoint);
				}
			}
		}
	}
	MulticastFireFX(FirstImpact, bHitPawn);
}

void AWillow_CityCharacter::MulticastFireFX_Implementation(const FVector& Impact, bool bHit)
{
	PlayFireFX(Impact, bHit);
}

void AWillow_CityCharacter::PlayFireFX(const FVector& Impact, bool bHit)
{
	FlashTimer = 0.06f;
	Recoil = CurrentWeapon == 0 ? 2.f : (CurrentWeapon == 2 ? 0.5f : 1.f);
	if (MuzzleFlash) { MuzzleFlash->SetIntensity(9000.f); }
	if (MuzzleFlashMesh) { MuzzleFlashMesh->SetVisibility(true); }
	if (bHit && IsLocallyControlled()) { HitMarkerTimer = 0.25f; }
	EjectCase();
	// Schussgeraeusch, falls im Projekt eines liegt (z. B. /Game/WillowCity/Audio/S_Makarov)
	if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, TEXT("/Game/WillowCity/Audio/S_Makarov.S_Makarov"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Snd, GetActorLocation());
	}
}

float AWillow_CityCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// Nur Zombies verletzen (kein Eigenbeschuss im Koop)
	if (!HasAuthority() || bPlayerDead || !(Cast<AWCZombie>(DamageCauser) || Cast<AWCGegner>(DamageCauser) || DamageCauser == this))
	{
		return 0.f;
	}
	Health = FMath::Max(0.f, Health - DamageAmount);
	if (Health <= 0.f)
	{
		bPlayerDead = true;
		GetCharacterMovement()->DisableMovement();
	}
	OnRep_Health();
	return DamageAmount;
}

void AWillow_CityCharacter::OnRep_Health()
{
	if (Health < LastHealth) { DamageFlash = 1.f; }
	LastHealth = Health;
}

// ---------------------------------------------------------------- Verletzungen
void AWillow_CityCharacter::AddBleed(int32 N)
{
	if (!HasAuthority() || bPlayerDead) { return; }
	Bleed = FMath::Clamp(Bleed + N, 0, 3); BleedHeal = 0.f; BleedT = FMath::Min(BleedT, 0.6f);
}

void AWillow_CityCharacter::Knock(const FVector& V) { if (HasAuthority() && !IsThrown()) { LaunchCharacter(V, false, false); } }

void AWillow_CityCharacter::Grab(AActor* By, float Time)
{
	if (!HasAuthority() || bPlayerDead) { return; }
	SetActorRotation(FRotator(0.f, (By->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f));
	if (GetCapsuleComponent()) { GetCapsuleComponent()->IgnoreActorWhenMoving(By, true); LastGrab = By; }
	GrabbedBy = By; bGrabbed = true; ThrownT = Time + 0.2f; GetCharacterMovement()->StopMovementImmediately(); MultiAnimC(2);
}

void AWillow_CityCharacter::Release() { GrabbedBy = nullptr; bGrabbed = false; ThrownT = 0.f; if (!bPlayerDead) { GetCharacterMovement()->SetMovementMode(MOVE_Falling); } }

void AWillow_CityCharacter::Throw(const FVector& V)
{
	if (!HasAuthority()) { return; }
	UE_LOG(LogTemp, Log, TEXT("WC_WURF von %s mit %s Modus %d"), *GetActorLocation().ToCompactString(), *V.ToCompactString(), (int32)GetCharacterMovement()->MovementMode);
	GrabbedBy = nullptr; bGrabbed = false; ThrownT = 2.6f; GetCharacterMovement()->SetMovementMode(MOVE_Falling); if (AirBrake < 0.f) { AirBrake = GetCharacterMovement()->BrakingDecelerationFalling; AirFric = GetCharacterMovement()->FallingLateralFriction; } GetCharacterMovement()->BrakingDecelerationFalling = 0.f; GetCharacterMovement()->FallingLateralFriction = 0.f; GetCharacterMovement()->bUseSeparateBrakingFriction = false; LaunchCharacter(V, true, true); MultiAnimC(3);
	if (!IsLocallyControlled()) { ClientThrow(GetActorLocation(), V); }
}

void AWillow_CityCharacter::ClientThrow_Implementation(FVector From, FVector V)
{
	SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics); GetCharacterMovement()->SetMovementMode(MOVE_Falling); if (AirBrake < 0.f) { AirBrake = GetCharacterMovement()->BrakingDecelerationFalling; AirFric = GetCharacterMovement()->FallingLateralFriction; } GetCharacterMovement()->BrakingDecelerationFalling = 0.f; GetCharacterMovement()->FallingLateralFriction = 0.f; GetCharacterMovement()->bUseSeparateBrakingFriction = false; bThrown = true; LaunchCharacter(V, true, true);
}

void AWillow_CityCharacter::ClientPut_Implementation(FVector At) { GetCharacterMovement()->StopMovementImmediately(); SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics); }

void AWillow_CityCharacter::PutAt(const FVector& At)
{
	GetCharacterMovement()->StopMovementImmediately(); SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	if (!IsLocallyControlled()) { ClientPut(At); }
}

void AWillow_CityCharacter::LandedThrown()
{
	if (HasAuthority() && ThrownT > 0.f && ThrownT > 0.75f) { UE_LOG(LogTemp, Log, TEXT("WC_WURF gelandet bei %s Tempo %s nach %.2f s"), *GetActorLocation().ToCompactString(), *GetCharacterMovement()->Velocity.ToCompactString(), 2.6f - ThrownT); }
	if (HasAuthority() && ThrownT > 0.f && !bGrabbed && !bPlayerDead)
	{
		// Aufprall nach dem Wurf: Schaden, manchmal eine Blutung, kurz liegen
		if (LastGrab.IsValid()) { GetCapsuleComponent()->IgnoreActorWhenMoving(LastGrab.Get(), false); LastGrab = nullptr; }
		ThrownT = 0.75f; GetCharacterMovement()->Velocity *= 0.35f;
		UGameplayStatics::ApplyDamage(this, 14.f, nullptr, this, nullptr);
		if (FMath::FRand() < 0.4f) { AddBleed(1); }
		bThrown = false; MultiAnimC(4);
	}
}

void AWillow_CityCharacter::MultiAnimC_Implementation(uint8 What)
{
	UAnimInstance* A = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr; if (!A) { return; }
	auto Play = [A](const TCHAR* Seq, float Rate, float Out) { A->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion); if (UAnimSequenceBase* S = LoadObject<UAnimSequenceBase>(nullptr, Seq, nullptr, LOAD_NoWarn | LOAD_Quiet)) { A->PlaySlotAnimationAsDynamicMontage(S, TEXT("DefaultSlot"), 0.06f, Out, Rate); } };
	if (What == 1) { Play(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"), 1.6f, 0.15f); }
	else if (What == 2) { GrabT = 0.f; }
	else if (What == 3) { FlyT = 0.f; FxKind = 0; FxT = -1.f; }
	else if (What >= 4) { FxKind = What; FxT = 0.f; }   // 4 Aufprall und Aufstehen, 5 Schlag, 6 Biss
}

void AWillow_CityCharacter::ApplyFx(float Dt)
{
	if (!PoseBody) { return; }
	FWCPose P(PoseBody); const float Tm = GetWorld()->GetTimeSeconds();
	if (!bGrabbed && GrabT > 0.f && !bThrown) { GrabOut = 0.3f; }   // losgelassen: weich zurueck in die normale Haltung
	if (bThrown) { GrabOut = 0.f; }
	if (bGrabbed || GrabOut > 0.f)
	{
		// Gepackt: am Kragen hochgehoben, Kopf im Nacken, Haende druecken gegen den Gegner, Beine strampeln
		if (bGrabbed) { GrabT += Dt; GrabOut = 0.f; } else { GrabT = 0.f; GrabOut = FMath::Max(0.f, GrabOut - Dt); }
		const float A = bGrabbed ? FWCPose::Up(GrabT, 0.f, 0.28f) : FMath::SmoothStep(0.f, 1.f, GrabOut / 0.3f), Sh = FMath::Sin(Tm * 31.f), K = Tm * 15.f;
		P.Move(TEXT("pelvis"), FVector(Sh * 1.6f, -6.f, 9.f + 2.f * FMath::Sin(Tm * 23.f)) * A);
		P.Spine(-16.f * A + 5.f * Sh * A); P.Twist(TEXT("spine_03"), 9.f * FMath::Sin(Tm * 12.f) * A); P.Head(-24.f * A + 6.f * Sh * A, 16.f * FMath::Sin(Tm * 9.f) * A, 8.f * Sh * A);
		for (float S : { -1.f, 1.f })
		{
			const float W = FMath::Sin(Tm * 17.f + S * 1.3f), Kk = FMath::Sin(K + S * 1.5f);
			P.Arm(S, FVector(S * 0.45f, 0.75f + 0.18f * W, 0.10f + 0.35f * W), FVector(-S * 0.35f, 0.80f, 0.45f + 0.3f * W), A);
			P.Leg(S, FVector(S * 0.16f, 0.50f * Kk + 0.12f, -0.85f), FVector(S * 0.05f, -0.75f + 0.55f * Kk, -0.75f), A);
		}
		return;
	}
	GrabT = 0.f;
	if (bThrown)
	{
		// Flug: ganze Drehung in der Luft, Arme und Beine rudern
		FlyT += Dt; const float A = FWCPose::Up(FlyT, 0.f, 0.2f), Spin = -330.f * FMath::Clamp(FlyT / 1.0f, 0.f, 1.f) * 1.f;
		FTransform Pe = P.Get(TEXT("pelvis")); Pe.SetRotation((FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(24.f * FMath::Sin(FlyT * 5.f))) * FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(-Spin)) * Pe.GetRotation()).GetNormalized()); P.Set(TEXT("pelvis"), Pe);
		const FQuat R(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(-Spin));
		P.Spine(18.f * FMath::Sin(FlyT * 7.f) * A); P.Head(-20.f * A, 20.f * FMath::Sin(FlyT * 11.f) * A, 0.f);
		for (float S : { -1.f, 1.f })
		{
			const float W = FlyT * 13.f + S * 1.7f; const FVector Au = R.RotateVector(FVector(S * 0.8f, 0.55f * FMath::Cos(W), 0.6f * FMath::Sin(W))), Al = R.RotateVector(FVector(S * 0.45f, 0.8f * FMath::Cos(W + 0.7f), 0.75f * FMath::Sin(W + 0.7f)));
			const FVector Lu = R.RotateVector(FVector(S * 0.30f, 0.65f * FMath::Sin(FlyT * 10.f + S * 1.6f), -0.8f)), Ll = R.RotateVector(FVector(S * 0.15f, -0.55f + 0.4f * FMath::Sin(FlyT * 10.f + S * 1.6f), -0.75f));
			P.Arm(S, Au, Al, A); P.Leg(S, Lu, Ll, A);
		}
		return;
	}
	FlyT = 0.f;
	if (FxT >= 0.f)
	{
		FxT += Dt; const float T = FxT;
		if (FxKind == 4)
		{
			// Aufprall: auf dem Ruecken landen, ueber die Seite rollen, auf ein Knie, aufstehen (1,5 s)
			const float Lie = 1.f - FWCPose::Up(T, 0.55f, 1.05f), Kn = FWCPose::Bump(T, 0.5f, 0.8f, 0.95f, 1.5f), Hit = FMath::Exp(-T * 9.f), Roll = FWCPose::Up(T, 0.12f, 0.62f);
			FTransform Pe = P.Get(TEXT("pelvis")); const FVector Pl = Pe.GetLocation();
			const FQuat Q = FQuat(FVector(0.f, 0.f, 1.f), FMath::DegreesToRadians(30.f * Roll * Lie)) * FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(86.f * Lie + 16.f * Kn * -1.f)) * FQuat(FVector(0.f, 0.f, 1.f), FMath::DegreesToRadians(150.f * Roll * Lie));
			Pe.SetRotation((Q * Pe.GetRotation()).GetNormalized()); Pe.SetLocation(FVector(Pl.X, Pl.Y - 18.f * Lie, FMath::Lerp(Pl.Z - 27.f * Kn, 19.f + 10.f * Hit, Lie))); P.Set(TEXT("pelvis"), Pe);
			P.Spine(34.f * Kn + 14.f * Lie + 20.f * Hit); P.Head(18.f * Kn - 14.f * Hit, 0.f, 10.f * Lie);
			for (float S : { -1.f, 1.f })
			{
				P.Arm(S, Q.RotateVector(FVector(S * 0.75f, 0.35f, -0.35f + 0.5f * Hit)), Q.RotateVector(FVector(S * 0.2f, 0.8f, -0.3f)), FMath::Max(Lie, 0.75f * Kn));
				if (Lie > 0.02f) { P.Leg(S, Q.RotateVector(FVector(S * 0.2f, 0.55f + S * 0.2f, -0.75f)), Q.RotateVector(FVector(S * 0.1f, -0.65f, -0.7f)), Lie); }
				else { P.Leg(S, S < 0.f ? FVector(-0.15f, 0.85f, -0.35f) : FVector(0.15f, -0.10f, -0.95f), S < 0.f ? FVector(0.f, -0.05f, -1.f) : FVector(0.05f, -0.95f, -0.18f), Kn); }
			}
			if (T > 1.5f) { FxT = -1.f; FxKind = 0; }
		}
		else if (FxKind == 5)
		{
			// Schlag: Kopf fliegt zur Seite, Oberkoerper dreht weg, ein Arm geht hoch
			const float A = FMath::Exp(-T * 5.f) * FWCPose::Up(T, 0.f, 0.1f), Sd = JerkS;
			P.Twist(TEXT("spine_02"), 24.f * A * Sd); P.Spine(-13.f * A); P.Lean(TEXT("spine_03"), 10.f * A * Sd); P.Head(-10.f * A, 34.f * A * Sd, 16.f * A * Sd); P.Arm(Sd, FVector(Sd * 0.55f, 0.55f, 0.25f), FVector(-Sd * 0.2f, 0.5f, 0.85f), 0.8f * A); P.Move(TEXT("pelvis"), FVector(4.f * Sd, -7.f, 0.f) * A);
			if (T > 0.6f) { FxT = -1.f; FxKind = 0; }
		}
		else if (FxKind == 6)
		{
			// Biss: zusammenkruemmen, Schulter hoch, Hand an den Hals
			const float A = FWCPose::Bump(T, 0.f, 0.16f, 0.75f, 1.35f), Sh = FMath::Sin(T * 44.f) * FMath::Exp(-T * 4.f);
			P.Spine(22.f * A + 7.f * Sh); P.Lean(TEXT("spine_04"), 13.f * A); P.Head(8.f * A, -14.f * A + 9.f * Sh, 22.f * A); P.Move(TEXT("pelvis"), FVector(0.f, -5.f * A, 0.f));
			P.Arm(1.f, FVector(0.35f, 0.75f, -0.25f), FVector(-0.45f, 0.10f, 0.95f), A);
			if (T > 1.4f) { FxT = -1.f; FxKind = 0; }
		}
		else { FxT = -1.f; }
	}
	if (JerkT >= 0.f)
	{
		// Schmerzzucken bei Blutung
		JerkT += Dt; const float A = FWCPose::Bump(JerkT, 0.f, 0.06f, 0.16f, 0.5f) * (0.6f + 0.2f * Bleed), Sh = FMath::Sin(JerkT * 55.f) * FMath::Exp(-JerkT * 6.f);
		P.Spine(13.f * A + 4.f * Sh); P.Twist(TEXT("spine_02"), 9.f * A * JerkS + 5.f * Sh); P.Head(13.f * A, 10.f * Sh, 11.f * A * JerkS); P.Arm(JerkS, FVector(JerkS * 0.35f, 0.45f, -0.75f), FVector(-JerkS * 0.65f, 0.6f, 0.1f), 0.6f * A); if (JerkT > 0.55f) { JerkT = -1.f; }
	}
}

void AWillow_CityCharacter::MeleePressed()
{
	if (bPlayerDead || IsThrown() || bGrabbed || MeleeCool > 0.f) { return; }
	MeleeCool = 0.55f; ServerMelee();
}

void AWillow_CityCharacter::ServerMelee_Implementation()
{
	if (bPlayerDead || bGrabbed) { return; }
	MultiAnimC(1);
	TArray<FHitResult> Hits; const FVector A = GetActorLocation() + FVector(0.f, 0.f, 25.f), B = A + FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector() * 150.f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(WCMelee), false, this);
	GetWorld()->SweepMultiByObjectType(Hits, A, B, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(45.f), Q);
	TSet<AActor*> Done;
	for (const FHitResult& H : Hits)
	{
		AActor* X = H.GetActor(); if (!X || Done.Contains(X) || !X->IsA(AWCGegner::StaticClass())) { continue; }
		Done.Add(X); UGameplayStatics::ApplyDamage(X, 20.f, Controller, this, nullptr);
	}
}

void AWillow_CityCharacter::ServerBandage_Implementation() { Bleed = FMath::Max(0, Bleed - 2); Health = FMath::Min(100.f, Health + 12.f); LastHealth = Health; BleedHeal = 0.f; }

void AWillow_CityCharacter::ServerRevive_Implementation()
{
	// Nochmal: alle wieder auf die Beine, laufender Kampf beginnt von vorn am Hallentor
	AWCKampf* K = AWCKampf::Get(GetWorld(), false); const bool bFight = K && K->IsRunning(); int32 i = 0;
	for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It)
	{
		It->Health = It->LastHealth = 100.f; It->bPlayerDead = false; It->Bleed = 0; It->bGrabbed = false; It->GrabbedBy = nullptr; It->ThrownT = 0.f;
		It->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		if (bFight) { It->PutAt(FVector(2900.f + 90.f * i++, 1550.f, 115.f)); }
	}
	if (bFight) { K->Reset_(); K->Start(); }
}

void AWillow_CityCharacter::DropBlood()
{
	// Blutstropfen am Boden: hoechstens 60, der aelteste wird ersetzt
	FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(WCBlood), false, this); const FVector A = GetActorLocation() + FVector(FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(-14.f, 14.f), 0.f);
	if (!GetWorld()->LineTraceSingleByChannel(H, A, A - FVector(0.f, 0.f, 260.f), ECC_Visibility, Q)) { return; }
	if (!Drops)
	{
		Drops = NewObject<UInstancedStaticMeshComponent>(this); Drops->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"))); Drops->SetUsingAbsoluteLocation(true); Drops->SetUsingAbsoluteRotation(true); Drops->SetUsingAbsoluteScale(true);
		Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision); Drops->SetCastShadow(false); Drops->SetupAttachment(RootComponent); Drops->RegisterComponent(); Drops->SetWorldTransform(FTransform::Identity);
		if (UMaterialInterface* B = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"))) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(B, this); M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.11f, 0.004f, 0.004f)); M->SetScalarParameterValue(TEXT("Roughness"), 0.45f); Drops->SetMaterial(0, M); }
	}
	const float R = FMath::FRandRange(0.03f, 0.075f); const FTransform T(FRotationMatrix::MakeFromZ(H.ImpactNormal).Rotator(), H.ImpactPoint + H.ImpactNormal * 0.4f, FVector(R, R * FMath::FRandRange(0.7f, 1.2f), 0.004f));
	if (Drops->GetInstanceCount() < 60) { Drops->AddInstance(T, true); } else { Drops->UpdateInstanceTransform(DropNext, T, true, true, true); DropNext = (DropNext + 1) % 60; }
}

void AWillow_CityCharacter::TickInjuries(float Dt)
{
	MeleeCool = FMath::Max(0.f, MeleeCool - Dt);
	// Im Flug nach einem Wurf nicht abbremsen (sonst faellt man nach einem Meter herunter)
	{
		UCharacterMovementComponent* Mv = GetCharacterMovement();
		const bool bFly = bThrown || (HasAuthority() && ThrownT > 0.f && !bGrabbed);
		if (bFly && AirBrake < 0.f) { AirBrake = Mv->BrakingDecelerationFalling; AirFric = Mv->FallingLateralFriction; Mv->BrakingDecelerationFalling = 0.f; Mv->FallingLateralFriction = 0.f; Mv->bUseSeparateBrakingFriction = false; }
		else if (!bFly && AirBrake >= 0.f) { Mv->BrakingDecelerationFalling = AirBrake; Mv->FallingLateralFriction = AirFric; Mv->bUseSeparateBrakingFriction = bSepBrake; AirBrake = -1.f; }
	}
	if (HasAuthority())
	{
		ThrownT = FMath::Max(0.f, ThrownT - Dt); bThrown = ThrownT > 0.75f && !bGrabbed; // die letzten 0,75 s liegt er am Boden
		if (GrabbedBy.IsValid())
		{
			const FVector Hold = GrabbedBy->GetActorLocation() + GrabbedBy->GetActorForwardVector() * 68.f + FVector(0.f, 0.f, 24.f);
			SetActorLocation(FMath::VInterpTo(GetActorLocation(), Hold, Dt, 14.f), false, nullptr, ETeleportType::TeleportPhysics); GetCharacterMovement()->StopMovementImmediately(); HoldLoc = GetActorLocation();
			if (ThrownT <= 0.f) { Release(); }
		}
		else if (bGrabbed) { Release(); }
		if (Bleed > 0 && !bPlayerDead)
		{
			// Blutung: 1 bis 3 Leben je 1,5 s, jede Stufe klingt nach 25 s von selbst ab, Verband hilft sofort
			BleedT -= Dt; BleedHeal += Dt;
			if (BleedT <= 0.f) { BleedT = 1.5f; Health = FMath::Max(0.f, Health - Bleed * 1.f); if (Health <= 0.f) { bPlayerDead = true; GetCharacterMovement()->DisableMovement(); } }
			if (BleedHeal > 25.f) { BleedHeal = 0.f; --Bleed; }
		}
	}
	else if (bGrabbed && !HoldLoc.IsZero()) { GetCharacterMovement()->StopMovementImmediately(); SetActorLocation(FMath::VInterpTo(GetActorLocation(), HoldLoc, Dt, 14.f), false, nullptr, ETeleportType::TeleportPhysics); }
	if (Bleed > 0 && !bPlayerDead) { BleedDrop -= Dt; if (BleedDrop <= 0.f) { BleedDrop = FMath::FRandRange(0.5f, 1.f) / Bleed; DropBlood(); } }
	if (Bleed > 0 && !bPlayerDead && !bGrabbed && !bThrown && FxT < 0.f && JerkT < 0.f) { JerkWait -= Dt; if (JerkWait <= 0.f) { JerkWait = FMath::FRandRange(3.2f, 6.5f) / FMath::Sqrt((float)Bleed); JerkT = 0.f; JerkS = FMath::RandBool() ? 1.f : -1.f; } }
	// Wackeln der Kamera: gepackt leicht, Aufprall kraeftig
	if (IsLocallyControlled() && Controller && (bGrabbed || (FxKind == 4 && FxT >= 0.f && FxT < 0.35f))) { const float Am = bGrabbed ? 0.22f : 0.9f * (1.f - FxT / 0.35f); FRotator Rr = Controller->GetControlRotation(); Rr.Pitch += FMath::FRandRange(-Am, Am); Rr.Yaw += FMath::FRandRange(-Am, Am); Controller->SetControlRotation(Rr); }
	if (IsLocallyControlled())
	{
		APlayerController* PC = Cast<APlayerController>(Controller);
		const bool bKey = PC && PC->IsInputKeyDown(EKeys::H);
		if (PC && PC->WasInputKeyJustPressed(EKeys::V)) { MeleePressed(); }
		if ((bKey || bBandaging) && CountItem(TEXT("Bandage")) > 0 && (Bleed > 0 || Health < 99.f) && !bPlayerDead && !bGrabbed)
		{
			BandageT += Dt;
			if (BandageT >= 2.2f) { BandageT = 0.f; bBandaging = false; for (int32 i = 0; i < Inventory.Num(); ++i) { if (Inventory[i].Id == FName(TEXT("Bandage"))) { if (--Inventory[i].Count <= 0) { Inventory[i].Count = 0; } break; } } ServerBandage(); }
		}
		else if (!bKey) { BandageT = FMath::Max(0.f, BandageT - Dt * 2.f); }
	}
}

void AWillow_CityCharacter::ServerStartZombies_Implementation()
{
	AWCZombieDirector* D = nullptr;
	for (TActorIterator<AWCZombieDirector> It(GetWorld()); It; ++It) { D = *It; break; }
	if (!D) { D = GetWorld()->SpawnActor<AWCZombieDirector>(AWCZombieDirector::StaticClass()); }
	if (D) { D->StartWaves(); }
}

void AWillow_CityCharacter::ServerRestartZombies_Implementation()
{
	// Alle Spieler wiederbeleben, Wellen neu starten
	for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It)
	{
		It->Health = 100.f;
		It->bPlayerDead = false;
		It->LastHealth = 100.f;
		It->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	ServerStartZombies_Implementation();
}

void AWillow_CityCharacter::ServerEnterCar_Implementation(AWCCar* Car)
{
	if (Car && FVector::Dist(Car->GetActorLocation(), GetActorLocation()) < Car->HalfL + 380.f) { Car->Enter(this); }
}

void AWillow_CityCharacter::UpdateTalkFocus()
{
	// Naechste ansprechbare Figur vor einem (oder die Umkleidetuer), naechstes Auto
	FocusedTalk = NAME_None;
	FocusedCar = nullptr;
	const FVector L = GetActorLocation();
	const FVector F = GetActorForwardVector();
	float Best = 230.f;
	for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It)
	{
		if (It->TalkId.IsNone()) { continue; }
		const FVector D = It->GetActorLocation() - L;
		const float Dist = D.Size2D();
		if (Dist < Best && FVector::DotProduct(D.GetSafeNormal2D(), F) > 0.2f) { Best = Dist; FocusedTalk = It->TalkId; }
	}
	if (FocusedTalk.IsNone() && FVector::Dist2D(L, WCOrte::Map(FVector(4480.f, 3560.f, 0.f))) < 180.f) { FocusedTalk = TEXT("LOCKER"); }
	float BestCar = 190.f;
	for (TActorIterator<AWCCar> It(GetWorld()); It; ++It)
	{
		// Abstand zur Karosserie (auch lange Busse), das naechste Auto gewinnt
		const FVector C = It->GetActorTransform().InverseTransformPosition(L);
		const float Dc = FVector2D(FMath::Max(0.f, FMath::Abs(C.X) - It->HalfL), FMath::Max(0.f, FMath::Abs(C.Y) - It->HalfW)).Size();
		if (!It->HasDriver() && Dc < BestCar && FMath::Abs(C.Z) < 350.f) { BestCar = Dc; FocusedCar = *It; }
	}
}

void AWillow_CityCharacter::InventoryPressed()
{
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (AWCHUD* HUD = PC->GetHUD<AWCHUD>())
		{
			HUD->ToggleInventory();
		}
	}
}

void AWillow_CityCharacter::PausePressed()
{
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (AWCHUD* HUD = PC->GetHUD<AWCHUD>())
		{
			HUD->TogglePauseMenu();
		}
	}
}

void AWillow_CityCharacter::AimPressed()
{
	bAiming = true;
	if (!HasAuthority()) { ServerSetAim(true); }
}

void AWillow_CityCharacter::AimReleased()
{
	bAiming = false;
	if (!HasAuthority()) { ServerSetAim(false); }
}

void AWillow_CityCharacter::ServerSetAim_Implementation(bool bNewAim) { bAiming = bNewAim; }

void AWillow_CityCharacter::ReloadPressed()
{
	const int32 W = CurrentWeapon;
	if (ReloadTimer > 0.f || WAmmo[W] >= WMag[W] || WReserve[W] <= 0)
	{
		return;
	}
	// Ein Nachlade-Vorgang fuer alle Waffen (alle Patronen auf einmal), angezeigt als drehender Kreis
	ReloadTimer = W == 0 ? 1.4f : (W == 2 ? 2.0f : ReloadTime);
	ReloadTotal = ReloadTimer;
}

// Ausgeworfene Huelse: hoechstens 5 Stueck je Figur, einfache Flugbahn ohne Physik und ohne Schatten, nur in der Naehe
void AWillow_CityCharacter::EjectCase()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (GetNetMode() == NM_DedicatedServer || !PC || !PC->PlayerCameraManager || FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) > 1500.f) { return; }
	if (Cases.Num() < 5)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true);
		C->SetupAttachment(GetRootComponent());
		C->SetCachedMaxDrawDistance(1800.f);
		C->RegisterComponent();
		FCase N; N.C = C; Cases.Add(N);
	}
	FCase& K = Cases[CaseNext++ % Cases.Num()];
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, CurrentWeapon == 0 ? TEXT("/Game/WillowCity/Ammo/SM_Ammo_Shell.SM_Ammo_Shell") : TEXT("/Game/WillowCity/Ammo/SM_Ammo_Luger.SM_Ammo_Luger"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!M || !K.C) { return; }
	K.C->SetStaticMesh(M);
	K.C->SetVisibility(true);
	const FVector F = GetActorForwardVector(), R = GetActorRightVector();
	K.P = GetActorLocation() + F * 34.f + R * 16.f + FVector(0.f, 0.f, 46.f);
	K.V = R * FMath::FRandRange(140.f, 210.f) - F * FMath::FRandRange(10.f, 60.f) + FVector(0.f, 0.f, FMath::FRandRange(120.f, 190.f));
	K.Spin = FRotator(FMath::FRandRange(400.f, 900.f), FMath::FRandRange(-300.f, 300.f), 0.f);
	K.T = 1.6f; K.Floor = GetActorLocation().Z - 96.f;
	K.C->SetWorldLocationAndRotation(K.P, FRotator(90.f, GetActorRotation().Yaw, 0.f));
}

void AWillow_CityCharacter::TickCases(float Dt)
{
	for (FCase& K : Cases)
	{
		if (K.T <= 0.f || !K.C) { continue; }
		K.T -= Dt;
		if (K.T <= 0.f) { K.C->SetVisibility(false); continue; }
		K.V.Z -= 980.f * Dt; K.P += K.V * Dt;
		if (K.P.Z < K.Floor + 1.f) { K.P.Z = K.Floor + 1.f; K.V = FVector(K.V.X * 0.35f, K.V.Y * 0.35f, FMath::Abs(K.V.Z) * 0.3f); K.Spin *= 0.35f; }
		K.C->SetWorldLocationAndRotation(K.P, K.C->GetComponentRotation() + K.Spin * Dt);
	}
}

void AWillow_CityCharacter::TickWeapon(float DeltaSeconds)
{
	TickCases(DeltaSeconds);
	FireCooldown = FMath::Max(0.f, FireCooldown - DeltaSeconds);
	// Schrotflinte: Repetieren (Pumpe vor und zurueck)
	if (PumpTimer > 0.f)
	{
		PumpTimer = FMath::Max(0.f, PumpTimer - DeltaSeconds);
	}
	// M4: Dauerfeuer solange gedrueckt
	if (bFireHeld && CurrentWeapon >= 0 && WAuto[CurrentWeapon] && FireCooldown <= 0.f && IsLocallyControlled())
	{
		FirePressed();
	}
	HitMarkerTimer = FMath::Max(0.f, HitMarkerTimer - DeltaSeconds);
	if (FlashTimer > 0.f)
	{
		FlashTimer -= DeltaSeconds;
		if (FlashTimer <= 0.f)
		{
			if (MuzzleFlash) { MuzzleFlash->SetIntensity(0.f); }
			if (MuzzleFlashMesh) { MuzzleFlashMesh->SetVisibility(false); }
		}
	}
	if (ReloadTimer > 0.f)
	{
		ReloadTimer -= DeltaSeconds;
		if (ReloadTimer <= 0.f)
		{
			const int32 W = CurrentWeapon;
			const int32 Need = WMag[W] - WAmmo[W];
			const int32 Take = FMath::Min(Need, WReserve[W]);
			WAmmo[W] += Take;
			WReserve[W] -= Take;
			ReloadTimer = 0.f;
		}
	}

	// Zielen: Figur schaut in Blickrichtung, Kamera rueckt naeher an die Schulter
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bAimNow = bAiming && !bClimbing;
	bUseControllerRotationYaw = bAimNow;
	Move->bOrientRotationToMovement = !bAimNow;
	if (IsLocallyControlled() && CameraBoom && FollowCamera)
	{
		const float Speed = 10.f;
		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, bAimNow ? AimDistance : CameraDistance, DeltaSeconds, Speed);
		CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, bAimNow ? AimOffset : CameraOffset, DeltaSeconds, Speed);
		FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, bAimNow ? 62.f : 78.f, DeltaSeconds, Speed));
	}
	if (bAimNow)
	{
		bWantsSprint = false;
	}
}

void AWillow_CityCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWillow_CityCharacter, bWantsSprint);
	DOREPLIFETIME(AWillow_CityCharacter, bWalking);
	DOREPLIFETIME(AWillow_CityCharacter, bAiming);
	DOREPLIFETIME(AWillow_CityCharacter, Health);
	DOREPLIFETIME(AWillow_CityCharacter, bPlayerDead);
	DOREPLIFETIME(AWillow_CityCharacter, Bleed);
	DOREPLIFETIME(AWillow_CityCharacter, bGrabbed);
	DOREPLIFETIME(AWillow_CityCharacter, bThrown);
	DOREPLIFETIME(AWillow_CityCharacter, HoldLoc);
	DOREPLIFETIME_CONDITION(AWillow_CityCharacter, RepSlots, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AWillow_CityCharacter, RepWeapon, COND_SkipOwner);
}

// ======================================================================
// Eingabe
// ======================================================================

void AWillow_CityCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	if (!WillowMapping)
	{
		SprintAction = NewObject<UInputAction>(this, TEXT("IA_WC_Sprint"));
		SprintAction->ValueType = EInputActionValueType::Boolean;
		WalkAction = NewObject<UInputAction>(this, TEXT("IA_WC_Walk"));
		WalkAction->ValueType = EInputActionValueType::Boolean;
		InteractAction = NewObject<UInputAction>(this, TEXT("IA_WC_Interact"));
		InteractAction->ValueType = EInputActionValueType::Boolean;

		WillowMapping = NewObject<UInputMappingContext>(this, TEXT("IMC_WillowCity"));
		WillowMapping->MapKey(SprintAction, EKeys::LeftShift);
		WillowMapping->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
		WillowMapping->MapKey(WalkAction, EKeys::LeftControl);
		WillowMapping->MapKey(WalkAction, EKeys::LeftAlt);
		WillowMapping->MapKey(WalkAction, EKeys::Gamepad_RightThumbstick);
		WillowMapping->MapKey(InteractAction, EKeys::E);
		WillowMapping->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Left);

		FireAction = NewObject<UInputAction>(this, TEXT("IA_WC_Fire"));
		FireAction->ValueType = EInputActionValueType::Boolean;
		AimAction = NewObject<UInputAction>(this, TEXT("IA_WC_Aim"));
		AimAction->ValueType = EInputActionValueType::Boolean;
		ReloadAction = NewObject<UInputAction>(this, TEXT("IA_WC_Reload"));
		ReloadAction->ValueType = EInputActionValueType::Boolean;
		WillowMapping->MapKey(FireAction, EKeys::LeftMouseButton);
		WillowMapping->MapKey(FireAction, EKeys::Gamepad_RightTrigger);
		WillowMapping->MapKey(AimAction, EKeys::RightMouseButton);
		WillowMapping->MapKey(AimAction, EKeys::Gamepad_LeftTrigger);
		WillowMapping->MapKey(ReloadAction, EKeys::R);
		WillowMapping->MapKey(ReloadAction, EKeys::Gamepad_FaceButton_Top);

		// ESC / Start-Taste: Pausenmenue. Muss auch im Pausenzustand ausloesen.
		PauseAction = NewObject<UInputAction>(this, TEXT("IA_WC_Pause"));
		PauseAction->ValueType = EInputActionValueType::Boolean;
		PauseAction->bTriggerWhenPaused = true;
		Slot1Action = NewObject<UInputAction>(this, TEXT("IA_WC_Slot1"));
		Slot2Action = NewObject<UInputAction>(this, TEXT("IA_WC_Slot2"));
		Slot3Action = NewObject<UInputAction>(this, TEXT("IA_WC_Slot3"));
		WillowMapping->MapKey(Slot1Action, EKeys::One);
		WillowMapping->MapKey(Slot2Action, EKeys::Two);
		WillowMapping->MapKey(Slot3Action, EKeys::Three);
		WillowMapping->MapKey(Slot1Action, EKeys::Gamepad_DPad_Left);
		WillowMapping->MapKey(Slot2Action, EKeys::Gamepad_DPad_Up);
		WillowMapping->MapKey(Slot3Action, EKeys::Gamepad_DPad_Right);
		InventoryAction = NewObject<UInputAction>(this, TEXT("IA_WC_Inventory"));
		InventoryAction->ValueType = EInputActionValueType::Boolean;
		InventoryAction->bTriggerWhenPaused = true;
		WillowMapping->MapKey(InventoryAction, EKeys::I);
		WillowMapping->MapKey(InventoryAction, EKeys::Tab);
		WillowMapping->MapKey(InventoryAction, EKeys::Gamepad_Special_Left);
		WillowMapping->MapKey(PauseAction, EKeys::Escape);
		WillowMapping->MapKey(PauseAction, EKeys::P); // im Editor-Testspiel (PIE) beendet ESC sonst das Testspiel
		WillowMapping->MapKey(PauseAction, EKeys::Gamepad_Special_Right);
	}

	if (ULocalPlayer* LP = PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (DefaultMappingContext && !Subsystem->HasMappingContext(DefaultMappingContext))
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
#if !(PLATFORM_IOS || PLATFORM_ANDROID)
			if (MouseLookMappingContext && !Subsystem->HasMappingContext(MouseLookMappingContext))
			{
				Subsystem->AddMappingContext(MouseLookMappingContext, 0);
			}
#endif
			if (!Subsystem->HasMappingContext(WillowMapping))
			{
				Subsystem->AddMappingContext(WillowMapping, 5);
			}
		}
	}
}

void AWillow_CityCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Die Willow-Tasten muessen existieren, bevor sie gebunden werden
	if (!WillowMapping)
	{
		NotifyControllerChanged();
	}

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Springen bzw. Klettern
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AWillow_CityCharacter::DoJumpEnd);

		// Laufen und Umsehen
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AWillow_CityCharacter::Move);
		if (MouseLookAction)
		{
			EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AWillow_CityCharacter::Look);
		}
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AWillow_CityCharacter::Look);

		if (SprintAction)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::SprintPressed);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AWillow_CityCharacter::SprintReleased);
			EnhancedInputComponent->BindAction(WalkAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::WalkToggle);
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::InteractPressed);
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Completed, this, &AWillow_CityCharacter::InteractReleased);
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::FirePressed);
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &AWillow_CityCharacter::FireReleased);
			EnhancedInputComponent->BindAction(Slot1Action, ETriggerEvent::Started, this, &AWillow_CityCharacter::SelectSlot1);
			EnhancedInputComponent->BindAction(Slot2Action, ETriggerEvent::Started, this, &AWillow_CityCharacter::SelectSlot2);
			EnhancedInputComponent->BindAction(Slot3Action, ETriggerEvent::Started, this, &AWillow_CityCharacter::SelectSlot3);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::AimPressed);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &AWillow_CityCharacter::AimReleased);
			EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::ReloadPressed);
			EnhancedInputComponent->BindAction(PauseAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::PausePressed);
			EnhancedInputComponent->BindAction(InventoryAction, ETriggerEvent::Started, this, &AWillow_CityCharacter::InventoryPressed);
		}
	}
	else
	{
		UE_LOG(LogWillow_City, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AWillow_CityCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();
	DoMove(MovementVector.X, MovementVector.Y);
}

void AWillow_CityCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AWillow_CityCharacter::DoMove(float Right, float Forward)
{
	// Bewegen bricht das Tuer-Oeffnen ab (Tuer geht trotzdem auf, wenn schon gedrueckt)
	if (DoorUseTime >= 0.f && FVector2D(Right, Forward).Size() > 0.5f)
	{
		if (!bDoorToggled && DoorUseTarget.IsValid()) { ServerToggleDoor(DoorUseTarget.Get()); }
		DoorUseTime = -1.f;
	}
	if (GetController() != nullptr && !bClimbing && !bPlayerDead && !bGrabbed && !bThrown && ThrownT <= 0.f && !(FxKind == 4 && FxT >= 0.f))
	{
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AWillow_CityCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AWillow_CityCharacter::DoJumpStart()
{
	if (bClimbing)
	{
		return;
	}
	// Steht ein Hindernis davor, wird geklettert statt gesprungen
	if (TryClimb())
	{
		return;
	}
	// Erschoepft springt man nicht
	if (bExhausted)
	{
		return;
	}
	Jump();
}

void AWillow_CityCharacter::DoJumpEnd()
{
	StopJumping();
}

void AWillow_CityCharacter::SprintPressed()
{
	bWantsSprint = true;
	if (!HasAuthority()) { ServerSetSprint(true); }
}

void AWillow_CityCharacter::SprintReleased()
{
	bWantsSprint = false;
	if (!HasAuthority()) { ServerSetSprint(false); }
}

void AWillow_CityCharacter::WalkToggle()
{
	bWalking = !bWalking;
	if (!HasAuthority()) { ServerSetWalk(bWalking); }
}

void AWillow_CityCharacter::ServerSetSprint_Implementation(bool bNewSprint) { bWantsSprint = bNewSprint; }
void AWillow_CityCharacter::ServerSetWalk_Implementation(bool bNewWalk) { bWalking = bNewWalk; }

void AWillow_CityCharacter::InteractPressed()
{
	// Story: laufender Dialog -> naechste Zeile; sonst Figur ansprechen
	if (AWCStory* Story = AWCStory::Get(GetWorld()))
	{
		if (Story->HasDialogue()) { AWCStory::Command(GetWorld(), this, 1); return; }
		if (!FocusedTalk.IsNone() && Story->IsActive()) { AWCStory::Command(GetWorld(), this, 2, FocusedTalk); return; }
	}
	// Streifenwagen: einsteigen
	if (FocusedCar.IsValid())
	{
		ServerEnterCar(FocusedCar.Get());
		return;
	}
	// Waffe aufheben (M4)
	if (FocusedPickup.IsValid() && FocusedPickup->ItemId == FName(TEXT("ZombieStart")))
	{
		ServerStartZombies();
		return;
	}
	if (FocusedPickup.IsValid())
	{
		PickupItem(FocusedPickup->ItemId);
		FocusedPickup->MarkTaken();
		FocusedPickup = nullptr;
		return;
	}
	// Tuer: sofort auf/zu. USB-Stick: gedrueckt halten.
	if (!FocusedStick.IsValid() && FocusedDoor.IsValid())
	{
		AWCDoor* Door = FocusedDoor.Get();
		if (Door->IsOpen())
		{
			ServerToggleDoor(Door); // schliessen geht sofort
		}
		else
		{
			DoorUseTarget = Door;
			DoorUseTime = 0.f;
			bDoorToggled = false;
		}
		return;
	}
	bInteractHeld = true;
}

void AWillow_CityCharacter::ServerToggleDoor_Implementation(AWCDoor* Door)
{
	if (Door && FVector::Dist(Door->GetActorLocation(), GetActorLocation()) <= 400.f)
	{
		Door->Toggle();
	}
}
void AWillow_CityCharacter::InteractReleased() { bInteractHeld = false; InteractHold = 0.f; }

// ======================================================================
// Tick
// ======================================================================

void AWillow_CityCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bClimbing)
	{
		TickClimb(DeltaSeconds);
	}

	UpdateMovementSpeed(DeltaSeconds);
	TickWeapon(DeltaSeconds);
	TickFeel(DeltaSeconds);
	TickInjuries(DeltaSeconds);
	DamageFlash = FMath::Max(0.f, DamageFlash - DeltaSeconds * 2.f);
	TickLongGunPose(DeltaSeconds);
	if (IsLocallyControlled()) { SyncWeaponState(); }
	// Sicherheitsnetz: aus der Welt gefallen -> zurueck zum Startpunkt
	if ((HasAuthority() || IsLocallyControlled()) && GetActorLocation().Z < (WCOrte::Aktiv() ? -30000.f : -3000.f))   // Greyford: Taeler liegen tiefer
	{
		FVector Safe = WCOrte::Spawn(WCOrte::Haupt(GetWorld())).GetLocation() + FVector(0.f, 0.f, 40.f);
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It) { Safe = It->GetActorLocation() + FVector(0.f, 0.f, 40.f); break; }
		GetCharacterMovement()->StopMovementImmediately();
		SetActorLocation(Safe, false, nullptr, ETeleportType::TeleportPhysics);
		UE_LOG(LogTemp, Warning, TEXT("WC_RESPAWN aus der Welt gefallen, zurueck nach %s"), *Safe.ToCompactString());
	}
	// Outfit absichern: falls Blueprint/Anim-Setup die Materialien spaeter zuruecksetzt, erneut anwenden
	OutfitCheck -= DeltaSeconds;
	if (OutfitCheck <= 0.f)
	{
		OutfitCheck = 1.f;
		if (GetMesh() && OutfitMats.Num() > 0 && GetMesh()->GetMaterial(0) != OutfitMats[0])
		{
			ApplyOutfit();
		}
	}
	if (IsLocallyControlled())
	{
		TickDoorUse(DeltaSeconds);
	}

	if (IsLocallyControlled())
	{
		// Kletterhinweis nicht jedes Bild pruefen
		ClimbHintTimer -= DeltaSeconds;
		if (ClimbHintTimer <= 0.f)
		{
			ClimbHintTimer = 0.15f;
			FWCClimbPlan Dummy;
			bClimbHint = !bClimbing && GetCharacterMovement()->IsMovingOnGround() && FindClimbPlan(Dummy);
		}

		UpdateFocus();
		UpdateTalkFocus();

		if (bInteractHeld && FocusedStick.IsValid())
		{
			InteractHold += DeltaSeconds;
			if (InteractHold >= InteractHoldTime)
			{
				ServerCollect(FocusedStick.Get());
				InteractHold = 0.f;
				bInteractHeld = false;
			}
		}
		else
		{
			InteractHold = 0.f;
		}
	}
}

void AWillow_CityCharacter::UpdateMovementSpeed(float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const float Speed2D = GetVelocity().Size2D();
	const bool bMoving = Speed2D > 50.f;

	// Sprinten nur vorwaerts in Laufrichtung, mit Ausdauer
	const bool bCanSprint = bWantsSprint && !bExhausted && !bWalking && bMoving && Move->IsMovingOnGround();
	bSprinting = bCanSprint;

	if (bSprinting)
	{
		Stamina = FMath::Max(0.f, Stamina - StaminaDrainPerSecond * DeltaSeconds);
		if (Stamina <= 0.f)
		{
			bExhausted = true;
		}
	}
	else
	{
		const float Regen = bMoving ? StaminaRegenPerSecond * 0.6f : StaminaRegenPerSecond;
		Stamina = FMath::Min(MaxStamina, Stamina + Regen * DeltaSeconds);
		if (bExhausted && Stamina > MaxStamina * 0.35f)
		{
			bExhausted = false;
		}
	}

	float Target = bWalking ? WalkSpeed : JogSpeed;
	if (bSprinting)
	{
		Target = SprintSpeed;
	}
	if (bExhausted)
	{
		Target = FMath::Min(Target, (WalkSpeed + JogSpeed) * 0.5f);
	}
	if (bAiming)
	{
		Target = FMath::Min(Target, WalkSpeed * 1.25f); // beim Zielen langsam gehen
	}
	if (LandingSlowTimer > 0.f)
	{
		LandingSlowTimer -= DeltaSeconds;
		Target *= 0.45f;
	}

	// Weich zur Zielgeschwindigkeit, damit der Wechsel nicht ruckt
	Move->MaxWalkSpeed = FMath::FInterpTo(Move->MaxWalkSpeed, Target, DeltaSeconds, 4.f);

	// Beim Sprinten dreht man sich langsamer (Schwung)
	const float TargetYawRate = bSprinting ? 240.f : (bWalking ? 300.f : 380.f);
	Move->RotationRate.Yaw = FMath::FInterpTo(Move->RotationRate.Yaw, TargetYawRate, DeltaSeconds, 5.f);
}

void AWillow_CityCharacter::Landed(const FHitResult& Hit)
{
	const float FallSpeed = -GetCharacterMovement()->Velocity.Z;
	Super::Landed(Hit);
	LandedThrown();
	LandDip = FMath::Clamp(FallSpeed / 900.f, 0.2f, 1.2f);
	if (FallSpeed > HardLandingSpeed)
	{
		LandingSlowTimer = (float)FMath::GetMappedRangeValueClamped(FVector2D(HardLandingSpeed, 1600.0), FVector2D(0.35, 1.1), (double)FallSpeed);
	}
}

// ======================================================================
// Klettern
// ======================================================================

bool AWillow_CityCharacter::TryClimb()
{
	if (bClimbing || !GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	FWCClimbPlan Plan;
	if (!FindClimbPlan(Plan))
	{
		return false;
	}
	StartClimb(Plan);
	if (!HasAuthority())
	{
		ServerClimb(Plan);
	}
	else
	{
		MulticastClimbAnim(Plan.bVault);
	}
	return true;
}

bool AWillow_CityCharacter::FindClimbPlan(FWCClimbPlan& Out) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const float R = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float H = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Loc = GetActorLocation();
	const float FeetZ = Loc.Z - H;

	// Richtung: Eingabe, sonst Blickrichtung der Figur
	FVector Fwd = GetLastMovementInputVector().GetSafeNormal2D();
	if (Fwd.IsNearlyZero())
	{
		Fwd = GetActorForwardVector().GetSafeNormal2D();
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(WCClimb), false, this);

	// 1) Wand vor der Figur suchen (auf mehreren Hoehen)
	FHitResult Wall;
	bool bWall = false;
	const float Heights[] = { 30.f, 70.f, 115.f, 160.f, 205.f };
	for (float Hgt : Heights)
	{
		const FVector S(Loc.X, Loc.Y, FeetZ + Hgt);
		if (World->LineTraceSingleByChannel(Wall, S, S + Fwd * (R + ClimbReach), ECC_WorldStatic, Params)
			&& FMath::Abs(Wall.ImpactNormal.Z) < 0.5f && !Wall.bStartPenetrating)
		{
			bWall = true;
			break;
		}
	}
	if (!bWall)
	{
		return false;
	}

	const FVector Into = (-Wall.ImpactNormal).GetSafeNormal2D();
	if (FVector::DotProduct(Into, Fwd) < 0.4f)
	{
		return false; // nur wenn man ungefaehr auf das Hindernis zugeht
	}

	// 2) Oberkante finden
	FVector TopStart = Wall.ImpactPoint + Into * 6.f;
	TopStart.Z = FeetZ + MaxClimbHeight + 25.f;
	const FVector TopEnd(TopStart.X, TopStart.Y, FeetZ + MinClimbHeight - 10.f);
	FHitResult Top;
	if (!World->LineTraceSingleByChannel(Top, TopStart, TopEnd, ECC_WorldStatic, Params) || Top.bStartPenetrating || Top.ImpactNormal.Z < 0.7f)
	{
		return false;
	}
	const float TopZ = Top.ImpactPoint.Z;
	const float Height = TopZ - FeetZ;
	if (Height < MinClimbHeight || Height > MaxClimbHeight)
	{
		return false;
	}

	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(R - 2.f, H - 2.f);
	FHitResult Tmp;

	// 3) Platz zum Hochziehen?
	const FVector Raise(Loc.X, Loc.Y, TopZ + H + 6.f);
	if (World->SweepSingleByChannel(Tmp, Loc, Raise, FQuat::Identity, ECC_Pawn, Capsule, Params))
	{
		return false;
	}

	Out.Start = Loc;
	Out.Raise = Raise;
	Out.Facing = Into;
	Out.RaiseTime = 0.35f + Height / 380.f;

	// 4a) Hochziehen und oben stehen
	{
		const FVector StandXY = Wall.ImpactPoint + Into * (R + 8.f);
		const FVector Stand(StandXY.X, StandXY.Y, TopZ + H + 3.f);
		FHitResult Ground;
		const bool bGround = World->LineTraceSingleByChannel(Ground, Stand, Stand - FVector(0, 0, H + 30.f), ECC_WorldStatic, Params)
			&& Ground.ImpactNormal.Z > 0.7f && FMath::Abs(Ground.ImpactPoint.Z - TopZ) < 20.f;
		if (bGround
			&& !World->OverlapBlockingTestByChannel(Stand, FQuat::Identity, ECC_Pawn, Capsule, Params)
			&& !World->SweepSingleByChannel(Tmp, Raise, Stand, FQuat::Identity, ECC_Pawn, Capsule, Params))
		{
			Out.End = Stand;
			Out.bVault = false;
			Out.ForwardTime = 0.35f;
			return true;
		}
	}

	// 4b) Drueberklettern (Ringseile, Zaun, Mauer)
	{
		FVector BackStart = Wall.ImpactPoint + Into * (MaxVaultDepth + 4.f);
		BackStart.Z = TopZ - 6.f;
		FVector BackEnd = Wall.ImpactPoint;
		BackEnd.Z = TopZ - 6.f;
		FHitResult Far;
		if (!World->LineTraceSingleByChannel(Far, BackStart, BackEnd, ECC_WorldStatic, Params) || Far.bStartPenetrating)
		{
			return false; // zu dick zum Drueberklettern
		}
		const FVector OverXY = Far.ImpactPoint + Into * (R + 10.f);
		const FVector Over(OverXY.X, OverXY.Y, Raise.Z);

		FHitResult Ground;
		if (!World->LineTraceSingleByChannel(Ground, Over, Over - FVector(0, 0, 450.f), ECC_WorldStatic, Params) || Ground.ImpactNormal.Z < 0.6f)
		{
			return false; // hinten kein Boden
		}
		if (World->SweepSingleByChannel(Tmp, Raise, Over, FQuat::Identity, ECC_Pawn, Capsule, Params))
		{
			return false;
		}
		Out.End = Over;
		Out.bVault = true;
		Out.ForwardTime = 0.45f;
		return true;
	}
}

void AWillow_CityCharacter::StartClimb(const FWCClimbPlan& Plan)
{
	ActivePlan = Plan;
	ClimbTime = 0.f;
	bClimbing = true;
	LastClimbPos = GetActorLocation();

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
	if (HasAuthority() && !IsLocallyControlled())
	{
		// Der Spieler bewegt sich selbst; der Server korrigiert waehrend des Kletterns nicht
		Move->bIgnoreClientMovementErrorChecksAndCorrection = true;
		Move->bServerAcceptClientAuthoritativePosition = true;
	}

	SetActorRotation(Plan.Facing.Rotation());
	PlayClimbMontage(Plan.bVault);
}

void AWillow_CityCharacter::TickClimb(float DeltaSeconds)
{
	ClimbTime += DeltaSeconds;
	const FWCClimbPlan& P = ActivePlan;
	FVector NewPos;
	if (ClimbTime < P.RaiseTime)
	{
		// Hochziehen: erst langsam, dann kraeftig, oben wieder langsam
		const float A = FMath::SmoothStep(0.f, 1.f, ClimbTime / P.RaiseTime);
		NewPos = FMath::Lerp(P.Start, P.Raise, A);
		// leicht nach vorne an die Kante lehnen
		NewPos += P.Facing * FMath::Sin(A * UE_PI) * 6.f;
	}
	else
	{
		const float A = FMath::SmoothStep(0.f, 1.f, FMath::Min(1.f, (ClimbTime - P.RaiseTime) / P.ForwardTime));
		NewPos = FMath::Lerp(P.Raise, P.End, A);
	}

	SetActorLocation(NewPos, false, nullptr, ETeleportType::None);
	if (DeltaSeconds > 0.f)
	{
		// Geschwindigkeit setzen, damit die Animation passend laeuft
		GetCharacterMovement()->Velocity = (NewPos - LastClimbPos) / DeltaSeconds;
	}
	LastClimbPos = NewPos;

	if (ClimbTime >= P.RaiseTime + P.ForwardTime)
	{
		FinishClimb();
	}
}

void AWillow_CityCharacter::FinishClimb()
{
	bClimbing = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->Velocity = ActivePlan.bVault ? ActivePlan.Facing * 120.f : FVector::ZeroVector;
	Move->SetMovementMode(ActivePlan.bVault ? MOVE_Falling : MOVE_Walking);

	if (HasAuthority() && !IsLocallyControlled())
	{
		FTimerHandle Handle;
		TWeakObjectPtr<AWillow_CityCharacter> Self(this);
		GetWorldTimerManager().SetTimer(Handle, [Self]()
		{
			if (Self.IsValid() && !Self->bClimbing)
			{
				Self->GetCharacterMovement()->bIgnoreClientMovementErrorChecksAndCorrection = false;
				Self->GetCharacterMovement()->bServerAcceptClientAuthoritativePosition = false;
			}
		}, 0.6f, false);
	}
}

void AWillow_CityCharacter::ServerClimb_Implementation(const FWCClimbPlan& Plan)
{
	// Grobe Pruefung, damit niemand sich quer durch die Welt "klettert"
	if (bClimbing
		|| FVector::Dist(Plan.Start, GetActorLocation()) > 200.f
		|| FVector::Dist(Plan.Start, Plan.End) > 450.f)
	{
		return;
	}
	StartClimb(Plan);
	MulticastClimbAnim(Plan.bVault);
}

void AWillow_CityCharacter::MulticastClimbAnim_Implementation(bool bVault)
{
	// Fuer die anderen Spieler nur die Animation; die Position kommt ueber das Netzwerk
	if (!IsLocallyControlled() && !HasAuthority())
	{
		PlayClimbMontage(bVault);
	}
}

void AWillow_CityCharacter::PlayClimbMontage(bool bVault)
{
	UAnimMontage* Montage = bVault ? (VaultMontage ? VaultMontage : MantleMontage) : MantleMontage;
	if (Montage && GetMesh() && GetMesh()->GetAnimInstance())
	{
		GetMesh()->GetAnimInstance()->Montage_Play(Montage, 1.f);
	}
}

// ======================================================================
// USB-Sticks
// ======================================================================

void AWillow_CityCharacter::UpdateFocus()
{
	FocusedStick = nullptr;
	FocusedDoor = nullptr;
	FocusedPickup = nullptr;
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC || bClimbing)
	{
		return;
	}

	FVector CamLoc;
	FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);
	const FVector Dir = CamRot.Vector();

	// Vom Kamerastrahl aus, aber nur Sticks nahe an der Figur
	const float CamToPawn = FVector::Dist(CamLoc, GetActorLocation());
	const FVector End = CamLoc + Dir * (CamToPawn + InteractDistance + 60.f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(WCInteract), false, this);
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByChannel(Hits, CamLoc, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(4.f), Params);
	for (const FHitResult& Hit : Hits)
	{
		if (AWCWeaponPickup* Pick = Cast<AWCWeaponPickup>(Hit.GetActor()))
		{
			if (!Pick->IsTaken() && FVector::Dist(Hit.ImpactPoint, GetActorLocation()) <= 230.f)
			{
				FocusedPickup = Pick;
			}
			return;
		}
		if (AWCDoor* Door = Cast<AWCDoor>(Hit.GetActor()))
		{
			if (FVector::Dist(Hit.ImpactPoint, GetActorLocation()) <= 230.f)
			{
				FocusedDoor = Door;
			}
			return;
		}
		AWCUsbStick* Stick = Cast<AWCUsbStick>(Hit.GetActor());
		if (Stick)
		{
			const float Dist = FVector::Dist(Stick->GetActorLocation(), GetActorLocation());
			if (Dist <= InteractDistance)
			{
				FocusedStick = Stick;
			}
			return;
		}
		if (Hit.bBlockingHit)
		{
			return; // etwas anderes ist im Weg
		}
	}
}

void AWillow_CityCharacter::ServerCollect_Implementation(AWCUsbStick* Stick)
{
	if (Stick && FVector::Dist(Stick->GetActorLocation(), GetActorLocation()) <= InteractDistance + 80.f)
	{
		Stick->Collect(this);
	}
}

FString AWillow_CityCharacter::DebugNetState() const
{
	const USkeletalMeshComponent* Body = GetMesh();
	return FString::Printf(TEXT("%s role=%d local=%d weap=%d inv=%d body=%d/%s pose=%d/%s outfit=%d loc=%s"),
		*GetName(), (int32)GetLocalRole(), IsLocallyControlled() ? 1 : 0, CurrentWeapon, Inventory.Num(),
		Body && Body->IsVisible() ? 1 : 0, Body && Body->GetSkeletalMeshAsset() ? *Body->GetSkeletalMeshAsset()->GetName() : TEXT("-"),
		PoseBody && PoseBody->IsVisible() ? 1 : 0, PoseBody && PoseBody->GetSkinnedAsset() ? *PoseBody->GetSkinnedAsset()->GetName() : TEXT("-"),
		OutfitMats.Num(), *GetActorLocation().ToCompactString());
}

// ======================================================================
// Koop: Story-Befehle und Waffenwahl uebers Netzwerk
// ======================================================================

void AWillow_CityCharacter::ServerStory_Implementation(uint8 Cmd, FName Id)
{
	AWCStory::Command(GetWorld(), this, Cmd, Id);
}

void AWillow_CityCharacter::SyncWeaponState()
{
	TArray<FName> Slots;
	for (int32 S = 0; S < 3; ++S) { Slots.Add(GetEquippedId(S)); }
	if (Slots == RepSlots && CurrentWeapon == RepWeapon) { return; }
	RepSlots = Slots;
	RepWeapon = CurrentWeapon;
	if (!HasAuthority()) { ServerSetWeaponState(Slots, CurrentWeapon); }
}

void AWillow_CityCharacter::ServerSetWeaponState_Implementation(const TArray<FName>& Slots, int32 Weapon)
{
	if (Slots.Num() != 3 || Weapon < -1 || Weapon > 2) { return; }
	RepSlots = Slots;
	RepWeapon = Weapon;
	ApplyRemoteWeaponState(); // auch der Host soll die richtige Waffe sehen
}

void AWillow_CityCharacter::OnRep_WeaponState()
{
	ApplyRemoteWeaponState();
}

void AWillow_CityCharacter::ApplyRemoteWeaponState()
{
	if (IsLocallyControlled() || RepSlots.Num() != 3)
	{
		return;
	}
	for (int32 S = 0; S < 3; ++S)
	{
		if (!RepSlots[S].IsNone() && GetEquippedId(S) != RepSlots[S]) { PickupItem(RepSlots[S]); }
	}
	if (RepWeapon >= 0 && RepWeapon <= 2 && Equipped[RepWeapon] >= 0 && CurrentWeapon != RepWeapon)
	{
		CurrentWeapon = -1;
		SelectWeapon(RepWeapon);
	}
}
