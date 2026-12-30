// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmarePauseMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicStyle.h"

namespace NightmarePauseMenuWidgetPrivate
{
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

TSharedRef<SWidget> UNightmarePauseMenuWidget::RebuildWidget()
{
	using namespace NightmarePauseMenuWidgetPrivate;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}
	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	UBorder* DimBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DimBackground"));
	DimBackground->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.62f));
	if (UCanvasPanelSlot* DimSlot = RootCanvas->AddChildToCanvas(DimBackground))
	{
		DimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		DimSlot->SetOffsets(FMargin(0.0f));
	}

	TitleText = MakeLabel(WidgetTree, TEXT("PauseTitle"), 44,
		FLinearColor(0.88f, 0.80f, 0.64f, 1.0f), 160);
	TitleText->SetFont(NightmareGothicFonts::SerifFont(44));
	TitleText->SetText(FText::FromString(TEXT("PAUSED")));
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(TitleText))
	{
		AnchorCenterOffset(CanvasSlot, FVector2D(420.0f, 64.0f), FVector2D(0.0f, -150.0f));
	}

	UBorder* Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseDivider"));
	Divider->SetBrushColor(NightmareGothicStyle::Hairline());
	Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Divider))
	{
		AnchorCenterOffset(CanvasSlot, FVector2D(300.0f, 1.0f), FVector2D(0.0f, -104.0f));
	}

	ConfirmText = MakeLabel(WidgetTree, TEXT("LeaveConfirmText"), 24,
		FLinearColor(0.85f, 0.78f, 0.62f, 1.0f), 40);
	ConfirmText->SetText(FText::FromString(TEXT("確認離開回主選單")));
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(ConfirmText))
	{
		AnchorCenterOffset(CanvasSlot, FVector2D(560.0f, 40.0f), FVector2D(0.0f, -52.0f));
	}

	// Same footprint family as main-menu / settlement buttons so the
	// hover highlight wraps the label (PIE 2026-12-26 lesson).
	ContinueButton = MakeGothicButton(WidgetTree, TEXT("PauseContinueButton"), TEXT("繼續遊戲"));
	ContinueButton->OnClicked.AddDynamic(this, &UNightmarePauseMenuWidget::HandleContinueClicked);
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(ContinueButton))
	{ AnchorCenterOffset(CanvasSlot, FVector2D(220.0f, 52.0f), FVector2D(0.0f, -52.0f)); }
	LeaveButton = MakeGothicButton(WidgetTree, TEXT("PauseLeaveButton"), TEXT("離開回主選單"));
	LeaveButton->OnClicked.AddDynamic(this, &UNightmarePauseMenuWidget::HandleLeaveClicked);
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(LeaveButton))
	{ AnchorCenterOffset(CanvasSlot, FVector2D(220.0f, 52.0f), FVector2D(0.0f, 14.0f)); }
	QuitButton = MakeGothicButton(WidgetTree, TEXT("PauseQuitButton"), TEXT("結束遊戲"));
	QuitButton->OnClicked.AddDynamic(this, &UNightmarePauseMenuWidget::HandleQuitClicked);
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(QuitButton))
	{ AnchorCenterOffset(CanvasSlot, FVector2D(220.0f, 52.0f), FVector2D(0.0f, 80.0f)); }
	ConfirmLeaveButton = MakeGothicButton(WidgetTree, TEXT("PauseConfirmLeaveButton"), TEXT("確認離開"));
	ConfirmLeaveButton->OnClicked.AddDynamic(this, &UNightmarePauseMenuWidget::HandleConfirmLeaveClicked);
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(ConfirmLeaveButton))
	{ AnchorCenterOffset(CanvasSlot, FVector2D(220.0f, 52.0f), FVector2D(0.0f, 14.0f)); }
	CancelLeaveButton = MakeGothicButton(WidgetTree, TEXT("PauseCancelLeaveButton"), TEXT("返回"));
	CancelLeaveButton->OnClicked.AddDynamic(this, &UNightmarePauseMenuWidget::HandleCancelLeaveClicked);
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(CancelLeaveButton))
	{ AnchorCenterOffset(CanvasSlot, FVector2D(220.0f, 52.0f), FVector2D(0.0f, 80.0f)); }

	SetConfirmingLeave(bConfirmingLeave);
	return Super::RebuildWidget();
}

void UNightmarePauseMenuWidget::SetConfirmingLeave(bool bConfirming)
{
	bConfirmingLeave = bConfirming;
	auto Show = [](UWidget* Widget, bool bVisible)
	{
		if (Widget)
		{
			Widget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
	};
	Show(ConfirmText, bConfirming);
	Show(ContinueButton, !bConfirming);
	Show(LeaveButton, !bConfirming);
	Show(QuitButton, !bConfirming);
	Show(ConfirmLeaveButton, bConfirming);
	Show(CancelLeaveButton, bConfirming);
}

void UNightmarePauseMenuWidget::ResetToActions()
{
	SetConfirmingLeave(false);
}

FReply UNightmarePauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		// ESC inside the menu: cancel the confirm first, else continue.
		// The controller's key poll is suppressed while the menu is
		// open, so this is the only ESC path here.
		if (bConfirmingLeave)
		{
			SetConfirmingLeave(false);
		}
		else
		{
			OnContinueClicked.Broadcast();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UNightmarePauseMenuWidget::HandleContinueClicked() { OnContinueClicked.Broadcast(); }
void UNightmarePauseMenuWidget::HandleLeaveClicked() { SetConfirmingLeave(true); }
void UNightmarePauseMenuWidget::HandleConfirmLeaveClicked() { OnLeaveConfirmed.Broadcast(); }
void UNightmarePauseMenuWidget::HandleCancelLeaveClicked() { SetConfirmingLeave(false); }
void UNightmarePauseMenuWidget::HandleQuitClicked() { OnQuitClicked.Broadcast(); }
