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

		It("coffin-class medium prop: 100hp/80kg, two hits break, debris sized up", [this]()
		{
			ANightmareDestructibleCrate* Coffin =
				NewObject<ANightmareDestructibleCrate>(GetTransientPackage());
			Coffin->InitCrate(nullptr, 1.0f, 100.0f, 80.0f, TEXT("CoffinProp"));
			TestEqual(TEXT("coffin max health"), Coffin->GetMaxHealth(), 100.0f);
			TestEqual(TEXT("coffin mass"), Coffin->GetMassKg(), 80.0f);
			TestFalse(TEXT("first 50dmg hit"), Coffin->ApplyCrateDamage(50.0f, FVector::ZeroVector));
			TestEqual(TEXT("health after first"), Coffin->GetHealth(), 50.0f);
			TestTrue(TEXT("second 50dmg hit breaks"), Coffin->ApplyCrateDamage(50.0f, FVector::ZeroVector));
			TestTrue(TEXT("broken flag"), Coffin->IsBroken());
			// Medium-prop grading vs crate: longer/heavier debris,
			// shove delta-v between crate (fast) and cart (slow).
			TestTrue(TEXT("coffin debris longer than crate"),
				ANightmareDestructibleCrate::ComputeDebrisLengthScale(217.0f)
					> ANightmareDestructibleCrate::ComputeDebrisLengthScale(90.0f));
			TestTrue(TEXT("coffin debris heavier than crate"),
				ANightmareDestructibleCrate::ComputeDebrisMassKg(80.0f)
					> ANightmareDestructibleCrate::ComputeDebrisMassKg(6.0f));
			const float CoffinShove = ANightmareDestructibleCrate::ComputeShoveDeltaV(80.0f);
			TestTrue(TEXT("coffin shove between crate and cart"),
				CoffinShove < ANightmareDestructibleCrate::ComputeShoveDeltaV(6.0f)
					&& CoffinShove > ANightmareDestructibleCrate::ComputeShoveDeltaV(450.0f));
			const float CartShove = ANightmareDestructibleCrate::ComputeShoveDeltaV(450.0f);
			TestTrue(TEXT("cart shove laborious but movable 45-60"), CartShove >= 45.0f && CartShove <= 60.0f);
		});

		It("anchored outhouse: 600hp/1200kg, shove does nothing, 12 hits break", [this]()
		{
			ANightmareDestructibleCrate* Outhouse =
				NewObject<ANightmareDestructibleCrate>(GetTransientPackage());
			Outhouse->InitCrate(nullptr, 1.0f, 600.0f, 1200.0f, TEXT("OuthouseProp"));
			Outhouse->SetAnchored(true);
			TestTrue(TEXT("anchored"), Outhouse->IsAnchored());
			TestEqual(TEXT("shove delta-v zero"), Outhouse->ApplyPlayerShove(FVector(1,0,0)), 0.0f);
			bool bEarly = false;
			for (int32 I = 0; I < 11; ++I) { bEarly |= Outhouse->ApplyCrateDamage(50.0f, FVector(420,0,60)); }
			TestFalse(TEXT("11 hits no break"), bEarly);
			TestTrue(TEXT("12th hit breaks"), Outhouse->ApplyCrateDamage(50.0f, FVector(420,0,60)));
		});
	});
}

#endif
