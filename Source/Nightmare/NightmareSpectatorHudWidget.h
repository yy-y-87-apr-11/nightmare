// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareSpectatorHudWidget.generated.h"

class UTextBlock;
class UBorder;
class UCanvasPanel;
class UImage;
class UTexture2D;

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
	/** e.g. "隊友存活 1 | 剩餘 4:32" — refreshed by the controller. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void SetStatusText(const FString& InStatus);
	/** Possession HUD (PIE 2026-12-29): while possessing, the
	 * observer signs hide and title+status show the possessed body
	 * instead. bShowPlayerMarkers keeps the through-wall survivor
	 * markers up while possessing an ENEMY, so the hunter can find
	 * the players (PIE 2026-12-30: otherwise unfindable). */
	void SetPossessionState(bool bPossessing, const FString& Detail,
		bool bShowPlayerMarkers = false);
	bool IsPossessionHudShown() const { return bPossessionShown; }
	/** Clear every transient observer state (possession title/detail,
	 * grab/channel/punch feedback, sign availability) back to the
	 * plain observer menu. Called on every death->observer and
	 * possessed-body transition so a stale "控制中" banner can never
	 * survive into the next state (PIE 2026-12-30). */
	void ResetObserverState();
	/** Acceptance evidence: top banner text + three signs on screen. */
	FString GetTitleTextForHud() const;
	FString GetStatusTextForHud() const;
	bool AreSignsVisibleForHud() const;
	/** Grab feedback (2026-12-29): light the LMB line once grabbed,
	 * pulse the RMB line while channeling, channel/hold bars. */
	void SetGrabFeedback(bool bGrabbing, float Channel01, float HoldRemaining01, bool bCanPossess);
	bool IsGrabFeedbackShown() const { return bGrabFeedbackShown; }
	/** Punch feedback: light the BREAK sign with hit count. */
	void SetPunchFeedback(int32 Hits, bool bActive);
	/** Three-sign observer HUD (user 2026-12-30, Soul Sacrifice
	 * save/sacrifice layout): GRAB left, POSSESS right, BREAK
	 * bottom-centre, big pictogram+word+key, no tutorial list.
	 * Available signs light; the sign being used glows and shakes. */
	void SetSignAvailability(bool bGrabAvailable, bool bPunchAvailable);
	/** Sign states for acceptance: 0 dim, 1 available, 2 active. */
	int32 GetGrabSignState() const { return GrabSignState; }
	int32 GetPossessSignState() const { return PossessSignState; }
	int32 GetBreakSignState() const { return BreakSignState; }
	int32 GetPunchHitsShown() const { return PunchHitsShown; }
	/** Hand-bone pose per side (0 open, 1 fingers curled, 2 fist):
	 * grabbing curls the left hand, channeling possess curls the
	 * right, punching an item fists both forward (2026-12-31). */
	int32 GetHandPoseForHud(bool bRightHand) const
	{ return bRightHand ? RightHandPose : LeftHandPose; }
	float GetChannel01Shown() const { return Channel01Shown; }
	/** Possessed-special leap HUD (PIE 2027-01-01): charge bar +
	 * predicted distance while holding Space, cooldown sweep after
	 * landing -- neither was readable before. */
	void SetLeapFeedback(bool bSpecial, float Charge01,
		float Cooldown01, float PreviewDistanceCm);
	bool IsLeapHudShown() const { return bLeapHudShown; }
	float GetLeapChargeShown() const { return LeapChargeShown; }

	/** Clamp a projected marker into the viewport edge (pure). */
	static FVector2D ClampMarkerToEdge(FVector2D Pos, FVector2D Size, float Margin, bool& bOutClamped);
	/** Visible ally markers last tick (acceptance evidence). */
	int32 GetVisibleMarkerCount() const { return VisibleMarkerCount; }
	/** Recompute ally markers; driven by controller tick (widget
	 * tick alone proved unreliable headless) and NativeTick. */
	void UpdateAllyMarkers(FVector2D GeomSize);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<UTextBlock> StatusTextBlock;
	UPROPERTY() TObjectPtr<UTextBlock> TitleTextBlock;
	bool bPossessionShown = false;
	bool bPlayerMarkersShown = false;
	FString PendingPossessionDetail;

	FString PendingStatus;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> MarkerLabels;
	// Sign order: 0 GRAB (left), 1 POSSESS (right), 2 BREAK (bottom).
	UPROPERTY() TArray<TObjectPtr<UCanvasPanel>> SignPanels;
	UPROPERTY() TArray<TObjectPtr<UBorder>> SignBacks;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> SignIcons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> SignWords;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> SignKeys;
	// Hand-bone images over the GRAB (left) / POSSESS (right) signs;
	// highlight tint + pose sprite carry the sign state on the hand.
	UPROPERTY() TArray<TObjectPtr<UImage>> HandImages;
	UPROPERTY() TArray<TObjectPtr<UImage>> HandGlowImages; // tinted halo copy behind each hand
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> HandTextures; // [side][pose] flattened
	int32 LeftHandPose = 0;
	int32 RightHandPose = 0;
	void RefreshSigns();
	void RefreshLeapHud();
	UPROPERTY() TObjectPtr<UTextBlock> LeapLabel;
	UPROPERTY() TObjectPtr<UBorder> LeapBarBack;
	UPROPERTY() TObjectPtr<UBorder> LeapBarFill;
	bool bLeapHudShown = false;
	float LeapChargeShown = 0.0f;
	float LeapCooldownShown = 0.0f;
	float LeapPreviewCmShown = 0.0f;
	bool bGrabAvailableShown = false;
	bool bPunchAvailableShown = false;
	bool bPunchActiveShown = false;
	int32 GrabSignState = 0;
	int32 PossessSignState = 0;
	int32 BreakSignState = 0;
	bool bGrabFeedbackShown = false;
	float Channel01Shown = 0.0f;
	float Hold01Shown = 0.0f;
	bool bCanPossessShown = false;
	int32 PunchHitsShown = 0;
	int32 VisibleMarkerCount = 0;
	FVector2D LastGeomSize = FVector2D(2560.0f, 1440.0f); // slate units, for hand sizing
};
