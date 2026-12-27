// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareSpectatorHudWidget.generated.h"

class UTextBlock;

/**
 * Persistent observer banner shown while the local player is dead but
 * teammates still live (2026-12-27): the survivor HUD dies with the
 * pawn, so without this the spectator had only a 6-second debug toast
 * and no round clock. Owned by the PlayerController, not the pawn.
 */
UCLASS()
class NIGHTMARE_API UNightmareSpectatorHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** e.g. "隊友存活 1 · 剩餘 4:32" — refreshed by the controller. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void SetStatusText(const FString& InStatus);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY()
	TObjectPtr<UTextBlock> StatusTextBlock;

	FString PendingStatus;
};
