// Willow City: baut die Spielwelt aus Bausteinen - Strasse vor dem W.C.P.D., Arena-Halle mit Boxring,
// Abendhimmel, Nebel, Strassenlicht - und versteckt die USB-Sticks zufaellig.
// Im Editor sieht man die Welt sofort, wenn der Actor in der Map liegt.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include <initializer_list>
#include "WCWorld.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/** Standort eines Gebaeudes; At() rechnet Blender-Meter in Unreal-Koordinaten um */
struct FWCHouse
{
	FVector O; bool bTurned; float S;
	FVector At(float X, float Y, float Z) const { return O + (bTurned ? FVector(-X, Y, Z) : FVector(X, -Y, Z)) * 100.f * S; }
};
/** Tuerblatt: Name, Scharnier (Blender-Meter), Breite, Hoehe, Blender-Richtung des geschlossenen Blatts, Oeffnungswinkel in Unreal */
struct FWCLeaf { const TCHAR* N; float X, Y, Z, W, H, Deg, Ang; };

/** Eine Lampe im Licht-Budget */
USTRUCT()
struct FWCBudgetLight
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<class ULocalLightComponent> L;
	float Base = 0.f, Radius = 0.f, F = 1.f;
	FVector Pos = FVector::ZeroVector;
	int32 House = -1;
	bool bWant = true, bOn = true;
	/** 0 immer, 1 Strasse (nur nachts), 2 Zimmer der neuen Haeuser; Stagger: wann sie in der Daemmerung angeht */
	int32 Kind = 0;
	float Stagger = 0.5f;
};

UCLASS()
class WILLOW_CITY_API AWCWorld : public AActor
{
	GENERATED_BODY()

public:
	/** Test: Drehwinkel des Autohaus-Tellers i (Grad), -1 wenn keiner */
	float TellerYaw(int32 i) const { return Drehteller.IsValidIndex(i) && Drehteller[i] ? Drehteller[i]->GetRelativeRotation().Yaw : -1.f; }
	AWCWorld();
	/** nur fuer die Messung: Licht-Budget aus */
	bool bBudgetOff = false;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Wo die Spieler starten (Gehweg vor der Wache) */
	FTransform GetSpawnTransform() const;
	/** Enes' Stadt: Blender-Meter aus willow_city_complete.blend -> Unreal (die Kampfhalle liegt weit oestlich bei 0,0) */
	static FVector City(float X, float Y, float Z = 0.f) { return FVector(-60000.f + X * 100.f, -Y * 100.f, Z * 100.f); }
	/** 0 = Cafe, 1 = W.C.P.D., 2 = Markt */
	static const FWCHouse& House(int32 Which);

	/** Wie viele USB-Sticks pro Runde versteckt werden (aus bis zu 23 moeglichen Verstecken) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow")
	int32 NumSticks = 10;

	/** Sonnenhoehe in Grad (klein = Abenddaemmerung) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	float SunElevation = 38.f;

	/** Sonnenrichtung in Grad */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	float SunAzimuth = 200.f;

	/** Dichte des Bodennebels */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	float FogDensity = 0.045f;

	/**
	 * Sparmodus fuer schwache Rechner und das iPhone: Bauteile in Zellen mit Ausblend-Distanz,
	 * kaum Schatten, Lichter nur in der Naehe, kein volumetrischer Nebel.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	bool bPerformanceMode = true;

	/** Sterne am Nachthimmel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	int32 NumStars = 450;

	/** Volumetrische Wolken (schoen, aber teuer auf schwachen Grafikkarten) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	bool bVolumetricClouds = false;

	/** Volumetrischer Nebel (Lichtkegel der Laternen) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	bool bVolumetricFog = false;

	/**
	 * Eigene Materialien, z. B. Megascans von Fab. Schluessel: Asphalt, Concrete, Paving, Brick, Plaster,
	 * Wood, Canvas, Metal (und alle anderen Namen aus WCWorld.cpp).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	bool bUseFabSurfaces = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Willow|Look")
	TMap<FName, TObjectPtr<UMaterialInterface>> MaterialOverrides;

protected:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<class UTextureCube> SkyCube;

	/** Willow Motors: drehende Teller mit Autos (Winkel aus der Serverzeit, im Koop gleich) */
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Drehteller;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> BulbMids;
	/** Zerstoerung der Stadt (Stufe 0-3, mit der Story): Brand, Rauch, Schutt, Wracks aus land.txt (Z/ZL-Zeilen) */
	UPROPERTY(Transient) TArray<TObjectPtr<UPrimitiveComponent>> ZParts;
	TArray<int32> ZLevels;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> ZLights;
	TArray<int32> ZLightLv; TMap<FString, int32> ZIndex; int32 ZShown = -1; float ZClock = 0.f;
	void AddZerst(const TArray<FString>& A);
	void SetZerstoerung(int32 Level);
	void TickZerst(float Dt);
public:
	int32 GetZerstoerung() const { return FMath::Max(0, ZShown); }
protected:
	void BuildAutohaus();
	void TickAutohaus();
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> PoliceRed;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> PoliceBlue;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PoliceRedMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PoliceBlueMesh;

