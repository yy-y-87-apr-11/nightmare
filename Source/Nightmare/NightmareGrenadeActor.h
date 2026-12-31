// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightmareGrenadeActor.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;

/**
 * Hand grenade (2026-12-31 design): per-player stock of 2, G ejects
 * it straight along the crosshair (no throw animation), real timed
 * fuse — the clock starts at ejection, so a long flight airbursts
 * exactly like a real grenade. Gravity arc + damped bounces off
 * level geometry. Blast damages enemies hard and the thrower /
 * companions too (friendly fire is the cost that keeps it honest).
 * Authority simulates fuse + damage; movement replicates, the
 * explosion flash multicasts.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareGrenadeActor : public AActor
{
	GENERATED_BODY()
public:
	ANightmareGrenadeActor();
	virtual void Tick(float DeltaSeconds) override;

	/** Fuse seconds from ejection to detonation (timed, not impact). */
	static constexpr float FuseSeconds = 2.0f;
	/** Ejection speed along the crosshair (cm/s). */
	static constexpr float LaunchSpeed = 1750.0f;
	/** Blast radius: full falloff to the edge values below. */
	static constexpr float BlastRadius = 450.0f;
	/** Enemy damage at centre / edge (bullet = 50). */
	static constexpr float EnemyDamageCentre = 300.0f;
	static constexpr float EnemyDamageEdge = 60.0f;
	/** Player/companion stamina damage centre / edge (pool = 200). */
	static constexpr float FriendlyDamageCentre = 60.0f;
	static constexpr float FriendlyDamageEdge = 15.0f;

	/** Linear falloff, pure + unit-tested. 0 outside the radius. */
	static float ComputeBlastDamage(float Distance, float Centre, float Edge);

	void Launch(const FVector& Direction);
	/** Explicit velocity (capture/acceptance staging). */
	void LaunchWithVelocity(const FVector& InVelocity);
	bool HasExploded() const { return bExploded; }
	float GetFuseRemaining() const { return FuseRemaining; }
	/** Detonate now (authority). Safe to call once. */
	void Explode();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastExplosionFX(FVector_NetQuantize Location);

private:
	void ApplyExplosionFX(const FVector& Location);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BlinkMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> FlashMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> FlashLight;

	FVector Velocity = FVector::ZeroVector;
	float FuseRemaining = FuseSeconds;
	float FlashTimeRemaining = 0.0f;
	bool bExploded = false;
	bool bLaunched = false;
};
