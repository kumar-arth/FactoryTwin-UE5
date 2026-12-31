#include "FactoryTwinManager.h"
#include "FactoryAGVActor.h"
#include "FactoryHeatmapActor.h"
#include "FactoryMachineActor.h"
#include "FactoryTelemetrySubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AFactoryTwinManager::AFactoryTwinManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AFactoryTwinManager::BeginPlay()
{
	Super::BeginPlay();

	EnsureSceneActors();

	if (UWorld* World = GetWorld())
	{
		TelemetrySub = World->GetSubsystem<UFactoryTelemetrySubsystem>();
		if (TelemetrySub)
		{
			SnapshotHandle = TelemetrySub->OnSnapshotUpdated.AddUObject(this, &AFactoryTwinManager::HandleSnapshot);
			if (TelemetrySub->HasValidSnapshot())
			{
				HandleSnapshot(TelemetrySub->GetCurrentSnapshot());
			}
		}
	}

	SelectEntity(SelectedEntityId);
}

void AFactoryTwinManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (TelemetrySub && SnapshotHandle.IsValid())
	{
		TelemetrySub->OnSnapshotUpdated.Remove(SnapshotHandle);
		SnapshotHandle.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void AFactoryTwinManager::EnsureSceneActors()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Reuse any actors already placed in the level
	for (TActorIterator<AFactoryMachineActor> It(World); It; ++It)
	{
		MachineActors.Add(It->GetMachineId(), *It);
	}
	for (TActorIterator<AFactoryAGVActor> It(World); It; ++It)
	{
		AGVActors.Add(It->GetAGVId(), *It);
	}
	for (TActorIterator<AFactoryHeatmapActor> It(World); It; ++It)
	{
		HeatmapActor = *It;
		break;
	}

	// Spawn default 4 industrial machines if not present
	struct FMachineDef { const TCHAR* Id; const TCHAR* Name; const TCHAR* Type; FVector Loc; };
	const FMachineDef MachineDefs[] = {
		{ TEXT("MCH-01"), TEXT("CNC Mill 01"),        TEXT("CNC"),    FVector(-1200.f, 650.f, 0.f) },
		{ TEXT("MCH-02"), TEXT("Robotic Welder 02"),  TEXT("ROBOT"),  FVector(-400.f,  650.f, 0.f) },
		{ TEXT("MCH-03"), TEXT("Thermal Press 03"),   TEXT("PRESS"),  FVector(400.f,   650.f, 0.f) },
		{ TEXT("MCH-04"), TEXT("Assembly Gantry 04"), TEXT("GANTRY"), FVector(1200.f,  650.f, 0.f) },
	};

	for (const FMachineDef& Def : MachineDefs)
	{
		if (!MachineActors.Contains(Def.Id))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AFactoryMachineActor* M = World->SpawnActor<AFactoryMachineActor>(AFactoryMachineActor::StaticClass(), Def.Loc, FRotator::ZeroRotator, Params);
			if (M)
			{
				M->InitializeMachine(Def.Id, Def.Name, Def.Type);
				M->SetActorLabel(Def.Id);
				MachineActors.Add(Def.Id, M);
			}
		}
	}

	// Spawn default 4 AGV carts if not present
	struct FAGVDef { const TCHAR* Id; const TCHAR* Name; FVector Loc; float Yaw; };
	const FAGVDef AGVDefs[] = {
		{ TEXT("AGV-01"), TEXT("Carrier Alpha"), FVector(-950.f,  220.f, 0.f), 0.f },
		{ TEXT("AGV-02"), TEXT("Carrier Beta"),  FVector(300.f,   -20.f, 0.f), 180.f },
		{ TEXT("AGV-03"), TEXT("Carrier Gamma"), FVector(-400.f,  -10.f, 0.f), 90.f },
		{ TEXT("AGV-04"), TEXT("Carrier Delta"), FVector(735.f,   220.f, 0.f), 180.f },
	};

	for (const FAGVDef& Def : AGVDefs)
	{
		if (!AGVActors.Contains(Def.Id))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AFactoryAGVActor* A = World->SpawnActor<AFactoryAGVActor>(AFactoryAGVActor::StaticClass(), Def.Loc, FRotator(0.f, Def.Yaw, 0.f), Params);
			if (A)
			{
				A->InitializeAGV(Def.Id, Def.Name, Def.Loc, Def.Yaw);
				A->SetActorLabel(Def.Id);
				AGVActors.Add(Def.Id, A);
			}
		}
	}

	// Spawn dynamic floor heatmap overlay just above floor Z=0
	if (!HeatmapActor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		HeatmapActor = World->SpawnActor<AFactoryHeatmapActor>(AFactoryHeatmapActor::StaticClass(), FVector(0.f, 0.f, 2.2f), FRotator::ZeroRotator, Params);
		if (HeatmapActor)
		{
			HeatmapActor->SetActorLabel(TEXT("ZoneHeatmapOverlay"));
			HeatmapActor->SetMode(EHeatmapMode::Thermal);
		}
	}
}

void AFactoryTwinManager::HandleSnapshot(const FFactoryTelemetrySnapshot& Snapshot)
{
	for (const FFactoryMachineTelemetry& M : Snapshot.Machines)
	{
		if (TObjectPtr<AFactoryMachineActor>* Found = MachineActors.Find(M.Id))
		{
			(*Found)->ApplyTelemetry(M);
		}
	}

	for (const FFactoryAGVTelemetry& A : Snapshot.AGVs)
	{
		if (TObjectPtr<AFactoryAGVActor>* Found = AGVActors.Find(A.Id))
		{
			(*Found)->ApplyTelemetry(A);
		}
	}

	if (HeatmapActor)
	{
		HeatmapActor->UpdateFromSnapshot(Snapshot);
	}
}

void AFactoryTwinManager::SelectEntity(const FString& EntityId)
{
	SelectedEntityId = EntityId;
	for (const auto& Pair : MachineActors)
	{
		if (Pair.Value)
		{
			Pair.Value->SetSelected(Pair.Key == EntityId);
		}
	}
	for (const auto& Pair : AGVActors)
	{
		if (Pair.Value)
		{
			Pair.Value->SetSelected(Pair.Key == EntityId);
		}
	}
	OnSelectionChanged.Broadcast(SelectedEntityId);
}

FVector AFactoryTwinManager::GetEntityWorldLocation(const FString& EntityId) const
{
	if (const TObjectPtr<AFactoryMachineActor>* M = MachineActors.Find(EntityId))
	{
		if (*M)
		{
			return (*M)->GetActorLocation() + FVector(0.f, 0.f, 120.f);
		}
	}
	if (const TObjectPtr<AFactoryAGVActor>* A = AGVActors.Find(EntityId))
	{
		if (*A)
		{
			return (*A)->GetActorLocation() + FVector(0.f, 0.f, 40.f);
		}
	}
	return FVector::ZeroVector;
}

void AFactoryTwinManager::SetHeatmapMode(EHeatmapMode Mode)
{
	if (HeatmapActor)
	{
		HeatmapActor->SetMode(Mode);
		if (TelemetrySub && TelemetrySub->HasValidSnapshot())
		{
			HeatmapActor->UpdateFromSnapshot(TelemetrySub->GetCurrentSnapshot());
		}
	}
}

EHeatmapMode AFactoryTwinManager::GetHeatmapMode() const
{
	return HeatmapActor ? HeatmapActor->GetMode() : EHeatmapMode::Off;
}
