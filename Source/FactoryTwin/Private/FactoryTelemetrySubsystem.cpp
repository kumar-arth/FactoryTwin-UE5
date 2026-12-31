#include "FactoryTelemetrySubsystem.h"
#include "Common/UdpSocketBuilder.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/Paths.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

void UFactoryTelemetrySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Only bind the live UDP socket in actual game/PIE worlds so editor preview worlds
	// never steal incoming packets from the running simulation.
	UWorld* World = GetWorld();
	const bool bIsGameWorld = World && World->IsGameWorld();
	if (bIsGameWorld)
	{
		OpenUdpSocket();
	}
	LoadDefaultReplay();

	// Start in replay seamlessly until live UDP packets arrive so the viewport is alive immediately
	if (ReplayFrames.Num() > 0)
	{
		bLiveMode = false;
		ReplayFrameIndex = 0;
		ReplayPlayheadSec = 0.f;
		bReplayPlaying = true;
		RebuildHistoryUpToFrame(0);
		PushSnapshot(ReplayFrames[0], false);
	}
}

void UFactoryTelemetrySubsystem::Deinitialize()
{
	CloseUdpSocket();
	Super::Deinitialize();
}

TStatId UFactoryTelemetrySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UFactoryTelemetrySubsystem, STATGROUP_Tickables);
}

void UFactoryTelemetrySubsystem::OpenUdpSocket()
{
	CloseUdpSocket();

	FIPv4Endpoint Endpoint(FIPv4Address::InternalLoopback, UdpPort);
	UdpSocket = FUdpSocketBuilder(TEXT("FactoryTwinTelemetryUDP"))
		.AsNonBlocking()
		.AsReusable()
		.BoundToEndpoint(Endpoint)
		.WithReceiveBufferSize(256 * 1024)
		.Build();

	if (UdpSocket)
	{
		UE_LOG(LogTemp, Log, TEXT("[FactoryTwin] Listening for UDP telemetry on 127.0.0.1:%d"), UdpPort);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[FactoryTwin] Failed to bind UDP port %d"), UdpPort);
	}
}

void UFactoryTelemetrySubsystem::CloseUdpSocket()
{
	if (UdpSocket)
	{
		UdpSocket->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(UdpSocket);
		UdpSocket = nullptr;
	}
}

void UFactoryTelemetrySubsystem::LoadDefaultReplay()
{
	const FString ReplayPath = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectDir(), TEXT("Tools/telemetry/shift_replay.json")));

	if (FactoryJson::LoadShiftReplayFile(ReplayPath, ReplayFrames, ReplaySampleHz))
	{
		RebuildEventMarkers();
		UE_LOG(LogTemp, Log, TEXT("[FactoryTwin] Loaded shift replay: %d frames @ %.1f Hz (%s)"),
			ReplayFrames.Num(), ReplaySampleHz, *ReplayPath);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[FactoryTwin] Could not load replay file at %s"), *ReplayPath);
	}
}

void UFactoryTelemetrySubsystem::RebuildEventMarkers()
{
	EventMarkers.Reset();
	if (ReplayFrames.Num() < 2)
	{
		return;
	}

	const float Denom = static_cast<float>(ReplayFrames.Num() - 1);
	for (int32 i = 0; i < ReplayFrames.Num(); ++i)
	{
		const FFactoryTelemetrySnapshot& Snap = ReplayFrames[i];
		if (Snap.FaultCount > 0 && (i % 3 == 0))
		{
			EventMarkers.Add({ i / Denom, EMachineState::FAULT, false });
		}
		else if (Snap.EarlyWarningCount > 0 && (i % 3 == 0))
		{
			EventMarkers.Add({ i / Denom, EMachineState::WARN, true });
		}
		else if (Snap.WarnCount > 0 && (i % 4 == 0))
		{
			EventMarkers.Add({ i / Denom, EMachineState::WARN, false });
		}
	}
}

void UFactoryTelemetrySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	LastControlMessageAge += DeltaTime;

	// Always drain UDP so live stream detection stays instantaneous
	PollUdpSocket();

	const double Now = FPlatformTime::Seconds();
	const bool bWasLiveActive = bLiveStreamActive;
	bLiveStreamActive = (Now - LastUdpPacketTime) < 2.0;

	// Auto-switch into LIVE when Python starts streaming (unless user manually jumped to Replay)
	if (bLiveStreamActive && !bWasLiveActive && !bUserForcedLive)
	{
		bLiveMode = true;
		TempHistory.Reset();
		AnomalyHistory.Reset();
	}

	// If live stream drops out, gracefully inform UI while keeping last snapshot
	if (!bLiveMode && bReplayPlaying && ReplayFrames.Num() > 0)
	{
		ReplayPlayheadSec += DeltaTime * ReplaySpeed;
		const float Duration = GetReplayDurationSec();
		if (Duration > 0.f && ReplayPlayheadSec > Duration)
		{
			ReplayPlayheadSec = FMath::Fmod(ReplayPlayheadSec, Duration);
			TempHistory.Reset();
			AnomalyHistory.Reset();
		}

		const int32 NewIdx = FMath::Clamp(FMath::FloorToInt(ReplayPlayheadSec * ReplaySampleHz), 0, ReplayFrames.Num() - 1);
		if (NewIdx != ReplayFrameIndex)
		{
			ReplayFrameIndex = NewIdx;
			PushSnapshot(ReplayFrames[ReplayFrameIndex], true);
		}
	}
}

void UFactoryTelemetrySubsystem::PollUdpSocket()
{
	if (!UdpSocket)
	{
		return;
	}

	uint32 PendingSize = 0;
	FString LatestJson;
	int32 DrainedCount = 0;

	// Drain socket buffer so UE5 always renders the newest packet (prevents queue lag)
	while (UdpSocket->HasPendingData(PendingSize) && PendingSize > 0 && DrainedCount < 64)
	{
		TArray<uint8> Buffer;
		Buffer.SetNumUninitialized(FMath::Min<uint32>(PendingSize + 1, 65536));
		int32 BytesRead = 0;
		if (UdpSocket->Recv(Buffer.GetData(), Buffer.Num() - 1, BytesRead) && BytesRead > 0)
		{
			Buffer[BytesRead] = 0;
			LatestJson = FString(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Buffer.GetData())));
			PacketsReceived++;
			LastUdpPacketTime = FPlatformTime::Seconds();
			DrainedCount++;
		}
		else
		{
			break;
		}
	}

	if (!LatestJson.IsEmpty() && bLiveMode)
	{
		FFactoryTelemetrySnapshot Snap;
		if (FactoryJson::ParseSnapshotString(LatestJson, Snap))
		{
			PushSnapshot(Snap, true);
		}
	}
}

void UFactoryTelemetrySubsystem::PushSnapshot(const FFactoryTelemetrySnapshot& Snap, bool bRecordHistory)
{
	CurrentSnapshot = Snap;
	bHasValidSnapshot = true;

	if (bRecordHistory)
	{
		for (const FFactoryMachineTelemetry& M : Snap.Machines)
		{
			TArray<float>& TH = TempHistory.FindOrAdd(M.Id);
			TH.Add(M.TempC);
			if (TH.Num() > MaxHistorySamples)
			{
				TH.RemoveAt(0, TH.Num() - MaxHistorySamples);
			}

			TArray<float>& AH = AnomalyHistory.FindOrAdd(M.Id);
			AH.Add(M.AnomalyScore);
			if (AH.Num() > MaxHistorySamples)
			{
				AH.RemoveAt(0, AH.Num() - MaxHistorySamples);
			}
		}
	}

	OnSnapshotUpdated.Broadcast(CurrentSnapshot);
}

void UFactoryTelemetrySubsystem::RebuildHistoryUpToFrame(int32 FrameIndex)
{
	TempHistory.Reset();
	AnomalyHistory.Reset();
	if (ReplayFrames.Num() == 0)
	{
		return;
	}

	const int32 EndIdx = FMath::Clamp(FrameIndex, 0, ReplayFrames.Num() - 1);
	const int32 StartIdx = FMath::Max(0, EndIdx - MaxHistorySamples + 1);
	for (int32 i = StartIdx; i <= EndIdx; ++i)
	{
		for (const FFactoryMachineTelemetry& M : ReplayFrames[i].Machines)
		{
			TempHistory.FindOrAdd(M.Id).Add(M.TempC);
			AnomalyHistory.FindOrAdd(M.Id).Add(M.AnomalyScore);
		}
	}
}

void UFactoryTelemetrySubsystem::SetLiveMode(bool bInLive)
{
	bLiveMode = bInLive;
	bUserForcedLive = !bInLive;
	if (!bLiveMode && ReplayFrames.Num() > 0)
	{
		RebuildHistoryUpToFrame(ReplayFrameIndex);
		PushSnapshot(ReplayFrames[ReplayFrameIndex], false);
	}
}

