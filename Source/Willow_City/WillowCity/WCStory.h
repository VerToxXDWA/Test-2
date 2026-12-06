// Willow City: Story Kapitel 1 ("Der erste Einsatz"). Zustandsmaschine mit Dialogen (Sprecher + Text),
// Zielen (Ziel-Text + Markierung) und kleinen Szenen (Miller kommt, Tuer auf, Boxer wird abgefuehrt, COMING SOON).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WCStory.generated.h"

class AWCNpc;
class AWCDoor;

UENUM()
enum class EWCStoryState : uint8 { Off, Station, Drive, Arena, WaitMiller, MillerAtDoor, BoxerOut, Radio, ComingSoon, Done, Fight };

UCLASS()
class WILLOW_CITY_API AWCStory : public AActor
{
	GENERATED_BODY()

public:
	AWCStory();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Befehl von einem Spieler (auch Mitspieler am Client): 0 = Kapitel starten, 1 = weiter, 2 = ansprechen */
	static void Command(UWorld* World, APawn* From, uint8 Cmd, FName Id = NAME_None);

	static AWCStory* Get(UWorld* World);

	void StartChapter();
	/** Spieler spricht eine Figur an (Id aus WCNpc::TalkId) oder die Umkleidetuer ("LOCKER") */
	void Talk(FName Id);
	/** Naechste Dialogzeile (E / Klick / Tippen) */
	void Advance();
	/** Nur fuer Tests: direkt zur Arena-Szene springen */
	void DebugSkipToArena();

	bool IsActive() const { return State != EWCStoryState::Off; }
	EWCStoryState GetState() const { return State; }
	bool HasDialogue() const { return RepSpeakers.Num() > 0; }
	FString GetSpeaker() const { return RepSpeakers.Num() ? RepSpeakers[0] : FString(); }
	FString GetText() const { return RepTexts.Num() ? RepTexts[0] : FString(); }
	FString GetObjective() const { return Objective; }
	bool GetMarker(FVector& Out) const { Out = Marker; return bMarker; }
	float GetComingSoon() const { return ComingSoonT; }

protected:
	void Say(std::initializer_list<TPair<FString, FString>> L, TFunction<void()> Then = nullptr);
	AWCNpc* FindNpc(FName Id) const;
	AWCDoor* FindLockerDoor() const;
	void SetGoal(const FString& Text, const FVector* Where);

	void SyncLines();
	void UpdateScreen(float DeltaSeconds);

	UPROPERTY(Replicated) EWCStoryState State = EWCStoryState::Off;
	UPROPERTY(Replicated) TArray<FString> RepSpeakers;
	UPROPERTY(Replicated) TArray<FString> RepTexts;
	float ScreenTime = 0.f;
	TArray<TPair<FString, FString>> Lines;
	TFunction<void()> OnLinesDone;
	UPROPERTY(Replicated) FString Objective;
	UPROPERTY(Replicated) FVector Marker = FVector::ZeroVector;
	UPROPERTY(Replicated) bool bMarker = false;
	bool bBriefed = false, bTalkedSec1 = false, bTalkedSec2 = false;
	float StateTime = 0.f;
	float BangTimer = 0.f;
	float ComingSoonT = 0.f;
	TWeakObjectPtr<AWCNpc> MillerArena;
	TWeakObjectPtr<AActor> Screen;
	EWCStoryState LoggedState = EWCStoryState::Off;
};
