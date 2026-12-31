#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FactoryTwinPlayerController.generated.h"

class AFactoryTwinManager;
class ACameraActor;
class SFactoryDashboardWidget;
class UFactoryTelemetrySubsystem;

/**
 * Operator camera controller for FactoryTwin:
 * - RMB drag orbits around the focal point
 * - Scroll wheel zooms smoothly
 * - WASD / Arrow keys pan
 * - Left-click selects any 3D machine or AGV
 * - Mounts the pure C++ Slate dashboard automatically on BeginPlay
 */
UCLASS()
class FACTORYTWIN_API AFactoryTwinPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AFactoryTwinPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	void ApplyCameraPreset(int32 PresetIdx);
	void FocusOnSelectedEntity();

protected:
	void OnLeftClick();
	void OnOrbitPressed();
	void OnOrbitReleased();
	void OnZoomIn();
	void OnZoomOut();
	void OnPreset0();
	void OnPreset1();
	void OnPreset2();
	void OnPreset3();
	void OnZoomAxis(float Value);
	void UpdateCameraTransform(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<AFactoryTwinManager> Manager;

	UPROPERTY(Transient)
	TObjectPtr<UFactoryTelemetrySubsystem> TelemetrySub;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> OrbitCamera;

	TSharedPtr<SFactoryDashboardWidget> DashboardWidget;

	// Camera orbit state
	FVector FocusPoint = FVector(120.f, 60.f, 80.f);
	FVector TargetFocusPoint = FVector(120.f, 60.f, 80.f);
	float OrbitYaw = -68.f;
	float TargetYaw = -68.f;
	float OrbitPitch = -32.f;
	float TargetPitch = -32.f;
	float OrbitDistance = 2850.f;
	float TargetDistance = 2850.f;
	bool bOrbiting = false;
	FVector2D LastMousePos = FVector2D::ZeroVector;
};
