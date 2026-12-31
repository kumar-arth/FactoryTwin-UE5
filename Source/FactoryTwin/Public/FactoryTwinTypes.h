#pragma once

#include "CoreMinimal.h"
#include "FactoryTwinTypes.generated.h"

UENUM(BlueprintType)
enum class EMachineState : uint8
{
	OK UMETA(DisplayName = "OK"),
	WARN UMETA(DisplayName = "WARN"),
	FAULT UMETA(DisplayName = "FAULT")
};

UENUM(BlueprintType)
enum class EAGVState : uint8
{
	Moving UMETA(DisplayName = "MOVING"),
	Charging UMETA(DisplayName = "CHARGING"),
	Waiting UMETA(DisplayName = "WAITING"),
	Warn UMETA(DisplayName = "WARN")
};

UENUM(BlueprintType)
enum class EHeatmapMode : uint8
{
	Thermal UMETA(DisplayName = "THERMAL"),
	Power UMETA(DisplayName = "POWER"),
	Risk UMETA(DisplayName = "RISK"),
	Off UMETA(DisplayName = "OFF")
};

USTRUCT(BlueprintType)
struct FFactoryMachineTelemetry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Zone;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Type;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float X = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float Y = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float TempC = 60.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float TargetTempC = 60.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float PowerKW = 18.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float ThroughputUPM = 15.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float VibrationMMS = 1.2f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	EMachineState State = EMachineState::OK;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float AnomalyScore = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float TempSlopeCPS = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float EtaOverheatSec = -1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bAnomalyFlag = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Cause = TEXT("Nominal");
};

USTRUCT(BlueprintType)
struct FFactoryAGVTelemetry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Cargo;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float X = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float Y = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float YawDeg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float SpeedMPS = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float BatteryPct = 100.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float LoadKG = 100.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	EAGVState State = EAGVState::Moving;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	int32 WaypointIdx = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	int32 NextWaypointIdx = 1;
};

USTRUCT(BlueprintType)
struct FFactoryTelemetrySnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	double Timestamp = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float ShiftSec = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	int32 FrameIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	FString Scenario = TEXT("demo");

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	bool bPaused = false;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float TotalPowerKW = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float AvgTempC = 60.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	float TotalThroughputUPM = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	int32 FaultCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	int32 WarnCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	int32 EarlyWarningCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	TArray<FFactoryMachineTelemetry> Machines;

	UPROPERTY(BlueprintReadOnly, Category = "Telemetry")
	TArray<FFactoryAGVTelemetry> AGVs;
};

/** Marks notable events (WARN / EARLY ANOMALY / FAULT) along the replay timeline bar. */
struct FFactoryEventMarker
{
	float NormalizedTime = 0.f;
	EMachineState Severity = EMachineState::WARN;
	bool bIsEarlyWarning = false;
};

namespace FactoryJson
{
	bool ParseSnapshotObject(const TSharedPtr<class FJsonObject>& Obj, FFactoryTelemetrySnapshot& OutSnapshot);
	bool ParseSnapshotString(const FString& JsonString, FFactoryTelemetrySnapshot& OutSnapshot);
	bool LoadShiftReplayFile(const FString& FilePath, TArray<FFactoryTelemetrySnapshot>& OutFrames, float& OutSampleHz);

	FLinearColor GetStateColor(EMachineState State, bool bEarlyWarning = false);
	FString GetStateLabel(EMachineState State, bool bEarlyWarning = false);
	FLinearColor GetAGVStateColor(EAGVState State);
	FString GetAGVStateLabel(EAGVState State);
	FString GetHeatmapModeLabel(EHeatmapMode Mode);
}
