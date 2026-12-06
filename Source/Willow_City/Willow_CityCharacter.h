// Copyright Epic Games, Inc. All Rights Reserved.
// Willow City: realistischere Bewegung, Ausdauer, Klettern und Aufheben von USB-Sticks.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Willow_CityCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UAnimMontage;
class AWCUsbStick;
class AWCDoor;
class AWCWeaponPickup;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/** Ein geplanter Klettervorgang: erst hoch, dann nach vorne. */
USTRUCT()
struct FWCClimbPlan
{
	GENERATED_BODY()

	/** Startpunkt (Mitte der Kapsel) */
	UPROPERTY() FVector Start = FVector::ZeroVector;
	/** Punkt nach dem Hochziehen */
	UPROPERTY() FVector Raise = FVector::ZeroVector;
	/** Endpunkt (oben stehend oder hinter dem Hindernis) */
	UPROPERTY() FVector End = FVector::ZeroVector;
	/** Blickrichtung (zum Hindernis hin) */
	UPROPERTY() FVector Facing = FVector::ForwardVector;
	/** true = Drueberklettern (danach faellt man runter), false = Hochziehen und oben stehen */
	UPROPERTY() bool bVault = false;
	UPROPERTY() float RaiseTime = 0.5f;
	UPROPERTY() float ForwardTime = 0.35f;
};

/**
 *  Third-Person-Figur fuer Willow City.
 *  Gehen, Joggen und Sprinten mit Ausdauer, weiches Bremsen und Drehen,
 *  Klettern ueber Hindernisse (auch aus dem Boxring) und Aufheben von USB-Sticks.
 */
UCLASS(config=Game)
class AWillow_CityCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

protected:

	/** Mapping Context der Third-Person-Vorlage (UE 5.5: wird im Blueprint gesetzt) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	UInputMappingContext* DefaultMappingContext;

	/** Maus-Umsehen (UE 5.8 Vorlage: eigener Mapping Context) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	UInputMappingContext* MouseLookMappingContext = nullptr;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

	/** Zur Laufzeit erzeugte Tasten fuer Willow City (Sprint, Gehen, Benutzen) */
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> WalkAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> WillowMapping;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FireAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AimAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ReloadAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PauseAction;

	/** ESC: Pausenmenue auf/zu */
	void PausePressed();

	/** Makarov aus wenigen Bausteinen (Retro-Look), sitzt in der rechten Hand */
	UPROPERTY(VisibleAnywhere, Category="Willow|Waffe") TObjectPtr<USceneComponent> WeaponRoot;
	UPROPERTY(VisibleAnywhere, Category="Willow|Waffe") TObjectPtr<UPointLightComponent> MuzzleFlash;
	UPROPERTY(VisibleAnywhere, Category="Willow|Waffe") TObjectPtr<UStaticMeshComponent> MuzzleFlashMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> WeaponParts;

