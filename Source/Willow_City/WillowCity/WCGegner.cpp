#include "WCGegner.h"
#include "Animation/AnimInstance.h"
#include "AnimationRuntime.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Willow_CityCharacter.h"
#include "WCPose.h"

AWCGegner::AWCGegner()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	GetCapsuleComponent()->InitCapsuleSize(36.f, 96.f);
	// Schuesse treffen die Kapsel, die Kamera geht hindurch
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = true; M->RotationRate = FRotator(0.f, 420.f, 0.f); M->MaxAcceleration = 1400.f; M->MaxStepHeight = 50.f;
	M->bRunPhysicsWithNoController = true;
	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	Number = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Number"));
	Number->SetupAttachment(GetMesh(), TEXT("spine_04"));
	Number->SetHorizontalAlignment(EHTA_Center); Number->SetVerticalAlignment(EVRTA_TextCenter);
	Number->SetWorldSize(30.f); Number->SetTextRenderColor(FColor::White);
	Number->SetCollisionEnabled(ECollisionEnabled::NoCollision); Number->SetCastShadow(false);
}

void AWCGegner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCGegner, Kind);
	DOREPLIFETIME(AWCGegner, bDead);
}

void AWCGegner::BeginPlay() { Super::BeginPlay(); OnRep_Kind(); LastPos = GetActorLocation(); }

void AWCGegner::OnRep_Kind()
{
	Kind = FMath::Clamp<uint8>(Kind, 1, 3);
	static const float Hp[] = { 45.f, 80.f, 170.f }, Sp[] = { 430.f, 310.f, 230.f }, Sz[] = { 0.95f, 1.f, 1.18f };
	MaxHealth = Health = Hp[Kind - 1]; Speed = Sp[Kind - 1]; Base = Sz[Kind - 1];
	GetCharacterMovement()->MaxWalkSpeed = Speed; SetActorScale3D(FVector(Base));
	const bool bQ = Kind == 1;
	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, bQ ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple") : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { GetMesh()->SetSkeletalMeshAsset(SK); }
	if (UClass* An = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { GetMesh()->SetAnimInstanceClass(An); }
	// einfarbig rot (Testversion, Design kommt spaeter)
	if (UMaterialInterface* B = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(B, this);
			M->SetVectorParameterValue(TEXT("Color"), i == 0 ? FLinearColor(0.50f, 0.018f, 0.014f) : FLinearColor(0.34f, 0.012f, 0.010f)); M->SetScalarParameterValue(TEXT("Roughness"), 0.8f);
			M->SetScalarParameterValue(TEXT("Metallic"), 0.f); M->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.f); GetMesh()->SetMaterial(i, M);
		}
	}
	Number->SetText(FText::AsNumber(Kind));
	if (UMaterialInterface* Ut = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/UnlitText.UnlitText"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Number->SetTextMaterial(Ut); } // auch im Dunkeln lesbar
	Number->SetTextRenderColor(FColor(205, 200, 190));
	// Zahl mitten auf die Brust: Stelle aus der Grundhaltung rechnen (Modell schaut nach +Y), dann am Knochen befestigen
	if (const USkeletalMesh* SkM = GetMesh()->GetSkeletalMeshAsset())
	{
		const int32 Bi = SkM->GetRefSkeleton().FindBoneIndex(TEXT("spine_04"));
		if (Bi != INDEX_NONE)
		{
			const FTransform Bone = FAnimationRuntime::GetComponentSpaceTransformRefPose(SkM->GetRefSkeleton(), Bi);
			const FTransform Want(FRotator(0.f, 90.f, 0.f), FVector(6.5f, Bone.GetLocation().Y + (bQ ? 18.5f : 17.5f), Bone.GetLocation().Z + 4.f));
			Number->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, TEXT("spine_04"));
			Number->SetRelativeTransform(Want.GetRelativeTransform(Bone));
		}
	}
	// sichtbare Kopie, deren Knochen der Code nachbewegt
	if (!Pose)
	{
		Pose = NewObject<UPoseableMeshComponent>(this, TEXT("Pose")); Pose->SetupAttachment(GetMesh()); Pose->SetCollisionEnabled(ECollisionEnabled::NoCollision); Pose->RegisterComponent();
	}
	Pose->SetSkinnedAssetAndUpdate(GetMesh()->GetSkeletalMeshAsset());
	for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i) { Pose->SetMaterial(i, GetMesh()->GetMaterial(i)); }
	GetMesh()->SetVisibility(false, false); Number->AttachToComponent(Pose, FAttachmentTransformRules::KeepRelativeTransform, TEXT("spine_04")); Rnd = FMath::FRandRange(0.f, 100.f);
}

