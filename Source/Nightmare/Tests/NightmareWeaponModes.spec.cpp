// Copyright Epic Games, Inc. All Rights Reserved.
#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareWeaponTypes.h"
#include "NightmareAmmoComponent.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareWeaponModesSpec, "Nightmare.WeaponModes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareWeaponModesSpec)

void FNightmareWeaponModesSpec::Define()
{
	Describe("weapon parameter sets", [this]()
	{
		It("magazine order: shotgun least, auto middle, burst most", [this]()
		{
			TestEqual(TEXT("shotgun mag"), NightmareWeapon::ParamsFor(
				ENightmareWeaponMode::Shotgun).MagazineCapacity, 4);
			TestEqual(TEXT("auto mag"), NightmareWeapon::ParamsFor(
				ENightmareWeaponMode::Auto).MagazineCapacity, 16);
			TestEqual(TEXT("burst mag"), NightmareWeapon::ParamsFor(
				ENightmareWeaponMode::Burst).MagazineCapacity, 24);
		});
		It("shotgun: one round, many pellets; burst n=3; auto n=until empty", [this]()
		{
			const auto Sg = NightmareWeapon::ParamsFor(ENightmareWeaponMode::Shotgun);
			TestEqual(TEXT("pellets"), Sg.PelletsPerRound, 8);
			TestTrue(TEXT("all-hit ~2x single"),
				Sg.DamagePerBullet * Sg.PelletsPerRound > 90.0f
				&& Sg.DamagePerBullet * Sg.PelletsPerRound < 130.0f);
			TestEqual(TEXT("burst count"), NightmareWeapon::ParamsFor(
				ENightmareWeaponMode::Burst).BurstCount, 3);
			TestEqual(TEXT("auto count 0=until empty"), NightmareWeapon::ParamsFor(
				ENightmareWeaponMode::Auto).BurstCount, 0);
			TestEqual(TEXT("burst pellets 1"), NightmareWeapon::ParamsFor(
				ENightmareWeaponMode::Burst).PelletsPerRound, 1);
		});
		It("spread is deterministic and inside the cone", [this]()
		{
			const FVector Dir(1, 0, 0);
			const FVector A = NightmareWeapon::ApplySpread(Dir, 4.5f, 123, 3);
			const FVector B = NightmareWeapon::ApplySpread(Dir, 4.5f, 123, 3);
			TestTrue(TEXT("same seed same dir"), A.Equals(B, 0.0001f));
			TestTrue(TEXT("inside cone"),
				FVector::DotProduct(A, Dir) >= FMath::Cos(FMath::DegreesToRadians(4.5f)) - 0.001f);
			TestTrue(TEXT("zero spread straight"),
				NightmareWeapon::ApplySpread(Dir, 0.0f, 1, 0).Equals(Dir, 0.0001f));
		});
		It("chest roll only drops the three new modes", [this]()
		{
			for (int32 Roll = -6; Roll < 6; ++Roll)
			{
				const auto Mode = NightmareWeapon::ModeForChestRoll(Roll);
				TestTrue(TEXT("new mode"), Mode == ENightmareWeaponMode::Shotgun
					|| Mode == ENightmareWeaponMode::Burst
					|| Mode == ENightmareWeaponMode::Auto);
			}
		});
		It("magazine profile swap refills; reserve unlimited, reload still required", [this]()
		{
			UNightmareAmmoComponent* Ammo =
				NewObject<UNightmareAmmoComponent>(GetTransientPackage());
			Ammo->SetMagazineProfile(4, 2.0f);
			TestEqual(TEXT("shotgun mag full"), Ammo->GetAmmoInMagazine(), 4);
			for (int32 i = 0; i < 4; ++i) { TestTrue(TEXT("shot"), Ammo->TryConsumeRound()); }
			TestFalse(TEXT("empty cannot fire"), Ammo->TryConsumeRound());
			TestTrue(TEXT("reload"), Ammo->TryStartReload());
			Ammo->TickAmmo(2.1f);
			TestEqual(TEXT("refilled"), Ammo->GetAmmoInMagazine(), 4);
		});
	});
}
#endif
