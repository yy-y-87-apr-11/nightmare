// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareFailPopupWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicOrnamentWidget.h"
#include "Styling/SlateBrush.h"

namespace NightmareFailPopupWidgetPrivate
{
	// Panel geometry (design units, centred on screen). Every element
	// sits at a fixed offset inside the panel so nothing can drift
	// outside it at any window size.
	constexpr float PanelWidth = 780.0f;
	constexpr float PanelHeight = 600.0f;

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
		auto GothicBrush = [](const FLinearColor& Fill, const FLinearColor& Outline, float Width)
		{
			FSlateBrush Brush;
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.TintColor = FSlateColor(Fill);
			Brush.OutlineSettings = FSlateBrushOutlineSettings(
				FVector4(2.0f, 2.0f, 2.0f, 2.0f), FSlateColor(Outline), Width);
			return Brush;
		};
		FButtonStyle Style = Button->GetStyle();
		Style.Normal = GothicBrush(FLinearColor(0.02f, 0.015f, 0.02f, 0.92f),
			FLinearColor(0.45f, 0.34f, 0.16f, 1.0f), 1.0f);
		Style.Hovered = GothicBrush(FLinearColor(0.12f, 0.02f, 0.02f, 0.97f),
			FLinearColor(0.72f, 0.55f, 0.25f, 1.0f), 1.5f);
		Style.Pressed = GothicBrush(FLinearColor(0.25f, 0.02f, 0.02f, 1.0f),
			FLinearColor(0.55f, 0.05f, 0.05f, 1.0f), 1.5f);
		Button->SetStyle(Style);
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
	DimBackground->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.88f));
	if (UCanvasPanelSlot* DimSlot = RootCanvas->AddChildToCanvas(DimBackground))
	{
		DimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		DimSlot->SetOffsets(FMargin(0.0f));
	}

	// Brass outer frame + dark inner panel (same palette as menu/HUD).
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PanelFrame"));
	Frame->SetBrushColor(FLinearColor(0.45f, 0.34f, 0.16f, 1.0f));
	Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* FrameSlot = RootCanvas->AddChildToCanvas(Frame))
	{
		AnchorCenterOffset(FrameSlot, FVector2D(PanelWidth, PanelHeight), FVector2D::ZeroVector);
	}
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(FLinearColor(0.015f, 0.012f, 0.02f, 0.98f));
	Panel->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Panel))
	{
		AnchorCenterOffset(PanelSlot, FVector2D(PanelWidth - 8.0f, PanelHeight - 8.0f), FVector2D::ZeroVector);
	}

	// Thin inner brass frame so the panel reads as a ledger page, not
	// a flat slab pasted over the menu.
	UBorder* InnerFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PanelInnerFrame"));
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(FLinearColor::Transparent);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(
			FVector4(2.0f, 2.0f, 2.0f, 2.0f),
			FSlateColor(FLinearColor(0.45f, 0.34f, 0.16f, 0.75f)), 1.0f);
		InnerFrame->SetBrush(Brush);
	}
	InnerFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* InnerSlot = RootCanvas->AddChildToCanvas(InnerFrame))
	{
		AnchorCenterOffset(InnerSlot, FVector2D(PanelWidth - 36.0f, PanelHeight - 36.0f), FVector2D::ZeroVector);
	}

	// B blood-moon medallion overlapping the panel top edge: the same
	// symbol that marked phase entries now seals the settlement.
	UNightmareGothicOrnamentWidget* SettlementMoon =
		WidgetTree->ConstructWidget<UNightmareGothicOrnamentWidget>(
			UNightmareGothicOrnamentWidget::StaticClass(), TEXT("SettlementMoon"));
	SettlementMoon->Mode = ENightmareGothicOrnamentMode::BloodMoon;
	SettlementMoon->bBloodMoon = true;
	SettlementMoon->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* MoonSlot = RootCanvas->AddChildToCanvas(SettlementMoon))
	{
		AnchorCenterOffset(MoonSlot, FVector2D(104.0f, 104.0f),
			FVector2D(0.0f, -PanelHeight * 0.5f + 6.0f));
	}

	UNightmareGothicOrnamentWidget* Divider = WidgetTree->ConstructWidget<UNightmareGothicOrnamentWidget>(
		UNightmareGothicOrnamentWidget::StaticClass(), TEXT("SettlementDivider"));
	Divider->Mode = ENightmareGothicOrnamentMode::Divider;
	Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* DividerSlot = RootCanvas->AddChildToCanvas(Divider))
	{
		AnchorCenterOffset(DividerSlot, FVector2D(520.0f, 36.0f), FVector2D(0.0f, -248.0f));
	}

	TitleTextBlock = MakeLabel(WidgetTree, TEXT("TitleText"), 52,
		FLinearColor(0.88f, 0.80f, 0.64f, 1.0f), 120);
	if (UCanvasPanelSlot* TitleSlot = RootCanvas->AddChildToCanvas(TitleTextBlock))
	{
		AnchorCenterOffset(TitleSlot, FVector2D(680.0f, 72.0f), FVector2D(0.0f, -188.0f));
	}

	SubtitleTextBlock = MakeLabel(WidgetTree, TEXT("SubtitleText"), 24,
		FLinearColor(0.72f, 0.55f, 0.30f, 1.0f), 60);
	if (UCanvasPanelSlot* SubtitleSlot = RootCanvas->AddChildToCanvas(SubtitleTextBlock))
	{
		AnchorCenterOffset(SubtitleSlot, FVector2D(680.0f, 36.0f), FVector2D(0.0f, -114.0f));
	}

	// Stats: own wrapped block, two short lines from the controller.
	StatsTextBlock = MakeLabel(WidgetTree, TEXT("StatsText"), 27,
		FLinearColor(0.85f, 0.78f, 0.62f, 1.0f), 40);
	StatsTextBlock->SetAutoWrapText(true);
	if (UCanvasPanelSlot* StatsSlot = RootCanvas->AddChildToCanvas(StatsTextBlock))
	{
		AnchorCenterOffset(StatsSlot, FVector2D(660.0f, 110.0f), FVector2D(0.0f, -18.0f));
	}

	// Countdown as one sentence line; no giant digit to collide.
	CountdownText = MakeLabel(WidgetTree, TEXT("CountdownText"), 22,
		FLinearColor(0.80f, 0.62f, 0.30f, 1.0f), 40);
	if (UCanvasPanelSlot* CountdownSlot = RootCanvas->AddChildToCanvas(CountdownText))
	{
		AnchorCenterOffset(CountdownSlot, FVector2D(560.0f, 34.0f), FVector2D(0.0f, 72.0f));
	}

	ContinueButton = MakeGothicButton(WidgetTree, TEXT("ContinueButton"), TEXT("繼續遊戲"));
	ContinueButton->OnClicked.AddDynamic(this, &UNightmareFailPopupWidget::HandleContinueClicked);
	if (UCanvasPanelSlot* ContinueSlot = RootCanvas->AddChildToCanvas(ContinueButton))
	{
		AnchorCenterOffset(ContinueSlot, FVector2D(270.0f, 60.0f), FVector2D(-155.0f, 168.0f));
	}

	ReturnToMenuButton = MakeGothicButton(WidgetTree, TEXT("ReturnToMenuButton"), TEXT("回到選單"));
	ReturnToMenuButton->OnClicked.AddDynamic(this, &UNightmareFailPopupWidget::HandleReturnToMenuClicked);
	if (UCanvasPanelSlot* ReturnSlot = RootCanvas->AddChildToCanvas(ReturnToMenuButton))
	{
		AnchorCenterOffset(ReturnSlot, FVector2D(270.0f, 60.0f), FVector2D(155.0f, 168.0f));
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
