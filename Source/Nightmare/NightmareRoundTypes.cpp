// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareRoundTypes.h"

namespace
{
	struct FAnchor
	{
		float TimeSeconds;
		FNightmareRoundTuning Tuning;
	};

	FNightmareRoundTuning MakeTuning(
		float IntervalMin, float IntervalMax, int32 MaxAlive,
		float DrainMultiplier, float FogExtinction, float FogRed, float VisualBlur)
	{
		FNightmareRoundTuning Tuning;
		Tuning.EnemySpawnIntervalMin = IntervalMin;
		Tuning.EnemySpawnIntervalMax = IntervalMax;
		Tuning.MaxAliveEnemies = MaxAlive;
		Tuning.StaminaDrainMultiplier = DrainMultiplier;
		Tuning.FogDensityMultiplier = 1.0f;
		Tuning.FogExtinctionScale = FogExtinction;
		Tuning.FogRedAmount = FogRed;
		Tuning.VisualBlurAmount = VisualBlur;
		return Tuning;
	}

	// Anchor curve. Enemy pressure rises steeply (interval shrinks,
	// cap grows): mean spawn interval 12s -> 2.4s and alive cap
	// 6 -> 27 (1.5x, 2027-01-01) across the round, so the back half is a visibly denser
	// horde, not a slightly busier trickle (2026-12-22 PIE: the old
	// 17s->6s / cap 3->10 curve made the frenzy imperceptible).
	// Fog thickening is extinction 4 -> 6 plus a shallow-red inscattering
	// lerp; density stays frozen because 0.50 already saturates. Enemy /
	// stamina / blur anchors are unchanged.
	const FAnchor Anchors[] = {
		{ 0.0f,   MakeTuning(10.0f, 14.0f, 6,  0.30f, 4.0f, 0.00f, 0.00f) },
		{ 60.0f,  MakeTuning(7.0f,  10.0f, 9,  0.40f, 4.4f, 0.20f, 0.15f) },
		{ 150.0f, MakeTuning(4.0f,  6.0f,  15, 0.52f, 5.0f, 0.50f, 0.35f) },
		{ 240.0f, MakeTuning(2.5f,  4.0f,  21, 0.70f, 5.6f, 0.80f, 0.60f) },
		{ 300.0f, MakeTuning(1.8f,  3.0f,  27, 0.90f, 6.0f, 1.00f, 0.85f) },
	};

	const FNightmareSurgeEvent Surges[] = {
		{ 60.0f,  2, true  },  // Escalation entry
		{ 105.0f, 3, false },  // mid-Escalation wave
		{ 150.0f, 5, true  },  // Frenzy / horde + supply drop
		{ 195.0f, 5, false },  // mid-Frenzy wave
		{ 240.0f, 7, true  },  // LastStand entry
		{ 270.0f, 7, false },  // final wave
	};
	constexpr int32 SurgeCount = static_cast<int32>(sizeof(Surges) / sizeof(Surges[0]));
	constexpr int32 AnchorCount = static_cast<int32>(sizeof(Anchors) / sizeof(Anchors[0]));

	FNightmareRoundTuning LerpTuning(const FNightmareRoundTuning& A, const FNightmareRoundTuning& B, float Alpha)
	{
		FNightmareRoundTuning Result;
		Result.EnemySpawnIntervalMin = FMath::Lerp(A.EnemySpawnIntervalMin, B.EnemySpawnIntervalMin, Alpha);
		Result.EnemySpawnIntervalMax = FMath::Lerp(A.EnemySpawnIntervalMax, B.EnemySpawnIntervalMax, Alpha);
		Result.MaxAliveEnemies = FMath::RoundToInt(FMath::Lerp(
			static_cast<float>(A.MaxAliveEnemies), static_cast<float>(B.MaxAliveEnemies), Alpha));
		Result.StaminaDrainMultiplier = FMath::Lerp(A.StaminaDrainMultiplier, B.StaminaDrainMultiplier, Alpha);
		Result.FogDensityMultiplier = 1.0f;
		Result.FogExtinctionScale = FMath::Lerp(A.FogExtinctionScale, B.FogExtinctionScale, Alpha);
		Result.FogRedAmount = FMath::Lerp(A.FogRedAmount, B.FogRedAmount, Alpha);
		Result.VisualBlurAmount = FMath::Lerp(A.VisualBlurAmount, B.VisualBlurAmount, Alpha);
		return Result;
	}
}

