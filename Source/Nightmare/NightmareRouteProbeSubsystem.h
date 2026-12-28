// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NightmareRouteProbeSubsystem.generated.h"

class ANightmareEnemyActor;

/**
 * Ground-enemy ring-route probe (user 2026-12-28): verifies a
 * no-stuck-width route exists for Walk enemies around the whole
 * venue (street -> west yard -> backyard -> stable -> east yard).
 * Occupancy grid (50cm cells) with an 80cm clearance capsule
 * (route width >= 160cm; Walk capsule radius 40cm, 1.47x at
 * 5 debuff stacks = 58.8cm, so 80cm keeps >20cm margin), BFS
 * between ring waypoints, then a 5-stack Walk enemy actually
 * walks the BFS path. Inert unless -NightmareRouteProbe.
 * Logs ROUTEPROBE lines and writes Saved/RouteProbe/grid.json.
 */
UCLASS()
class NIGHTMARE_API UNightmareRouteProbeSubsystem
	: public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bActive; }

private:
	bool bActive = false;
	float Elapsed = 0.0f;
	int32 Phase = 0; // 0 wait, 1 walk, 2 done
	TWeakObjectPtr<ANightmareEnemyActor> Walker;
	TArray<FVector2D> PathPoints;
	int32 PathIndex = 0;
	float WaypointTime = 0.0f;
	float LogTimer = 0.0f;
	int32 SegmentsOk = 0;
	int32 SegmentsTotal = 0;
	bool bGridConnected = false;

	void RunGridAndSpawnWalker();
	void Finish(bool bPass, const FString& Why);
};
