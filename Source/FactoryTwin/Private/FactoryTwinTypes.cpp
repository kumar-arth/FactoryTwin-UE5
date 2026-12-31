#include "FactoryTwinTypes.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	EMachineState ParseMachineState(const FString& Str)
	{
		if (Str.Equals(TEXT("FAULT"), ESearchCase::IgnoreCase))
		{
			return EMachineState::FAULT;
		}
		if (Str.Equals(TEXT("WARN"), ESearchCase::IgnoreCase))
		{
			return EMachineState::WARN;
		}
		return EMachineState::OK;
	}

	EAGVState ParseAGVState(const FString& Str)
	{
		if (Str.Equals(TEXT("CHARGING"), ESearchCase::IgnoreCase))
		{
			return EAGVState::Charging;
		}
		if (Str.Equals(TEXT("WAITING"), ESearchCase::IgnoreCase))
		{
			return EAGVState::Waiting;
		}
		if (Str.Equals(TEXT("WARN"), ESearchCase::IgnoreCase))
		{
			return EAGVState::Warn;
		}
		return EAGVState::Moving;
	}

	float GetFloatField(const TSharedPtr<FJsonObject>& Obj, const FString& Key, float Default = 0.f)
	{
		double Value = 0.0;
		return Obj->TryGetNumberField(Key, Value) ? static_cast<float>(Value) : Default;
	}

	int32 GetIntField(const TSharedPtr<FJsonObject>& Obj, const FString& Key, int32 Default = 0)
	{
		int32 Value = 0;
		return Obj->TryGetNumberField(Key, Value) ? Value : Default;
	}

	FString GetStringField(const TSharedPtr<FJsonObject>& Obj, const FString& Key, const FString& Default = FString())
	{
		FString Value;
		return Obj->TryGetStringField(Key, Value) ? Value : Default;
	}

	bool GetBoolField(const TSharedPtr<FJsonObject>& Obj, const FString& Key, bool Default = false)
	{
		bool Value = false;
		return Obj->TryGetBoolField(Key, Value) ? Value : Default;
	}
}

bool FactoryJson::ParseSnapshotObject(const TSharedPtr<FJsonObject>& Obj, FFactoryTelemetrySnapshot& OutSnapshot)
{
	if (!Obj.IsValid())
	{
		return false;
	}

	OutSnapshot = FFactoryTelemetrySnapshot();

	double Ts = 0.0;
	Obj->TryGetNumberField(TEXT("timestamp"), Ts);
	OutSnapshot.Timestamp = Ts;
	OutSnapshot.ShiftSec = GetFloatField(Obj, TEXT("shift_sec"));
	OutSnapshot.FrameIndex = GetIntField(Obj, TEXT("frame_index"));
	OutSnapshot.Scenario = GetStringField(Obj, TEXT("scenario"), TEXT("demo"));
	OutSnapshot.bPaused = GetBoolField(Obj, TEXT("paused"));
	OutSnapshot.TotalPowerKW = GetFloatField(Obj, TEXT("total_power_kw"));
	OutSnapshot.AvgTempC = GetFloatField(Obj, TEXT("avg_temp_c"), 60.f);
	OutSnapshot.TotalThroughputUPM = GetFloatField(Obj, TEXT("total_throughput_upm"));
	OutSnapshot.FaultCount = GetIntField(Obj, TEXT("fault_count"));
	OutSnapshot.WarnCount = GetIntField(Obj, TEXT("warn_count"));
	OutSnapshot.EarlyWarningCount = GetIntField(Obj, TEXT("early_warning_count"));

	const TArray<TSharedPtr<FJsonValue>>* MachinesArr = nullptr;
	if (Obj->TryGetArrayField(TEXT("machines"), MachinesArr) && MachinesArr)
	{
		OutSnapshot.Machines.Reserve(MachinesArr->Num());
		for (const TSharedPtr<FJsonValue>& Val : *MachinesArr)
		{
			const TSharedPtr<FJsonObject> MObj = Val->AsObject();
			if (!MObj.IsValid())
			{
				continue;
			}
			FFactoryMachineTelemetry M;
			M.Id = GetStringField(MObj, TEXT("id"));
			M.Name = GetStringField(MObj, TEXT("name"), M.Id);
			M.Zone = GetStringField(MObj, TEXT("zone"), TEXT("Bay"));
			M.Type = GetStringField(MObj, TEXT("type"), TEXT("MACHINE"));
			M.X = GetFloatField(MObj, TEXT("x"));
			M.Y = GetFloatField(MObj, TEXT("y"));
			M.TempC = GetFloatField(MObj, TEXT("temp_c"), 60.f);
			M.TargetTempC = GetFloatField(MObj, TEXT("target_temp_c"), 60.f);
			M.PowerKW = GetFloatField(MObj, TEXT("power_kw"), 18.f);
			M.ThroughputUPM = GetFloatField(MObj, TEXT("throughput_upm"));
			M.VibrationMMS = GetFloatField(MObj, TEXT("vibration_mms"), 1.2f);
			M.State = ParseMachineState(GetStringField(MObj, TEXT("state"), TEXT("OK")));
			M.AnomalyScore = GetFloatField(MObj, TEXT("anomaly_score"));
			M.TempSlopeCPS = GetFloatField(MObj, TEXT("temp_slope_cps"));
			M.EtaOverheatSec = GetFloatField(MObj, TEXT("eta_overheat_sec"), -1.f);
			M.bAnomalyFlag = GetBoolField(MObj, TEXT("anomaly_flag"));
			M.Cause = GetStringField(MObj, TEXT("cause"), TEXT("Nominal"));
			OutSnapshot.Machines.Add(MoveTemp(M));
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* AGVsArr = nullptr;
	if (Obj->TryGetArrayField(TEXT("agvs"), AGVsArr) && AGVsArr)
	{
		OutSnapshot.AGVs.Reserve(AGVsArr->Num());
		for (const TSharedPtr<FJsonValue>& Val : *AGVsArr)
		{
			const TSharedPtr<FJsonObject> AObj = Val->AsObject();
			if (!AObj.IsValid())
			{
				continue;
			}
			FFactoryAGVTelemetry A;
			A.Id = GetStringField(AObj, TEXT("id"));
			A.Name = GetStringField(AObj, TEXT("name"), A.Id);
			A.Cargo = GetStringField(AObj, TEXT("cargo"), TEXT("Tote"));
			A.X = GetFloatField(AObj, TEXT("x"));
			A.Y = GetFloatField(AObj, TEXT("y"));
			A.YawDeg = GetFloatField(AObj, TEXT("yaw_deg"));
			A.SpeedMPS = GetFloatField(AObj, TEXT("speed_mps"));
			A.BatteryPct = GetFloatField(AObj, TEXT("battery_pct"), 100.f);
			A.LoadKG = GetFloatField(AObj, TEXT("load_kg"), 100.f);
			A.State = ParseAGVState(GetStringField(AObj, TEXT("state"), TEXT("MOVING")));
			A.WaypointIdx = GetIntField(AObj, TEXT("waypoint_idx"));
			A.NextWaypointIdx = GetIntField(AObj, TEXT("next_waypoint_idx"));
			OutSnapshot.AGVs.Add(MoveTemp(A));
		}
	}

	return OutSnapshot.Machines.Num() > 0;
}

bool FactoryJson::ParseSnapshotString(const FString& JsonString, FFactoryTelemetrySnapshot& OutSnapshot)
{
	TSharedPtr<FJsonObject> RootObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		return false;
	}
	return ParseSnapshotObject(RootObj, OutSnapshot);
}

bool FactoryJson::LoadShiftReplayFile(const FString& FilePath, TArray<FFactoryTelemetrySnapshot>& OutFrames, float& OutSampleHz)
{
	OutFrames.Reset();
	OutSampleHz = 2.f;

	FString RawJson;
	if (!FFileHelper::LoadFileToString(RawJson, *FilePath))
	{
		return false;
	}

	TSharedPtr<FJsonObject> RootObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawJson);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		return false;
	}

	OutSampleHz = FMath::Max(0.5f, GetFloatField(RootObj, TEXT("sample_hz"), 2.f));

	const TArray<TSharedPtr<FJsonValue>>* FramesArr = nullptr;
	if (!RootObj->TryGetArrayField(TEXT("frames"), FramesArr) || !FramesArr)
	{
		return false;
	}

	OutFrames.Reserve(FramesArr->Num());
	for (const TSharedPtr<FJsonValue>& Val : *FramesArr)
	{
		FFactoryTelemetrySnapshot Snap;
		if (ParseSnapshotObject(Val->AsObject(), Snap))
		{
			OutFrames.Add(MoveTemp(Snap));
		}
	}

	return OutFrames.Num() > 0;
}

