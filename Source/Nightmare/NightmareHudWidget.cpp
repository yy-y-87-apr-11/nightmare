// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "NightmareHudLayout.h"
#include "Styling/SlateBrush.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicOrnamentWidget.h" // ClockMoon member type (moon widget no longer built)
#include "NightmareGothicStyle.h"

UNightmareHudWidget::UNightmareHudWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsFocusable = false;
}

namespace NightmareHudWidgetPrivate
{
	static USizeBox* MakeSizedBox(UWidgetTree* Tree, const FName& Name, float Width, float Height)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), Name);
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		return Box;
	}

	// Gothic palette (original, procedural: no external art/font assets).
	static FLinearColor GothicBrass() { return NightmareGothicStyle::Brass(); }
	static FLinearColor GothicBlood() { return NightmareGothicStyle::Blood(); }
	static FLinearColor GothicParchment() { return NightmareGothicStyle::Parchment(); }
	static FLinearColor GothicMuted() { return NightmareGothicStyle::ParchmentDim(); }

	// Minimal HUD: content floats on the scene with text shadow only.
	// No panel frame ornament behind any cluster; positions/padding
	// (the A+B+C layout) are unchanged.
	static UOverlay* DressPanel(UWidgetTree* Tree, const FName& Name,
		UWidget* Content, const FMargin& ContentPadding)
	{
		UOverlay* Overlay = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), Name);
		if (UOverlaySlot* ContentSlot = Overlay->AddChildToOverlay(Content))
		{
			ContentSlot->SetPadding(ContentPadding);
			ContentSlot->SetHorizontalAlignment(HAlign_Fill);
			ContentSlot->SetVerticalAlignment(VAlign_Fill);
		}
		return Overlay;
	}

	static void ApplyGothicBrush(UBorder* Border, const FLinearColor& Fill,
		const FLinearColor& Outline, float OutlineWidth, float CornerRadius)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(
			FVector4(CornerRadius, CornerRadius, CornerRadius, CornerRadius),
			FSlateColor(Outline), OutlineWidth);
		Border->SetBrush(Brush);
	}

	static UBorder* MakeColorBorder(UWidgetTree* Tree, const FName& Name, const FLinearColor& Color)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		ApplyGothicBrush(Border, Color, FLinearColor::Transparent, 0.0f, 0.0f);
		Border->SetPadding(FMargin(0.0f));
		return Border;
	}

	static UTextBlock* MakeHudText(UWidgetTree* Tree, const FName& Name, int32 FontSize)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Text->SetText(FText::GetEmpty());
		Text->SetJustification(ETextJustify::Center);
		Text->SetShadowOffset(FVector2D(1.0f, 1.0f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.95f));
		Text->SetColorAndOpacity(FSlateColor(GothicParchment()));
		FSlateFontInfo Font = NightmareGothicFonts::ChineseFont(FontSize);
		Font.LetterSpacing = 40;
		Text->SetFont(Font);
		return Text;
	}

	static void AddRowChild(UHorizontalBox* Row, UWidget* Child, const FMargin& Padding, TEnumAsByte<EVerticalAlignment> VAlign)
	{
		if (UHorizontalBoxSlot* Slot = Row->AddChildToHorizontalBox(Child))
		{
			Slot->SetPadding(Padding);
			Slot->SetVerticalAlignment(VAlign);
		}
	}
}

