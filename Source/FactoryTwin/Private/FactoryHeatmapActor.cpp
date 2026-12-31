#include "FactoryHeatmapActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/Texture2DResource.h"
#include "TextureResource.h"
#include "UObject/ConstructorHelpers.h"

AFactoryHeatmapActor::AFactoryHeatmapActor()
{
	PrimaryActorTick.bCanEverTick = false;

	PlaneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaneMesh"));
	RootComponent = PlaneMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneFinder.Succeeded())
	{
		PlaneMesh->SetStaticMesh(PlaneFinder.Object);
	}

	// Engine Plane is 100x100 cm by default -> scale cleanly to 3600x2200 cm
	PlaneMesh->SetRelativeScale3D(FVector(BaySizeCm.X / 100.f, BaySizeCm.Y / 100.f, 1.f));
	PlaneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaneMesh->SetCastShadow(false);
}

void AFactoryHeatmapActor::BeginPlay()
{
	Super::BeginPlay();
	PlaneMesh->SetRelativeScale3D(FVector(BaySizeCm.X / 100.f, BaySizeCm.Y / 100.f, 1.f));
	EnsureTexture();
}

void AFactoryHeatmapActor::EnsureTexture()
{
	if (!HeatmapTexture)
	{
		HeatmapTexture = UTexture2D::CreateTransient(GridWidth, GridHeight, PF_B8G8R8A8);
		HeatmapTexture->Filter = TF_Bilinear;
		HeatmapTexture->AddressX = TA_Clamp;
		HeatmapTexture->AddressY = TA_Clamp;
		HeatmapTexture->SRGB = true;
		HeatmapTexture->UpdateResource();
		PixelBuffer.SetNumZeroed(GridWidth * GridHeight);
	}

	if (!HeatmapMID)
	{
		UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FactoryTwin/Materials/M_HeatmapOverlay"));
		if (!BaseMat)
		{
			BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
		}
		HeatmapMID = UMaterialInstanceDynamic::Create(BaseMat, this);
		HeatmapMID->SetTextureParameterValue(TEXT("HeatmapTex"), HeatmapTexture);
		HeatmapMID->SetScalarParameterValue(TEXT("Opacity"), 0.50f);
		PlaneMesh->SetMaterial(0, HeatmapMID);
	}
}

void AFactoryHeatmapActor::SetMode(EHeatmapMode NewMode)
{
	CurrentMode = NewMode;
	SetActorHiddenInGame(CurrentMode == EHeatmapMode::Off);
	if (PlaneMesh)
	{
		PlaneMesh->SetVisibility(CurrentMode != EHeatmapMode::Off);
	}
}

FColor AFactoryHeatmapActor::EvaluateThermalColor(float T) const
{
	T = FMath::Clamp(T, 0.f, 1.f);
	// Dark cool blue -> Cyan -> Emerald -> Amber -> Crimson
	const FLinearColor C0(0.02f, 0.08f, 0.22f, 1.f);
	const FLinearColor C1(0.04f, 0.52f, 0.85f, 1.f);
	const FLinearColor C2(0.08f, 0.82f, 0.42f, 1.f);
	const FLinearColor C3(1.00f, 0.72f, 0.06f, 1.f);
	const FLinearColor C4(1.00f, 0.12f, 0.10f, 1.f);

	FLinearColor Out;
	if (T < 0.25f)      Out = FMath::Lerp(C0, C1, T / 0.25f);
	else if (T < 0.50f) Out = FMath::Lerp(C1, C2, (T - 0.25f) / 0.25f);
	else if (T < 0.75f) Out = FMath::Lerp(C2, C3, (T - 0.50f) / 0.25f);
	else                Out = FMath::Lerp(C3, C4, (T - 0.75f) / 0.25f);

	// Higher alpha on hotter zones so the floor texture shows cleanly in cool aisles
	Out.A = FMath::Lerp(0.18f, 0.88f, FMath::Pow(T, 0.75f));
	return Out.ToFColor(true);
}

FColor AFactoryHeatmapActor::EvaluatePowerColor(float T) const
{
	T = FMath::Clamp(T, 0.f, 1.f);
	const FLinearColor C0(0.03f, 0.05f, 0.14f, 1.f);
	const FLinearColor C1(0.16f, 0.22f, 0.85f, 1.f);
	const FLinearColor C2(0.58f, 0.18f, 0.90f, 1.f);
	const FLinearColor C3(1.00f, 0.58f, 0.08f, 1.f);

	FLinearColor Out;
	if (T < 0.35f)      Out = FMath::Lerp(C0, C1, T / 0.35f);
	else if (T < 0.70f) Out = FMath::Lerp(C1, C2, (T - 0.35f) / 0.35f);
	else                Out = FMath::Lerp(C2, C3, (T - 0.70f) / 0.30f);

	Out.A = FMath::Lerp(0.15f, 0.86f, FMath::Pow(T, 0.75f));
	return Out.ToFColor(true);
}

