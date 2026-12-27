// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareStaminaComponent.h"
#include "Net/UnrealNetwork.h"

UNightmareStaminaComponent::UNightmareStaminaComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;

	// 2026-12-27 user: survivor pool cut to 1/5 (1000 -> 200) so hits
	// matter. Base drain scales with it (5 -> 1/s): the round curve
	// still integrates to ~165 of the 200 pool over 300s, so the clock
	// alone does not kill a clean run. Enemy attack power (5-20) and
	// item heals (<=30) stay absolute on purpose: one hit is now
	// 2.5-10% of the pool (fragile, not one-touch death) and a heal
	// item is a meaningful ~15%.
	MaxStamina = 200.0f;
	CurrentStamina = 200.0f;
	// Test parameter restored 2026-12-27 after PIE OK: base drain
	// back to 1.0f (was x5 = 5.0f only to test spectator team-wipe).
	StaminaDrainPerSecond = 1.0f;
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
