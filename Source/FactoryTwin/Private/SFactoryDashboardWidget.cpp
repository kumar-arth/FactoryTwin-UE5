#include "SFactoryDashboardWidget.h"
#include "FactoryTwinManager.h"
#include "FactoryTwinPlayerController.h"
#include "FactoryTelemetrySubsystem.h"
#include "Rendering/DrawElements.h"
#include "RHIStats.h"
#include "RHI.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace DashboardColors
{
	static const FLinearColor PanelBg(0.028f, 0.042f, 0.064f, 0.94f);
	static const FLinearColor CardBg(0.055f, 0.082f, 0.120f, 0.96f);
	static const FLinearColor AccentBg(0.08f, 0.36f, 0.52f, 0.98f);
	static const FLinearColor BorderLine(0.16f, 0.26f, 0.38f, 0.98f);
	static const FLinearColor TextMain(0.93f, 0.96f, 1.00f, 1.f);
	static const FLinearColor TextMuted(0.60f, 0.71f, 0.82f, 1.f);
	static const FLinearColor GreenOk(0.12f, 0.92f, 0.48f, 1.f);
	static const FLinearColor AmberWarn(1.0f, 0.72f, 0.12f, 1.f);
	static const FLinearColor OrangePre(1.0f, 0.46f, 0.08f, 1.f);
	static const FLinearColor RedFault(1.0f, 0.20f, 0.20f, 1.f);
	static const FLinearColor CyanAccent(0.18f, 0.84f, 1.0f, 1.f);
}

static FSlateFontInfo MakeFont(int32 Size, bool bBold = false)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

static FString FormatMMSS(float Sec)
{
	const int32 Total = FMath::Max(0, FMath::FloorToInt(Sec));
	return FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60);
}

// ============================================================
// SFactorySparklineWidget
// ============================================================

void SFactorySparklineWidget::Construct(const FArguments& InArgs)
{
	Values = InArgs._Values;
	MinValue = InArgs._MinValue;
	MaxValue = InArgs._MaxValue;
	WarnThreshold = InArgs._WarnThreshold;
	FaultThreshold = InArgs._FaultThreshold;
	LineColor = InArgs._LineColor;
}

FVector2D SFactorySparklineWidget::ComputeDesiredSize(float) const
{
	return FVector2D(260.f, 76.f);
}

int32 SFactorySparklineWidget::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

	// Chart background
	FSlateDrawElement::MakeBox(
		OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(),
		WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.025f, 0.038f, 0.058f, 0.96f));
	LayerId++;

	const float MinV = MinValue.Get(45.f);
	const float MaxV = FMath::Max(MinV + 1.f, MaxValue.Get(100.f));
	auto MapY = [&](float V) -> float
	{
		const float Alpha = FMath::Clamp((V - MinV) / (MaxV - MinV), 0.f, 1.f);
		return FMath::Lerp(Size.Y - 6.f, 6.f, Alpha);
	};

	// Threshold lines (WARN & FAULT)
	const float WarnY = MapY(WarnThreshold.Get(76.f));
	const float FaultY = MapY(FaultThreshold.Get(88.f));
	FSlateDrawElement::MakeLines(
		OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(),
		{ FVector2D(0.f, WarnY), FVector2D(Size.X, WarnY) },
		ESlateDrawEffect::None, FLinearColor(1.f, 0.72f, 0.10f, 0.45f), true, 1.0f);
	FSlateDrawElement::MakeLines(
		OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(),
		{ FVector2D(0.f, FaultY), FVector2D(Size.X, FaultY) },
		ESlateDrawEffect::None, FLinearColor(1.f, 0.20f, 0.20f, 0.55f), true, 1.0f);
	LayerId++;

	// Temperature line plot
	const TArray<float> PtsData = Values.Get(TArray<float>());
	if (PtsData.Num() >= 2)
	{
		TArray<FVector2D> Pts;
		Pts.Reserve(PtsData.Num());
		const float StepX = Size.X / static_cast<float>(PtsData.Num() - 1);
		for (int32 i = 0; i < PtsData.Num(); ++i)
		{
			Pts.Add(FVector2D(i * StepX, MapY(PtsData[i])));
		}
		FSlateDrawElement::MakeLines(
			OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(),
			Pts, ESlateDrawEffect::None, LineColor.Get(DashboardColors::CyanAccent), true, 2.0f);
	}

	return LayerId + 1;
}

