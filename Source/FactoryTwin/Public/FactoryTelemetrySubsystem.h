#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FactoryTwinTypes.h"
#include "FactoryTelemetrySubsystem.generated.h"

class FSocket;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnFactorySnapshotUpdated, const FFactoryTelemetrySnapshot&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnFactoryControlResponse, bool /*bOk*/, const FString& /*Message*/);

/**
 * UFactoryTelemetrySubsystem
 *
 * Bridges the Python telemetry simulator (UDP 127.0.0.1:9005 + HTTP 127.0.0.1:8080)
 * and the pre-recorded shift replay buffer (Tools/telemetry/shift_replay.json)
 * to all 3D factory actors and the Slate operator dashboard.
 */
UCLASS()
class FACTORYTWIN_API UFactoryTelemetrySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableInEditor() const override { return false; }

	// --- Telemetry State ---
	const FFactoryTelemetrySnapshot& GetCurrentSnapshot() const { return CurrentSnapshot; }
	bool HasValidSnapshot() const { return bHasValidSnapshot; }
	bool IsLiveMode() const { return bLiveMode; }
	bool IsLiveStreamActive() const { return bLiveStreamActive; }
	int32 GetPacketsReceived() const { return PacketsReceived; }
	const FString& GetLastControlMessage() const { return LastControlMessage; }
	float GetLastControlMessageAge() const { return LastControlMessageAge; }

	// --- Mode & Replay Controls ---
	void SetLiveMode(bool bInLive);
	void SetReplayPlaying(bool bInPlaying);
	bool IsReplayPlaying() const { return bReplayPlaying; }
	void SetReplaySpeed(float InSpeed);
	float GetReplaySpeed() const { return ReplaySpeed; }
	void ScrubToNormalized(float Alpha);
	void ScrubToFrame(int32 FrameIndex);
	int32 GetReplayFrameIndex() const { return ReplayFrameIndex; }
	int32 GetReplayFrameCount() const { return ReplayFrames.Num(); }
	float GetReplayNormalized() const;
	float GetReplayDurationSec() const;
	const TArray<FFactoryEventMarker>& GetEventMarkers() const { return EventMarkers; }

	// --- History (for Slate Sparkline Chart) ---
	const TArray<float>& GetMachineTempHistory(const FString& MachineId) const;
	const TArray<float>& GetMachineAnomalyHistory(const FString& MachineId) const;

	// --- Two-Way HTTP Control to Python Simulator ---
	void SendControlAction(const FString& Action, const FString& MachineId = FString());

	FOnFactorySnapshotUpdated OnSnapshotUpdated;
	FOnFactoryControlResponse OnControlResponse;

private:
	void OpenUdpSocket();
	void CloseUdpSocket();
	void PollUdpSocket();
	void LoadDefaultReplay();
	void RebuildEventMarkers();
	void PushSnapshot(const FFactoryTelemetrySnapshot& Snap, bool bRecordHistory);
	void RebuildHistoryUpToFrame(int32 FrameIndex);

	FSocket* UdpSocket = nullptr;
	int32 UdpPort = 9005;
	FString HttpControlUrl = TEXT("http://127.0.0.1:8080/api/control");

	FFactoryTelemetrySnapshot CurrentSnapshot;
	bool bHasValidSnapshot = false;
	bool bLiveMode = true;
	bool bLiveStreamActive = false;
	double LastUdpPacketTime = -100.0;
	int32 PacketsReceived = 0;

	// Replay playback state
	TArray<FFactoryTelemetrySnapshot> ReplayFrames;
	TArray<FFactoryEventMarker> EventMarkers;
	float ReplaySampleHz = 2.f;
	float ReplayPlayheadSec = 0.f;
	int32 ReplayFrameIndex = 0;
	bool bReplayPlaying = true;
	float ReplaySpeed = 2.f;

	// Per-machine rolling history (up to 90 samples for crisp sparklines)
	static constexpr int32 MaxHistorySamples = 90;
	TMap<FString, TArray<float>> TempHistory;
	TMap<FString, TArray<float>> AnomalyHistory;
	TArray<float> EmptyHistory;

	FString LastControlMessage;
	float LastControlMessageAge = 99.f;
	float AutoFallbackCooldown = 1.6f;
	bool bUserForcedLive = false;
};
