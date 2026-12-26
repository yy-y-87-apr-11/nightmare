// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Styling/SlateBrush.h"

// Minimal title-screen UI style (2026-12-25 simple redesign).
// Reference is only the general grammar of Souls-like title screens:
// the scene stays visible behind a light dim, one large letterspaced
// serif title, a hairline rule, and plain centred text for menu items.
// No heavy panels, ledger frames or boxed buttons; no copied logos,
// fonts or art -- everything here is original procedural Slate colour
// plus the project's existing OFL fonts. Function names from the
// previous gothic-panel style are kept so callers do not change, but
// the fills are now translucent veils instead of solid panels.
namespace NightmareGothicStyle
{
	// Veils, not panels: just enough darkness for text legibility
	// while the 3D scene remains visible behind the UI.
	inline FLinearColor PanelFill()    { return FLinearColor(0.0f, 0.0f, 0.0f, 0.34f); }
	inline FLinearColor PanelFillHud() { return FLinearColor(0.0f, 0.0f, 0.0f, 0.22f); }
	inline FLinearColor LeatherFill()  { return FLinearColor(0.0f, 0.0f, 0.0f, 0.0f); }
	inline FLinearColor InsetFill()    { return FLinearColor(0.0f, 0.0f, 0.0f, 0.16f); }
	inline FLinearColor SceneDim()     { return FLinearColor(0.0f, 0.0f, 0.0f, 0.55f); }

	inline FLinearColor Brass()        { return FLinearColor(0.66f, 0.55f, 0.34f, 0.90f); }
	inline FLinearColor BrassBright()  { return FLinearColor(0.92f, 0.78f, 0.48f, 1.00f); }
	inline FLinearColor BrassDim()     { return FLinearColor(0.48f, 0.40f, 0.26f, 0.55f); }
	inline FLinearColor Blood()        { return FLinearColor(0.58f, 0.08f, 0.08f, 0.92f); }
	inline FLinearColor BloodBright()  { return FLinearColor(0.78f, 0.14f, 0.11f, 1.00f); }
	inline FLinearColor Parchment()    { return FLinearColor(0.90f, 0.86f, 0.76f, 1.00f); }
	inline FLinearColor ParchmentDim() { return FLinearColor(0.66f, 0.62f, 0.54f, 0.88f); }
	inline FLinearColor Amber()        { return FLinearColor(0.95f, 0.72f, 0.36f, 1.00f); }
	inline FLinearColor MoonCold()     { return FLinearColor(0.70f, 0.78f, 0.90f, 1.00f); }
	inline FLinearColor Hairline()     { return FLinearColor(0.72f, 0.63f, 0.44f, 0.65f); }

	inline FSlateBrush MakeBrush(const FLinearColor& Fill, const FLinearColor& Outline,
		float OutlineWidth = 1.0f, float CornerRadius = 0.0f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(
			FVector4(CornerRadius, CornerRadius, CornerRadius, CornerRadius),
			FSlateColor(Outline), OutlineWidth);
		return Brush;
	}

	// Borderless veil: fill only, no outline frame.
	inline void ApplyPanelBrush(UBorder* Border, const FLinearColor& Fill,
		const FLinearColor& Outline, float OutlineWidth = 1.0f, float CornerRadius = 0.0f)
	{
		(void)Outline; (void)OutlineWidth; (void)CornerRadius;
		if (Border)
		{
			Border->SetBrush(MakeBrush(Fill, FLinearColor::Transparent, 0.0f, 0.0f));
		}
	}

	// Text-only menu button: invisible at rest, a faint warm glow and
	// a hairline brass edge on hover, blood tint when pressed.
	inline void ApplyButtonStyle(UButton* Button)
	{
		if (!Button)
		{
			return;
		}
		FButtonStyle Style = Button->GetStyle();
		Style.Normal   = MakeBrush(FLinearColor::Transparent, FLinearColor::Transparent, 0.0f);
		Style.Hovered  = MakeBrush(FLinearColor(0.85f, 0.66f, 0.34f, 0.13f), Brass(), 1.0f);
		Style.Pressed  = MakeBrush(FLinearColor(0.55f, 0.07f, 0.07f, 0.22f), BloodBright(), 1.0f);
		Style.Disabled = MakeBrush(FLinearColor::Transparent, FLinearColor::Transparent, 0.0f);
		Style.NormalPadding  = FMargin(12.0f, 4.0f);
		Style.PressedPadding = FMargin(12.0f, 4.0f);
		Button->SetStyle(Style);
	}
}
