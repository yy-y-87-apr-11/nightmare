// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareFailPopupWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicStyle.h"
#include "Styling/SlateBrush.h"

namespace NightmareFailPopupWidgetPrivate
{
	// Minimal centred stack (design units): title, hairline, stats,
	// countdown, text buttons -- no panel behind them.

	static void AnchorCenterOffset(UCanvasPanelSlot* Slot, const FVector2D& Size, const FVector2D& Offset)
	{
		Slot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		Slot->SetAlignment(FVector2D(0.5f, 0.5f));
		Slot->SetSize(Size);
		Slot->SetPosition(Offset);
	}

	static UTextBlock* MakeLabel(UWidgetTree* Tree, const FName& Name, int32 FontSize,
		const FLinearColor& Color, int32 LetterSpacing = 0)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = NightmareGothicFonts::ChineseFont(FontSize);
		Font.LetterSpacing = LetterSpacing;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetJustification(ETextJustify::Center);
		Text->SetShadowOffset(FVector2D(2.0f, 2.0f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Text;
	}

	static UButton* MakeGothicButton(UWidgetTree* Tree, const FName& Name, const FString& Label)
	{
		UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		UTextBlock* LabelText = MakeLabel(Tree,
			*FString::Printf(TEXT("%s_Label"), *Name.ToString()), 26,
			FLinearColor(0.85f, 0.78f, 0.62f, 1.0f), 80);
		LabelText->SetText(FText::FromString(Label));
		Button->AddChild(LabelText);
		NightmareGothicStyle::ApplyButtonStyle(Button);
		return Button;
	}
}

TSharedRef<SWidget> UNightmareFailPopupWidget::RebuildWidget()
{
	using namespace NightmareFailPopupWidgetPrivate;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	// Dim the world behind the settlement.
	UBorder* DimBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DimBackground"));
	DimBackground->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.68f)); // scene faintly visible
	if (UCanvasPanelSlot* DimSlot = RootCanvas->AddChildToCanvas(DimBackground))
	{
		DimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		DimSlot->SetOffsets(FMargin(0.0f));
	}

	UBorder* Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SettlementDivider"));
	Divider->SetBrushColor(NightmareGothicStyle::Hairline());
	Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* DividerSlot = RootCanvas->AddChildToCanvas(Divider))
	{
		AnchorCenterOffset(DividerSlot, FVector2D(360.0f, 1.0f), FVector2D(0.0f, -104.0f));
	}

	TitleTextBlock = MakeLabel(WidgetTree, TEXT("TitleText"), 56,
		FLinearColor(0.88f, 0.80f, 0.64f, 1.0f), 120);
	if (UCanvasPanelSlot* TitleSlot = RootCanvas->AddChildToCanvas(TitleTextBlock))
	{
		AnchorCenterOffset(TitleSlot, FVector2D(760.0f, 80.0f), FVector2D(0.0f, -205.0f));
	}

	SubtitleTextBlock = MakeLabel(WidgetTree, TEXT("SubtitleText"), 24,
		FLinearColor(0.72f, 0.55f, 0.30f, 1.0f), 60);
	if (UCanvasPanelSlot* SubtitleSlot = RootCanvas->AddChildToCanvas(SubtitleTextBlock))
	{
		AnchorCenterOffset(SubtitleSlot, FVector2D(680.0f, 36.0f), FVector2D(0.0f, -138.0f));
	}

	// Stats: own wrapped block, two short lines from the controller.
	StatsTextBlock = MakeLabel(WidgetTree, TEXT("StatsText"), 27,
		FLinearColor(0.85f, 0.78f, 0.62f, 1.0f), 40);
	StatsTextBlock->SetAutoWrapText(true);
	if (UCanvasPanelSlot* StatsSlot = RootCanvas->AddChildToCanvas(StatsTextBlock))
	{
		AnchorCenterOffset(StatsSlot, FVector2D(600.0f, 110.0f), FVector2D(0.0f, -28.0f));
	}

	// Countdown as one sentence line; no giant digit to collide.
	CountdownText = MakeLabel(WidgetTree, TEXT("CountdownText"), 22,
		FLinearColor(0.80f, 0.62f, 0.30f, 1.0f), 40);
	if (UCanvasPanelSlot* CountdownSlot = RootCanvas->AddChildToCanvas(CountdownText))
	{
		AnchorCenterOffset(CountdownSlot, FVector2D(560.0f, 34.0f), FVector2D(0.0f, 58.0f));
	}

	ContinueButton = MakeGothicButton(WidgetTree, TEXT("ContinueButton"), TEXT("繼續遊戲"));
	ContinueButton->OnClicked.AddDynamic(this, &UNightmareFailPopupWidget::HandleContinueClicked);
	if (UCanvasPanelSlot* ContinueSlot = RootCanvas->AddChildToCanvas(ContinueButton))
	{
		// Same 184x52 as main-menu buttons so the hover
		// highlight wraps the 4-char label (was 340 wide,
		// PIE 2026-12-26 settlement rectangle too wide).
		AnchorCenterOffset(ContinueSlot, FVector2D(184.0f, 52.0f), FVector2D(0.0f, 140.0f));
	}

	ReturnToMenuButton = MakeGothicButton(WidgetTree, TEXT("ReturnToMenuButton"), TEXT("回到選單"));
	ReturnToMenuButton->OnClicked.AddDynamic(this, &UNightmareFailPopupWidget::HandleReturnToMenuClicked);
	if (UCanvasPanelSlot* ReturnSlot = RootCanvas->AddChildToCanvas(ReturnToMenuButton))
	{
		AnchorCenterOffset(ReturnSlot, FVector2D(184.0f, 52.0f), FVector2D(0.0f, 198.0f));
	}

	ApplyPendingTitle();
	RefreshCountdown(PendingCountdownSeconds);

	return Super::RebuildWidget();
}

void UNightmareFailPopupWidget::ApplyPendingTitle()
{
	if (!TitleTextBlock)
	{
		return;
	}
	TArray<FString> Lines;
	PendingTitle.ToString().ParseIntoArrayLines(Lines, false);
	auto LineAt = [&Lines](int32 Index) -> FString
	{
		return Lines.IsValidIndex(Index) ? Lines[Index].TrimStartAndEnd() : FString();
	};
	TitleTextBlock->SetText(FText::FromString(
		Lines.Num() > 0 ? LineAt(0) : FString(TEXT("體力歸零"))));
	if (SubtitleTextBlock)
	{
		SubtitleTextBlock->SetText(FText::FromString(LineAt(1)));
	}
	if (StatsTextBlock)
	{
		FString Stats;
		for (int32 Index = 2; Index < Lines.Num(); ++Index)
		{
			if (!Stats.IsEmpty())
			{
				Stats += TEXT("\n");
			}
			Stats += LineAt(Index);
		}
		StatsTextBlock->SetText(FText::FromString(Stats));
	}
}

void UNightmareFailPopupWidget::SetTitleText(const FText& InTitle)
{
	PendingTitle = InTitle;
	ApplyPendingTitle();
}

void UNightmareFailPopupWidget::RefreshCountdown(int32 DisplaySeconds)
{
	PendingCountdownSeconds = DisplaySeconds;
	if (CountdownText)
	{
		CountdownText->SetText(FText::FromString(FString::Printf(
			TEXT("%d 秒後自動回到選單"), DisplaySeconds)));
	}
}

void UNightmareFailPopupWidget::HandleContinueClicked()
{
	OnContinueClicked.Broadcast();
}

void UNightmareFailPopupWidget::HandleReturnToMenuClicked()
{
	OnReturnToMenuClicked.Broadcast();
}
