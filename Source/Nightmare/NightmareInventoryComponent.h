// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NightmareItemTypes.h"
#include "NightmareInventoryComponent.generated.h"

class UNightmareItemInstance;
class UNightmareStaminaComponent;
class UNightmarePlayerEffectComponent;

/**
 * Replicated mirror of one inventory slot. The rule layer keeps
 * UNightmareItemInstance UObjects (not replicable); the server
 * mirrors every mutation into these structs and clients rebuild
 * their local instances from them in OnRep_SlotStates.
 */
USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareInventorySlotState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Inventory")
	bool bOccupied = false;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Inventory")
	FNightmareItemDef Def;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|Inventory")
	int32 RemainingUses = 0;
};

/** Fixed-capacity inventory (v1: 3 slots). Server-authoritative in
 *  multiplayer: collect/use run on the host (see DevCharacter RPCs),
 *  SlotStates replicate the result to every client. */
UCLASS(Blueprintable, ClassGroup = (Nightmare), meta = (BlueprintSpawnableComponent))
class NIGHTMARE_API UNightmareInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNightmareInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Nightmare|Inventory")
	int32 GetSlotCount() const { return SlotCount; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Inventory")
	int32 CountOccupied() const;

	UFUNCTION(BlueprintPure, Category = "Nightmare|Inventory")
	bool IsFull() const;

	UFUNCTION(BlueprintPure, Category = "Nightmare|Inventory")
	UNightmareItemInstance* GetSlotItem(int32 SlotIndex) const;

	/** Adds item to first empty slot. Returns slot index or INDEX_NONE. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Inventory")
	int32 TryAddItem(UNightmareItemInstance* Item);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Inventory")
	void ClearSlot(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Inventory")
	void ClearAll();

	/**
	 * Uses item in slot. Stamina and/or Effects required depending on item EffectType.
	 * Clears slot when RemainingUses hits 0.
	 */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Inventory")
	bool TryUseSlot(
		int32 SlotIndex,
		UNightmareStaminaComponent* Stamina,
		UNightmarePlayerEffectComponent* Effects);

	/** Replicated slot mirror (read-only; written by SyncSlotStates). */
	const TArray<FNightmareInventorySlotState>& GetSlotStates() const { return SlotStates; }

	/** Adopt replicated states + rebuild (OnRep path; unit-tested). */
	void AdoptSlotStates(const TArray<FNightmareInventorySlotState>& InStates);

	/** Client rebuild from replicated states (also unit-tested). */
	UFUNCTION()
	void OnRep_SlotStates();

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nightmare|Inventory", meta = (ClampMin = "1", ClampMax = "16"))
	int32 SlotCount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Inventory")
	TArray<TObjectPtr<UNightmareItemInstance>> Slots;

	UPROPERTY(ReplicatedUsing = OnRep_SlotStates, VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Inventory")
	TArray<FNightmareInventorySlotState> SlotStates;

	void EnsureSlotArray();
	/** Mirror Slots into SlotStates after any mutation. */
	void SyncSlotStates();
};
