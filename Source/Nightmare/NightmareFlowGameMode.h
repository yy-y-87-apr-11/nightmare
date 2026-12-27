// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NightmareDevGameMode.h"
#include "NightmareFlowTypes.h"
#include "NightmareRoundTypes.h"
#include "NightmareSfxSubsystem.h"
#include "NightmareFlowGameMode.generated.h"

class ANightmareFlowPlayerController;
class ANightmareCompanionActor;
class AExponentialHeightFog;
class APostProcessVolume;
class ADirectionalLight;

/** Extends dev GameMode with U1–U8 menu / fail-popup flow on the same dev map. */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareFlowGameMode : public ANightmareDevGameMode
{
	GENERATED_BODY()

public:
	ANightmareFlowGameMode();

	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void Tick(float DeltaSeconds) override;
	/** Host authority: eliminate one player into floating spectator (M1). */
	void EliminatePlayer(APlayerController* PlayerController);
	int32 GetHumanPlayerCount() const;
	/** Team cap 4: players + NPC companions <= 4 (humans count too). */
	static int32 EffectiveCompanionCount(int32 Requested, int32 HumanCount)
	{
		return FMath::Clamp(FMath::Min(Requested, 4 - HumanCount), 0, 3);
	}

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void StartGameplay(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void ReturnToMainMenu(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void RestartRound(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void EnterFailedPopupPhase(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void EnterWonPopupPhase(APlayerController* PlayerController);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow")
	ENightmareFlowPhase GetFlowPhase() const { return FlowPhase; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow")
	bool IsGameplayActive() const { return FlowPhase == ENightmareFlowPhase::Playing; }

	/** 300s round clock (authority; replicated via GameState). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Round")
	float GetRoundElapsedSeconds() const { return RoundElapsedSeconds; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Round")
	ENightmareRoundPhase GetRoundPhase() const { return RoundPhase; }

	/**
	 * Acceptance/debug only: jump the round clock (authority, Playing).
	 * Phase and surge schedule are fast-forwarded silently so the win
	 * path can be exercised without waiting 300s or burst-spawning
	 * every skipped wave; the next TickRound/Check settles normally.
	 */
	void DebugSetRoundElapsedSeconds(float NewElapsedSeconds);
	/** Capture/debug only: set clock and immediately apply round visuals. */
	void DebugSetRoundElapsedAndApplyVisuals(float NewElapsedSeconds);

	/** L4D2 team: slot 0 local player, slots 1..3 AI companions. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	int32 GetAliveCompanionCount() const;

	/** AI companions to spawn (0..3, default 1; UI will select later). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Companion", meta = (ClampMin = "0", ClampMax = "3"))
	int32 CompanionCount = 1;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	void SetCompanionCount(int32 Count) { CompanionCount = FMath::Clamp(Count, 0, 3); }

	/**
	 * Multiplayer reservation: a human takes a survivor slot; that
	 * slot's AI companion is despawned so the human pawn replaces it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	void OnHumanTookSlot(int32 Slot);

protected:
	void SetFlowPhase(ENightmareFlowPhase NewPhase);
	/** Resets clock/phase/stats and applies Exploration tuning. Call after
	 *  pawns+companions exist, before initial spawns. */
	void ResetRoundState();
	void TickRound(float DeltaSeconds);
	void ApplyRoundTuning(const FNightmareRoundTuning& Tuning, bool bForceVisuals);
	void ApplyRoundVisuals(const FNightmareRoundTuning& Tuning);
	void RestoreRoundVisuals();
	void FireRoundCue(ENightmareRoundPhase Phase);
	void TriggerRoundEvent();
	/** Fire one scheduled horde surge (burst + log; mid-phase surges
	 *  also toast/cue, phase-aligned ones ride the phase announcement). */
	void TriggerSurgeEvent(int32 SurgeIndex);
	/** Large announcement (title + phase/remaining subtitle) + round
	 *  cue to every player's screen. */
	void BroadcastRoundAnnouncement(
		const FString& Text, const FLinearColor& Color,
		ENightmareRoundCue Cue, bool bPlayCue);
	void FinalizeSettlement(bool bWon);
	int32 CountAliveTeammates() const;
	int32 CountTotalTeammates() const;
	void CheckEliminationAndWin();
	void SetSpawnersActive(bool bActive);
	void ResetSpawnerSessions();
	void SpawnInitialSessionActors();
	void SetWorldActorsFrozen(bool bFrozen);
	void SpawnCompanions(APawn* LeaderPawn);
	void DespawnCompanions();
	void ResetCompanionsToFormation(APawn* LeaderPawn);

	UPROPERTY()
	TArray<TObjectPtr<ANightmareCompanionActor>> Companions;
	void DestroyLiveProjectiles();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Flow")
	ENightmareFlowPhase FlowPhase;

	// --- 300s round state (authority only; GameState replicates it) ---
	float RoundElapsedSeconds = 0.0f;
	ENightmareRoundPhase RoundPhase = ENightmareRoundPhase::Exploration;
	bool bRoundEventFired = false;
	bool bFinishedCueFired = false;
	/** Next horde surge to fire (index into NightmareRound surges). */
	int32 NextSurgeIndex = 0;
	int32 RoundTotalTeammates = 0;
	float RoundVisualSyncTimer = 0.0f;

	// Art-pass baselines captured once at first round start so the curve
	// scales the verified look instead of replacing it.
	bool bFogBaselineCaptured = false;
	bool bPostBaselineCaptured = false;
	TWeakObjectPtr<AExponentialHeightFog> RoundFogActor;
	TWeakObjectPtr<APostProcessVolume> RoundPostProcessVolume;
	TWeakObjectPtr<ADirectionalLight> RoundMoonLight;
	FLinearColor BaselineMoonColor = FLinearColor(0.62f, 0.72f, 0.95f);
	float BaselineFogDensity = 0.0f;
	float BaselineFogExtinctionScale = 4.0f;
	FLinearColor BaselineFogInscattering = FLinearColor(0.34f, 0.40f, 0.46f);
	float BaselineVignetteIntensity = 0.0f;
	float BaselineSceneFringeIntensity = 0.0f;
	float BaselineFilmGrainIntensity = 0.0f;
};
