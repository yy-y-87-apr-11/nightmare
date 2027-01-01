// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "NightmareItemTypes.h"
#include "NightmareCompanionActor.generated.h"

class USkeletalMeshComponent;
class UTextRenderComponent;
class UAnimSequence;
class ANightmareEnemyActor;
class ANightmarePickupActor;
class UNightmareStaminaComponent;
class UNightmarePlayerEffectComponent;
class UNightmareInventoryComponent;
class UNightmareWeaponComponent;

/**
 * Companion movement behaviour, decided every tick in strict priority
 * (2026-12-21, issues 5-6): survival first — an enemy at contact range
 * forces Flee over everything; otherwise seek/collect/use items first,
 * flee a merely-close enemy second, and attack only when nothing else
 * needs doing. ReturnToLeader sits above Attack so the companion stays
 * with (and visible to) the team instead of duelling alone off-screen.
 */
enum class ENightmareCompanionBehavior : uint8
{
	SeekPickup,
	Flee,
	ReturnToLeader,
	Attack,
	Wander,
};

/**
 * L4D2-style AI survivor companion (2026-12-20).
 *
 * One companion occupies one survivor slot (1..3; slot 0 is the local
 * player). Multiplayer reservation: when a human player joins and takes
 * a slot, the GameMode despawns that slot's companion and the human
 * pawn takes its place — companion AI never runs for a human slot
 * (bHumanControlled). Follow/formation/shooting logic is server-side
 * friendly (plain Tick + AddMovementInput) so it can move under
 * authority when Stage 1 replication lands.
 *
 * Visual: same realistic MakeHuman survivor skeletal assets as the
 * player (CC0), tinted per slot so teammates read apart. Collision is
 * the standard character capsule; visual meshes are NoCollision.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareCompanionActor : public ACharacter
{
	GENERATED_BODY()

public:
	ANightmareCompanionActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Survivor slot 1..3 (0 = local player). Set before BeginPlay ideally. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	void SetSlotIndex(int32 InSlot);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	int32 GetSlotIndex() const { return SlotIndex; }

	/** Multiplayer: a human took this slot; AI stops (GameMode despawns). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	void SetHumanControlled(bool bHuman) { bHumanControlled = bHuman; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	bool IsHumanControlled() const { return bHumanControlled; }

	/** Modal freeze (fail/won popup): stop moving and shooting. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	void SetGameplayFrozen(bool bFrozen);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	bool IsGameplayFrozen() const { return bGameplayFrozen; }

	/** Leader to follow; nullptr = first player pawn. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	void SetLeader(APawn* InLeader) { Leader = InLeader; }

	/**
	 * Formation offset for a slot, in leader space (X forward, Y right).
	 * Pure + unit-tested: slots fan out behind/beside the leader so the
	 * team keeps spacing instead of stacking on one point.
	 */
	static FVector FormationOffsetForSlot(int32 Slot);

	/**
	 * Follow speed for a distance to the formation point (pure):
	 * 0 inside the dead zone, walk when close, run to catch up.
	 */
	static float FollowSpeedForDistance(float Distance);

	/** Play-area bounds (pure, unit-tested): a boosted jump can clear
	 * the 700cm invisible boundary wall, and straight-line steering
	 * has no navmesh to route back in, so leaving the rectangle (or
	 * falling below the ground) triggers recovery teleport instead
	 * of leaving the companion stuck outside for the round. */
	static bool IsOutsidePlayBounds(const FVector& Location);
	static FVector ClampToPlayBounds(const FVector& Location, float Margin = 120.0f);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	int32 GetBoundsRecoveries() const { return BoundsRecoveries; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	FString GetCurrentAnimName() const;

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	int32 GetShotsFired() const { return ShotsFired; }
	// Public so acceptance verifies NPC targeting/fire vs possessed enemy.
	ANightmareEnemyActor* FindNearestEnemy(float MaxRange) const;
	void TryShootAt(ANightmareEnemyActor* Enemy);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	UNightmareStaminaComponent* GetStamina() const { return Stamina; }
	/** Observer possession (PIE 2026-12-29): drive speed feeds the
	 * locomotion clip (offset drive leaves CMC velocity at zero,
	 * so the body read as frozen), and pickup/use runs from the
	 * possession tick since the AI tick early-outs while frozen. */
	void SetPossessedDriveSpeed(float SpeedCmPerSec) { PossessedDriveSpeed = SpeedCmPerSec; }
	float GetPossessedDriveSpeed() const { return PossessedDriveSpeed; }
	void TickPossessedPickup(float DeltaSeconds);
	/** Overhead English label + local HUD toast (spectator HUD when
	 *  the local player is dead). Public for capture proof. */
	void AnnounceItemAction(const TCHAR* VerbEn, const TCHAR* VerbZh,
		const FNightmareItemDef& Def);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	UNightmareInventoryComponent* GetInventory() const { return Inventory; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	int32 GetItemsCollected() const { return ItemsCollected; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	int32 GetItemsUsed() const { return ItemsUsed; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	int32 GetJumpsPerformed() const { return JumpsPerformed; }

	/** Last overhead action label (collect/use/jump), for acceptance. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	FString GetLastActionLabelText() const { return LastActionLabelText; }

	/**
	 * Deterministic jump: LaunchCharacter instead of ACharacter::Jump()
	 * (which only sets bPressedJump and depends on CMC jump-input
	 * polling order vs the same-tick JumpZVelocity reset). Returns
	 * false when airborne or on jump cooldown. Used by obstacle /
	 * stuck / jump-item logic and by the acceptance harness.
	 */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	bool RequestJump(float ZVelocity);

	/**
	 * Item-use decision (pure, unit-tested). Returns the effect type to
	 * use now, or INDEX_NONE. Only beneficial rolls are passed in as
	 * available (see IsBeneficialItemDef), so the companion never drinks
	 * a debuff. Stamina is life and drains constantly, and a rolled heal
	 * is at most +30 of 200, so hoarding is pointless: heal as soon as
	 * the missing stamina can absorb it (< 90%). Speed fires while an
	 * enemy is inside flee range or to reach a far seek target; jump
	 * fires for a contact-range escape / high ground / stuck detour.
	 * SeekPickupDist is TNumericLimits<float>::Max() when not seeking.
	 */
	static int32 DecideItemUseEffect(
		float StaminaFraction,
		float NearestEnemyDist,
		bool bNeedHighGround,
		bool bGrounded,
		bool bHasStaminaItem,
		bool bHasSpeedItem,
		bool bHasJumpItem,
		bool bSpeedActive,
		bool bJumpActive,
		float SeekPickupDist = TNumericLimits<float>::Max(),
		bool bTraversalJumpDue = false);

	/**
	 * Beneficial-roll check (pure, unit-tested). Rolled items are as
	 * often debuffs as buffs (stamina -25..+30, speed x0.4..1.8, jump
	 * x0.05..2.5); the companion must never seek, collect or keep one —
	 * three debuffs in the 3-slot inventory used to block seeking for
	 * the rest of the run because debuffs are never used.
	 */
	static bool IsBeneficialItemDef(const FNightmareItemDef& Def);

	/**
	 * Movement behaviour (pure, unit-tested). Distances are 2D cm;
	 * SeekPickupDist is Max() when no worthwhile pickup exists.
	 * Priority: contact-range enemy -> Flee (survival overrides even
	 * item seeking); else SeekPickup; else Flee a close enemy; else
	 * ReturnToLeader when far from the team; else Attack in shoot
	 * range; else Wander near the leader.
	 */
	static ENightmareCompanionBehavior DecideBehavior(
		float StaminaFraction,
		float NearestEnemyDist,
		float SeekPickupDist,
		float LeaderDist,
		float ShootRange = 1600.0f);

	static const TCHAR* BehaviorName(ENightmareCompanionBehavior Behavior);
	/** Stuck escalation (pure): repeated stuck, or stuck high above
	 * ground (roof / building interior), teleports back to the team. */
	static bool ShouldStuckRecover(int32 ConsecutiveStuck, float HeightAboveGround);
	/** Net-displacement watchdog (pure): intended to travel for most
	 * of the window yet ended near the anchor. Deliberately takes no
	 * leader-distance or behaviour input: the old gates (leader far,
	 * not Attack) meant a companion wedged in the House while the
	 * player was also indoors, shooting, or dead/spectating
	 * (LeaderDist reads 0 with no living leader) never recovered. */
	static bool ShouldWatchdogRecover(float NetDisplacement,
		float IntendedTravelSeconds, float WindowSeconds);
	/** Seek/collect height gate (pure): straight-line steering has
	 * no stairs route, so a pickup a floor above (House 2F Z~650 vs
	 * ground capsule Z~190, 2D dist 73 in the 2027-01-01 package
	 * log) wedges the companion indoors forever. Same-floor only. */
	static bool IsPickupHeightReachable(float CompanionZ, float PickupZ);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	FString GetCurrentBehaviorName() const { return BehaviorName(CurrentBehavior); }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_SlotIndex, Category = "Nightmare|Companion")
	int32 SlotIndex = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Nightmare|Companion")
	bool bHumanControlled = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Nightmare|Companion")
	bool bGameplayFrozen = false;

	UPROPERTY()
	TObjectPtr<APawn> Leader;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Companion", meta = (ClampMin = "0.0"))
	float ShootRange = 1600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Companion", meta = (ClampMin = "0.05"))
	float ShootCooldownSeconds = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Companion", meta = (ClampMin = "0.0"))
	float ProjectileDamage = 50.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNightmareStaminaComponent> Stamina;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNightmarePlayerEffectComponent> PlayerEffects;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNightmareInventoryComponent> Inventory;

private:
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> ClothingMesh;
	UPROPERTY() TObjectPtr<UTextRenderComponent> ActionLabel;
	float ActionLabelTimeRemaining = 0.0f;
	FString LastActionLabelText;
	float JumpCooldown = 0.0f;
	float PossessedDriveSpeed = 0.0f;
	float BoundsRecoveryCooldown = 0.0f;
	int32 BoundsRecoveries = 0;
	// Moving-time accumulator for periodic traversal jumps (seek/flee):
	// without it a held jump item was only spent at enemy contact range,
	// which flee speed makes rare, so PIE never saw a jump.
	float TraversalJumpTime = 0.0f;
	int32 JumpsPerformed = 0;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> ShoesMesh;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimAim;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimAimWalk;
	UPROPERTY() TObjectPtr<UNightmareWeaponComponent> Weapon;
	UPROPERTY() TObjectPtr<UAnimSequence> CurrentAnim;
	bool bSkeletalVisual = false;
	float ShootCooldown = 0.0f;
	int32 ShotsFired = 0;
	int32 ItemsCollected = 0;
	int32 ItemsUsed = 0;
	float ItemUseCooldown = 0.0f;
	// Survival AI state: wander target repicked periodically / on arrival.
	FVector WanderTarget = FVector::ZeroVector;
	float WanderRetargetTime = 0.0f;
	bool bHasWanderTarget = false;
	ENightmareCompanionBehavior CurrentBehavior = ENightmareCompanionBehavior::Wander;
	bool bLoggedInactive = false;
	float BehaviorLogTime = 0.0f;
	// Stuck detection: straight-line steering has no navmesh, so a wall
	// between companion and target used to pin it in place indefinitely
	// (seek target never timed out). Detect no-progress, sidestep on a
	// detour, and blacklist a pickup that stays unreachable.
	FVector StuckCheckLocation = FVector::ZeroVector;
	float StuckCheckTime = 0.0f;
	FVector DetourTarget = FVector::ZeroVector;
	float DetourTimeRemaining = 0.0f;
	float DetourSide = 1.0f;
	TWeakObjectPtr<ANightmarePickupActor> SeekPickup;
	int32 SeekStuckCount = 0;
	int32 ConsecutiveStuckCount = 0;
	float LastStuckTime = -100.0f;
	// Net-displacement watchdog: indoor wedging can oscillate
	// (moved>=30 each window) yet go nowhere for a whole round.
	FVector WatchdogAnchor = FVector::ZeroVector;
	float WatchdogTime = 0.0f;
	float WatchdogIntendedTime = 0.0f;
	TWeakObjectPtr<ANightmarePickupActor> BlacklistedPickup;
	float BlacklistUntilTime = 0.0f;

	APawn* ResolveLeader();
	void UpdateSkeletalAnimation();
	void DiscardDebuffItems();
	void TryCollectNearbyPickups();
	void TryUseItemByCondition(float NearestEnemyDist, bool bNeedHighGround, float SeekPickupDist, bool bTraversalJumpDue = false);
	ANightmarePickupActor* FindSeekPickup(const ANightmareEnemyActor* Enemy, const APawn* LeaderPawn) const;
	void ApplySlotTint();
	UFUNCTION() void OnRep_SlotIndex();
	void AnnounceItemActionLocal(const TCHAR* VerbEn, const TCHAR* VerbZh, const FNightmareItemDef& Def);
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAnnounceItemAction(const FString& VerbEn, const FString& VerbZh, FNightmareItemDef Def);
	void UpdateActionLabel(float DeltaSeconds);
	/** Low obstacle ahead with head clearance -> plain jump over it. */
	bool TryObstacleJump(const FVector& MoveDirection, float DistToTarget);
	/** Outside the play rectangle / below ground -> teleport back to
	 * the leader formation point (ground-snapped, velocity cleared).
	 * Returns true when recovery fired; caller skips the rest of Tick. */
	bool TryBoundsRecovery();
	/** Teleport to ground near leader / another companion / spawn. */
	void RecoverToTeam(const TCHAR* Reason);
};
