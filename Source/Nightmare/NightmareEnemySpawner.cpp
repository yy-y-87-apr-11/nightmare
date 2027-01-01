// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareEnemySpawner.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include "NightmareEdgeSpawnLocator.h"
#include "NightmareEnemyActor.h"
#include "NightmareEnemyRoller.h"
#include "NightmareSceneLayout.h"
#include "NightmareSpawnScheduler.h"

ANightmareEnemySpawner::ANightmareEnemySpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	// Spawn intervals are seconds long and the scheduler accumulates
	// DeltaSeconds, so 10 Hz ticking loses nothing but the per-frame
	// dispatch + alive-count scan.
	PrimaryActorTick.TickInterval = 0.1f;
	// Edge band stays inside the western-town fence and south of the
	// building interiors (origin set by the dev game mode).
	PlayAreaHalfExtentX = NightmareSceneLayout::EnemyPlayHalfExtentX;
	PlayAreaHalfExtentY = NightmareSceneLayout::EnemyPlayHalfExtentY;
	EdgeBandWidth = NightmareSceneLayout::EnemyEdgeBandWidth;
	SpawnHeight = 100.0f;
	MinSpawnInterval = 12.0f;
	MaxSpawnInterval = 20.0f;
	MaxAliveEnemies = 6;
	InitialSpawnCount = 3;
	bSpawningEnabled = true;
}

void ANightmareEnemySpawner::EnsureHelpers()
{
	if (!Scheduler)
	{
		Scheduler = NewObject<UNightmareSpawnScheduler>(this, TEXT("EnemySpawnScheduler"));
		Scheduler->SetIntervalRange(MinSpawnInterval, MaxSpawnInterval);
		Scheduler->SetRandomSeed(77);
		Scheduler->ResetScheduler();
	}
	if (!EdgeLocator)
	{
		EdgeLocator = NewObject<UNightmareEdgeSpawnLocator>(this, TEXT("EdgeSpawnLocator"));
		EdgeLocator->SetRandomSeed(77);
	}
	if (!EnemyRoller)
	{
		EnemyRoller = NewObject<UNightmareEnemyRoller>(this, TEXT("EnemyRoller"));
		EnemyRoller->SetRandomSeed(77);
	}
	SyncLocatorFromProperties();
}

void ANightmareEnemySpawner::SyncLocatorFromProperties()
{
	if (!EdgeLocator)
	{
		return;
	}
	EdgeLocator->SetOrigin(GetActorLocation());
	EdgeLocator->SetPlayAreaHalfExtent(PlayAreaHalfExtentX, PlayAreaHalfExtentY);
	EdgeLocator->SetEdgeBandWidth(EdgeBandWidth);
	EdgeLocator->SetSpawnHeight(SpawnHeight);
}

void ANightmareEnemySpawner::SetSpawningEnabled(bool bEnabled)
{
	bSpawningEnabled = bEnabled;
}

void ANightmareEnemySpawner::ApplyRoundTuning(float InMinSpawnInterval, float InMaxSpawnInterval, int32 InMaxAliveEnemies)
{
	MinSpawnInterval = FMath::Max(0.0f, InMinSpawnInterval);
	MaxSpawnInterval = FMath::Max(MinSpawnInterval, InMaxSpawnInterval);
	MaxAliveEnemies = FMath::Max(0, InMaxAliveEnemies);
	EnsureHelpers();
	if (Scheduler)
	{
		Scheduler->SetIntervalRange(MinSpawnInterval, MaxSpawnInterval);
		if (Scheduler->GetTimeUntilNextSpawn() > MaxSpawnInterval)
		{
			Scheduler->SetTimeUntilNextSpawn(MaxSpawnInterval);
		}
	}
}

void ANightmareEnemySpawner::ResetSpawnerSession()
{
	PruneAliveList();
	for (const TObjectPtr<ANightmareEnemyActor>& Enemy : AliveEnemies)
	{
		if (Enemy && IsValid(Enemy) && !Enemy->IsDespawned())
		{
			Enemy->Destroy();
		}
	}
	AliveEnemies.Empty();
	TotalSpawned = 0;
	EnsureHelpers();
	if (Scheduler)
	{
		Scheduler->ResetScheduler();
	}
}

void ANightmareEnemySpawner::BeginPlay()
{
	Super::BeginPlay();
	EnsureHelpers();
	SpawnInitialEnemies();
}