// ============================================================
// SFactoryEventStrip
// ============================================================

void SFactoryEventStrip::Construct(const FArguments& InArgs)
{
	Markers = InArgs._Markers;
}

FVector2D SFactoryEventStrip::ComputeDesiredSize(float) const
{
	return FVector2D(320.f, 8.f);
}

int32 SFactoryEventStrip::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

	FSlateDrawElement::MakeBox(
		OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(),
		WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.08f, 0.12f, 0.18f, 0.90f));
	LayerId++;

	const TArray<FFactoryEventMarker> List = Markers.Get(TArray<FFactoryEventMarker>());
	for (const FFactoryEventMarker& Ev : List)
	{
		const float X = FMath::Clamp(Ev.NormalizedTime, 0.f, 1.f) * Size.X;
		const FLinearColor Col = FactoryJson::GetStateColor(Ev.Severity, Ev.bIsEarlyWarning);
		FSlateDrawElement::MakeBox(
			OutDrawElements, LayerId,
			AllottedGeometry.ToPaintGeometry(FVector2D(3.f, Size.Y), FSlateLayoutTransform(FVector2D(X - 1.5f, 0.f))),
			WhiteBrush, ESlateDrawEffect::None, FLinearColor(Col.R, Col.G, Col.B, 0.85f));
	}

	return LayerId + 1;
}

// ============================================================
// SFactoryDashboardWidget
// ============================================================

void SFactoryDashboardWidget::Construct(const FArguments& InArgs)
{
	ManagerPtr = InArgs._Manager;
	TelemetryPtr = InArgs._Telemetry;
	ControllerPtr = InArgs._Controller;

	ChildSlot
	[
		SNew(SOverlay)

		// TOP KPI BAR
		+ SOverlay::Slot()
		.VAlign(VAlign_Top)
		.HAlign(HAlign_Fill)
		.Padding(FMargin(14.f, 12.f, 14.f, 0.f))
		[
			BuildTopBar()
		]

		// RIGHT OPERATOR INSPECTOR PANEL
		+ SOverlay::Slot()
		.VAlign(VAlign_Center)
		.HAlign(HAlign_Right)
		.Padding(FMargin(0.f, 76.f, 14.f, 82.f))
		[
			BuildRightInspector()
		]

		// BOTTOM REPLAY / HEATMAP / CAMERA BAR
		+ SOverlay::Slot()
		.VAlign(VAlign_Bottom)
		.HAlign(HAlign_Fill)
		.Padding(FMargin(14.f, 0.f, 14.f, 12.f))
		[
			BuildBottomBar()
		]
	];
}

void SFactoryDashboardWidget::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	if (InDeltaTime > KINDA_SMALL_NUMBER)
	{
		const float InstFPS = 1.f / InDeltaTime;
		const float InstMs = InDeltaTime * 1000.f;
		SmoothedFPS = FMath::Lerp(SmoothedFPS, InstFPS, 0.08f);
		SmoothedFrameMs = FMath::Lerp(SmoothedFrameMs, InstMs, 0.08f);
	}
	CachedDrawCalls = GNumDrawCallsRHI[0];
}

const FFactoryMachineTelemetry* SFactoryDashboardWidget::FindMachine(const FString& Id) const
{
	if (!TelemetryPtr.IsValid() || !TelemetryPtr->HasValidSnapshot())
	{
		return nullptr;
	}
	for (const FFactoryMachineTelemetry& M : TelemetryPtr->GetCurrentSnapshot().Machines)
	{
		if (M.Id == Id)
		{
			return &M;
		}
	}
	return nullptr;
}

const FFactoryAGVTelemetry* SFactoryDashboardWidget::FindAGV(const FString& Id) const
{
	if (!TelemetryPtr.IsValid() || !TelemetryPtr->HasValidSnapshot())
	{
		return nullptr;
	}
	for (const FFactoryAGVTelemetry& A : TelemetryPtr->GetCurrentSnapshot().AGVs)
	{
		if (A.Id == Id)
		{
			return &A;
		}
	}
	return nullptr;
}

FString SFactoryDashboardWidget::GetSelectedId() const
{
	return ManagerPtr.IsValid() ? ManagerPtr->GetSelectedEntityId() : TEXT("MCH-03");
}