FColor AFactoryHeatmapActor::EvaluateRiskColor(float T) const
{
	T = FMath::Clamp(T, 0.f, 1.f);
	const FLinearColor C0(0.02f, 0.10f, 0.14f, 1.f);
	const FLinearColor C1(0.04f, 0.65f, 0.55f, 1.f);
	const FLinearColor C2(1.00f, 0.58f, 0.05f, 1.f);
	const FLinearColor C3(1.00f, 0.08f, 0.36f, 1.f);

	FLinearColor Out;
	if (T < 0.30f)      Out = FMath::Lerp(C0, C1, T / 0.30f);
	else if (T < 0.62f) Out = FMath::Lerp(C1, C2, (T - 0.30f) / 0.32f);
	else                Out = FMath::Lerp(C2, C3, (T - 0.62f) / 0.38f);

	Out.A = FMath::Lerp(0.14f, 0.90f, FMath::Pow(T, 0.70f));
	return Out.ToFColor(true);
}

void AFactoryHeatmapActor::UpdateFromSnapshot(const FFactoryTelemetrySnapshot& Snapshot)
{
	if (CurrentMode == EHeatmapMode::Off)
	{
		return;
	}
	EnsureTexture();
	if (!HeatmapTexture || PixelBuffer.Num() != GridWidth * GridHeight)
	{
		return;
	}

	const float HalfW = BaySizeCm.X * 0.5f;
	const float HalfH = BaySizeCm.Y * 0.5f;

	for (int32 iy = 0; iy < GridHeight; ++iy)
	{
		const float V = (static_cast<float>(iy) + 0.5f) / static_cast<float>(GridHeight);
		const float WorldY = FMath::Lerp(-HalfH, HalfH, V);

		for (int32 ix = 0; ix < GridWidth; ++ix)
		{
			const float U = (static_cast<float>(ix) + 0.5f) / static_cast<float>(GridWidth);
			const float WorldX = FMath::Lerp(-HalfW, HalfW, U);

			float Value = 0.f;
			for (const FFactoryMachineTelemetry& M : Snapshot.Machines)
			{
				const float DX = WorldX - M.X;
				const float DY = WorldY - M.Y;
				const float DistSq = DX * DX + DY * DY;

				float Norm = 0.f;
				float Sigma = 440.f;
				if (CurrentMode == EHeatmapMode::Thermal)
				{
					Norm = FMath::Clamp((M.TempC - 52.f) / 42.f, 0.f, 1.f);
					Sigma = FMath::Lerp(390.f, 640.f, Norm);
				}
				else if (CurrentMode == EHeatmapMode::Power)
				{
					Norm = FMath::Clamp(M.PowerKW / 38.f, 0.f, 1.f);
					Sigma = 480.f;
				}
				else // Risk
				{
					Norm = FMath::Clamp(M.State == EMachineState::FAULT ? 1.0f : M.AnomalyScore, 0.f, 1.f);
					Sigma = FMath::Lerp(340.f, 680.f, Norm);
				}

				const float Weight = FMath::Exp(-DistSq / (2.f * Sigma * Sigma));
				Value = FMath::Max(Value, Norm * Weight);
			}

			// Subtle AGV thermal wake in Thermal mode so the central aisle feels alive
			if (CurrentMode == EHeatmapMode::Thermal)
			{
				for (const FFactoryAGVTelemetry& A : Snapshot.AGVs)
				{
					const float DX = WorldX - A.X;
					const float DY = WorldY - A.Y;
					const float DistSq = DX * DX + DY * DY;
					const float Weight = FMath::Exp(-DistSq / (2.f * 170.f * 170.f));
					Value = FMath::Max(Value, 0.34f * Weight);
				}
			}

			FColor Col;
			if (CurrentMode == EHeatmapMode::Thermal)    Col = EvaluateThermalColor(Value);
			else if (CurrentMode == EHeatmapMode::Power) Col = EvaluatePowerColor(Value);
			else                                         Col = EvaluateRiskColor(Value);

			// Subtle engineering grid lines every 4 cells (2m intervals)
			if ((ix % 4 == 0) || (iy % 4 == 0))
			{
				Col.R = FMath::Clamp<int32>(Col.R + 18, 0, 255);
				Col.G = FMath::Clamp<int32>(Col.G + 26, 0, 255);
				Col.B = FMath::Clamp<int32>(Col.B + 32, 0, 255);
				Col.A = FMath::Clamp<int32>(Col.A + 22, 0, 255);
			}

			PixelBuffer[iy * GridWidth + ix] = Col;
		}
	}

	// Safe bulk upload to transient Texture2D
	if (FTexturePlatformData* PlatformData = HeatmapTexture->GetPlatformData())
	{
		if (PlatformData->Mips.Num() > 0)
		{
			void* MipData = PlatformData->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(MipData, PixelBuffer.GetData(), PixelBuffer.Num() * sizeof(FColor));
			PlatformData->Mips[0].BulkData.Unlock();
			HeatmapTexture->UpdateResource();
		}
	}
}
