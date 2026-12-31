#include "FactoryTwinPlayerController.h"
#include "FactoryAGVActor.h"
#include "FactoryMachineActor.h"
#include "FactoryTelemetrySubsystem.h"
#include "FactoryTwinManager.h"
#include "SFactoryDashboardWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Widgets/SWeakWidget.h"

AFactoryTwinPlayerController::AFactoryTwinPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void AFactoryTwinPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TelemetrySub = World->GetSubsystem<UFactoryTelemetrySubsystem>();

	for (TActorIterator<AFactoryTwinManager> It(World); It; ++It)
	{
		Manager = *It;
		break;
	}
	if (!Manager)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Manager = World->SpawnActor<AFactoryTwinManager>(AFactoryTwinManager::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	// Dedicated smooth operator camera
	OrbitCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector(0.f, -2000.f, 1600.f), FRotator(-32.f, 90.f, 0.f));
	if (OrbitCamera && OrbitCamera->GetCameraComponent())
	{
		OrbitCamera->GetCameraComponent()->SetFieldOfView(50.f);
		SetViewTarget(OrbitCamera);
	}

	ApplyCameraPreset(0);
	FocusPoint = TargetFocusPoint;
	OrbitYaw = TargetYaw;
	OrbitPitch = TargetPitch;
	OrbitDistance = TargetDistance;
	UpdateCameraTransform(1.0f);

	// Mount pure C++ Slate dashboard
	if (GEngine && GEngine->GameViewport)
	{
		DashboardWidget = SNew(SFactoryDashboardWidget)
			.Manager(Manager)
			.Telemetry(TelemetrySub)
			.Controller(this);

		GEngine->GameViewport->AddViewportWidgetContent(
			SNew(SWeakWidget).PossiblyNullContent(DashboardWidget.ToSharedRef()),
			10);
	}
}

void AFactoryTwinPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (DashboardWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(DashboardWidget.ToSharedRef());
		DashboardWidget.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void AFactoryTwinPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AFactoryTwinPlayerController::OnLeftClick);
		InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AFactoryTwinPlayerController::OnOrbitPressed);
		InputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &AFactoryTwinPlayerController::OnOrbitReleased);
		InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AFactoryTwinPlayerController::OnZoomIn);
		InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AFactoryTwinPlayerController::OnZoomOut);
		InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AFactoryTwinPlayerController::OnPreset0);
		InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AFactoryTwinPlayerController::OnPreset1);
		InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AFactoryTwinPlayerController::OnPreset2);
		InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AFactoryTwinPlayerController::OnPreset3);
	}
}

void AFactoryTwinPlayerController::OnLeftClick()
{
	FHitResult Hit;
	if (GetHitResultUnderCursor(ECC_Visibility, false, Hit) && Hit.GetActor() && Manager)
	{
		if (AFactoryMachineActor* M = Cast<AFactoryMachineActor>(Hit.GetActor()))
		{
			Manager->SelectEntity(M->GetMachineId());
		}
		else if (AFactoryAGVActor* A = Cast<AFactoryAGVActor>(Hit.GetActor()))
		{
			Manager->SelectEntity(A->GetAGVId());
		}
	}
}

void AFactoryTwinPlayerController::OnOrbitPressed()
{
	bOrbiting = true;
	GetMousePosition(LastMousePos.X, LastMousePos.Y);
}

void AFactoryTwinPlayerController::OnOrbitReleased()
{
	bOrbiting = false;
}

void AFactoryTwinPlayerController::OnZoomIn()  { OnZoomAxis(1.f); }
void AFactoryTwinPlayerController::OnZoomOut() { OnZoomAxis(-1.f); }
void AFactoryTwinPlayerController::OnPreset0() { ApplyCameraPreset(0); }
void AFactoryTwinPlayerController::OnPreset1() { ApplyCameraPreset(1); }
void AFactoryTwinPlayerController::OnPreset2() { ApplyCameraPreset(2); }
void AFactoryTwinPlayerController::OnPreset3() { ApplyCameraPreset(3); }

