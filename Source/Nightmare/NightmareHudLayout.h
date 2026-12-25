// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NightmareHudTypes.h"
#include "NightmareHudLayout.generated.h"

class UNightmareInventoryComponent;

/** Pure HUD presentation helpers. Specs cover fill / occupancy / test-mode text. */
UCLASS()
class NIGHTMARE_API UNightmareHudLayout : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor HeadFillColor();

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor TailFillColor();

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor ReservedBlockColor();

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor DimBlockColor(const FLinearColor& FillColor);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor EmptyInventoryFillColor();

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor OccupiedInventoryFillColor(ENightmareItemEffectType EffectType);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor InventoryFrameColor(bool bOccupied, bool bSelected);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static TArray<FNightmareHudStaminaBlock> BuildStaminaBlocks(
		float Current,
		float Max,
		int32 ActiveCount,
		int32 ReservedCount);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static TArray<FNightmareHudInventorySlot> BuildInventorySlots(
		const TArray<bool>& Occupied,
		const TArray<ENightmareItemEffectType>& Effects,
		int32 SelectedIndex);

	/** Same, with rolled defs so slots carry effect labels/colors. */
	static TArray<FNightmareHudInventorySlot> BuildInventorySlots(
		const TArray<bool>& Occupied,
		const TArray<FNightmareItemDef>& Defs,
		int32 SelectedIndex);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|HUD")
	static void ApplyInventoryToInput(
		UPARAM(ref) FNightmareHudBuildInput& Input,
		const UNightmareInventoryComponent* Inventory,
		int32 SelectedIndex);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static TArray<FNightmareHudStatusIcon> BuildStatusIcons(const FNightmareHudBuildInput& Input);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static TArray<FString> BuildTestLines(const FNightmareHudBuildInput& Input);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FNightmareHudSnapshot BuildSnapshot(const FNightmareHudBuildInput& Input);

	/** Continuous bar fill 0..1; 0 when Max <= 0 or Current <= 0. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static float StaminaRatio(float Current, float Max);

	/** Bar colour by ratio: dried blood when low, bright blood when full. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor StaminaBarColorForRatio(float Ratio);

	/** Countdown colour: parchment, brass under 60s, blood under 30s. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static FLinearColor CountdownColorForRemaining(float RemainingSeconds);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static int32 CountFilledStaminaBlocks(const TArray<FNightmareHudStaminaBlock>& Blocks);

	/** C fade logic target opacity: calm ledger recedes, urgent pins. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static float HudTargetOpacity(bool bUrgent);

	/** Urgency for fade logic: low stamina, empty/reloading magazine,
	 *  active threat, or a teammate down. Pure for spec coverage. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	static bool IsHudUrgent(const FNightmareHudBuildInput& Input, float StaminaRatio);
};
