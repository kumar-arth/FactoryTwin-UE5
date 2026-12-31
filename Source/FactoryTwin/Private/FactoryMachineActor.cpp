#include "FactoryMachineActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AFactoryMachineActor::AFactoryMachineActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	RootComponent = RootScene;

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(RootScene);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto MakeBox = [&](const TCHAR* Name, const FVector& Loc, const FVector& Scale, USceneComponent* Parent) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		if (CubeFinder.Succeeded())
		{
			Comp->SetStaticMesh(CubeFinder.Object);
		}
		Comp->SetRelativeLocation(Loc);
		Comp->SetRelativeScale3D(Scale);
		Comp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Comp->SetCanEverAffectNavigation(false);
		return Comp;
	};

	// Sleek industrial machining unit footprint: ~280 x 210 x 235 cm (origin at floor center)
	BaseMesh = MakeBox(TEXT("BaseMesh"), FVector(0.f, 0.f, 14.f), FVector(2.80f, 2.10f, 0.28f), VisualRoot);
	BodyMesh = MakeBox(TEXT("BodyMesh"), FVector(-8.f, 0.f, 120.f), FVector(2.50f, 1.80f, 1.85f), VisualRoot);
	AccentStripMesh = MakeBox(TEXT("AccentStripMesh"), FVector(-8.f, -92.f, 194.f), FVector(2.54f, 0.08f, 0.14f), VisualRoot);
	ConsoleMesh = MakeBox(TEXT("ConsoleMesh"), FVector(98.f, -92.f, 118.f), FVector(0.56f, 0.20f, 0.72f), VisualRoot);
	ScreenMesh = MakeBox(TEXT("ScreenMesh"), FVector(98.f, -103.f, 128.f), FVector(0.42f, 0.04f, 0.30f), VisualRoot);
	ScreenMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Overhead status beacon stack light
	BeaconPoleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconPoleMesh"));
	BeaconPoleMesh->SetupAttachment(VisualRoot);
	if (CylFinder.Succeeded())
	{
		BeaconPoleMesh->SetStaticMesh(CylFinder.Object);
	}
	BeaconPoleMesh->SetRelativeLocation(FVector(96.f, 52.f, 238.f));
	BeaconPoleMesh->SetRelativeScale3D(FVector(0.08f, 0.08f, 0.56f));
	BeaconPoleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BeaconLampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconLampMesh"));
	BeaconLampMesh->SetupAttachment(VisualRoot);
	if (CylFinder.Succeeded())
	{
		BeaconLampMesh->SetStaticMesh(CylFinder.Object);
	}
	BeaconLampMesh->SetRelativeLocation(FVector(96.f, 52.f, 286.f));
	BeaconLampMesh->SetRelativeScale3D(FVector(0.24f, 0.24f, 0.40f));
	BeaconLampMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeaconLampMesh->SetCastShadow(false);

	// Floor selection highlight frame
	SelectionRingMesh = MakeBox(TEXT("SelectionRingMesh"), FVector(0.f, 0.f, 3.0f), FVector(3.35f, 2.65f, 0.04f), RootScene);
	SelectionRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SelectionRingMesh->SetCastShadow(false);
	SelectionRingMesh->SetVisibility(false);

	// Local beacon glow light
	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(VisualRoot);
	BeaconLight->SetRelativeLocation(FVector(96.f, 52.f, 305.f));
	BeaconLight->SetIntensity(3200.f);
	BeaconLight->SetAttenuationRadius(520.f);
	BeaconLight->SetSourceRadius(12.f);
	BeaconLight->SetCastShadows(false);
	BeaconLight->SetLightColor(TargetColor);

	// Crisp floating machine ID label facing the elevated south-east camera
	LabelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("LabelText"));
	LabelText->SetupAttachment(RootScene);
	LabelText->SetRelativeLocation(FVector(0.f, -20.f, 342.f));
	LabelText->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	LabelText->SetHorizontalAlignment(EHTA_Center);
	LabelText->SetVerticalAlignment(EVRTA_TextCenter);
	LabelText->SetWorldSize(32.f);
	LabelText->SetTextRenderColor(FColor(232, 240, 248));
	LabelText->SetText(FText::FromString(MachineId));
}

