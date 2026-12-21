// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NightmareItemTypes.h"

/**
 * Player-facing presentation of a rolled item: what it does, by how
 * much, and whether that helps or hurts. Pure functions so Specs can
 * pin the sign/color rules; the pickup world label and the HUD both
 * render from this so they can never disagree.
 */
struct FNightmareItemPresentation
{
	/** Player-facing item name matching the world model:
	 *  Stamina=medical box, Speed=rusted can, Jump=spray can. */
	FString ItemName;
	/** ASCII icon glyph for HUD slots (+ / >> / ^). */
	FString IconGlyph;
	/** Full label, e.g. "+STA +25", "-SPD x0.40 (6s)". */
	FString Label;
	/** Slot-sized label, e.g. "+25", "x0.40". */
	FString ShortLabel;
	bool bBeneficial = false;
	bool bHarmful = false;
	/** Green = beneficial, red = harmful, gray = neutral. */
	FLinearColor Color = FLinearColor(0.75f, 0.75f, 0.75f, 1.0f);
};

namespace NightmareItemPresentation
{
	FLinearColor BeneficialColor();
	FLinearColor HarmfulColor();
	FLinearColor NeutralColor();

	/**
	 * Jump benefit is judged on effective jump height, which scales
	 * with JumpHeightMultiplier^2 / GravityScale (v^2 / 2g): a
	 * x1.20 jump under x2.00 gravity is a debuff, not a buff.
	 */
	float EffectiveJumpHeightRatio(const FNightmareItemDef& Def);

	FNightmareItemPresentation Describe(const FNightmareItemDef& Def);

	/** Canonical name/glyph per effect type (world model identity). */
	FString ItemNameFor(ENightmareItemEffectType Type);
	/** ASCII name for the world TextRender label (default font has no CJK). */
	FString WorldItemNameFor(ENightmareItemEffectType Type);
	FString IconGlyphFor(ENightmareItemEffectType Type);
}