AWillow_CityCharacter* AWCGegner::Nearest() const
{
	AWillow_CityCharacter* B = nullptr; float Best = 1e12f;
	for (TActorIterator<AWillow_CityCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsPlayerDead() || It->IsHidden()) { continue; }
		const float D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (D < Best) { Best = D; B = *It; }
	}
	return B;
}

void AWCGegner::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bDead) { ApplyFx(Dt); }
	if (bDead || !HasAuthority()) { return; }
	Seek -= Dt; Cool -= Dt; DoT -= Dt;
	if (Seek <= 0.f || !Target.IsValid() || Target->IsPlayerDead()) { Seek = 0.5f; Target = Nearest(); }
	AWillow_CityCharacter* T = Target.Get();
	if (!T) { return; }
	const FVector P = T->GetActorLocation(), L = GetActorLocation(), To = (P - L).GetSafeNormal2D();
	const float Dist = FVector::Dist2D(P, L), DZ = FMath::Abs(P.Z - L.Z);
	if (WakeRadius > 0.f) { if (Dist > WakeRadius) { return; } WakeRadius = 0.f; }
	const float Reach = 105.f * Base + 25.f;
	auto Face = [&](float Rate) { SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, To.Rotation().Yaw, 0.f), Dt, Rate)); };
	switch (Do)
	{
	case EDo::Chase:
	{
		GetCharacterMovement()->MaxWalkSpeed = Speed;
		// Hindernis: wer trotz Laufen nicht vorankommt, weicht seitlich aus
		Stuck = FVector::Dist2D(L, LastPos) < Speed * Dt * 0.15f && Dist > Reach ? Stuck + Dt : FMath::Max(0.f, Stuck - Dt * 2.f); LastPos = L;
		const FVector Side = FVector(-To.Y, To.X, 0.f) * ((Slot % 2) ? 1.f : -1.f);
		const FVector Goal = Dist > 420.f ? P + FRotator(0.f, Slot * 67.f, 0.f).Vector() * 130.f : P;
		FVector Dir = (Goal - L).GetSafeNormal2D();
		if (Stuck > 0.35f) { Dir = (Dir * 0.3f + Side).GetSafeNormal2D(); if (Stuck > 1.6f) { Stuck = -0.8f; ++Slot; if (GetCharacterMovement()->IsMovingOnGround()) { Jump(); } } }
		if (Dist > Reach * 0.85f) { AddMovementInput(Dir, 1.f); }
		if (Cool <= 0.f && DZ < 160.f && !T->IsThrown())
		{
			if (Kind == 1 && Dist < 330.f) { Att = 1; SetDo(EDo::Windup, 0.28f); MultiAnim(1); }
			else if (Kind == 2 && Dist < Reach) { Att = (++Count % 3 == 0) ? 1 : 2; SetDo(EDo::Windup, 0.34f); MultiAnim(Att == 1 ? 1 : 2 + (Count % 2)); }
			else if (Kind == 3 && Dist < Reach + 15.f) { Att = 3; SetDo(EDo::Windup, 0.5f); MultiAnim(4); }
		}
		break;
	}
	case EDo::Windup:
		Face(500.f);
		if (DoT <= 0.f)
		{
			if (Att == 1)
			{
				// Anspringen und zubeissen
				if (Dist > 110.f) { LaunchCharacter(To * FMath::Clamp(Dist * 2.6f, 320.f, 820.f) + FVector(0.f, 0.f, 150.f), true, true); }
				SetDo(EDo::Lunge, 0.42f);
			}
			else if (Att == 2) { if (Dist < Reach + 30.f) { Last = TEXT("Schlag"); UGameplayStatics::ApplyDamage(T, 10.f, nullptr, this, nullptr); T->Knock(To * 220.f); T->MultiAnimC(5); } SetDo(EDo::Recover, 0.5f); Cool = 1.0f; }
			else if (Dist < Reach + 45.f && !T->IsThrown()) { Last = TEXT("Packen"); T->Grab(this, 0.75f); SetDo(EDo::Hold, 0.75f); }
			else { SetDo(EDo::Recover, 0.7f); Cool = 1.2f; }
		}
		break;
	case EDo::Lunge:
		Face(700.f);
		if (Dist < Reach + 12.f && DZ < 130.f)
		{
			Last = TEXT("Biss"); UGameplayStatics::ApplyDamage(T, Kind == 1 ? 9.f : 12.f, nullptr, this, nullptr); T->AddBleed(1); T->MultiAnimC(6); MultiAnim(7);
			GetCharacterMovement()->Velocity *= 0.2f; SetDo(EDo::Recover, 0.55f); Cool = Kind == 1 ? 1.5f : 1.8f;
		}
		else if (DoT <= 0.f) { SetDo(EDo::Recover, 0.4f); Cool = 0.9f; }
		break;
	case EDo::Hold:
		// Spieler vor sich halten, dann schmeissen
		Face(300.f);
		if (DoT <= 0.f)
		{
			Last = TEXT("Wurf");
			const FVector Dir = FRotator(0.f, GetActorRotation().Yaw + FMath::FRandRange(-35.f, 35.f), 0.f).Vector();
			MultiAnim(5); T->Throw(Dir * 900.f + FVector(0.f, 0.f, 520.f)); UGameplayStatics::ApplyDamage(T, 8.f, nullptr, this, nullptr);
			SetDo(EDo::Recover, 0.9f); Cool = 2.6f;
		}
		break;
	case EDo::Recover:
	case EDo::Stagger:
		if (DoT <= 0.f) { SetDo(EDo::Chase, 0.f); }
		break;
	}
}