	// ----- Bau-Helfer -----
	template<class T> T* NewPart(const FName& Tag = NAME_None);
	UMaterialInterface* Mat(FName Key);
	UInstancedStaticMeshComponent* Ism(UStaticMesh* Mesh, FName MatKey, bool bCollide, const FVector& Pos = FVector::ZeroVector, bool bTiny = false);
	void Box(const FVector& Center, const FVector& Size, FName MatKey, float Yaw = 0.f, bool bCollide = true);
	void BoxR(const FVector& Center, const FVector& Size, FName MatKey, const FRotator& Rot, bool bCollide = true);
	void Window(float X, float Bottom, float Front, float Dir, FName GlassMat, FName FrameMat, bool bSillCollides = false);
	void BuildBuilding(float X0, float X1, float Front, float Dir, float H, FName WallMat, int32 Seed, bool bShop, float Depth = 1400.f, bool bSimple = false);
	void BuildFireEscape(float FX, float Front, float Dir, float H);
	void BuildBackSide(float X0, float X1, float Back, float Dir, float H, FRandomStream& R);
	void BuildRow(float X0, float X1, float Front, float Dir, float Depth, int32 Seed, const TArray<FVector2D>& Reserved);
	void BuildAlley(float X0, float X1, float Y, int32 Seed, bool bNear);
	void BuildGap(float X0, float X1, float Front, float Dir, float Depth, FRandomStream& R, bool bNear);
	void BuildVan(const FVector& Pos, float Yaw);
	/** Echtes Polizeiauto-Modell (Fab, Crown Victoria). false, wenn es fehlt -> Klotz-Version */
	bool BuildPoliceModel(const FVector& Pos, float Yaw, bool bActive);
	/** Kleine Blinklampen (rot/blau) fuer ein Einsatzfahrzeug */
	void AddPoliceFlashers(const FVector& RedPos, const FVector& BluePos, float Yaw);
	void BuildLamp(const FVector& Base, bool bAlongY, float ArmDir, bool bLight, bool bShadow);
	void AddHide(const FVector& Pos, float Yaw);
	/** Merkt eine benutzbare Tuer vor (wird beim Spielstart als AWCDoor erzeugt). Hinge = Scharnier am Boden. */
	void AddDoor(const FVector& Hinge, float Yaw, const FVector& Size, int32 Style, float OpenAngle, bool bFrame = true, bool bLid = false);
	/** M4 zum Aufheben (Kofferraum, Arsenal) */
	void AddPickupM4(const FVector& Pos, const FRotator& Rot) { AddPickup(TEXT("M4"), Pos, Rot); }
	void AddPickup(FName Id, const FVector& Pos, const FRotator& Rot);
	void SpawnPickups();
	/** Enes' Gebaeude aus /Game/WillowCity/<Name> aufstellen: Teile + bewegliche Tuerblaetter */
	int32 BuildHouse(const FWCHouse& H, const TCHAR* Name, std::initializer_list<const TCHAR*> Parts, std::initializer_list<FWCLeaf> Leaves);
	void BuildCafe();
	void BuildMarkt();
	/** Enes' ganze Stadt: Strassen, Haeuser, Park, Laternen, geparkte Autos; dazu die Strasse zur Kampfhalle am Stadtrand */
	void BuildNewCity();
	/** grosse Map: Gelaende, Landstrassen, Orte, Bepflanzung (WCLand.cpp) */
	void BuildLand();
	/** Stadtrand: Enes' Wohnhaeuser dicht an den Ausfahrten, Gassen, Gehwege, Laternen (WCStadt.cpp) */
	void BuildStadtRand();
	/** Himmelskuppel und Mond fuer den Tag-Nacht-Zyklus (WCDay.cpp) */
	void BuildSky();
	void BeginDay();
	void TickDay(float Dt);
	void ApplyDay(float H);
	void SpawnCars();
	/** gemeinsames Material mit Lichtschalter (Tag-Nacht) */
	class UMaterialInstanceDynamic* GlowMid(UMaterialInterface* Mi);
	UPROPERTY(Transient) TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<class UMaterialInstanceDynamic>> GlowMids;
	void ParkCar(const TCHAR* Name, const FVector& Pos, float Yaw);
	void BuildWcpd();
	/** Statisches Modell aus /Game/WillowCity/... aufstellen (Boden-Mitte auf Pos). Gibt nullptr zurueck, wenn es fehlt. */
	UStaticMeshComponent* PlaceMesh(const TCHAR* Path, const FVector& Pos, float Yaw, float Scale = 1.f);
	/** Unsichtbare Kollisionskiste */
	void ColBox(const FVector& Center, const FVector& Extent, float Yaw);
	/** Figur (Beamte/Personal) vormerken, wird beim Spielstart erzeugt. Patrol = zweiter Punkt (oder Null). */
	void AddNpc(const FVector& Pos, float Yaw, const FVector& Patrol, bool bSit = false, FName TalkId = NAME_None);
	void SpawnNpcs();
	/** Zarge fuer eine Doppeltuer (Oeffnung Mitte, Breite, Hoehe) */
	void AddDoubleFrame(const FVector& Center, float Yaw, float W, float H, FName FrameMat);
	void SpawnDoors();
	bool IsNear(float X, float Y) const { return (FMath::Abs(X) < NearRadius || FMath::Abs(X - City(0.f, 0.f).X) < NearRadius) && FMath::Abs(Y) < NearRadius; }
	void BuildStreetDetails();
	UMaterialInterface* FabSurface(const FString& Base, const FLinearColor& Tint);
	void Cyl(const FVector& Center, float Diameter, float Length, FName MatKey, const FRotator& Rot = FRotator::ZeroRotator, bool bCollide = true);
	void Text(const FString& Str, const FVector& Pos, float Yaw, float Size, const FColor& Color);
	UPointLightComponent* Point(const FVector& Pos, float Candela, float Radius, float Kelvin, bool bShadows);
	void Spot(const FVector& Pos, const FRotator& Rot, float Candela, float Radius, float Kelvin, float Outer, bool bShadows);