bool SFactoryDashboardWidget::IsMachineSelected() const
{
	return GetSelectedId().StartsWith(TEXT("MCH-"));
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildKPICard(
	const FString& Label,
	TAttribute<FText> ValueAttr,
	TAttribute<FSlateColor> ColorAttr)
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
	return SNew(SBorder)
		.BorderImage(WhiteBrush)
		.BorderBackgroundColor(DashboardColors::CardBg)
		.Padding(FMargin(12.f, 6.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(MakeFont(8, true))
				.ColorAndOpacity(DashboardColors::TextMuted)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f, 0.f, 0.f))
			[
				SNew(STextBlock)
				.Text(ValueAttr)
				.Font(MakeFont(15, true))
				.ColorAndOpacity(ColorAttr)
			]
		];
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildTopBar()
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

	return SNew(SBorder)
		.BorderImage(WhiteBrush)
		.BorderBackgroundColor(DashboardColors::BorderLine)
		.Padding(FMargin(1.f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(DashboardColors::PanelBg)
			.Padding(FMargin(14.f, 8.f))
			[
				SNew(SHorizontalBox)

				// Title + Live/Replay status pill
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 16.f, 0.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("FACTORYTWIN")))
						.Font(MakeFont(15, true))
						.ColorAndOpacity(DashboardColors::TextMain)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Text_Lambda([this]()
						{
							if (!TelemetryPtr.IsValid()) return FText::FromString(TEXT("INITIALIZING"));
							if (TelemetryPtr->IsLiveMode() && TelemetryPtr->IsLiveStreamActive())
								return FText::FromString(FString::Printf(TEXT("● LIVE  UDP :9005  (%d pkts)"), TelemetryPtr->GetPacketsReceived()));
							if (TelemetryPtr->IsLiveMode())
								return FText::FromString(TEXT("● WAITING FOR UDP :9005"));
							return FText::FromString(TEXT("● SHIFT REPLAY  (shift_replay.json)"));
						})
						.Font(MakeFont(8, true))
						.ColorAndOpacity_Lambda([this]() -> FSlateColor
						{
							if (TelemetryPtr.IsValid() && TelemetryPtr->IsLiveMode() && TelemetryPtr->IsLiveStreamActive())
								return DashboardColors::GreenOk;
							if (TelemetryPtr.IsValid() && TelemetryPtr->IsLiveMode())
								return DashboardColors::AmberWarn;
							return DashboardColors::CyanAccent;
						})
					]
				]

				// KPI Cards
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(4.f, 0.f))
				[
					BuildKPICard(TEXT("FAULTS"),
						TAttribute<FText>::CreateLambda([this]()
						{
							const int32 V = TelemetryPtr.IsValid() ? TelemetryPtr->GetCurrentSnapshot().FaultCount : 0;
							return FText::AsNumber(V);
						}),
						TAttribute<FSlateColor>::CreateLambda([this]() -> FSlateColor
						{
							return (TelemetryPtr.IsValid() && TelemetryPtr->GetCurrentSnapshot().FaultCount > 0)
								? DashboardColors::RedFault : DashboardColors::GreenOk;
						}))
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(4.f, 0.f))
				[
					BuildKPICard(TEXT("EARLY WARN"),
						TAttribute<FText>::CreateLambda([this]()
						{
							const int32 V = TelemetryPtr.IsValid() ? TelemetryPtr->GetCurrentSnapshot().EarlyWarningCount : 0;
							return FText::AsNumber(V);
						}),
						TAttribute<FSlateColor>::CreateLambda([this]() -> FSlateColor
						{
							return (TelemetryPtr.IsValid() && TelemetryPtr->GetCurrentSnapshot().EarlyWarningCount > 0)
								? DashboardColors::OrangePre : DashboardColors::TextMain;
						}))
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(4.f, 0.f))
				[
					BuildKPICard(TEXT("THROUGHPUT"),
						TAttribute<FText>::CreateLambda([this]()
						{
							const float V = TelemetryPtr.IsValid() ? TelemetryPtr->GetCurrentSnapshot().TotalThroughputUPM : 0.f;
							return FText::FromString(FString::Printf(TEXT("%.1f u/m"), V));
						}),
						DashboardColors::TextMain)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(4.f, 0.f))
				[
					BuildKPICard(TEXT("POWER DRAW"),
						TAttribute<FText>::CreateLambda([this]()
						{
							const float V = TelemetryPtr.IsValid() ? TelemetryPtr->GetCurrentSnapshot().TotalPowerKW : 0.f;
							return FText::FromString(FString::Printf(TEXT("%.1f kW"), V));
						}),
						DashboardColors::CyanAccent)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(4.f, 0.f))
				[
					BuildKPICard(TEXT("AVG TEMP"),
						TAttribute<FText>::CreateLambda([this]()
						{
							const float V = TelemetryPtr.IsValid() ? TelemetryPtr->GetCurrentSnapshot().AvgTempC : 0.f;
							return FText::FromString(FString::Printf(TEXT("%.1f C"), V));
						}),
						DashboardColors::TextMain)
				]

				+ SHorizontalBox::Slot().FillWidth(1.f) [ SNew(SSpacer) ]

				// On-screen Performance Readout (FPS / ms / Draw Calls)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(DashboardColors::CardBg)
					.Padding(FMargin(12.f, 6.f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text_Lambda([this]()
							{
								return FText::FromString(FString::Printf(TEXT("%.0f FPS  |  %.1f ms"), SmoothedFPS, SmoothedFrameMs));
							})
							.Font(MakeFont(11, true))
							.ColorAndOpacity(DashboardColors::GreenOk)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text_Lambda([this]()
							{
								return FText::FromString(FString::Printf(TEXT("DRAW CALLS: %d  |  UE 5.9"), CachedDrawCalls));
							})
							.Font(MakeFont(8, false))
							.ColorAndOpacity(DashboardColors::TextMuted)
						]
					]
				]
			]
		];
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildMachineRow(const FString& MachineId, const FString& ShortLabel)
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
	return SNew(SButton)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(0.f))
		.OnClicked_Lambda([this, MachineId]()
		{
			if (ManagerPtr.IsValid()) ManagerPtr->SelectEntity(MachineId);
			return FReply::Handled();
		})
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor_Lambda([this, MachineId]() -> FSlateColor
			{
				return (GetSelectedId() == MachineId) ? DashboardColors::AccentBg : DashboardColors::CardBg;
			})
			.Padding(FMargin(10.f, 6.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("●")))
					.Font(MakeFont(12, true))
					.ColorAndOpacity_Lambda([this, MachineId]() -> FSlateColor
					{
						if (const FFactoryMachineTelemetry* M = FindMachine(MachineId))
							return FactoryJson::GetStateColor(M->State, M->bAnomalyFlag);
						return DashboardColors::TextMuted;
					})
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(ShortLabel))
					.Font(MakeFont(9, true))
					.ColorAndOpacity(DashboardColors::TextMain)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
				[
					SNew(STextBlock)
					.Text_Lambda([this, MachineId]()
					{
						if (const FFactoryMachineTelemetry* M = FindMachine(MachineId))
							return FText::FromString(FString::Printf(TEXT("%.1f C"), M->TempC));
						return FText::FromString(TEXT("--"));
					})
					.Font(MakeFont(9, true))
					.ColorAndOpacity(DashboardColors::TextMain)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this, MachineId]()
					{
						if (const FFactoryMachineTelemetry* M = FindMachine(MachineId))
							return FText::FromString(FactoryJson::GetStateLabel(M->State, M->bAnomalyFlag));
						return FText::FromString(TEXT("--"));
					})
					.Font(MakeFont(8, true))
					.ColorAndOpacity_Lambda([this, MachineId]() -> FSlateColor
					{
						if (const FFactoryMachineTelemetry* M = FindMachine(MachineId))
							return FactoryJson::GetStateColor(M->State, M->bAnomalyFlag);
						return DashboardColors::TextMuted;
					})
				]
			]
		];
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildAGVChip(const FString& AGVId)
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
	return SNew(SButton)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(FMargin(0.f))
		.OnClicked_Lambda([this, AGVId]()
		{
			if (ManagerPtr.IsValid()) ManagerPtr->SelectEntity(AGVId);
			return FReply::Handled();
		})
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor_Lambda([this, AGVId]() -> FSlateColor
			{
				return (GetSelectedId() == AGVId) ? DashboardColors::AccentBg : DashboardColors::CardBg;
			})
			.Padding(FMargin(8.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 6.f, 0.f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("●")))
					.Font(MakeFont(10, true))
					.ColorAndOpacity_Lambda([this, AGVId]() -> FSlateColor
					{
						if (const FFactoryAGVTelemetry* A = FindAGV(AGVId))
							return FactoryJson::GetAGVStateColor(A->State);
						return DashboardColors::TextMuted;
					})
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(AGVId))
					.Font(MakeFont(8, true))
					.ColorAndOpacity(DashboardColors::TextMain)
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(STextBlock)
					.Text_Lambda([this, AGVId]()
					{
						if (const FFactoryAGVTelemetry* A = FindAGV(AGVId))
							return FText::FromString(FString::Printf(TEXT("%.0f%%"), A->BatteryPct));
						return FText::FromString(TEXT("--"));
					})
					.Font(MakeFont(8, false))
					.ColorAndOpacity(DashboardColors::TextMuted)
				]
			]
		];
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildRightInspector()
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

	return SNew(SBox)
		.WidthOverride(306.f)
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(DashboardColors::BorderLine)
			.Padding(FMargin(1.f))
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(DashboardColors::PanelBg)
				.Padding(FMargin(12.f, 10.f))
				[
					SNew(SVerticalBox)

					// Machine list header
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 5.f))
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("MACHINES (CLICK TO INSPECT)")))
						.Font(MakeFont(8, true))
						.ColorAndOpacity(DashboardColors::TextMuted)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f)) [ BuildMachineRow(TEXT("MCH-01"), TEXT("MCH-01  CNC Mill")) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f)) [ BuildMachineRow(TEXT("MCH-02"), TEXT("MCH-02  Welder")) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f)) [ BuildMachineRow(TEXT("MCH-03"), TEXT("MCH-03  Thermal Press")) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 2.f)) [ BuildMachineRow(TEXT("MCH-04"), TEXT("MCH-04  Gantry")) ]

					// Compact AGV selector grid
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 10.f, 0.f, 4.f))
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("AGV FLEET")))
						.Font(MakeFont(8, true))
						.ColorAndOpacity(DashboardColors::TextMuted)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(0.f, 0.f, 2.f, 2.f)) [ BuildAGVChip(TEXT("AGV-01")) ]
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(2.f, 0.f, 0.f, 2.f)) [ BuildAGVChip(TEXT("AGV-02")) ]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(0.f, 2.f, 2.f, 0.f)) [ BuildAGVChip(TEXT("AGV-03")) ]
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(2.f, 2.f, 0.f, 0.f)) [ BuildAGVChip(TEXT("AGV-04")) ]
					]

					// Selected Entity Details Card (Switches between Machine and AGV)
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 10.f, 0.f, 0.f))
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(DashboardColors::CardBg)
						.Padding(FMargin(10.f, 8.f))
						[
							SNew(SWidgetSwitcher)
							.WidgetIndex_Lambda([this]() { return IsMachineSelected() ? 0 : 1; })

							// [0] Machine Inspector
							+ SWidgetSwitcher::Slot()
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.f)
									[
										SNew(STextBlock)
										.Text_Lambda([this]()
										{
											if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
												return FText::FromString(M->Name);
											return FText::FromString(GetSelectedId());
										})
										.Font(MakeFont(12, true))
										.ColorAndOpacity(DashboardColors::TextMain)
									]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
									[
										SNew(STextBlock)
										.Text_Lambda([this]()
										{
											if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
												return FText::FromString(FactoryJson::GetStateLabel(M->State, M->bAnomalyFlag));
											return FText::FromString(TEXT("--"));
										})
										.Font(MakeFont(9, true))
										.ColorAndOpacity_Lambda([this]() -> FSlateColor
										{
											if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
												return FactoryJson::GetStateColor(M->State, M->bAnomalyFlag);
											return DashboardColors::TextMuted;
										})
									]
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 4.f))
								[
									SNew(STextBlock)
									.Text_Lambda([this]()
									{
										if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
											return FText::FromString(FString::Printf(
												TEXT("Temp: %.1f C   Power: %.1f kW\nVib: %.2f mm/s   Rate: %.1f u/m"),
												M->TempC, M->PowerKW, M->VibrationMMS, M->ThroughputUPM));
										return FText::FromString(TEXT("No telemetry"));
									})
									.Font(MakeFont(9, false))
									.ColorAndOpacity(DashboardColors::TextMain)
								]
								// Anomaly risk bar
								+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 4.f, 0.f, 2.f))
								[
									SNew(STextBlock)
									.Text_Lambda([this]()
									{
										if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
											return FText::FromString(FString::Printf(TEXT("ANOMALY SCORE: %d%%   (%+.2f C/s)"),
												FMath::RoundToInt(M->AnomalyScore * 100.f), M->TempSlopeCPS));
										return FText::FromString(TEXT("ANOMALY SCORE: 0%"));
									})
									.Font(MakeFont(8, true))
									.ColorAndOpacity(DashboardColors::TextMuted)
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(SBox).HeightOverride(8.f)
									[
										SNew(SProgressBar)
										.Percent_Lambda([this]()
										{
											if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
												return M->AnomalyScore;
											return 0.f;
										})
										.FillColorAndOpacity_Lambda([this]() -> FSlateColor
										{
											if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
												return FactoryJson::GetStateColor(M->State, M->bAnomalyFlag);
											return DashboardColors::CyanAccent;
										})
									]
								]
								// Predictive ETA / Root cause
								+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 5.f, 0.f, 6.f))
								[
									SNew(STextBlock)
									.AutoWrapText(true)
									.Text_Lambda([this]()
									{
										if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
											return FText::FromString(M->Cause);
										return FText::FromString(TEXT("Nominal"));
									})
									.Font(MakeFont(8, true))
									.ColorAndOpacity_Lambda([this]() -> FSlateColor
									{
										if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
											return (M->State == EMachineState::OK) ? DashboardColors::GreenOk : FactoryJson::GetStateColor(M->State, M->bAnomalyFlag);
										return DashboardColors::TextMuted;
									})
								]
								// Rolling Temp Sparkline
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(SFactorySparklineWidget)
									.Values_Lambda([this]()
									{
										return TelemetryPtr.IsValid() ? TelemetryPtr->GetMachineTempHistory(GetSelectedId()) : TArray<float>();
									})
									.MinValue(48.f)
									.MaxValue(100.f)
									.WarnThreshold(76.f)
									.FaultThreshold(88.f)
									.LineColor_Lambda([this]()
									{
										if (const FFactoryMachineTelemetry* M = FindMachine(GetSelectedId()))
											return FactoryJson::GetStateColor(M->State, M->bAnomalyFlag);
										return DashboardColors::CyanAccent;
									})
								]
								// Two-way control buttons (HTTP POST to Python simulator)
								+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 8.f, 0.f, 0.f))
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(0.f, 0.f, 3.f, 0.f))
									[
										SNew(SButton)
										.HAlign(HAlign_Center)
										.OnClicked_Lambda([this]()
										{
											if (TelemetryPtr.IsValid()) TelemetryPtr->SendControlAction(TEXT("inject_overheat"), GetSelectedId());
											return FReply::Handled();
										})
										[
											SNew(STextBlock).Text(FText::FromString(TEXT("INJECT HEAT"))).Font(MakeFont(8, true))
										]
									]
									+ SHorizontalBox::Slot().FillWidth(0.7f).Padding(FMargin(2.f, 0.f))
									[
										SNew(SButton)
										.HAlign(HAlign_Center)
										.OnClicked_Lambda([this]()
										{
											if (TelemetryPtr.IsValid()) TelemetryPtr->SendControlAction(TEXT("clear_fault"), GetSelectedId());
											return FReply::Handled();
										})
										[
											SNew(STextBlock).Text(FText::FromString(TEXT("CLEAR"))).Font(MakeFont(8, true))
										]
									]
									+ SHorizontalBox::Slot().FillWidth(0.7f).Padding(FMargin(3.f, 0.f, 0.f, 0.f))
									[
										SNew(SButton)
										.HAlign(HAlign_Center)
										.OnClicked_Lambda([this]()
										{
											if (ControllerPtr.IsValid()) ControllerPtr->FocusOnSelectedEntity();
											return FReply::Handled();
										})
										[
											SNew(STextBlock).Text(FText::FromString(TEXT("FOCUS"))).Font(MakeFont(8, true))
										]
									]
								]
							]

							// [1] AGV Inspector
							+ SWidgetSwitcher::Slot()
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(STextBlock)
									.Text_Lambda([this]()
									{
										if (const FFactoryAGVTelemetry* A = FindAGV(GetSelectedId()))
											return FText::FromString(FString::Printf(TEXT("%s  (%s)"), *A->Id, *A->Name));
										return FText::FromString(GetSelectedId());
									})
									.Font(MakeFont(12, true))
									.ColorAndOpacity(DashboardColors::TextMain)
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 6.f))
								[
									SNew(STextBlock)
									.Text_Lambda([this]()
									{
										if (const FFactoryAGVTelemetry* A = FindAGV(GetSelectedId()))
											return FText::FromString(FString::Printf(
												TEXT("Status: %s\nSpeed: %.2f m/s\nBattery: %.1f%%\nCargo: %s (%.0f kg)\nSegment: WP-%d -> WP-%d"),
												*FactoryJson::GetAGVStateLabel(A->State), A->SpeedMPS, A->BatteryPct, *A->Cargo, A->LoadKG, A->WaypointIdx, A->NextWaypointIdx));
										return FText::FromString(TEXT("No AGV telemetry"));
									})
									.Font(MakeFont(9, false))
									.ColorAndOpacity(DashboardColors::TextMain)
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 6.f, 0.f, 0.f))
								[
									SNew(SButton)
									.HAlign(HAlign_Center)
									.OnClicked_Lambda([this]()
									{
										if (ControllerPtr.IsValid()) ControllerPtr->FocusOnSelectedEntity();
										return FReply::Handled();
									})
									[
										SNew(STextBlock).Text(FText::FromString(TEXT("FOCUS CAMERA ON AGV"))).Font(MakeFont(8, true))
									]
								]
							]
						]
					]

					// Toast message for HTTP control feedback
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 6.f, 0.f, 0.f))
					[
						SNew(STextBlock)
						.AutoWrapText(true)
						.Text_Lambda([this]()
						{
							if (TelemetryPtr.IsValid() && TelemetryPtr->GetLastControlMessageAge() < 5.f)
								return FText::FromString(TelemetryPtr->GetLastControlMessage());
							return FText::FromString(TEXT("Tip: Click any 3D machine/AGV • RMB Orbit • Scroll Zoom"));
						})
						.Font(MakeFont(8, false))
						.ColorAndOpacity(DashboardColors::TextMuted)
					]
				]
			]
		];
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildModeButton(const FString& Label, EHeatmapMode Mode)
{
	return SNew(SButton)
		.ButtonColorAndOpacity_Lambda([this, Mode]() -> FSlateColor
		{
			const bool bActive = ManagerPtr.IsValid() && ManagerPtr->GetHeatmapMode() == Mode;
			return bActive ? DashboardColors::CyanAccent : FLinearColor(0.20f, 0.28f, 0.38f, 1.f);
		})
		.OnClicked_Lambda([this, Mode]()
		{
			if (ManagerPtr.IsValid()) ManagerPtr->SetHeatmapMode(Mode);
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(MakeFont(8, true))
		];
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildCameraButton(const FString& Label, int32 PresetIdx)
{
	return SNew(SButton)
		.OnClicked_Lambda([this, PresetIdx]()
		{
			if (ControllerPtr.IsValid()) ControllerPtr->ApplyCameraPreset(PresetIdx);
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(MakeFont(8, true))
		];
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildSpeedButton(const FString& Label, float SpeedVal)
{
	return SNew(SButton)
		.ButtonColorAndOpacity_Lambda([this, SpeedVal]() -> FSlateColor
		{
			const bool bActive = TelemetryPtr.IsValid() && FMath::IsNearlyEqual(TelemetryPtr->GetReplaySpeed(), SpeedVal, 0.1f);
			return bActive ? DashboardColors::AmberWarn : FLinearColor(0.20f, 0.28f, 0.38f, 1.f);
		})
		.OnClicked_Lambda([this, SpeedVal]()
		{
			if (TelemetryPtr.IsValid()) TelemetryPtr->SetReplaySpeed(SpeedVal);
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(MakeFont(8, true))
		];
}

TSharedRef<SWidget> SFactoryDashboardWidget::BuildBottomBar()
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

	return SNew(SBorder)
		.BorderImage(WhiteBrush)
		.BorderBackgroundColor(DashboardColors::BorderLine)
		.Padding(FMargin(1.f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(DashboardColors::PanelBg)
			.Padding(FMargin(12.f, 8.f))
			[
				SNew(SHorizontalBox)

				// LIVE / REPLAY toggle
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 4.f, 0.f))
				[
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([this]() -> FSlateColor
					{
						return (TelemetryPtr.IsValid() && TelemetryPtr->IsLiveMode())
							? DashboardColors::GreenOk : FLinearColor(0.20f, 0.28f, 0.38f, 1.f);
					})
					.OnClicked_Lambda([this]()
					{
						if (TelemetryPtr.IsValid()) TelemetryPtr->SetLiveMode(true);
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("LIVE"))).Font(MakeFont(8, true))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
				[
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([this]() -> FSlateColor
					{
						return (TelemetryPtr.IsValid() && !TelemetryPtr->IsLiveMode())
							? DashboardColors::CyanAccent : FLinearColor(0.20f, 0.28f, 0.38f, 1.f);
					})
					.OnClicked_Lambda([this]()
					{
						if (TelemetryPtr.IsValid()) TelemetryPtr->SetLiveMode(false);
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("REPLAY"))).Font(MakeFont(8, true))
					]
				]

				// Play / Pause + Speed
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 6.f, 0.f))
				[
					SNew(SButton)
					.OnClicked_Lambda([this]()
					{
						if (TelemetryPtr.IsValid())
						{
							TelemetryPtr->SetLiveMode(false);
							TelemetryPtr->SetReplayPlaying(!TelemetryPtr->IsReplayPlaying());
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Text_Lambda([this]()
						{
							return FText::FromString((TelemetryPtr.IsValid() && TelemetryPtr->IsReplayPlaying()) ? TEXT("PAUSE") : TEXT("PLAY"));
						})
						.Font(MakeFont(8, true))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildSpeedButton(TEXT("1x"), 1.f) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildSpeedButton(TEXT("2x"), 2.f) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f, 12.f, 0.f)) [ BuildSpeedButton(TEXT("5x"), 5.f) ]

				// Timeline Scrubber with Event Markers
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(4.f, 0.f, 4.f, 2.f))
					[
						SNew(SFactoryEventStrip)
						.Markers_Lambda([this]()
						{
							return TelemetryPtr.IsValid() ? TelemetryPtr->GetEventMarkers() : TArray<FFactoryEventMarker>();
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SSlider)
						.Value_Lambda([this]()
						{
							return TelemetryPtr.IsValid() ? TelemetryPtr->GetReplayNormalized() : 0.f;
						})
						.OnValueChanged_Lambda([this](float NewVal)
						{
							if (TelemetryPtr.IsValid()) TelemetryPtr->ScrubToNormalized(NewVal);
						})
					]
				]

				// Timecode
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 14.f, 0.f))
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						if (!TelemetryPtr.IsValid()) return FText::FromString(TEXT("00:00 / 00:00"));
						const float Cur = TelemetryPtr->GetCurrentSnapshot().ShiftSec;
						if (TelemetryPtr->IsLiveMode() && TelemetryPtr->IsLiveStreamActive())
						{
							return FText::FromString(FString::Printf(TEXT("%s LIVE"), *FormatMMSS(Cur)));
						}
						const float Dur = TelemetryPtr->GetReplayDurationSec();
						return FText::FromString(FString::Printf(TEXT("%s / %s"), *FormatMMSS(Cur), *FormatMMSS(Dur)));
					})
					.Font(MakeFont(9, true))
					.ColorAndOpacity(DashboardColors::TextMain)
				]

				// Heatmap Mode Pills
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 4.f, 0.f))
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("HEATMAP:"))).Font(MakeFont(8, true)).ColorAndOpacity(DashboardColors::TextMuted)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildModeButton(TEXT("THERMAL"), EHeatmapMode::Thermal) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildModeButton(TEXT("POWER"), EHeatmapMode::Power) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildModeButton(TEXT("RISK"), EHeatmapMode::Risk) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f, 14.f, 0.f)) [ BuildModeButton(TEXT("OFF"), EHeatmapMode::Off) ]

				// Camera Presets
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 4.f, 0.f))
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("CAM:"))).Font(MakeFont(8, true)).ColorAndOpacity(DashboardColors::TextMuted)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildCameraButton(TEXT("OVERVIEW"), 0) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildCameraButton(TEXT("MACHINES"), 1) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildCameraButton(TEXT("AGVS"), 2) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(1.f, 0.f)) [ BuildCameraButton(TEXT("TOP"), 3) ]
			]
		];
}
