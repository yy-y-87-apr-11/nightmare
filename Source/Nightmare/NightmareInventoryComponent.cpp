// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareInventoryComponent.h"
#include "NightmareItemEffectApply.h"
#include "NightmareItemInstance.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareStaminaComponent.h"
#include "Net/UnrealNetwork.h"

UNightmareInventoryComponent::UNightmareInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	SlotCount = 3;
	EnsureSlotArray();
}

void UNightmareInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNightmareInventoryComponent, SlotStates);
}

void UNightmareInventoryComponent::EnsureSlotArray()
{
	SlotCount = FMath::Clamp(SlotCount, 1, 16);
	if (Slots.Num() != SlotCount)
	{
		Slots.SetNum(SlotCount);
	}
	if (SlotStates.Num() != SlotCount)
	{
		SlotStates.SetNum(SlotCount);
	}
}

void UNightmareInventoryComponent::SyncSlotStates()
{
	EnsureSlotArray();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		FNightmareInventorySlotState& State = SlotStates[Index];
		if (Slots[Index])
		{
			State.bOccupied = true;
			State.Def = Slots[Index]->GetDef();
			State.RemainingUses = Slots[Index]->GetRemainingUses();
		}
		else
		{
			State = FNightmareInventorySlotState();
		}
	}
}

void UNightmareInventoryComponent::AdoptSlotStates(const TArray<FNightmareInventorySlotState>& InStates)
{
	SlotStates = InStates;
	OnRep_SlotStates();
}

void UNightmareInventoryComponent::OnRep_SlotStates()
{
	// Client (or test) rebuild: local instances mirror the host.
	SlotCount = FMath::Clamp(SlotStates.Num(), 1, 16);
	Slots.SetNum(SlotCount);
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		const FNightmareInventorySlotState& State = SlotStates[Index];
		if (!State.bOccupied)
		{
			Slots[Index] = nullptr;
			continue;
		}
		UNightmareItemInstance* Instance = NewObject<UNightmareItemInstance>(this);
		Instance->InitializeFromDefWithUses(State.Def, State.RemainingUses);
		Slots[Index] = Instance;
	}
}

int32 UNightmareInventoryComponent::CountOccupied() const
{
	int32 Count = 0;
	for (const TObjectPtr<UNightmareItemInstance>& Slot : Slots)
	{
		if (Slot)
		{
			++Count;
		}
	}
	return Count;
}

bool UNightmareInventoryComponent::IsFull() const
{
	return CountOccupied() >= Slots.Num();
}

UNightmareItemInstance* UNightmareInventoryComponent::GetSlotItem(int32 SlotIndex) const
{
	if (!Slots.IsValidIndex(SlotIndex))
	{
		return nullptr;
	}
	return Slots[SlotIndex];
}

int32 UNightmareInventoryComponent::TryAddItem(UNightmareItemInstance* Item)
{
	EnsureSlotArray();
	if (!Item)
	{
		return INDEX_NONE;
	}

	for (int32 Index = 0; Index <Slots.Num(); ++Index)
	{
		if (!Slots[Index])
		{
			Slots[Index] = Item;
			SyncSlotStates();
			return Index;
		}
	}
	return INDEX_NONE;
}

void UNightmareInventoryComponent::ClearSlot(int32 SlotIndex)
{
	EnsureSlotArray();
	if (Slots.IsValidIndex(SlotIndex))
	{
		Slots[SlotIndex] = nullptr;
		SyncSlotStates();
	}
}

void UNightmareInventoryComponent::ClearAll()
{
	EnsureSlotArray();
	for (int32 Index = 0; Index <Slots.Num(); ++Index)
	{
		Slots[Index] = nullptr;
	}
	SyncSlotStates();
}

bool UNightmareInventoryComponent::TryUseSlot(
	int32 SlotIndex,
	UNightmareStaminaComponent* Stamina,
	UNightmarePlayerEffectComponent* Effects)
{
	EnsureSlotArray();
	if (!Slots.IsValidIndex(SlotIndex) || !Slots[SlotIndex] || !Slots[SlotIndex]->CanUse())
	{
		return false;
	}

	// Peek effect type before consume to validate targets.
	const ENightmareItemEffectType EffectType = Slots[SlotIndex]->GetEffectType();
	if (EffectType == ENightmareItemEffectType::Stamina && !Stamina)
	{
		return false;
	}
	if ((EffectType == ENightmareItemEffectType::Speed || EffectType == ENightmareItemEffectType::Jump) && !Effects)
	{
		return false;
	}

	FNightmareItemUseResult Result;
	if (!Slots[SlotIndex]->TryUse(Result))
	{
		return false;
	}

	if (!NightmareItemEffectApply::ApplyUseResult(Result, Stamina, Effects))
	{
		// Should not happen after pre-check; treat as failure without restoring use (rare).
		return false;
	}

	if (Slots[SlotIndex]->GetRemainingUses() <= 0)
	{
		Slots[SlotIndex] = nullptr;
	}
	SyncSlotStates();
	return true;
}
