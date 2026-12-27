// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateBrush.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicStyle.h"

namespace NightmareMainMenuWidgetPrivate
{
	static UTextBlock* MakeMenuLabel(UWidgetTree* Tree, const FName& Name, const FString& Label, int32 FontSize, const FLinearColor& Color)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Text->SetText(FText::FromString(Label));
		Text->SetColorAndOpacity(FSlateColor(Color));
		FSlateFontInfo Font = NightmareGothicFonts::ChineseFont(FontSize);
		Font.LetterSpacing = 60;
		Text->SetFont(Font);
		Text->SetShadowOffset(FVector2D(2.0f, 2.0f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
		return Text;
	}

	static UButton* MakeMenuButton(UWidgetTree* Tree, const FName& Name, const FString& Label, bool bEnabled, int32 FontSize, bool bCenterGlyph = false)
	{
		UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->SetIsEnabled(bEnabled);
		UTextBlock* LabelText = MakeMenuLabel(
			Tree,
			*FString::Printf(TEXT("%s_Label"), *Name.ToString()),
			Label,
			FontSize,
			bEnabled ? NightmareGothicStyle::BrassBright() : FLinearColor(0.35f,0.3f,0.25f,1.0f));
		LabelText->SetJustification(bCenterGlyph ? ETextJustify::Center : ETextJustify::Left);
		Button->AddChild(LabelText);
		if (UButtonSlot* BtnSlot = Cast<UButtonSlot>(Button->GetContentSlot()))
		{
			// Single-glyph +/- buttons centre their glyph; text
			// buttons keep a small left inset so the hover bar
			// wraps the label instead of trailing far past it.
			BtnSlot->SetHorizontalAlignment(bCenterGlyph ? HAlign_Center : HAlign_Left);
			BtnSlot->SetVerticalAlignment(VAlign_Center);
			BtnSlot->SetPadding(bCenterGlyph ? FMargin(0.0f, 0.0f, 0.0f, 12.0f) : FMargin(0.0f, 0.0f, 0.0f, 0.0f));
		}
		NightmareGothicStyle::ApplyButtonStyle(Button);
		return Button;
	}

	static void AnchorCenter(UCanvasPanelSlot* Slot, const FVector2D& Size, float CenterYFraction)
	{
		Slot->SetAnchors(FAnchors(0.5f, CenterYFraction, 0.5f, CenterYFraction));
		Slot->SetAlignment(FVector2D(0.5f, 0.5f));
		Slot->SetSize(Size);
		Slot->SetPosition(FVector2D(0.0f, 0.0f));
	}
}

TSharedRef<SWidget> UNightmareMainMenuWidget::RebuildWidget()
{
	using namespace NightmareMainMenuWidgetPrivate;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	// Light dim only: the town scene stays visible behind the title,
	// like a Souls title screen, instead of a painted facade.
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("SceneDim"));
	Backdrop->SetBrushColor(NightmareGothicStyle::SceneDim());
	Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(Backdrop))
	{
		BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		BgSlot->SetOffsets(FMargin(0.0f));
	}

	UScaleBox* ScaleBox = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("MenuScaleBox"));
	ScaleBox->SetStretch(EStretch::ScaleToFit);
	ScaleBox->SetStretchDirection(EStretchDirection::DownOnly); // never upscale past design size
	if (UCanvasPanelSlot* ScaleSlot = RootCanvas->AddChildToCanvas(ScaleBox))
	{
		ScaleSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 1.0f));
		ScaleSlot->SetOffsets(FMargin(0.0f, 0.0f, 920.0f, 0.0f));
	}
	UBorder* OuterPad = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OuterPad"));
	OuterPad->SetBrushColor(FLinearColor::Transparent);
	OuterPad->SetPadding(FMargin(84.0f, 96.0f, 0.0f, 36.0f));
	OuterPad->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ScaleBox->AddChild(OuterPad);
	UVerticalBox* OuterColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("OuterColumn"));
	OuterPad->AddChild(OuterColumn);
	UVerticalBox* MenuColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuColumn"));
	if (UVerticalBoxSlot* ColumnSlot = OuterColumn->AddChildToVerticalBox(MenuColumn))
	{
		ColumnSlot->SetHorizontalAlignment(HAlign_Left);
	}
	auto AddSized = [this, MenuColumn](UWidget* Child, float Width, float Height, float TopPadding)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		Box->AddChild(Child);
		if (UVerticalBoxSlot* Slot = MenuColumn->AddChildToVerticalBox(Box))
		{
			Slot->SetPadding(FMargin(0.0f, TopPadding, 0.0f, 0.0f));
			Slot->SetHorizontalAlignment(HAlign_Left);
		}
	};

	TitleText = MakeMenuLabel(WidgetTree, TEXT("TitleText"), TEXT("NIGHTMARE"), 72, FLinearColor(0.88f,0.8f,0.64f,1.0f));
	{
		FSlateFontInfo TitleFont = NightmareGothicFonts::SerifFont(72);
		TitleFont.LetterSpacing = 220;
		TitleText->SetFont(TitleFont);
	}
	TitleText->SetJustification(ETextJustify::Left);
	AddSized(TitleText, 780.0f, 96.0f, 0.0f);

	UTextBlock* Subtitle = MakeMenuLabel(WidgetTree, TEXT("Subtitle"), TEXT("SURVIVE THE NIGHT"), 20, FLinearColor(0.62f,0.47f,0.22f,1.0f));
	{
		FSlateFontInfo SubFont = NightmareGothicFonts::SerifFont(20);
		SubFont.LetterSpacing = 420;
		Subtitle->SetFont(SubFont);
	}
	Subtitle->SetJustification(ETextJustify::Left);
	AddSized(Subtitle, 560.0f, 28.0f, 8.0f);

	UBorder* Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitleDivider"));
	Divider->SetBrushColor(NightmareGothicStyle::Hairline());
	Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddSized(Divider, 380.0f, 1.0f, 18.0f);
	StartButton = MakeMenuButton(WidgetTree, TEXT("StartButton"), TEXT("開始遊戲"), true, 28);
	StartButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleStartClicked);
	AddSized(StartButton, 184.0f, 52.0f, 64.0f);

	MultiplayerButton = MakeMenuButton(WidgetTree, TEXT("MultiplayerButton"), TEXT("多人連線"), true, 28);
	MultiplayerButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleMultiplayerClicked);
	AddSized(MultiplayerButton, 184.0f, 52.0f, 6.0f);

	// NPC companion count row (team cap 4 incl. human players).
	UHorizontalBox* CompanionRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("CompanionRow"));
	AddSized(CompanionRow, 384.0f, 46.0f, 6.0f);

	UButton* MinusButton = MakeMenuButton(WidgetTree, TEXT("CompanionMinusButton"), TEXT("-"), true, 28, true);
	MinusButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleCompanionMinusClicked);
	USizeBox* MinusBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CompanionMinusBox"));
	MinusBox->SetWidthOverride(40.0f);
	MinusBox->SetHeightOverride(46.0f);
	MinusBox->AddChild(MinusButton);
	if (UHorizontalBoxSlot* MinusSlot = CompanionRow->AddChildToHorizontalBox(MinusBox))
	{
		MinusSlot->SetPadding(FMargin(0.0f, 2.0f));
		MinusSlot->SetVerticalAlignment(VAlign_Center);
	}

	CompanionLabel = MakeMenuLabel(WidgetTree, TEXT("CompanionLabel"), TEXT(""), 19, FLinearColor(0.85f,0.78f,0.62f,1.0f));
	CompanionLabel->SetJustification(ETextJustify::Center);
	{
		// Fixed-width label cell: with an automatic slot the long
		// label pushed the + button out of the row (PIE 2026-12-26).
		// A top-padded border drops the text onto the +/- baseline;
		// a bare TextBlock in the SizeBox sat a line too high.
		UBorder* LabelPad = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CompanionLabelPad"));
		LabelPad->SetBrushColor(FLinearColor::Transparent);
		LabelPad->SetPadding(FMargin(0.0f, 13.0f, 0.0f, 0.0f));
		LabelPad->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		LabelPad->AddChild(CompanionLabel);
		USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CompanionLabelBox"));
		LabelBox->SetWidthOverride(292.0f);
		LabelBox->SetHeightOverride(46.0f);
		LabelBox->AddChild(LabelPad);
		if (UHorizontalBoxSlot* LabelSlot = CompanionRow->AddChildToHorizontalBox(LabelBox))
		{
			LabelSlot->SetPadding(FMargin(6.0f, 0.0f));
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}
	}

	UButton* PlusButton = MakeMenuButton(WidgetTree, TEXT("CompanionPlusButton"), TEXT("+"), true, 28, true);
	PlusButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleCompanionPlusClicked);
	USizeBox* PlusBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CompanionPlusBox"));
	PlusBox->SetWidthOverride(40.0f);
	PlusBox->SetHeightOverride(46.0f);
	PlusBox->AddChild(PlusButton);
	if (UHorizontalBoxSlot* PlusSlot = CompanionRow->AddChildToHorizontalBox(PlusBox))
	{
		PlusSlot->SetPadding(FMargin(0.0f, 2.0f));
		PlusSlot->SetVerticalAlignment(VAlign_Center);
	}
	RefreshCompanionLabel();

	QuitButton = MakeMenuButton(WidgetTree, TEXT("QuitButton"), TEXT("結束遊戲"), true, 28);
	QuitButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleQuitClicked);
	AddSized(QuitButton, 184.0f, 52.0f, 6.0f);

	LobbyLabel = MakeMenuLabel(WidgetTree, TEXT("LobbyLabel"), LobbyStatusText, 19,
		FLinearColor(0.62f, 0.85f, 0.62f, 1.0f));
	LobbyLabel->SetJustification(ETextJustify::Left);
	AddSized(LobbyLabel, 640.0f, 26.0f, 10.0f);

	// Controls hint in Cinzel (latin only; no new subset glyphs).
	UTextBlock* ControlsHint = MakeMenuLabel(WidgetTree, TEXT("ControlsHint"),
		TEXT("WASD MOVE  SPACE JUMP  SHIFT ROLL  LMB FIRE  RMB RELOAD  E COLLECT  1/2/3 USE"),
		13, FLinearColor(0.55f, 0.50f, 0.40f, 0.85f));
	{
		FSlateFontInfo HintFont = NightmareGothicFonts::SerifFont(13);
		HintFont.LetterSpacing = 80;
		ControlsHint->SetFont(HintFont);
	}
	ControlsHint->SetJustification(ETextJustify::Left);
	{
		USizeBox* HintBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ControlsHintBox"));
		HintBox->SetWidthOverride(840.0f);
		HintBox->SetHeightOverride(22.0f);
		HintBox->AddChild(ControlsHint);
		if (UVerticalBoxSlot* HintSlot = OuterColumn->AddChildToVerticalBox(HintBox))
		{
			HintSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
			HintSlot->SetHorizontalAlignment(HAlign_Left);
		}
	}

	return Super::RebuildWidget();
}

