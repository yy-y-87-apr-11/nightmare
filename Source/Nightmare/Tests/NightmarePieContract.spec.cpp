// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareEnemyActor.h"
#include "NightmareEnemyHealthComponent.h"
#include "NightmareEnemySpawner.h"
#include "NightmareEnemyTypes.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemSpawner.h"
#include "NightmareItemTypes.h"
#include "NightmarePickupActor.h"
#include "NightmareStaminaComponent.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmarePieContractSpec,
	"Nightmare.PieContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmarePieContractSpec)

void FNightmarePieContractSpec::Define()
{
	Describe("Opening spawns (PIE step 10 / U9.5)", [this]()
	{
		It("enemy spawner opens with three enemies configured", [this]()
		{
			ANightmareEnemySpawner* Spawner = NewObject<ANightmareEnemySpawner>(GetTransientPackage());
			TestEqual(TEXT("initial enemies"), Spawner->GetInitialSpawnCount(), 3);
		});

		It("item spawner opens with pickups configured", [this]()
		{
			ANightmareItemSpawner* Spawner = NewObject<ANightmareItemSpawner>(GetTransientPackage());
			TestEqual(TEXT("initial pickups"), Spawner->GetInitialSpawnCount(), 12); // doubled twice 2026-12-23
			TestEqual(TEXT("alive pickup cap"), Spawner->GetMaxAlivePickups(), 40);
		});
	});

	Describe("Enemy debug text gate (U9.8)", [this]()
	{
		It("is off without a Test Mode player", [this]()
		{
			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			TestFalse(TEXT("debug text off"), Enemy->IsDebugTextEnabled());
		});
	});

	Describe("Fail popup modal freeze", [this]()
	{
		It("frozen enemy cannot attack or take projectile damage", [this]()
		{
			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>(GetTransientPackage());
			Stamina->SetMaxStamina(100.0f);
			Stamina->ResetStamina();

			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			FNightmareEnemyStats Stats;
			Stats.AttackPower = 17.0f;
			Enemy->ApplyStats(Stats);
			Enemy->ApplyRolledHealth(100.0f);
			Enemy->SetGameplayFrozen(true);

			TestTrue(TEXT("frozen"), Enemy->IsGameplayFrozen());
			TestFalse(TEXT("no attack"), Enemy->TryAttackPlayer(Stamina, nullptr));
			TestEqual(TEXT("stamina unchanged"), Stamina->GetCurrentStamina(), 100.0f);
			TestFalse(TEXT("no projectile damage"), Enemy->TryTakeProjectileHit(50.0f));
			TestEqual(TEXT("health unchanged"), Enemy->GetEnemyHealth()->GetCurrentHealth(), 100.0f);
			TestFalse(TEXT("still alive"), Enemy->IsDespawned());

			Enemy->SetGameplayFrozen(false);
			TestTrue(TEXT("attack after unfreeze"), Enemy->TryAttackPlayer(Stamina, nullptr));
			TestEqual(TEXT("stamina after unfreeze"), Stamina->GetCurrentStamina(), 83.0f);
		});

		It("touch height gate rejects across floors, allows same floor", [this]()
		{
			TestTrue(TEXT("same floor"), ANightmareEnemyActor::IsTouchHeightCompatible(190.0f, 190.0f));
			TestTrue(TEXT("hover above player"), ANightmareEnemyActor::IsTouchHeightCompatible(330.0f, 190.0f));
			TestFalse(TEXT("enemy one floor below"), ANightmareEnemyActor::IsTouchHeightCompatible(190.0f, 590.0f));
			TestFalse(TEXT("enemy one floor above"), ANightmareEnemyActor::IsTouchHeightCompatible(590.0f, 190.0f));
		});

		It("pickup eat height gate: cruise/high altitude cannot eat ground items", [this]()
		{
			// Ground pickup centre 190: Walk 176 and descended Hover
			// 210 eat; Hover cruise 260 and possessed-high 900 do not.
			TestTrue(TEXT("walk eats"), ANightmareEnemyActor::IsPickupEatHeightCompatible(176.0f, 190.0f));
			TestTrue(TEXT("descended hover eats"), ANightmareEnemyActor::IsPickupEatHeightCompatible(210.0f, 190.0f));
			TestFalse(TEXT("cruise hover cannot eat"), ANightmareEnemyActor::IsPickupEatHeightCompatible(260.0f, 190.0f));
			TestFalse(TEXT("high possessed cannot eat"), ANightmareEnemyActor::IsPickupEatHeightCompatible(900.0f, 190.0f));
			TestFalse(TEXT("below floor cannot eat"), ANightmareEnemyActor::IsPickupEatHeightCompatible(190.0f, 590.0f));
		});

		It("hover prone-body hit capsule on for Hover, off for Walk", [this]()
		{
			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
			TestTrue(TEXT("hover capsule on"), Enemy->IsHoverHitCapsuleEnabled());
			Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
			TestFalse(TEXT("walk capsule off"), Enemy->IsHoverHitCapsuleEnabled());
		});

		It("hover chasing second-floor target rises to that floor", [this]()
		{
			ANightmareEnemyActor* Enemy = NewObject<ANightmareEnemyActor>(GetTransientPackage());
			Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
			Enemy->SetHoverHeight(160.0f);
			Enemy->SetMoveMode(ENightmareEnemyMoveMode::Chase);
			Enemy->SetChaseTargetLocation(FVector(0.0f, 0.0f, 590.0f));
			TestEqual(TEXT("desired z follows target floor"), Enemy->ComputeDesiredWorldZ(100.0f), 660.0f);

			Enemy->SetChaseTargetLocation(FVector(0.0f, 0.0f, 190.0f));
			TestEqual(TEXT("desired z keeps hover height on ground floor"), Enemy->ComputeDesiredWorldZ(100.0f), 260.0f);
		});

		It("frozen pickup cannot be collected or touch-applied", [this]()
		{
			UNightmareInventoryComponent* Inv = NewObject<UNightmareInventoryComponent>(GetTransientPackage());
			ANightmarePickupActor* Pickup = NewObject<ANightmarePickupActor>(GetTransientPackage());
			FNightmareItemDef Def;
			Def.InteractMode = ENightmareItemInteractMode::HoldToUse;
			Def.EffectType = ENightmareItemEffectType::Stamina;
			Pickup->SetItemDef(Def);
			Pickup->SetGameplayFrozen(true);

			TestTrue(TEXT("frozen"), Pickup->IsGameplayFrozen());
			TestFalse(TEXT("no collect"), Pickup->TryCollectInto(Inv));
			TestFalse(TEXT("not collected"), Pickup->IsCollected());

			Pickup->SetGameplayFrozen(false);
			TestTrue(TEXT("collect after unfreeze"), Pickup->TryCollectInto(Inv));
		});
	});
}

#endif
