#include "FactoryAGVActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AFactoryAGVActor::AFactoryAGVActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	RootComponent = RootScene;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto MakeBox = [&](const TCHAR* Name, const FVector& Loc, const FVector& Scale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(RootScene);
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

	ChassisMesh = MakeBox(TEXT("ChassisMesh"), FVector(0.f, 0.f, 20.f), FVector(1.38f, 0.96f, 0.28f));
	LEDStripMesh = MakeBox(TEXT("LEDStripMesh"), FVector(0.f, 0.f, 24.f), FVector(1.44f, 1.02f, 0.08f));
	LEDStripMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LEDStripMesh->SetCastShadow(false);

	CargoMesh = MakeBox(TEXT("CargoMesh"), FVector(-8.f, 0.f, 54.f), FVector(0.84f, 0.66f, 0.42f));

	LidarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LidarMesh"));
	LidarMesh->SetupAttachment(RootScene);
	if (CylFinder.Succeeded())
	{
		LidarMesh->SetStaticMesh(CylFinder.Object);
	}
	LidarMesh->SetRelativeLocation(FVector(52.f, 0.f, 40.f));
	LidarMesh->SetRelativeScale3D(FVector(0.20f, 0.20f, 0.14f));
	LidarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SelectionRingMesh = MakeBox(TEXT("SelectionRingMesh"), FVector(0.f, 0.f, 3.f), FVector(1.86f, 1.44f, 0.04f));
	SelectionRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SelectionRingMesh->SetCastShadow(false);
	SelectionRingMesh->SetVisibility(false);

	StatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StatusLight"));
	StatusLight->SetupAttachment(RootScene);
	StatusLight->SetRelativeLocation(FVector(0.f, 0.f, 46.f));
	StatusLight->SetIntensity(900.f);
	StatusLight->SetAttenuationRadius(260.f);
	StatusLight->SetCastShadows(false);
	StatusLight->SetLightColor(TargetColor);

	LabelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("LabelText"));
	LabelText->SetupAttachment(RootScene);
	LabelText->SetRelativeLocation(FVector(0.f, 0.f, 108.f));
	LabelText->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	LabelText->SetHorizontalAlignment(EHTA_Center);
	LabelText->SetVerticalAlignment(EVRTA_TextCenter);
	LabelText->SetWorldSize(20.f);
	LabelText->SetTextRenderColor(FColor(210, 245, 240));
	LabelText->SetText(FText::FromString(AGVId));
}

void AFactoryAGVActor::BeginPlay()
{
	Super::BeginPlay();

	if (CustomBodyMesh)
	{
		ChassisMesh->SetStaticMesh(CustomBodyMesh);
		ChassisMesh->SetRelativeLocation(FVector::ZeroVector);
		ChassisMesh->SetRelativeScale3D(FVector::OneVector);
	}

	SetupMaterials();
}

void AFactoryAGVActor::SetupMaterials()
{
	UMaterialInterface* EmissiveBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FactoryTwin/Materials/M_EmissiveBeacon"));
	UMaterialInterface* DarkMetalMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FactoryTwin/Materials/M_DarkMetal"));
	UMaterialInterface* CargoMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FactoryTwin/Materials/M_AccentTeal"));
	UMaterialInterface* FallbackMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));

	if (DarkMetalMat)
	{
		ChassisMesh->SetMaterial(0, DarkMetalMat);
		LidarMesh->SetMaterial(0, DarkMetalMat);
	}
	if (CargoMat)
	{
		CargoMesh->SetMaterial(0, CargoMat);
	}

	UMaterialInterface* GlowMat = EmissiveBase ? EmissiveBase : FallbackMat;
	if (GlowMat)
	{
		LEDMID = UMaterialInstanceDynamic::Create(GlowMat, this);
		LEDMID->SetVectorParameterValue(TEXT("Color"), TargetColor);
		LEDMID->SetScalarParameterValue(TEXT("Intensity"), 5.5f);
		LEDStripMesh->SetMaterial(0, LEDMID);

		SelectionMID = UMaterialInstanceDynamic::Create(GlowMat, this);
		SelectionMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.20f, 0.85f, 1.0f, 1.f));
		SelectionMID->SetScalarParameterValue(TEXT("Intensity"), 2.4f);
		SelectionRingMesh->SetMaterial(0, SelectionMID);
	}
}

void AFactoryAGVActor::InitializeAGV(const FString& InId, const FString& InName, const FVector& InitialLoc, float InitialYaw)
{
	AGVId = InId;
	LastTelemetry.Id = InId;
	LastTelemetry.Name = InName;
	SetActorLocationAndRotation(InitialLoc, FRotator(0.f, InitialYaw, 0.f));
	TargetLocation = InitialLoc;
	TargetRotation = FRotator(0.f, InitialYaw, 0.f);
	bHasTarget = true;

	if (LabelText)
	{
		LabelText->SetText(FText::FromString(AGVId));
	}
}

void AFactoryAGVActor::ApplyTelemetry(const FFactoryAGVTelemetry& Telemetry)
{
	LastTelemetry = Telemetry;
	TargetLocation = FVector(Telemetry.X, Telemetry.Y, 0.f);
	TargetRotation = FRotator(0.f, Telemetry.YawDeg, 0.f);
	TargetColor = FactoryJson::GetAGVStateColor(Telemetry.State);

	if (!bHasTarget)
	{
		SetActorLocationAndRotation(TargetLocation, TargetRotation);
		bHasTarget = true;
	}

	if (LEDMID)
	{
		LEDMID->SetVectorParameterValue(TEXT("Color"), TargetColor);
		LEDMID->SetScalarParameterValue(TEXT("Intensity"), Telemetry.State == EAGVState::Warn ? 9.5f : 5.5f);
	}
	if (StatusLight)
	{
		StatusLight->SetLightColor(TargetColor);
	}
	if (LabelText)
	{
		LabelText->SetText(FText::FromString(FString::Printf(TEXT("%s  %.0f%%"), *AGVId, Telemetry.BatteryPct)));
		LabelText->SetTextRenderColor(TargetColor.ToFColor(true));
	}
}

void AFactoryAGVActor::SetSelected(bool bInSelected)
{
	bSelected = bInSelected;
	if (SelectionRingMesh)
	{
		SelectionRingMesh->SetVisibility(bSelected);
	}
}

void AFactoryAGVActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bHasTarget)
	{
		// Smoothly interpolate from 2-10 Hz telemetry so motion glides cleanly at 60+ FPS
		const FVector NewLoc = FMath::VInterpTo(GetActorLocation(), TargetLocation, DeltaTime, 10.f);
		const FRotator NewRot = FMath::RInterpTo(GetActorRotation(), TargetRotation, DeltaTime, 9.f);
		SetActorLocationAndRotation(NewLoc, NewRot);
	}

	if (LabelText)
	{
		LabelText->SetWorldRotation(FRotator(0.f, -90.f, 0.f));
	}
}
