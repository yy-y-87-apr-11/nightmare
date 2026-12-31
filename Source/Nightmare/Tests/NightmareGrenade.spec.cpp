// Copyright Epic Games, Inc. All Rights Reserved.
#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareAmmoComponent.h"
#include "NightmareGrenadeActor.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareGrenadeSpec, "Nightmare.Grenade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareGrenadeSpec)

void FNightmareGrenadeSpec::Define()
{
	Describe("grenade stock (per player)", [this]()
	{
		It("starts with 2, consumes per throw, refills on reset", [this]()
		{
			UNightmareAmmoComponent* Ammo =
				NewObject<UNightmareAmmoComponent>(GetTransientPackage());
			TestEqual(TEXT("capacity"), UNightmareAmmoComponent::GrenadeCapacity, 2);
			TestEqual(TEXT("starts full"), Ammo->GetGrenadesRemaining(), 2);
			TestTrue(TEXT("first throw"), Ammo->TryConsumeGrenade());
			TestTrue(TEXT("second throw"), Ammo->TryConsumeGrenade());
			TestFalse(TEXT("empty cannot throw"), Ammo->TryConsumeGrenade());
			Ammo->ResetAmmo();
			TestEqual(TEXT("refilled next round"), Ammo->GetGrenadesRemaining(), 2);
		});
	});
	Describe("blast falloff", [this]()
	{
		It("centre full, edge low, outside zero", [this]()
		{
			using G = ANightmareGrenadeActor;
			TestEqual(TEXT("enemy centre"),
				G::ComputeBlastDamage(0.0f, G::EnemyDamageCentre, G::EnemyDamageEdge),
				G::EnemyDamageCentre);
			TestTrue(TEXT("mid between"),
				G::ComputeBlastDamage(G::BlastRadius * 0.5f,
					G::EnemyDamageCentre, G::EnemyDamageEdge)
					> G::EnemyDamageEdge);
			TestEqual(TEXT("outside zero"),
				G::ComputeBlastDamage(G::BlastRadius + 1.0f,
					G::EnemyDamageCentre, G::EnemyDamageEdge), 0.0f);
			TestTrue(TEXT("friendly centre hurts but is survivable"),
				G::FriendlyDamageCentre > 0.0f && G::FriendlyDamageCentre < 200.0f);
		});
		It("timed fuse, not impact", [this]()
		{
			TestTrue(TEXT("fuse in real-grenade range"),
				ANightmareGrenadeActor::FuseSeconds >= 1.5f
					&& ANightmareGrenadeActor::FuseSeconds <= 5.0f);
		});
	});
}
#endif
