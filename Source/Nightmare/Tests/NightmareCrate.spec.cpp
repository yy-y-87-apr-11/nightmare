// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "NightmareDestructibleCrate.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareCrateSpec,
	"Nightmare.Crate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareCrateSpec)

void FNightmareCrateSpec::Define()
{
	Describe("ANightmareDestructibleCrate pilot", [this]()
	{
		It("impact damage only above the slam threshold", [this]()
		{
			TestEqual(TEXT("gentle push"), ANightmareDestructibleCrate::ComputeImpactDamage(300.0f), 0.0f);
			TestEqual(TEXT("at threshold"), ANightmareDestructibleCrate::ComputeImpactDamage(650.0f), 0.0f);
			TestTrue(TEXT("hard slam damages"), ANightmareDestructibleCrate::ComputeImpactDamage(1200.0f) > 0.0f);
		});

		It("two default projectile hits break a 100hp crate", [this]()
		{
			ANightmareDestructibleCrate* Crate =
				NewObject<ANightmareDestructibleCrate>(GetTransientPackage());
			Crate->InitCrate(nullptr, 1.5f, 100.0f);
			TestFalse(TEXT("first 50dmg hit"), Crate->ApplyCrateDamage(50.0f, FVector::ZeroVector));
			TestEqual(TEXT("health after first"), Crate->GetHealth(), 50.0f);
			TestTrue(TEXT("second 50dmg hit breaks"), Crate->ApplyCrateDamage(50.0f, FVector::ZeroVector));
			TestTrue(TEXT("broken flag"), Crate->IsBroken());
			TestFalse(TEXT("no double break"), Crate->ApplyCrateDamage(50.0f, FVector::ZeroVector));
		});
	});
}

#endif
