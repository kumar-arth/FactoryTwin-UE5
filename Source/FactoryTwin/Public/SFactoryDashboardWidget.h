#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "FactoryTwinTypes.h"

class AFactoryTwinManager;
class AFactoryTwinPlayerController;
class UFactoryTelemetrySubsystem;

/** Vector sparkline chart drawn in pure Slate OnPaint for rolling machine temperature + thresholds. */
class SFactorySparklineWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFactorySparklineWidget) {}
		SLATE_ATTRIBUTE(TArray<float>, Values)
		SLATE_ATTRIBUTE(float, MinValue)
		SLATE_ATTRIBUTE(float, MaxValue)
		SLATE_ATTRIBUTE(float, WarnThreshold)
		SLATE_ATTRIBUTE(float, FaultThreshold)
		SLATE_ATTRIBUTE(FLinearColor, LineColor)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	TAttribute<TArray<float>> Values;
	TAttribute<float> MinValue;
	TAttribute<float> MaxValue;
	TAttribute<float> WarnThreshold;
	TAttribute<float> FaultThreshold;
	TAttribute<FLinearColor> LineColor;
};

/** Draws colored WARN / PRE-FAULT / FAULT event ticks behind the replay timeline scrubber. */
class SFactoryEventStrip : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFactoryEventStrip) {}
		SLATE_ATTRIBUTE(TArray<FFactoryEventMarker>, Markers)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	TAttribute<TArray<FFactoryEventMarker>> Markers;
};

/**
 * Pure C++ Slate Operator Dashboard for FactoryTwin.
 * Displays live KPIs, FPS/draw-call readout, clickable asset list, machine/AGV inspector,
 * predictive overheat alerts, two-way fault controls, heatmap mode toggles, and timeline replay.
 */
class SFactoryDashboardWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFactoryDashboardWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AFactoryTwinManager>, Manager)
		SLATE_ARGUMENT(TWeakObjectPtr<UFactoryTelemetrySubsystem>, Telemetry)
		SLATE_ARGUMENT(TWeakObjectPtr<AFactoryTwinPlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	TSharedRef<SWidget> BuildTopBar();
	TSharedRef<SWidget> BuildKPICard(const FString& Label, TAttribute<FText> ValueAttr, TAttribute<FSlateColor> ColorAttr);
	TSharedRef<SWidget> BuildRightInspector();
	TSharedRef<SWidget> BuildBottomBar();
	TSharedRef<SWidget> BuildMachineRow(const FString& MachineId, const FString& ShortLabel);
	TSharedRef<SWidget> BuildAGVChip(const FString& AGVId);
	TSharedRef<SWidget> BuildModeButton(const FString& Label, EHeatmapMode Mode);
	TSharedRef<SWidget> BuildCameraButton(const FString& Label, int32 PresetIdx);
	TSharedRef<SWidget> BuildSpeedButton(const FString& Label, float SpeedVal);

	const FFactoryMachineTelemetry* FindMachine(const FString& Id) const;
	const FFactoryAGVTelemetry* FindAGV(const FString& Id) const;
	FString GetSelectedId() const;
	bool IsMachineSelected() const;

	TWeakObjectPtr<AFactoryTwinManager> ManagerPtr;
	TWeakObjectPtr<UFactoryTelemetrySubsystem> TelemetryPtr;
	TWeakObjectPtr<AFactoryTwinPlayerController> ControllerPtr;

	float SmoothedFPS = 60.f;
	float SmoothedFrameMs = 16.6f;
	int32 CachedDrawCalls = 0;
	bool bUserScrubbing = false;
};
