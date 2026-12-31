// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightmareProjectileTypes.h"
#include "NightmareProjectileActor.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class ANightmareEnemyActor;

/**
 * P13–P17 graybox projectile. Straight-line flight, elongated hit box, damages enemies only.
 * Spec-friendly: TickFlight / TryApplyHitToEnemy need no World.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareProjectileActor : public AActor
{
	GENERATED_BODY()

public:
	ANightmareProjectileActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** P14 default = WalkSpeed * 10 (600 -> 6000). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Projectile")
	static float ComputeDefaultSpeed(float WalkSpeed);

	/** P17 default = PlayerMaxStamina / 20 (1000 -> 50). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Projectile")
	static float ComputeDefaultDamage(float PlayerMaxStamina);

	/**
	 * Crosshair convergence (pure, unit-tested). The third-person camera
	 * sits ~70cm right / 55cm above the pawn while the muzzle is only
	 * ~16cm right, so firing parallel to the camera ray misses a
	 * centre-crosshair target by ~54cm laterally — more than the enemy
	 * capsule radius (40) plus the projectile half-width (8), which is
	 * why aimed shots at Hover enemies sailed past. Converge the
	 * muzzle ray onto the camera ray's aim point instead. Falls back to
	 * the camera direction when there is no aim point, the point is
	 * point-blank (<60cm from the muzzle), or it would bend the shot
	 * more than ~35 degrees off the camera ray (aim point behind the
	 * muzzle plane, e.g. a wall between camera and gun).
	 */
	static FVector ComputeConvergedAimDirection(
		const FVector& SpawnLocation,
		const FVector& CameraDirection,
		const FVector& AimPoint,
		bool bHasAimPoint);

	/**
	 * Radius of the swept sphere used for flight collision (pure,
	 * unit-tested). Twice the visual half-width, clamped to 14..24cm:
	 * a modest aim assist so a crosshair-on-target shot connects even
	 * with a few cm of convergence/parallax error, without turning the
	 * tracer into a beach ball.
	 */
	static float ComputeSweepRadius(const FVector& InHalfExtents);

	/**
	 * Tracer visual scales (pure, unit-tested). The hit box is a chunky
	 * 80x16x16cm gameplay volume; the visible bullet is a slim bright
	 * core (3.5cm cross-section) inside a faint halo (8cm), both unlit
	 * additive so the glow reads under the Low preset (BloomQuality=0)
	 * without a per-bullet point light. Scales are for the 100cm
	 * engine cube. Length follows HalfExtents.X so companion/player
	 * tracers keep their proportions.
	 */
	static FVector ComputeTracerCoreScale(const FVector& InHalfExtents);
	static FVector ComputeTracerHaloScale(const FVector& InHalfExtents);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Projectile")
	void ConfigureProjectile(
		const FVector& InDirection,
		float InSpeed,
		float InDamage,
		ENightmareProjectileTrajectory InTrajectory,
		const FVector& InHalfExtents,
		float InMaxLifetime = 3.0f,
		float InGravityScale = 0.0f);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Projectile")
	bool IsConsumed() const { return bConsumed; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Projectile")
	FVector GetFlightDirection() const { return FlightDirection; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Projectile")
	float GetSpeed() const { return Speed; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Projectile")
	float GetDamage() const { return Damage; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Projectile")
	ENightmareProjectileTrajectory GetTrajectory() const { return Trajectory; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Projectile")
	FVector GetHalfExtents() const { return HalfExtents; }

	/** Advances along flight direction. Returns displacement applied. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Projectile")
	FVector TickFlight(float DeltaSeconds);

	/** P19 entry: damages enemy, consumes projectile. Returns false if already consumed / invalid. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Projectile")
	bool TryApplyHitToEnemy(ANightmareEnemyActor* Enemy);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Projectile")
	void Consume();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> HitBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GrayboxMesh;

	/** Faint additive halo around the bright core (tracer glow). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> HaloMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Projectile")
	bool bConsumed;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Projectile")
	FVector FlightDirection;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile", meta = (ClampMin = "0.0"))
	float Speed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile", meta = (ClampMin = "0.0"))
	float Damage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile")
	ENightmareProjectileTrajectory Trajectory;

	/** P16: half-extents along local X (forward) / Y / Z — collision and mesh share these. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile", meta = (ClampMin = "0.0"))
	FVector HalfExtents;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile", meta = (ClampMin = "0.0"))
	float MaxLifetime;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Projectile")
	float Age;
	/** Ballistic velocity (gravity drop reserved; scale 0 = straight). */
	FVector Velocity = FVector::ZeroVector;
	float GravityScale = 0.0f;

	void ApplyVisualFromHalfExtents();
	void ApplyTracerGlowMaterial();
	void TryResolveSweepHit(const FHitResult& Hit);

	UFUNCTION()
	void OnHitBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);
};