float AWCGegner::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead || !HasAuthority()) { return 0.f; }
	Health -= DamageAmount; WakeRadius = 0.f;
	if (DamageCauser) { LaunchCharacter((GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal2D() * (Kind == 3 ? 60.f : 150.f), false, false); }
	if (Health <= 0.f) { bDead = true; if (Do == EDo::Hold && Target.IsValid()) { Target->Release(); } OnRep_Dead(); SetLifeSpan(9.f); return DamageAmount; }
	// Zucken: kleine Treffer unterbrechen Typ 3 nicht
	if (DamageAmount >= (Kind == 3 ? 35.f : 12.f) && Do != EDo::Stagger)
	{
		if (Do == EDo::Hold && Target.IsValid()) { Target->Release(); }
		SetDo(EDo::Stagger, Kind == 1 ? 0.6f : 0.45f); MultiAnim(6);
	}
	return DamageAmount;
}

void AWCGegner::ApplyFx(float Dt)
{
	if (!Pose) { return; }
	const bool bSee = GetWorld()->GetNetMode() != NM_DedicatedServer && GetMesh()->GetAnimInstance(); if (!bSee) { return; }
	Pose->CopyPoseFromSkeletalComponent(GetMesh()); FWCPose P(Pose); FxT += Dt; const float T = FxT, Tm = GetWorld()->GetTimeSeconds() + Rnd; float Calm = 1.f;
	switch (Fx)
	{
	case 1: // Biss: ducken, dann mit ausgestreckten Armen vorspringen
	{
		const float C = FWCPose::Bump(T, 0.f, 0.2f, 0.26f, 0.4f), L = FWCPose::Bump(T, 0.26f, 0.38f, 0.72f, 1.0f); Calm = 1.f - FMath::Max(C, L);
		P.Move(TEXT("pelvis"), FVector(0.f, 6.f * L, -24.f * C - 5.f * L)); P.Spine(30.f * C + 46.f * L); P.Head(-20.f * C - 40.f * L, 0.f, 10.f * L);
		for (float S : { -1.f, 1.f }) { P.Arm(S, FVector(S * 0.75f, -0.35f, -0.25f), FVector(S * 0.35f, 0.65f, 0.35f), C); P.Arm(S, FVector(S * 0.34f, 0.92f, 0.28f), FVector(-S * 0.15f, 0.95f, 0.30f), L); P.Leg(S, FVector(S * 0.14f, 0.55f, -0.8f), FVector(S * 0.05f, -0.5f, -0.85f), C); }
		if (T > 1.05f) { Fx = 0; }
		break;
	}
	case 7: // Zubeissen: festhalten, Kopf vorstossen und schuetteln wie ein Hund
	{
		const float A = FWCPose::Bump(T, 0.f, 0.07f, 0.48f, 0.75f), Sh = FMath::Sin(T * 36.f); Calm = 1.f - A;
		P.Spine(40.f * A); P.Twist(TEXT("spine_04"), 12.f * Sh * A); P.Head(-18.f * A, 30.f * Sh * A, 14.f * FMath::Sin(T * 23.f) * A); P.Move(TEXT("pelvis"), FVector(2.f * Sh, 8.f, -6.f) * A);
		for (float S : { -1.f, 1.f }) { P.Arm(S, FVector(S * 0.40f, 0.85f, 0.15f), FVector(-S * 0.40f, 0.80f, 0.35f), A); }
		if (T > 0.8f) { Fx = 0; }
		break;
	}
	case 2: case 3: // Schlag: rechts (2) oder links (3) ausholen und durchziehen
	{
		const float S = Fx == 2 ? -1.f : 1.f, C = FWCPose::Bump(T, 0.f, 0.22f, 0.28f, 0.36f), H = FWCPose::Bump(T, 0.28f, 0.36f, 0.44f, 0.72f); Calm = 1.f - FMath::Max(C, H);
		P.Twist(TEXT("spine_01"), S * (-22.f * C + 26.f * H)); P.Twist(TEXT("spine_03"), S * (-26.f * C + 34.f * H)); P.Spine(-6.f * C + 20.f * H); P.Head(6.f * H, S * 14.f * C, 0.f); P.Move(TEXT("pelvis"), FVector(0.f, -5.f * C + 14.f * H, -7.f * (C + H)));
		P.Arm(S, FVector(S * 0.80f, -0.50f, 0.15f), FVector(S * 0.25f, 0.25f, 0.85f), C); P.Arm(S, FVector(-S * 0.12f, 0.98f, 0.18f), FVector(-S * 0.35f, 0.95f, 0.12f), H); P.Arm(-S, FVector(-S * 0.40f, 0.60f, -0.45f), FVector(S * 0.20f, 0.45f, 0.85f), FMath::Max(C, H));
		if (T > 0.75f) { Fx = 0; }
		break;
	}
	case 4: // Packen: beide Haende greifen nach dem Kragen und heben an
	{
		const float G = FWCPose::Up(T, 0.05f, 0.45f), L = FWCPose::Up(T, 0.5f, 0.8f), Sh = FMath::Sin(Tm * 19.f) * L, E = 1.f - FWCPose::Up(T, 1.35f, 1.6f); Calm = 1.f - G * E;
		P.Move(TEXT("pelvis"), FVector(Sh, 0.f, -9.f * G + 5.f * L) * E); P.Spine((20.f * G - 26.f * L) * E); P.Head((-8.f * G + 12.f * L) * E, 8.f * Sh * E, 0.f);
		for (float S : { -1.f, 1.f }) { P.Arm(S, FVector(S * 0.30f, 0.92f, FMath::Lerp(-0.10f, 0.28f, L) + 0.05f * Sh), FVector(-S * 0.24f, 0.90f, FMath::Lerp(0.15f, 0.48f, L)), G * E); P.Leg(S, FVector(S * 0.22f, 0.22f, -0.95f), FVector(S * 0.05f, -0.28f, -0.95f), G * E); }
		if (T > 1.6f) { Fx = 0; }
		break;
	}
	case 5: // Werfen: weit ausholen und nach vorn schleudern
	{
		const float C = FWCPose::Bump(T, 0.f, 0.06f, 0.10f, 0.20f), H = FWCPose::Bump(T, 0.08f, 0.22f, 0.45f, 0.85f); Calm = 1.f - FMath::Max(C, H);
		P.Spine(-24.f * C + 42.f * H); P.Twist(TEXT("spine_03"), -18.f * C + 20.f * H); P.Head(-16.f * H, 0.f, 0.f); P.Move(TEXT("pelvis"), FVector(0.f, 13.f * H, -10.f * H));
		for (float S : { -1.f, 1.f }) { P.Arm(S, FVector(S * 0.40f, 0.35f, 0.85f), FVector(S * 0.10f, -0.15f, 0.95f), C); P.Arm(S, FVector(S * 0.25f, 0.97f, -0.10f), FVector(S * 0.12f, 0.98f, 0.05f), H); P.Leg(S, S < 0.f ? FVector(-0.12f, 0.60f, -0.8f) : FVector(0.12f, -0.40f, -0.9f), S < 0.f ? FVector(0.f, -0.2f, -0.95f) : FVector(0.f, -0.6f, -0.8f), H); }
		if (T > 0.9f) { Fx = 0; }
		break;
	}
	default: break;
	}
	// Unheimliches Zucken: schiefe Haltung, dazu ploetzliche, abgehackte Rucke
	if (Calm > 0.05f)
	{
		P.Head(12.f * Calm, 9.f * FMath::Sin(Tm * 0.7f) * Calm, (19.f + 7.f * FMath::Sin(Tm * 0.43f)) * ((int32)Rnd % 2 ? 1.f : -1.f) * Calm); P.Spine((14.f + 3.f * FMath::Sin(Tm * 1.9f)) * Calm); P.Lean(TEXT("spine_02"), 4.f * FMath::Sin(Tm * 0.9f) * Calm);
		TwWait -= Dt; if (TwWait <= 0.f) { TwWait = FMath::FRand() < 0.5f ? FMath::FRandRange(0.08f, 0.2f) : FMath::FRandRange(0.5f, 1.7f); TwT = 0.f; TwA = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)); TwB = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)); }
		TwT += Dt; const float J = FMath::Exp(-TwT * 7.5f) * FWCPose::Up(TwT, 0.f, 0.03f) * Calm * (Kind == 1 ? 1.9f : (Kind == 3 ? 1.35f : 1.6f));
		P.Head(22.f * TwA.X * J, 40.f * TwA.Y * J, 30.f * TwA.Z * J); P.Twist(TEXT("spine_03"), 16.f * TwB.X * J); P.Lean(TEXT("spine_04"), 14.f * TwB.Y * J); P.Rot(TEXT("clavicle_l"), FVector(0.f, 1.f, 0.f), -16.f * TwA.Z * J); P.Rot(TEXT("clavicle_r"), FVector(0.f, 1.f, 0.f), 16.f * TwB.Z * J);
		P.Rot(TEXT("lowerarm_l"), FVector(1.f, 0.f, 0.f), 46.f * TwB.X * J); P.Rot(TEXT("lowerarm_r"), FVector(1.f, 0.f, 0.f), 46.f * TwA.Y * J); P.Rot(TEXT("upperarm_r"), FVector(0.f, 1.f, 0.f), 18.f * TwB.Y * J);
	}
}

void AWCGegner::Play(const TCHAR* Seq, float Rate, float Start)
{
	UAnimInstance* A = GetMesh()->GetAnimInstance(); if (A) { A->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion); }
	if (UAnimSequenceBase* S = LoadObject<UAnimSequenceBase>(nullptr, Seq, nullptr, LOAD_NoWarn | LOAD_Quiet)) { if (A) { A->PlaySlotAnimationAsDynamicMontage(S, TEXT("DefaultSlot"), 0.08f, 0.18f, Rate, 1, -1.f, Start); } }
}

void AWCGegner::MultiAnim_Implementation(uint8 What)
{
	Fx = What; FxT = 0.f;
	if (What == 6) { Play(TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Med_01.MM_HitReact_Front_Med_01"), 1.2f); }
}

void AWCGegner::OnRep_Dead()
{
	if (!bDead) { return; }
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	if (Pose) { Pose->SetVisibility(false); Number->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, TEXT("spine_04")); }
	GetMesh()->SetVisibility(true, false);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
}
