#include "WCStory.h"
#include "WCNpc.h"
#include "WCDoor.h"
#include "WCItems.h"
#include "WCCar.h"
#include "WCKampf.h"
#include "WCWorld.h"
#include "WCOrte.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "Willow_CityCharacter.h"

// Punkte in der Arena (alte Willow-Lage; WCOrte::Map setzt sie auf der Greyford-Karte an den neuen Platz der Halle)
#define GArenaGate WCOrte::Map(FVector(3000.f, 1300.f, 110.f))
#define GLockerDoor WCOrte::Map(FVector(4480.f, 3560.f, 110.f))
// Wege in der Halle: zwischen Ring und Tribuene hindurch (gerade Linien liefen gegen Waende)
#define GHallIn WCOrte::Map(FVector(3000.f, 1650.f, 110.f))
#define GHallCorner WCOrte::Map(FVector(3630.f, 1800.f, 110.f))
#define GHallBack WCOrte::Map(FVector(3630.f, 3450.f, 110.f))
#define GLockerFront WCOrte::Map(FVector(4420.f, 3470.f, 110.f))

AWCStory::AWCStory()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	// Koop: der Server spielt die Story, alle Mitspieler sehen Ziel, Markierung und Dialog
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.f);
}

void AWCStory::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCStory, State);
	DOREPLIFETIME(AWCStory, RepSpeakers);
	DOREPLIFETIME(AWCStory, RepTexts);
	DOREPLIFETIME(AWCStory, Objective);
	DOREPLIFETIME(AWCStory, Marker);
	DOREPLIFETIME(AWCStory, bMarker);
}

void AWCStory::SyncLines()
{
	RepSpeakers.Reset();
	RepTexts.Reset();
	for (const auto& L : Lines) { RepSpeakers.Add(L.Key); RepTexts.Add(L.Value); }
}

void AWCStory::Command(UWorld* World, APawn* From, uint8 Cmd, FName Id)
{
	if (!World || !WC_STORY_MODE) { return; } // Story abgeschaltet (WCItems.h)
	if (World->GetNetMode() == NM_Client)
	{
		// Am Client: an den Server schicken (ueber die eigene Spielfigur)
		if (AWillow_CityCharacter* C = Cast<AWillow_CityCharacter>(From)) { C->ServerStory(Cmd, Id); }
		return;
	}
	AWCStory* S = Get(World);
	if (!S) { return; }
	if (Cmd == 0) { S->StartChapter(); }
	else if (Cmd == 1) { S->Advance(); }
	else if (Cmd == 2) { S->Talk(Id); }
}

AWCStory* AWCStory::Get(UWorld* World)
{
	if (!World) { return nullptr; }
	for (TActorIterator<AWCStory> It(World); It; ++It) { return *It; }
	// Nur der Server legt die Story an; Clients bekommen sie ueber das Netzwerk
	if (World->GetNetMode() == NM_Client) { return nullptr; }
	return World->SpawnActor<AWCStory>(AWCStory::StaticClass());
}

AWCNpc* AWCStory::FindNpc(FName Id) const
{
	for (TActorIterator<AWCNpc> It(GetWorld()); It; ++It)
	{
		if (It->TalkId == Id) { return *It; }
	}
	return nullptr;
}

AWCDoor* AWCStory::FindLockerDoor() const
{
	AWCDoor* Best = nullptr; float BestD = 400.f;
	for (TActorIterator<AWCDoor> It(GetWorld()); It; ++It)
	{
		const float D = FVector::Dist2D(It->GetActorLocation(), GLockerDoor);
		if (D < BestD) { BestD = D; Best = *It; }
	}
	return Best;
}

void AWCStory::SetGoal(const FString& Text, const FVector* Where)
{
	Objective = Text;
	bMarker = Where != nullptr;
	if (Where) { Marker = *Where; }
}

void AWCStory::Say(std::initializer_list<TPair<FString, FString>> L, TFunction<void()> Then)
{
	for (const auto& P : L) { Lines.Add(P); }
	OnLinesDone = Then;
	SyncLines();
}

void AWCStory::Advance()
{
	if (Lines.Num() == 0) { return; }
	Lines.RemoveAt(0);
	SyncLines();
	if (Lines.Num() == 0 && OnLinesDone)
	{
		TFunction<void()> F = MoveTemp(OnLinesDone);
		OnLinesDone = nullptr;
		F();
	}
}