FLinearColor FactoryJson::GetStateColor(EMachineState State, bool bEarlyWarning)
{
	if (State == EMachineState::FAULT)
	{
		return FLinearColor(1.0f, 0.14f, 0.14f, 1.f); // Crimson
	}
	if (State == EMachineState::WARN && bEarlyWarning)
	{
		return FLinearColor(1.0f, 0.56f, 0.08f, 1.f); // Urgent Amber-Orange
	}
	if (State == EMachineState::WARN)
	{
		return FLinearColor(0.98f, 0.76f, 0.12f, 1.f); // Amber
	}
	return FLinearColor(0.10f, 0.90f, 0.45f, 1.f); // Emerald OK
}

FString FactoryJson::GetStateLabel(EMachineState State, bool bEarlyWarning)
{
	if (State == EMachineState::FAULT)
	{
		return TEXT("FAULT");
	}
	if (State == EMachineState::WARN && bEarlyWarning)
	{
		return TEXT("PRE-FAULT");
	}
	if (State == EMachineState::WARN)
	{
		return TEXT("WARN");
	}
	return TEXT("OK");
}

FLinearColor FactoryJson::GetAGVStateColor(EAGVState State)
{
	switch (State)
	{
	case EAGVState::Charging: return FLinearColor(0.20f, 0.62f, 1.0f, 1.f);
	case EAGVState::Waiting:  return FLinearColor(0.95f, 0.78f, 0.15f, 1.f);
	case EAGVState::Warn:     return FLinearColor(1.0f, 0.30f, 0.16f, 1.f);
	default:                  return FLinearColor(0.10f, 0.92f, 0.76f, 1.f);
	}
}

FString FactoryJson::GetAGVStateLabel(EAGVState State)
{
	switch (State)
	{
	case EAGVState::Charging: return TEXT("CHARGING");
	case EAGVState::Waiting:  return TEXT("WAITING");
	case EAGVState::Warn:     return TEXT("SLOWDOWN");
	default:                  return TEXT("MOVING");
	}
}

FString FactoryJson::GetHeatmapModeLabel(EHeatmapMode Mode)
{
	switch (Mode)
	{
	case EHeatmapMode::Thermal: return TEXT("THERMAL");
	case EHeatmapMode::Power:   return TEXT("POWER");
	case EHeatmapMode::Risk:    return TEXT("RISK");
	default:                    return TEXT("OFF");
	}
}
