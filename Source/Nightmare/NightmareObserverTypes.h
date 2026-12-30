// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

/**
 * Observer intervention tuning (user design 2026-12-28): a dead player
 * spectating can grab-hold a target (both frozen), punch pickups apart,
 * and possess NPC companions / enemies. Living humans can be held only
 * briefly -- possession needs a 3s channel, longer than the 2s human
 * hold cap, so humans can never be possessed by construction.
 */
namespace NightmareObserver
{
	enum class ETargetKind : uint8 { Enemy, NpcCompanion, LivingHuman };

	// PIE 2026-12-29: 300cm was too tight to catch fast targets;
	// 550cm effective range (height-tolerant, see SpectatorPawn)
	// plus a snap-in on grab makes catching runners feasible.
	inline constexpr float GrabRangeCm = 550.0f;
	/** Possessed-enemy body contact that lands the one-shot attack. */
	inline constexpr float PossessedContactRangeCm = 200.0f;
	inline constexpr float MaxHoldSeconds = 5.0f;
	inline constexpr float HumanMaxHoldSeconds = 2.0f;
	inline constexpr float PossessChannelSeconds = 3.0f;
	/** Differentiated cooldowns: human longest, enemy shortest. */
	inline constexpr float CooldownHumanSeconds = 20.0f;
	inline constexpr float CooldownNpcSeconds = 12.0f;
	inline constexpr float CooldownEnemySeconds = 6.0f;
	inline constexpr int32 PickupPunchesToDestroy = 3;
	/** Height-tolerant interaction distance (PIE 2026-12-30):
	 * observers fly above targets, so raw 3D distance ate the
	 * whole 550cm range in altitude -- grab already discounted
	 * height, punch did not, so BREAK never lit near an item
	 * below. Horizontal counts fully; vertical only past a
	 * 200cm free band. One rule for grab AND punch. */
	inline float InteractionEffectiveDistance(const FVector& From, const FVector& To)
	{
		const float Horizontal = static_cast<float>(FVector::Dist2D(From, To));
		const float Vertical = FMath::Max(0.0f,
			static_cast<float>(FMath::Abs(From.Z - To.Z)) - 200.0f);
		return FMath::Sqrt(Horizontal * Horizontal + Vertical * Vertical);
	}
	/** LMB does double duty (hold=grab, tap=punch item). Intent
	 * is where the observer is LOOKING: candidates score by
	 * effective distance plus view-angle penalty, lowest wins,
	 * with a small bias to the stationary item. Nearest-only
	 * broke grab (acceptance 2026-12-30: an item 269cm away
	 * below stole a grab aimed at an enemy 453cm ahead -- items
	 * are everywhere, characters are the deliberate target);
	 * grab-always-wins broke punch whenever any character was
	 * within 550cm. Looking at the item lights BREAK, looking
	 * at the character lights GRAB. Grab cooldown never locks
	 * punch out. Signs and real input share this one rule. */
	inline constexpr float PunchPriorityBiasCm = 75.0f;
	inline constexpr float ViewAnglePenaltyCmPerDegree = 8.0f;
	inline float LmbTargetScore(float DistCm, float ViewAngleDegrees)
	{
		return DistCm + ViewAngleDegrees * ViewAnglePenaltyCmPerDegree;
	}
	enum class ELmbAction : uint8 { None, Grab, Punch };
	inline ELmbAction ResolveLmbAction(float GrabDistCm, float GrabScore,
		float PunchDistCm, float PunchScore, float GrabCooldownSeconds)
	{
		const bool bGrabInRange = GrabDistCm < GrabRangeCm;
		const bool bPunchInRange = PunchDistCm < GrabRangeCm;
		if (!bGrabInRange && !bPunchInRange) { return ELmbAction::None; }
		if (bPunchInRange && (GrabCooldownSeconds > 0.0f || !bGrabInRange
			|| PunchScore <= GrabScore + PunchPriorityBiasCm))
		{
			return ELmbAction::Punch;
		}
		return GrabCooldownSeconds > 0.0f ? ELmbAction::None : ELmbAction::Grab;
	}
	/** Struggle: every 3 directional inputs shorten the hold by 1s. */
	inline constexpr int32 StruggleInputsPerSecondCut = 3;
	/** Auto-struggle input-equivalents per second: NPC strong, enemy weak.
	 * PIE 2026-12-29: NPC at 3.0/s escaped at ~3.0s, exactly when the
	 * 3s possession channel completes, so ally possession never landed.
	 * 1.5/s escapes at ~4.0s: channel completes with ~1s margin, still
	 * harder than an enemy (~5.0s). */
	inline constexpr float NpcAutoStrugglePerSecond = 1.5f;
	inline constexpr float EnemyAutoStrugglePerSecond = 0.6f;
	/** Scoring (settlement bonus, capped in ScoreForStats). */
	inline constexpr float ScorePerHoldSecond = 1.0f;
	inline constexpr float ScorePerPickupDestroyed = 2.0f;
	inline constexpr float ScorePerPossession = 5.0f;
	inline constexpr float ScorePerPossessedKill = 3.0f;
	inline constexpr float ScorePerPossessedAssist = 1.0f;

