// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "NightmareWeaponTypes.generated.h"

/**
 * Weapon fire modes (2026-12-31): single / shotgun / burst / auto.
 * One parameter set per mode; switching mode = swapping the set,
 * never a second code path (docs/WEAPON_FIRE_MODES_RESEARCH_2026-12-31.md).
 * Burst and auto are the same n-shot state machine: burst n=3,
 * auto n=until magazine empty or trigger released. Shotgun is the
 * different accounting: 1 round consumed, PelletsPerRound projectiles
 * in the same instant. Reserve ammo unlimited; magazine still reloads.
 */
UENUM(BlueprintType)
enum class ENightmareWeaponMode : uint8
{
	None UMETA(DisplayName = "None"),
	Single UMETA(DisplayName = "Single"),
	Shotgun UMETA(DisplayName = "Shotgun"),
	Burst UMETA(DisplayName = "Burst"),
	Auto UMETA(DisplayName = "Auto")
};

USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareWeaponParams
{
	GENERATED_BODY()
	/** Shots per trigger pull; 0 = until empty / trigger released. */
	int32 BurstCount = 1;
	float ShotInterval = 0.32f;
	/** Cooldown after a burst finishes. */
	float PostBurstCooldown = 0.32f;
	float BaseSpreadDeg = 0.0f;
	float SpreadPerShotDeg = 0.0f;
	float RecoilPitchPerShot = 0.55f;
	float BulletSpeed = 6000.0f;
	/** Reserved ballistic drop; 0 = current straight flight. */
	float GravityScale = 0.0f;
	float DamagePerBullet = 50.0f;
	/** Shotgun only; burst/auto/single always 1. */
	int32 PelletsPerRound = 1;
	float ProjectileLifetime = 3.0f;
	int32 MagazineCapacity = 8;
	float ReloadDuration = 1.6f;
};

namespace NightmareWeapon
{
	FNightmareWeaponParams ParamsFor(ENightmareWeaponMode Mode);
	/** Player-facing name (HUD toast). */
	FString DisplayName(ENightmareWeaponMode Mode);
	/** ASCII world-label name (default font has no CJK). */
	FString WorldLabel(ENightmareWeaponMode Mode);
	/** Deterministic cone spread: same seed+index = same direction
	 *  on host and client (shotgun pellets / burst accumulation). */
	FVector ApplySpread(const FVector& Direction, float SpreadDeg,
		int32 Seed, int32 Index);
	/** Chest drop roll: one of shotgun/burst/auto. Pure given roll. */
	ENightmareWeaponMode ModeForChestRoll(int32 Roll);
}
