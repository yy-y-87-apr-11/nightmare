// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareEnemyActor.h"

BEGIN_DEFINE_SPEC(FNightmareSpecialInfectedSpec,
	"Nightmare.SpecialInfected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareSpecialInfectedSpec)

void FNightmareSpecialInfectedSpec::Define()
{
	Describe("special infected decisions", [this]()
	{
		It("grabs near, leaps far, chases between", [this]()
		{
			using A = ANightmareEnemyActor::ESpecialAction;
			TestTrue(TEXT("grab 400"), ANightmareEnemyActor::ChooseSpecialAction(400.f, true, true) == A::Grab);
			TestTrue(TEXT("chase 700"), ANightmareEnemyActor::ChooseSpecialAction(700.f, true, true) == A::Chase);
			TestTrue(TEXT("leap 1200"), ANightmareEnemyActor::ChooseSpecialAction(1200.f, true, true) == A::Leap);
			TestTrue(TEXT("chase 2500"), ANightmareEnemyActor::ChooseSpecialAction(2500.f, true, true) == A::Chase);
			TestTrue(TEXT("grab cooldown"), ANightmareEnemyActor::ChooseSpecialAction(400.f, true, false) == A::Chase);
			TestTrue(TEXT("leap cooldown"), ANightmareEnemyActor::ChooseSpecialAction(1200.f, false, true) == A::Chase);
		});
		It("possessed leap charge scales distance to 1800 max", [this]()
		{
			TestEqual(TEXT("tap"), ANightmareEnemyActor::PossessedLeapDistanceForCharge(0.f), 300.0f);
			TestEqual(TEXT("half"), ANightmareEnemyActor::PossessedLeapDistanceForCharge(0.5f), 1050.0f);
			TestEqual(TEXT("full"), ANightmareEnemyActor::PossessedLeapDistanceForCharge(1.f), 1800.0f);
			TestEqual(TEXT("over"), ANightmareEnemyActor::PossessedLeapDistanceForCharge(2.f), 1800.0f);
			TestTrue(TEXT("charge window"), ANightmareEnemyActor::PossessedLeapChargeMaxSeconds == 1.2f);
		});
		It("landing clamps inside fence, stuck watchdog escalates, special is tanky/fast", [this]()
		{
			const FVector Clamped = ANightmareEnemyActor::ClampLeapLandingToPlayArea(
				FVector(4000.f, 4000.f, 220.f));
			TestTrue(TEXT("x inside"), Clamped.X <= 2380.f);
			TestTrue(TEXT("y inside"), Clamped.Y <= 2180.f);
			TestTrue(TEXT("wedged recovers"),
				ANightmareEnemyActor::ShouldRecoverFromStuck(50.f, 5.f, 5.f));
			TestFalse(TEXT("travelling ok"),
				ANightmareEnemyActor::ShouldRecoverFromStuck(900.f, 5.f, 5.f));
			TestFalse(TEXT("no intent ok"),
				ANightmareEnemyActor::ShouldRecoverFromStuck(0.f, 0.f, 5.f));
			TestTrue(TEXT("hp 350"), ANightmareEnemyActor::SpecialMaxHealth == 350.f);
			TestTrue(TEXT("speed floor"), ANightmareEnemyActor::SpecialMinMoveSpeed >= 480.f);
		});
		It("struggle presses shorten drag", [this]()
		{
			TestEqual(TEXT("fresh"), ANightmareEnemyActor::SpecialDragRemaining(0.f, 0.f), 4.0f);
			TestEqual(TEXT("9 presses"), ANightmareEnemyActor::SpecialDragRemaining(0.f, 9.f), 1.0f);
			TestTrue(TEXT("escape"), ANightmareEnemyActor::SpecialDragRemaining(1.f, 9.f) <= 0.f);
		});
		It("drag holds 320cm both ways, unstacks overhead victim", [this]()
		{
			const FVector Enemy(1000.f, 2000.f, 180.f);
			const FVector Fallback(1.f, 0.f, 0.f); // enemy fled +X from victim
			// Farther than tentacle length: pulled in to exactly 320.
			const FVector Far = ANightmareEnemyActor::ComputeSpecialDragVictimTarget(
				Enemy, Enemy + FVector(-550.f, 0.f, 10.f), Fallback);
			TestEqual(TEXT("far pulled to 320"), FVector::Dist2D(Enemy, Far), 320.0);
			TestEqual(TEXT("far side kept"), Far.X, Enemy.X - 320.0);
			// Walked up against the special: pushed back out to 320
			// (the old one-sided pull let this reach the capsule and
			// stack on its head).
			const FVector Near = ANightmareEnemyActor::ComputeSpecialDragVictimTarget(
				Enemy, Enemy + FVector(-60.f, 0.f, 0.f), Fallback);
			TestEqual(TEXT("near pushed to 320"), FVector::Dist2D(Enemy, Near), 320.0);
			TestEqual(TEXT("near side kept"), Near.X, Enemy.X - 320.0);
			// Already stacked directly overhead: radial is undefined,
			// fall back to the grab side and keep victim Z so gravity
			// drops them beside the enemy, not through it.
			const FVector Stacked = ANightmareEnemyActor::ComputeSpecialDragVictimTarget(
				Enemy, Enemy + FVector(0.f, 0.f, 170.f), Fallback);
			TestEqual(TEXT("stacked back to grab side"), Stacked.X, Enemy.X - 320.0);
			TestEqual(TEXT("stacked z preserved"), Stacked.Z, Enemy.Z + 170.0);
			TestTrue(TEXT("distance constant"),
				ANightmareEnemyActor::SpecialDragDistanceCm == 320.0f);
		});
		It("leap damage 1.5x, no chase min-distance floor", [this]()
		{
			// Chase/contact is anchored collision, not a 320cm
			// position refresh (PIE 2027-01-01 fence push-out);
			// 320cm survives only as drag tentacle length, covered
			// by the drag spec above. Contact behaviour itself is
			// acceptance-verified (SPECIAL_CONTACT).
			TestEqual(TEXT("leap damage 1.5x"),
				ANightmareEnemyActor::ComputeSpecialLeapDamage(20.f), 30.0f);
			TestTrue(TEXT("leap multiplier"),
				ANightmareEnemyActor::SpecialLeapDamageMultiplier == 1.5f);
		});
	});
}

#endif
