#include "WCUsbStick.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "WCGameState.h"

AWCUsbStick::AWCUsbStick()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(2.f);

	// Unsichtbare Greif-Kugel (6 cm), nur fuer den Blick-Strahl
	Grab = CreateDefaultSubobject<USphereComponent>(TEXT("Grab"));
	Grab->InitSphereRadius(5.f);
	Grab->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Grab->SetCollisionResponseToAllChannels(ECR_Ignore);
	Grab->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RootComponent = Grab;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// Gehaeuse 5,6 x 1,9 x 0,9 cm
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Grab);
	Body->SetStaticMesh(Cube.Object);
	Body->SetRelativeScale3D(FVector(0.056f, 0.019f, 0.009f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(true);

	// Metall-Stecker 1,2 x 1,2 x 0,45 cm
	Plug = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plug"));
	Plug->SetupAttachment(Grab);
	Plug->SetStaticMesh(Cube.Object);
	Plug->SetRelativeLocation(FVector(3.4f, 0.f, 0.f));
	Plug->SetRelativeScale3D(FVector(0.012f, 0.012f, 0.0045f));
	Plug->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Winzige LED: blinkt nur ganz kurz alle paar Sekunden
	Led = CreateDefaultSubobject<UPointLightComponent>(TEXT("Led"));
	Led->SetupAttachment(Grab);
	Led->SetRelativeLocation(FVector(-2.2f, 0.f, 0.6f));
	Led->SetIntensityUnits(ELightUnits::Candelas);
	Led->SetIntensity(0.f);
	Led->SetAttenuationRadius(45.f);
	Led->SetSourceRadius(0.2f);
	Led->SetCastShadows(false);
	Led->SetLightColor(FLinearColor(0.2f, 0.55f, 1.f));
}

void AWCUsbStick::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWCUsbStick, FileText);
	DOREPLIFETIME(AWCUsbStick, ColorIndex);
}

void AWCUsbStick::BeginPlay()
{
	Super::BeginPlay();
	BlinkClock = FMath::FRandRange(0.f, BlinkInterval);

	// Gehaeusefarben: schwarz, dunkelgrau, dunkelblau, rot - eher unauffaellig
	static const FLinearColor Colors[] = {
		FLinearColor(0.02f, 0.02f, 0.02f), FLinearColor(0.08f, 0.08f, 0.09f),
		FLinearColor(0.02f, 0.04f, 0.12f), FLinearColor(0.25f, 0.02f, 0.02f) };
	UMaterialInterface* Solid = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WillowCity/Materials/M_WC_Solid.M_WC_Solid"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Solid)
	{
		UMaterialInstanceDynamic* BodyMat = UMaterialInstanceDynamic::Create(Solid, this);
		BodyMat->SetVectorParameterValue(TEXT("Color"), Colors[FMath::Abs(ColorIndex) % 4]);
		BodyMat->SetScalarParameterValue(TEXT("Roughness"), 0.45f);
		Body->SetMaterial(0, BodyMat);

		UMaterialInstanceDynamic* PlugMat = UMaterialInstanceDynamic::Create(Solid, this);
		PlugMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.75f, 0.75f));
		PlugMat->SetScalarParameterValue(TEXT("Metallic"), 1.f);
		PlugMat->SetScalarParameterValue(TEXT("Roughness"), 0.3f);
		Plug->SetMaterial(0, PlugMat);
	}
}

void AWCUsbStick::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	BlinkClock += DeltaSeconds;
	if (BlinkClock >= BlinkInterval)
	{
		BlinkClock -= BlinkInterval;
	}
	// 0,12 s an, sonst aus
	const bool bOn = BlinkClock < 0.12f;
	Led->SetIntensity(bOn ? 0.35f : 0.f);
}

void AWCUsbStick::Collect(APawn* ByPawn)
{
	if (!HasAuthority() || IsActorBeingDestroyed())
	{
		return;
	}
	FString Who = TEXT("Jemand");
	if (ByPawn && ByPawn->GetPlayerState())
	{
		Who = ByPawn->GetPlayerState()->GetPlayerName();
	}
	if (AWCGameState* GS = GetWorld()->GetGameState<AWCGameState>())
	{
		GS->RegisterFind(Who, FileText);
	}
	Destroy();
}