public:

	// ---------- Bewegung ----------

	/** Langsames Gehen (Alt / Strg), cm/s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Bewegung")
	float WalkSpeed = 165.f;

	/** Normales Joggen, cm/s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Bewegung")
	float JogSpeed = 360.f;

	/** Sprinten (Shift), cm/s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Bewegung")
	float SprintSpeed = 610.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Bewegung")
	float MaxStamina = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Bewegung")
	float StaminaDrainPerSecond = 13.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Bewegung")
	float StaminaRegenPerSecond = 8.f;

	/** Ab dieser Fallgeschwindigkeit (cm/s) wird man nach der Landung kurz langsamer */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Bewegung")
	float HardLandingSpeed = 950.f;

	// ---------- Klettern ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Klettern")
	float MinClimbHeight = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Klettern")
	float MaxClimbHeight = 225.f;

	/** Wie weit vor der Figur ein Hindernis sein darf */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Klettern")
	float ClimbReach = 75.f;

	/** Maximale Dicke eines Hindernisses zum Drueberklettern (z. B. Ringseile, Zaun, Mauer) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Klettern")
	float MaxVaultDepth = 70.f;

	/** Optional: Animation fuers Hochziehen (z. B. aus dem Game Animation Sample oder Fab) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Klettern")
	TObjectPtr<UAnimMontage> MantleMontage;

	/** Optional: Animation fuers Drueberklettern */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Klettern")
	TObjectPtr<UAnimMontage> VaultMontage;

	// ---------- Benutzen ----------

	/** Wie nah man an einem USB-Stick sein muss */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Benutzen")
	float InteractDistance = 190.f;

	/** Wie lange E gehalten werden muss */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Benutzen")
	float InteractHoldTime = 0.9f;

	// ---------- Waffe (Makarov) ----------

	/** Patronen pro Magazin */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Waffe")
	int32 MagSize = 8;

	/** Ersatzmunition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Waffe")
	int32 ReserveAmmo = 32;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Waffe")
	float Damage = 34.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Waffe")
	float FireInterval = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Waffe")
	float ReloadTime = 1.6f;

	/** Lage der Pistole an der rechten Hand (zum Feintuning im Blueprint) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Waffe")
	FVector WeaponOffset = FVector(-7.f, 1.5f, 3.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Waffe")
	FRotator WeaponRotation = FRotator(0.f, 180.f, 90.f);

	/** Kamera: Abstand und Versatz (ueber der rechten Schulter) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Kamera")
	float CameraDistance = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Kamera")
	FVector CameraOffset = FVector(0.f, 55.f, 70.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Kamera")
	float AimDistance = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Kamera")
	FVector AimOffset = FVector(0.f, 65.f, 62.f);

public:

	/** Constructor */
	AWillow_CityCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void LandedThrown();
	virtual void NotifyControllerChanged() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---------- fuer die Anzeige (HUD) ----------
	float GetStaminaRatio() const { return MaxStamina > 0.f ? Stamina / MaxStamina : 0.f; }
	bool IsClimbing() const { return bClimbing; }
	bool CanClimbNow() const { return bClimbHint; }
	AWCUsbStick* GetFocusedStick() const { return FocusedStick.Get(); }
	AWCDoor* GetFocusedDoor() const { return FocusedDoor.Get(); }
	bool CanInteract() const { return FocusedStick.IsValid() || FocusedDoor.IsValid() || FocusedPickup.IsValid(); }
	AWCWeaponPickup* GetFocusedPickup() const { return FocusedPickup.Get(); }
	/** Ausgeworfene Huelsen (nur Anzeige, auf jedem Rechner fuer sich) */
	struct FCase { UStaticMeshComponent* C = nullptr; FVector P = FVector::ZeroVector, V = FVector::ZeroVector; FRotator Spin = FRotator::ZeroRotator; float T = 0.f, Floor = 0.f; };
	TArray<FCase> Cases; int32 CaseNext = 0;
	void EjectCase();
	void TickCases(float Dt);

	FName GetFocusedTalk() const { return FocusedTalk; }
	class AWCCar* GetFocusedCar() const { return FocusedCar.Get(); }
	UFUNCTION(Server, Reliable) void ServerEnterCar(class AWCCar* Car);
	/** Koop: Story-Befehl eines Mitspielers an den Server (0 Start, 1 weiter, 2 ansprechen) */
	UFUNCTION(Server, Reliable) void ServerStory(uint8 Cmd, FName Id);
	float GetInteractProgress() const { return InteractHoldTime > 0.f ? InteractHold / InteractHoldTime : 0.f; }
	bool IsSprinting() const { return bSprinting; }
	bool IsWalking() const { return bWalking; }
	bool IsAiming() const { return bAiming; }
	bool IsReloading() const { return ReloadTimer > 0.f; }
	int32 GetAmmo() const { return WAmmo[FMath::Max(CurrentWeapon, 0)]; }
	int32 GetReserveAmmo() const { return WReserve[FMath::Max(CurrentWeapon, 0)]; }
	int32 GetMagSize() const { return WMag[FMath::Max(CurrentWeapon, 0)]; }
	int32 GetCurrentWeapon() const { return CurrentWeapon; }
	/** 0..1 waehrend des Nachladens */
	float GetReloadProgress() const { return ReloadTimer > 0.f ? 1.f - ReloadTimer / FMath::Max(ReloadTotal, 0.01f) : 0.f; }
	/** Nur fuer Tests: Zustand fuers Log (Rolle, Waffe, sichtbare Koerper) */
	FString DebugNetState() const;
	/** Nur fuer Tests: Abstand Handgelenk <-> Soll-Griffpunkt in cm (rechts, links) */
	FVector2D GetHoldError() const { return FVector2D(HoldErrR, HoldErrL); }
	int32 GetAmmoInSlot(int32 S) const { return WAmmo[S]; }
	int32 GetReserveInSlot(int32 S) const { return WReserve[S]; }
	FString GetWeaponName() const;
	bool HasM4() const { return Equipped[2] >= 0; }

	// ---------- Leben / Zombie-Modus ----------
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;
	bool IsPlayerDead() const { return bPlayerDead; }
	float GetHealth() const { return Health; }
	float GetDamageFlash() const { return DamageFlash; }
	// ---------- Verletzungen (Kaempfe) ----------
	/** 0 keine, 1 leicht, 2 stark, 3 schwer */
	int32 GetBleed() const { return Bleed; }
	void AddBleed(int32 N);
	/** Gegner 3 packt und schmeisst (Server) */
	void Grab(class AActor* By, float Time);
	void Release();
	void Throw(const FVector& V);
	void Knock(const FVector& V);
	bool IsThrown() const { return bThrown || ThrownT > 0.f || GrabbedBy.IsValid(); }
	bool IsGrabbed() const { return bGrabbed; }
	/** Nahkampf (V, Faust-Knopf) und Verband anlegen (H halten, Knopf) */
	void MeleePressed();
	void SetBandaging(bool bOn) { bBandaging = bOn; if (!bOn) { BandageT = 0.f; } }
	float GetBandage() const { return BandageT / 2.2f; }
	int32 CountItem(FName Id) const { for (const FInvEntry& E : Inventory) { if (E.Id == Id) { return E.Count; } } return 0; }
	UFUNCTION(Server, Reliable) void ServerMelee();
	UFUNCTION(Server, Reliable) void ServerBandage();
	UFUNCTION(Server, Reliable) void ServerRevive();
	/** Koop: der eigene Rechner des Spielers fuehrt Wurf und Versetzen sofort selbst aus (sonst hinkt er hinterher) */
	UFUNCTION(Client, Reliable) void ClientThrow(FVector From, FVector V);
	UFUNCTION(Client, Reliable) void ClientPut(FVector At);
	void PutAt(const FVector& At);
	UFUNCTION(NetMulticast, Unreliable) void MultiAnimC(uint8 What);
	virtual void Landed(const FHitResult& Hit) override;
	UFUNCTION(Server, Reliable) void ServerStartZombies();
	UFUNCTION(Server, Reliable) void ServerRestartZombies();

	/** Waffe waehlen: 0 = Schrotflinte, 1 = Makarov, 2 = M4 (wenn gefunden) */
	void SelectWeapon(int32 Slot);
	void NextWeapon();
	/** M4 aufnehmen (Kofferraum / Arsenal). Hat man sie schon, wird nur Munition aufgefuellt. */
	void GiveM4() { PickupItem(TEXT("M4")); }

	// ---------- Inventar ----------
	struct FInvEntry { FName Id; int32 Ammo = 0; int32 Reserve = 0; int32 Count = 1; };
	/** Gegenstand aufnehmen (Waffe: neu ins Inventar und ausruesten, sonst Munition auffuellen) */
	void PickupItem(FName Id);
	/** Inventar-Eintrag ausruesten (Waffe) */
	void EquipEntry(int32 Index);
	const TArray<FInvEntry>& GetInventory() const { return Inventory; }
	int32 GetEquippedIndex(int32 Slot) const { return Equipped[Slot]; }
	FName GetEquippedId(int32 Slot) const { return Inventory.IsValidIndex(Equipped[Slot]) ? Inventory[Equipped[Slot]].Id : NAME_None; }
	void FireReleased();
	float GetHitMarker() const { return HitMarkerTimer; }

	// ---------- fuer Touch-Knoepfe (iPhone) ----------
	void FirePressed();
	void AimPressed();
	void AimReleased();
	void ReloadPressed();
	void InteractPressed();
	void InteractReleased();
	void SetSprint(bool bOn) { bOn ? SprintPressed() : SprintReleased(); }
	/** Naechste Tuer im Umkreis benutzen (fuer Test-Rundgang) */
	void UseNearestDoor(const FVector& Near = FVector::ZeroVector);
	bool WantsSprint() const { return bWantsSprint; }

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

	void SprintPressed();
	void SprintReleased();
	void WalkToggle();

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Springen - oder Klettern, wenn ein Hindernis davor ist */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	/** Versucht zu klettern. true, wenn es geklappt hat. */
	UFUNCTION(BlueprintCallable, Category="Willow|Klettern")
	bool TryClimb();

