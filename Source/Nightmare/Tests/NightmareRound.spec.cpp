#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareEnemySpawner.h"
#include "NightmareMatchComponent.h"
#include "NightmareSpawnScheduler.h"
#include "NightmareRoundTypes.h"
#include "NightmareStaminaComponent.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareRoundSpec,
	"Nightmare.Round",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareRoundSpec)

void FNightmareRoundSpec::Define()
{
	Describe("300s round phases", [this]()
	{
		It("maps elapsed time to phases at exact boundaries", [this]()
		{
			using namespace NightmareRound;
			TestTrue(TEXT("negative clamps to exploration"), PhaseForElapsed(-5.0f) == ENightmareRoundPhase::Exploration);
			TestTrue(TEXT("0 exploration"), PhaseForElapsed(0.0f) == ENightmareRoundPhase::Exploration);
			TestTrue(TEXT("59.9 exploration"), PhaseForElapsed(59.9f) == ENightmareRoundPhase::Exploration);
			TestTrue(TEXT("60 escalation"), PhaseForElapsed(60.0f) == ENightmareRoundPhase::Escalation);
			TestTrue(TEXT("149.9 escalation"), PhaseForElapsed(149.9f) == ENightmareRoundPhase::Escalation);
			// The t=150 event is a one-shot trigger; the phase is Frenzy.
			TestTrue(TEXT("150 frenzy"), PhaseForElapsed(150.0f) == ENightmareRoundPhase::Frenzy);
			TestTrue(TEXT("239.9 frenzy"), PhaseForElapsed(239.9f) == ENightmareRoundPhase::Frenzy);
			TestTrue(TEXT("240 last stand"), PhaseForElapsed(240.0f) == ENightmareRoundPhase::LastStand);
			TestTrue(TEXT("299.9 last stand"), PhaseForElapsed(299.9f) == ENightmareRoundPhase::LastStand);
			TestTrue(TEXT("300 finished"), PhaseForElapsed(300.0f) == ENightmareRoundPhase::Finished);
			TestTrue(TEXT("past end finished"), PhaseForElapsed(999.0f) == ENightmareRoundPhase::Finished);
		});

		It("fires the t=150 event exactly once on crossing", [this]()
		{
			using namespace NightmareRound;
			TestFalse(TEXT("before"), ShouldTriggerEvent(140.0f, 149.9f));
			TestTrue(TEXT("crossing"), ShouldTriggerEvent(149.9f, 150.0f));
			TestFalse(TEXT("already past"), ShouldTriggerEvent(150.0f, 151.0f));
			TestTrue(TEXT("large step still fires once"), ShouldTriggerEvent(100.0f, 200.0f));
			TestFalse(TEXT("no movement"), ShouldTriggerEvent(150.0f, 150.0f));
		});

		It("defaults the match survive duration to 300s", [this]()
		{
			UNightmareMatchComponent* Match = NewObject<UNightmareMatchComponent>(GetTransientPackage());
			TestEqual(TEXT("300s"), Match->GetSurviveDurationSeconds(), 300.0f);
		});
	});

	Describe("countdown, phase labels and round outcome", [this]()
	{
		It("formats 300 - elapsed as m:ss, rounding remaining up", [this]()
		{
			using namespace NightmareRound;
			TestTrue(TEXT("start 5:00"), FormatCountdown(0.0f) == TEXT("5:00"));
			TestTrue(TEXT("still 5:00 in first second"), FormatCountdown(0.5f) == TEXT("5:00"));
			TestTrue(TEXT("60s -> 4:00"), FormatCountdown(60.0f) == TEXT("4:00"));
			TestTrue(TEXT("61s -> 3:59"), FormatCountdown(61.0f) == TEXT("3:59"));
			TestTrue(TEXT("150s frenzy -> 2:30"), FormatCountdown(150.0f) == TEXT("2:30"));
			TestTrue(TEXT("final second 0:01"), FormatCountdown(299.2f) == TEXT("0:01"));
			TestTrue(TEXT("time up 0:00"), FormatCountdown(300.0f) == TEXT("0:00"));
			TestTrue(TEXT("past end clamps 0:00"), FormatCountdown(999.0f) == TEXT("0:00"));
			TestTrue(TEXT("negative clamps 5:00"), FormatCountdown(-10.0f) == TEXT("5:00"));
			TestEqual(TEXT("remaining clamps low"), RemainingSeconds(400.0f), 0.0f);
			TestEqual(TEXT("remaining at frenzy"), RemainingSeconds(150.0f), 150.0f);
		});

		It("names phases for the HUD and announcement subtitle", [this]()
		{
			using namespace NightmareRound;
			TestTrue(TEXT("exploration"), FString(PhaseDisplayName(ENightmareRoundPhase::Exploration)) == TEXT("探索"));
			TestTrue(TEXT("frenzy"), FString(PhaseDisplayName(ENightmareRoundPhase::Frenzy)) == TEXT("狂潮"));
			TestTrue(TEXT("last stand"), FString(PhaseDisplayName(ENightmareRoundPhase::LastStand)) == TEXT("最後防線"));
			TestTrue(TEXT("subtitle"), AnnouncementSubtitle(ENightmareRoundPhase::Frenzy, 150.0f) == TEXT("狂潮 | 剩餘 2:30"));
			TestTrue(TEXT("subtitle last stand"), AnnouncementSubtitle(ENightmareRoundPhase::LastStand, 240.0f) == TEXT("最後防線 | 剩餘 1:00"));
		});

		It("settles failed on depletion and won only at time-up while alive", [this]()
		{
			using namespace NightmareRound;
			TestTrue(TEXT("alive mid-round ongoing"),
				EvaluateOutcome(false, true, 120.0f) == ENightmareRoundOutcome::Ongoing);
			TestTrue(TEXT("depleted mid-round failed"),
				EvaluateOutcome(true, false, 120.0f) == ENightmareRoundOutcome::Failed);
			TestTrue(TEXT("alive at 300 won"),
				EvaluateOutcome(false, true, 300.0f) == ENightmareRoundOutcome::Won);
			TestTrue(TEXT("alive past 300 won"),
				EvaluateOutcome(false, true, 301.0f) == ENightmareRoundOutcome::Won);
			TestTrue(TEXT("depleted exactly at 300 still failed"),
				EvaluateOutcome(true, false, 300.0f) == ENightmareRoundOutcome::Failed);
			TestTrue(TEXT("teammate alive at 300 wins despite one depleted"),
				EvaluateOutcome(false, true, 300.0f) == ENightmareRoundOutcome::Won);
			// Spectator paths: player dead, companion alive -> ongoing
			// mid-round; companion then dies -> failed.
			TestTrue(TEXT("spectator with living companion ongoing"),
				EvaluateOutcome(false, true, 200.0f) == ENightmareRoundOutcome::Ongoing);
			TestTrue(TEXT("last teammate dies while spectating failed"),
				EvaluateOutcome(true, false, 200.0f) == ENightmareRoundOutcome::Failed);
			TestTrue(TEXT("nobody spawned yet never settles"),
				EvaluateOutcome(false, false, 300.0f) == ENightmareRoundOutcome::Ongoing);
			TestTrue(TEXT("alive at 299.9 not yet won"),
				EvaluateOutcome(false, true, 299.9f) == ENightmareRoundOutcome::Ongoing);
		});
	});

	Describe("difficulty curve", [this]()
	{
		It("ramps every knob monotonically across anchors", [this]()
		{
			using namespace NightmareRound;
			const float Times[] = { 0.0f, 60.0f, 150.0f, 240.0f, 300.0f };
			FNightmareRoundTuning Prev = TuningForElapsed(Times[0]);
			for (int32 Index = 1; Index < 5; ++Index)
			{
				const FNightmareRoundTuning Cur = TuningForElapsed(Times[Index]);
				TestTrue(TEXT("interval min shrinks"), Cur.EnemySpawnIntervalMin < Prev.EnemySpawnIntervalMin);
				TestTrue(TEXT("interval max shrinks"), Cur.EnemySpawnIntervalMax < Prev.EnemySpawnIntervalMax);
				TestTrue(TEXT("alive cap grows"), Cur.MaxAliveEnemies > Prev.MaxAliveEnemies);
				TestTrue(TEXT("drain grows"), Cur.StaminaDrainMultiplier > Prev.StaminaDrainMultiplier);
				TestEqual(TEXT("fog density frozen"), Cur.FogDensityMultiplier, 1.0f);
				TestTrue(TEXT("fog extinction grows"), Cur.FogExtinctionScale > Prev.FogExtinctionScale);
				TestTrue(TEXT("fog red grows"), Cur.FogRedAmount > Prev.FogRedAmount);
				TestTrue(TEXT("blur grows"), Cur.VisualBlurAmount > Prev.VisualBlurAmount);
				Prev = Cur;
			}
		});

		It("interpolates between anchors and clamps outside the round", [this]()
		{
			using namespace NightmareRound;
			const FNightmareRoundTuning Mid = TuningForElapsed(105.0f); // halfway 60..150
			TestTrue(TEXT("mid drain between anchors"),
				Mid.StaminaDrainMultiplier > TuningForElapsed(60.0f).StaminaDrainMultiplier
				&& Mid.StaminaDrainMultiplier < TuningForElapsed(150.0f).StaminaDrainMultiplier);
			TestEqual(TEXT("clamp low"), TuningForElapsed(-10.0f).StaminaDrainMultiplier,
				TuningForElapsed(0.0f).StaminaDrainMultiplier);
			TestEqual(TEXT("clamp high"), TuningForElapsed(999.0f).StaminaDrainMultiplier,
				TuningForElapsed(300.0f).StaminaDrainMultiplier);
			TestTrue(TEXT("phase tuning matches anchor"),
				TuningForPhase(ENightmareRoundPhase::LastStand).MaxAliveEnemies
					== TuningForElapsed(240.0f).MaxAliveEnemies);
			TestTrue(TEXT("event tuning is the 150 anchor"),
				TuningForPhase(ENightmareRoundPhase::Event).MaxAliveEnemies
					== TuningForElapsed(150.0f).MaxAliveEnemies);
		});

		It("enemy pressure curve is steep enough to feel", [this]()
		{
			using namespace NightmareRound;
			const FNightmareRoundTuning Start = TuningForElapsed(0.0f);
			const FNightmareRoundTuning Frenzy = TuningForElapsed(150.0f);
			const FNightmareRoundTuning End = TuningForElapsed(300.0f);
			TestEqual(TEXT("start interval min"), Start.EnemySpawnIntervalMin, 10.0f);
			TestEqual(TEXT("start cap"), Start.MaxAliveEnemies, 6);
			TestEqual(TEXT("frenzy interval max"), Frenzy.EnemySpawnIntervalMax, 6.0f);
			TestEqual(TEXT("frenzy cap"), Frenzy.MaxAliveEnemies, 15);
			TestEqual(TEXT("end interval min"), End.EnemySpawnIntervalMin, 1.8f);
			TestEqual(TEXT("end cap"), End.MaxAliveEnemies, 27);
			TestEqual(TEXT("fog extinction start"), Start.FogExtinctionScale, 4.0f);
			TestEqual(TEXT("fog extinction frenzy"), Frenzy.FogExtinctionScale, 5.0f);
			TestEqual(TEXT("fog extinction end"), End.FogExtinctionScale, 6.0f);
			TestEqual(TEXT("fog red start"), Start.FogRedAmount, 0.0f);
			TestEqual(TEXT("fog red end"), End.FogRedAmount, 1.0f);
			TestEqual(TEXT("fog density frozen start"), Start.FogDensityMultiplier, 1.0f);
			TestEqual(TEXT("fog density frozen end"), End.FogDensityMultiplier, 1.0f);
			// Mean spawn interval falls at least 4x and the cap at
			// least quadruples: density the player cannot miss.
			const float StartMean = (Start.EnemySpawnIntervalMin + Start.EnemySpawnIntervalMax) * 0.5f;
			const float EndMean = (End.EnemySpawnIntervalMin + End.EnemySpawnIntervalMax) * 0.5f;
			TestTrue(TEXT("mean interval quartered"), EndMean * 4.0f < StartMean);
			TestTrue(TEXT("cap quadrupled"), End.MaxAliveEnemies >= Start.MaxAliveEnemies * 4);
			// 1.5x caps at every anchor (2027-01-01).
			TestEqual(TEXT("60s cap"), TuningForElapsed(60.0f).MaxAliveEnemies, 9);
			TestEqual(TEXT("240s cap"), TuningForElapsed(240.0f).MaxAliveEnemies, 21);
			// Special guarantee: none alive -> next spawn is special.
			TestTrue(TEXT("special guaranteed when none alive"),
				ANightmareEnemySpawner::ShouldSpawnSpecial(0));
			TestFalse(TEXT("no second special while one lives"),
				ANightmareEnemySpawner::ShouldSpawnSpecial(1));
		});

		It("surge schedule fires felt waves through the round", [this]()
		{
			using namespace NightmareRound;
			TestEqual(TEXT("six surges"), SurgeEventCount(), 6);
			float PrevTime = 0.0f;
			int32 TotalBurst = 0;
			for (int32 Index = 0; Index < SurgeEventCount(); ++Index)
			{
				const FNightmareSurgeEvent& Surge = SurgeEventAt(Index);
				TestTrue(TEXT("sorted by time"), Surge.TimeSeconds > PrevTime);
				TestTrue(TEXT("inside the round"), Surge.TimeSeconds < SurviveDurationSeconds);
				TestTrue(TEXT("burst at least 2"), Surge.BurstCount >= 2);
				TestTrue(TEXT("label present"), SurgeLabel(Index)[0] != TEXT('\0'));
				PrevTime = Surge.TimeSeconds;
				TotalBurst += Surge.BurstCount;
			}
			TestEqual(TEXT("first surge at escalation"), SurgeEventAt(0).TimeSeconds, 60.0f);
			TestTrue(TEXT("first surge phase aligned"), SurgeEventAt(0).bPhaseAligned);
			TestEqual(TEXT("horde surge at frenzy"), SurgeEventAt(2).TimeSeconds, 150.0f);
			TestEqual(TEXT("horde burst"), SurgeEventAt(2).BurstCount, 5);
			TestFalse(TEXT("mid-frenzy surge announces itself"), SurgeEventAt(3).bPhaseAligned);
			TestEqual(TEXT("final surge burst"), SurgeEventAt(5).BurstCount, 7);
			TestTrue(TEXT("bursts are a real horde"), TotalBurst >= 25);
		});

		It("keeps total stamina drain survivable on the pool alone", [this]()
		{
			// Trapezoid integral of the drain multiplier over 300s at the
			// base 1/s must stay under the 200 pool with headroom (~165).
			float Integral = 0.0f;
			const float Step = 1.0f;
			for (float T = 0.0f; T < 300.0f; T += Step)
			{
				Integral += NightmareRound::TuningForElapsed(T + Step * 0.5f).StaminaDrainMultiplier * Step;
			}
			TestTrue(TEXT("drain under pool"), Integral * 1.0f < 180.0f);
			TestTrue(TEXT("drain still meaningful"), Integral * 1.0f > 120.0f);
		});
	});

	Describe("settlement grade", [this]()
	{
		It("awards S for a won round with strong stats", [this]()
		{
			FNightmareRoundStats Stats;
			Stats.bWon = true;
			Stats.SurvivedSeconds = 300.0f;
			Stats.Kills = 20;
			Stats.PickupsCollected = 15;
			Stats.AliveTeammates = 4;
			Stats.TotalTeammates = 4;
			TestEqual(TEXT("perfect score"), NightmareRound::ScoreForStats(Stats), 100.0f);
			TestTrue(TEXT("S"), NightmareRound::GradeForStats(Stats) == ENightmareRoundGrade::S);
		});

		It("grades a bare win as A and an early wipe as C", [this]()
		{
			FNightmareRoundStats BareWin;
			BareWin.bWon = true;
			BareWin.SurvivedSeconds = 300.0f;
			BareWin.AliveTeammates = 1;
			BareWin.TotalTeammates = 4;
			// 40 survival + 3.75 alive = 43.75 -> C without kills/pickups.
			TestTrue(TEXT("bare win needs stats"), NightmareRound::GradeForStats(BareWin) == ENightmareRoundGrade::C);
			BareWin.Kills = 12;
			BareWin.PickupsCollected = 9;
			// +15 kills +12 pickups = 70.75 -> A.
			TestTrue(TEXT("active win A"), NightmareRound::GradeForStats(BareWin) == ENightmareRoundGrade::A);

			FNightmareRoundStats Wipe;
			Wipe.bWon = false;
			Wipe.SurvivedSeconds = 45.0f;
			Wipe.AliveTeammates = 0;
			Wipe.TotalTeammates = 4;
			TestTrue(TEXT("early wipe C"), NightmareRound::GradeForStats(Wipe) == ENightmareRoundGrade::C);
		});

		It("caps a lost round at B even with huge stats", [this]()
		{
			FNightmareRoundStats Stats;
			Stats.bWon = false;
			Stats.SurvivedSeconds = 299.0f;
			Stats.Kills = 40;
			Stats.PickupsCollected = 30;
			Stats.AliveTeammates = 3;
			Stats.TotalTeammates = 4;
			TestTrue(TEXT("score would be S range"), NightmareRound::ScoreForStats(Stats) >= 85.0f);
			TestTrue(TEXT("capped at B"), NightmareRound::GradeForStats(Stats) == ENightmareRoundGrade::B);
		});

		It("treats a missing team denominator as everyone alive", [this]()
		{
			FNightmareRoundStats Stats;
			Stats.bWon = true;
			Stats.SurvivedSeconds = 300.0f;
			Stats.TotalTeammates = 0;
			TestEqual(TEXT("solo score"), NightmareRound::ScoreForStats(Stats), 55.0f);
		});
	});

	Describe("curve application points", [this]()
	{
		It("scales stamina drain by the multiplier", [this]()
		{
			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>(GetTransientPackage());
			Stamina->SetMaxStamina(100.0f);
			Stamina->SetStaminaDrainPerSecond(10.0f);
			Stamina->ResetStamina();
			Stamina->SetDrainMultiplier(0.5f);
			Stamina->TickStamina(1.0f);
			TestEqual(TEXT("half drain"), Stamina->GetCurrentStamina(), 95.0f);
			Stamina->SetDrainMultiplier(-1.0f);
			TestEqual(TEXT("multiplier clamped"), Stamina->GetDrainMultiplier(), 0.0f);
			Stamina->TickStamina(1.0f);
			TestEqual(TEXT("zero multiplier no drain"), Stamina->GetCurrentStamina(), 95.0f);
		});

		It("retunes enemy spawner interval and cap live", [this]()
		{
			ANightmareEnemySpawner* Spawner = NewObject<ANightmareEnemySpawner>(GetTransientPackage());
			Spawner->ApplyRoundTuning(6.0f, 9.0f, 8);
			TestEqual(TEXT("min interval"), Spawner->GetMinSpawnInterval(), 6.0f);
			TestEqual(TEXT("max interval"), Spawner->GetMaxSpawnInterval(), 9.0f);
			TestEqual(TEXT("cap"), Spawner->GetMaxAliveEnemies(), 8);
			Spawner->ApplyRoundTuning(10.0f, 5.0f, -2);
			TestEqual(TEXT("max raised to min"), Spawner->GetMaxSpawnInterval(), 10.0f);
			TestEqual(TEXT("cap clamped"), Spawner->GetMaxAliveEnemies(), 0);
		});

		It("surge burst pulls the next scheduled spawn close", [this]()
		{
			// No World in specs: the burst itself spawns nothing, but
			// the scheduler clamp (pressure continues after the wave)
			// is pure state and must still apply.
			ANightmareEnemySpawner* Spawner = NewObject<ANightmareEnemySpawner>(GetTransientPackage());
			Spawner->ApplyRoundTuning(4.0f, 6.0f, 10);
			Spawner->GetScheduler()->SetTimeUntilNextSpawn(5.5f);
			Spawner->SpawnSurgeBurst(5);
			TestTrue(TEXT("next spawn within 1s"),
				Spawner->GetScheduler()->GetTimeUntilNextSpawn() <= 1.0f);
		});
	});
}

#endif
