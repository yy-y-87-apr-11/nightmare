// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NightmareAcceptanceSubsystem.generated.h"

class ANightmareFlowGameMode;
class ANightmareFlowPlayerController;
class ANightmareEnemyActor;
class ANightmarePickupActor;
class ANightmareCompanionActor;
class ANightmareDestructibleCrate;

/**
 * Headless acceptance harness (route 1): drives the U1-U8 flow without a
 * human at the keyboard so the remote agent node can verify it over SSH.
 * Inert unless launched with -NightmareAcceptance on the command line.
 * Logs "ACCEPTANCE PASS/FAIL: <step>" lines and quits when done.
 */
UCLASS()
class NIGHTMARE_API UNightmareAcceptanceSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bActive; }

private:
	enum class EStep : uint8
	{
		WaitMainMenu,
		StartGame,
		WaitPlaying,
		GrenadeBlast,
		EnemyDebuff,
		WaitCompanionItem,
		WaitCompanionJump,
		WaitWeaponRoll,
		WaitPlayerJump,
		KillPlayerSpectator,
		WaitSpectator,
		SpectatorTurnMove,
		SpectatorBounds,
		SpectatorPauseMenu,
		SpectatorObserver,
		KillCompanionWipe,
		DrainToFail1,
		WaitPopup1,
		CheckFrozen,
		ContinueRound,
		WaitPlaying2,
		DrainToFail2,
		WaitPopup2,
		ReturnToMenu,
		WaitMainMenu2,
		StartGame2,
		WaitPlaying3,
		DrainToFail3,
		WaitPopup3,
		WaitCountdownExpiry,
		StartGame3,
		WaitPlaying4,
		WaitSpectatorWin,
		WaitWonPopup,
		Done
	};

	void Report(bool bPass, const FString& Step);
	void Advance(EStep Next);
	void Finish();
	ANightmareFlowGameMode* GetFlowGM() const;
	ANightmareFlowPlayerController* GetFlowPC() const;
	void SetPawnDrain(float DrainPerSecond);
	void SetCompanionDrain(float DrainPerSecond);
	void TopUpCompanions();
	void KillAllCompanions();
	int32 CountActorsOfClass(UClass* Class) const;
	void TakeShot(const FString& Name);

	bool bActive = false;
	EStep Step = EStep::WaitMainMenu;
	float StepTime = 0.0f;
	int32 PassCount = 0;
	int32 FailCount = 0;
	FVector FrozenEnemyLocation = FVector::ZeroVector;
	bool bHasFrozenEnemy = false;
	bool bCompanionItemSetup = false;
	int32 GrenadePhase = 0;
	float GrenadePhaseTime = 0.0f;
	TWeakObjectPtr<ANightmareEnemyActor> GrenadeEnemy;
	float GrenadeEnemyHealthBaseline = 0.0f;
	float GrenadeCompanionStaminaBaseline = 0.0f;
	int32 CompanionCollectedBaseline = 0;
	int32 CompanionUsedBaseline = 0;
	bool bCompanionJumpSetup = false;
	int32 CompanionJumpBaseline = 0;
	bool bWeaponRollSetup = false;
	bool bRollTuckChecked = false;
	bool bPlayerJumpWasAirborne = false;
	bool bJumpAirborneChecked = false;
	bool bJumpLandingChecked = false;
	bool bHoverHitChecked = false;
	TWeakObjectPtr<ANightmareEnemyActor> HoverTarget;
	float HoverTargetHealthBaseline = 0.0f;
	FVector HoverTargetLocation = FVector::ZeroVector;
	FVector RollStartLocation = FVector::ZeroVector;
	bool bSpectatorTurnSetup = false;
	// Death fall observation (WaitSpectator): dying body seen,
	// camera arm pulled back, corpse left behind.
	bool bDeathFallSeen = false;
	float DeathFallArmStart = -1.0f;
	float DeathFallArmMax = -1.0f;
	FString DeathFallClipName;
	bool bSpectatorTurnMeasured = false;
	float SpectatorMoveStartStepTime = 0.0f;
	FVector SpectatorTurnStartLocation = FVector::ZeroVector;
	FVector SpectatorOldForward = FVector::ForwardVector;
	FVector SpectatorNewForward = FVector::ForwardVector;
	float SpectatorDeathYaw = 0.0f;
	float SpectatorTurnedYaw = 0.0f;
	int32 SpectatorBoundsPhase = 0;
	float SpectatorBoundsPhaseTime = 0.0f;
	int32 ObserverPhase = 0;
	float ObserverPhaseTime = 0.0f;
	TWeakObjectPtr<ANightmareEnemyActor> ObserverEnemy;
	TWeakObjectPtr<ANightmareCompanionActor> ObserverCompanion;
	float ObserverCompanionStaminaBaseline = 0.0f;
	int32 ObserverCompanionCollectedBaseline = 0;
	FVector ObserverPossessedStartLoc = FVector::ZeroVector;
	bool bObserverDriftRecorded = false;
	bool bObserverHudReported = false;
	bool bObserverFlightStarted = false;
	bool bObserverHudRestoreReported = false;
	TWeakObjectPtr<ANightmareEnemyActor> ObserverKillEnemy;
	bool bObserverKillShot = false;
	TWeakObjectPtr<ANightmareDestructibleCrate> ObserverCoffin;
	FVector ObserverCoffinStartLoc = FVector::ZeroVector;
	int32 CoffinCountBeforeBreak = -1;
	bool bCoffinNoRespawnChecked = false;
	float RollStartStepTime = -1.0f;
	int32 EnemyDebuffPhase = 0;
	float EnemyDebuffPhaseTime = 0.0f;
	TWeakObjectPtr<ANightmareEnemyActor> DebuffEnemy;
	TWeakObjectPtr<ANightmarePickupActor> DebuffPickup2;
	TWeakObjectPtr<ANightmareEnemyActor> UnstuckEnemy;
	TArray<TWeakObjectPtr<ANightmareEnemyActor>> ClusterEnemies;
	float ClusterStartSpread = 0.0f;
	TWeakObjectPtr<AActor> UnstuckWall;
	FVector UnstuckStartLocation = FVector::ZeroVector;
};