void UNightmareMainMenuWidget::SetLobbyStatusText(const FString& Text)
{
	if (LobbyStatusText == Text)
	{
		return;
	}
	LobbyStatusText = Text;
	if (LobbyLabel)
	{
		LobbyLabel->SetText(FText::FromString(Text));
	}
}

void UNightmareMainMenuWidget::HandleStartClicked()
{
	OnStartGameClicked.Broadcast();
}

void UNightmareMainMenuWidget::HandleQuitClicked()
{
	OnQuitGameClicked.Broadcast();
}

void UNightmareMainMenuWidget::HandleMultiplayerClicked()
{
	OnMultiplayerClicked.Broadcast();
}

void UNightmareMainMenuWidget::RefreshCompanionLabel()
{
	if (CompanionLabel)
	{
		CompanionLabel->SetText(FText::FromString(FString::Printf(
			TEXT("NPC隊友 %d（上限4含真人）"), CompanionCount)));
	}
}
void UNightmareMainMenuWidget::HandleCompanionMinusClicked()
{
	CompanionCount = FMath::Clamp(CompanionCount - 1, 0, 3);
	RefreshCompanionLabel();
	OnCompanionCountChanged.Broadcast(CompanionCount);
}
void UNightmareMainMenuWidget::HandleCompanionPlusClicked()
{
	CompanionCount = FMath::Clamp(CompanionCount + 1, 0, 3);
	RefreshCompanionLabel();
	OnCompanionCountChanged.Broadcast(CompanionCount);
}
