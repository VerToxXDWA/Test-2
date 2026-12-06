#include "WCNpc.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimInstance.h"
#include "Components/PoseableMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "WCLife.h"
#include "WCCar.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AWCNpc::AWCNpc()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 96.f);
	GetCharacterMovement()->MaxWalkSpeed = 130.f;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 240.f, 0.f);
	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
	// Ohne Controller bewegt sich ein Character sonst gar nicht (Laufen/Patrouille/Story-Gaenge)
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AWCNpc::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	const TCHAR* MeshPath = Variant == 1 ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple") : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");
	const TCHAR* AnimPath = Variant == 1 ? TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C") : TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C");
	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, MeshPath))
	{
		GetMesh()->SetSkeletalMeshAsset(SK);
	}
	if (UClass* Anim = LoadClass<UAnimInstance>(nullptr, AnimPath))
	{
		GetMesh()->SetAnimInstanceClass(Anim);
	}
	WaitTime = FMath::FRandRange(1.f, 4.f);
	GetMesh()->bEnableUpdateRateOptimizations = true;
	GetMesh()->SetCachedMaxDrawDistance(7000.f);

	if (Life > 0) { LifeBegin(); return; }
	if (bSitting) { OnRep_Sit(); }
}

void AWCNpc::WalkRoute(const TArray<FVector>& Points, bool bVanish)
{
	if (Points.Num() == 0) { return; }
	WalkTo(Points[0], bVanish);
	Route = Points;
	Route.RemoveAt(0);
	GetCharacterMovement()->MaxWalkSpeed = 220.f; // eilig
}

void AWCNpc::WalkTo(const FVector& Where, bool bVanish)
{
	Route.Reset();
	StuckTime = 0.f;
	StuckCheckPos = GetActorLocation();
	WalkTarget = Where;
	bWalking = true;
	bArrived = false;
	bVanishAtTarget = bVanish;
	PatrolTarget = FVector::ZeroVector;
}

void AWCNpc::OnRep_Sit()
{
	if (!bSitting)
	{
		if (SitBody) { SitBody->SetVisibility(false); }
		GetMesh()->SetVisibility(true, false);
		GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
		return;
	}
	// Sitzende Figur: keine Bewegung, Kapsel blockiert nur Spieler (nicht den Stuhl)
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	GetCapsuleComponent()->SetCapsuleRadius(30.f);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetCharacterMovement()->SetComponentTickEnabled(false);
	if (!SitBody)
	{
		SitBody = NewObject<UPoseableMeshComponent>(this, TEXT("SitBody"));
		SitBody->SetupAttachment(GetMesh());
		SitBody->SetSkinnedAssetAndUpdate(GetMesh()->GetSkeletalMeshAsset());
		SitBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SitBody->SetCachedMaxDrawDistance(5000.f);
		SitBody->RegisterComponent();
	}
	if (GestBody) { GestBody->SetVisibility(false); bOverlay = false; }
	SitBody->SetVisibility(true);
	GetMesh()->SetVisibility(false, false);
	GetMesh()->bCastHiddenShadow = false;
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f - 47.f)); // Becken auf Sitzhoehe (ca. 48 cm)
	SitFrames = 0;
}

void AWCNpc::ApplySitPose()
{
	// Sitzpose aus der Grundpose: Oberschenkel nach vorn, Unterschenkel senkrecht, Haende auf den Oberschenkeln
	if (!SitBody)
	{
		return;
	}
	const FVector F = GetActorForwardVector(), U = FVector::UpVector;
	auto Aim = [&](const TCHAR* Bone, const TCHAR* Child, const FVector& WantDir)
	{
		const FName B(Bone), C(Child);
		FTransform TB = SitBody->GetBoneTransformByName(B, EBoneSpaces::WorldSpace);
		const FVector Cur = (SitBody->GetBoneLocationByName(C, EBoneSpaces::WorldSpace) - TB.GetLocation()).GetSafeNormal();
		if (Cur.IsNearlyZero()) { return; }
		const FQuat Delta = FQuat::FindBetweenNormals(Cur, WantDir.GetSafeNormal());
		TB.SetRotation(Delta * TB.GetRotation());
		SitBody->SetBoneTransformByName(B, TB, EBoneSpaces::WorldSpace);
	};
	const FVector R = GetActorRightVector();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bL = Side == 0;
		const float S = bL ? -1.f : 1.f;
		Aim(bL ? TEXT("thigh_l") : TEXT("thigh_r"), bL ? TEXT("calf_l") : TEXT("calf_r"), F + R * S * 0.08f);
		Aim(bL ? TEXT("calf_l") : TEXT("calf_r"), bL ? TEXT("foot_l") : TEXT("foot_r"), -U + F * 0.05f);
		Aim(bL ? TEXT("upperarm_l") : TEXT("upperarm_r"), bL ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), -U * 0.85f + F * 0.35f + R * S * 0.1f);
		Aim(bL ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), bL ? TEXT("hand_l") : TEXT("hand_r"), F - U * 0.15f + R * -S * 0.15f);
	}
	Aim(TEXT("spine_03"), TEXT("spine_05"), U + F * 0.12f);
}

void AWCNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Life > 0) { if (HasAuthority()) { LifeTick(DeltaSeconds); } LifeVisual(DeltaSeconds); return; }
	if (bSitting)
	{
		// Pose in den ersten Bildern setzen (Bones brauchen eine gueltige Welt-Lage)
		if (SitFrames < 3) { ++SitFrames; ApplySitPose();  if (SitFrames == 3) { UE_LOG(LogTemp, Log, TEXT("WC_SIT %s Verschiebung=%.1f Becken=%s"), *TalkId.ToString(), FVector::Dist(GetActorLocation(), Home), *(SitBody ? (SitBody->GetBoneLocationByName(TEXT("pelvis"), EBoneSpaces::WorldSpace) - GetActorLocation()).ToString() : FString())); } }
		return;
	}
	if (bWalking)
	{
		FVector To = WalkTarget - GetActorLocation();
		To.Z = 0.f;
		if (To.Size() < 50.f && Route.Num() > 0)
		{
			WalkTarget = Route[0];
			Route.RemoveAt(0);
			StuckTime = 0.f;
			StuckCheckPos = GetActorLocation();
			return;
		}
		// Haengt die Figur fest (Wand, Kiste), springt sie zum naechsten Punkt, damit die Szene weitergeht
		StuckTime += DeltaSeconds;
		if (StuckTime > 2.5f)
		{
			if (FVector::Dist2D(GetActorLocation(), StuckCheckPos) < 40.f)
			{
				SetActorLocation(FVector(WalkTarget.X, WalkTarget.Y, GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			}
			StuckTime = 0.f;
			StuckCheckPos = GetActorLocation();
		}
		if (To.Size() < 50.f)
		{
			bWalking = false;
			bArrived = true;
			if (bVanishAtTarget) { Destroy(); }
			return;
		}
		AddMovementInput(To.GetSafeNormal(), 1.f);
		return;
	}
	if (PatrolTarget.IsZero())
	{
		return;
	}
	if (WaitTime > 0.f)
	{
		WaitTime -= DeltaSeconds;
		return;
	}
	const FVector Goal = bToTarget ? PatrolTarget : Home;
	FVector To = Goal - GetActorLocation();
	To.Z = 0.f;
	if (To.Size() < 60.f)
	{
		bToTarget = !bToTarget;
		WaitTime = FMath::FRandRange(3.f, 7.f);
		return;
	}
	AddMovementInput(To.GetSafeNormal(), 1.f);
}

void AWCNpc::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCNpc, bSitting);
	DOREPLIFETIME(AWCNpc, Act);
	DOREPLIFETIME(AWCNpc, Carry);
	DOREPLIFETIME(AWCNpc, NetPos);
	DOREPLIFETIME(AWCNpc, NetYaw);
	DOREPLIFETIME_CONDITION(AWCNpc, Life, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AWCNpc, TalkId, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AWCNpc, Variant, COND_InitialOnly);
}

// ======================================================================
// Eigenes Leben: tippen, Akten holen und bringen, Kaffee holen, reden, herumlaufen. Alles gewuerfelt, nichts gescriptet.
// Der Server entscheidet und bewegt; Mitspieler bekommen Ort, Blickrichtung, Taetigkeit und was in der Hand ist.
// ======================================================================
enum : uint8 { PL_None, PL_Home, PL_Files, PL_Deliver, PL_Coffee, PL_Toilet, PL_Talk, PL_Wander, PL_Shop };

