// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareStaminaComponent.h"
#include "Net/UnrealNetwork.h"

UNightmareStaminaComponent::UNightmareStaminaComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;

	MaxStamina = 1000.0f;
	CurrentStamina = 1000.0f;
	StaminaDrainPerSecond = 5.0f;
	DrainMultiplier = 1.0f;
	bIsDepleted = false;
}

void UNightmareStaminaComponent::BeginPlay()
{
	Super::BeginPlay();
	ResetStamina();
}

void UNightmareStaminaComponent::ResetStamina()
{
	CurrentStamina = FMath::Max(0.0f, MaxStamina);
	bIsDepleted = CurrentStamina <= 0.0f;
}

void UNightmareStaminaComponent::SetMaxStamina(float NewMaxStamina)
{
	MaxStamina = FMath::Max(0.0f, NewMaxStamina);
	CurrentStamina = FMath::Clamp(CurrentStamina, 0.0f, MaxStamina);
	RefreshDepletedState();
}

void UNightmareStaminaComponent::SetStaminaDrainPerSecond(float NewDrainPerSecond)
{
	StaminaDrainPerSecond = FMath::Max(0.0f, NewDrainPerSecond);
}

void UNightmareStaminaComponent::SetDrainMultiplier(float NewMultiplier)
{
	DrainMultiplier = FMath::Max(0.0f, NewMultiplier);
}

float UNightmareStaminaComponent::ApplyDelta(float Delta)
{
	// Depletion latches: reaching 0 ends the round for this pawn, so a
	// heal landing later in the same frame (pickup / companion item)
	// must not revive it before the GameMode sees the depleted state.
	// Only ResetStamina (new round / respawn) clears the latch.
	if (bIsDepleted)
	{
		CurrentStamina = 0.0f;
		return CurrentStamina;
	}

	CurrentStamina = FMath::Clamp(CurrentStamina + Delta, 0.0f, MaxStamina);
	RefreshDepletedState();
	return CurrentStamina;
}

void UNightmareStaminaComponent::TickStamina(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f || StaminaDrainPerSecond <= 0.0f || DrainMultiplier <= 0.0f || bIsDepleted)
	{
		return;
	}

	ApplyDelta(-StaminaDrainPerSecond * DrainMultiplier * DeltaSeconds);
}

void UNightmareStaminaComponent::RefreshDepletedState()
{
	const bool bWasDepleted = bIsDepleted;
	bIsDepleted = CurrentStamina <= 0.0f;
	if (bIsDepleted && !bWasDepleted)
	{
		OnStaminaDepleted.Broadcast();
	}
}
void UNightmareStaminaComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNightmareStaminaComponent, CurrentStamina);
	DOREPLIFETIME(UNightmareStaminaComponent, bIsDepleted);
}
