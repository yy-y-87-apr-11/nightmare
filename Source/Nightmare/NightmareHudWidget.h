// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareHudTypes.h"
#include "NightmareHudWidget.generated.h"

class UBorder;
class UTextBlock;
class UVerticalBox;

/** In-game function bar: color-block stamina, inventory pips, status icons. Built in C++ (no .uasset). */
UCLASS()
class NIGHTMARE_API UNightmareHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UNightmareHudWidget(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|HUD")
	void ApplySnapshot(const FNightmareHudSnapshot& Snapshot);

	/** Transient pickup/use toast (bottom-center, fades out). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|HUD")
	void ShowToast(const FString& Text, const FLinearColor& Color);
	/** Centre hitmarker flash when a projectile hits an enemy. */
	void ShowHitmarker();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> StaminaBlockBorders;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> InventoryFillBorders;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> InventoryFrameBorders;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> StatusIconBorders;

	TArray<TObjectPtr<UTextBlock>> InventoryLabelTexts;
	TArray<TObjectPtr<UTextBlock>> InventoryGlyphTexts;
	TArray<TObjectPtr<UTextBlock>> InventoryNameTexts;
	TArray<TObjectPtr<UTextBlock>> StatusGlyphTexts;
	TArray<TObjectPtr<UTextBlock>> StatusCaptionTexts;

	UPROPERTY()
	TObjectPtr<UTextBlock> CrosshairText;
	UPROPERTY()
	TObjectPtr<UTextBlock> HitmarkerText;
	float HitmarkerTimeRemaining = 0.0f;
	UPROPERTY()
	TObjectPtr<UBorder> ToastBackdrop;
	UPROPERTY()
	TObjectPtr<UTextBlock> ToastText;
	float ToastTimeRemaining = 0.0f;

	UPROPERTY()
	TObjectPtr<UTextBlock> SelectedItemText;

	UPROPERTY()
	TObjectPtr<UTextBlock> TestModeText;

	UPROPERTY()
	TObjectPtr<UVerticalBox> TestModePanel;
};
