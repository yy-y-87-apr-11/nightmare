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
 * M1 eliminated-player observer: free-floating camera, no collision, no
 * abilities (no fire/collect/use/stamina). WASD + mouse look, Space up,
 * Ctrl down, Shift fast. Movement replicates via pawn movement replication
 * so the host sees where observers are (harmless, no gameplay effect).
 */
UCLASS()
class NIGHTMARE_API ANightmareSpectatorPawn : public APawn
{
	GENERATED_BODY()
public:
	ANightmareSpectatorPawn();
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
protected:
	void EnsureInputAssets();
	void AddMappingContext();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void MoveUp(const FInputActionValue& Value);
	UPROPERTY(VisibleAnywhere, Category="Nightmare|Spectator") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, Category="Nightmare|Spectator") TObjectPtr<UFloatingPawnMovement> Movement;
	UPROPERTY() TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TObjectPtr<UInputAction> UpAction;
};
