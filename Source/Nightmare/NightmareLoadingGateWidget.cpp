// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareLoadingGateWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"

#include "NightmareGothicFonts.h"
#include "NightmareGothicStyle.h"

namespace NightmareLoadingGatePrivate
{
	static UTextBlock* MakeLabel(UWidgetTree* Tree, const FName& Name,
		const FString& Label, const FSlateFontInfo& Font,
		const FLinearColor& Color)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(), Name);
		Text->SetText(FText::FromString(Label));
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetJustification(ETextJustify::Center);
		Text->SetShadowOffset(FVector2D(2.0f, 2.0f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
		// Labels never eat clicks; the veil border underneath does.
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Text;
	}

	static void AddCentered(UVerticalBox* Box, UWidget* Child,
		const FMargin& Padding)
	{
		UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Child);
		BoxSlot->SetHorizontalAlignment(HAlign_Center);
		BoxSlot->SetVerticalAlignment(VAlign_Center);
		BoxSlot->SetPadding(Padding);
	}
}

TSharedRef<SWidget> UNightmareLoadingGateWidget::RebuildWidget()
{
	using namespace NightmareLoadingGatePrivate;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("GateRoot"));
	WidgetTree->RootWidget = Root;

	// The veil: near-opaque black so the half-streamed town and the
	// menu underneath are not visible (or clickable) during warmup.
	UBorder* Veil = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GateVeil"));
	Veil->SetBrush(NightmareGothicStyle::MakeBrush(
		FLinearColor(0.008f, 0.008f, 0.012f, 0.94f),
		FLinearColor::Transparent, 0.0f, 0.0f));
	Veil->SetVisibility(ESlateVisibility::Visible);
	{
		UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Veil);
		CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		CanvasSlot->SetOffsets(FMargin(0.0f));
	}

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("GateColumn"));
	Column->SetVisibility(ESlateVisibility::HitTestInvisible);
	{
		UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Column);
		// Responsive: stretch between 8%-92% width so narrow /
		// windowed PIE viewports never clip the column (PIE
		// 2026-12-25 layout overflow report).
		CanvasSlot->SetAnchors(FAnchors(0.08f, 0.5f, 0.92f, 0.5f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		CanvasSlot->SetSize(FVector2D(0.0f, 260.0f));
		CanvasSlot->SetPosition(FVector2D(0.0f, 0.0f));
	}

	FSlateFontInfo TitleFont = NightmareGothicFonts::TitleFont(64);
	TitleFont.LetterSpacing = 120;
	AddCentered(Column,
		MakeLabel(WidgetTree, TEXT("GateTitle"), TEXT("NIGHTMARE"),
			TitleFont, NightmareGothicStyle::Parchment()),
		FMargin(0.0f, 0.0f, 0.0f, 10.0f));

	// Hairline rule under the title, same grammar as the title screen.
	UBorder* Rule = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GateRule"));
	Rule->SetBrush(NightmareGothicStyle::MakeBrush(
		NightmareGothicStyle::Hairline(),
		FLinearColor::Transparent, 0.0f, 0.0f));
	Rule->SetVisibility(ESlateVisibility::HitTestInvisible);
	{
		UVerticalBoxSlot* BoxSlot = Column->AddChildToVerticalBox(Rule);
		BoxSlot->SetHorizontalAlignment(HAlign_Fill);
		BoxSlot->SetPadding(FMargin(60.0f, 0.0f, 60.0f, 26.0f));
		// 1px-tall rule: squeeze via a fixed-height desired size.
		Rule->SetDesiredSizeScale(FVector2D(1.0f, 0.02f));
	}

	ProgressBar = WidgetTree->ConstructWidget<UProgressBar>(
		UProgressBar::StaticClass(), TEXT("GateProgress"));
	ProgressBar->SetPercent(0.0f);
	ProgressBar->SetIsMarquee(false);
	ProgressBar->SetVisibility(ESlateVisibility::HitTestInvisible);
	{
		FProgressBarStyle Style = ProgressBar->GetWidgetStyle();
		Style.BackgroundImage = NightmareGothicStyle::MakeBrush(
			FLinearColor(0.05f, 0.04f, 0.03f, 0.9f),
			NightmareGothicStyle::BrassDim(), 1.0f, 0.0f);
		Style.FillImage = NightmareGothicStyle::MakeBrush(
			NightmareGothicStyle::BrassBright(),
			FLinearColor::Transparent, 0.0f, 0.0f);
		ProgressBar->SetWidgetStyle(Style);
		UVerticalBoxSlot* BoxSlot = Column->AddChildToVerticalBox(ProgressBar);
		BoxSlot->SetHorizontalAlignment(HAlign_Fill);
		BoxSlot->SetPadding(FMargin(40.0f, 0.0f, 40.0f, 14.0f));
	}

	StatusText = MakeLabel(WidgetTree, TEXT("GateStatus"),
		TEXT("正在喚醒小鎮…"),
		NightmareGothicFonts::ChineseFont(19),
		NightmareGothicStyle::ParchmentDim());
	AddCentered(Column, StatusText, FMargin(0.0f, 0.0f, 0.0f, 2.0f));

	PercentText = MakeLabel(WidgetTree, TEXT("GatePercent"), TEXT("0%"),
		NightmareGothicFonts::SerifFont(16),
		NightmareGothicStyle::Brass());
	AddCentered(Column, PercentText, FMargin(0.0f));

	return Super::RebuildWidget();
}

void UNightmareLoadingGateWidget::SetGateProgress(float Percent,
	const FString& Status)
{
	// Progress never runs backwards on screen, even if a new shader
	// batch appears mid-warmup and the raw fraction dips.
	LastPercent = FMath::Max(LastPercent, FMath::Clamp(Percent, 0.0f, 1.0f));
	if (ProgressBar)
	{
		ProgressBar->SetPercent(LastPercent);
	}
	if (StatusText && !Status.IsEmpty())
	{
		StatusText->SetText(FText::FromString(Status));
	}
	if (PercentText)
	{
		PercentText->SetText(FText::FromString(FString::Printf(
			TEXT("%d%%"), FMath::RoundToInt(LastPercent * 100.0f))));
	}
}