void AFactoryMachineActor::BeginPlay()
{
	Super::BeginPlay();

	if (CustomBodyMesh)
	{
		BodyMesh->SetStaticMesh(CustomBodyMesh);
		BodyMesh->SetRelativeLocation(FVector::ZeroVector);
		BodyMesh->SetRelativeScale3D(FVector::OneVector);
	}

	SetupMaterials();
}

void AFactoryMachineActor::SetupMaterials()
{
	UMaterialInterface* EmissiveBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FactoryTwin/Materials/M_EmissiveBeacon"));
	UMaterialInterface* DarkMetalMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FactoryTwin/Materials/M_DarkMetal"));
	UMaterialInterface* BodyBaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FactoryTwin/Materials/M_MachineBody"));
	UMaterialInterface* FallbackMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));

	if (DarkMetalMat)
	{
		BaseMesh->SetMaterial(0, DarkMetalMat);
		ConsoleMesh->SetMaterial(0, DarkMetalMat);
		BeaconPoleMesh->SetMaterial(0, DarkMetalMat);
	}

	if (BodyBaseMat || FallbackMat)
	{
		BodyMID = UMaterialInstanceDynamic::Create(BodyBaseMat ? BodyBaseMat : FallbackMat, this);
		BodyMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.20f, 0.24f, 0.30f, 1.f));
		BodyMID->SetScalarParameterValue(TEXT("Roughness"), 0.40f);
		BodyMID->SetScalarParameterValue(TEXT("Metallic"), 0.50f);
		BodyMesh->SetMaterial(0, BodyMID);
	}

	UMaterialInterface* GlowMat = EmissiveBase ? EmissiveBase : FallbackMat;
	if (GlowMat)
	{
		BeaconMID = UMaterialInstanceDynamic::Create(GlowMat, this);
		BeaconMID->SetVectorParameterValue(TEXT("Color"), TargetColor);
		BeaconMID->SetScalarParameterValue(TEXT("Intensity"), 6.0f);
		BeaconLampMesh->SetMaterial(0, BeaconMID);

		AccentMID = UMaterialInstanceDynamic::Create(GlowMat, this);
		AccentMID->SetVectorParameterValue(TEXT("Color"), TargetColor);
		AccentMID->SetScalarParameterValue(TEXT("Intensity"), 3.2f);
		AccentStripMesh->SetMaterial(0, AccentMID);

		SelectionMID = UMaterialInstanceDynamic::Create(GlowMat, this);
		SelectionMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.18f, 0.78f, 1.0f, 1.f));
		SelectionMID->SetScalarParameterValue(TEXT("Intensity"), 2.4f);
		SelectionRingMesh->SetMaterial(0, SelectionMID);

		UMaterialInstanceDynamic* ScreenMID = UMaterialInstanceDynamic::Create(GlowMat, this);
		ScreenMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.72f, 0.96f, 1.f));
		ScreenMID->SetScalarParameterValue(TEXT("Intensity"), 3.5f);
		ScreenMesh->SetMaterial(0, ScreenMID);
	}
}

