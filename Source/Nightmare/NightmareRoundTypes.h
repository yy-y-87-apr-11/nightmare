// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NightmareRoundTypes.generated.h"

/**
 * 300-second round structure (pure logic, no World required for Specs):
 *   Exploration  [0, 60)
 *   Escalation   [60, 150)
 *   Event        one-shot trigger at t=150 (supply-drop surge); cue-only,
 *                PhaseForElapsed never returns it — at t=150 the round is
 *                already in Frenzy.
 *   Frenzy       [150, 240)
 *   LastStand    [240, 300)
 *   Finished     [300, ...)
 */
UENUM(BlueprintType)
enum class ENightmareRoundPhase : uint8
{
	Exploration UMETA(DisplayName = "Exploration"),
	Escalation UMETA(DisplayName = "Escalation"),
	/** Transient cue-only phase fired once when crossing t=150. */
	Event UMETA(DisplayName = "Event"),
	Frenzy UMETA(DisplayName = "Frenzy"),
	LastStand UMETA(DisplayName = "Last Stand"),
	Finished UMETA(DisplayName = "Finished"),
};

UENUM(BlueprintType)
enum class ENightmareRoundGrade : uint8
{
	S UMETA(DisplayName = "S"),
	A UMETA(DisplayName = "A"),
	B UMETA(DisplayName = "B"),
	C UMETA(DisplayName = "C"),
};

/** Difficulty / presentation knobs driven by the round clock. */
USTRUCT(BlueprintType)
struct FNightmareRoundTuning
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float EnemySpawnIntervalMin = 10.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float EnemySpawnIntervalMax = 14.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	int32 MaxAliveEnemies = 4;

	/**
	 * Multiplier on the base stamina drain (1/s, pool 200). The anchor
	 * curve integrates to ~165 base-seconds (~165 stamina) over 300s, so a
	 * clean run survives on the pool alone with headroom for enemy hits;
	 * pickups cover mistakes. A flat 1.0 would drain 1500 and be
	 * mathematically unwinnable.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float StaminaDrainMultiplier = 0.30f;

	/**
	 * Multiplier on the art-pass fog density captured at round start.
	 * Frozen at 1.0: density 0.50 is already saturated past ~15m, so
	 * ramping it was imperceptible and only stacked on extinction.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float FogDensityMultiplier = 1.0f;

	/** Volumetric fog extinction: the effective thickening knob (4 -> 6). */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float FogExtinctionScale = 4.0f;

	/** 0..1 lerp from baseline inscattering to very shallow red. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float FogRedAmount = 0.0f;

	/** 0..1 visual-pressure amount mapped to fringe/grain/vignette. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float VisualBlurAmount = 0.0f;
};

/** Settlement inputs. Alive/Total include humans and AI companions. */
USTRUCT(BlueprintType)
struct FNightmareRoundStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	int32 PickupsCollected = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	int32 AliveTeammates = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	int32 TotalTeammates = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float SurvivedSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	bool bWon = false;

	/** Observer intervention points (hold seconds, pickups destroyed,
	 *  possessions, possessed kills/assists). Settlement bonus capped
	 *  at +15 in ScoreForStats so death stays a cost. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Round")
	float ObserverScore = 0.0f;
};

/** One scheduled horde surge: an instant burst spawn at TimeSeconds. */
struct FNightmareSurgeEvent
{
	float TimeSeconds = 0.0f;
	/** Enemies burst-spawned at once (still bounded by the alive cap). */
	int32 BurstCount = 0;
	/** True when the surge coincides with a phase boundary, whose
	 *  announcement already covers the toast/cue for this surge. */
	bool bPhaseAligned = false;
};

/** Authoritative round outcome (GameMode evaluates this every tick). */
enum class ENightmareRoundOutcome : uint8
{
	Ongoing,
	Failed,
	Won,
};

namespace NightmareRound
{
	constexpr float SurviveDurationSeconds = 300.0f;
	constexpr float EscalationStartSeconds = 60.0f;
	constexpr float EventTimeSeconds = 150.0f;
	constexpr float FrenzyStartSeconds = 150.0f;
	constexpr float LastStandStartSeconds = 240.0f;