TSharedRef<SWidget> UNightmareHudWidget::RebuildWidget()
{
	using namespace NightmareHudWidgetPrivate;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	InventoryFillBorders.Reset();
	InventoryFrameBorders.Reset();
	InventoryLabelTexts.Reset();
	InventoryGlyphTexts.Reset();
	InventoryNameTexts.Reset();
	StatusIconBorders.Reset();
	StatusGlyphTexts.Reset();
	StatusCaptionTexts.Reset();
	AmmoPipBorders.Reset();
	GrenadeIconBorders.Reset();
	GrenadePipBorders.Reset();
	TeammateRowBorders.Reset();
	TeammateNameTexts.Reset();
	TeammateBars.Reset();

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	// A ledger: bottom-left corner, like a leather hotel register.
	// (Was a top-left cluster under a pointed-arch frame; batch 2
	// moves it down so the fog scene and teammate rows own the left.)
	LedgerBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LedgerBackdrop"));
	ApplyGothicBrush(LedgerBackdrop, FLinearColor::Transparent, FLinearColor::Transparent, 0.0f, 0.0f);
	LedgerBackdrop->SetPadding(FMargin(0.0f));
	LedgerBackdrop->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* ClusterSlot = RootCanvas->AddChildToCanvas(LedgerBackdrop))
	{
		ClusterSlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
		ClusterSlot->SetAlignment(FVector2D(0.0f, 1.0f));
		ClusterSlot->SetPosition(FVector2D(44.0f, -44.0f));
		ClusterSlot->SetAutoSize(true);
	}
	UBorder* ClusterBackdrop = LedgerBackdrop;

	UVerticalBox* Cluster = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Cluster"));
	ClusterBackdrop->AddChild(DressPanel(WidgetTree, TEXT("LedgerDress"), Cluster, FMargin(18.0f, 14.0f)));

	// Hairline rule above the stamina line (no diamonds/frame).
	{
		USizeBox* Rule = MakeSizedBox(WidgetTree, TEXT("OrnRule"), 328.0f, 1.0f);
		UBorder* RuleBorder = MakeColorBorder(WidgetTree, TEXT("OrnRuleBorder"), NightmareGothicStyle::Hairline());
		Rule->AddChild(RuleBorder);
		if (UVerticalBoxSlot* RuleSlot = Cluster->AddChildToVerticalBox(Rule))
		{
			RuleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 7.0f));
		}
	}

	// Continuous stamina (health) bar + numeric label. The old row of
	// 10 coarse pips plus 4 permanently-empty reserved pips read as a
	// broken bar in PIE: full stamina never looked full, and small
	// drains (each pip = 100 stamina) were invisible for ~30s at a time.
	StaminaLabelText = MakeHudText(WidgetTree, TEXT("StaminaLabel"), 15);
	StaminaLabelText->SetJustification(ETextJustify::Left);
	StaminaLabelText->SetText(FText::FromString(TEXT("體力")));
	if (UVerticalBoxSlot* LabelSlot = Cluster->AddChildToVerticalBox(StaminaLabelText))
	{
		LabelSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 3.0f));
	}
	{
		USizeBox* BarBox = MakeSizedBox(WidgetTree, TEXT("StaminaBarBox"), 328.0f, 5.0f);
		StaminaBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("StaminaBar"));
		FProgressBarStyle BarStyle;
		BarStyle.BackgroundImage = FSlateBrush();
		BarStyle.BackgroundImage.DrawAs = ESlateBrushDrawType::RoundedBox;
		BarStyle.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.45f));
		BarStyle.BackgroundImage.OutlineSettings = FSlateBrushOutlineSettings(
			FVector4(0.0f, 0.0f, 0.0f, 0.0f), FSlateColor(FLinearColor::Transparent), 0.0f);
		BarStyle.FillImage = FSlateBrush();
		BarStyle.FillImage.DrawAs = ESlateBrushDrawType::RoundedBox;
		BarStyle.FillImage.TintColor = FSlateColor(FLinearColor::White);
		BarStyle.FillImage.OutlineSettings = FSlateBrushOutlineSettings(
			FVector4(2.0f, 2.0f, 2.0f, 2.0f), FSlateColor(FLinearColor::Transparent), 0.0f);
		StaminaBar->SetWidgetStyle(BarStyle);
		StaminaBar->SetPercent(1.0f);
		StaminaBar->SetFillColorAndOpacity(UNightmareHudLayout::HeadFillColor());
		UOverlay* BarOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("StaminaBarOverlay"));
		BarBox->AddChild(BarOverlay);
		if (UOverlaySlot* BarFillSlot = BarOverlay->AddChildToOverlay(StaminaBar))
		{
			BarFillSlot->SetHorizontalAlignment(HAlign_Fill);
			BarFillSlot->SetVerticalAlignment(VAlign_Fill);
		}
		if (UVerticalBoxSlot* BarSlot = Cluster->AddChildToVerticalBox(BarBox))
		{
			BarSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		}
	}

	UHorizontalBox* InventoryRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("InventoryRow"));
	if (UVerticalBoxSlot* InventoryRowSlot = Cluster->AddChildToVerticalBox(InventoryRow))
	{
		InventoryRowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}

	for (int32 Index = 0; Index < 3; ++Index)
	{
		USizeBox* Box = MakeSizedBox(
			WidgetTree,
			*FString::Printf(TEXT("InvBox_%d"), Index),
			74.0f,
			70.0f);

		UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(
			UOverlay::StaticClass(),
			*FString::Printf(TEXT("InvOverlay_%d"), Index));
		Box->AddChild(Overlay);

		UBorder* Frame = MakeColorBorder(
			WidgetTree,
			*FString::Printf(TEXT("InvFrame_%d"), Index),
			UNightmareHudLayout::InventoryFrameColor(false, Index == 0));
		if (UOverlaySlot* FrameSlot = Overlay->AddChildToOverlay(Frame))
		{
			FrameSlot->SetHorizontalAlignment(HAlign_Fill);
			FrameSlot->SetVerticalAlignment(VAlign_Fill);
		}

		UBorder* Fill = MakeColorBorder(
			WidgetTree,
			*FString::Printf(TEXT("InvFill_%d"), Index),
			UNightmareHudLayout::EmptyInventoryFillColor());
		if (UOverlaySlot* FillSlot = Overlay->AddChildToOverlay(Fill))
		{
			FillSlot->SetPadding(FMargin(2.0f));
			FillSlot->SetHorizontalAlignment(HAlign_Fill);
			FillSlot->SetVerticalAlignment(VAlign_Fill);
		}

		UVerticalBox* SlotStack = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), *FString::Printf(TEXT("InvStack_%d"), Index));
		if (UOverlaySlot* StackSlot = Overlay->AddChildToOverlay(SlotStack))
		{
			// Top-aligned with headroom: glyph+name+label line heights
			// must fit the 64px slot or the short label spills into
			// the selected-item row below (seen in HUD captures).
			StackSlot->SetPadding(FMargin(2.0f, 3.0f, 2.0f, 2.0f));
			StackSlot->SetHorizontalAlignment(HAlign_Fill);
			StackSlot->SetVerticalAlignment(VAlign_Top);
		}
		UTextBlock* GlyphText = MakeHudText(WidgetTree, *FString::Printf(TEXT("InvGlyph_%d"), Index), 18);
		SlotStack->AddChildToVerticalBox(GlyphText);
		InventoryGlyphTexts.Add(GlyphText);
		UTextBlock* NameText = MakeHudText(WidgetTree, *FString::Printf(TEXT("InvName_%d"), Index), 11);
		SlotStack->AddChildToVerticalBox(NameText);
		InventoryNameTexts.Add(NameText);
		UTextBlock* SlotLabel = MakeHudText(WidgetTree, *FString::Printf(TEXT("InvLabel_%d"), Index), 12);
		SlotStack->AddChildToVerticalBox(SlotLabel);
		InventoryLabelTexts.Add(SlotLabel);

		InventoryFrameBorders.Add(Frame);
		InventoryFillBorders.Add(Fill);
		AddRowChild(InventoryRow, Box, FMargin(0.0f, 0.0f, 8.0f, 0.0f), VAlign_Center);
	}

	// Reserved slot (visual only, HUD backlog item): dim ledger cell
	// with a brass diamond; no gameplay behind it yet.
	{
		USizeBox* Box = MakeSizedBox(WidgetTree, TEXT("InvBox_Reserved"), 74.0f, 70.0f);
		UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(
			UOverlay::StaticClass(), TEXT("InvOverlay_Reserved"));
		Box->AddChild(Overlay);
		UBorder* Frame = MakeColorBorder(WidgetTree, TEXT("InvFrame_Reserved"),
			FLinearColor(0.05f, 0.045f, 0.04f, 0.45f));
		ApplyGothicBrush(Frame, FLinearColor::Transparent,
			FLinearColor::Transparent, 0.0f, 0.0f);
		if (UOverlaySlot* FrameSlot = Overlay->AddChildToOverlay(Frame))
		{
			FrameSlot->SetHorizontalAlignment(HAlign_Fill);
			FrameSlot->SetVerticalAlignment(VAlign_Fill);
		}
		UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), TEXT("InvStack_Reserved"));
		if (UOverlaySlot* StackSlot = Overlay->AddChildToOverlay(Stack))
		{
			StackSlot->SetHorizontalAlignment(HAlign_Fill);
			StackSlot->SetVerticalAlignment(VAlign_Center);
		}
		UTextBlock* Glyph = MakeHudText(WidgetTree, TEXT("InvGlyph_Reserved"), 16);
		Glyph->SetText(FText::FromString(TEXT("-")));
		Glyph->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 0.40f, 0.30f, 0.65f)));
		Stack->AddChildToVerticalBox(Glyph);
		UTextBlock* Name = MakeHudText(WidgetTree, TEXT("InvName_Reserved"), 11);
		Name->SetText(FText::FromString(TEXT("留")));
		Name->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 0.40f, 0.30f, 0.65f)));
		Stack->AddChildToVerticalBox(Name);
		AddRowChild(InventoryRow, Box, FMargin(0.0f), VAlign_Center);
	}

	SelectedItemText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SelectedItemText"));
	SelectedItemText->SetText(FText::GetEmpty());
	SelectedItemText->SetShadowOffset(FVector2D(1.0f, 1.0f));
	SelectedItemText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
	{
		FSlateFontInfo SelFont = SelectedItemText->GetFont();
		SelFont.Size = 13;
		SelectedItemText->SetFont(SelFont);
	}
	SelectedItemText->SetAutoWrapText(false);
	SelectedItemText->SetVisibility(ESlateVisibility::Collapsed);
	USizeBox* SelBox = MakeSizedBox(WidgetTree, TEXT("SelectedItemBox"), 328.0f, 22.0f);
	SelBox->AddChild(SelectedItemText);
	if (UVerticalBoxSlot* SelSlot = Cluster->AddChildToVerticalBox(SelBox))
	{
		SelSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 8.0f));
	}

	UHorizontalBox* IconRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("IconRow"));
	if (UVerticalBoxSlot* IconRowSlot = Cluster->AddChildToVerticalBox(IconRow))
	{
		IconRowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
	}

	for (int32 Index = 0; Index < NightmareHudDefaults::StatusIconCount; ++Index)
	{
		USizeBox* Box = MakeSizedBox(
			WidgetTree,
			*FString::Printf(TEXT("IconBox_%d"), Index),
			58.0f,
			50.0f);
		UOverlay* IconOverlay = WidgetTree->ConstructWidget<UOverlay>(
			UOverlay::StaticClass(), *FString::Printf(TEXT("IconOverlay_%d"), Index));
		Box->AddChild(IconOverlay);
		UBorder* Icon = MakeColorBorder(
			WidgetTree,
			*FString::Printf(TEXT("StatusIcon_%d"), Index),
			FLinearColor(0.05f, 0.04f, 0.04f, 0.55f));
		ApplyGothicBrush(Icon, FLinearColor::Transparent, FLinearColor::Transparent, 0.0f, 0.0f);
		if (UOverlaySlot* IconSlot = IconOverlay->AddChildToOverlay(Icon))
		{
			IconSlot->SetHorizontalAlignment(HAlign_Fill);
			IconSlot->SetVerticalAlignment(VAlign_Fill);
		}
		StatusIconBorders.Add(Icon);
		UVerticalBox* IconStack = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), *FString::Printf(TEXT("IconStack_%d"), Index));
		if (UOverlaySlot* IconStackSlot = IconOverlay->AddChildToOverlay(IconStack))
		{
			IconStackSlot->SetHorizontalAlignment(HAlign_Fill);
			IconStackSlot->SetVerticalAlignment(VAlign_Center);
		}
		UTextBlock* GlyphText = MakeHudText(WidgetTree, *FString::Printf(TEXT("StatusGlyph_%d"), Index), 16);
		IconStack->AddChildToVerticalBox(GlyphText);
		StatusGlyphTexts.Add(GlyphText);
		UTextBlock* CaptionText = MakeHudText(WidgetTree, *FString::Printf(TEXT("StatusCaption_%d"), Index), 10);
		IconStack->AddChildToVerticalBox(CaptionText);
		StatusCaptionTexts.Add(CaptionText);
		AddRowChild(IconRow, Box, FMargin(0.0f, 0.0f, 6.0f, 0.0f), VAlign_Center);
	}

	TestModePanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TestModePanel"));
	TestModePanel->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* TestSlot = Cluster->AddChildToVerticalBox(TestModePanel))
	{
		TestSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	}

	TestModeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TestModeText"));
	TestModeText->SetText(FText::GetEmpty());
	TestModeText->SetColorAndOpacity(FSlateColor(FLinearColor(0.82f, 0.82f, 0.82f, 0.9f)));
	FSlateFontInfo TestFont = TestModeText->GetFont();
	TestFont.Size = 13;
	TestModeText->SetFont(TestFont);
	TestModePanel->AddChildToVerticalBox(TestModeText);

	// A teammate ledger: left-middle vertical rows (medallion + name/
	// item pips + thin stamina bar). Collapsed when solo.
	TeammateBackdrop = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("TeammateBackdrop"));
	ApplyGothicBrush(TeammateBackdrop, FLinearColor::Transparent, FLinearColor::Transparent, 0.0f, 0.0f);
	TeammateBackdrop->SetPadding(FMargin(0.0f));
	TeammateBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* MateSlot = RootCanvas->AddChildToCanvas(TeammateBackdrop))
	{
		MateSlot->SetAnchors(FAnchors(0.0f, 0.5f, 0.0f, 0.5f));
		MateSlot->SetAlignment(FVector2D(0.0f, 0.5f));
		MateSlot->SetPosition(FVector2D(64.0f, -30.0f));
		MateSlot->SetAutoSize(true);
	}
	{
		UVerticalBox* MateStack = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), TEXT("TeammateStack"));
		TeammateBackdrop->AddChild(DressPanel(WidgetTree, TEXT("TeammateDress"), MateStack, FMargin(16.0f, 12.0f)));
		for (int32 Index = 0; Index < 3; ++Index)
		{
			UBorder* Row = MakeColorBorder(WidgetTree,
				*FString::Printf(TEXT("TeammateRow_%d"), Index),
				FLinearColor(0.03f, 0.03f, 0.035f, 0.55f));
			ApplyGothicBrush(Row, FLinearColor::Transparent,
				FLinearColor::Transparent, 0.0f, 0.0f);
			Row->SetPadding(FMargin(8.0f, 5.0f));
			Row->SetVisibility(ESlateVisibility::Collapsed);
			if (UVerticalBoxSlot* RowSlot = MateStack->AddChildToVerticalBox(Row))
			{
				RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Index < 2 ? 6.0f : 0.0f));
			}
			TeammateRowBorders.Add(Row);
			UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(
				UHorizontalBox::StaticClass(), *FString::Printf(TEXT("TeammateRowBox_%d"), Index));
			Row->AddChild(RowBox);
			// Medallion: round brass-rimmed disc with the slot number.
			USizeBox* MedalBox = MakeSizedBox(WidgetTree,
				*FString::Printf(TEXT("TeammateMedalBox_%d"), Index), 34.0f, 34.0f);
			UOverlay* MedalOverlay = WidgetTree->ConstructWidget<UOverlay>(
				UOverlay::StaticClass(), *FString::Printf(TEXT("TeammateMedal_%d"), Index));
			MedalBox->AddChild(MedalOverlay);
			UBorder* Medal = MakeColorBorder(WidgetTree,
				*FString::Printf(TEXT("TeammateMedalDisc_%d"), Index),
				FLinearColor(0.16f, 0.05f, 0.05f, 0.95f));
			ApplyGothicBrush(Medal, FLinearColor(0.16f, 0.05f, 0.05f, 0.35f),
				NightmareGothicStyle::BrassDim(), 1.0f, 17.0f);
			if (UOverlaySlot* MedalSlot = MedalOverlay->AddChildToOverlay(Medal))
			{
				MedalSlot->SetHorizontalAlignment(HAlign_Fill);
				MedalSlot->SetVerticalAlignment(VAlign_Fill);
			}
			UTextBlock* MedalNum = MakeHudText(WidgetTree,
				*FString::Printf(TEXT("TeammateMedalNum_%d"), Index), 15);
			MedalNum->SetText(FText::FromString(FString::FromInt(Index + 1)));
			if (UOverlaySlot* NumSlot = MedalOverlay->AddChildToOverlay(MedalNum))
			{
				NumSlot->SetHorizontalAlignment(HAlign_Center);
				NumSlot->SetVerticalAlignment(VAlign_Center);
			}
			AddRowChild(RowBox, MedalBox, FMargin(0.0f, 0.0f, 10.0f, 0.0f), VAlign_Center);
			UVerticalBox* MateInfo = WidgetTree->ConstructWidget<UVerticalBox>(
				UVerticalBox::StaticClass(), *FString::Printf(TEXT("TeammateInfo_%d"), Index));
			AddRowChild(RowBox, MateInfo, FMargin(0.0f), VAlign_Center);
			UTextBlock* NameText = MakeHudText(WidgetTree,
				*FString::Printf(TEXT("TeammateName_%d"), Index), 14);
			NameText->SetJustification(ETextJustify::Left);
			MateInfo->AddChildToVerticalBox(NameText);
			TeammateNameTexts.Add(NameText);
			USizeBox* BarBox = MakeSizedBox(WidgetTree,
				*FString::Printf(TEXT("TeammateBarBox_%d"), Index), 168.0f, 4.0f);
			UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>(
				UProgressBar::StaticClass(), *FString::Printf(TEXT("TeammateBar_%d"), Index));
			FProgressBarStyle BarStyle;
			BarStyle.BackgroundImage = FSlateBrush();
			BarStyle.BackgroundImage.DrawAs = ESlateBrushDrawType::RoundedBox;
			BarStyle.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.05f, 0.03f, 0.03f, 0.9f));
			BarStyle.FillImage = FSlateBrush();
			BarStyle.FillImage.DrawAs = ESlateBrushDrawType::RoundedBox;
			BarStyle.FillImage.TintColor = FSlateColor(FLinearColor::White);
			Bar->SetWidgetStyle(BarStyle);
			Bar->SetPercent(1.0f);
			BarBox->AddChild(Bar);
			if (UVerticalBoxSlot* BarSlot = MateInfo->AddChildToVerticalBox(BarBox))
			{
				BarSlot->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
			}
			TeammateBars.Add(Bar);
		}
	}

	ToastBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ToastBackdrop"));
	ApplyGothicBrush(ToastBackdrop, FLinearColor::Transparent, FLinearColor::Transparent, 0.0f, 0.0f);
	ToastBackdrop->SetPadding(FMargin(0.0f));
	ToastBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* ToastSlot = RootCanvas->AddChildToCanvas(ToastBackdrop))
	{
		ToastSlot->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
		ToastSlot->SetAlignment(FVector2D(0.5f, 1.0f));
		ToastSlot->SetPosition(FVector2D(0.0f, -110.0f));
		ToastSlot->SetAutoSize(true);
	}
	{
		UVerticalBox* ToastStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ToastStack"));
		ToastBackdrop->AddChild(DressPanel(WidgetTree, TEXT("ToastDress"), ToastStack, FMargin(28.0f, 12.0f)));
		USizeBox* TopRule = MakeSizedBox(WidgetTree, TEXT("ToastRuleTop"), 220.0f, 1.0f);
		TopRule->AddChild(MakeColorBorder(WidgetTree, TEXT("ToastRuleTopBorder"), GothicBlood()));
		ToastStack->AddChildToVerticalBox(TopRule);
		ToastText = MakeHudText(WidgetTree, TEXT("ToastText"), 20);
		if (UVerticalBoxSlot* ToastTextSlot = ToastStack->AddChildToVerticalBox(ToastText))
		{
			ToastTextSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 6.0f));
		}
		USizeBox* BottomRule = MakeSizedBox(WidgetTree, TEXT("ToastRuleBottom"), 220.0f, 1.0f);
		BottomRule->AddChild(MakeColorBorder(WidgetTree, TEXT("ToastRuleBottomBorder"), GothicBlood()));
		ToastStack->AddChildToVerticalBox(BottomRule);
	}

	// Top-centre round clock: countdown (300 - elapsed, m:ss) over the
	// current phase name, so time pressure and phase are always legible
	// without waiting for an announcement.
	RoundClockBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RoundClockBackdrop"));
	ApplyGothicBrush(RoundClockBackdrop, FLinearColor::Transparent, FLinearColor::Transparent, 0.0f, 0.0f);
	RoundClockBackdrop->SetPadding(FMargin(0.0f));
	RoundClockBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* ClockSlot = RootCanvas->AddChildToCanvas(RoundClockBackdrop))
	{
		ClockSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		ClockSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		ClockSlot->SetPosition(FVector2D(0.0f, 18.0f));
		ClockSlot->SetAutoSize(true);
	}
	{
		UHorizontalBox* ClockRow = WidgetTree->ConstructWidget<UHorizontalBox>(
			UHorizontalBox::StaticClass(), TEXT("RoundClockRow"));
		RoundClockBackdrop->AddChild(DressPanel(WidgetTree, TEXT("ClockDress"), ClockRow, FMargin(18.0f, 9.0f)));
		UVerticalBox* ClockStack = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), TEXT("RoundClockStack"));
		AddRowChild(ClockRow, ClockStack, FMargin(0.0f), VAlign_Center);
		CountdownText = MakeHudText(WidgetTree, TEXT("CountdownText"), 30);
		{
			FSlateFontInfo ClockFont = NightmareGothicFonts::SerifFont(30);
			ClockFont.LetterSpacing = 60;
			CountdownText->SetFont(ClockFont);
		}
		ClockStack->AddChildToVerticalBox(CountdownText);
		PhaseLabelText = MakeHudText(WidgetTree, TEXT("PhaseLabelText"), 14);
		PhaseLabelText->SetColorAndOpacity(FSlateColor(GothicMuted()));
		ClockStack->AddChildToVerticalBox(PhaseLabelText);
	}

	// Centre crosshair + hitmarker (shooting feedback).
	CrosshairText = MakeHudText(WidgetTree, TEXT("Crosshair"), 20);
	CrosshairText->SetText(FText::FromString(TEXT("+")));
	CrosshairText->SetVisibility(ESlateVisibility::Collapsed);
	CrosshairText->SetColorAndOpacity(FSlateColor(FLinearColor(0.84f, 0.78f, 0.62f, 0.8f)));
	if (UCanvasPanelSlot* CrossSlot = RootCanvas->AddChildToCanvas(CrosshairText))
	{
		CrossSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		CrossSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		CrossSlot->SetAutoSize(true);
	}
	HitmarkerText = MakeHudText(WidgetTree, TEXT("Hitmarker"), 26);
	HitmarkerText->SetText(FText::FromString(TEXT("x")));
	HitmarkerText->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.08f, 0.08f, 1.0f)));
	HitmarkerText->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* HitSlot = RootCanvas->AddChildToCanvas(HitmarkerText))
	{
		HitSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		HitSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		HitSlot->SetAutoSize(true);
	}

	// Bottom-right magazine counter (reload module): always visible
	// during play so empty/reloading state is never a surprise.
	AmmoBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AmmoBackdrop"));
	ApplyGothicBrush(AmmoBackdrop, FLinearColor::Transparent, FLinearColor::Transparent, 0.0f, 0.0f);
	AmmoBackdrop->SetPadding(FMargin(0.0f));
	AmmoBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* AmmoSlot = RootCanvas->AddChildToCanvas(AmmoBackdrop))
	{
		AmmoSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
		AmmoSlot->SetAlignment(FVector2D(1.0f, 1.0f));
		AmmoSlot->SetPosition(FVector2D(-44.0f, -44.0f));
		AmmoSlot->SetAutoSize(true);
	}
	{
		// Bottom-right weapon cluster, iconographic and terse:
		// [grenade icon + stock pips + G] | [magazine count + pips].
		// No captions in the steady state; the reload prompt only
		// appears when it is actionable.
		UHorizontalBox* WeaponRow = WidgetTree->ConstructWidget<UHorizontalBox>(
			UHorizontalBox::StaticClass(), TEXT("WeaponRow"));
		AmmoBackdrop->AddChild(DressPanel(WidgetTree, TEXT("AmmoDress"), WeaponRow, FMargin(18.0f, 9.0f)));
		{
			UVerticalBox* GrenadeStack = WidgetTree->ConstructWidget<UVerticalBox>(
				UVerticalBox::StaticClass(), TEXT("GrenadeStack"));
			// Drawn grenade: oval body, neck cap, pin ring.
			UOverlay* Icon = WidgetTree->ConstructWidget<UOverlay>(
				UOverlay::StaticClass(), TEXT("GrenadeIcon"));
			auto AddIconPart = [&](const TCHAR* Name, float W, float H,
				const FMargin& Pad, float Radius)
			{
				USizeBox* Box = MakeSizedBox(WidgetTree, Name, W, H);
				UBorder* Part = MakeColorBorder(WidgetTree,
					*FString::Printf(TEXT("%sPart"), Name), GothicBrass());
				ApplyGothicBrush(Part, GothicBrass(), GothicBrass(), 0.0f, Radius);
				Box->AddChild(Part);
				GrenadeIconBorders.Add(Part);
				if (UOverlaySlot* Slot = Icon->AddChildToOverlay(Box))
				{
					Slot->SetPadding(Pad);
					Slot->SetHorizontalAlignment(HAlign_Center);
					Slot->SetVerticalAlignment(VAlign_Top);
				}
			};
			AddIconPart(TEXT("GrenadePin"), 10.0f, 10.0f, FMargin(9.0f, 0.0f, 0.0f, 0.0f), 5.0f);
			AddIconPart(TEXT("GrenadeCap"), 12.0f, 7.0f, FMargin(0.0f, 8.0f, 0.0f, 0.0f), 2.0f);
			AddIconPart(TEXT("GrenadeBody"), 24.0f, 30.0f, FMargin(0.0f, 14.0f, 0.0f, 0.0f), 11.0f);
			if (UVerticalBoxSlot* IconSlot = GrenadeStack->AddChildToVerticalBox(Icon))
			{
				IconSlot->SetHorizontalAlignment(HAlign_Center);
			}
			UHorizontalBox* GrenadePipRow = WidgetTree->ConstructWidget<UHorizontalBox>(
				UHorizontalBox::StaticClass(), TEXT("GrenadePipRow"));
			if (UVerticalBoxSlot* PipRowSlot = GrenadeStack->AddChildToVerticalBox(GrenadePipRow))
			{
				PipRowSlot->SetPadding(FMargin(0.0f, 5.0f, 0.0f, 2.0f));
				PipRowSlot->SetHorizontalAlignment(HAlign_Center);
			}
			for (int32 Index = 0; Index < 2; ++Index)
			{
				USizeBox* PipBox = MakeSizedBox(WidgetTree,
					*FString::Printf(TEXT("GrenadePipBox_%d"), Index), 9.0f, 9.0f);
				UBorder* Pip = MakeColorBorder(WidgetTree,
					*FString::Printf(TEXT("GrenadePip_%d"), Index), GothicBrass());
				ApplyGothicBrush(Pip, GothicBrass(), GothicBrass(), 0.0f, 4.5f);
				PipBox->AddChild(Pip);
				GrenadePipBorders.Add(Pip);
				AddRowChild(GrenadePipRow, PipBox,
					FMargin(0.0f, 0.0f, Index < 1 ? 5.0f : 0.0f, 0.0f), VAlign_Center);
			}
			GrenadeKeyText = MakeHudText(WidgetTree, TEXT("GrenadeKey"), 13);
			GrenadeKeyText->SetText(FText::FromString(TEXT("G")));
			GrenadeKeyText->SetColorAndOpacity(FSlateColor(GothicMuted()));
			GrenadeStack->AddChildToVerticalBox(GrenadeKeyText);
			AddRowChild(WeaponRow, GrenadeStack, FMargin(0.0f, 0.0f, 14.0f, 0.0f), VAlign_Bottom);
			USizeBox* DividerBox = MakeSizedBox(WidgetTree, TEXT("WeaponDividerBox"), 1.0f, 64.0f);
			DividerBox->AddChild(MakeColorBorder(WidgetTree, TEXT("WeaponDivider"),
				NightmareGothicStyle::Hairline()));
			AddRowChild(WeaponRow, DividerBox, FMargin(0.0f, 0.0f, 14.0f, 0.0f), VAlign_Bottom);
		}
		UVerticalBox* AmmoStack = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), TEXT("AmmoStack"));
		AddRowChild(WeaponRow, AmmoStack, FMargin(0.0f), VAlign_Bottom);
		AmmoText = MakeHudText(WidgetTree, TEXT("AmmoText"), 34);
		{
			FSlateFontInfo AmmoFont = NightmareGothicFonts::SerifFont(34);
			AmmoFont.LetterSpacing = 40;
			AmmoText->SetFont(AmmoFont);
		}
		AmmoStack->AddChildToVerticalBox(AmmoText);
		UHorizontalBox* PipRow = WidgetTree->ConstructWidget<UHorizontalBox>(
			UHorizontalBox::StaticClass(), TEXT("AmmoPipRow"));
		if (UVerticalBoxSlot* PipSlot = AmmoStack->AddChildToVerticalBox(PipRow))
		{
			PipSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 3.0f));
			PipSlot->SetHorizontalAlignment(HAlign_Center);
		}
		for (int32 Index = 0; Index < 8; ++Index)
		{
			USizeBox* PipBox = MakeSizedBox(WidgetTree,
				*FString::Printf(TEXT("AmmoPipBox_%d"), Index), 3.0f, 12.0f);
			UBorder* Pip = MakeColorBorder(WidgetTree,
				*FString::Printf(TEXT("AmmoPip_%d"), Index), GothicBrass());
			ApplyGothicBrush(Pip, GothicBrass(), GothicBrass(), 0.0f, 2.0f);
			PipBox->AddChild(Pip);
			AmmoPipBorders.Add(Pip);
			AddRowChild(PipRow, PipBox, FMargin(0.0f, 0.0f, Index < 7 ? 4.0f : 0.0f, 0.0f), VAlign_Center);
		}
		AmmoCaptionText = MakeHudText(WidgetTree, TEXT("AmmoCaption"), 13);
		AmmoCaptionText->SetColorAndOpacity(FSlateColor(GothicMuted()));
		AmmoStack->AddChildToVerticalBox(AmmoCaptionText);
	}

	// Phase announcement: flashing screen edge + large centred title.
	// Added last so it draws above the cluster, clock and toast.
	AnnouncementEdgeBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AnnouncementEdge"));
	ApplyGothicBrush(AnnouncementEdgeBorder, FLinearColor::Transparent, GothicBlood(), 2.0f, 0.0f);
	AnnouncementEdgeBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* EdgeSlot = RootCanvas->AddChildToCanvas(AnnouncementEdgeBorder))
	{
		EdgeSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		EdgeSlot->SetOffsets(FMargin(3.0f));
	}
	AnnouncementBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AnnouncementBackdrop"));
	ApplyGothicBrush(AnnouncementBackdrop, FLinearColor::Transparent, FLinearColor::Transparent, 0.0f, 0.0f);
	AnnouncementBackdrop->SetPadding(FMargin(0.0f));
	AnnouncementBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* AnnSlot = RootCanvas->AddChildToCanvas(AnnouncementBackdrop))
	{
		AnnSlot->SetAnchors(FAnchors(0.5f, 0.30f, 0.5f, 0.30f));
		AnnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		AnnSlot->SetAutoSize(true);
	}
	{
		UVerticalBox* AnnStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AnnouncementStack"));
		AnnouncementBackdrop->AddChild(DressPanel(WidgetTree, TEXT("AnnouncementDress"), AnnStack, FMargin(48.0f, 18.0f)));
		AnnouncementTitleText = MakeHudText(WidgetTree, TEXT("AnnouncementTitle"), 46);
		AnnStack->AddChildToVerticalBox(AnnouncementTitleText);
		USizeBox* AnnDividerBox = MakeSizedBox(WidgetTree, TEXT("AnnouncementDividerBox"), 300.0f, 1.0f);
		AnnDividerBox->AddChild(MakeColorBorder(WidgetTree, TEXT("AnnouncementDivider"), NightmareGothicStyle::Hairline()));
		if (UVerticalBoxSlot* DivSlot = AnnStack->AddChildToVerticalBox(AnnDividerBox))
		{
			DivSlot->SetHorizontalAlignment(HAlign_Center);
			DivSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
		}
		AnnouncementSubtitleText = MakeHudText(WidgetTree, TEXT("AnnouncementSubtitle"), 20);
		AnnouncementSubtitleText->SetColorAndOpacity(FSlateColor(GothicParchment()));
		if (UVerticalBoxSlot* SubSlot = AnnStack->AddChildToVerticalBox(AnnouncementSubtitleText))
		{
			SubSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
		}
	}

	// Possession overlay: blood-red vignette only. The Creeping
	// Veins flipbook sheet (120 frames @30fps, 11x11 grid) has
	// its vein strokes stripped by
	// Scripts/make_possession_vignette_sheet.py, leaving the
	// radial vignette + heartbeat close-in, bottom-left HUD zone
	// alpha masked sparse. Imported/material built by
	// Scripts/import_creeping_veins.py, seeded in
	// package_seeds.txt. One full-screen image; NativeTick drives
	// the material "Frame" scalar at about half the former
	// opacity. Falls back to layered red borders when the
	// material is missing (fresh clone before import runs).
	PossessionVeinBorders.Reset();
	PossessionVeinImage = nullptr;
	PossessionVeinMID = nullptr;
	bPossessionVeinRemix = false;
	{
		UMaterialInterface* VeinMaterial = LoadObject<UMaterialInterface>(
			nullptr,
			TEXT("/Game/UI/CreepingVeins/M_CreepingVeins.M_CreepingVeins"));
		if (VeinMaterial)
		{
			PossessionVeinMID = UMaterialInstanceDynamic::Create(
				VeinMaterial, this);
			UImage* Vein = WidgetTree->ConstructWidget<UImage>(
				UImage::StaticClass(), TEXT("PossessionVeinsFlipbook"));
			FSlateBrush Brush;
			Brush.SetResourceObject(PossessionVeinMID);
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Vein->SetBrush(Brush);
			Vein->SetVisibility(bPossessionVeins
				? ESlateVisibility::SelfHitTestInvisible
				: ESlateVisibility::Collapsed);
			if (UCanvasPanelSlot* VeinSlot = RootCanvas->AddChildToCanvas(Vein))
			{
				VeinSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
				// Slight overscan: sheet side edges are lighter
				// than the vignette, crop them off-screen.
				VeinSlot->SetOffsets(FMargin(-40.0f, -24.0f, -40.0f, -24.0f));
				// Behind HUD clusters, above the scene.
				VeinSlot->SetZOrder(-1);
			}
			PossessionVeinImage = Vein;
			bPossessionVeinRemix = true;
		}
		UE_LOG(LogTemp, Display,
			TEXT("POSSESSION_VEINS creeping=%d"),
			bPossessionVeinRemix ? 1 : 0);
	}
	if (!bPossessionVeinRemix)
	{
		// Fallback: 4 nested full-screen borders, alpha falling
		// toward the centre (pre-remix look, halved to match the
		// fainter vignette).
		for (int32 i = 0; i < 4; ++i)
		{
			UBorder* Vein = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(),
				*FString::Printf(TEXT("PossessionVein%d"), i));
			const float Alpha = 0.21f - 0.045f * i;
			ApplyGothicBrush(Vein, FLinearColor::Transparent,
				FLinearColor(0.45f, 0.02f, 0.02f, Alpha), 18.0f - 3.5f * i, 0.0f);
			Vein->SetVisibility(bPossessionVeins
				? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
			if (UCanvasPanelSlot* VeinSlot = RootCanvas->AddChildToCanvas(Vein))
			{
				VeinSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
				VeinSlot->SetOffsets(FMargin(14.0f * i));
				VeinSlot->SetZOrder(-1);
			}
			PossessionVeinBorders.Add(Vein);
		}
	}

	return Super::RebuildWidget();
}

