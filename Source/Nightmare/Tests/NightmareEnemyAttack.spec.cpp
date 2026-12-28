// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareEnemyActor.h"
#include "NightmareEnemyTypes.h"
#include "NightmareItemEffectApply.h"
#include "NightmareItemTypes.h"
#include "NightmareStaminaComponent.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareEnemyAttackSpec,
	"Nightmare.EnemyAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareEnemyAttackSpec)

void FNightmareEnemyAttackSpec::Define()
{
	Describe("ANightmareEnemyActor::TryAttackPlayer", [this]()
	{
		It("deducts AttackPower stamina then despawns (P6)", [this]()
		{
			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>(GetTransientPackage());
			Stamina->SetMaxStamina(100.0f);
			Stamina->ResetStamina();

			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			FNightmareEnemyStats Stats;
			Stats.MoveSpeed = 300.0f;
			Stats.AttackPower = 17.0f;
			Enemy->ApplyStats(Stats);

			TestTrue(TEXT("attack"), Enemy->TryAttackPlayer(Stamina, nullptr));
			TestEqual(TEXT("stamina"), Stamina->GetCurrentStamina(), 83.0f);
			TestTrue(TEXT("despawned"), Enemy->IsDespawned());
		});

		It("rejects null stamina and does not despawn", [this]()
		{
			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			FNightmareEnemyStats Stats;
			Stats.AttackPower = 10.0f;
			Enemy->ApplyStats(Stats);

			TestFalse(TEXT("no stamina"), Enemy->TryAttackPlayer(nullptr, nullptr));
			TestFalse(TEXT("still alive"), Enemy->IsDespawned());
		});

		It("second attack fails after despawn", [this]()
		{
			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>(GetTransientPackage());
			Stamina->SetMaxStamina(100.0f);
			Stamina->ResetStamina();

			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			FNightmareEnemyStats Stats;
			Stats.AttackPower = 5.0f;
			Enemy->ApplyStats(Stats);

			TestTrue(TEXT("first"), Enemy->TryAttackPlayer(Stamina, nullptr));
			TestFalse(TEXT("second"), Enemy->TryAttackPlayer(Stamina, nullptr));
			TestEqual(TEXT("stamina once"), Stamina->GetCurrentStamina(), 95.0f);
		});

		It("clamps stamina at zero when AttackPower exceeds current", [this]()
		{
			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>(GetTransientPackage());
			Stamina->SetMaxStamina(100.0f);
			Stamina->ResetStamina();
			Stamina->ApplyDelta(-90.0f);

			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			FNightmareEnemyStats Stats;
			Stats.AttackPower = 25.0f;
			Enemy->ApplyStats(Stats);

			TestTrue(TEXT("attack"), Enemy->TryAttackPlayer(Stamina, nullptr));
			TestEqual(TEXT("clamped"), Stamina->GetCurrentStamina(), 0.0f);
			TestTrue(TEXT("depleted"), Stamina->IsDepleted());
			TestTrue(TEXT("despawned"), Enemy->IsDespawned());
		});
	});

	Describe("P7 shared knockback entry", [this]()
	{
		It("ApplyHitKnockback is safe with null character (shared P3 path)", [this]()
		{
			NightmareItemEffectApply::ApplyHitKnockback(nullptr, FVector::ZeroVector, 600.0f, 400.0f);
			TestTrue(TEXT("no crash"), true);
		});

		It("attack with AttackPower>0 still succeeds when knockback character is null", [this]()
		{
			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>(GetTransientPackage());
			Stamina->SetMaxStamina(50.0f);
			Stamina->ResetStamina();

			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			FNightmareEnemyStats Stats;
			Stats.AttackPower = 12.0f;
			Enemy->ApplyStats(Stats);

			// Knockback is best-effort (LaunchCharacter needs a live Character); P6 must not depend on it.
			TestTrue(TEXT("attack"), Enemy->TryAttackPlayer(Stamina, nullptr));
			TestEqual(TEXT("stamina"), Stamina->GetCurrentStamina(), 38.0f);
			TestTrue(TEXT("despawned"), Enemy->IsDespawned());
		});
	});
	Describe("Debuff-eating stacks (2026-12-27 prototype)", [this]()
	{
		It("classifies harmful items like the player-facing label", [this]()
		{
			FNightmareItemDef Def;
			Def.EffectType = ENightmareItemEffectType::Stamina;
			Def.StaminaDeltaOnUse = -20.0f;
			TestTrue(TEXT("stamina debuff"), ANightmareEnemyActor::IsDebuffItem(Def));
			Def.StaminaDeltaOnUse = 20.0f;
			TestFalse(TEXT("stamina buff"), ANightmareEnemyActor::IsDebuffItem(Def));
			Def.EffectType = ENightmareItemEffectType::Speed;
			Def.SpeedMultiplier = 0.5f;
			TestTrue(TEXT("speed debuff"), ANightmareEnemyActor::IsDebuffItem(Def));
			Def.SpeedMultiplier = 1.5f;
			TestFalse(TEXT("speed buff"), ANightmareEnemyActor::IsDebuffItem(Def));
			Def.EffectType = ENightmareItemEffectType::Jump;
			Def.JumpHeightMultiplier = 0.3f;
			Def.GravityScale = 2.0f;
			TestTrue(TEXT("jump debuff"), ANightmareEnemyActor::IsDebuffItem(Def));
		});

		It("caps at 5 stacks: attack +50, speed x1.217 just over player, scale 1.47", [this]()
		{
			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			FNightmareEnemyStats Stats;
			Stats.MoveSpeed = 520.0f;
			Stats.AttackPower = 12.5f;
			Enemy->ApplyStats(Stats);
			Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
			Enemy->SetDebuffStacks(99);
			TestEqual(TEXT("clamped stacks"), Enemy->GetDebuffStacks(), 5);
			TestEqual(TEXT("attack"), Enemy->GetEffectiveAttackPower(), 62.5f);
			// Fastest enemy at full stacks is just over player 600
			// (2026-12-28 design: growth must really threaten).
			TestTrue(TEXT("speed just over player"),
				Enemy->GetEffectiveMoveSpeedPublic() > 600.0f
				&& Enemy->GetEffectiveMoveSpeedPublic() < 660.0f);
			TestTrue(TEXT("speed value"),
				FMath::IsNearlyEqual(Enemy->GetEffectiveMoveSpeedPublic(), 632.8f, 1.0f));
			TestTrue(TEXT("scale value"),
				FMath::IsNearlyEqual(
					ANightmareEnemyActor::DebuffScaleMultiplier(5), 1.469f, 0.01f));
		});

		It("hover caps at 4 stacks, walk at 5", [this]()
		{
			ANightmareEnemyActor* Hover = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			Hover->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
			Hover->SetDebuffStacks(99);
			TestEqual(TEXT("hover clamped"), Hover->GetDebuffStacks(), 4);
			TestEqual(TEXT("hover cap"), Hover->GetMaxDebuffStacks(), 4);
			ANightmareEnemyActor* Walk = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			Walk->SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
			Walk->SetDebuffStacks(99);
			TestEqual(TEXT("walk clamped"), Walk->GetDebuffStacks(), 5);
		});

		It("separation pushes clustered enemies apart", [this]()
		{
			TArray<FVector> Neighbours;
			Neighbours.Add(FVector(60.0f, 0.0f, 0.0f));
			Neighbours.Add(FVector(0.0f, 60.0f, 0.0f));
			const FVector Push = ANightmareEnemyActor::ComputeSeparationDirection(
				FVector::ZeroVector, Neighbours, 240.0f);
			TestTrue(TEXT("push away from neighbours"), Push.X < 0.0f && Push.Y < 0.0f);
			TArray<FVector> Far;
			Far.Add(FVector(1000.0f, 0.0f, 0.0f));
			TestTrue(TEXT("no push when far"),
				ANightmareEnemyActor::ComputeSeparationDirection(
					FVector::ZeroVector, Far, 240.0f).IsNearlyZero());
		});

		It("stacked attack deducts boosted power", [this]()
		{
			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>(GetTransientPackage());
			Stamina->SetMaxStamina(200.0f);
			Stamina->ResetStamina();
			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			FNightmareEnemyStats Stats;
			Stats.AttackPower = 10.0f;
			Enemy->ApplyStats(Stats);
			Enemy->SetDebuffStacks(3);
			TestTrue(TEXT("attack"), Enemy->TryAttackPlayer(Stamina, nullptr));
			TestEqual(TEXT("stamina"), Stamina->GetCurrentStamina(), 160.0f);
		});
	});
}

#endif
