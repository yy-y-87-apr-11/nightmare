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
	Divider,
	/** B blood-moon medallion: phase/result symbol (batch 2). */
	BloodMoon,
	/** Panel dressing (UI remake): double brass rules, corner
	 *  diamonds, wood-plank seams and candle sheen over a panel rect.
	 *  Original procedural drawing, not ZBrush work. */
	PanelFrame
};

// Original gothic ornament (pointed arches, rose window, thorn vines,
// candles, blood drips, rune ticks). Draws ZBrush-baked relief sprites
// (/Game/UI/Gothic/T_Gothic_*_Relief) when imported, procedural line
// art otherwise. Atmosphere only, no copied game assets/icons.
// MenuBackdrop additionally animates procedurally (drifting fog bands,
// candle flicker, slow rose-tracery rotation, rising dust motes and a
// breathing moonlight halo behind the rose window) so the menu does
// not sit on a frozen backdrop; that motion is original procedural
// drawing in NativePaint, NOT new ZBrush work. HudFrame/Divider stay
// static (NativeTick returns immediately for them). BloodMoon is
// original procedural line/box drawing, not ZBrush work.
UCLASS()
class NIGHTMARE_API UNightmareGothicOrnamentWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gothic")
	ENightmareGothicOrnamentMode Mode = ENightmareGothicOrnamentMode::MenuBackdrop;
	/** BloodMoon only: 0 = full pale moon, 1 = shadow has crossed and
	 *  the remaining crescent is blood red (round progress). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gothic")
	float MoonPhase = 0.0f;
	/** BloodMoon only: force the blood-red disc (announcement/result). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gothic")
	bool bBloodMoon = false;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	// MenuBackdrop only: throttled repaint driver for the animated
	// backdrop (30 Hz is plenty for fog/flicker and keeps the Slate
	// repaint cost off the frame budget). Other modes return at once.
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
private:
	float RepaintAccumulator = 0.0f;
};
