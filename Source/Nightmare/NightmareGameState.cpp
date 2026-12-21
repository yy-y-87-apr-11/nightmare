// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareGameState.h"
#include "NightmarePlayerState.h"
#include "Net/UnrealNetwork.h"
ANightmareGameState::ANightmareGameState()
	: FlowPhase(ENightmareFlowPhase::MainMenu), ElapsedSeconds(0.f), SurviveDurationSeconds(120.f) {}
bool ANightmareGameState::EvaluateAllEliminated(const TArray<bool>& Flags)
{
	if (Flags.IsEmpty()) return false;
	for (bool F : Flags) if (!F) return false;
	return true;
}
bool ANightmareGameState::AreAllPlayersEliminated() const
{
	TArray<bool> Flags;
	for (APlayerState* PS : PlayerArray)
		if (ANightmarePlayerState* NPS = Cast<ANightmarePlayerState>(PS))
			Flags.Add(NPS->bEliminated);
	return EvaluateAllEliminated(Flags);
}
void ANightmareGameState::OnRep_FlowPhase() {}
void ANightmareGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmareGameState, FlowPhase);
	DOREPLIFETIME(ANightmareGameState, ElapsedSeconds);
	DOREPLIFETIME(ANightmareGameState, SurviveDurationSeconds);
}