void AFactoryMachineActor::InitializeMachine(const FString& InId, const FString& InDisplayName, const FString& InType)
{
	MachineId = InId;
	LastTelemetry.Id = InId;
	LastTelemetry.Name = InDisplayName;
	LastTelemetry.Type = InType;

	// Subtle silhouette differentiation across CNC / ROBOT / PRESS / GANTRY while staying primitive-clean
	if (InType == TEXT("ROBOT"))
	{
		BodyMesh->SetRelativeScale3D(FVector(1.65f, 1.55f, 2.20f));
		BodyMesh->SetRelativeLocation(FVector(0.f, 10.f, 136.f));
		AccentStripMesh->SetRelativeLocation(FVector(0.f, -72.f, 218.f));
		AccentStripMesh->SetRelativeScale3D(FVector(1.68f, 0.08f, 0.14f));
	}
	else if (InType == TEXT("PRESS"))
	{
		BodyMesh->SetRelativeScale3D(FVector(2.25f, 1.95f, 2.48f));
		BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, 152.f));
		AccentStripMesh->SetRelativeLocation(FVector(0.f, -100.f, 232.f));
		AccentStripMesh->SetRelativeScale3D(FVector(2.28f, 0.08f, 0.16f));
		BeaconPoleMesh->SetRelativeLocation(FVector(88.f, 52.f, 286.f));
		BeaconLampMesh->SetRelativeLocation(FVector(88.f, 52.f, 332.f));
		BeaconLight->SetRelativeLocation(FVector(88.f, 52.f, 348.f));
		LabelText->SetRelativeLocation(FVector(0.f, -20.f, 386.f));
	}
	else if (InType == TEXT("GANTRY"))
	{
		BodyMesh->SetRelativeScale3D(FVector(3.05f, 1.65f, 1.72f));
		BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, 114.f));
		AccentStripMesh->SetRelativeLocation(FVector(0.f, -85.f, 186.f));
		AccentStripMesh->SetRelativeScale3D(FVector(3.08f, 0.08f, 0.14f));
	}

	if (LabelText)
	{
		LabelText->SetText(FText::FromString(FString::Printf(TEXT("%s\n%s"), *MachineId, *InType)));
	}
}

void AFactoryMachineActor::ApplyTelemetry(const FFactoryMachineTelemetry& Telemetry)
{
	LastTelemetry = Telemetry;
	TargetColor = FactoryJson::GetStateColor(Telemetry.State, Telemetry.bAnomalyFlag);

	if (LabelText)
	{
		const FString StateTag = FactoryJson::GetStateLabel(Telemetry.State, Telemetry.bAnomalyFlag);
		LabelText->SetText(FText::FromString(FString::Printf(TEXT("%s  %.0f C\n%s"), *MachineId, Telemetry.TempC, *StateTag)));
		LabelText->SetTextRenderColor(TargetColor.ToFColor(true));
	}
}

void AFactoryMachineActor::SetSelected(bool bInSelected)
{
	bSelected = bInSelected;
	if (SelectionRingMesh)
	{
		SelectionRingMesh->SetVisibility(bSelected);
	}
}

void AFactoryMachineActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const bool bIsFault = (LastTelemetry.State == EMachineState::FAULT);
	const bool bIsPreFault = (LastTelemetry.State == EMachineState::WARN && LastTelemetry.bAnomalyFlag);
	const float PulseSpeed = bIsFault ? 11.0f : (bIsPreFault ? 5.2f : (LastTelemetry.State == EMachineState::WARN ? 2.6f : 1.0f));
	PulsePhase += DeltaTime * PulseSpeed;

	const float Wave = 0.5f + 0.5f * FMath::Sin(PulsePhase);
	const float BeaconIntensity = bIsFault ? FMath::Lerp(2.0f, 18.0f, Wave)
		: (bIsPreFault ? FMath::Lerp(2.5f, 13.0f, Wave)
		: (LastTelemetry.State == EMachineState::WARN ? FMath::Lerp(3.5f, 8.5f, Wave) : 5.5f));

	if (BeaconMID)
	{
		BeaconMID->SetVectorParameterValue(TEXT("Color"), TargetColor);
		BeaconMID->SetScalarParameterValue(TEXT("Intensity"), BeaconIntensity);
	}
	if (AccentMID)
	{
		AccentMID->SetVectorParameterValue(TEXT("Color"), TargetColor);
		AccentMID->SetScalarParameterValue(TEXT("Intensity"), BeaconIntensity * 0.48f);
	}
	if (BeaconLight)
	{
		BeaconLight->SetLightColor(TargetColor);
		BeaconLight->SetIntensity(BeaconIntensity * 950.f);
	}

	// Subtle mechanical vibration shake on FAULT for immediate visual readability
	if (VisualRoot)
	{
		if (bIsFault)
		{
			const float Jitter = 2.6f;
			VisualRoot->SetRelativeLocation(FVector(
				FMath::Sin(PulsePhase * 4.7f) * Jitter,
				FMath::Cos(PulsePhase * 5.3f) * Jitter,
				0.f));
		}
		else
		{
			VisualRoot->SetRelativeLocation(FVector::ZeroVector);
		}
	}
}
