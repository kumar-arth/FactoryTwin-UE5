#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryTwinTypes.h"
#include "FactoryTwinManager.generated.h"

class AFactoryMachineActor;
class AFactoryAGVActor;
class AFactoryHeatmapActor;
class UFactoryTelemetrySubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnFactorySelectionChanged, const FString& /*EntityId*/);

/**
 * Orchestrates the 3D digital twin actors (4 machines, 4 AGVs, 1 floor heatmap),
 * binds them to UFactoryTelemetrySubsystem, and manages entity selection.
 */
UCLASS()
class FACTORYTWIN_API AFactoryTwinManager : public AActor
{
	GENERATED_BODY()

public:
	AFactoryTwinManager();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void SelectEntity(const FString& EntityId);
	const FString& GetSelectedEntityId() const { return SelectedEntityId; }
	FVector GetEntityWorldLocation(const FString& EntityId) const;

	void SetHeatmapMode(EHeatmapMode Mode);
	EHeatmapMode GetHeatmapMode() const;

	FOnFactorySelectionChanged OnSelectionChanged;

protected:
	void EnsureSceneActors();
	void HandleSnapshot(const FFactoryTelemetrySnapshot& Snapshot);

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<AFactoryMachineActor>> MachineActors;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<AFactoryAGVActor>> AGVActors;

	UPROPERTY(Transient)
	TObjectPtr<AFactoryHeatmapActor> HeatmapActor;

	UPROPERTY(Transient)
	TObjectPtr<UFactoryTelemetrySubsystem> TelemetrySub;

	FString SelectedEntityId = TEXT("MCH-03");
	FDelegateHandle SnapshotHandle;
};
