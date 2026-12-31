// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareHudTypes.h"
#include "NightmareHudWidget.generated.h"

class UBorder;
class UImage;
class UProgressBar;
class UTextBlock;
class UVerticalBox;
class UNightmareGothicOrnamentWidget;

/** In-game HUD, batch 2 A+B+C hybrid: A ledger layout (bottom-left
 *  stamina/items, left-side teammate rows, bottom-right magazine,
 *  slim top-centre clock), B blood-moon medallion for clock phase /
 *  announcement, C fade logic (calm recedes, urgent pins opaque).
 *  Built in C++ (no .uasset). */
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
	/** Possession blood-red vignette (head-splitting borrowed
	 * body): Creeping Veins flipbook with the vein strokes
	 * stripped out (Scripts/make_possession_vignette_sheet.py),
	 * vignette only, rendered at about half the former opacity
	 * so it does not fight the view; heartbeat pulse retained.
	 * Falls back to layered red borders when the material is
	 * missing. Shown while possessing an NPC companion or an
	 * enemy. */
	void SetPossessionVeinsVisible(bool bVisible);
	bool IsPossessionVeinsVisible() const { return bPossessionVeins; }
	/** True when the Creeping Veins flipbook built (vs border fallback). */
	bool IsPossessionVeinRemixActive() const { return bPossessionVeinRemix; }

	/**
	 * Phase-entry announcement: large centred title + phase/remaining
	 * subtitle + pulsing screen-edge border, held for several seconds
	 * to match the (long) round cue. Replaces the small bottom toast
	 * for phase/surge events, which were easy to miss entirely.
	 */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|HUD")
	void ShowAnnouncement(const FString& Title, const FString& Subtitle, const FLinearColor& Color);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** A ledger panel (bottom-left) + C fade state. */
	UPROPERTY()
	TObjectPtr<UBorder> LedgerBackdrop;
	float CurrentHudOpacity = 1.0f;
	float TargetHudOpacity = 1.0f;
	float LastStaminaRatio = 1.0f;
	UPROPERTY()
	TObjectPtr<UProgressBar> StaminaBar;
	UPROPERTY()
	TObjectPtr<UTextBlock> StaminaLabelText;
	/** Top-centre round clock: countdown m:ss + phase name. */
	UPROPERTY()
	TObjectPtr<UBorder> RoundClockBackdrop;
	UPROPERTY()
	TObjectPtr<UTextBlock> CountdownText;
	UPROPERTY()
	TObjectPtr<UTextBlock> PhaseLabelText;
	/** B blood-moon medallions: clock (phase shadow) + announcement. */
	UPROPERTY()
	TObjectPtr<UNightmareGothicOrnamentWidget> ClockMoon;
	UPROPERTY()
	TObjectPtr<UNightmareGothicOrnamentWidget> AnnouncementMoon;
	/** Phase announcement overlay + flashing screen edge. */
	UPROPERTY()
	TObjectPtr<UBorder> AnnouncementBackdrop;
	UPROPERTY()
	TObjectPtr<UTextBlock> AnnouncementTitleText;
	UPROPERTY()
	TObjectPtr<UTextBlock> AnnouncementSubtitleText;
	UPROPERTY()
	TObjectPtr<UBorder> AnnouncementEdgeBorder;
	TArray<TObjectPtr<UBorder>> PossessionVeinBorders;
	TObjectPtr<UImage> PossessionVeinImage;
	TObjectPtr<class UMaterialInstanceDynamic> PossessionVeinMID;
	bool bPossessionVeinRemix = false;
	bool bPossessionVeins = false;
	float PossessionVeinTime = 0.0f;
	float AnnouncementTimeRemaining = 0.0f;
	float AnnouncementDuration = 0.0f;
	FLinearColor AnnouncementColor = FLinearColor::White;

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
	/** Bottom-right magazine counter. */
	UPROPERTY()
	TObjectPtr<UBorder> AmmoBackdrop;
	UPROPERTY()
	TObjectPtr<UTextBlock> AmmoText;
	UPROPERTY()
	TObjectPtr<UTextBlock> AmmoCaptionText;
	TArray<TObjectPtr<UBorder>> AmmoPipBorders;
	/** Grenade cluster left of the magazine: drawn icon + stock pips. */
	TArray<TObjectPtr<UBorder>> GrenadeIconBorders;
	TArray<TObjectPtr<UBorder>> GrenadePipBorders;
	UPROPERTY()
	TObjectPtr<UTextBlock> GrenadeKeyText;
	/** Left-side teammate ledger rows (max 3). */
	UPROPERTY()
	TObjectPtr<UBorder> TeammateBackdrop;
	TArray<TObjectPtr<UBorder>> TeammateRowBorders;
	TArray<TObjectPtr<UTextBlock>> TeammateNameTexts;
	TArray<TObjectPtr<UProgressBar>> TeammateBars;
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