	/** Pickups burst-spawned by the t=150 supply-drop event. */
	constexpr int32 EventDropPickupCount = 24; // doubled twice with item density 2026-12-23

	/**
	 * Horde surge schedule (pure logic, unit-tested): a burst every
	 * ~45s so pressure arrives in felt waves instead of only creeping
	 * up the continuous curve. Phase-aligned surges (60/150/240) ride
	 * the phase announcement; mid-phase surges (105/195/270) announce
	 * themselves. Sorted by time; index 0..SurgeEventCount()-1.
	 */
	int32 SurgeEventCount();
	const FNightmareSurgeEvent& SurgeEventAt(int32 Index);
	/** Toast text for a surge (mid-phase surges announce with this). */
	const TCHAR* SurgeLabel(int32 Index);

	/** Phase for an elapsed time. Negative clamps to Exploration. */
	ENightmareRoundPhase PhaseForElapsed(float ElapsedSeconds);

	const TCHAR* PhaseName(ENightmareRoundPhase Phase);

	/** Player-facing phase name (HUD timer + announcements). */
	const TCHAR* PhaseDisplayName(ENightmareRoundPhase Phase);

	/** Seconds left, clamped to [0, DurationSeconds]. */
	float RemainingSeconds(float ElapsedSeconds, float DurationSeconds = SurviveDurationSeconds);

	/**
	 * Countdown label "m:ss" for DurationSeconds - ElapsedSeconds.
	 * Remaining time is rounded up so the label reads 5:00 at the start,
	 * 0:01 through the final second, and 0:00 only once time is up.
	 */
	FString FormatCountdown(float ElapsedSeconds, float DurationSeconds = SurviveDurationSeconds);

	/** Announcement subtitle, e.g. "狂潮 | 剩餘 2:30". */
	FString AnnouncementSubtitle(ENightmareRoundPhase Phase, float ElapsedSeconds);

	/**
	 * Round outcome from the two authoritative facts. "Teammate" means
	 * every survivor: human players plus AI companions. A dead human
	 * spectates while any teammate lives; the round fails only when
	 * every teammate is depleted, and wins at time-up if any teammate
	 * is still alive (even if the local player is spectating).
	 * Total depletion wins over the clock on the same tick (the last
	 * teammate dying at 300.0s is a loss, matching
	 * UNightmareMatchComponent::Evaluate priority).
	 * bAnyTeammateAlive=false with bAllTeammatesDepleted=false (nobody
	 * spawned yet) stays Ongoing so menu / login frames never settle.
	 */
	ENightmareRoundOutcome EvaluateOutcome(
		bool bAllTeammatesDepleted, bool bAnyTeammateAlive, float ElapsedSeconds,
		float DurationSeconds = SurviveDurationSeconds);

	/** True exactly when the clock crosses BoundarySeconds this step. */
	bool CrossedBoundary(float PreviousSeconds, float CurrentSeconds, float BoundarySeconds);

	/** True exactly when the clock crosses the t=150 event this step. */
	bool ShouldTriggerEvent(float PreviousSeconds, float CurrentSeconds);

	/**
	 * Continuous difficulty curve: anchor tunings at t=0/60/150/240/300,
	 * linearly interpolated between anchors, clamped outside [0, 300].
	 */
	FNightmareRoundTuning TuningForElapsed(float ElapsedSeconds);

	/** Anchor tuning at a phase's start (Event uses the t=150 anchor). */
	FNightmareRoundTuning TuningForPhase(ENightmareRoundPhase Phase);

	/**
	 * Settlement score 0..100: survival fraction 40, kills 25 (cap 20),
	 * pickups 20 (cap 15), teammates alive ratio 15 (solo/no team = full).
	 */
	float ScoreForStats(const FNightmareRoundStats& Stats);

	/** S >= 85, A >= 65, B >= 45, else C. A lost round caps at B. */
	ENightmareRoundGrade GradeForStats(const FNightmareRoundStats& Stats);

	const TCHAR* GradeName(ENightmareRoundGrade Grade);
}
