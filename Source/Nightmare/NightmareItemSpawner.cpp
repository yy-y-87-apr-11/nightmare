// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareItemSpawner.h"

#include "EngineUtils.h"
#include "NightmareItemRoller.h"
#include "NightmarePickupActor.h"
#include "NightmareSceneLayout.h"
#include "NightmareSpawnScheduler.h"

ANightmareItemSpawner::ANightmareItemSpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	// Spawn intervals are seconds long and the scheduler accumulates
	// DeltaSeconds, so 10 Hz ticking loses nothing but the per-frame
	// dispatch + alive-count scan.
	PrimaryActorTick.TickInterval = 0.1f;
	// Placement is zoned/dispersed (NightmareSceneLayout::
	// RollItemSpawnLocation); SpawnRadius/HoverHeight remain as
	// legacy actor properties. Doubled twice on 2026-12-23 PIE
	// ("still not enough to pick up"): cap 10->20->40, opening
	// 3->6->12, interval halved each time below.
	SpawnRadius = NightmareSceneLayout::ItemSpawnRadius;
	HoverHeight = 110.0f;
	MaxAlivePickups = 40;
	ItemStream.Initialize(20261223);
	InitialSpawnCount = 12;
	bSpawningEnabled = true;
}

void ANightmareItemSpawner::EnsureHelpers()
{
	if (!Scheduler)
	{
		Scheduler = NewObject<UNightmareSpawnScheduler>(this, TEXT("SpawnScheduler"));
		Scheduler->SetIntervalRange(0.75f, 2.0f);
		Scheduler->SetRandomSeed(42);
		Scheduler->ResetScheduler();
	}
	if (!Roller)
	{
		Roller = NewObject<UNightmareItemRoller>(this, TEXT("ItemRoller"));
		Roller->SetRandomSeed(42);
	}
}

void ANightmareItemSpawner::BeginPlay()
{
	Super::BeginPlay();
	EnsureHelpers();
	// Adopt level-placed pickups into spawner management and relocate
	// them through the dispersed sampler: three legacy pickups sat
	// clustered at the boardwalk centre outside the alive cap and
	// separation contract (found in capture verification 2026-12-23,
	// part of the PIE "items clustered" report).
	if (UWorld* World = GetWorld())
	{
		TArray<ANightmarePickupActor*> Placed;
		for (TActorIterator<ANightmarePickupActor> It(World); It; ++It)
		{
			if (!AlivePickups.Contains(*It))
			{
				Placed.Add(*It);
			}
		}
		for (ANightmarePickupActor* Pickup : Placed)
		{
			Pickup->SetActorLocation(RollSpawnLocation());
			AlivePickups.Add(Pickup);
		}
		if (Placed.Num() > 0)
		{
			UE_LOG(LogTemp, Display,
				TEXT("ITEMSPAWN adopted level-placed pickups=%d relocated dispersed"),
				Placed.Num());
		}
	}
	SpawnInitialPickups();
}

void ANightmareItemSpawner::SetSpawningEnabled(bool bEnabled)
{
	bSpawningEnabled = bEnabled;
}

void ANightmareItemSpawner::ResetSpawnerSession()
{
	PruneAliveList();
	for (const TObjectPtr<ANightmarePickupActor>& Pickup : AlivePickups)
	{
		if (Pickup && IsValid(Pickup))
		{
			Pickup->Destroy();
		}
	}
	AlivePickups.Empty();
	EnsureHelpers();
	if (Scheduler)
	{
		Scheduler->ResetScheduler();
	}
}

void ANightmareItemSpawner::PruneAliveList()
{
	for (int32 Index = AlivePickups.Num() - 1; Index >= 0; --Index)
	{
		ANightmarePickupActor* Pickup = AlivePickups[Index];
		if (!Pickup || Pickup->IsCollected() || !IsValid(Pickup))
		{
			AlivePickups.RemoveAt(Index);
		}
	}
}

FVector ANightmareItemSpawner::RollSpawnLocation()
{
	// Dispersed zoned placement with minimum separation from live
	// pickups (2026-12-23 PIE: items clustered in one disc).
	TArray<FVector2D> Existing;
	int32 IndoorAlive = 0;
	for (const TObjectPtr<ANightmarePickupActor>& Pickup : AlivePickups)
	{
		if (Pickup && !Pickup->IsCollected() && IsValid(Pickup))
		{
			const FVector Loc = Pickup->GetActorLocation();
			Existing.Add(FVector2D(Loc.X, Loc.Y));
			if (NightmareSceneLayout::IsInsideBuildingFootprint(
					FVector2D(Loc.X, Loc.Y)))
			{
				++IndoorAlive;
			}
		}
	}
	return NightmareSceneLayout::RollItemSpawnLocation(
		ItemStream, Existing, IndoorAlive, Existing.Num());
}

ANightmarePickupActor* ANightmareItemSpawner::SpawnOnePickupAt(const FVector& WorldLocation, const FNightmareItemDef& Def)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmarePickupActor* Pickup = World->SpawnActor<ANightmarePickupActor>(
		ANightmarePickupActor::StaticClass(),
		WorldLocation,
		FRotator::ZeroRotator,
		Params);
	if (!Pickup)
	{
		return nullptr;
	}
	Pickup->SetItemDef(Def);
	AlivePickups.Add(Pickup);
	return Pickup;
}

int32 ANightmareItemSpawner::SpawnRolledPickups(int32 Count)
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
		if (AlivePickups.Num() >= MaxAlivePickups)
		{
			break;
		}
		const FNightmareItemDef Def = Roller->RollItemDef();
		if (SpawnOnePickupAt(RollSpawnLocation(), Def))
		{
			++Spawned;
		}
	}
	return Spawned;
}

int32 ANightmareItemSpawner::GetAlivePickupCount() const
{
	int32 Count = 0;
	for (const TObjectPtr<ANightmarePickupActor>& Pickup : AlivePickups)
	{
		if (Pickup && !Pickup->IsCollected() && IsValid(Pickup))
		{
			++Count;
		}
	}
	return Count;
}

TArray<FVector> ANightmareItemSpawner::GetAlivePickupLocations() const
{
	TArray<FVector> Locations;
	for (const TObjectPtr<ANightmarePickupActor>& Pickup : AlivePickups)
	{
		if (Pickup && !Pickup->IsCollected() && IsValid(Pickup))
		{
			Locations.Add(Pickup->GetActorLocation());
		}
	}
	return Locations;
}

int32 ANightmareItemSpawner::SpawnInitialPickups()
{
	if (!bSpawningEnabled || InitialSpawnCount <= 0 || GetAlivePickupCount() > 0)
	{
		return 0;
	}
	return SpawnRolledPickups(InitialSpawnCount);
}

void ANightmareItemSpawner::SetAlivePickupsFrozen(bool bFrozen)
{
	PruneAliveList();
	for (const TObjectPtr<ANightmarePickupActor>& Pickup : AlivePickups)
	{
		if (Pickup && IsValid(Pickup))
		{
			Pickup->SetGameplayFrozen(bFrozen);
		}
	}
}

void ANightmareItemSpawner::Tick(float DeltaSeconds)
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
		SpawnRolledPickups(Events);
	}
	// Guarantee respawn: keep at least InitialSpawnCount alive.
	const int32 AliveCount = GetAlivePickupCount();
	if (AliveCount < InitialSpawnCount)
	{
		SpawnRolledPickups(InitialSpawnCount - AliveCount);
	}
}