void UNightmareHudWidget::SetPossessionVeinsVisible(bool bVisible)
{
	bPossessionVeins = bVisible;
	for (UBorder* Vein : PossessionVeinBorders)
	{
		if (Vein)
		{
			Vein->SetVisibility(bVisible
				? ESlateVisibility::SelfHitTestInvisible
				: ESlateVisibility::Collapsed);
		}
	}
	if (PossessionVeinImage)
	{
		PossessionVeinImage->SetVisibility(bVisible
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	if (bVisible)
	{
		// Start 1s into the loop (frame 30): frame 0 is near
		// invisible, possession should read immediately, then
		// the heartbeat loop carries on from there.
		PossessionVeinTime = 1.0f;
	}
}

void UNightmareHudWidget::ApplySnapshot(const FNightmareHudSnapshot& Snapshot)
{
	// C fade logic target (NativeTick eases CurrentHudOpacity to it;
	// toast/announcement temporarily pin it back to full).
	TargetHudOpacity = Snapshot.TargetHudOpacity;
	LastStaminaRatio = Snapshot.StaminaRatio;
	if (ClockMoon)
	{
		ClockMoon->MoonPhase = Snapshot.RoundProgress;
	}
	if (CrosshairText)
	{
		CrosshairText->SetVisibility(Snapshot.bShowRoundClock && !Snapshot.bSpectatorMode
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	// Spectator: own ledger (stamina + inventory + status icons) and
	// magazine hide; teammate rows, clock, toast and announcement
	// below stay live so the dead player keeps participating.
	if (LedgerBackdrop)
	{
		LedgerBackdrop->SetVisibility(Snapshot.bSpectatorMode
			? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (StaminaBar)
	{
		StaminaBar->SetPercent(Snapshot.StaminaRatio);
		StaminaBar->SetFillColorAndOpacity(Snapshot.StaminaBarColor);
	}
	if (StaminaLabelText)
	{
		StaminaLabelText->SetText(FText::FromString(Snapshot.StaminaText));
		StaminaLabelText->SetColorAndOpacity(FSlateColor(Snapshot.StaminaRatio <= 0.25f
			? FLinearColor(0.95f, 0.30f, 0.22f, 1.0f)
			: FLinearColor(0.84f, 0.78f, 0.62f, 1.0f)));
	}
	if (RoundClockBackdrop)
	{
		RoundClockBackdrop->SetVisibility(Snapshot.bShowRoundClock
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (CountdownText)
	{
		CountdownText->SetText(FText::FromString(Snapshot.CountdownText));
		CountdownText->SetColorAndOpacity(FSlateColor(Snapshot.CountdownColor));
	}
	if (PhaseLabelText)
	{
		PhaseLabelText->SetText(FText::FromString(Snapshot.PhaseText));
	}
	if (AmmoBackdrop)
	{
		AmmoBackdrop->SetVisibility(Snapshot.AmmoText.IsEmpty() || Snapshot.bSpectatorMode
			? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (AmmoText)
	{
		// Big ledger count; the full AmmoText sentence (reload prompt)
		// moves to the caption so the number stays glanceable.
		AmmoText->SetText(FText::FromString(Snapshot.MagazineCapacity > 0
			? FString::Printf(TEXT("%d / %d"), Snapshot.AmmoInMagazine, Snapshot.MagazineCapacity)
			: Snapshot.AmmoText));
		AmmoText->SetColorAndOpacity(FSlateColor(Snapshot.AmmoColor));
	}
	if (AmmoCaptionText)
	{
		AmmoCaptionText->SetText(FText::FromString(
			(Snapshot.bReloading || Snapshot.AmmoInMagazine <= 0)
				? Snapshot.AmmoText : FString()));
		AmmoCaptionText->SetColorAndOpacity(FSlateColor(Snapshot.AmmoColor));
	}
	for (int32 Index = 0; Index < AmmoPipBorders.Num(); ++Index)
	{
		if (!AmmoPipBorders[Index])
		{
			continue;
		}
		const bool bLoaded = Index < Snapshot.AmmoInMagazine;
		const FLinearColor PipColor = Snapshot.bReloading
			? FLinearColor(0.95f, 0.75f, 0.30f, 0.55f)
			: (bLoaded
				? (Snapshot.AmmoInMagazine <= 2
					? FLinearColor(0.95f, 0.55f, 0.20f, 1.0f)
					: FLinearColor(0.72f, 0.55f, 0.25f, 1.0f))
				: FLinearColor(0.10f, 0.09f, 0.08f, 0.85f));
		AmmoPipBorders[Index]->SetBrushColor(PipColor);
		AmmoPipBorders[Index]->SetVisibility(
			Index < FMath::Max(1, Snapshot.MagazineCapacity)
				? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	// Grenade stock: icon + pips dim to near-invisible at zero so
	// "none left" reads without a number or caption.
	{
		const bool bHasGrenade = Snapshot.GrenadesRemaining > 0;
		const FLinearColor IconColor = bHasGrenade
			? FLinearColor(0.72f, 0.55f, 0.25f, 1.0f)
			: FLinearColor(0.16f, 0.14f, 0.12f, 0.85f);
		for (UBorder* Part : GrenadeIconBorders)
		{
			if (Part) { Part->SetBrushColor(IconColor); }
		}
		for (int32 Index = 0; Index < GrenadePipBorders.Num(); ++Index)
		{
			if (!GrenadePipBorders[Index]) { continue; }
			GrenadePipBorders[Index]->SetBrushColor(
				Index < Snapshot.GrenadesRemaining
					? FLinearColor(0.85f, 0.62f, 0.28f, 1.0f)
					: FLinearColor(0.10f, 0.09f, 0.08f, 0.85f));
		}
		if (GrenadeKeyText)
		{
			GrenadeKeyText->SetColorAndOpacity(FSlateColor(bHasGrenade
				? NightmareGothicStyle::ParchmentDim() : FLinearColor(0.25f, 0.23f, 0.20f, 0.9f)));
		}
	}
	// Teammate ledger rows.
	if (TeammateBackdrop)
	{
		TeammateBackdrop->SetVisibility(Snapshot.Teammates.Num() > 0
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	for (int32 Index = 0; Index < TeammateRowBorders.Num(); ++Index)
	{
		const bool bHas = Snapshot.Teammates.IsValidIndex(Index);
		if (TeammateRowBorders[Index])
		{
			TeammateRowBorders[Index]->SetVisibility(bHas
				? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
			TeammateRowBorders[Index]->SetRenderOpacity(
				bHas && !Snapshot.Teammates[Index].bAlive ? 0.55f : 1.0f);
		}
		if (!bHas)
		{
			continue;
		}
		const FNightmareHudTeammate& Mate = Snapshot.Teammates[Index];
		if (TeammateNameTexts.IsValidIndex(Index) && TeammateNameTexts[Index])
		{
			// Item count as text: pip glyphs are not in the font subset.
			TeammateNameTexts[Index]->SetText(FText::FromString(Mate.bAlive
				? FString::Printf(TEXT("%s　物 %d/3"), *Mate.Name, Mate.ItemCount)
				: FString::Printf(TEXT("%s　歸零"), *Mate.Name)));
			TeammateNameTexts[Index]->SetColorAndOpacity(FSlateColor(
				!Mate.bAlive ? FLinearColor(0.95f, 0.30f, 0.22f, 1.0f)
				: (Mate.StaminaRatio <= 0.25f
					? FLinearColor(0.95f, 0.62f, 0.28f, 1.0f)
					: FLinearColor(0.84f, 0.78f, 0.62f, 1.0f))));
		}
		if (TeammateBars.IsValidIndex(Index) && TeammateBars[Index])
		{
			TeammateBars[Index]->SetPercent(Mate.StaminaRatio);
			TeammateBars[Index]->SetFillColorAndOpacity(
				UNightmareHudLayout::StaminaBarColorForRatio(Mate.StaminaRatio));
		}
	}

	for (int32 Index = 0; Index < InventoryFillBorders.Num(); ++Index)
	{
		const bool bHasSlot = Snapshot.InventorySlots.IsValidIndex(Index);
		const FLinearColor Fill = bHasSlot
			? Snapshot.InventorySlots[Index].FillColor
			: UNightmareHudLayout::EmptyInventoryFillColor();
		const FLinearColor Frame = bHasSlot
			? Snapshot.InventorySlots[Index].FrameColor
			: UNightmareHudLayout::InventoryFrameColor(false, false);

		if (InventoryFillBorders[Index])
		{
			FLinearColor Veil = Fill; Veil.A *= 0.12f; // tint only, no box
			InventoryFillBorders[Index]->SetBrushColor(Veil);
		}
		if (InventoryFrameBorders.IsValidIndex(Index) && InventoryFrameBorders[Index])
		{
			// Only the selected slot keeps a visible hairline frame.
			const bool bSel = bHasSlot && Snapshot.InventorySlots[Index].bSelected;
			FLinearColor Edge = Frame; Edge.A = bSel ? 0.85f : 0.0f;
			InventoryFrameBorders[Index]->SetBrushColor(Edge);
		}
		const bool bOccupied = bHasSlot && Snapshot.InventorySlots[Index].bOccupied;
		if (InventoryGlyphTexts.IsValidIndex(Index) && InventoryGlyphTexts[Index])
		{
			InventoryGlyphTexts[Index]->SetText(FText::FromString(bOccupied
				? Snapshot.InventorySlots[Index].IconGlyph
				: FString::FromInt(Index + 1)));
			InventoryGlyphTexts[Index]->SetColorAndOpacity(FSlateColor(bOccupied
				? FLinearColor(0.84f, 0.78f, 0.62f, 1.0f) : FLinearColor(0.45f, 0.42f, 0.36f, 0.8f)));
		}
		if (InventoryNameTexts.IsValidIndex(Index) && InventoryNameTexts[Index])
		{
			InventoryNameTexts[Index]->SetText(FText::FromString(bOccupied
				? Snapshot.InventorySlots[Index].ItemName : FString(TEXT("空"))));
			InventoryNameTexts[Index]->SetColorAndOpacity(FSlateColor(bOccupied
				? FLinearColor(0.84f, 0.78f, 0.62f, 1.0f) : FLinearColor(0.40f, 0.37f, 0.32f, 0.7f)));
		}
		if (InventoryLabelTexts.IsValidIndex(Index) && InventoryLabelTexts[Index])
		{
			InventoryLabelTexts[Index]->SetText(FText::FromString(bOccupied
				? Snapshot.InventorySlots[Index].ShortLabel : FString()));
			if (bOccupied)
			{
				InventoryLabelTexts[Index]->SetColorAndOpacity(
					FSlateColor(Snapshot.InventorySlots[Index].LabelColor));
			}
		}
	}

	if (SelectedItemText)
	{
		SelectedItemText->SetText(FText::FromString(Snapshot.SelectedItemLabel));
		SelectedItemText->SetColorAndOpacity(FSlateColor(Snapshot.SelectedItemColor));
		SelectedItemText->SetVisibility(Snapshot.SelectedItemLabel.IsEmpty() || Snapshot.bSpectatorMode
			? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}

	for (int32 Index = 0; Index < StatusIconBorders.Num(); ++Index)
	{
		if (!StatusIconBorders[Index])
		{
			continue;
		}
		if (Snapshot.StatusIcons.IsValidIndex(Index))
		{
			FLinearColor Tint = Snapshot.StatusIcons[Index].Color; Tint.A *= 0.25f;
			StatusIconBorders[Index]->SetBrushColor(Tint);
		}
		else
		{
			StatusIconBorders[Index]->SetBrushColor(FLinearColor::Transparent);
		}
	}
	for (int32 Index = 0; Index < StatusGlyphTexts.Num(); ++Index)
	{
		const bool bHas = Snapshot.StatusIcons.IsValidIndex(Index);
		const bool bActive = bHas && Snapshot.StatusIcons[Index].bActive;
		if (StatusGlyphTexts[Index])
		{
			StatusGlyphTexts[Index]->SetText(FText::FromString(
				bHas ? Snapshot.StatusIcons[Index].Glyph : FString()));
			StatusGlyphTexts[Index]->SetColorAndOpacity(FSlateColor(bActive
				? FLinearColor(0.88f, 0.82f, 0.66f, 1.0f) : FLinearColor(0.50f, 0.47f, 0.40f, 0.75f)));
		}
		if (StatusCaptionTexts.IsValidIndex(Index) && StatusCaptionTexts[Index])
		{
			StatusCaptionTexts[Index]->SetText(FText::FromString(
				bHas ? Snapshot.StatusIcons[Index].Caption : FString()));
			StatusCaptionTexts[Index]->SetColorAndOpacity(FSlateColor(bActive
				? FLinearColor(0.84f, 0.78f, 0.62f, 1.0f) : FLinearColor(0.46f, 0.43f, 0.37f, 0.7f)));
		}
	}

	if (TestModePanel)
	{
		TestModePanel->SetVisibility(
			Snapshot.bTestMode ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (TestModeText)
	{
		if (Snapshot.bTestMode && Snapshot.TestLines.Num() > 0)
		{
			TestModeText->SetText(FText::FromString(FString::Join(Snapshot.TestLines, TEXT("\n"))));
		}
		else
		{
			TestModeText->SetText(FText::GetEmpty());
		}
	}
}

void UNightmareHudWidget::ShowToast(const FString& Text, const FLinearColor& Color)
{
	if (!ToastBackdrop || !ToastText)
	{
		return;
	}
	ToastText->SetText(FText::FromString(Text));
	ToastText->SetColorAndOpacity(FSlateColor(Color));
	ToastBackdrop->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ToastBackdrop->SetRenderOpacity(1.0f);
	ToastTimeRemaining = 2.8f;
}

void UNightmareHudWidget::ShowHitmarker()
{
	if (HitmarkerText)
	{
		HitmarkerText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		HitmarkerTimeRemaining = 0.18f;
	}
}

void UNightmareHudWidget::ShowAnnouncement(
	const FString& Title, const FString& Subtitle, const FLinearColor& Color)
{
	if (!AnnouncementBackdrop || !AnnouncementTitleText || Title.IsEmpty())
	{
		return;
	}
	AnnouncementColor = Color;
	AnnouncementTitleText->SetText(FText::FromString(Title));
	AnnouncementTitleText->SetColorAndOpacity(FSlateColor(Color));
	if (AnnouncementSubtitleText)
	{
		AnnouncementSubtitleText->SetText(FText::FromString(Subtitle));
		AnnouncementSubtitleText->SetVisibility(Subtitle.IsEmpty()
			? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	NightmareHudWidgetPrivate::ApplyGothicBrush(AnnouncementBackdrop,
		FLinearColor::Transparent, FLinearColor::Transparent, 0.0f, 0.0f);
	AnnouncementBackdrop->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AnnouncementBackdrop->SetRenderOpacity(0.0f); // NativeTick fades in
	if (AnnouncementEdgeBorder)
	{
		AnnouncementEdgeBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	// Held ~4.5s to match the long round cue; the old 2.8s bottom toast
	// was gone before the cue finished and easy to miss in combat.
	AnnouncementDuration = 4.5f;
	AnnouncementTimeRemaining = AnnouncementDuration;
}

void UNightmareHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPossessionVeins)
	{
		PossessionVeinTime += InDeltaTime;
		// Slow throbbing headache pulse, never a strobe.
		const float Pulse = 0.72f + 0.28f * (0.5f + 0.5f
			* FMath::Sin(PossessionVeinTime * 3.4f));
		for (int32 i = 0; i < PossessionVeinBorders.Num(); ++i)
		{
			if (UBorder* Vein = PossessionVeinBorders[i])
			{
				Vein->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
				Vein->SetRenderOpacity(Pulse * (1.0f - 0.16f * i));
			}
		}
		if (PossessionVeinImage)
		{
			PossessionVeinImage->SetVisibility(
				ESlateVisibility::SelfHitTestInvisible);
			// The sheet already throbs (heartbeat loop); keep
			// the widget opacity at about half the former
			// value (was 0.55 + 0.20 * Pulse) so the blood-red
			// vignette stays a rim cue, not a view blocker.
			PossessionVeinImage->SetRenderOpacity(
				0.28f + 0.10f * Pulse);
		}
		if (PossessionVeinMID)
		{
			// 120 frames @30fps = 4s seamless loop.
			const float Frame = FMath::Fmod(
				FMath::FloorToFloat(PossessionVeinTime * 30.0f), 120.0f);
			PossessionVeinMID->SetScalarParameterValue(
				TEXT("Frame"), Frame);
		}
	}
	// C fade logic: ease ledger/teammate/ammo/clock opacity toward the
	// snapshot target; toast or announcement pins it back to full so
	// transient information never arrives on a faded panel.
	{
		const float Goal = (ToastTimeRemaining > 0.0f || AnnouncementTimeRemaining > 0.0f)
			? 1.0f : TargetHudOpacity;
		CurrentHudOpacity = FMath::FInterpTo(CurrentHudOpacity, Goal, InDeltaTime, 3.0f);
		if (LedgerBackdrop) { LedgerBackdrop->SetRenderOpacity(CurrentHudOpacity); }
		if (TeammateBackdrop) { TeammateBackdrop->SetRenderOpacity(CurrentHudOpacity); }
		if (AmmoBackdrop) { AmmoBackdrop->SetRenderOpacity(CurrentHudOpacity); }
		if (RoundClockBackdrop)
		{
			RoundClockBackdrop->SetRenderOpacity(FMath::Max(CurrentHudOpacity, 0.88f));
		}
		// Low-stamina pulse (gentle, ~1.4 Hz, never strobes).
		if (StaminaBar && LastStaminaRatio <= 0.25f && LastStaminaRatio > 0.0f)
		{
			const float Pulse = 0.78f + 0.22f * (0.5f + 0.5f
				* FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * 8.8f));
			FLinearColor BarColor = UNightmareHudLayout::StaminaBarColorForRatio(LastStaminaRatio);
			BarColor.A = Pulse;
			StaminaBar->SetFillColorAndOpacity(BarColor);
		}
	}
	// Each transient ticks independently (the old toast early-return
	// would have starved the announcement whenever no toast was up).
	if (HitmarkerTimeRemaining > 0.0f)
	{
		HitmarkerTimeRemaining -= InDeltaTime;
		if (HitmarkerTimeRemaining <= 0.0f && HitmarkerText)
		{
			HitmarkerText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (ToastTimeRemaining > 0.0f && ToastBackdrop)
	{
		ToastTimeRemaining -= InDeltaTime;
		if (ToastTimeRemaining <= 0.0f)
		{
			ToastBackdrop->SetVisibility(ESlateVisibility::Collapsed);
		}
		else if (ToastTimeRemaining < 0.6f)
		{
			ToastBackdrop->SetRenderOpacity(ToastTimeRemaining / 0.6f);
		}
	}
	if (AnnouncementTimeRemaining > 0.0f && AnnouncementBackdrop)
	{
		AnnouncementTimeRemaining -= InDeltaTime;
		if (AnnouncementTimeRemaining <= 0.0f)
		{
			AnnouncementBackdrop->SetVisibility(ESlateVisibility::Collapsed);
			if (AnnouncementEdgeBorder)
			{
				AnnouncementEdgeBorder->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		else
		{
			const float Elapsed = AnnouncementDuration - AnnouncementTimeRemaining;
			const float FadeIn = FMath::Clamp(Elapsed / 0.25f, 0.0f, 1.0f);
			const float FadeOut = FMath::Clamp(AnnouncementTimeRemaining / 0.8f, 0.0f, 1.0f);
			const float Opacity = FMath::Min(FadeIn, FadeOut);
			// Re-assert visibility: a widget rebuild mid-announcement
			// recreates the backdrop collapsed.
			AnnouncementBackdrop->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			AnnouncementBackdrop->SetRenderOpacity(Opacity);
			if (AnnouncementEdgeBorder)
			{
				AnnouncementEdgeBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
				// Pulsing edge flash: alpha oscillates so the phase entry
				// registers peripherally even while looking at enemies.
				const float Pulse = 0.45f + 0.50f * (0.5f + 0.5f * FMath::Sin(Elapsed * 6.0f));
				FLinearColor EdgeColor = AnnouncementColor;
				EdgeColor.A = Opacity * Pulse;
				NightmareHudWidgetPrivate::ApplyGothicBrush(AnnouncementEdgeBorder,
					FLinearColor::Transparent, EdgeColor, 2.0f, 0.0f);
			}
		}
	}
}
