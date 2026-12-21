// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "NightmareFlowTypes.h"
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
	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	bool AreAllPlayersEliminated() const;
	static bool EvaluateAllEliminated(const TArray<bool>& EliminatedFlags);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	UFUNCTION() void OnRep_FlowPhase();
};
