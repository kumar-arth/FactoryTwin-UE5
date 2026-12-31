#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryTwinTypes.h"
#include "FactoryHeatmapActor.generated.h"

class UStaticMeshComponent;
class UTexture2D;
class UMaterialInstanceDynamic;

/**
 * Dynamic 3D floor heatmap overlay (reuses the DungeonForge grid-to-color heatmap pattern).
 * Renders a live 72x44 BGRA texture across the 36m x 22m industrial bay floor.
 */
UCLASS()
class FACTORYTWIN_API AFactoryHeatmapActor : public AActor
{
	GENERATED_BODY()

public:
	AFactoryHeatmapActor();

	virtual void BeginPlay() override;

	void SetMode(EHeatmapMode NewMode);
	EHeatmapMode GetMode() const { return CurrentMode; }

	void UpdateFromSnapshot(const FFactoryTelemetrySnapshot& Snapshot);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FactoryTwin|Heatmap")
	FVector2D BaySizeCm = FVector2D(3600.f, 2200.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FactoryTwin|Heatmap")
	int32 GridWidth = 72;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FactoryTwin|Heatmap")
	int32 GridHeight = 44;

protected:
	void EnsureTexture();
	FColor EvaluateThermalColor(float T) const;
	FColor EvaluatePowerColor(float T) const;
	FColor EvaluateRiskColor(float T) const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> PlaneMesh;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> HeatmapTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HeatmapMID;

	TArray<FColor> PixelBuffer;
	EHeatmapMode CurrentMode = EHeatmapMode::Thermal;
};
