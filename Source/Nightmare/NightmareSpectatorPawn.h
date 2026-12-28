// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "NightmareSpectatorPawn.generated.h"
class UCameraComponent;
class UFloatingPawnMovement;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;
/**
 * Eliminated-player observer (user design 2026-12-27): the only change
 * from being alive is gravity off. Mouse look and WASD behave exactly as
 * in life -- mouse turns the view (yaw+pitch), WASD moves yaw-relative
 * exactly as in life, at whatever height death left you. No extra ascend/descend keys. No collision, no
 * abilities (no fire/collect/use/stamina). Movement replicates via pawn
 * movement replication so the host sees where observers are.
 */
UCLASS()
class NIGHTMARE_API ANightmareSpectatorPawn : public APawn
{
	GENERATED_BODY()
public:
	ANightmareSpectatorPawn();
	virtual void Tick(float DeltaSeconds) override;
	/** Spectator volume (user 2026-12-27): play rectangle X+/-2700,
	 * Y[-1900,2500] (NightmareSceneLayout), floor GroundZ+50 so the
	 * camera never goes under the ground, ceiling GroundZ+2000
	 * (20m up, ~7m above the Hotel roof ridge ~1303cm) so the whole
	 * town fits in one high view. Pure, unit-tested. */
	static FVector ClampToSpectatorBounds(const FVector& Location);
	static constexpr float MinZ = 150.0f;  // GroundZ(100) + 50
	static constexpr float MaxZ = 2100.0f; // GroundZ(100) + 2000
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	// Public so the acceptance harness drives the real input handlers.
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
protected:
	void EnsureInputAssets();
	void AddMappingContext();
	UPROPERTY(VisibleAnywhere, Category="Nightmare|Spectator") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, Category="Nightmare|Spectator") TObjectPtr<UFloatingPawnMovement> Movement;
	UPROPERTY() TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
};
