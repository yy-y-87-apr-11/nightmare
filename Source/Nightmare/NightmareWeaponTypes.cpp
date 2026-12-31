// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareWeaponTypes.h"

namespace NightmareWeapon
{
FNightmareWeaponParams ParamsFor(ENightmareWeaponMode Mode)
{
	FNightmareWeaponParams P;
	switch (Mode)
	{
	case ENightmareWeaponMode::Shotgun:
		// 1 round -> 8 pellets x14 (all-hit 112, ~2.2x single),
		// pump cadence, short lifetime = effective range ~24m.
		P.BurstCount = 1; P.ShotInterval = 0.9f; P.PostBurstCooldown = 0.9f;
		P.BaseSpreadDeg = 4.5f; P.RecoilPitchPerShot = 1.2f;
		P.DamagePerBullet = 14.0f; P.PelletsPerRound = 8;
		P.ProjectileLifetime = 0.4f; P.MagazineCapacity = 4;
		P.ReloadDuration = 2.0f;
		break;
	case ENightmareWeaponMode::Burst:
		// 3 x 35 at 0.08s; magazine 24 = eight full bursts (most).
		P.BurstCount = 3; P.ShotInterval = 0.08f; P.PostBurstCooldown = 0.35f;
		P.BaseSpreadDeg = 0.3f; P.SpreadPerShotDeg = 0.3f;
		P.DamagePerBullet = 35.0f; P.MagazineCapacity = 24;
		break;
	case ENightmareWeaponMode::Auto:
		// n until empty/release, 0.08s, 16 dmg, 16-round magazine.
		P.BurstCount = 0; P.ShotInterval = 0.08f; P.PostBurstCooldown = 0.25f;
		P.BaseSpreadDeg = 0.5f; P.SpreadPerShotDeg = 0.15f;
		P.RecoilPitchPerShot = 0.35f; P.DamagePerBullet = 16.0f;
		P.MagazineCapacity = 16; P.ReloadDuration = 2.2f;
		break;
	default: // Single / None: settled bolt-action baseline.
		break;
	}
	return P;
}

FString DisplayName(ENightmareWeaponMode Mode)
{
	switch (Mode)
	{
	case ENightmareWeaponMode::Shotgun: return TEXT("霰彈");
	case ENightmareWeaponMode::Burst: return TEXT("三連發");
	case ENightmareWeaponMode::Auto: return TEXT("全自動");
	default: return TEXT("單發");
	}
}

FString WorldLabel(ENightmareWeaponMode Mode)
{
	switch (Mode)
	{
	case ENightmareWeaponMode::Shotgun: return TEXT("SHOTGUN");
	case ENightmareWeaponMode::Burst: return TEXT("BURST x3");
	case ENightmareWeaponMode::Auto: return TEXT("AUTO");
	default: return TEXT("SINGLE");
	}
}

FVector ApplySpread(const FVector& Direction, float SpreadDeg,
	int32 Seed, int32 Index)
{
	const FVector Dir = Direction.GetSafeNormal();
	if (Dir.IsNearlyZero() || SpreadDeg <= 0.0f)
	{
		return Dir.IsNearlyZero() ? FVector(1, 0, 0) : Dir;
	}
	FRandomStream Rng(Seed * 7919 + Index * 104729 + 17);
	// Uniform-in-cone: cos(theta) uniform in [cos(max), 1].
	const float CosMax = FMath::Cos(FMath::DegreesToRadians(SpreadDeg));
	const float CosTheta = Rng.FRandRange(CosMax, 1.0f);
	const float SinTheta = FMath::Sqrt(FMath::Max(0.0f, 1.0f - CosTheta * CosTheta));
	const float Phi = Rng.FRandRange(0.0f, 2.0f * PI);
	const FVector Helper = FMath::Abs(Dir.Z) < 0.9f
		? FVector(0, 0, 1) : FVector(0, 1, 0);
	const FVector Right = FVector::CrossProduct(Dir, Helper).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Right, Dir);
	return (Dir * CosTheta
		+ (Right * FMath::Cos(Phi) + Up * FMath::Sin(Phi)) * SinTheta)
		.GetSafeNormal();
}

ENightmareWeaponMode ModeForChestRoll(int32 Roll)
{
	switch (FMath::Abs(Roll) % 3)
	{
	case 0: return ENightmareWeaponMode::Shotgun;
	case 1: return ENightmareWeaponMode::Burst;
	default: return ENightmareWeaponMode::Auto;
	}
}
}