protected:

	// ---------- Klettern ----------
	bool FindClimbPlan(FWCClimbPlan& OutPlan) const;
	void StartClimb(const FWCClimbPlan& Plan);
	void TickClimb(float DeltaSeconds);
	void FinishClimb();

	UFUNCTION(Server, Reliable)
	void ServerClimb(const FWCClimbPlan& Plan);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastClimbAnim(bool bVault);

	void PlayClimbMontage(bool bVault);

	// ---------- Sprint / Gehen ----------
	UFUNCTION(Server, Reliable)
	void ServerSetSprint(bool bNewSprint);

	UFUNCTION(Server, Reliable)
	void ServerSetWalk(bool bNewWalk);

	void UpdateMovementSpeed(float DeltaSeconds);

	// ---------- Benutzen ----------
	void UpdateFocus();

	UFUNCTION(Server, Reliable)
	void ServerCollect(AWCUsbStick* Stick);

	void ApplyRealisticSettings();

	// ---------- Waffe ----------
	void BuildWeapon();
	void AttachWeapon();
	void TickWeapon(float DeltaSeconds);

	UFUNCTION(Server, Reliable)
	void ServerFire(const FVector& Start, const FVector& Dir, int32 Pellets, float SpreadDeg, float Dmg);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFireFX(const FVector& Impact, bool bHit);

	UFUNCTION(Server, Reliable)
	void ServerSetAim(bool bNewAim);

	void PlayFireFX(const FVector& Impact, bool bHit);

	UPROPERTY(Replicated) bool bAiming = false;
	/** Koop: Waffen in den 3 Plaetzen und gewaehlte Waffe, damit Mitspieler die richtige Waffe sehen */
	UPROPERTY(ReplicatedUsing=OnRep_WeaponState) TArray<FName> RepSlots;
	UPROPERTY(ReplicatedUsing=OnRep_WeaponState) int32 RepWeapon = 0;
	UFUNCTION() void OnRep_WeaponState();
	UFUNCTION(Server, Reliable) void ServerSetWeaponState(const TArray<FName>& Slots, int32 Weapon);
	void ApplyRemoteWeaponState();
	void SyncWeaponState();
	UPROPERTY(ReplicatedUsing=OnRep_Health) float Health = 100.f;
	UPROPERTY(Replicated) bool bPlayerDead = false;
	UFUNCTION() void OnRep_Health();
	float LastHealth = 100.f;
	float DamageFlash = 0.f;
	UPROPERTY(Replicated) int32 Bleed = 0;
	UPROPERTY(Replicated) bool bGrabbed = false;
	UPROPERTY(Replicated) bool bThrown = false;
	UPROPERTY(Replicated) FVector_NetQuantize HoldLoc;
	float AirBrake = -1.f, AirFric = 0.f;
	bool bSepBrake = true;
	float BleedT = 0.f, BleedDrop = 0.f, BleedHeal = 0.f, ThrownT = 0.f, MeleeCool = 0.f, BandageT = 0.f;
	bool bBandaging = false;
	TWeakObjectPtr<AActor> GrabbedBy, LastGrab;
	UPROPERTY(Transient) TObjectPtr<class UInstancedStaticMeshComponent> Drops;
	int32 DropNext = 0;
	void TickInjuries(float Dt);
	/** Bewegungen per Code: gepackt, Flug, Aufprall und Abrollen, Treffer, Biss, Zucken */
	void ApplyFx(float Dt);
	bool FxActive() const { return bGrabbed || bThrown || FxT >= 0.f || JerkT >= 0.f || GrabOut > 0.f; }
	/** nach dem Loslassen blendet die Greif-Haltung weich aus (Sekunden) */
	float GrabOut = 0.f;
	uint8 FxKind = 0; float FxT = -1.f, FlyT = 0.f, GrabT = 0.f, JerkT = -1.f, JerkWait = 3.f, JerkS = 1.f; FVector FxDir = FVector::ForwardVector;
	void DropBlood();
	void TickFeel(float DeltaSeconds);
	FRotator MeshBaseRot = FRotator(0.f, -90.f, 0.f);
	FVector MeshBaseLoc = FVector(0.f, 0.f, -96.f);
	float Lean = 0.f;
	float LastYaw = 0.f;
	float BobPhase = 0.f;
	float LandDip = 0.f;
	float Recoil = 0.f;

	// Tuer oeffnen: hindrehen, kleiner Schritt, Druecken (~0,8 s), mit Bewegung abbrechbar
	TWeakObjectPtr<AWCDoor> DoorUseTarget;
	float DoorUseTime = -1.f;
	bool bDoorToggled = false;
	void TickDoorUse(float DeltaSeconds);
	void ApplyOutfit();
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> OutfitMats;
	float OutfitCheck = 0.f;
	int32 AmmoInMag = 8; // (alt, ungenutzt)
	// Waffen: 0 Schrotflinte, 1 Makarov, 2 M4
	int32 CurrentWeapon = 0;
	bool bHasM4 = false;
	int32 WAmmo[3] = { 6, 8, 30 };
	int32 WReserve[3] = { 24, 32, 90 };
	int32 WMag[3] = { 6, 8, 30 };
	float WDamage[3] = { 12.f, 34.f, 22.f };
	float WInterval[3] = { 0.95f, 0.22f, 0.095f };
	bool WAuto[3] = { false, false, true };
	TArray<FInvEntry> Inventory;
	int32 Equipped[3] = { -1, -1, -1 };
	void SaveSlotAmmo(int32 Slot);
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> RifleMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PistolMesh;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InventoryAction;
	void InventoryPressed();
	bool bFireHeld = false;
	float PumpTimer = 0.f;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> LongGunRoot;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShotgunMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShotgunPump;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> M4Parts;
	void BuildLongGuns();
	/** Zweihand-Anschlag fuer Langwaffen: sichtbare Kopie der Figur, Arme per Two-Bone-IK an Griff und Vorderschaft */
	void TickLongGunPose(float DeltaSeconds);
	bool IsLongGun() const { return CurrentWeapon != 1; }
	UPROPERTY(Transient) TObjectPtr<class UPoseableMeshComponent> PoseBody;
	float AimBlend = 0.f;
	float RifleFore = 30.f;
	void UpdateWeaponVisibility();
	UPROPERTY(Transient) TObjectPtr<UInputAction> Slot1Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Slot2Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Slot3Action;
	void SelectSlot1() { SelectWeapon(0); }
	void SelectSlot2() { SelectWeapon(1); }
	void SelectSlot3() { SelectWeapon(2); }
	float FireCooldown = 0.f;
	float ReloadTimer = 0.f;
	float ReloadTotal = 1.f;
	float HoldErrR = 0.f, HoldErrL = 0.f;
	float ArmReach = 55.f;
	/** Handdrehung relativ zur Waffe (Manny-Knochen), per Konsole einstellbar fuer Tests */
	FRotator HandRotR = FRotator(0.f, 0.f, -90.f);
	FRotator HandRotL = FRotator(0.f, 0.f, 90.f);
	float FlashTimer = 0.f;
	float HitMarkerTimer = 0.f;

	UPROPERTY(Replicated) bool bWantsSprint = false;
	UPROPERTY(Replicated) bool bWalking = false;

	bool bSprinting = false;
	float Stamina = 100.f;
	bool bExhausted = false;
	float LandingSlowTimer = 0.f;

	bool bClimbing = false;
	bool bClimbHint = false;
	float ClimbHintTimer = 0.f;
	FWCClimbPlan ActivePlan;
	float ClimbTime = 0.f;
	FVector LastClimbPos = FVector::ZeroVector;

	TWeakObjectPtr<AWCUsbStick> FocusedStick;
	TWeakObjectPtr<AWCDoor> FocusedDoor;
	TWeakObjectPtr<AWCWeaponPickup> FocusedPickup;
	FName FocusedTalk;
	TWeakObjectPtr<class AWCCar> FocusedCar;
	void UpdateTalkFocus();

	UFUNCTION(Server, Reliable)
	void ServerToggleDoor(AWCDoor* Door);
	bool bInteractHeld = false;
	float InteractHold = 0.f;

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};
