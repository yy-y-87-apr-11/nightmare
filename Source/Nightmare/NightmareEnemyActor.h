// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightmareEnemyTypes.h"
#include "NightmareEnemyActor.generated.h"

class USceneComponent;
class UCapsuleComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class USphereComponent;
class UPointLightComponent;
class UNightmareEnemyRoller;
class UNightmareEnemyHealthComponent;
class UNightmareStaminaComponent;
class ACharacter;
class UAnimSequence;
class ANightmarePickupActor;
struct FNightmareItemDef;

/**
 * Graybox enemy. P5 movement/stats; P6 touch damage + despawn; P7 knockback via shared ApplyHitKnockback.
 * P12: Hover vs Walk. P18 health + P19 projectile hit despawn.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareEnemyActor : public AActor
{
	GENERATED_BODY()

public:
	ANightmareEnemyActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	bool IsDespawned() const { return bDespawned; }

	/** Modal freeze (fail popup): stops movement, touch attack and projectile damage. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetGameplayFrozen(bool bFrozen, bool bPauseAnims = true);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	bool IsGameplayFrozen() const { return bGameplayFrozen; }

	/** Observer possession drive (PIE 2026-12-29): AI stays frozen
	 * but animation must keep updating from the observer's drive
	 * speed -- frozen tick + bPauseAnims read as a statue. */
	void SetPossessedDrive(bool bDriven);
	void SetPossessedDriveSpeed(float SpeedCmPerSec) { PossessedDriveSpeed = SpeedCmPerSec; }
	bool IsPossessedDrive() const { return bPossessedDrive; }
	float GetPossessedDriveSpeed() const { return PossessedDriveSpeed; }

	/** U9.8: enemy toast/debug text only while the player's Test Mode HUD is on. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	bool IsDebugTextEnabled() const;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void Despawn();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void ApplyStats(const FNightmareEnemyStats& InStats);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	FNightmareEnemyStats GetStats() const { return Stats; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	UNightmareEnemyHealthComponent* GetEnemyHealth() const { return EnemyHealth; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void ApplyRolledHealth(float MaxHealth);

	/**
	 * P6/P7 Spec-friendly attack: ApplyDelta(-AttackPower), optional knockback, then Despawn.
	 * Returns false if already despawned or Stamina is null (enemy stays).
	 */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	bool TryAttackPlayer(UNightmareStaminaComponent* Stamina, ACharacter* KnockbackCharacter);

	/** P19: projectile overlap entry — ApplyDamage then Despawn when health <= 0. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	bool TryTakeProjectileHit(float DamageAmount);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetBehaviorRoller(UNightmareEnemyRoller* InRoller);

	/**
	 * Skeletal clip selection (pure, unit-tested). Hover reads apart from
	 * Walk by locomotion clip: prone Drag swim at every range (no Reach
	 * swap up close, where fog finally clears) vs upright Shamble/Reach.
	 */
	enum class EEnemyAnim : uint8 { Idle, Shamble, Drag, Reach, Attack };
	static EEnemyAnim SelectEnemyAnim(float DistanceToPlayer, float MoveSpeed, bool bAttacking, bool bHover = false);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	bool IsSkeletalVisualActive() const { return bSkeletalVisual; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	FString GetCurrentAnimName() const;

	/** Capture/preview only: pretend the player is this far away (-1 = off). */
	void SetAnimPreviewDistance(float Distance) { AnimPreviewDistance = Distance; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetMoveMode(ENightmareEnemyMoveMode InMode);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	ENightmareEnemyMoveMode GetMoveMode() const { return MoveMode; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetLocomotionType(ENightmareEnemyLocomotionType InType);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	ENightmareEnemyLocomotionType GetLocomotionType() const { return LocomotionType; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetHoverHeight(float Height);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	float GetHoverHeight() const { return HoverHeight; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	float GetDesiredHeightAboveGround() const;

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	float ComputeDesiredWorldZ(float GroundZ) const;

	/** Touch only counts on roughly the same floor (centers within 180cm). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	static bool IsTouchHeightCompatible(float EnemyZ, float PlayerZ);

	/** Eating a pickup needs the body at item height (centers within
	 * 60cm): a Hover enemy at cruise altitude (center ~70cm above a
	 * ground pickup) or possessed high overhead must descend first --
	 * horizontal overlap alone used to eat ground items from the sky
	 * (PIE 2026-12-31). The AI detour already descends to item+20. */
	static bool IsPickupEatHeightCompatible(float EnemyZ, float PickupZ);
	/** Hover prone-body hit capsule is enabled only for Hover. */
	bool IsHoverHitCapsuleEnabled() const;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetInjectedGroundZ(float GroundZ);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void ApplyLocomotionHeight();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetChaseTargetLocation(const FVector& WorldLocation);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetWanderDirection(const FVector& WorldDirectionXY);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetWanderSpeedScale(float Scale);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetTimeUntilRetarget(float Seconds);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	float GetTimeUntilRetarget() const { return TimeUntilRetarget; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	FVector TickMovement(float DeltaSeconds);

	// --- Walk unstuck (2026-12-28 PIE: ground enemies wedge easily) ---
	// Straight-line steering + wall slide stalls head-on against
	// furniture/walls/corners (slide projection -> ~0). Detect intended
	// vs actual displacement; when stuck, sidestep along the obstacle
	// tangent (alternating side each trigger) for a short burst, then
	// resume chase/wander/debuff-seek. Walk only; Hover untouched.
	static constexpr float UnstuckDetectSeconds = 0.6f;
	static constexpr float UnstuckMoveRatio = 0.25f;
	static constexpr float UnstuckBurstSeconds = 0.9f;
	static constexpr float UnstuckCooldownSeconds = 1.5f;
	/** True when actual XY displacement is a small fraction of intended. */
	static bool IsStuckSample(float IntendedDist, float ActualDist);
	/** Tangent sidestep away from obstacle: normal + alternating side. */
	static FVector ComputeUnstuckDirection(const FVector& ObstacleNormal, float SideSign);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void RetargetFromRoller(UNightmareEnemyRoller* Roller);

	// --- Debuff-eating stacks (2026-12-27 prototype, user-approved) ---
	// Walk enemies detour to eat harmful pickups the players left behind.
	// Cap 5: attack +10/stack, speed x1.04/stack (5 = x1.217, fastest
	// 520 -> ~633, just over player 600 by design 2026-12-28 so a
	// full-stack enemy really catches and hurts the player),
	// scale x1.08/stack (5 = 1.47x).
	// Health does not stack. Stacked hits slow the player (chain).
	static constexpr int32 MaxDebuffStacks = 5;
	// Hover cap is lower (2026-12-28): flight already reaches players
	// ground enemies cannot, so it stacks less.
	static constexpr int32 MaxHoverDebuffStacks = 4;
	static int32 MaxDebuffStacksFor(ENightmareEnemyLocomotionType Type)
	{
		return Type == ENightmareEnemyLocomotionType::Hover
			? MaxHoverDebuffStacks : MaxDebuffStacks;
	}
	int32 GetMaxDebuffStacks() const { return MaxDebuffStacksFor(LocomotionType); }
	static constexpr float DebuffAttackPerStack = 10.0f;
	static constexpr float DebuffSpeedMultPerStack = 1.04f;
	static constexpr float DebuffScalePerStack = 1.08f;
	static constexpr float DebuffHitSlowMultiplier = 0.7f;
	static constexpr float DebuffHitSlowSeconds = 2.0f;
	/** Harmful per item presentation classification (incl. dead band). */
	static bool IsDebuffItem(const FNightmareItemDef& Def);
	static float DebuffSpeedMultiplier(int32 Stacks);
	static float DebuffScaleMultiplier(int32 Stacks);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	int32 GetDebuffStacks() const { return DebuffStacks; }
	/** Host/capture/acceptance setter; clamps 0..5, refreshes scale+glow. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void SetDebuffStacks(int32 Stacks);
	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	float GetEffectiveAttackPower() const;
	UFUNCTION(BlueprintPure, Category = "Nightmare|Enemy")
	float GetEffectiveMoveSpeedPublic() const { return GetEffectiveMoveSpeed(); }
	/** Acceptance/capture: force the next seek decision to succeed. */
	void ForceDebuffSeekDecision() { bForceDebuffSeek = true; DebuffDecisionTimer = 0.0f; }
	/** Observer-possessed growth (PIE 2026-12-29): the possessed body
	 *  is gameplay-frozen so UpdateDebuffSeeking never eats; this lets
	 *  the driver eat a red pickup at its feet for one stack. */
	bool TryEatDebuffPickupAtFeet();

	// --- Aggro priority + separation (2026-12-28 PIE: cluster under
	// water tower, attention stolen by corners/wander) ---
	// Player inside aggro range with line of sight (or point-blank)
	// overrides debuff detours and wander: chase the player.
	static constexpr float AggroRange = 1600.0f;
	static constexpr float AggroPointBlankRange = 800.0f;
	/** Separation steering from neighbour positions (XY, pure). */
	static FVector ComputeSeparationDirection(
		const FVector& SelfLocation, const TArray<FVector>& NeighbourLocations,
		float Radius);
	static constexpr float SeparationRadius = 240.0f;
	static constexpr float SeparationWeight = 1.4f;
	bool IsAggroLocked() const { return bAggroLocked; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> BodyCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GrayboxMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> CharacterMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> TouchSphere;

	// Hover only: horizontal hit capsule along the prone swimming
	// body. The root capsule stays vertical (movement/ground snap),
	// so crosshair shots at the trailing legs / leading head --
	// visual body outside the vertical capsule -- used to sail
	// through the model (PIE 2026-12-31). Query-only, blocks
	// Visibility only: aim trace + projectile sweep see it, physics
	// and touch never do.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> HoverHitCapsule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNightmareEnemyHealthComponent> EnemyHealth;

	// Hover only: pale cyan-green bioluminescent glow. In the moonlit fog
	// the prone silhouette foreshortens head-on, so the glow (scattered by
	// volumetric fog) is the at-a-glance Hover cue; Walk never lights up.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> HoverGlow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Enemy")
	bool bDespawned;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_GameplayFrozen, Category = "Nightmare|Enemy")
	bool bGameplayFrozen;
	bool bPossessedDrive = false;
	float PossessedDriveSpeed = 0.0f;

	// Replicated: rolled speed/attack drive the client visual scale;
	// clients previously kept constructor defaults for every enemy.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Stats, Category = "Nightmare|Enemy")
	FNightmareEnemyStats Stats;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Enemy")
	ENightmareEnemyMoveMode MoveMode;

	// Replicated: without this, clients kept the constructor default
	// (Hover) for every enemy, so Walk/Hover visuals never differed for
	// joining players. OnRep re-runs the visual refresh.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_LocomotionType, Category = "Nightmare|Enemy")
	ENightmareEnemyLocomotionType LocomotionType;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Enemy")
	FVector ChaseTargetLocation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Enemy")
	FVector WanderDirection;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Enemy")
	float TimeUntilRetarget;
	float HitReactionTime = 0.0f;

	// Skeletal visual (Polyy zombie). Clips loaded per locomotion type.
	bool bSkeletalVisual = false;
	bool bSkeletalForHover = false;
	float AnimPreviewDistance = -1.0f;
	float AttackAnimTime = 0.0f;
	float AttackCooldown = 0.0f;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimShamble;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimDrag;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimReach;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimAttack;
	UPROPERTY() TObjectPtr<UAnimSequence> CurrentAnim;
	// Visual mesh origin/rotation per locomotion type (prone Hover is
	// recentered on the capsule); hit recoil and the Hover swim bob/sway
	// offset from here.
	FVector MeshBaseLocation = FVector(0.0f, 0.0f, -72.0f);
	FRotator MeshBaseRotation = FRotator(0.0f, -90.0f, 0.0f);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Enemy")
	bool bHasChaseTarget;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Enemy", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float WanderSpeedScale;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Enemy", meta = (ClampMin = "0.0"))
	float HoverHeight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Enemy", meta = (ClampMin = "0.0"))
	float GroundClearance;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Enemy", meta = (ClampMin = "0.0"))
	float KnockbackHorizontalSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Enemy", meta = (ClampMin = "0.0"))
	float KnockbackUpSpeed;

	UPROPERTY()
	TObjectPtr<UNightmareEnemyRoller> BehaviorRoller;

	UPROPERTY()
	bool bUseInjectedGroundZ;

	UPROPERTY()
	float InjectedGroundZ;

	// Replicated stack count: clients re-apply scale + blood glow.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_DebuffStacks, Category = "Nightmare|Enemy")
	int32 DebuffStacks = 0;
	TWeakObjectPtr<ANightmarePickupActor> DebuffTargetPickup;
	float DebuffDecisionTimer = 1.0f;
	float DebuffSeekCooldown = 0.0f;
	bool bForceDebuffSeek = false;
	float LastDeltaSeconds = 1.0f / 60.0f;
	bool bHoverEasingZ = false;

	// Walk unstuck state (host only, not replicated; movement replicates).
	float StuckAccumSeconds = 0.0f;
	float UnstuckBurstRemaining = 0.0f;
	float UnstuckCooldownRemaining = 0.0f;
	float UnstuckSideSign = 1.0f;
	FVector UnstuckDirection = FVector::ZeroVector;
	FVector LastObstacleNormal = FVector::ZeroVector;
	void UpdateDebuffSeeking(float DeltaSeconds);
	/** True when a player overrides detour/wander this tick. */
	bool UpdateAggroPriority();
	FVector ComputeSeparationSteering() const;
	bool bAggroLocked = false;
	void ApplyDebuffStackVisual();
	UFUNCTION()
	void OnRep_DebuffStacks();

	UFUNCTION()
	void OnRep_LocomotionType();
	UFUNCTION()
	void OnRep_Stats();
	UFUNCTION()
	void OnRep_GameplayFrozen();
	void ApplyFrozenVisual(bool bPauseAnims);
	/** Hit recoil + sfx for clients (host already played both). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitReaction();

	void RefreshChaseTargetFromPlayer();
	void UpdateSkeletalAnimation(float DeltaSeconds);
	void RefreshVisualFromStats();
	void RefreshVisualFromLocomotion();
	bool TryResolveGroundZ(float& OutGroundZ) const;
	float GetEffectiveMoveSpeed() const;

	UFUNCTION()
	void OnTouchBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);
};
