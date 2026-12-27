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

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Enemy")
	void RetargetFromRoller(UNightmareEnemyRoller* Roller);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> BodyCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GrayboxMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> CharacterMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> TouchSphere;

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