void AWCNpc::LifeBegin()
{
	WalkAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"));
	IdleAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->SetComponentTickEnabled(false);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	const FWCLife& G = FWCLife::Get();
	if (HasAuthority())
	{
		SetReplicateMovement(false);
		Yaw = WantYaw = GetActorRotation().Yaw; HomeYaw = Yaw;
		SpeedL = FMath::FRandRange(125.f, 160.f); Lane = FMath::FRandRange(8.f, 20.f);
		if (bSitting)
		{
			for (int32 i = 0; i < G.Seats.Num(); ++i) { if (FVector::Dist(G.Seats[i].Sit, GetActorLocation()) < 60.f) { Seat = i; } }
			if (Seat != INDEX_NONE) { Node = HomeNode = G.Seats[Seat].Node; Foot = G.Nodes[Node].P; SetActorLocation(G.Seats[Seat].Sit); SetAct(G.Seats[Seat].bDesk ? EWCAct::Type : EWCAct::Idle, FMath::FRandRange(4.f, 45.f)); }
			else { Life = 0; OnRep_Sit(); return; }
		}
		else
		{
			Foot = GetActorLocation() - FVector(0.f, 0.f, 97.f);
			Node = HomeNode = G.Nearest(Foot, Life == 2 ? WCA_Street : WCA_Wcpd);
			SetAct(EWCAct::Idle, FMath::FRandRange(2.f, 14.f));
		}
		NetPos = GetActorLocation(); NetYaw = Yaw;
	}
	OnRep_Sit();
	OnRep_Act();
}

void AWCNpc::SetAct(EWCAct A, float Seconds)
{
	ActT = Seconds;
	if (Act != A) { Act = A; OnRep_Act(); }
}

void AWCNpc::OnRep_Act()
{
	// Laufen oder stehen: einfache Einzelanimation (billig, ohne Anim-Blueprint)
	const bool bW = Act == EWCAct::Walk;
	if (Life > 0 && (!bAnimInit || bW != bAnimWalk))
	{
		bAnimInit = true; bAnimWalk = bW;
		if (UAnimSequence* S = bW ? WalkAnim.Get() : IdleAnim.Get()) { GetMesh()->PlayAnimation(S, true); GetMesh()->SetPlayRate(bW ? 0.55f : FMath::FRandRange(0.85f, 1.1f)); }
	}
	if (Carry > 0 && !Prop)
	{
		Prop = NewObject<UStaticMeshComponent>(this, TEXT("Prop"));
		Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Prop->SetupAttachment(GetMesh());
		Prop->SetCachedMaxDrawDistance(3000.f);
		Prop->RegisterComponent();
	}
	if (Prop)
	{
		Prop->SetVisibility(Carry > 0);
		if (Carry > 0)
		{
			Prop->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Carry == 1 ? TEXT("/Game/WillowCity/Wcpd/SM_Wcpd_PropFolder.SM_Wcpd_PropFolder") : TEXT("/Game/WillowCity/Wcpd/SM_Wcpd_PropMug.SM_Wcpd_PropMug")));
			Prop->SetRelativeScale3D(Carry == 1 ? FVector(0.85f, 1.f, 0.7f) : FVector(1.1f));
		}
	}
}

void AWCNpc::StandUp()
{
	if (!bSitting) { return; }
	const FWCLife& G = FWCLife::Get();
	bSitting = false; OnRep_Sit();
	if (Seat != INDEX_NONE) { Node = G.Seats[Seat].Node; Foot = G.Nodes[Node].P; }
	SetActorLocation(Foot + FVector(0.f, 0.f, 97.f));
}

void AWCNpc::SitDown()
{
	const FWCLife& G = FWCLife::Get();
	if (Seat == INDEX_NONE) { return; }
	SetActorLocation(G.Seats[Seat].Sit);
	Yaw = WantYaw = G.Seats[Seat].Yaw;
	SetActorRotation(FRotator(0.f, Yaw, 0.f));
	bSitting = true; OnRep_Sit();
}

