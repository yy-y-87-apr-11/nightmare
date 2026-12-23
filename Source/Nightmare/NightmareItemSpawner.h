// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include "NightmareItemTypes.h"
#include "NightmareItemSpawner.generated.h"

class UNightmareSpawnScheduler;
class UNightmareItemRoller;
class ANightmarePickupActor;

/**
 * P1 world bridge: ticks scheduler, rolls item def, spawns floating pickups near Origin.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareItemSpawner : public AActor
{
	GENERATED_BODY()

public:
	ANightmareItemSpawner();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Spawn")
	int32 SpawnRolledPickups(int32 Count);

	/** Spawn the configured opening pickups once per session (no-op if any are already alive). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Spawn")
	int32 SpawnInitialPickups();

	/** Freeze/unfreeze already-spawned pickups (used while the fail popup is modal). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Spawn")
	void SetAlivePickupsFrozen(bool bFrozen);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Spawn")
	int32 GetAlivePickupCount() const;

	/** World locations of this spawner's live pickups (capture/log
	 * verification of dispersed placement; level-placed pickups are
	 * not part of this list). */
	TArray<FVector> GetAlivePickupLocations() const;

	UFUNCTION(BlueprintPure, Category = "Nightmare|Spawn")
	int32 GetInitialSpawnCount() const { return InitialSpawnCount; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Spawn")
	int32 GetMaxAlivePickups() const { return MaxAlivePickups; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Spawn")
	ANightmarePickupActor* SpawnOnePickupAt(const FVector& WorldLocation, const FNightmareItemDef& Def);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Spawn")
	void ResetSpawnerSession();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Spawn")
	void SetSpawningEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Spawn")
	bool IsSpawningEnabled() const { return bSpawningEnabled; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Spawn")
	UNightmareSpawnScheduler* GetScheduler() const { return Scheduler; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Spawn")
	UNightmareItemRoller* GetRoller() const { return Roller; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Spawn")
	TObjectPtr<UNightmareSpawnScheduler> Scheduler;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Spawn")
	TObjectPtr<UNightmareItemRoller> Roller;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Spawn", meta = (ClampMin = "100.0"))
	float SpawnRadius;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Spawn", meta = (ClampMin = "0.0"))
	float HoverHeight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Spawn")
	int32 MaxAlivePickups;

	/** Opening pickups so HUD pickup/use checks do not wait on the spawn scheduler. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Spawn", meta = (ClampMin = "0"))
	int32 InitialSpawnCount;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Spawn")
	bool bSpawningEnabled;

	UPROPERTY()
	TArray<TObjectPtr<ANightmarePickupActor>> AlivePickups;

	void EnsureHelpers();
	void PruneAliveList();
	FVector RollSpawnLocation();

	/** Deterministic placement stream (dispersed zoned sampler). */
	FRandomStream ItemStream;
};
