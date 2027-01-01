// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightmareEnemySpawner.generated.h"

class UNightmareSpawnScheduler;
class UNightmareEdgeSpawnLocator;
class UNightmareEnemyRoller;
class ANightmareEnemyActor;

/**
 * World bridge: ticks scheduler, rolls edge location + enemy stats, spawns enemies.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmareEnemySpawner : public AActor
{
	GENERATED_BODY()

public:
	ANightmareEnemySpawner();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|EnemySpawn")
	int32 SpawnEnemiesAtEdge(int32 Count);

	/** Spawn the configured opening enemies once per session (no-op if any are already alive). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|EnemySpawn")
	int32 SpawnInitialEnemies();

	/**
	 * Horde surge burst: spawn up to Count enemies at the edge right
	 * now (alive cap still applies) and pull the next scheduled spawn
	 * to within 1s so pressure keeps building after the wave instead
	 * of pausing for a full interval. Returns how many spawned.
	 */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|EnemySpawn")
	int32 SpawnSurgeBurst(int32 Count);

	/** Freeze/unfreeze already-spawned enemies (used while the fail popup is modal). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|EnemySpawn")
	void SetAliveEnemiesFrozen(bool bFrozen);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|EnemySpawn")
	ANightmareEnemyActor* SpawnOneEnemyAt(const FVector& WorldLocation);

	UFUNCTION(BlueprintCallable, Category = "Nightmare|EnemySpawn")
	void ResetSpawnerSession();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|EnemySpawn")
	void SetSpawningEnabled(bool bEnabled);

	/**
	 * Round-phase curve entry point: retunes the spawn interval range and
	 * alive cap live. A pending countdown longer than the new max interval
	 * is clamped so pressure rises immediately instead of after one stale
	 * long wait; it is never lengthened.
	 */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|EnemySpawn")
	void ApplyRoundTuning(float InMinSpawnInterval, float InMaxSpawnInterval, int32 InMaxAliveEnemies);

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	float GetMinSpawnInterval() const { return MinSpawnInterval; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	float GetMaxSpawnInterval() const { return MaxSpawnInterval; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	int32 GetMaxAliveEnemies() const { return MaxAliveEnemies; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	bool IsSpawningEnabled() const { return bSpawningEnabled; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	UNightmareSpawnScheduler* GetScheduler() const { return Scheduler; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	UNightmareEdgeSpawnLocator* GetEdgeLocator() const { return EdgeLocator; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	UNightmareEnemyRoller* GetEnemyRoller() const { return EnemyRoller; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	int32 GetAliveEnemyCount() const;

	/** Guarantee: with no special alive, the next spawn is the special
	 *  (at least one special alive whenever spawning can occur). */
	static bool ShouldSpawnSpecial(int32 SpecialAliveCount)
	{
		return SpecialAliveCount <= 0;
	}

	UFUNCTION(BlueprintPure, Category = "Nightmare|EnemySpawn")
	int32 GetInitialSpawnCount() const { return InitialSpawnCount; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|EnemySpawn")
	TObjectPtr<UNightmareSpawnScheduler> Scheduler;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|EnemySpawn")
	TObjectPtr<UNightmareEdgeSpawnLocator> EdgeLocator;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|EnemySpawn")
	TObjectPtr<UNightmareEnemyRoller> EnemyRoller;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn", meta = (ClampMin = "1.0"))
	float PlayAreaHalfExtentX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn", meta = (ClampMin = "1.0"))
	float PlayAreaHalfExtentY;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn", meta = (ClampMin = "0.0"))
	float EdgeBandWidth;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn")
	float SpawnHeight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn", meta = (ClampMin = "0.0"))
	float MinSpawnInterval;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn", meta = (ClampMin = "0.0"))
	float MaxSpawnInterval;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn")
	int32 MaxAliveEnemies;

	/** PIE smoke: spawn this many on BeginPlay so edges are immediately testable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn", meta = (ClampMin = "0"))
	int32 InitialSpawnCount;
	int32 TotalSpawned = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|EnemySpawn")
	bool bSpawningEnabled;

	UPROPERTY()
	TArray<TObjectPtr<ANightmareEnemyActor>> AliveEnemies;

	void EnsureHelpers();
	void SyncLocatorFromProperties();
	void PruneAliveList();
};
