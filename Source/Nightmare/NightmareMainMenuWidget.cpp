// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateBrush.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicOrnamentWidget.h"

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

	static UButton* MakeMenuButton(UWidgetTree* Tree, const FName& Name, const FString& Label, bool bEnabled, int32 FontSize)
	{
		UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->SetIsEnabled(bEnabled);
		UTextBlock* LabelText = MakeMenuLabel(
			Tree,
			*FString::Printf(TEXT("%s_Label"), *Name.ToString()),
			Label,
			FontSize,
			bEnabled ? FLinearColor(0.85f,0.78f,0.62f,1.0f) : FLinearColor(0.35f,0.3f,0.25f,1.0f));
		Button->AddChild(LabelText);
		auto GothicBrush = [](const FLinearColor& Fill, const FLinearColor& Outline, float Width)
		{
			FSlateBrush Brush;
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.TintColor = FSlateColor(Fill);
			Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(2.0f,2.0f,2.0f,2.0f), FSlateColor(Outline), Width);
			return Brush;
		};
		FButtonStyle Style = Button->GetStyle();
		Style.Normal = GothicBrush(FLinearColor(0.02f,0.015f,0.02f,0.88f), FLinearColor(0.45f,0.34f,0.16f,1.0f), 1.0f);
		Style.Hovered = GothicBrush(FLinearColor(0.10f,0.02f,0.02f,0.95f), FLinearColor(0.72f,0.55f,0.25f,1.0f), 1.5f);
		Style.Pressed = GothicBrush(FLinearColor(0.22f,0.02f,0.02f,1.0f), FLinearColor(0.55f,0.05f,0.05f,1.0f), 1.5f);
		Style.Disabled = GothicBrush(FLinearColor(0.01f,0.01f,0.01f,0.7f), FLinearColor(0.2f,0.16f,0.1f,1.0f), 1.0f);
		Button->SetStyle(Style);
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

	UNightmareGothicOrnamentWidget* Backdrop = WidgetTree->ConstructWidget<UNightmareGothicOrnamentWidget>(
		UNightmareGothicOrnamentWidget::StaticClass(), TEXT("GothicBackdrop"));
	Backdrop->Mode = ENightmareGothicOrnamentMode::MenuBackdrop;
	Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(Backdrop))
	{
		BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		BgSlot->SetOffsets(FMargin(0.0f));
	}

	UScaleBox* ScaleBox = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("MenuScaleBox"));
	ScaleBox->SetStretch(EStretch::ScaleToFit);
	ScaleBox->SetStretchDirection(EStretchDirection::Both);
	if (UCanvasPanelSlot* ScaleSlot = RootCanvas->AddChildToCanvas(ScaleBox))
	{
		ScaleSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		ScaleSlot->SetOffsets(FMargin(0.0f));
	}
	UVerticalBox* MenuColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuColumn"));
	ScaleBox->AddChild(MenuColumn);
	auto AddSized = [this, MenuColumn](UWidget* Child, float Width, float Height, float TopPadding)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		Box->AddChild(Child);
		if (UVerticalBoxSlot* Slot = MenuColumn->AddChildToVerticalBox(Box))
		{
			Slot->SetPadding(FMargin(0.0f, TopPadding, 0.0f, 0.0f));
			Slot->SetHorizontalAlignment(HAlign_Center);
		}
	};

	// B blood-moon medallion crowns the menu column (same symbol as
	// the HUD clock / phase announcement / settlement).
	UNightmareGothicOrnamentWidget* MenuMoon = WidgetTree->ConstructWidget<UNightmareGothicOrnamentWidget>(
		UNightmareGothicOrnamentWidget::StaticClass(), TEXT("MenuMoon"));
	MenuMoon->Mode = ENightmareGothicOrnamentMode::BloodMoon;
	MenuMoon->bBloodMoon = true;
	MenuMoon->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddSized(MenuMoon, 64.0f, 64.0f, 0.0f);

	TitleText = MakeMenuLabel(WidgetTree, TEXT("TitleText"), TEXT("Nightmare"), 96, FLinearColor(0.88f,0.8f,0.64f,1.0f));
	{
		FSlateFontInfo TitleFont = NightmareGothicFonts::TitleFont(84);
		TitleFont.LetterSpacing = 20;
		TitleText->SetFont(TitleFont);
	}
	TitleText->SetJustification(ETextJustify::Center);
	AddSized(TitleText, 800.0f, 108.0f, 4.0f);

	UTextBlock* Subtitle = MakeMenuLabel(WidgetTree, TEXT("Subtitle"), TEXT("SURVIVE THE NIGHT"), 20, FLinearColor(0.62f,0.47f,0.22f,1.0f));
	{
		FSlateFontInfo SubFont = NightmareGothicFonts::SerifFont(20);
		SubFont.LetterSpacing = 420;
		Subtitle->SetFont(SubFont);
	}
	Subtitle->SetJustification(ETextJustify::Center);
	AddSized(Subtitle, 800.0f, 28.0f, 10.0f);

	UNightmareGothicOrnamentWidget* Divider = WidgetTree->ConstructWidget<UNightmareGothicOrnamentWidget>(
		UNightmareGothicOrnamentWidget::StaticClass(), TEXT("TitleDivider"));
	Divider->Mode = ENightmareGothicOrnamentMode::Divider;
	Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddSized(Divider, 560.0f, 22.0f, 2.0f);
	StartButton = MakeMenuButton(WidgetTree, TEXT("StartButton"), TEXT("開始遊戲"), true, 28);
	StartButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleStartClicked);
	AddSized(StartButton, 440.0f, 50.0f, 10.0f);

	MultiplayerButton = MakeMenuButton(WidgetTree, TEXT("MultiplayerButton"), TEXT("多人連線"), true, 28);
	MultiplayerButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleMultiplayerClicked);
	AddSized(MultiplayerButton, 440.0f, 50.0f, 8.0f);

	// NPC companion count row (team cap 4 incl. human players).
	UHorizontalBox* CompanionRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("CompanionRow"));
	AddSized(CompanionRow, 470.0f, 46.0f, 10.0f);

	UButton* MinusButton = MakeMenuButton(WidgetTree, TEXT("CompanionMinusButton"), TEXT("-"), true, 28);
	MinusButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleCompanionMinusClicked);
	USizeBox* MinusBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CompanionMinusBox"));
	MinusBox->SetWidthOverride(64.0f);
	MinusBox->SetHeightOverride(46.0f);
	MinusBox->AddChild(MinusButton);
	if (UHorizontalBoxSlot* MinusSlot = CompanionRow->AddChildToHorizontalBox(MinusBox))
	{
		MinusSlot->SetPadding(FMargin(0.0f, 2.0f));
		MinusSlot->SetVerticalAlignment(VAlign_Center);
	}

	CompanionLabel = MakeMenuLabel(WidgetTree, TEXT("CompanionLabel"), TEXT(""), 18, FLinearColor(0.85f,0.78f,0.62f,1.0f));
	CompanionLabel->SetJustification(ETextJustify::Center);
	if (UHorizontalBoxSlot* LabelSlot = CompanionRow->AddChildToHorizontalBox(CompanionLabel))
	{
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetPadding(FMargin(16.0f, 0.0f));
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	UButton* PlusButton = MakeMenuButton(WidgetTree, TEXT("CompanionPlusButton"), TEXT("+"), true, 28);
	PlusButton->OnClicked.AddDynamic(this, &UNightmareMainMenuWidget::HandleCompanionPlusClicked);
	USizeBox* PlusBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CompanionPlusBox"));
	PlusBox->SetWidthOverride(64.0f);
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
	AddSized(QuitButton, 440.0f, 50.0f, 8.0f);

	// Controls hint in Cinzel (latin only; no new subset glyphs).
	UTextBlock* ControlsHint = MakeMenuLabel(WidgetTree, TEXT("ControlsHint"),
		TEXT("WASD MOVE  SPACE JUMP  SHIFT ROLL  LMB FIRE  RMB RELOAD  E COLLECT  F USE"),
		13, FLinearColor(0.55f, 0.50f, 0.40f, 0.85f));
	{
		FSlateFontInfo HintFont = NightmareGothicFonts::SerifFont(13);
		HintFont.LetterSpacing = 120;
		ControlsHint->SetFont(HintFont);
	}
	ControlsHint->SetJustification(ETextJustify::Center);
	AddSized(ControlsHint, 860.0f, 22.0f, 14.0f);

	return Super::RebuildWidget();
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
			TEXT("NPC 隊友：%d（上限4含真人）"), CompanionCount)));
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
