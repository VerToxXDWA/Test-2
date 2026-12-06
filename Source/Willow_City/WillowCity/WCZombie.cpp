#include "WCZombie.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Animation/AnimInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "WCGameState.h"
#include "Willow_CityCharacter.h"

AWCZombie::AWCZombie()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	GetCapsuleComponent()->InitCapsuleSize(36.f, 96.f);
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = true;
	M->RotationRate = FRotator(0.f, 300.f, 0.f);
	M->MaxAcceleration = 900.f;
	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AWCZombie::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCZombie, Type);
	DOREPLIFETIME(AWCZombie, bDead);
}

void AWCZombie::BeginPlay()
{
	Super::BeginPlay();
	ApplyType();
}

void AWCZombie::ApplyType()
{
	// Werte wie in der Unity-Version: Leben (in Treffern), Tempo (m/s), Schaden, Groesse
	float Speed = 2.6f, Size = 1.f;
	switch (Type)
	{
	case EWCZombieType::Sprinter: Health = 2.f;  Speed = 4.6f; Damage = 6.f;  Size = 0.9f;  break;
	case EWCZombieType::Laeufer:  Health = 4.f;  Speed = 2.6f; Damage = 10.f; Size = 1.f;   break;
	case EWCZombieType::Brueller: Health = 10.f; Speed = 2.0f; Damage = 18.f; Size = 1.35f; break;
	case EWCZombieType::Boss:     Health = 60.f; Speed = 1.7f; Damage = 30.f; Size = 2.2f;  break;
	}
	GetCharacterMovement()->MaxWalkSpeed = Speed * 100.f;
	SetActorScale3D(FVector(Size));

	const bool bQuinn = Type == EWCZombieType::Sprinter;
	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, bQuinn ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple") : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")))
	{
		GetMesh()->SetSkeletalMeshAsset(SK);
	}
	if (UClass* Anim = LoadClass<UAnimInstance>(nullptr, bQuinn ? TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C") : TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")))
	{
		GetMesh()->SetAnimInstanceClass(Anim);
	}
	// Schlurfen: langsamere Animation, Oberkoerper leicht vorgebeugt
	GetMesh()->GlobalAnimRateScale = Type == EWCZombieType::Sprinter ? 0.95f : 0.7f;
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, -8.f));

	// Kranke grau-gruene Haut, zerrissene Kleidung (dunkelbraun/blutig)
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		const FLinearColor Skin = Type == EWCZombieType::Boss ? FLinearColor(0.12f, 0.1f, 0.09f) : FLinearColor(0.16f, 0.2f, 0.13f);
		const FLinearColor Cloth = Type == EWCZombieType::Brueller ? FLinearColor(0.18f, 0.03f, 0.02f) : FLinearColor(0.09f, 0.07f, 0.05f);
		for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
			MID->SetVectorParameterValue(TEXT("Color"), i == 0 ? Skin : Cloth);
			MID->SetScalarParameterValue(TEXT("Roughness"), 0.85f);
			MID->SetScalarParameterValue(TEXT("Metallic"), 0.f);
			MID->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.f);
			GetMesh()->SetMaterial(i, MID);
		}
	}
}

void AWCZombie::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead || !HasAuthority())
	{
		return;
	}
	AttackCooldown -= DeltaSeconds;
	RepathTimer -= DeltaSeconds;

	// Naechsten lebenden Spieler suchen
	if (RepathTimer <= 0.f || !Target.IsValid())
	{
		RepathTimer = 0.5f;
		float Best = 1e12f;
		Target = nullptr;
		for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It)
		{
			if (It->IsPlayerDead()) { continue; }
			const float D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
			if (D < Best) { Best = D; Target = *It; }
		}
	}
	APawn* T = Target.Get();
	if (!T)
	{
		return;
	}
	const FVector P = T->GetActorLocation();
	const float Dist = FVector::Dist2D(P, GetActorLocation());
	const float Reach = 120.f * GetActorScale3D().X;
	if (Dist > Reach)
	{
		// Umzingeln: jeder Zombie laeuft auf seinen eigenen Platz im Kreis um den Spieler, nah dran direkt zum Spieler
		const float Ang = Slot * 47.f;
		const FVector SlotPos = P + FRotator(0.f, Ang, 0.f).Vector() * 110.f;
		const FVector Goal = Dist > 400.f ? SlotPos : P;
		AddMovementInput((Goal - GetActorLocation()).GetSafeNormal2D(), 1.f);
	}
	else
	{
		SetActorRotation(FRotator(0.f, (P - GetActorLocation()).Rotation().Yaw, 0.f));
		if (AttackCooldown <= 0.f)
		{
			AttackCooldown = 1.3f;
			UGameplayStatics::ApplyDamage(T, Damage, nullptr, this, nullptr);
		}
	}
}

float AWCZombie::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead || !HasAuthority())
	{
		return 0.f;
	}
	// Schaden in Treffern: Schrotkugel 1, Gewehr 1, Pistole 2
	Health -= DamageAmount >= 30.f ? 2.f : 1.f;
	// Trefferreaktion: kurzer Stoss nach hinten
	if (DamageCauser)
	{
		LaunchCharacter((GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal2D() * 120.f, false, false);
	}
	if (Health <= 0.f)
	{
		if (AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>())
		{
			GS->Score += Type == EWCZombieType::Boss ? 500 : (Type == EWCZombieType::Brueller ? 50 : 10);
		}
		Die();
	}
	return DamageAmount;
}

void AWCZombie::Die()
{
	bDead = true;
	OnRep_Dead();
	SetLifeSpan(5.f);
}

void AWCZombie::OnRep_Dead()
{
	// Umfallen: Ragdoll (die Vorlage hat ein Physik-Asset), Kapsel aus
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
}
