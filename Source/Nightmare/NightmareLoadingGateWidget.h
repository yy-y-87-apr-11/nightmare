// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareLoadingGateWidget.generated.h"

class UProgressBar;
class UTextBlock;

/**
 * Full-screen gothic loading veil shown by UNightmarePerfSubsystem while
 * shaders / PSO / textures warm up, before the main menu becomes
 * interactive. Minimal by design: title, hairline, one progress bar,
 * one status line. The veil itself is hit-test visible so menu clicks
 * cannot land underneath it. Original procedural Slate + project OFL
 * fonts, same grammar as the title screen (NightmareGothicStyle).
 */
UCLASS()
class NIGHTMARE_API UNightmareLoadingGateWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Percent 0..1 (clamped); Status is the small line under the bar. */
	void SetGateProgress(float Percent, const FString& Status);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY()
	TObjectPtr<UProgressBar> ProgressBar;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> PercentText;

	float LastPercent = 0.0f;
};