void AWCNpc::GoNode(int32 To, uint8 InPlan)
{
	const FWCLife& G = FWCLife::Get();
	TArray<FVector> P;
	if (!G.Path(Node, To, P)) { SetAct(Act, 4.f); return; }
	StandUp();
	Plan = InPlan; LastPlan = InPlan; GoalNode = To;
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("WCTour"));
	static const TCHAR* PN[] = { TEXT("bleibt"), TEXT("zurueck"), TEXT("Akte holen"), TEXT("Akte bringen"), TEXT("Kaffee"), TEXT("WC"), TEXT("reden"), TEXT("herumlaufen"), TEXT("einkaufen") };
	if (bLog) { UE_LOG(LogTemp, Log, TEXT("WC_ACT %u %s: %s (%d Punkte)"), GetUniqueID(), Life == 1 ? TEXT("Beamter") : TEXT("Passant"), PN[InPlan], P.Num()); }
	// Rechts halten, damit Entgegenkommende aneinander vorbeikommen
	for (int32 i = 1; i + 1 < P.Num(); ++i)
	{
		const FVector D = (P[i + 1] - P[i - 1]).GetSafeNormal2D();
		P[i] += FVector(-D.Y, D.X, 0.f) * Lane;
	}
	Way = P;
	SetAct(EWCAct::Walk, 999.f);
}

void AWCNpc::BeTalkedTo(AWCNpc* From, float Seconds)
{
	if (!From || Act == EWCAct::Walk) { return; }
	Partner = From;
	if (!bSitting) { WantYaw = (From->GetActorLocation() - GetActorLocation()).Rotation().Yaw; }
	SetAct(EWCAct::Talk, Seconds);
}

// Eine Entscheidung wuerfeln (gewichtet, ohne feste Reihenfolge; gerade Gemachtes ist seltener)
void AWCNpc::Think()
{
	const FWCLife& G = FWCLife::Get();
	Partner.Reset(); Plan = PL_None;
	struct FOpt { uint8 P; float W; };
	TArray<FOpt> O;
	int32 OnCoffee = 0, OnFiles = 0;
	for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It) { if (*It != this && (It->Plan == PL_Coffee || It->Plan == PL_Toilet)) { ++OnCoffee; } if (*It != this && It->Plan == PL_Files) { ++OnFiles; } }
	if (Life == 1)
	{
		const bool bAtHome = bSitting || Node == HomeNode;
		if (Carry == 1) { O.Add({ PL_Deliver, 10.f }); }
		else if (Carry == 2 && !bAtHome) { O.Add({ PL_Home, 8.f }); O.Add({ PL_Talk, 2.f }); }
		else
		{
			if (!bAtHome) { O.Add({ PL_Home, 9.f }); }
			O.Add({ PL_Files, OnFiles < 2 ? 2.2f : 0.f }); O.Add({ PL_Talk, 2.6f }); O.Add({ PL_Wander, 1.1f });
			if (OnCoffee < 3) { O.Add({ PL_Coffee, 1.3f }); O.Add({ PL_Toilet, 0.4f }); }
			if (bAtHome) { O.Add({ PL_None, 9.f }); }
		}
	}
	else
	{
		O.Add({ PL_Wander, 10.f }); O.Add({ PL_Shop, 2.5f });
		if (OnCoffee < 4) { O.Add({ PL_Coffee, 2.f }); }
		O.Add({ PL_Talk, 1.5f });
	}
	float Sum = 0.f;
	for (FOpt& X : O) { if (X.P == LastPlan && X.P != PL_None) { X.W *= 0.35f; } Sum += X.W; }
	float R = FMath::FRandRange(0.f, Sum); uint8 Pick = PL_None;
	for (const FOpt& X : O) { R -= X.W; if (R <= 0.f) { Pick = X.P; break; } }

	if (Pick == PL_Files) { GoNode(G.Files[FMath::RandRange(0, G.Files.Num() - 1)], PL_Files); }
	else if (Pick == PL_Coffee) { GoNode(G.Coffee[0], PL_Coffee); }
	else if (Pick == PL_Toilet) { GoNode(G.Toilet[0], PL_Toilet); }
	else if (Pick == PL_Shop) { GoNode(G.Shop[FMath::RandRange(0, G.Shop.Num() - 1)], PL_Shop); }
	else if (Pick == PL_Home) { GoNode(HomeNode, PL_Home); }
	else if (Pick == PL_Wander) { GoNode(G.RandomNode(Life == 2 ? (uint8)WCA_Street : (uint8)WCA_Wcpd), PL_Wander); }
	else if (Pick == PL_Talk || Pick == PL_Deliver)
	{
		// Jemanden aussuchen, der gerade frei ist
		TArray<AWCNpc*> C;
		for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It)
		{
			if (*It != this && It->IsFree() && It->Life == Life && (Life == 1 || FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 4000.f)) { C.Add(*It); }
		}
		if (C.Num() == 0) { LastPlan = PL_None; SetAct(bSitting && Seat != INDEX_NONE && G.Seats[Seat].bDesk ? EWCAct::Type : EWCAct::Idle, FMath::FRandRange(3.f, 8.f)); return; }
		AWCNpc* T = C[FMath::RandRange(0, C.Num() - 1)];
		Partner = T;
		GoNode(T->bSitting ? T->Node : T->Node, Pick);
		Partner = T;
	}
	else
	{
		LastPlan = PL_None;
		SetAct(bSitting && Seat != INDEX_NONE && G.Seats[Seat].bDesk ? EWCAct::Type : EWCAct::Idle, FMath::FRandRange(18.f, 70.f));
	}
}

