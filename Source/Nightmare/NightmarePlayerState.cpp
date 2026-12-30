// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmarePlayerState.h"
#include "Net/UnrealNetwork.h"
ANightmarePlayerState::ANightmarePlayerState() : bEliminated(false), bReady(false) {}
void ANightmarePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmarePlayerState, bEliminated);
	DOREPLIFETIME(ANightmarePlayerState, bReady);
	DOREPLIFETIME(ANightmarePlayerState, ObserverScore);
}
