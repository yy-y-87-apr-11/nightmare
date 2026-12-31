// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightmareDestructibleCrate.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * Pilot pushable + destructible wooden crate (2026-12-26).
 * Ten are placed in one street cluster so the user can push and
 * shoot them in a single PIE session; the count is to be reduced
 * after that test. The mesh component is the root (the proven
 * AStaticMeshActor-style render path), simulating physics so the
 * player capsule and projectiles can shove it. Health depletion
 * (projectile hits via ApplyCrateDamage, or hard impacts) breaks
 * it into short-lived plank debris. No respawn within a session.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareDestructibleCrate : public AActor
{
	GENERATED_BODY()

public:
	ANightmareDestructibleCrate();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;

	/** Configure mesh/scale/health before or just after spawn. */
	void InitCrate(UStaticMesh* Mesh, float InScale, float InHealth,
		float InMassKg = 18.0f, const FName& InTag = TEXT("PilotCrate"));

	/** Attach a visual-only extra mesh (e.g. coffin lid) to the
	 * simulating root so the pair pushes as one body. */
	void AttachExtraMesh(UStaticMesh* Mesh, const FVector& RelativeLoc);

	/**
	 * Apply damage plus an optional physics impulse. Returns true
	 * when this hit broke the crate. World-less safe for specs:
	 * debris spawning is skipped without a world.
	 */
	bool ApplyCrateDamage(float DamageAmount, const FVector& Impulse);

	/** Impact speed (cm/s) above which collisions start damaging. */
	static float ComputeImpactDamage(float ImpactSpeed);

	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }
	float GetMassKg() const { return MassKg; }
	/** Debris planks spawned by the break (0 until broken). */
	int32 GetLastDebrisCount() const { return LastDebrisCount; }
	/** Debris sizing by prop class: plank length scale from the
	 * prop's longest dimension (crate ~90cm -> ~0.9, coffin
	 * 217cm -> capped 1.7) and per-plank mass from prop mass
	 * (crate 6kg -> 2kg floor, coffin 80kg -> ~11kg). */
	static float ComputeDebrisLengthScale(float LongestDimCm);
	static float ComputeDebrisMassKg(float PropMassKg);
	/** Player shove: mass-scaled delta-v so empty crates move
	 * easily, coffins/chests moderately, the cart slowly but
	 * controllably (PIE 2026-12-26: CMC push alone moved none
	 * of them reliably). Returns applied delta-v cm/s. */
	float ApplyPlayerShove(const FVector& Direction);
	static float ComputeShoveDeltaV(float InMassKg);
	/** Stand still (blocking) until first player shove, then
	 * simulate -- upright leaning coffins topple on their own
	 * if simulated from spawn. */
	void SetStartStaticUntilShove();
	/** Anchored sturdy structure (outhouse, 2026-12-31): cannot be
	 * pushed or shot loose -- player shove and projectile impulse
	 * do nothing; only sustained damage breaks it into debris. */
	void SetAnchored(bool bInAnchored);
	bool IsAnchored() const { return bAnchored; }
	bool IsBroken() const { return bBroken; }
	UStaticMeshComponent* GetMeshComponent() const { return MeshComp; }

protected:
	UFUNCTION()
	void OnCrateHit(UPrimitiveComponent* HitComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, FVector NormalImpulse,
		const FHitResult& Hit);

private:
	/** Static-until-shove props (upright coffins) have Simulate
	 * Physics off; enable + wake before AddImpulse or UE warns
	 * and drops the impulse. */
	bool EnsureSimulatingPhysics();
	void BreakCrate(const FVector& Impulse);
	int32 SpawnDebris(const FVector& Impulse);
	void ApplyCrateInit();
	void ApplyExtraMesh();
	bool IsClientLocalDuplicate() const;
	UFUNCTION() void OnRep_CrateInit();
	UFUNCTION(NetMulticast, Reliable) void MulticastBreakFX(FVector_NetQuantize Impulse);

	UPROPERTY(VisibleAnywhere, Category = "Nightmare|Crate")
	TObjectPtr<UStaticMeshComponent> MeshComp;

	// Replicated init: art placement runs on every machine, so the
	// host copy replicates mesh/scale/health and client-local copies
	// destroy themselves in BeginPlay (see IsClientLocalDuplicate).
	UPROPERTY(ReplicatedUsing = OnRep_CrateInit)
	TObjectPtr<UStaticMesh> InitMesh;
	UPROPERTY(ReplicatedUsing = OnRep_CrateInit)
	float InitScale = 1.0f;
	UPROPERTY(Replicated)
	FName CrateTag = TEXT("PilotCrate");
	UPROPERTY(ReplicatedUsing = OnRep_CrateInit)
	TObjectPtr<UStaticMesh> ExtraMesh;
	UPROPERTY(ReplicatedUsing = OnRep_CrateInit)
	FVector ExtraRelativeLoc = FVector::ZeroVector;
	UPROPERTY(Replicated)
	float MassKg = 18.0f;
	UPROPERTY(Replicated)
	float Health = 100.0f;
	UPROPERTY(Replicated)
	float MaxHealth = 100.0f;
	UPROPERTY(ReplicatedUsing = OnRep_CrateInit)
	bool bAnchored = false;
	bool bBroken = false;
	int32 LastDebrisCount = 0;
	bool bExtraApplied = false;
};