void AWCNpc::Arrive()
{
	const FWCLife& G = FWCLife::Get();
	Node = GoalNode;
	// Nicht in jemandem stehen, der hier schon steht
	if (!(Plan == PL_Home && Seat != INDEX_NONE))
	{
		for (int32 Try = 0; Try < 4; ++Try)
		{
			const AWCNpc* Near = nullptr;
			for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It) { if (*It != this && It->Life > 0 && !It->bSitting && It->Act != EWCAct::Walk && FVector::Dist(It->GetFoot(), Foot) < 65.f) { Near = *It; break; } }
			if (!Near) { break; }
			const FVector S = FRotator(0.f, Yaw + (Try % 2 == 0 ? 90.f : -90.f), 0.f).Vector();
			Foot += FVector(S.X, S.Y, 0.f) * (62.f + 20.f * Try);
		}
	}
	if (Plan == PL_Files) { const int32 i = G.Files.IndexOfByKey(Node); WantYaw = i != INDEX_NONE ? G.FilesYaw[i] : WantYaw; SetAct(EWCAct::Reach, FMath::FRandRange(2.5f, 6.f)); }
	else if (Plan == PL_Coffee) { WantYaw = G.CoffeeYaw; SetAct(EWCAct::Reach, FMath::FRandRange(3.f, 7.f)); }
	else if (Plan == PL_Toilet) { SetAct(EWCAct::Idle, FMath::FRandRange(6.f, 14.f)); }
	else if (Plan == PL_Shop) { WantYaw = FMath::FRandRange(-180.f, 180.f); SetAct(EWCAct::Reach, FMath::FRandRange(3.f, 9.f)); }
	else if (Plan == PL_Talk || Plan == PL_Deliver)
	{
		AWCNpc* T = Partner.Get();
		if (T && T->GetAct() != EWCAct::Walk && FVector::Dist(T->GetActorLocation(), GetActorLocation()) < 320.f)
		{
			// Nicht ineinander stehen: ein Stueck zur Seite, dann zueinander drehen
			if (!T->bSitting && FVector::Dist2D(T->GetFoot(), Foot) < 70.f) { const FVector S = FRotator(0.f, Yaw, 0.f).Vector(); Foot -= FVector(S.X, S.Y, 0.f) * 75.f; SetActorLocation(Foot + FVector(0.f, 0.f, 97.f)); }
			WantYaw = (T->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
			const float Sec = Plan == PL_Deliver ? FMath::FRandRange(3.f, 6.f) : FMath::FRandRange(6.f, 20.f);
			T->BeTalkedTo(this, Sec);
			SetAct(EWCAct::Talk, Sec);
			if (Plan == PL_Deliver) { Carry = 0; OnRep_Act(); }
		}
		else { Partner.Reset(); SetAct(EWCAct::Idle, FMath::FRandRange(1.f, 3.f)); }
	}
	else if (Plan == PL_Home)
	{
		if (Seat != INDEX_NONE) { SitDown(); SetAct(Carry == 2 ? EWCAct::Drink : (G.Seats[Seat].bDesk ? EWCAct::Type : EWCAct::Idle), Carry == 2 ? FMath::FRandRange(8.f, 16.f) : FMath::FRandRange(25.f, 80.f)); }
		else { WantYaw = HomeYaw; SetAct(EWCAct::Idle, FMath::FRandRange(8.f, 25.f)); }
	}
	else { SetAct(Carry == 2 ? EWCAct::Drink : EWCAct::Idle, FMath::FRandRange(2.f, 9.f)); }
}