void UFactoryTelemetrySubsystem::SetReplayPlaying(bool bInPlaying)
{
	bReplayPlaying = bInPlaying;
}

void UFactoryTelemetrySubsystem::SetReplaySpeed(float InSpeed)
{
	ReplaySpeed = FMath::Clamp(InSpeed, 0.25f, 10.f);
}

void UFactoryTelemetrySubsystem::ScrubToNormalized(float Alpha)
{
	if (ReplayFrames.Num() == 0)
	{
		return;
	}
	const int32 Idx = FMath::Clamp(FMath::RoundToInt(Alpha * (ReplayFrames.Num() - 1)), 0, ReplayFrames.Num() - 1);
	ScrubToFrame(Idx);
}

void UFactoryTelemetrySubsystem::ScrubToFrame(int32 FrameIndex)
{
	if (ReplayFrames.Num() == 0)
	{
		return;
	}
	bLiveMode = false;
	bUserForcedLive = true;
	ReplayFrameIndex = FMath::Clamp(FrameIndex, 0, ReplayFrames.Num() - 1);
	ReplayPlayheadSec = ReplayFrameIndex / FMath::Max(0.5f, ReplaySampleHz);
	RebuildHistoryUpToFrame(ReplayFrameIndex);
	PushSnapshot(ReplayFrames[ReplayFrameIndex], false);
}

float UFactoryTelemetrySubsystem::GetReplayNormalized() const
{
	if (ReplayFrames.Num() <= 1)
	{
		return 0.f;
	}
	return static_cast<float>(ReplayFrameIndex) / static_cast<float>(ReplayFrames.Num() - 1);
}

float UFactoryTelemetrySubsystem::GetReplayDurationSec() const
{
	if (ReplayFrames.Num() <= 1)
	{
		return 0.f;
	}
	return static_cast<float>(ReplayFrames.Num() - 1) / FMath::Max(0.5f, ReplaySampleHz);
}

const TArray<float>& UFactoryTelemetrySubsystem::GetMachineTempHistory(const FString& MachineId) const
{
	if (const TArray<float>* Found = TempHistory.Find(MachineId))
	{
		return *Found;
	}
	return EmptyHistory;
}

const TArray<float>& UFactoryTelemetrySubsystem::GetMachineAnomalyHistory(const FString& MachineId) const
{
	if (const TArray<float>* Found = AnomalyHistory.Find(MachineId))
	{
		return *Found;
	}
	return EmptyHistory;
}

void UFactoryTelemetrySubsystem::SendControlAction(const FString& Action, const FString& MachineId)
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("action"), Action);
	if (!MachineId.IsEmpty())
	{
		Body->SetStringField(TEXT("machine_id"), MachineId);
	}

	FString Payload;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Payload);
	FJsonSerializer::Serialize(Body, Writer);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(HttpControlUrl);
	Req->SetVerb(TEXT("POST"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetContentAsString(Payload);
	Req->SetTimeout(3.0f);

	TWeakObjectPtr<UFactoryTelemetrySubsystem> WeakThis(this);
	Req->OnProcessRequestComplete().BindLambda(
		[WeakThis, Action](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnected)
		{
			if (!WeakThis.IsValid())
			{
				return;
			}
			UFactoryTelemetrySubsystem* Self = WeakThis.Get();
			if (bConnected && Response.IsValid() && EHttpResponseCodes::IsOk(Response->GetResponseCode()))
			{
				FString Msg = FString::Printf(TEXT("Sent: %s"), *Action);
				TSharedPtr<FJsonObject> RespObj;
				const TSharedRef<TJsonReader<>> Rdr = TJsonReaderFactory<>::Create(Response->GetContentAsString());
				if (FJsonSerializer::Deserialize(Rdr, RespObj) && RespObj.IsValid())
				{
					RespObj->TryGetStringField(TEXT("message"), Msg);
				}
				Self->LastControlMessage = Msg;
				Self->LastControlMessageAge = 0.f;
				Self->OnControlResponse.Broadcast(true, Msg);
			}
			else
			{
				const FString Err = TEXT("Simulator HTTP offline — run telemetry_sim.py for live two-way control");
				Self->LastControlMessage = Err;
				Self->LastControlMessageAge = 0.f;
				Self->OnControlResponse.Broadcast(false, Err);
			}
		});

	Req->ProcessRequest();
}
