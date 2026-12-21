// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareGothicOrnamentWidget.generated.h"

UENUM(BlueprintType)
enum class ENightmareGothicOrnamentMode : uint8
{
	MenuBackdrop,
	HudFrame,
	Divider
};

// Original procedural gothic ornament (pointed arches, rose window,
// thorn vines, candles, blood drips, rune ticks). No external art;
// atmosphere only, no copied game assets/icons.
UCLASS()
class NIGHTMARE_API UNightmareGothicOrnamentWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gothic")
	ENightmareGothicOrnamentMode Mode = ENightmareGothicOrnamentMode::MenuBackdrop;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
