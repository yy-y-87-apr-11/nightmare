// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareGameState.h"
#include "NightmarePlayerState.h"
#include "Net/UnrealNetwork.h"
ANightmareGameState::ANightmareGameState()
	: FlowPhase(ENightmareFlowPhase::MainMenu), ElapsedSeconds(0.f)
	, SurviveDurationSeconds(NightmareRound::SurviveDurationSeconds)
	, RoundPhase(ENightmareRoundPhase::Exploration)
	, RoundKills(0), RoundPickupsCollected(0), bSettlementFinal(false)
	, SettlementGrade(ENightmareRoundGrade::C), SettlementScore(0.f)
	, SettlementAliveTeammates(0), SettlementTotalTeammates(0) {}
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
void ANightmareGameState::RecordRoundKill()
{
	if (HasAuthority() && !bSettlementFinal) { ++RoundKills; }
}
void ANightmareGameState::RecordRoundPickup()
{
	if (HasAuthority() && !bSettlementFinal) { ++RoundPickupsCollected; }
}
void ANightmareGameState::ResetRoundStats()
{
	if (!HasAuthority()) { return; }
	ElapsedSeconds = 0.f;
	SurviveDurationSeconds = NightmareRound::SurviveDurationSeconds;
	RoundPhase = ENightmareRoundPhase::Exploration;
	RoundKills = 0;
	RoundPickupsCollected = 0;
	bSettlementFinal = false;
	SettlementGrade = ENightmareRoundGrade::C;
	SettlementScore = 0.f;
	SettlementAliveTeammates = 0;
	SettlementTotalTeammates = 0;
}
void ANightmareGameState::SetSettlement(const FNightmareRoundStats& Stats, float Score, ENightmareRoundGrade Grade)
{
	if (!HasAuthority()) { return; }
	bSettlementFinal = true;
	SettlementGrade = Grade;
	SettlementScore = Score;
	SettlementAliveTeammates = Stats.AliveTeammates;
	SettlementTotalTeammates = Stats.TotalTeammates;
}
void ANightmareGameState::OnRep_FlowPhase() {}
void ANightmareGameState::OnRep_RoundPhase() {}
void ANightmareGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmareGameState, FlowPhase);
	DOREPLIFETIME(ANightmareGameState, ElapsedSeconds);
	DOREPLIFETIME(ANightmareGameState, SurviveDurationSeconds);
	DOREPLIFETIME(ANightmareGameState, HumanPlayerCount);
	DOREPLIFETIME(ANightmareGameState, RoundPhase);
	DOREPLIFETIME(ANightmareGameState, RoundKills);
	DOREPLIFETIME(ANightmareGameState, RoundPickupsCollected);
	DOREPLIFETIME(ANightmareGameState, bSettlementFinal);
	DOREPLIFETIME(ANightmareGameState, SettlementGrade);
	DOREPLIFETIME(ANightmareGameState, SettlementScore);
	DOREPLIFETIME(ANightmareGameState, SettlementAliveTeammates);
	DOREPLIFETIME(ANightmareGameState, SettlementTotalTeammates);
}