void AFactoryTwinPlayerController::OnZoomAxis(float Value)
{
	TargetDistance = FMath::Clamp(TargetDistance - Value * 220.f, 650.f, 4800.f);
}

void AFactoryTwinPlayerController::ApplyCameraPreset(int32 PresetIdx)
{
	switch (PresetIdx)
	{
	case 1: // MACHINES closeup
		TargetFocusPoint = FVector(120.f, 600.f, 120.f);
		TargetYaw = 90.f;
		TargetPitch = -24.f;
		TargetDistance = 1750.f;
		break;
	case 2: // AGV lane closeup
		TargetFocusPoint = FVector(0.f, 40.f, 40.f);
		TargetYaw = 112.f;
		TargetPitch = -28.f;
		TargetDistance = 1850.f;
		break;
	case 3: // TOP-DOWN heatmap view
		TargetFocusPoint = FVector(100.f, 20.f, 0.f);
		TargetYaw = 90.f;
		TargetPitch = -84.f;
		TargetDistance = 3550.f;
		break;
	default: // Hero 3/4 establishing shot — frames all 4 machines, AGV lanes, racks & docks cleanly
		TargetFocusPoint = FVector(340.f, 120.f, 60.f);
		TargetYaw = 114.f;
		TargetPitch = -31.f;
		TargetDistance = 3550.f;
		break;
	}
}

void AFactoryTwinPlayerController::FocusOnSelectedEntity()
{
	if (!Manager)
	{
		return;
	}
	TargetFocusPoint = Manager->GetEntityWorldLocation(Manager->GetSelectedEntityId());
	TargetDistance = 1050.f;
	TargetPitch = -26.f;
}

void AFactoryTwinPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (bOrbiting)
	{
		FVector2D CurPos;
		if (GetMousePosition(CurPos.X, CurPos.Y))
		{
			const FVector2D Delta = CurPos - LastMousePos;
			LastMousePos = CurPos;
			TargetYaw += Delta.X * 0.25f;
			TargetPitch = FMath::Clamp(TargetPitch - Delta.Y * 0.22f, -85.f, -10.f);
		}
	}

	// Smooth WASD panning relative to camera yaw
	FVector PanDir = FVector::ZeroVector;
	const FRotator YawRot(0.f, OrbitYaw, 0.f);
	const FVector Fwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	if (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up))    PanDir += Fwd;
	if (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down))  PanDir -= Fwd;
	if (IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) PanDir += Right;
	if (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left))  PanDir -= Right;

	if (!PanDir.IsNearlyZero())
	{
		TargetFocusPoint += PanDir.GetSafeNormal() * (980.f * DeltaTime);
		TargetFocusPoint.X = FMath::Clamp(TargetFocusPoint.X, -1700.f, 1700.f);
		TargetFocusPoint.Y = FMath::Clamp(TargetFocusPoint.Y, -1000.f, 1000.f);
	}

	UpdateCameraTransform(DeltaTime);
}

void AFactoryTwinPlayerController::UpdateCameraTransform(float DeltaTime)
{
	if (!OrbitCamera)
	{
		return;
	}

	FocusPoint = FMath::VInterpTo(FocusPoint, TargetFocusPoint, DeltaTime, 7.f);
	OrbitYaw = FMath::FInterpTo(OrbitYaw, TargetYaw, DeltaTime, 8.f);
	OrbitPitch = FMath::FInterpTo(OrbitPitch, TargetPitch, DeltaTime, 8.f);
	OrbitDistance = FMath::FInterpTo(OrbitDistance, TargetDistance, DeltaTime, 8.f);

	const FRotator LookRot(OrbitPitch, OrbitYaw, 0.f);
	const FVector CamLoc = FocusPoint - LookRot.Vector() * OrbitDistance;
	OrbitCamera->SetActorLocationAndRotation(CamLoc, LookRot);
}