void ANightmareEnemySpawner::PruneAliveList()
{
	for (int32 Index = AliveEnemies.Num() - 1; Index >= 0; --Index)
	{
		ANightmareEnemyActor* Enemy = AliveEnemies[Index];
		if (!Enemy || Enemy->IsDespawned() || !IsValid(Enemy))
		{
			AliveEnemies.RemoveAt(Index);
		}
	}
}

int32 ANightmareEnemySpawner::GetAliveEnemyCount() const
{
	int32 Count = 0;
	for (const TObjectPtr<ANightmareEnemyActor>& Enemy : AliveEnemies)
	{
		if (Enemy && !Enemy->IsDespawned() && IsValid(Enemy))
		{
			++Count;
		}
	}
	return Count;
}

ANightmareEnemyActor* ANightmareEnemySpawner::SpawnOneEnemyAt(const FVector& WorldLocation)
{
	EnsureHelpers();
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareEnemyActor* Enemy = World->SpawnActor<ANightmareEnemyActor>(
		ANightmareEnemyActor::StaticClass(),
		WorldLocation,
		FRotator::ZeroRotator,
		Params);
	if (!Enemy)
	{
		return nullptr;
	}

	const FNightmareEnemyStats Rolled = EnemyRoller->RollStats();
	Enemy->ApplyStats(Rolled);
	Enemy->ApplyRolledHealth(EnemyRoller->RollHealth());
	Enemy->SetLocomotionType(EnemyRoller->RollLocomotionType());
	// Special infected guarantee (2027-01-01): at least one special
	// alive at all times -- if none is alive, this spawn IS the
	// special (no waiting for every 6th); while one lives, spawns
	// stay normal, so exactly one special at a time. Acceptance
	// harness stays exempt for deterministic scenarios (it spawns
	// its own special explicitly).
	++TotalSpawned;
	int32 SpecialAliveCount = 0;
	for (const TObjectPtr<ANightmareEnemyActor>& E : AliveEnemies)
	{
		if (E && IsValid(E) && !E->IsDespawned() && E->IsSpecial()) { ++SpecialAliveCount; }
	}
	if (ShouldSpawnSpecial(SpecialAliveCount) && !FParse::Param(FCommandLine::Get(), TEXT("NightmareAcceptance")))
	{
		Enemy->SetArchetype(ENightmareEnemyArchetype::Special);
		UE_LOG(LogTemp, Display, TEXT("SPECIAL spawn guaranteed total=%d"), TotalSpawned);
	}
	Enemy->SetBehaviorRoller(EnemyRoller);
	Enemy->RetargetFromRoller(EnemyRoller);
	AliveEnemies.Add(Enemy);
	return Enemy;
}

int32 ANightmareEnemySpawner::SpawnEnemiesAtEdge(int32 Count)
{
	if (!bSpawningEnabled)
	{
		return 0;
	}

	EnsureHelpers();
	PruneAliveList();
	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (AliveEnemies.Num() >= MaxAliveEnemies)
		{
			break;
		}
		const FVector Loc = EdgeLocator->RollLocation();
		if (SpawnOneEnemyAt(Loc))
		{
			++Spawned;
		}
	}
	return Spawned;
}

int32 ANightmareEnemySpawner::SpawnSurgeBurst(int32 Count)
{
	const int32 Spawned = SpawnEnemiesAtEdge(FMath::Max(0, Count));
	EnsureHelpers();
	if (Scheduler && Scheduler->GetTimeUntilNextSpawn() > 1.0f)
	{
		Scheduler->SetTimeUntilNextSpawn(1.0f);
	}
	return Spawned;
}

int32 ANightmareEnemySpawner::SpawnInitialEnemies()
{
	if (!bSpawningEnabled || InitialSpawnCount <= 0 || GetAliveEnemyCount() > 0)
	{
		return 0;
	}
	return SpawnEnemiesAtEdge(InitialSpawnCount);
}

void ANightmareEnemySpawner::SetAliveEnemiesFrozen(bool bFrozen)
{
	PruneAliveList();
	for (const TObjectPtr<ANightmareEnemyActor>& Enemy : AliveEnemies)
	{
		if (Enemy && IsValid(Enemy))
		{
			Enemy->SetGameplayFrozen(bFrozen);
		}
	}
}

void ANightmareEnemySpawner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bSpawningEnabled)
	{
		return;
	}

	EnsureHelpers();
	const int32 Events = Scheduler->TickSpawn(DeltaSeconds);
	if (Events > 0)
	{
		SpawnEnemiesAtEdge(Events);
	}
}