void AWCStory::StartChapter()
{
	State = EWCStoryState::Station;
	bBriefed = bTalkedSec1 = bTalkedSec2 = false;
	Lines.Reset();
	SyncLines();
	if (AWCKampf* K = AWCKampf::Get(GetWorld(), false)) { K->Reset_(); }
	const FVector Board = WCOrte::House(1).At(-6.9f, 6.45f, 0.f) + FVector(0.f, 0.f, 95.f); // Chef im Besprechungsraum
	SetGoal(TEXT("Melde dich beim Chef im Besprechungsraum"), &Board);
	Say({ { TEXT("KAPITEL 1"), TEXT("Der erste Einsatz. Willow City, kurz nach Mitternacht.") } });
}

void AWCStory::Talk(FName Id)
{
	if (Lines.Num() > 0) { Advance(); return; }
	const FString S = Id.ToString();
	if (S == TEXT("KOLLEGIN"))
	{
		Say({ { TEXT("KOLLEGIN"), TEXT("Die Funkzentrale ist seit heute Nacht völlig überlastet.") },
		      { TEXT("KOLLEGIN"), TEXT("Überall Meldungen über Leute, die andere angreifen...") } });
	}
	else if (S == TEXT("KOLLEGE"))
	{
		Say({ { TEXT("KOLLEGE"), TEXT("Der Kaffee ist kalt, die Heizung ist aus und draußen brennt die Stadt.") },
		      { TEXT("KOLLEGE"), TEXT("Willkommen im W.C.P.D.") } });
	}
	else if (S == TEXT("MILLER"))
	{
		if (!bBriefed) { Say({ { TEXT("MILLER"), TEXT("Der Chef wartet hinten links im Besprechungsraum auf dich.") } }); }
		else { Say({ { TEXT("MILLER"), TEXT("Ich komme nach, sobald ich kann. Fahr schon mal vor!") } }); }
	}
	else if (S == TEXT("CHEF"))
	{
		if (bBriefed)
		{
			Say({ { TEXT("CHEF"), TEXT("Worauf wartest du? Der Streifenwagen steht draußen!") } });
			return;
		}
		Say({ { TEXT("CHEF"), TEXT("Gut, dass du da bist. Wir haben einen Notruf aus der Kampfhalle.") },
		      { TEXT("CHEF"), TEXT("Ein Boxer ist mitten im Training völlig ausgerastet.") },
		      { TEXT("CHEF"), TEXT("Die Security hat ihn in die Umkleide gesperrt. Beide haben Wunden von ihm.") },
		      { TEXT("CHEF"), TEXT("Fahr hin und sichere die Lage. Miller kommt nach.") },
		      { TEXT("CHEF"), TEXT("Der Streifenwagen steht draußen.") } },
		    [this]()
		    {
			    bBriefed = true;
			    State = EWCStoryState::Drive;
			    const FVector Car = WCOrte::MapCity(-30.f, -5.f, 1.1f);
			    SetGoal(TEXT("Steig in den Streifenwagen und fahr zur Kampfhalle"), &Car);
		    });
	}
	else if (S == TEXT("SECURITY1"))
	{
		Say({ { TEXT("SECURITY"), TEXT("Endlich! Der Typ ist mitten im Sparring durchgedreht.") },
		      { TEXT("SECURITY"), TEXT("Er hat mich in den Arm gebissen. Wie ein Tier!") },
		      { TEXT("SECURITY"), TEXT("Wir haben ihn zu zweit in die Umkleide gezerrt und abgeschlossen.") } },
		    [this]() { bTalkedSec1 = true; });
	}
	else if (S == TEXT("SECURITY2"))
	{
		Say({ { TEXT("SECURITY"), TEXT("Pass bloß auf. Der ist stark wie ein Bär.") },
		      { TEXT("SECURITY"), TEXT("Und seine Augen... die waren völlig leer. Als wäre da niemand mehr.") },
		      { TEXT("SECURITY"), TEXT("Hörst du? Er hämmert immer noch gegen die Tür.") } },
		    [this]() { bTalkedSec2 = true; });
	}
	else if (S == TEXT("LOCKER"))
	{
		if (State != EWCStoryState::Arena) { return; }
		if (!(bTalkedSec1 && bTalkedSec2))
		{
			Say({ { TEXT(""), TEXT("Von drinnen kommt lautes Hämmern und Knurren.") },
			      { TEXT(""), TEXT("Erst mal mit der Security sprechen.") } });
			return;
		}
		Say({ { TEXT("DU"), TEXT("Er tobt da drin. Alleine gehe ich da nicht rein.") },
		      { TEXT("FUNK"), TEXT("Hier Miller. Bin gleich da. Nichts alleine machen!") } },
		    [this]()
		    {
			    State = EWCStoryState::WaitMiller;
			    StateTime = 0.f;
			    { const FVector Ld = GLockerDoor; SetGoal(TEXT("Warte auf Miller"), &Ld); }
			    // Miller kommt durch das Hallentor
			    FActorSpawnParameters P;
			    P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			    AWCNpc* M = GetWorld()->SpawnActorDeferred<AWCNpc>(AWCNpc::StaticClass(), FTransform(GArenaGate), this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			    if (M)
			    {
				    M->TalkId = TEXT("MILLER_ARENA");
				    M->WalkRoute({ GHallIn, GHallCorner, GHallBack, GLockerFront }, false);
				    M->FinishSpawning(FTransform(GArenaGate));
				    MillerArena = M;
			    }
		    });
	}
}

void AWCStory::DebugSkipToArena()
{
	if (State == EWCStoryState::Off) { StartChapter(); }
	Lines.Reset();
	SyncLines();
	OnLinesDone = nullptr;
	bBriefed = true;
	State = EWCStoryState::Arena;
	{ const FVector Ld = GLockerDoor; SetGoal(TEXT("Sprich mit der Security an der Umkleide"), &Ld); }
}

void AWCStory::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateScreen(DeltaSeconds);
	if (State == EWCStoryState::Off || !HasAuthority()) { return; }
	StateTime += DeltaSeconds;
	if (State != LoggedState)
	{
		LoggedState = State;
		UE_LOG(LogTemp, Log, TEXT("WC_STORY state=%d goal=%s"), (int32)State, *Objective);
	}
	// Irgendein Spieler (auch im Auto) in der Naehe der Halle zaehlt
	auto AnyPlayerNear = [this](const FVector& Where, float Radius)
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APawn* Pw = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (Pw && FVector::Dist2D(Pw->GetActorLocation(), Where) < Radius) { return true; }
		}
		return false;
	};

	// Umkleide: der Boxer haemmert gegen die Tuer (Tuer wackelt)
	if (State >= EWCStoryState::Drive && State <= EWCStoryState::MillerAtDoor)
	{
		BangTimer -= DeltaSeconds;
		if (BangTimer <= 0.f)
		{
			BangTimer = FMath::FRandRange(1.2f, 2.6f);
			if (AWCDoor* D = FindLockerDoor()) { D->Shake(); }
		}
	}

	switch (State)
	{
	case EWCStoryState::Drive:
	{
		// Zu Fuss zeigt der Pfeil auf den Streifenwagen, im Wagen auf die Kampfhalle (frueher zeigte er beim Fahren zurueck)
		bool bDriving = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (It->Get() && Cast<AWCCar>(It->Get()->GetPawn())) { bDriving = true; }
		}
		if (bDriving) { if (!Marker.Equals(GArenaGate, 1.f)) { UE_LOG(LogTemp, Log, TEXT("WC_STORY Pfeil zeigt jetzt auf die Halle")); } Marker = GArenaGate; }
		else { for (TActorIterator<AWCCar> It(GetWorld()); It; ++It) { if (It->Model == 0) { Marker = It->GetActorLocation(); break; } } }
	}
		if (AnyPlayerNear(GArenaGate, 900.f))
		{
			State = EWCStoryState::Arena;
			{ const FVector Ld = GLockerDoor; SetGoal(TEXT("Sprich mit der Security an der Umkleide"), &Ld); }
		}
		break;
	case EWCStoryState::WaitMiller:
		// Notfall: bleibt Miller irgendwo haengen, steht er nach 25 s einfach an der Tuer
		if (MillerArena.IsValid() && !MillerArena->HasArrived() && StateTime > 40.f)
		{
			MillerArena->SetActorLocation(GLockerFront, false, nullptr, ETeleportType::TeleportPhysics);
			MillerArena->WalkTo(GLockerFront, false);
		}
		if (!MillerArena.IsValid() && StateTime > 2.f)
		{
			UE_LOG(LogTemp, Warning, TEXT("WC_STORY Miller fehlt - Szene geht ohne ihn weiter"));
		}
		if ((MillerArena.IsValid() && MillerArena->HasArrived()) || (!MillerArena.IsValid() && StateTime > 2.f))
		{
			State = EWCStoryState::MillerAtDoor;
			Say({ { TEXT("MILLER"), TEXT("So, da bin ich. Ich übernehme das.") },
			      { TEXT("MILLER"), TEXT("Handschellen sind bereit. Mach die Tür auf, ich gehe zuerst rein.") } },
			    [this]()
			    {
				    if (AWCDoor* D = FindLockerDoor()) { if (!D->IsOpen()) { D->Toggle(); } }
				    Say({ { TEXT("BOXER"), TEXT("Lasst mich los! Ich mach euch alle fertig!") },
				          { TEXT("MILLER"), TEXT("Ganz ruhig, Großer. Hände nach vorne.") },
				          { TEXT("MILLER"), TEXT("Er ist glühend heiß... der gehört in ein Krankenhaus, nicht in eine Zelle.") },
				          { TEXT("MILLER"), TEXT("Ich fahre ihn weg. Bleib du hier und sichere die Halle.") } },
				        [this]()
				        {
					        State = EWCStoryState::BoxerOut;
					        StateTime = 0.f;
					        SetGoal(TEXT("Sichere die Halle"), nullptr);
					        if (MillerArena.IsValid()) { MillerArena->WalkRoute({ GHallBack, GHallCorner, GHallIn, GArenaGate + FVector(0.f, -600.f, 0.f) }, true); }
					        if (AWCNpc* B = FindNpc(TEXT("BOXER"))) { B->WalkRoute({ WCOrte::Map(FVector(4480.f, 3700.f, 110.f)), GLockerFront, GHallBack, GHallCorner, GHallIn, GArenaGate + FVector(80.f, -650.f, 0.f) }, true); }
				        });
			    });
		}
		break;
	case EWCStoryState::BoxerOut:
		if (StateTime > 9.f)
		{
			State = EWCStoryState::Fight; StateTime = 0.f;
			const FVector Ring = WCOrte::Map(FVector(3000.f, 2600.f, 150.f));
			SetGoal(TEXT("Verteidige dich! Überlebe in der Halle"), &Ring);
			Say({ { TEXT(""), TEXT("Etwas schlägt gegen die Wände. Dann gehen die Lichter kurz aus.") },
			      { TEXT("SECURITY"), TEXT("Die da... die sind wie der Boxer! Sie beißen!") } });
			if (AWCKampf* K = AWCKampf::Get(GetWorld(), true)) { K->Start(); }
		}
		break;
	case EWCStoryState::Fight:
	{
		AWCKampf* K = AWCKampf::Get(GetWorld(), false);
		if (K && K->IsWon())
		{
			State = EWCStoryState::Radio;
			Say({ { TEXT("DU"), TEXT("Zentrale... hier liegen sechs, acht Leute. Die haben uns angegriffen wie Tiere.") },
			      { TEXT("FUNK"), TEXT("Miller hier. Der Boxer sitzt im Wagen. Ich bringe ihn direkt ins Krankenhaus.") },
			      { TEXT("FUNK"), TEXT("Hier Chef. Verbinde deine Wunden, dann komm nach. Dein nächster Einsatz ist im Krankenhaus.") } },
			    [this]()
			    {
				    State = EWCStoryState::ComingSoon;
				    StateTime = 0.f;
				    SetGoal(TEXT("Ende von Kapitel 1"), nullptr);
			    });
		}
		break;
	}
	case EWCStoryState::ComingSoon:
		ComingSoonT = StateTime;
		break;
	default:
		break;
	}
}

