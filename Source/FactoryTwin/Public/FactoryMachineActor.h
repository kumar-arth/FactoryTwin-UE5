#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryTwinTypes.h"
#include "FactoryMachineActor.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTextRenderComponent;

/**
 * Industrial machine node in the digital twin bay.
 * Built from sleek engine primitives by default; assign CustomBodyMesh
 * to swap in a Blender or Fab StaticMesh without changing C++.
 */
UCLASS()
class FACTORYTWIN_API AFactoryMachineActor : public AActor
{
	GENERATED_BODY()

public:
	AFactoryMachineActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	void InitializeMachine(const FString& InId, const FString& InDisplayName, const FString& InType);
	void ApplyTelemetry(const FFactoryMachineTelemetry& Telemetry);
	void SetSelected(bool bInSelected);

	const FString& GetMachineId() const { return MachineId; }
	const FFactoryMachineTelemetry& GetLastTelemetry() const { return LastTelemetry; }
	bool IsSelected() const { return bSelected; }

	/** Optional override mesh for swapping in Blender/Fab assets later. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FactoryTwin|Art")
	TObjectPtr<UStaticMesh> CustomBodyMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FactoryTwin|Identity")
	FString MachineId = TEXT("MCH-01");

protected:
	void SetupMaterials();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> VisualRoot;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> AccentStripMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> ConsoleMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> ScreenMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BeaconPoleMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BeaconLampMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> SelectionRingMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> BeaconLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> LabelText;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BeaconMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AccentMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SelectionMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMID;

	FFactoryMachineTelemetry LastTelemetry;
	bool bSelected = false;
	float PulsePhase = 0.f;
	FLinearColor TargetColor = FLinearColor(0.10f, 0.90f, 0.45f, 1.f);
};
