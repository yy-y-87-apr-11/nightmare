// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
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
#include "NightmareGothicOrnamentWidget.h"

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
	static FLinearColor GothicPanel() { return FLinearColor(0.015f, 0.012f, 0.018f, 0.78f); }
	static FLinearColor GothicBrass() { return FLinearColor(0.55f, 0.42f, 0.20f, 0.95f); }
	static FLinearColor GothicBlood() { return FLinearColor(0.48f, 0.04f, 0.05f, 0.95f); }
	static FLinearColor GothicParchment() { return FLinearColor(0.84f, 0.78f, 0.62f, 1.0f); }
	static FLinearColor GothicMuted() { return FLinearColor(0.52f, 0.48f, 0.40f, 0.85f); }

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
		ApplyGothicBrush(Border, Color, GothicBrass(), 1.0f, 1.0f);
		Border->SetPadding(FMargin(0.0f));
		return Border;
	}

	static UBorder* MakeDiamond(UWidgetTree* Tree, const FName& Name, const FLinearColor& Color)
	{
		UBorder* Diamond = MakeColorBorder(Tree, Name, Color);
		Diamond->SetRenderTransformAngle(45.0f);
		return Diamond;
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

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	UBorder* ClusterBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ClusterBackdrop"));
	ApplyGothicBrush(ClusterBackdrop, GothicPanel(), GothicBrass(), 1.0f, 2.0f);
	ClusterBackdrop->SetPadding(FMargin(14.0f, 12.0f));
	ClusterBackdrop->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* ClusterSlot = RootCanvas->AddChildToCanvas(ClusterBackdrop))
	{
		ClusterSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
		ClusterSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		ClusterSlot->SetPosition(FVector2D(28.0f, 62.0f));
		ClusterSlot->SetAutoSize(true);
	}

	UNightmareGothicOrnamentWidget* HudOrnament = WidgetTree->ConstructWidget<UNightmareGothicOrnamentWidget>(
		UNightmareGothicOrnamentWidget::StaticClass(), TEXT("HudOrnament"));
	HudOrnament->Mode = ENightmareGothicOrnamentMode::HudFrame;
	HudOrnament->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* OrnSlot = RootCanvas->AddChildToCanvas(HudOrnament))
	{
		OrnSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		OrnSlot->SetOffsets(FMargin(0.0f));
	}

	UVerticalBox* Cluster = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Cluster"));
	ClusterBackdrop->AddChild(Cluster);

	// Ornament header: diamond - rule - diamond (rune-like, procedural).
	{
		UHorizontalBox* Ornament = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("OrnamentRow"));
		if (UVerticalBoxSlot* OrnSlot = Cluster->AddChildToVerticalBox(Ornament))
		{
			OrnSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 7.0f));
		}
		USizeBox* LeftDia = MakeSizedBox(WidgetTree, TEXT("OrnDiaL"), 7.0f, 7.0f);
		LeftDia->AddChild(MakeDiamond(WidgetTree, TEXT("OrnDiaLBorder"), GothicBlood()));
		AddRowChild(Ornament, LeftDia, FMargin(0.0f, 0.0f, 6.0f, 0.0f), VAlign_Center);
		USizeBox* Rule = MakeSizedBox(WidgetTree, TEXT("OrnRule"), 196.0f, 1.0f);
		Rule->AddChild(MakeColorBorder(WidgetTree, TEXT("OrnRuleBorder"), GothicBrass()));
		AddRowChild(Ornament, Rule, FMargin(0.0f), VAlign_Center);
		USizeBox* RightDia = MakeSizedBox(WidgetTree, TEXT("OrnDiaR"), 7.0f, 7.0f);
		RightDia->AddChild(MakeDiamond(WidgetTree, TEXT("OrnDiaRBorder"), GothicBlood()));
		AddRowChild(Ornament, RightDia, FMargin(6.0f, 0.0f, 0.0f, 0.0f), VAlign_Center);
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
		USizeBox* BarBox = MakeSizedBox(WidgetTree, TEXT("StaminaBarBox"), 220.0f, 18.0f);
		StaminaBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("StaminaBar"));
		FProgressBarStyle BarStyle;
		BarStyle.BackgroundImage = FSlateBrush();
		BarStyle.BackgroundImage.DrawAs = ESlateBrushDrawType::RoundedBox;
		BarStyle.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.05f, 0.03f, 0.03f, 0.90f));
		BarStyle.BackgroundImage.OutlineSettings = FSlateBrushOutlineSettings(
			FVector4(2.0f, 2.0f, 2.0f, 2.0f), FSlateColor(GothicBrass()), 1.0f);
		BarStyle.FillImage = FSlateBrush();
		BarStyle.FillImage.DrawAs = ESlateBrushDrawType::RoundedBox;
		BarStyle.FillImage.TintColor = FSlateColor(FLinearColor::White);
		BarStyle.FillImage.OutlineSettings = FSlateBrushOutlineSettings(
			FVector4(2.0f, 2.0f, 2.0f, 2.0f), FSlateColor(FLinearColor::Transparent), 0.0f);
		StaminaBar->SetWidgetStyle(BarStyle);
		StaminaBar->SetPercent(1.0f);
		StaminaBar->SetFillColorAndOpacity(UNightmareHudLayout::HeadFillColor());
		BarBox->AddChild(StaminaBar);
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
			68.0f,
			64.0f);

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

		// Corner diamonds on each slot frame.
		for (int32 Corner = 0; Corner < 2; ++Corner)
		{
			USizeBox* DiaBox = MakeSizedBox(WidgetTree,
				*FString::Printf(TEXT("InvDiaBox_%d_%d"), Index, Corner), 6.0f, 6.0f);
			DiaBox->AddChild(MakeDiamond(WidgetTree,
				*FString::Printf(TEXT("InvDia_%d_%d"), Index, Corner), GothicBrass()));
			if (UOverlaySlot* DiaSlot = Overlay->AddChildToOverlay(DiaBox))
			{
				DiaSlot->SetHorizontalAlignment(Corner == 0 ? HAlign_Left : HAlign_Right);
				DiaSlot->SetVerticalAlignment(VAlign_Top);
				DiaSlot->SetPadding(FMargin(-2.0f, -2.0f, -2.0f, 0.0f));
			}
		}

		InventoryFrameBorders.Add(Frame);
		InventoryFillBorders.Add(Fill);
		AddRowChild(InventoryRow, Box, FMargin(0.0f, 0.0f, 8.0f, 0.0f), VAlign_Center);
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
	USizeBox* SelBox = MakeSizedBox(WidgetTree, TEXT("SelectedItemBox"), 220.0f, 22.0f);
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
			42.0f,
			42.0f);
		UOverlay* IconOverlay = WidgetTree->ConstructWidget<UOverlay>(
			UOverlay::StaticClass(), *FString::Printf(TEXT("IconOverlay_%d"), Index));
		Box->AddChild(IconOverlay);
		UBorder* Icon = MakeColorBorder(
			WidgetTree,
			*FString::Printf(TEXT("StatusIcon_%d"), Index),
			FLinearColor(0.05f, 0.04f, 0.04f, 0.55f));
		ApplyGothicBrush(Icon, FLinearColor(0.05f, 0.04f, 0.04f, 0.55f), GothicBrass(), 1.0f, 21.0f);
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

	ToastBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ToastBackdrop"));
	ApplyGothicBrush(ToastBackdrop, GothicPanel(), GothicBrass(), 1.0f, 2.0f);
	ToastBackdrop->SetPadding(FMargin(22.0f, 8.0f));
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
		ToastBackdrop->AddChild(ToastStack);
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
	ApplyGothicBrush(RoundClockBackdrop, GothicPanel(), GothicBrass(), 1.0f, 2.0f);
	RoundClockBackdrop->SetPadding(FMargin(20.0f, 6.0f));
	RoundClockBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* ClockSlot = RootCanvas->AddChildToCanvas(RoundClockBackdrop))
	{
		ClockSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		ClockSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		ClockSlot->SetPosition(FVector2D(0.0f, 18.0f));
		ClockSlot->SetAutoSize(true);
	}
	{
		UVerticalBox* ClockStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RoundClockStack"));
		RoundClockBackdrop->AddChild(ClockStack);
		CountdownText = MakeHudText(WidgetTree, TEXT("CountdownText"), 34);
		ClockStack->AddChildToVerticalBox(CountdownText);
		PhaseLabelText = MakeHudText(WidgetTree, TEXT("PhaseLabelText"), 15);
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
	ApplyGothicBrush(AmmoBackdrop, GothicPanel(), GothicBrass(), 1.0f, 2.0f);
	AmmoBackdrop->SetPadding(FMargin(18.0f, 8.0f));
	AmmoBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* AmmoSlot = RootCanvas->AddChildToCanvas(AmmoBackdrop))
	{
		AmmoSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
		AmmoSlot->SetAlignment(FVector2D(1.0f, 1.0f));
		AmmoSlot->SetPosition(FVector2D(-28.0f, -28.0f));
		AmmoSlot->SetAutoSize(true);
	}
	AmmoText = MakeHudText(WidgetTree, TEXT("AmmoText"), 26);
	AmmoBackdrop->AddChild(AmmoText);

	// Phase announcement: flashing screen edge + large centred title.
	// Added last so it draws above the cluster, clock and toast.
	AnnouncementEdgeBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AnnouncementEdge"));
	ApplyGothicBrush(AnnouncementEdgeBorder, FLinearColor::Transparent, GothicBlood(), 6.0f, 2.0f);
	AnnouncementEdgeBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* EdgeSlot = RootCanvas->AddChildToCanvas(AnnouncementEdgeBorder))
	{
		EdgeSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		EdgeSlot->SetOffsets(FMargin(3.0f));
	}
	AnnouncementBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AnnouncementBackdrop"));
	ApplyGothicBrush(AnnouncementBackdrop, GothicPanel(), GothicBlood(), 1.5f, 2.0f);
	AnnouncementBackdrop->SetPadding(FMargin(42.0f, 16.0f));
	AnnouncementBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* AnnSlot = RootCanvas->AddChildToCanvas(AnnouncementBackdrop))
	{
		AnnSlot->SetAnchors(FAnchors(0.5f, 0.30f, 0.5f, 0.30f));
		AnnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		AnnSlot->SetAutoSize(true);
	}
	{
		UVerticalBox* AnnStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AnnouncementStack"));
		AnnouncementBackdrop->AddChild(AnnStack);
		AnnouncementTitleText = MakeHudText(WidgetTree, TEXT("AnnouncementTitle"), 46);
		AnnStack->AddChildToVerticalBox(AnnouncementTitleText);
		AnnouncementSubtitleText = MakeHudText(WidgetTree, TEXT("AnnouncementSubtitle"), 20);
		AnnouncementSubtitleText->SetColorAndOpacity(FSlateColor(GothicParchment()));
		if (UVerticalBoxSlot* SubSlot = AnnStack->AddChildToVerticalBox(AnnouncementSubtitleText))
		{
			SubSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
		}
	}

	return Super::RebuildWidget();
}

void UNightmareHudWidget::ApplySnapshot(const FNightmareHudSnapshot& Snapshot)
{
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
		AmmoBackdrop->SetVisibility(Snapshot.AmmoText.IsEmpty()
			? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (AmmoText)
	{
		AmmoText->SetText(FText::FromString(Snapshot.AmmoText));
		AmmoText->SetColorAndOpacity(FSlateColor(Snapshot.AmmoColor));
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
			InventoryFillBorders[Index]->SetBrushColor(Fill);
		}
		if (InventoryFrameBorders.IsValidIndex(Index) && InventoryFrameBorders[Index])
		{
			InventoryFrameBorders[Index]->SetBrushColor(Frame);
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
		SelectedItemText->SetVisibility(Snapshot.SelectedItemLabel.IsEmpty()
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
			StatusIconBorders[Index]->SetBrushColor(Snapshot.StatusIcons[Index].Color);
		}
		else
		{
			StatusIconBorders[Index]->SetBrushColor(FLinearColor(0.05f, 0.04f, 0.04f, 0.4f));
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
		NightmareHudWidgetPrivate::GothicPanel(), Color, 1.5f, 2.0f);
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
					FLinearColor::Transparent, EdgeColor, 6.0f, 2.0f);
			}
		}
	}
}
