// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "NightmareCameraViewTypes.h"
#include "NightmareHudTypes.h"
#include "NightmareProjectileTypes.h"
#include "NightmareWeaponTypes.h"
#include "NightmareDevCharacter.generated.h"

class UNightmareStaminaComponent;
class UNightmareInventoryComponent;
class UNightmareMatchComponent;
class UNightmarePlayerEffectComponent;
class UNightmareHudWidget;
class UInputComponent;
class UCameraComponent;
class USpringArmComponent;
class UInputMappingContext;
class UInputAction;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UAnimSequence;
class ANightmareProjectileActor;
class UNightmareWeaponComponent;
class UNightmareAmmoComponent;

/**
 * Dev Character: components + Enhanced Input + P10 select/use + P11 jump + P13 fire projectile + C1 camera view.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareDevCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ANightmareDevCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void UnPossessed() override;
	bool IsInputMappingActive() const;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Observer possession body (user 2026-12-29): possessing an NPC
	 * companion swaps in a full player body -- complete HUD, jump,
	 * collect/use, fire, roll, exactly as at round start. Stamina
	 * and inventory carry over from the NPC, never reset. The red
	 * vein screen edge marks that this is not your own body. */
	void SetPossessedBody(bool bIn) { bPossessedBody = bIn; }
	bool IsPossessedBody() const { return bPossessedBody; }
	bool IsPossessionVeinsVisible() const;

	/**
	 * Player death fall (2026-12-31): the player's OWN body collapses
	 * (MC Sample InjuredBelly DropToFloor retargeted onto the
	 * survivor; GASP and MC both ship no death clip, this is the
	 * closest existing fall-to-floor clip) while the camera locks
	 * (no look/move input) and pulls back, then GameMode swaps the
	 * controller to the observer spectator and this body stays as a
	 * corpse. A possessed companion body NEVER takes this path:
	 * BeginDeathFall refuses bPossessedBody, and its death returns
	 * straight to observer via GameMode TickPossessedBodies.
	 * Possessed enemies are EnemyActors driven by the spectator
	 * pawn and never touch this code.
	 */
	static constexpr float DeathClipDuration = 2.2f;
	static constexpr float DeathFallDuration = 2.8f;
	static constexpr float DeathCameraEndArmLength = 760.0f;
	static constexpr float DeathCameraEndPitch = -32.0f;
	/** Camera pull-back arm length at Alpha 0..1 (smoothstep),
	 *  from the arm length at death to the wide end framing.
	 *  Pure, unit-tested. */
	static float ComputeDeathArmLength(float Alpha, float StartArmLength);
	/** Locked camera pitch at Alpha 0..1, easing to a look-down
	 *  framing of the fallen body. Pure, unit-tested. */
	static float ComputeDeathCameraPitch(float Alpha, float StartPitch);
	/** Authority entry (GameMode EliminatePlayer). Returns false
	 *  for a possessed companion body / already dying / corpse. */
	bool BeginDeathFall();
	/** GameMode: fall finished, controller leaves for observer;
	 *  body remains in the world as a non-interactive corpse. */
	void FinishDeathFallToCorpse();
	bool IsDying() const { return bDying && !bDeathCorpse; }
	bool IsDeathCorpse() const { return bDeathCorpse; }
	bool IsDeathFallActive() const { return bDying || bDeathCorpse; }
	float GetDeathElapsed() const { return DeathElapsed; }
	FString GetDeathClipName() const;
	UFUNCTION()
	void OnRep_Dying();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void TryCollectNearbyPickups();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void TryUseInventorySlot(int32 SlotIndex);
	void TryUseSelectedInventorySlot();
	// Public so acceptance drives the real input handlers.
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	/** HUD toast for pickup/use feedback (local player only). */
	void ShowHudToast(const FString& Text, const FLinearColor& Color);
	/** Large phase-entry announcement on this pawn's HUD (local only). */
	void ShowHudAnnouncement(const FString& Title, const FString& Subtitle, const FLinearColor& Color);
	/** TouchInstant item applied to this pawn: toast name + effect. */
	void NotifyTouchItemApplied(const FNightmareItemDef& Def);
	UNightmareInventoryComponent* GetInventory() const { return Inventory; }
	/** Collect/use feedback delivered to this pawn's HUD (net evidence). */
	int32 GetHudFeedbackCount() const { return HudFeedbackCount; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void SelectInventorySlot(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void ResetForNewRound();

	/** Player bounds recovery (2026-12-26): a super-jump can clear
	 * the 700cm boundary wall and strand the player outside the
	 * fence with no way back. Same bounds as companion recovery:
	 * X+/-2700, Y[-1900,2500], or below GroundZ-300. Pure. */
	static bool IsOutsidePlayBounds(const FVector& Location);
	/** Recovery destination: last safe grounded in-bounds spot,
	 * else spawn. Pure, unit-tested. */
	static FVector ChooseBoundsRecoveryDestination(
		const FVector& LastSafeGround, bool bHasLastSafeGround,
		const FVector& Spawn);
	int32 GetBoundsRecoveries() const { return BoundsRecoveries; }
	bool HasLastSafeGround() const { return bHasLastSafeGround; }
	FVector GetLastSafeGround() const { return LastSafeGround; }
	/** Capture only: hold recovery so the outside frame can be
	 * photographed before the teleport fires. */
	void SetBoundsRecoveryPausedForCapture(bool bPaused)
	{
		bBoundsRecoveryPausedForCapture = bPaused;
	}

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	int32 GetSelectedInventorySlot() const { return SelectedInventorySlot; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	UNightmareMatchComponent* GetNightmareMatch() const { return Match; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	UNightmareStaminaComponent* GetNightmareStamina() const { return Stamina; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	UNightmarePlayerEffectComponent* GetPlayerEffects() const { return PlayerEffects; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	bool IsLookYInverted() const { return bInvertLookY; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	static float ComputeLookPitchInput(float MouseY, bool bInvertY);

	/**
	 * Skeletal locomotion clip selection (pure, unit-tested).
	 * Priority: Roll > Jump (airborne + landing tail) > Walk/Run/Idle.
	 * Jump is one procedural clip (Scripts/add_jump_clip.py: crouch
	 * push-off, extension, rising tuck, apex, descent reach, landing
	 * absorption, recover to Aim) scrubbed by vertical velocity.
	 */
	enum class ELocomotionAnim : uint8 { Idle, Walk, Run, Jump, Roll };
	/** Jump clip timeline: airborne phase scrubs [0, Touchdown],
	 * landing timer plays [Touchdown, End]. Keep in sync with
	 * Scripts/add_jump_clip.py KEYS. */
	static constexpr float JumpClipTouchdownTime = 1.15f;
	static constexpr float JumpClipEndTime = 1.42f;
	/** Future roll/dodge: state reserved, not yet bound to input. When
	 * implemented, TryStartRoll(Direction) sets RollUntilTime and the
	 * displacement is applied via CharacterMovement velocity, so the
	 * locomotion state machine below needs no restructuring. */
	bool TryStartRoll(const FVector& Direction);
	bool IsRolling() const;
	/** Actor-space roll rotation for the mesh visual (pure,
	 * unit-tested). The actor keeps facing the aim yaw during a
	 * roll, so the somersault axis is derived from the world roll
	 * direction relative to that yaw: at Alpha 0.25 the body's up
	 * vector has toppled onto the roll direction (forward, strafe
	 * and back rolls all read correctly), Alpha 0.5 is upside
	 * down, Alpha 0/1 identity. Compose with the mesh base yaw. */
	static FQuat ComputeRollVisualQuat(float Alpha, float ActorYawDegrees,
		const FVector& RollDirection);
	float GetRollCooldownRemaining() const;
	int32 GetRollsPerformed() const { return RollsPerformed; }
	UNightmareWeaponComponent* GetWeapon() const { return Weapon; }
	void NotifyProjectileHitEnemy();
	static ELocomotionAnim SelectLocomotionAnim(float Speed2D, bool bAirborne);
	static ELocomotionAnim SelectLocomotionAnim(float Speed2D, bool bAirborne,
		bool bRolling, bool bLanding);
	/** Airborne jump-clip position from vertical velocity: takeoff
	 * (Vz=+JumpZ) -> 0 crouch-push, apex (Vz=0) -> mid tuck,
	 * touchdown speed (Vz=-JumpZ) -> JumpClipTouchdownTime; faster
	 * falls clamp at the reach pose. Pure, unit-tested. */
	static float ComputeJumpClipTime(float VerticalVelocity, float JumpZVelocity);
	/** Landing-tail clip position from time since touchdown. */
	static float ComputeLandClipTime(float LandElapsed, float LandDuration);
	/** Landing-tail duration scaled by impact speed (soft hop vs
	 * full-height fall), seconds. */
	static float ComputeLandDuration(float ImpactSpeed);
	/** True while the landing-absorption tail is playing. */
	bool IsLanding() const;
	/** Current jump-clip position while Jump is selected, else -1. */
	float GetJumpClipPosition() const { return CurrentJumpClipPosition; }

	/** True when the MakeHuman survivor skeletal visual is active (not the static fallback). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	bool IsSkeletalVisualActive() const { return bSkeletalVisual; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	FString GetCurrentAnimName() const;

	/** Capture/preview only: drive locomotion anim as if moving at this speed (-1 = off). */
	void SetAnimPreviewSpeed(float Speed) { AnimPreviewSpeed = Speed; }

	/** Capture/preview only: hold the airborne jump clip scrubbed to
	 * this vertical velocity (0 = apex tuck). Unpossessed preview
	 * pawns get no movement tick in the menu phase, so a real Jump()
	 * never leaves the ground; real jump physics/clip phase are
	 * proven by the acceptance harness on the possessed pawn. */
	void SetAnimPreviewJumpVelocity(float Vz) { AnimPreviewJumpVelocity = Vz; }

	/**
	 * GASP 8-way locomotion (2026-12-24, batch 3). Retargeted
	 * Game Animation Sample clips with the Aim upper body baked in
	 * live only in the agent clone (gitignored Epic sample content);
	 * every clip pointer is nullable and selection falls back to the
	 * legacy Aim/AimWalk/Jump clips when absent, so a fresh clone
	 * without those assets behaves exactly as before. Clips are
	 * in-place (root motion disabled, force root lock); CMC owns
	 * displacement, play rate scales by measured clip speed.
	 * Direction is the velocity sector relative to actor (aim) yaw:
	 * the body always faces the mouse, so strafing/backpedalling
	 * now plays matching legwork instead of forward AimWalk.
	 */
	enum class EGaspDirection : uint8 { F, FL, FR, LL, RR, BL, BR, B };
	/** Sector for actor-space velocity (Forward, Right cm/s), with
	 * hysteresis around Previous so boundary strafing does not
	 * restart clips every tick. Pure, unit-tested. */
	static EGaspDirection SelectGaspDirection(float LocalForward,
		float LocalRight, EGaspDirection Previous);
	/** Measured root-travel speed (cm/s at play rate 1) per clip,
	 * from pose sampling the retargeted clips. Pure, unit-tested. */
	static float GaspClipSpeed(bool bRun, EGaspDirection Direction);
	/** Play rate matching ground speed to clip speed, clamped. */
	static float ComputeGaspPlayRate(float Speed2D, bool bRun,
		EGaspDirection Direction);
	/** Landing-tail scrub window inside the GASP land clip
	 * (touchdown ~0.5s, absorption, recovered ~1.25s). */
	static constexpr float GaspLandScrubStart = 0.45f;
	static constexpr float GaspLandScrubEnd = 1.25f;
	/** True when at least the GASP walk/run set loaded. */
	bool IsGaspLocomotionAvailable() const { return bGaspAvailable; }
	/** Capture/preview only: actor-space velocity override
	 * (X = forward, Y = right cm/s); ZeroVector = off. */
	void SetAnimPreviewVelocity(const FVector& LocalVelocity)
	{
		AnimPreviewVelocity = LocalVelocity;
	}
	/** Capture/preview only: hold the GASP crouch-idle clip. There
	 * is no gameplay crouch input yet; this only proves the clip. */
	void SetAnimPreviewCrouch(bool bCrouch) { bAnimPreviewCrouch = bCrouch; }
	/** Capture/preview only: hold the landing scrub at this alpha
	 * (0..1); negative = off. */
	void SetAnimPreviewLandAlpha(float Alpha) { AnimPreviewLandAlpha = Alpha; }

	/** P13: spawns configured projectile along view direction.
	 * Consumes one magazine round; empty/reloading cannot fire. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void TryFireProjectile();
	/** Trigger release: stops auto fire (burst finishes its 3). */
	void StopFireProjectile();
	ENightmareWeaponMode GetWeaponMode() const { return WeaponMode; }
	/** Authority: swap fire mode (chest weapon pickup); the old
	 *  mode drops as a pickup at the player's feet. */
	bool SwapWeaponModeAuthority(ENightmareWeaponMode NewMode, bool bDropOld = true);
	/** Capture/acceptance: set mode without dropping. */
	void SetWeaponModeForTest(ENightmareWeaponMode NewMode)
	{
		SwapWeaponModeAuthority(NewMode, false);
	}
	int32 GetShotsFired() const { return ShotsFired; }
	/** Right mouse button: reload magazine (reserve unlimited). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void TryReload();
	/** G: eject a grenade along the crosshair (timed fuse, no throw
	 *  animation). Per-player stock of 2, refilled each round. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void TryThrowGrenade();
	UNightmareAmmoComponent* GetAmmo() const { return Ammo; }
	UFUNCTION(Server, Reliable) void ServerThrowGrenade(FVector_NetQuantizeNormal Direction, FVector_NetQuantize SpawnLocation);
	UFUNCTION(Server, Reliable) void ServerFireProjectile(FVector_NetQuantizeNormal Direction, FVector_NetQuantize SpawnLocation, int32 SpreadSeed);
	// Host-authority gameplay requests (2026-12-27 net batch): clients
	// ask, the listen-server host validates and mutates replicated
	// state (inventory slots, pickup collected, ammo, effects).
	UFUNCTION(Server, Reliable) void ServerTryCollectNearbyPickups();
	UFUNCTION(Server, Reliable) void ServerTryUseInventorySlot(int32 SlotIndex);
	UFUNCTION(Server, Reliable) void ServerTryReload();
	UFUNCTION(Server, Reliable) void ServerStartRoll(FVector_NetQuantizeNormal Direction);
	/** Toast + sfx feedback to the owning client (SfxKind 0 none, 1 pickup, 2 use). */
	UFUNCTION(Client, Reliable) void ClientShowHudFeedback(const FString& Text, FLinearColor Color, int32 SfxKind);
	UFUNCTION(Client, Reliable) void ClientNotifyTouchItemApplied(FNightmareItemDef Def);
	UFUNCTION(Client, Reliable) void ClientApplyKnockback(FVector_NetQuantize SourceLocation, float HorizontalSpeed, float UpSpeed);
	UFUNCTION(Client, Reliable) void ClientNotifyHurt();
	/** Roll visual for simulated proxies (owner already rolls locally). */
	UFUNCTION(NetMulticast, Unreliable) void MulticastStartRollVisual(FVector_NetQuantizeNormal Direction);
	/** Knockback entry point: remote-owned pawns get a Client RPC so
	 *  their local CharacterMovement applies the launch (a server-side
	 *  LaunchCharacter on an autonomous proxy is predicted away). */
	void ApplyKnockbackFrom(const FVector& SourceLocation, float HorizontalSpeed, float UpSpeed);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	float GetProjectileSpeed() const { return ProjectileSpeed; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	float GetProjectileDamage() const { return ProjectileDamage; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Camera")
	void ApplyCameraView();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Camera")
	void ToggleCameraView();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Camera")
	void SetCameraViewMode(ENightmareCameraViewMode NewMode);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Camera")
	void SetCameraShoulder(ENightmareCameraShoulder NewShoulder);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Camera")
	ENightmareCameraViewMode GetCameraViewMode() const { return CameraViewMode; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Camera")
	ENightmareCameraShoulder GetCameraShoulder() const { return CameraShoulder; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Camera")
	USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Camera")
	bool IsViewHidingOwnerMesh() const;

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	bool IsTestModeHud() const { return bTestModeHud; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|HUD")
	void SetTestModeHud(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Nightmare|HUD")
	FNightmareHudBuildInput BuildHudInput() const;

protected:
	virtual void BeginPlay() override;
	UFUNCTION()
	void OnCapsuleHitProp(UPrimitiveComponent* HitComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, FVector NormalImpulse,
		const FHitResult& Hit);
	TMap<TWeakObjectPtr<AActor>, double> PropShoveCooldown;

	void EnsureInputAssets();
	void AddMappingContext();
	void RemoveMappingContext(APlayerController* PC);
	void StruggleStarted();
	UFUNCTION(Server, Reliable) void ServerStruggle();
	void StartJump();
	void StopJump();
	void UseSlot0();
	void UseSlot1();
	void UseSlot2();
	void StartRoll();
	void DrawDevStatusHud();
	void EnsureStatusHudWidget();
	void RefreshStatusHud();
	void ClampSelectedInventorySlot();
	void UpdateSkeletalAnimation();
	void SyncProjectileDefaultsFromBaselines();
	bool IsGameplaySimulationActive() const;
	void CollectNearbyPickupsAuthority();
	void UseInventorySlotAuthority(int32 SlotIndex);
	void ReloadAuthority();
	void DeliverHudFeedback(const FString& Text, const FLinearColor& Color, int32 SfxKind);
	void UpdateBoundsRecovery(float DeltaSeconds);
	bool TryBoundsRecovery();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNightmareStaminaComponent> Stamina;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNightmareInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNightmareMatchComponent> Match;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNightmarePlayerEffectComponent> PlayerEffects;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Graybox")
	TObjectPtr<UStaticMeshComponent> GrayboxBody;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Graybox")
	TObjectPtr<UStaticMeshComponent> GrayboxHead;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Dev", meta = (ClampMin = "50.0"))
	float CollectRadius;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Dev")
	bool bInvertLookY;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Dev")
	int32 SelectedInventorySlot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bTestModeHud;

	UPROPERTY()
	TObjectPtr<UNightmareHudWidget> StatusHudWidget;
	UPROPERTY(Replicated) bool bPossessedBody = false;
	UPROPERTY(ReplicatedUsing = OnRep_Dying) bool bDying = false;
	UPROPERTY(Replicated) bool bDeathCorpse = false;
	float DeathElapsed = 0.0f;
	float DeathStartArmLength = 400.0f;
	float DeathStartPitch = 0.0f;
	float DeathLockedYaw = 0.0f;
	FVector DeathStartSocketOffset = FVector::ZeroVector;
	bool bDeathPresentationStarted = false;
	void StartDeathPresentation();
	void UpdateDeathFall(float DeltaSeconds);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile")
	TSubclassOf<ANightmareProjectileActor> ProjectileClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile", meta = (ClampMin = "0.0"))
	float ProjectileSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile", meta = (ClampMin = "0.0"))
	float ProjectileDamage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile")
	ENightmareProjectileTrajectory ProjectileTrajectory;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile", meta = (ClampMin = "0.0"))
	FVector ProjectileHalfExtents;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Projectile", meta = (ClampMin = "0.0"))
	float ProjectileSpawnForwardOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	ENightmareCameraViewMode CameraViewMode;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	ENightmareCameraShoulder CameraShoulder;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera", meta = (ClampMin = "0.0"))
	float ThirdPersonArmLength;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	FVector ThirdPersonSocketOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	FVector FirstPersonEyeOffset;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY()
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY()
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY()
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY()
	TObjectPtr<UInputAction> CollectAction;

	UPROPERTY()
	TObjectPtr<UInputAction> UseSlot0Action;

	UPROPERTY()
	TObjectPtr<UInputAction> UseSlot1Action;

	UPROPERTY()
	TObjectPtr<UInputAction> UseSlot2Action;

	UPROPERTY()
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY()
	TObjectPtr<UInputAction> ToggleViewAction;

	UPROPERTY()
	TObjectPtr<UInputAction> RollAction;

	UPROPERTY()
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY()
	TObjectPtr<UInputAction> GrenadeAction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Weapon")
	TObjectPtr<UNightmareWeaponComponent> Weapon;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Weapon")
	TObjectPtr<UNightmareAmmoComponent> Ammo;
	float FireCooldownRemaining = 0.0f;
	float GrenadeCooldownRemaining = 0.0f;
	UPROPERTY(Replicated) ENightmareWeaponMode WeaponMode = ENightmareWeaponMode::Single;
	bool bTriggerHeld = false;
	int32 BurstShotsRemaining = 0;
	int32 BurstShotIndex = 0;
	float BurstTimer = 0.0f;
	int32 ShotsFired = 0;
	void FireOneShot();
	void SpawnProjectilesAuthority(const FVector& Direction,
		const FVector& SpawnLoc, int32 SpreadSeed, int32 ShotIndex);
	int32 HudFeedbackCount = 0;
	// Bounds recovery state: last grounded in-bounds location
	// (recorded every Tick while standing inside the fence with
	// margin), short cooldown so one excursion teleports once.
	FVector LastSafeGround = FVector::ZeroVector;
	bool bHasLastSafeGround = false;
	float BoundsRecoveryCooldown = 0.0f;
	int32 BoundsRecoveries = 0;
	bool bBoundsRecoveryPausedForCapture = false;

	// Skeletal visual (MakeHuman survivor). Clips loaded in the constructor
	// when present. The GLB imports as three skinned meshes sharing one
	// 53-bone skeleton: body (GetMesh, leader) + clothing/shoes followers
	// driven by leader pose, so only the body component plays animations.
	bool bSkeletalVisual = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Dev")
	TObjectPtr<USkeletalMeshComponent> SurvivorClothingMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Dev")
	TObjectPtr<USkeletalMeshComponent> SurvivorShoesMesh;
	float AnimPreviewSpeed = -1.0f;
	float AnimPreviewJumpVelocity = -99999.0f; // sentinel: off
	FVector AnimPreviewVelocity = FVector::ZeroVector; // preview only
	bool bAnimPreviewCrouch = false; // preview only
	float AnimPreviewLandAlpha = -1.0f; // preview only, <0 = off
	// GASP clips (agent-clone local, gitignored); all nullable with
	// legacy-clip fallback per selection branch. Index order matches
	// EGaspDirection: F, FL, FR, LL, RR, BL, BR, B.
	bool bGaspAvailable = false;
	EGaspDirection CurrentGaspDirection = EGaspDirection::F;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimGaspWalk[8];
	UPROPERTY() TObjectPtr<UAnimSequence> AnimGaspRun[8];
	UPROPERTY() TObjectPtr<UAnimSequence> AnimGaspIdle;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimGaspCrouchIdle;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimGaspFall;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimGaspLand;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimAim;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimAimWalk;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimRun;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimJump; // procedural Jump clip
	float LandStartTime = -1.0f;
	float LandDuration = 0.27f;
	bool bWasAirborne = false;
	float LastAirborneVelocityZ = 0.0f;
	float CurrentJumpClipPosition = -1.0f;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimRoll; // RollTuck tucked-ball clip
	// MC Sample InjuredBelly DropToFloor retargeted onto the
	// survivor (agent-clone local, gitignored Fab-derived asset;
	// Scripts/retarget_mc_death_clips.py). Nullable: without it
	// the death fall scrubs the GASP land clip as a degraded
	// fallback and logs DEATHFALL fallback=1.
	UPROPERTY() TObjectPtr<UAnimSequence> AnimDeathFall;
	float RollUntilTime = -1.0f;
	float RollStartTime = -1.0f;
	float RollCooldownUntilTime = -1.0f;
	int32 RollsPerformed = 0;
	FVector RollDirection = FVector::ZeroVector;
	FVector LastMoveInputDirection = FVector::ZeroVector;
	void UpdateRollVisual();
	UPROPERTY() TObjectPtr<UAnimSequence> CurrentAnim;
};