void AWCStory::UpdateScreen(float DeltaSeconds)
{
	// Leinwand senkt sich von der Hallendecke: COMING SOON (auf jedem Rechner selbst gebaut)
	if (State != EWCStoryState::ComingSoon)
	{
		ScreenTime = 0.f;
		return;
	}
	ScreenTime += DeltaSeconds;
	if (!Screen.IsValid())
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator(0.f, WCOrte::MapYaw(FVector(3000.f, 2600.f, 0.f), 0.f), 0.f), WCOrte::Map(FVector(3000.f, 2600.f, 960.f))), SP);
		if (!A) { return; }
		A->SetReplicates(false);
		A->SetMobility(EComponentMobility::Movable);
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		C->SetRelativeScale3D(FVector(7.f, 0.1f, 3.5f));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid")))
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, A);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.01f, 0.01f, 0.015f));
			C->SetMaterial(0, M);
		}
		UTextRenderComponent* T = NewObject<UTextRenderComponent>(A);
		T->SetupAttachment(C);
		T->RegisterComponent();
		T->SetAbsolute(false, false, true);
		T->SetRelativeLocation(FVector(0.f, -60.f, 0.f));
		T->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		T->SetText(FText::FromString(TEXT("COMING SOON")));
		T->SetWorldSize(90.f);
		T->SetTextRenderColor(FColor(255, 70, 50));
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		Screen = A;
	}
	const float Z = FMath::Lerp(960.f, 470.f, FMath::Clamp(ScreenTime / 5.f, 0.f, 1.f));
	Screen->SetActorLocation(WCOrte::Map(FVector(3000.f, 2600.f, Z)));
	if (UTextRenderComponent* T = Screen->FindComponentByClass<UTextRenderComponent>())
	{
		T->SetVisibility(FMath::Frac(ScreenTime * 3.7f) > 0.12f); // Flackern
	}
}