bool AWCNpc::Blocked(const FVector& Dir) const
{
	const FVector L = GetActorLocation();
	auto Ahead = [&](const FVector& P, float R) { const FVector D = P - L; return FMath::Abs(D.Z) < 150.f && D.Size2D() < R && FVector::DotProduct(D.GetSafeNormal2D(), Dir) > 0.45f; };
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr) { if (Ahead(P->GetActorLocation(), Cast<AWCCar>(P) ? 380.f : 105.f)) { return true; } }
	}
	for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It)
	{
		// Wer hinter jemandem geht, wartet kurz; Entgegenkommende weichen nach rechts aus
		if (*It != this && It->Life > 0 && !It->bSitting && Ahead(It->GetActorLocation(), 80.f) && (It->Act != EWCAct::Walk || FVector::DotProduct(It->GetActorForwardVector(), Dir) > 0.2f)) { return true; }
	}
	return false;
}

void AWCNpc::LifeTick(float Dt)
{
	if (Act == EWCAct::Walk)
	{
		if (Way.Num() == 0) { Arrive(); }
		else
		{
			FVector To = Way[0] - Foot;
			const float Flat = To.Size2D();
			if (Flat < 14.f) { Foot.Z = Way[0].Z; Way.RemoveAt(0); if (Way.Num() == 0) { Arrive(); } }
			else
			{
				const FVector Dir = To.GetSafeNormal2D();
				WantYaw = Dir.Rotation().Yaw;
				GhostT -= Dt;
				if ((GFrameCounter + GetUniqueID()) % 4 == 0) { bBlk = GhostT <= 0.f && Blocked(Dir); }
				if (bBlk)
				{
					BlockT += Dt;
					if (BlockT > 2.2f) { GhostT = 2.5f; BlockT = 0.f; bBlk = false; } // nicht ewig stehen bleiben
				}
				else
				{
					BlockT = 0.f;
					const float Turn = FMath::Abs(FRotator::NormalizeAxis(WantYaw - Yaw));
					const float V = SpeedL * (Turn > 70.f ? 0.35f : 1.f) * Dt;
					const float K = FMath::Min(1.f, V / FMath::Max(Flat, 1.f));
					Foot += To * K; // Hoehe laeuft mit (Treppen, Bordstein)
				}
			}
		}
	}
	else
	{
		ActT -= Dt;
		if (ActT <= 0.f)
		{
			if (Act == EWCAct::Reach && Plan == PL_Files) { Carry = 1; OnRep_Act(); }
			else if (Act == EWCAct::Reach && Plan == PL_Coffee) { Carry = 2; OnRep_Act(); if (Life == 2) { SetAct(EWCAct::Drink, FMath::FRandRange(5.f, 12.f)); Plan = PL_None; return; } }
			else if (Act == EWCAct::Drink) { Carry = 0; OnRep_Act(); }
			Think();
		}
	}
	if (!bSitting)
	{
		// Wer vom Spieler angerempelt wird, laesst ihn durch (niemand versperrt Tueren)
		float NearP = 1.e6f;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { if (const APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr) { NearP = FMath::Min(NearP, (float)FVector::Dist(P->GetActorLocation(), GetActorLocation())); } }
		PushT = NearP < 92.f ? PushT + Dt : 0.f;
		if (PushT > 0.3f && !bLetPass) { bLetPass = true; GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); }
		else if (bLetPass && NearP > 130.f) { bLetPass = false; GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); }
	}
	if (!bSitting)
	{
		Yaw += FMath::Clamp(FRotator::NormalizeAxis(WantYaw - Yaw), -260.f * Dt, 260.f * Dt);
		SetActorLocationAndRotation(Foot + FVector(0.f, 0.f, 97.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	NetPos = GetActorLocation(); NetYaw = Yaw;
}

// Darstellung auf jedem Rechner: weich nachziehen (Mitspieler), Arme beim Tippen, Reden, Tragen
void AWCNpc::LifeVisual(float Dt)
{
	if (!HasAuthority())
	{
		const FVector L = GetActorLocation(), T = NetPos;
		SetActorLocationAndRotation(FVector::Dist(L, T) > 250.f ? T : FMath::VInterpTo(L, T, Dt, 9.f), FMath::RInterpTo(GetActorRotation(), FRotator(0.f, NetYaw, 0.f), Dt, 9.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (GetNetMode() == NM_DedicatedServer) { return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const float Dist = PC && PC->PlayerCameraManager ? FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) : 0.f;
	AnimT += Dt;
	auto Aim = [&](UPoseableMeshComponent* B, const TCHAR* Bone, const TCHAR* Child, const FVector& Want)
	{
		FTransform TB = B->GetBoneTransformByName(FName(Bone), EBoneSpaces::WorldSpace);
		const FVector Cur = (B->GetBoneLocationByName(FName(Child), EBoneSpaces::WorldSpace) - TB.GetLocation()).GetSafeNormal();
		if (Cur.IsNearlyZero()) { return; }
		TB.SetRotation(FQuat::FindBetweenNormals(Cur, Want.GetSafeNormal()) * TB.GetRotation());
		B->SetBoneTransformByName(FName(Bone), TB, EBoneSpaces::WorldSpace);
	};
	const FVector F = GetActorForwardVector(), R = GetActorRightVector(), U = FVector::UpVector;
	if (bSitting)
	{
		if (SitFrames < 3) { ++SitFrames; ApplySitPose(); return; }
		if (!SitBody || Dist > 2500.f || !SitBody->WasRecentlyRendered(0.3f)) { return; }
		const float P = AnimT * 9.f + GetUniqueID();
		for (int32 S = 0; S < 2; ++S)
		{
			const float Sg = S == 0 ? -1.f : 1.f;
			const TCHAR* Up = S == 0 ? TEXT("upperarm_l") : TEXT("upperarm_r"); const TCHAR* Lo = S == 0 ? TEXT("lowerarm_l") : TEXT("lowerarm_r"); const TCHAR* Ha = S == 0 ? TEXT("hand_l") : TEXT("hand_r"); const TCHAR* Fi = S == 0 ? TEXT("middle_01_l") : TEXT("middle_01_r");
			if (Act == EWCAct::Type)
			{
				// Tippen: Unterarme nach vorn auf die Tastatur, Haende federn abwechselnd, ab und zu Pause
				const bool bPause = FMath::Frac(AnimT * 0.11f + GetUniqueID() * 0.37f) > 0.8f;
				const float K = bPause ? 0.f : FMath::Sin(P * (1.f + 0.13f * S) + S * 1.9f);
				Aim(SitBody, Up, Lo, -U * 0.72f + F * 0.62f + R * Sg * 0.10f);
				Aim(SitBody, Lo, Ha, F + U * (0.10f + 0.03f * K) - R * Sg * 0.22f);
				Aim(SitBody, Ha, Fi, F - U * (0.22f + 0.16f * K));
			}
			else if (Act == EWCAct::Talk)
			{
				const float K = FMath::Sin(AnimT * (2.1f + 0.5f * S) + GetUniqueID() + S * 2.f);
				Aim(SitBody, Up, Lo, -U * 0.85f + F * (0.35f + 0.12f * K) + R * Sg * 0.12f);
				Aim(SitBody, Lo, Ha, F + U * (0.25f + 0.3f * K) + R * Sg * 0.1f);
			}
			else if (Act == EWCAct::Drink && S == 1)
			{
				const float K = FMath::Clamp(FMath::Sin(AnimT * 1.1f) * 1.4f, 0.f, 1.f);
				Aim(SitBody, Up, Lo, -U * (0.85f - 0.3f * K) + F * (0.4f + 0.3f * K)); Aim(SitBody, Lo, Ha, FMath::Lerp(F, U * 0.9f - F * 0.25f - R * 0.15f, K));
			}
			else
			{
				Aim(SitBody, Up, Lo, -U * 0.85f + F * 0.35f + R * Sg * 0.1f); Aim(SitBody, Lo, Ha, F - U * 0.15f - R * Sg * 0.15f);
			}
		}
		if (Prop && Carry > 0) { if (Prop->GetAttachParent() != SitBody) { Prop->AttachToComponent(SitBody, FAttachmentTransformRules::KeepRelativeTransform); } Prop->SetWorldLocationAndRotation(SitBody->GetBoneLocationByName(TEXT("middle_01_r"), EBoneSpaces::WorldSpace) + U * 2.f, FRotator(0.f, GetActorRotation().Yaw, 0.f)); }
		return;
	}
	// Stehend oder gehend: Arme nur in der Naehe ueberlagern
	const bool bNeed = Dist < 2200.f && (Carry > 0 || Act == EWCAct::Talk || Act == EWCAct::Reach || Act == EWCAct::Drink);
	if (bNeed && !GestBody)
	{
		GestBody = NewObject<UPoseableMeshComponent>(this, TEXT("GestBody"));
		GestBody->SetupAttachment(GetMesh());
		GestBody->SetSkinnedAssetAndUpdate(GetMesh()->GetSkeletalMeshAsset());
		GestBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GestBody->RegisterComponent();
	}
	if (bNeed != bOverlay)
	{
		bOverlay = bNeed;
		if (GestBody) { GestBody->SetVisibility(bNeed); }
		GetMesh()->SetVisibility(!bNeed, false);
		GetMesh()->VisibilityBasedAnimTickOption = bNeed ? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones : EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		GetMesh()->bEnableUpdateRateOptimizations = !bNeed;
	}
	if (!bNeed || !GestBody) { if (Prop && Carry > 0) { Prop->SetVisibility(false); } return; }
	GestBody->CopyPoseFromSkeletalComponent(GetMesh());
	if (Act == EWCAct::Talk)
	{
		for (int32 S = 0; S < 2; ++S)
		{
			const float Sg = S == 0 ? -1.f : 1.f, K = FMath::Sin(AnimT * (2.3f + 0.6f * S) + GetUniqueID() + S * 2.2f);
			Aim(GestBody, S == 0 ? TEXT("upperarm_l") : TEXT("upperarm_r"), S == 0 ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), -U + F * (0.18f + 0.15f * K) + R * Sg * 0.22f);
			Aim(GestBody, S == 0 ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), S == 0 ? TEXT("hand_l") : TEXT("hand_r"), F + U * (0.15f + 0.35f * K) + R * Sg * 0.08f);
		}
	}
	else if (Act == EWCAct::Reach)
	{
		const float K = FMath::Sin(AnimT * 3.f + GetUniqueID());
		Aim(GestBody, TEXT("upperarm_r"), TEXT("lowerarm_r"), F * 0.9f - U * (0.35f - 0.2f * K)); Aim(GestBody, TEXT("lowerarm_r"), TEXT("hand_r"), F + U * 0.15f * K);
	}
	if (Carry > 0)
	{
		const float K = Act == EWCAct::Drink && Carry == 2 ? FMath::Clamp(FMath::Sin(AnimT * 1.1f) * 1.4f, 0.f, 1.f) : 0.f;
		Aim(GestBody, TEXT("upperarm_r"), TEXT("lowerarm_r"), -U * (0.95f - 0.35f * K) + F * (0.15f + 0.4f * K) + R * 0.1f);
		Aim(GestBody, TEXT("lowerarm_r"), TEXT("hand_r"), FMath::Lerp(F + U * 0.05f, U * 0.9f - F * 0.2f - R * 0.15f, K));
		if (Carry == 1) { Aim(GestBody, TEXT("upperarm_l"), TEXT("lowerarm_l"), -U * 0.95f + F * 0.25f - R * 0.08f); Aim(GestBody, TEXT("lowerarm_l"), TEXT("hand_l"), F + R * 0.35f + U * 0.05f); }
		if (Prop)
		{
			Prop->SetVisibility(true);
			if (Prop->GetAttachParent() != GestBody) { Prop->AttachToComponent(GestBody, FAttachmentTransformRules::KeepRelativeTransform); }
			const FVector H = GestBody->GetBoneLocationByName(TEXT("middle_01_r"), EBoneSpaces::WorldSpace);
			Prop->SetWorldLocationAndRotation(Carry == 1 ? H + F * 2.f + U * 5.f - R * 9.f : H + U * 4.f, FRotator(0.f, GetActorRotation().Yaw + (Carry == 1 ? 90.f : 0.f), 0.f));
		}
	}
}
