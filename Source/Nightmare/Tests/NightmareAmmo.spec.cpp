// Copyright Epic Games, Inc. All Rights Reserved.
#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareAmmoComponent.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareAmmoSpec, "Nightmare.Ammo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareAmmoSpec)

void FNightmareAmmoSpec::Define()
{
	Describe("UNightmareAmmoComponent magazine/reload", [this]()
	{
		It("starts full and consumes one round per shot", [this]()
		{
			UNightmareAmmoComponent* Ammo = NewObject<UNightmareAmmoComponent>(GetTransientPackage());
			TestEqual(TEXT("capacity"), Ammo->MagazineCapacity, 8);
			TestEqual(TEXT("starts full"), Ammo->GetAmmoInMagazine(), 8);
			TestTrue(TEXT("shot consumes"), Ammo->TryConsumeRound());
			TestEqual(TEXT("one spent"), Ammo->GetAmmoInMagazine(), 7);
		});
		It("empty magazine cannot fire until reload completes", [this]()
		{
			UNightmareAmmoComponent* Ammo = NewObject<UNightmareAmmoComponent>(GetTransientPackage());
			for (int32 i = 0; i < 8; ++i) { TestTrue(TEXT("shot"), Ammo->TryConsumeRound()); }
			TestTrue(TEXT("empty"), Ammo->IsEmpty());
			TestFalse(TEXT("empty cannot fire"), Ammo->TryConsumeRound());
			TestTrue(TEXT("reload starts"), Ammo->TryStartReload());
			TestFalse(TEXT("cannot fire while reloading"), Ammo->TryConsumeRound());
			TestFalse(TEXT("cannot restart reload"), Ammo->TryStartReload());
			Ammo->TickAmmo(Ammo->ReloadDurationSeconds * 0.5f);
			TestTrue(TEXT("still reloading mid-way"), Ammo->IsReloading());
			Ammo->TickAmmo(Ammo->ReloadDurationSeconds);
			TestFalse(TEXT("reload done"), Ammo->IsReloading());
			TestEqual(TEXT("refilled from unlimited reserve"), Ammo->GetAmmoInMagazine(), 8);
		});
		It("full magazine does not reload; partial magazine can", [this]()
		{
			UNightmareAmmoComponent* Ammo = NewObject<UNightmareAmmoComponent>(GetTransientPackage());
			TestFalse(TEXT("full no reload"), Ammo->TryStartReload());
			Ammo->TryConsumeRound();
			TestTrue(TEXT("partial reloads"), Ammo->TryStartReload());
			Ammo->TickAmmo(10.0f);
			TestEqual(TEXT("topped up"), Ammo->GetAmmoInMagazine(), 8);
		});
		It("reset restores full magazine and clears reload", [this]()
		{
			UNightmareAmmoComponent* Ammo = NewObject<UNightmareAmmoComponent>(GetTransientPackage());
			Ammo->TryConsumeRound();
			Ammo->TryStartReload();
			Ammo->ResetAmmo();
			TestFalse(TEXT("not reloading"), Ammo->IsReloading());
			TestEqual(TEXT("full"), Ammo->GetAmmoInMagazine(), 8);
		});
	});
}
#endif