	void BuildEnvironment();
	void BuildStreet();
	void BuildCityBlocks();
	void BuildArena();
	void BuildProps();
	void BuildCar(const FVector& Pos, float Yaw, FName BodyMat, bool bPolice);
	void BuildWindows(float X0, float X1, float FacadeY, float Dir, float Height, int32 Seed, bool bShopFloor);

	/** Alle moeglichen Verstecke (Position + Drehung) */
public:
	static void GetHideSpots(TArray<FTransform>& Out);
protected:

	void SpawnSticks();

	/** Innerhalb dieses Abstands zur Mitte wird detailliert gebaut, gibt es Lichter und Verstecke */
	float NearRadius = 17000.f;

	UPROPERTY(Transient) TMap<FName, TObjectPtr<UMaterialInterface>> MatCache;
	TMap<FString, UInstancedStaticMeshComponent*> IsmCache;
	float PoliceClock = 0.f;

	/** Licht-Budget: so viele Lampen duerfen gleichzeitig brennen */
	UPROPERTY(EditAnywhere, Category="Willow|Look") int32 LightBudget = 12;
	UPROPERTY(EditAnywhere, Category="Willow|Look") int32 LightBudgetMobile = 5;
	UPROPERTY(Transient) TArray<FWCBudgetLight> Budget;
	/** Passanten auf den Gehwegen */
	UPROPERTY(EditAnywhere, Category="Willow") int32 NumPedestrians = 16;
	UPROPERTY(EditAnywhere, Category="Willow") int32 NumPedestriansMobile = 8;
	TMap<TWeakObjectPtr<class AWCDoor>, float> NpcDoors;
	float DoorClock = 0.f;
	void TickNpcDoors(float Dt);
	float LightClock = 0.f;
	/** Tag-Nacht: Uhrzeit hier (0..24), Anteil der eingeschalteten Laternen */
	float ShownHour = -1.f, LampF = 1.f, DayClock = 0.f;
	UPROPERTY(Transient) TObjectPtr<class UDirectionalLightComponent> SunC;
	UPROPERTY(Transient) TObjectPtr<class UDirectionalLightComponent> FillC;
	UPROPERTY(Transient) TObjectPtr<class UExponentialHeightFogComponent> FogC;
	UPROPERTY(Transient) TObjectPtr<class UPostProcessComponent> PPC;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> MoonC;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StarsC;
	UPROPERTY(Transient) TObjectPtr<class USkyLightComponent> SkyC;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CamM;
	float CamS = -1.f, CamH = -1.f;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> SkyM;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> LampM;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CarM;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> PaneM;
	int32 CurHouse = -1;
	int32 MaxLights() const;
public:
	float GetHour() const { return ShownHour; }
protected:
	void TickLights(float Dt);
};
