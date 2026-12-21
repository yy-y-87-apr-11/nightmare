// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "NightmareCameraViewTypes.h"
#include "NightmareHudTypes.h"
#include "NightmareProjectileTypes.h"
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
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void TryCollectNearbyPickups();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void TryUseSelectedInventorySlot();

	/** HUD toast for pickup/use feedback (local player only). */
	void ShowHudToast(const FString& Text, const FLinearColor& Color);
	/** TouchInstant item applied to this pawn: toast name + effect. */
	void NotifyTouchItemApplied(const FNightmareItemDef& Def);
	UNightmareInventoryComponent* GetInventory() const { return Inventory; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void SelectInventorySlot(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void ResetForNewRound();

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	int32 GetSelectedInventorySlot() const { return SelectedInventorySlot; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	UNightmareMatchComponent* GetNightmareMatch() const { return Match; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	UNightmarePlayerEffectComponent* GetPlayerEffects() const { return PlayerEffects; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	bool IsLookYInverted() const { return bInvertLookY; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	static float ComputeLookPitchInput(float MouseY, bool bInvertY);

	/** Skeletal locomotion clip selection (pure, unit-tested). */
	enum class ELocomotionAnim : uint8 { Idle, Walk, Run, Airborne, Roll };
	/** Future roll/dodge: state reserved, not yet bound to input. When
	 * implemented, TryStartRoll(Direction) sets RollUntilTime and the
	 * displacement is applied via CharacterMovement velocity, so the
	 * locomotion state machine below needs no restructuring. */
	bool TryStartRoll(const FVector& Direction);
	bool IsRolling() const;
	float GetRollCooldownRemaining() const;
	int32 GetRollsPerformed() const { return RollsPerformed; }
	UNightmareWeaponComponent* GetWeapon() const { return Weapon; }
	void NotifyProjectileHitEnemy();
	static ELocomotionAnim SelectLocomotionAnim(float Speed2D, bool bAirborne);

	/** True when the MakeHuman survivor skeletal visual is active (not the static fallback). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	bool IsSkeletalVisualActive() const { return bSkeletalVisual; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Dev")
	FString GetCurrentAnimName() const;

	/** Capture/preview only: drive locomotion anim as if moving at this speed (-1 = off). */
	void SetAnimPreviewSpeed(float Speed) { AnimPreviewSpeed = Speed; }

	/** P13: spawns configured projectile along view direction. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Dev")
	void TryFireProjectile();
	UFUNCTION(Server, Reliable) void ServerFireProjectile(FVector_NetQuantizeNormal Direction, FVector_NetQuantize SpawnLocation);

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

	void EnsureInputAssets();
	void AddMappingContext();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartJump();
	void StopJump();
	void SelectSlot0();
	void SelectSlot1();
	void SelectSlot2();
	void StartRoll();
	void DrawDevStatusHud();
	void EnsureStatusHudWidget();
	void RefreshStatusHud();
	void ClampSelectedInventorySlot();
	void UpdateSkeletalAnimation();
	void SyncProjectileDefaultsFromBaselines();
	bool IsGameplaySimulationActive() const;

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
	TObjectPtr<UInputAction> UseSelectedSlotAction;

	UPROPERTY()
	TObjectPtr<UInputAction> SelectSlot0Action;

	UPROPERTY()
	TObjectPtr<UInputAction> SelectSlot1Action;

	UPROPERTY()
	TObjectPtr<UInputAction> SelectSlot2Action;

	UPROPERTY()
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY()
	TObjectPtr<UInputAction> ToggleViewAction;

	UPROPERTY()
	TObjectPtr<UInputAction> RollAction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Weapon")
	TObjectPtr<UNightmareWeaponComponent> Weapon;
	float FireCooldownRemaining = 0.0f;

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
	UPROPERTY() TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimAim;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimAimWalk;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimRun;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimAirborne;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimRoll; // RollTuck tucked-ball clip
	float RollUntilTime = -1.0f;
	float RollStartTime = -1.0f;
	float RollCooldownUntilTime = -1.0f;
	int32 RollsPerformed = 0;
	FVector RollDirection = FVector::ZeroVector;
	FVector LastMoveInputDirection = FVector::ZeroVector;
	void UpdateRollVisual();
	UPROPERTY() TObjectPtr<UAnimSequence> CurrentAnim;
};
