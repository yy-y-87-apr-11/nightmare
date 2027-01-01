// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareCompanionActor.h"
#include "NightmareItemTypes.h"

BEGIN_DEFINE_SPEC(FNightmareCompanionSpec,
	"Nightmare.Companion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareCompanionSpec)

void FNightmareCompanionSpec::Define()
{
	Describe("formation offsets", [this]()
	{
		It("slots fan out behind the leader with spacing", [this]()
		{
			const FVector S1 = ANightmareCompanionActor::FormationOffsetForSlot(1);
			const FVector S2 = ANightmareCompanionActor::FormationOffsetForSlot(2);
			const FVector S3 = ANightmareCompanionActor::FormationOffsetForSlot(3);
			TestTrue(TEXT("slot1 back-left"), S1.X < 0.0f && S1.Y < 0.0f);
			TestTrue(TEXT("slot2 back-right"), S2.X < 0.0f && S2.Y > 0.0f);
			TestTrue(TEXT("slot3 rear center"), S3.X < S1.X && FMath::IsNearlyZero(S3.Y));
			TestTrue(TEXT("slots do not stack"),
				FVector::Dist(S1, S2) > 200.0f && FVector::Dist(S1, S3) > 150.0f);
		});
	});

	Describe("item use decision", [this]()
	{
		It("heals when stamina low, otherwise holds", [this]()
		{
			TestEqual(TEXT("low stamina uses stamina item"),
				ANightmareCompanionActor::DecideItemUseEffect(0.4f, 9999.0f, false, true, true, true, true, false, false),
				static_cast<int32>(ENightmareItemEffectType::Stamina));
			TestEqual(TEXT("healthy holds items"),
				ANightmareCompanionActor::DecideItemUseEffect(0.9f, 9999.0f, false, true, true, true, true, false, false),
				INDEX_NONE);
		});
		It("speed while fleeing, jump for close escape after speed", [this]()
		{
			TestEqual(TEXT("fleeing uses speed first"),
				ANightmareCompanionActor::DecideItemUseEffect(0.9f, 400.0f, false, true, false, true, true, false, false),
				static_cast<int32>(ENightmareItemEffectType::Speed));
			TestEqual(TEXT("close + speed active uses jump"),
				ANightmareCompanionActor::DecideItemUseEffect(0.9f, 250.0f, false, true, false, true, true, true, false),
				static_cast<int32>(ENightmareItemEffectType::Jump));
			TestEqual(TEXT("high ground uses jump"),
				ANightmareCompanionActor::DecideItemUseEffect(0.9f, 9999.0f, true, true, false, false, true, false, false),
				static_cast<int32>(ENightmareItemEffectType::Jump));
			TestEqual(TEXT("airborne does not burn jump"),
				ANightmareCompanionActor::DecideItemUseEffect(0.9f, 250.0f, false, false, false, false, true, false, false),
				INDEX_NONE);
			TestEqual(TEXT("no items, no use"),
				ANightmareCompanionActor::DecideItemUseEffect(0.1f, 100.0f, false, true, false, false, false, false, false),
				INDEX_NONE);
		});
	});

	Describe("beneficial roll filter", [this]()
	{
		It("accepts buffs, rejects debuffs of every type", [this]()
		{
			FNightmareItemDef Def;
			Def.EffectType = ENightmareItemEffectType::Stamina;
			Def.StaminaDeltaOnUse = 25.0f;
			TestTrue(TEXT("stamina buff"), ANightmareCompanionActor::IsBeneficialItemDef(Def));
			Def.StaminaDeltaOnUse = -20.0f;
			TestFalse(TEXT("stamina debuff"), ANightmareCompanionActor::IsBeneficialItemDef(Def));
			Def.EffectType = ENightmareItemEffectType::Speed;
			Def.SpeedMultiplier = 1.6f;
			TestTrue(TEXT("speed buff"), ANightmareCompanionActor::IsBeneficialItemDef(Def));
			Def.SpeedMultiplier = 0.4f;
			TestFalse(TEXT("speed debuff"), ANightmareCompanionActor::IsBeneficialItemDef(Def));
			Def.EffectType = ENightmareItemEffectType::Jump;
			Def.JumpHeightMultiplier = 2.0f;
			Def.GravityScale = 1.0f;
			TestTrue(TEXT("jump buff"), ANightmareCompanionActor::IsBeneficialItemDef(Def));
			Def.GravityScale = 2.5f;
			TestFalse(TEXT("jump cancelled by gravity"), ANightmareCompanionActor::IsBeneficialItemDef(Def));
			Def.JumpHeightMultiplier = 0.05f;
			Def.GravityScale = 1.0f;
			TestFalse(TEXT("jump debuff"), ANightmareCompanionActor::IsBeneficialItemDef(Def));
		});
	});

	Describe("behaviour priority", [this]()
	{
		const float NoSeek = TNumericLimits<float>::Max();
		const float NoEnemy = TNumericLimits<float>::Max();
		It("seeking items beats fleeing and attacking", [this, NoEnemy]()
		{
			// Enemy close (but not contact) + pickup available: go get it.
			TestTrue(TEXT("seek over flee"),
				ANightmareCompanionActor::DecideBehavior(0.8f, 600.0f, 900.0f, 300.0f)
					== ENightmareCompanionBehavior::SeekPickup);
			TestTrue(TEXT("seek over attack"),
				ANightmareCompanionActor::DecideBehavior(0.8f, 1200.0f, 900.0f, 300.0f)
					== ENightmareCompanionBehavior::SeekPickup);
			TestTrue(TEXT("far seek still beats wander"),
				ANightmareCompanionActor::DecideBehavior(0.8f, NoEnemy, 3000.0f, 300.0f)
					== ENightmareCompanionBehavior::SeekPickup);
		});
		It("leash beats seeking unless stamina critical (PIE 2026-12-29)", [this, NoEnemy]()
		{
			TestTrue(TEXT("far from leader returns instead of seeking"),
				ANightmareCompanionActor::DecideBehavior(0.8f, NoEnemy, 900.0f, 2500.0f)
					== ENightmareCompanionBehavior::ReturnToLeader);
			TestTrue(TEXT("critical stamina may still seek far heal"),
				ANightmareCompanionActor::DecideBehavior(0.2f, NoEnemy, 900.0f, 2500.0f)
					== ENightmareCompanionBehavior::SeekPickup);
		});
		It("contact enemy forces flee even over seeking (survival)", [this]()
		{
			TestTrue(TEXT("contact flee overrides seek"),
				ANightmareCompanionActor::DecideBehavior(0.8f, 250.0f, 200.0f, 300.0f)
					== ENightmareCompanionBehavior::Flee);
		});
		It("flee beats attack, return beats attack, attack last", [this, NoSeek, NoEnemy]()
		{
			TestTrue(TEXT("close enemy no item flees"),
				ANightmareCompanionActor::DecideBehavior(0.8f, 600.0f, NoSeek, 300.0f)
					== ENightmareCompanionBehavior::Flee);
			TestTrue(TEXT("far from leader returns before attacking"),
				ANightmareCompanionActor::DecideBehavior(0.8f, 1200.0f, NoSeek, 2500.0f)
					== ENightmareCompanionBehavior::ReturnToLeader);
			TestTrue(TEXT("in range, nothing else: attack"),
				ANightmareCompanionActor::DecideBehavior(0.8f, 1200.0f, NoSeek, 300.0f)
					== ENightmareCompanionBehavior::Attack);
			TestTrue(TEXT("nothing around: wander"),
				ANightmareCompanionActor::DecideBehavior(0.8f, NoEnemy, NoSeek, 300.0f)
					== ENightmareCompanionBehavior::Wander);
		});
	});

	Describe("item use triggers (issues 5-6)", [this]()
	{
		It("heals early instead of waiting for half stamina", [this]()
		{
			TestEqual(TEXT("80% stamina already heals"),
				ANightmareCompanionActor::DecideItemUseEffect(0.8f, 9999.0f, false, true, true, false, false, false, false),
				static_cast<int32>(ENightmareItemEffectType::Stamina));
		});
		It("speed to reach a far seek target, jump at contact range", [this]()
		{
			TestEqual(TEXT("far seek uses speed"),
				ANightmareCompanionActor::DecideItemUseEffect(0.95f, 9999.0f, false, true, false, true, false, false, false, 2000.0f),
				static_cast<int32>(ENightmareItemEffectType::Speed));
			TestEqual(TEXT("contact range jumps without waiting for speed"),
				ANightmareCompanionActor::DecideItemUseEffect(0.95f, 250.0f, false, true, false, true, true, false, false),
				static_cast<int32>(ENightmareItemEffectType::Jump));
			TestEqual(TEXT("near seek does not burn speed"),
				ANightmareCompanionActor::DecideItemUseEffect(0.95f, 9999.0f, false, true, false, true, false, false, false, 600.0f),
				INDEX_NONE);
		});
	});

	Describe("jump item flee layer (PIE 2026-12-21)", [this]()
	{
		It("jumps while fleeing without waiting for contact range", [this]()
		{
			TestEqual(TEXT("enemy 500 + speed active jumps"),
				ANightmareCompanionActor::DecideItemUseEffect(0.95f, 500.0f, false, true, false, true, true, true, false),
				static_cast<int32>(ENightmareItemEffectType::Jump));
			TestEqual(TEXT("enemy 500 + no speed item jumps"),
				ANightmareCompanionActor::DecideItemUseEffect(0.95f, 500.0f, false, true, false, false, true, false, false),
				static_cast<int32>(ENightmareItemEffectType::Jump));
			TestEqual(TEXT("traversal due spends jump item while seeking"),
				ANightmareCompanionActor::DecideItemUseEffect(0.95f, 9999.0f, false, true, false, false, true, false, false, 2000.0f, true),
				static_cast<int32>(ENightmareItemEffectType::Jump));
			TestEqual(TEXT("enemy far holds jump item"),
				ANightmareCompanionActor::DecideItemUseEffect(0.95f, 900.0f, false, true, false, false, true, false, false),
				INDEX_NONE);
		});
	});

	Describe("play bounds recovery", [this]()
	{
		It("flags outside the fence and below ground, not inside", [this]()
		{
			// Play rect X[-2700,2700] Y[-1900,2500], ground Z=100.
			TestFalse(TEXT("spawn inside"),
				ANightmareCompanionActor::IsOutsidePlayBounds(FVector(0.0f, -950.0f, 190.0f)));
			TestFalse(TEXT("pressed to wall still inside"),
				ANightmareCompanionActor::IsOutsidePlayBounds(FVector(2636.0f, 0.0f, 190.0f)));
			TestTrue(TEXT("east of fence"),
				ANightmareCompanionActor::IsOutsidePlayBounds(FVector(2950.0f, -950.0f, 190.0f)));
			TestTrue(TEXT("west of fence"),
				ANightmareCompanionActor::IsOutsidePlayBounds(FVector(-2800.0f, 0.0f, 190.0f)));
			TestTrue(TEXT("south of fence"),
				ANightmareCompanionActor::IsOutsidePlayBounds(FVector(0.0f, -2100.0f, 190.0f)));
			TestTrue(TEXT("north of fence"),
				ANightmareCompanionActor::IsOutsidePlayBounds(FVector(0.0f, 2700.0f, 190.0f)));
			TestTrue(TEXT("fell below ground"),
				ANightmareCompanionActor::IsOutsidePlayBounds(FVector(0.0f, -950.0f, -400.0f)));
			TestFalse(TEXT("second floor inside"),
				ANightmareCompanionActor::IsOutsidePlayBounds(FVector(1100.0f, 850.0f, 690.0f)));
		});
		It("clamps targets inside the fence with margin", [this]()
		{
			const FVector Clamped = ANightmareCompanionActor::ClampToPlayBounds(
				FVector(4000.0f, -4000.0f, 190.0f), 120.0f);
			TestTrue(TEXT("x clamped"), FMath::IsNearlyEqual(Clamped.X, 2580.0f));
			TestTrue(TEXT("y clamped"), FMath::IsNearlyEqual(Clamped.Y, -1780.0f));
			TestTrue(TEXT("z untouched"), FMath::IsNearlyEqual(Clamped.Z, 190.0f));
			const FVector Inside = ANightmareCompanionActor::ClampToPlayBounds(
				FVector(100.0f, -950.0f, 190.0f), 120.0f);
			TestTrue(TEXT("inside unchanged"),
				Inside.Equals(FVector(100.0f, -950.0f, 190.0f)));
		});
	});

	Describe("stuck escalation recovery", [this]()
	{
		It("recovers on repeated stuck or roof stuck, not ordinary pins", [this]()
		{
			TestFalse(TEXT("one pin detours"), ANightmareCompanionActor::ShouldStuckRecover(1, 90.0f));
			TestFalse(TEXT("two pins still detour"), ANightmareCompanionActor::ShouldStuckRecover(2, 90.0f));
			TestTrue(TEXT("three repeated recovers (indoor wedge)"), ANightmareCompanionActor::ShouldStuckRecover(3, 90.0f));
			TestTrue(TEXT("roof stuck twice recovers"), ANightmareCompanionActor::ShouldStuckRecover(2, 485.0f));
			TestFalse(TEXT("roof once detours"), ANightmareCompanionActor::ShouldStuckRecover(1, 485.0f));
		});
		It("watchdog recovers wedged intended travel regardless of leader/attack", [this]()
		{
			// House wedge: meant to move 6s, ended 40cm from anchor.
			TestTrue(TEXT("wedged 6s recovers"),
				ANightmareCompanionActor::ShouldWatchdogRecover(40.0f, 6.0f, 6.0f));
			// Legit hold: near target, no intended travel accumulated.
			TestFalse(TEXT("holding formation does not recover"),
				ANightmareCompanionActor::ShouldWatchdogRecover(40.0f, 0.5f, 6.0f));
			// Genuinely travelling: large net displacement.
			TestFalse(TEXT("travelling does not recover"),
				ANightmareCompanionActor::ShouldWatchdogRecover(2400.0f, 6.0f, 6.0f));
			// Out-and-back detour escapes the 6s endpoint, not the 12s.
			TestFalse(TEXT("slow slide waits at 6s"),
				ANightmareCompanionActor::ShouldWatchdogRecover(300.0f, 6.0f, 6.0f));
			TestTrue(TEXT("slow slide recovers at 12s"),
				ANightmareCompanionActor::ShouldWatchdogRecover(300.0f, 11.0f, 12.0f));
			TestFalse(TEXT("window not elapsed"),
				ANightmareCompanionActor::ShouldWatchdogRecover(0.0f, 5.0f, 5.0f));
			// Package log 2027-01-01: House 2F pickup Z=650 sought
			// from ground capsule Z=190 at 2D dist 73.
			TestFalse(TEXT("upstairs pickup not seekable from ground"),
				ANightmareCompanionActor::IsPickupHeightReachable(190.0f, 650.0f));
			TestTrue(TEXT("same floor pickup seekable"),
				ANightmareCompanionActor::IsPickupHeightReachable(190.0f, 100.0f));
			TestTrue(TEXT("upstairs companion seeks upstairs pickup"),
				ANightmareCompanionActor::IsPickupHeightReachable(650.0f, 560.0f));
		});
	});

	Describe("follow speed", [this]()
	{
		It("holds in dead zone, walks close, runs to catch up", [this]()
		{
			TestEqual(TEXT("dead zone"), ANightmareCompanionActor::FollowSpeedForDistance(30.0f), 0.0f);
			TestEqual(TEXT("walk"), ANightmareCompanionActor::FollowSpeedForDistance(200.0f), 300.0f);
			TestEqual(TEXT("run"), ANightmareCompanionActor::FollowSpeedForDistance(900.0f), 600.0f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