namespace NightmareRound
{

ENightmareRoundPhase PhaseForElapsed(float ElapsedSeconds)
{
	if (ElapsedSeconds < EscalationStartSeconds)
	{
		return ENightmareRoundPhase::Exploration;
	}
	if (ElapsedSeconds < FrenzyStartSeconds)
	{
		return ENightmareRoundPhase::Escalation;
	}
	if (ElapsedSeconds < LastStandStartSeconds)
	{
		return ENightmareRoundPhase::Frenzy;
	}
	if (ElapsedSeconds < SurviveDurationSeconds)
	{
		return ENightmareRoundPhase::LastStand;
	}
	return ENightmareRoundPhase::Finished;
}

const TCHAR* PhaseName(ENightmareRoundPhase Phase)
{
	switch (Phase)
	{
	case ENightmareRoundPhase::Exploration: return TEXT("Exploration");
	case ENightmareRoundPhase::Escalation: return TEXT("Escalation");
	case ENightmareRoundPhase::Event: return TEXT("Event");
	case ENightmareRoundPhase::Frenzy: return TEXT("Frenzy");
	case ENightmareRoundPhase::LastStand: return TEXT("LastStand");
	case ENightmareRoundPhase::Finished: return TEXT("Finished");
	}
	return TEXT("Unknown");
}

const TCHAR* PhaseDisplayName(ENightmareRoundPhase Phase)
{
	switch (Phase)
	{
	case ENightmareRoundPhase::Exploration: return TEXT("探索");
	case ENightmareRoundPhase::Escalation: return TEXT("敵潮逼近");
	case ENightmareRoundPhase::Event: return TEXT("補給事件");
	case ENightmareRoundPhase::Frenzy: return TEXT("狂潮");
	case ENightmareRoundPhase::LastStand: return TEXT("最後防線");
	case ENightmareRoundPhase::Finished: return TEXT("結束");
	}
	return TEXT("探索");
}

float RemainingSeconds(float ElapsedSeconds, float DurationSeconds)
{
	const float Duration = FMath::Max(0.0f, DurationSeconds);
	return FMath::Clamp(Duration - ElapsedSeconds, 0.0f, Duration);
}

FString FormatCountdown(float ElapsedSeconds, float DurationSeconds)
{
	const int32 TotalSeconds = FMath::CeilToInt(RemainingSeconds(ElapsedSeconds, DurationSeconds));
	return FString::Printf(TEXT("%d:%02d"), TotalSeconds / 60, TotalSeconds % 60);
}

FString AnnouncementSubtitle(ENightmareRoundPhase Phase, float ElapsedSeconds)
{
	return FString::Printf(TEXT("%s | 剩餘 %s"),
		PhaseDisplayName(Phase), *FormatCountdown(ElapsedSeconds));
}

ENightmareRoundOutcome EvaluateOutcome(
	bool bAllTeammatesDepleted, bool bAnyTeammateAlive, float ElapsedSeconds, float DurationSeconds)
{
	if (bAllTeammatesDepleted && !bAnyTeammateAlive)
	{
		return ENightmareRoundOutcome::Failed;
	}
	if (bAnyTeammateAlive && ElapsedSeconds >= DurationSeconds)
	{
		return ENightmareRoundOutcome::Won;
	}
	return ENightmareRoundOutcome::Ongoing;
}

bool CrossedBoundary(float PreviousSeconds, float CurrentSeconds, float BoundarySeconds)
{
	return PreviousSeconds < BoundarySeconds && CurrentSeconds >= BoundarySeconds;
}

bool ShouldTriggerEvent(float PreviousSeconds, float CurrentSeconds)
{
	return CrossedBoundary(PreviousSeconds, CurrentSeconds, EventTimeSeconds);
}

int32 SurgeEventCount()
{
	return SurgeCount;
}

const FNightmareSurgeEvent& SurgeEventAt(int32 Index)
{
	return Surges[FMath::Clamp(Index, 0, SurgeCount - 1)];
}

const TCHAR* SurgeLabel(int32 Index)
{
	switch (Index)
	{
	case 0: return TEXT("敵潮逼近！");
	case 1: return TEXT("又一波敵潮！");
	case 2: return TEXT("狂潮來襲！");
	case 3: return TEXT("狂潮再起！");
	case 4: return TEXT("最後防線：撐住！");
	case 5: return TEXT("最終狂潮！");
	default: return TEXT("敵潮來襲！");
	}
}

FNightmareRoundTuning TuningForElapsed(float ElapsedSeconds)
{
	const float T = FMath::Clamp(ElapsedSeconds, Anchors[0].TimeSeconds, Anchors[AnchorCount - 1].TimeSeconds);
	for (int32 Index = 1; Index < AnchorCount; ++Index)
	{
		if (T <= Anchors[Index].TimeSeconds)
		{
			const FAnchor& From = Anchors[Index - 1];
			const FAnchor& To = Anchors[Index];
			const float Span = To.TimeSeconds - From.TimeSeconds;
			const float Alpha = Span > 0.0f ? (T - From.TimeSeconds) / Span : 0.0f;
			return LerpTuning(From.Tuning, To.Tuning, Alpha);
		}
	}
	return Anchors[AnchorCount - 1].Tuning;
}

FNightmareRoundTuning TuningForPhase(ENightmareRoundPhase Phase)
{
	switch (Phase)
	{
	case ENightmareRoundPhase::Exploration: return TuningForElapsed(0.0f);
	case ENightmareRoundPhase::Escalation: return TuningForElapsed(EscalationStartSeconds);
	case ENightmareRoundPhase::Event: return TuningForElapsed(EventTimeSeconds);
	case ENightmareRoundPhase::Frenzy: return TuningForElapsed(FrenzyStartSeconds);
	case ENightmareRoundPhase::LastStand: return TuningForElapsed(LastStandStartSeconds);
	case ENightmareRoundPhase::Finished: return TuningForElapsed(SurviveDurationSeconds);
	}
	return TuningForElapsed(0.0f);
}

float ScoreForStats(const FNightmareRoundStats& Stats)
{
	const float SurvivalFraction = FMath::Clamp(
		Stats.SurvivedSeconds / SurviveDurationSeconds, 0.0f, 1.0f);
	const float KillFraction = FMath::Clamp(
		static_cast<float>(FMath::Max(0, Stats.Kills)) / 20.0f, 0.0f, 1.0f);
	const float PickupFraction = FMath::Clamp(
		static_cast<float>(FMath::Max(0, Stats.PickupsCollected)) / 15.0f, 0.0f, 1.0f);
	// No recorded team (solo / legacy) counts as everyone alive rather
	// than punishing the player for a missing denominator.
	const float AliveFraction = Stats.TotalTeammates > 0
		? FMath::Clamp(static_cast<float>(FMath::Max(0, Stats.AliveTeammates))
			/ static_cast<float>(Stats.TotalTeammates), 0.0f, 1.0f)
		: 1.0f;

	const float ObserverBonus = FMath::Clamp(Stats.ObserverScore, 0.0f, 15.0f);
	return FMath::Clamp(SurvivalFraction * 40.0f
		+ KillFraction * 25.0f
		+ PickupFraction * 20.0f
		+ AliveFraction * 15.0f
		+ ObserverBonus, 0.0f, 100.0f);
}

ENightmareRoundGrade GradeForStats(const FNightmareRoundStats& Stats)
{
	const float Score = ScoreForStats(Stats);
	ENightmareRoundGrade Grade = ENightmareRoundGrade::C;
	if (Score >= 85.0f)
	{
		Grade = ENightmareRoundGrade::S;
	}
	else if (Score >= 65.0f)
	{
		Grade = ENightmareRoundGrade::A;
	}
	else if (Score >= 45.0f)
	{
		Grade = ENightmareRoundGrade::B;
	}

	// Dying at 299s with a huge kill count is still a lost round: cap at B.
	if (!Stats.bWon && (Grade == ENightmareRoundGrade::S || Grade == ENightmareRoundGrade::A))
	{
		Grade = ENightmareRoundGrade::B;
	}
	return Grade;
}

const TCHAR* GradeName(ENightmareRoundGrade Grade)
{
	switch (Grade)
	{
	case ENightmareRoundGrade::S: return TEXT("S");
	case ENightmareRoundGrade::A: return TEXT("A");
	case ENightmareRoundGrade::B: return TEXT("B");
	case ENightmareRoundGrade::C: return TEXT("C");
	}
	return TEXT("C");
}

} // namespace NightmareRound
