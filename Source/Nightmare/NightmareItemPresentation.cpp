// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareItemPresentation.h"

namespace NightmareItemPresentation
{

FLinearColor BeneficialColor()
{
	return FLinearColor(0.25f, 1.0f, 0.35f, 1.0f);
}

FLinearColor HarmfulColor()
{
	return FLinearColor(1.0f, 0.22f, 0.18f, 1.0f);
}

FLinearColor NeutralColor()
{
	return FLinearColor(0.75f, 0.75f, 0.75f, 1.0f);
}

float EffectiveJumpHeightRatio(const FNightmareItemDef& Def)
{
	const float Gravity = FMath::Max(0.01f, Def.GravityScale);
	return (Def.JumpHeightMultiplier * Def.JumpHeightMultiplier) / Gravity;
}

namespace
{
	// Dead band so a x1.01 roll does not scream green/red.
	constexpr float NeutralBand = 0.02f;

	void Classify(FNightmareItemPresentation& Out, float SignedGoodness)
	{
		Out.bBeneficial = SignedGoodness > NeutralBand;
		Out.bHarmful = SignedGoodness < -NeutralBand;
		Out.Color = Out.bBeneficial ? BeneficialColor()
			: Out.bHarmful ? HarmfulColor()
			: NeutralColor();
	}

	const TCHAR* SignPrefix(const FNightmareItemPresentation& P)
	{
		return P.bBeneficial ? TEXT("+") : P.bHarmful ? TEXT("-") : TEXT("=");
	}
}

FString ItemNameFor(ENightmareItemEffectType Type)
{
	switch (Type)
	{
	case ENightmareItemEffectType::Speed: return TEXT("鏽罐");
	case ENightmareItemEffectType::Jump: return TEXT("噴霧罐");
	default: return TEXT("醫療箱");
	}
}

FString WorldItemNameFor(ENightmareItemEffectType Type)
{
	switch (Type)
	{
	case ENightmareItemEffectType::Speed: return TEXT("RUST CAN");
	case ENightmareItemEffectType::Jump: return TEXT("SPRAY CAN");
	default: return TEXT("MED KIT");
	}
}

FString IconGlyphFor(ENightmareItemEffectType Type)
{
	switch (Type)
	{
	case ENightmareItemEffectType::Speed: return TEXT(">>");
	case ENightmareItemEffectType::Jump: return TEXT("^");
	default: return TEXT("+");
	}
}

FNightmareItemPresentation Describe(const FNightmareItemDef& Def)
{
	FNightmareItemPresentation Out;
	Out.ItemName = ItemNameFor(Def.EffectType);
	Out.IconGlyph = IconGlyphFor(Def.EffectType);
	switch (Def.EffectType)
	{
	case ENightmareItemEffectType::Stamina:
		Classify(Out, Def.StaminaDeltaOnUse / 10.0f);
		Out.Label = FString::Printf(TEXT("%sSTA %+.0f"), SignPrefix(Out), Def.StaminaDeltaOnUse);
		Out.ShortLabel = FString::Printf(TEXT("%+.0f"), Def.StaminaDeltaOnUse);
		break;
	case ENightmareItemEffectType::Speed:
		Classify(Out, Def.SpeedMultiplier - 1.0f);
		Out.Label = FString::Printf(TEXT("%sSPD x%.2f (%.0fs)"),
			SignPrefix(Out), Def.SpeedMultiplier, Def.EffectDuration);
		Out.ShortLabel = FString::Printf(TEXT("x%.2f"), Def.SpeedMultiplier);
		break;
	case ENightmareItemEffectType::Jump:
	{
		const float Ratio = EffectiveJumpHeightRatio(Def);
		Classify(Out, Ratio - 1.0f);
		Out.Label = FString::Printf(TEXT("%sJMP x%.2f Gx%.2f (%.0fs)"),
			SignPrefix(Out), Def.JumpHeightMultiplier, Def.GravityScale, Def.EffectDuration);
		Out.ShortLabel = FString::Printf(TEXT("x%.2f"), Def.JumpHeightMultiplier);
		break;
	}
	}
	return Out;
}

} // namespace NightmareItemPresentation
