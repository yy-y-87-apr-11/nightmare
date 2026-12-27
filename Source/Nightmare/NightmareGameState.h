// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "NightmareFlowTypes.h"
#include "NightmareRoundTypes.h"
#include "NightmareGameState.generated.h"
UCLASS()
class NIGHTMARE_API ANightmareGameState : public AGameStateBase
{
	GENERATED_BODY()
public:
	ANightmareGameState();
	UPROPERTY(ReplicatedUsing=OnRep_FlowPhase, BlueprintReadOnly, Category="Nightmare|Net")
	ENightmareFlowPhase FlowPhase;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Net")
	float ElapsedSeconds;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Net")
	float SurviveDurationSeconds;
	/** Lobby roster size for menu status (host-maintained). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Net")
	int32 HumanPlayerCount = 1;
	/** Current 300s-round phase (Event is cue-only, never replicated here). */
	UPROPERTY(ReplicatedUsing=OnRep_RoundPhase, BlueprintReadOnly, Category="Nightmare|Round")
	ENightmareRoundPhase RoundPhase;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Round")
	int32 RoundKills;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Round")
	int32 RoundPickupsCollected;
	/** Settlement snapshot, valid when bSettlementFinal is true. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Round")
	bool bSettlementFinal;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Round")
	ENightmareRoundGrade SettlementGrade;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Round")
	float SettlementScore;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Round")
	int32 SettlementAliveTeammates;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Round")
	int32 SettlementTotalTeammates;

	/** Authority only; clients receive the counters by replication. */
	void RecordRoundKill();
	void RecordRoundPickup();
	void ResetRoundStats();
	void SetSettlement(const FNightmareRoundStats& Stats, float Score, ENightmareRoundGrade Grade);

	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	bool AreAllPlayersEliminated() const;
	static bool EvaluateAllEliminated(const TArray<bool>& EliminatedFlags);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	UFUNCTION() void OnRep_FlowPhase();
	UFUNCTION() void OnRep_RoundPhase();
};
