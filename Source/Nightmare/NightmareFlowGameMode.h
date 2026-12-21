// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NightmareDevGameMode.h"
#include "NightmareFlowTypes.h"
#include "NightmareFlowGameMode.generated.h"

class ANightmareFlowPlayerController;
class ANightmareCompanionActor;

/** Extends dev GameMode with U1–U8 menu / fail-popup flow on the same dev map. */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareFlowGameMode : public ANightmareDevGameMode
{
	GENERATED_BODY()

public:
	ANightmareFlowGameMode();

	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Tick(float DeltaSeconds) override;
	/** Host authority: eliminate one player into floating spectator (M1). */
	void EliminatePlayer(APlayerController* PlayerController);
	int32 GetHumanPlayerCount() const;
	/** Team cap 4: players + NPC companions <= 4 (humans count too). */
	static int32 EffectiveCompanionCount(int32 Requested, int32 HumanCount)
	{
		return FMath::Clamp(FMath::Min(Requested, 4 - HumanCount), 0, 3);
	}

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void StartGameplay(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void ReturnToMainMenu(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void RestartRound(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void EnterFailedPopupPhase(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void EnterWonPopupPhase(APlayerController* PlayerController);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow")
	ENightmareFlowPhase GetFlowPhase() const { return FlowPhase; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow")
	bool IsGameplayActive() const { return FlowPhase == ENightmareFlowPhase::Playing; }

	/** L4D2 team: slot 0 local player, slots 1..3 AI companions. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Companion")
	int32 GetAliveCompanionCount() const;

	/** AI companions to spawn (0..3, default 1; UI will select later). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Companion", meta = (ClampMin = "0", ClampMax = "3"))
	int32 CompanionCount = 1;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	void SetCompanionCount(int32 Count) { CompanionCount = FMath::Clamp(Count, 0, 3); }

	/**
	 * Multiplayer reservation: a human takes a survivor slot; that
	 * slot's AI companion is despawned so the human pawn replaces it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Companion")
	void OnHumanTookSlot(int32 Slot);

protected:
	void SetFlowPhase(ENightmareFlowPhase NewPhase);
	void CheckEliminationAndWin();
	void SetSpawnersActive(bool bActive);
	void ResetSpawnerSessions();
	void SpawnInitialSessionActors();
	void SetWorldActorsFrozen(bool bFrozen);
	void SpawnCompanions(APawn* LeaderPawn);
	void DespawnCompanions();
	void ResetCompanionsToFormation(APawn* LeaderPawn);

	UPROPERTY()
	TArray<TObjectPtr<ANightmareCompanionActor>> Companions;
	void DestroyLiveProjectiles();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Flow")
	ENightmareFlowPhase FlowPhase;
};
