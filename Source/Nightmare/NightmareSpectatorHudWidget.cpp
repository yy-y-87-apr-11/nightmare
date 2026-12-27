// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareSpectatorHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicStyle.h"

namespace NightmareSpectatorHudPrivate
{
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

	// Top-centre stack below the survivor HUD clock, which stays
	// visible while spectating (teammate bars / toasts / timer all
	// remain; only the dead player's own ledger is hidden).
	static void AnchorTopCenter(UCanvasPanelSlot* CanvasSlot, const FVector2D& Size, float TopOffset)
	{
		CanvasSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		CanvasSlot->SetSize(Size);
		CanvasSlot->SetPosition(FVector2D(0.0f, TopOffset));
	}
}

void UNightmareSpectatorHudWidget::SetStatusText(const FString& InStatus)
{
	PendingStatus = InStatus;
	if (StatusTextBlock)
	{
		StatusTextBlock->SetText(FText::FromString(InStatus));
	}
}

TSharedRef<SWidget> UNightmareSpectatorHudWidget::RebuildWidget()
{
	using namespace NightmareSpectatorHudPrivate;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	UTextBlock* Title = MakeLabel(WidgetTree, TEXT("SpectatorTitle"), 40,
		FLinearColor(0.88f, 0.80f, 0.64f, 1.0f), 160);
	Title->SetText(FText::FromString(TEXT("觀察者模式")));
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Title))
	{
		AnchorTopCenter(CanvasSlot, FVector2D(640.0f, 56.0f), 104.0f);
	}

	UBorder* Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SpectatorDivider"));
	Divider->SetBrushColor(NightmareGothicStyle::Hairline());
	Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Divider))
	{
		AnchorTopCenter(CanvasSlot, FVector2D(360.0f, 1.0f), 166.0f);
	}

	StatusTextBlock = MakeLabel(WidgetTree, TEXT("SpectatorStatus"), 26,
		FLinearColor(0.82f, 0.86f, 0.90f, 1.0f), 40);
	StatusTextBlock->SetText(FText::FromString(PendingStatus));
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(StatusTextBlock))
	{
		AnchorTopCenter(CanvasSlot, FVector2D(640.0f, 38.0f), 176.0f);
	}

	// No controls line: CS-style view-direction flight is familiar
	// enough that a WASD caption only adds clutter (user 2026-12-27).

	return Super::RebuildWidget();
}
