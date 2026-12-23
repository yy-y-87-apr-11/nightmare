// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareFailPopupWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNightmareFailContinueSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNightmareFailReturnToMenuSignature);

/**
 * Settlement modal (win/lose) with 10s auto-return countdown.
 * Title text is structured, one field per line:
 *   line 1: outcome headline
 *   line 2: subtitle
 *   line 3+: settlement stats (grade / score / kills / pickups)
 * Each field renders in its own centred block inside a gothic panel,
 * so long stats can never overflow the panel or collide with the
 * countdown (2026-12-23 PIE: stats ran off-panel, countdown digit
 * overlapped the grade line, buttons fell outside the panel).
 */
UCLASS()
class NIGHTMARE_API UNightmareFailPopupWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmareFailContinueSignature OnContinueClicked;

	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmareFailReturnToMenuSignature OnReturnToMenuClicked;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void RefreshCountdown(int32 DisplaySeconds);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void SetTitleText(const FText& InTitle);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION()
	void HandleContinueClicked();

	UFUNCTION()
	void HandleReturnToMenuClicked();

private:
	void ApplyPendingTitle();

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleTextBlock;

	UPROPERTY()
	TObjectPtr<UTextBlock> SubtitleTextBlock;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatsTextBlock;

	UPROPERTY()
	TObjectPtr<UTextBlock> CountdownText;

	FText PendingTitle;
	int32 PendingCountdownSeconds = 10;

	UPROPERTY()
	TObjectPtr<UButton> ContinueButton;

	UPROPERTY()
	TObjectPtr<UButton> ReturnToMenuButton;
};