	inline float MaxHoldFor(ETargetKind Kind)
	{
		return Kind == ETargetKind::LivingHuman ? HumanMaxHoldSeconds : MaxHoldSeconds;
	}
	inline float CooldownFor(ETargetKind Kind)
	{
		switch (Kind)
		{
		case ETargetKind::LivingHuman: return CooldownHumanSeconds;
		case ETargetKind::NpcCompanion: return CooldownNpcSeconds;
		default: return CooldownEnemySeconds;
		}
	}
	inline float AutoStrugglePerSecond(ETargetKind Kind)
	{
		switch (Kind)
		{
		case ETargetKind::NpcCompanion: return NpcAutoStrugglePerSecond;
		case ETargetKind::Enemy: return EnemyAutoStrugglePerSecond;
		default: return 0.0f; // humans struggle with real inputs only
		}
	}
	/** Remaining hold after elapsed time and struggle inputs. */
	inline float RemainingHoldSeconds(ETargetKind Kind, float ElapsedSeconds, float StruggleInputs)
	{
		const float Cut = FMath::FloorToFloat(StruggleInputs / StruggleInputsPerSecondCut);
		return FMath::Max(0.0f, MaxHoldFor(Kind) - ElapsedSeconds - Cut);
	}
	/** Possessed-body drive direction (PIE 2026-12-30): a Hover
	 * body flies toward the mouse -- W along the full view
	 * direction including pitch (look up = climb, look down =
	 * descend), same CS-style model as observer flight, no
	 * ascend/descend keys. A Walk body is view-yaw relative
	 * like life and stays grounded. */
	inline FVector PossessedDriveDirection(const FRotator& ViewRotation,
		const FVector2D& MoveAxis, bool bHoverBody)
	{
		const FRotationMatrix ViewMatrix(bHoverBody
			? ViewRotation
			: FRotator(0.0f, ViewRotation.Yaw, 0.0f));
		return ViewMatrix.GetUnitAxis(EAxis::X) * MoveAxis.Y
			+ ViewMatrix.GetUnitAxis(EAxis::Y) * MoveAxis.X;
	}
	inline bool CanPossess(ETargetKind Kind)
	{
		// Human hold cap (2s) < channel (3s): impossible by construction.
		return MaxHoldFor(Kind) >= PossessChannelSeconds;
	}
	/** Seconds until auto-struggle breaks the hold (no manual inputs),
	 * simulating the same remaining-hold rule the pawn ticks. */
	inline float AutoEscapeSeconds(ETargetKind Kind)
	{
		constexpr float Dt = 0.01f;
		for (float Elapsed = 0.0f; Elapsed <= MaxHoldFor(Kind) + Dt; Elapsed += Dt)
		{
			if (RemainingHoldSeconds(Kind, Elapsed,
				AutoStrugglePerSecond(Kind) * Elapsed) <= 0.0f)
			{
				return Elapsed;
			}
		}
		return MaxHoldFor(Kind);
	}
}
