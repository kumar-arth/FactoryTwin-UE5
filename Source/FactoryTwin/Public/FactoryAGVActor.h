#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryTwinTypes.h"
#include "FactoryAGVActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UTextRenderComponent;

/**
 * Autonomous Guided Vehicle (AGV) cart that glides smoothly between telemetry waypoints.
 * Exposes CustomBodyMesh so a Blender/Fab AGV asset can replace the clean primitives later.
 */
UCLASS()
class FACTORYTWIN_API AFactoryAGVActor : public AActor
{
	GENERATED_BODY()

public:
	AFactoryAGVActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	void InitializeAGV(const FString& InId, const FString& InName, const FVector& InitialLoc, float InitialYaw);
	void ApplyTelemetry(const FFactoryAGVTelemetry& Telemetry);
	void SetSelected(bool bInSelected);

	const FString& GetAGVId() const { return AGVId; }
	const FFactoryAGVTelemetry& GetLastTelemetry() const { return LastTelemetry; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FactoryTwin|Art")
	TObjectPtr<UStaticMesh> CustomBodyMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FactoryTwin|Identity")
	FString AGVId = TEXT("AGV-01");

protected:
	void SetupMaterials();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> ChassisMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> LEDStripMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> CargoMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> LidarMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> SelectionRingMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> StatusLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> LabelText;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LEDMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SelectionMID;

	FFactoryAGVTelemetry LastTelemetry;
	FVector TargetLocation = FVector::ZeroVector;
	FRotator TargetRotation = FRotator::ZeroRotator;
	FLinearColor TargetColor = FLinearColor(0.10f, 0.92f, 0.76f, 1.f);
	bool bHasTarget = false;
	bool bSelected = false;
};
