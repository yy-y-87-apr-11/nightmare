// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareRouteProbeSubsystem.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Kismet/KismetSystemLibrary.h"
#include "NightmareCompanionActor.h"
#include "NightmareDevCharacter.h"
#include "NightmareEnemyActor.h"
#include "NightmareEnemyTypes.h"
#include "NightmarePickupActor.h"
#include "NightmareSceneLayout.h"

DEFINE_LOG_CATEGORY_STATIC(LogRouteProbe, Log, All);

namespace
{
	constexpr float Cell = 50.0f;
	constexpr float ClearanceRadius = 80.0f; // route width >= 160cm
	constexpr float MinX = -2700.0f, MaxX = 2700.0f;
	constexpr float MinY = -1900.0f, MaxY = 2500.0f;
	constexpr int32 NX = int32((MaxX - MinX) / Cell); // 108
	constexpr int32 NY = int32((MaxY - MinY) / Cell); // 88

	FVector2D CellCentre(int32 IX, int32 IY)
	{
		return FVector2D(MinX + (IX + 0.5f) * Cell, MinY + (IY + 0.5f) * Cell);
	}
	void WorldToCell(const FVector2D& P, int32& IX, int32& IY)
	{
		IX = FMath::Clamp(int32((P.X - MinX) / Cell), 0, NX - 1);
		IY = FMath::Clamp(int32((P.Y - MinY) / Cell), 0, NY - 1);
	}
}

void UNightmareRouteProbeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bActive = FParse::Param(FCommandLine::Get(), TEXT("NightmareRouteProbe"));
	if (bActive)
	{
		UE_LOG(LogRouteProbe, Display, TEXT("ROUTEPROBE BEGIN clearance=%.0f width>=%.0f"),
			ClearanceRadius, ClearanceRadius * 2.0f);
	}
}

TStatId UNightmareRouteProbeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNightmareRouteProbeSubsystem, STATGROUP_Tickables);
}

void UNightmareRouteProbeSubsystem::Finish(bool bPass, const FString& Why)
{
	UE_LOG(LogRouteProbe, Display, TEXT("ROUTEPROBE %s %s segments=%d/%d"),
		bPass ? TEXT("PASS") : TEXT("FAIL"), *Why, SegmentsOk, SegmentsTotal);
	Phase = 2;
	bActive = false;
	if (UWorld* World = GetWorld())
	{
		UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
	}
}

void UNightmareRouteProbeSubsystem::RunGridAndSpawnWalker()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		Finish(false, TEXT("no world"));
		return;
	}

	// Occupancy: capsule overlap at each cell centre. Ignore pawns,
	// enemies, companions and pickups (transient / non-blocking for
	// route design); count buildings, fences, props, scatter.
	TArray<uint8> Blocked;
	Blocked.SetNumZeroed(NX * NY);
	TMap<FString, int32> BlockerCounts;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RouteProbe), false);
	// Sphere clearance: a capsule of radius 80 would extend below
	// the ground slab (half-height + radius) and mark the whole
	// venue blocked. Sphere centre at GroundZ+90 spans the enemy
	// body band (0..212cm at 5 stacks) closely enough for routing.
	const FCollisionShape Shape = FCollisionShape::MakeSphere(ClearanceRadius);
	int32 BlockedCells = 0;
	for (int32 IY = 0; IY < NY; ++IY)
	{
		for (int32 IX = 0; IX < NX; ++IX)
		{
			const FVector2D C = CellCentre(IX, IY);
			// Two sphere heights: low props (barrels, steps, trough
			// legs) sit under the +110 sphere but block the capsule.
			TArray<FOverlapResult> Overlaps;
			for (const float ZOff : { 55.0f, 140.0f })
			{
				const FVector Loc(C.X, C.Y, NightmareSceneLayout::GroundZ + ZOff);
				World->OverlapMultiByObjectType(Overlaps, Loc, FQuat::Identity,
					ObjParams, Shape, QueryParams);
				if (!Overlaps.IsEmpty()) { break; }
			}
			for (const FOverlapResult& Ov : Overlaps)
			{
				AActor* A = Ov.GetActor();
				if (!A) { continue; }
				if (A->IsA<ANightmareEnemyActor>() || A->IsA<ANightmareDevCharacter>()
					|| A->IsA<ANightmareCompanionActor>() || A->IsA<ANightmarePickupActor>())
				{
					continue;
				}
				// Walkable ground sheets / low steps: top near GroundZ
				// is floor, not a wall, for a ground enemy.
				if (UPrimitiveComponent* Comp = Ov.GetComponent())
				{
					const FBoxSphereBounds B = Comp->Bounds;
					if (B.Origin.Z + B.BoxExtent.Z <= NightmareSceneLayout::GroundZ + 25.0f)
					{
						continue;
					}
				}
				// Ground slab top is GroundZ; capsule bottom sits
				// 10cm above it, so ground overlaps should not occur.
				Blocked[IY * NX + IX] = 1;
				++BlockedCells;
				FString Key = A->GetClass()->GetName();
				if (UPrimitiveComponent* Comp = Ov.GetComponent())
				{
					Key += TEXT(":") + Comp->GetName();
				}
				BlockerCounts.FindOrAdd(Key)++;
				break;
			}
		}
	}
	UE_LOG(LogRouteProbe, Display, TEXT("ROUTEPROBE grid %dx%d blocked=%d free=%d"),
		NX, NY, BlockedCells, NX * NY - BlockedCells);
	// Top blockers for the inventory report.
	TArray<TPair<FString, int32>> Sorted = BlockerCounts.Array();
	Sorted.Sort([](const TPair<FString, int32>& A, const TPair<FString, int32>& B)
		{ return A.Value > B.Value; });
	for (int32 i = 0; i < FMath::Min(15, Sorted.Num()); ++i)
	{
		UE_LOG(LogRouteProbe, Display, TEXT("ROUTEPROBE blocker %s cells=%d"),
			*Sorted[i].Key, Sorted[i].Value);
	}

	// Ring waypoints: street -> SW -> west yard -> NW gate ->
	// backyard -> stable front -> east yard -> SE -> street.
	const TArray<TPair<FString, FVector2D>> Ring = {
		{ TEXT("street"), FVector2D(0.0f, -1100.0f) },
		{ TEXT("hotel-front"), FVector2D(-1100.0f, -700.0f) },
		{ TEXT("southwest"), FVector2D(-2300.0f, -1100.0f) },
		{ TEXT("west-yard"), FVector2D(-2300.0f, 700.0f) },
		{ TEXT("nw-gate"), FVector2D(-2300.0f, 2300.0f) },
		{ TEXT("backyard"), FVector2D(0.0f, 2325.0f) },
		{ TEXT("alley"), FVector2D(0.0f, 1200.0f) },
		{ TEXT("street-east"), FVector2D(900.0f, -1100.0f) },
		{ TEXT("southeast"), FVector2D(2150.0f, -1100.0f) },
		{ TEXT("house-front"), FVector2D(1150.0f, -700.0f) },
		{ TEXT("east-yard"), FVector2D(2300.0f, 700.0f) },
		{ TEXT("east-gate"), FVector2D(2300.0f, 1650.0f) },
		{ TEXT("stable-front"), FVector2D(2050.0f, 1737.0f) },
	};
	SegmentsTotal = Ring.Num();

	auto NearestFree = [&](const FVector2D& P, int32& OutIX, int32& OutIY) -> bool
	{
		int32 CX, CY;
		WorldToCell(P, CX, CY);
		for (int32 R = 0; R < 20; ++R)
		{
			for (int32 DY = -R; DY <= R; ++DY)
			{
				for (int32 DX = -R; DX <= R; ++DX)
				{
					const int32 IX = CX + DX, IY = CY + DY;
					if (IX < 0 || IY < 0 || IX >= NX || IY >= NY) { continue; }
					if (!Blocked[IY * NX + IX]) { OutIX = IX; OutIY = IY; return true; }
				}
			}
		}
		return false;
	};

	TArray<FVector2D> FullPath;
	bool bAllOk = true;
	for (int32 S = 0; S < Ring.Num(); ++S)
	{
		const auto& From = Ring[S];
		const auto& To = Ring[(S + 1) % Ring.Num()];
		int32 SX, SY, TX, TY;
		if (!NearestFree(From.Value, SX, SY) || !NearestFree(To.Value, TX, TY))
		{
			UE_LOG(LogRouteProbe, Error, TEXT("ROUTEPROBE segment %s->%s waypoint buried"),
				*From.Key, *To.Key);
			bAllOk = false;
			continue;
		}
		// Dijkstra with clearance preference: cells touching a
		// blocked cell cost extra, so the route hugs corridor
		// centres instead of gate posts / tower legs.
		TArray<int32> Prev;
		Prev.Init(-2, NX * NY);
		TArray<int32> Cost;
		Cost.Init(INT_MAX, NX * NY);
		using FNode = TPair<int32, int32>; // cost, index
		TArray<FNode> Heap;
		const int32 Start = SY * NX + SX;
		const int32 Target = TY * NX + TX;
		Cost[Start] = 0;
		Prev[Start] = -1;
		Heap.HeapPush(FNode(0, Start));
		while (!Heap.IsEmpty())
		{
			FNode CurNode;
			Heap.HeapPop(CurNode);
			const int32 Cur = CurNode.Value;
			if (CurNode.Key > Cost[Cur]) { continue; }
			if (Cur == Target) { break; }
			const int32 CX = Cur % NX, CY = Cur / NX;
			const int32 Dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
			for (const auto& D : Dirs)
			{
				const int32 IX = CX + D[0], IY = CY + D[1];
				if (IX < 0 || IY < 0 || IX >= NX || IY >= NY) { continue; }
				const int32 NIdx = IY * NX + IX;
				if (Blocked[NIdx]) { continue; }
				int32 Step = 1;
				for (const auto& ND : Dirs)
				{
					const int32 JX = IX + ND[0], JY = IY + ND[1];
					if (JX >= 0 && JY >= 0 && JX < NX && JY < NY
						&& Blocked[JY * NX + JX])
					{
						Step += 6;
					}
				}
				const int32 NewCost = Cost[Cur] + Step;
				if (NewCost < Cost[NIdx])
				{
					Cost[NIdx] = NewCost;
					Prev[NIdx] = Cur;
					Heap.HeapPush(FNode(NewCost, NIdx));
				}
			}
		}
		if (Prev[Target] == -2)
		{
			UE_LOG(LogRouteProbe, Error, TEXT("ROUTEPROBE segment %s->%s BLOCKED"),
				*From.Key, *To.Key);
			bAllOk = false;
			continue;
		}
		TArray<FVector2D> Seg;
		for (int32 Cur = Target; Cur != -1; Cur = Prev[Cur])
		{
			Seg.Add(CellCentre(Cur % NX, Cur / NX));
		}
		Algo::Reverse(Seg);
		++SegmentsOk;
		UE_LOG(LogRouteProbe, Display,
			TEXT("ROUTEPROBE segment %s->%s ok cells=%d len=%.0f"),
			*From.Key, *To.Key, Seg.Num(), Seg.Num() * Cell);
		// Append smoothed (every 3rd cell) to walk path.
		for (int32 i = (FullPath.Num() ? 1 : 0); i < Seg.Num(); i += 1)
		{
			FullPath.Add(Seg[i]);
		}
		FullPath.Add(Seg.Last());
	}
	bGridConnected = bAllOk;

	// Export grid + path for the route map.
	FString Json = FString::Printf(
		TEXT("{\"nx\":%d,\"ny\":%d,\"cell\":%.0f,\"minX\":%.0f,\"minY\":%.0f,\"clearance\":%.0f,\"blocked\":\""),
		NX, NY, Cell, MinX, MinY, ClearanceRadius);
	for (int32 IY = 0; IY < NY; ++IY)
	{
		for (int32 IX = 0; IX < NX; ++IX)
		{
			Json += Blocked[IY * NX + IX] ? TEXT("1") : TEXT("0");
		}
	}
	Json += TEXT("\",\"path\":[");
	for (int32 i = 0; i < FullPath.Num(); ++i)
	{
		Json += FString::Printf(TEXT("%s[%.0f,%.0f]"), i ? TEXT(",") : TEXT(""),
			FullPath[i].X, FullPath[i].Y);
	}
	Json += TEXT("],\"waypoints\":[");
	for (int32 i = 0; i < Ring.Num(); ++i)
	{
		Json += FString::Printf(TEXT("%s[\"%s\",%.0f,%.0f]"), i ? TEXT(",") : TEXT(""),
			*Ring[i].Key, Ring[i].Value.X, Ring[i].Value.Y);
	}
	Json += TEXT("]}");
	const FString OutPath = FPaths::ProjectSavedDir() / TEXT("RouteProbe/grid.json");
	FFileHelper::SaveStringToFile(Json, *OutPath);
	UE_LOG(LogRouteProbe, Display, TEXT("ROUTEPROBE grid exported %s pathPoints=%d connected=%d"),
		*OutPath, FullPath.Num(), bGridConnected ? 1 : 0);

	if (!bGridConnected || FullPath.Num() < 2)
	{
		Finish(false, TEXT("ring not connected at 160cm width"));
		return;
	}

	// Spawn the walker: 5-stack Walk (largest capsule 58.8cm radius).
	PathPoints = FullPath;
	PathIndex = 1;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareEnemyActor* Enemy = World->SpawnActor<ANightmareEnemyActor>(
		ANightmareEnemyActor::StaticClass(),
		FVector(PathPoints[0].X, PathPoints[0].Y, 190.0f),
		FRotator::ZeroRotator, Params);
	if (!Enemy)
	{
		Finish(false, TEXT("walker spawn failed"));
		return;
	}
	FNightmareEnemyStats Stats;
	Stats.MoveSpeed = 520.0f;
	Stats.AttackPower = 10.0f;
	Enemy->ApplyStats(Stats);
	Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
	Enemy->SetDebuffStacks(ANightmareEnemyActor::MaxDebuffStacks);
	Enemy->SetMoveMode(ENightmareEnemyMoveMode::Wander);
	Enemy->SetWanderSpeedScale(0.55f); // controlled pace; width is the test
	Enemy->SetTimeUntilRetarget(10000.0f);
	Walker = Enemy;
	Phase = 1;
	WaypointTime = 0.0f;
	UE_LOG(LogRouteProbe, Display,
		TEXT("ROUTEPROBE walk begin start=(%.0f,%.0f) points=%d speed=%.0f"),
		PathPoints[0].X, PathPoints[0].Y, PathPoints.Num(),
		Enemy->GetEffectiveMoveSpeedPublic());
}

void UNightmareRouteProbeSubsystem::Tick(float DeltaTime)
{
	if (!bActive) { return; }
	Elapsed += DeltaTime;
	if (Phase == 0)
	{
		// Let art/props spawn and physics settle.
		if (Elapsed > 4.0f)
		{
			RunGridAndSpawnWalker();
		}
		return;
	}
	if (Phase != 1) { return; }

	ANightmareEnemyActor* Enemy = Walker.Get();
	if (!Enemy)
	{
		Finish(false, TEXT("walker despawned mid-route"));
		return;
	}
	WaypointTime += DeltaTime;
	LogTimer += DeltaTime;
	const FVector Loc = Enemy->GetActorLocation();
	const FVector2D Target = PathPoints[PathIndex];
	const FVector2D ToTarget = Target - FVector2D(Loc.X, Loc.Y);
	if (ToTarget.Size() < 55.0f)
	{
		UE_LOG(LogRouteProbe, Display,
			TEXT("ROUTEPROBE waypoint %d/%d reached loc=(%.0f,%.0f) t=%.1f"),
			PathIndex, PathPoints.Num() - 1, Loc.X, Loc.Y, WaypointTime);
		++PathIndex;
		WaypointTime = 0.0f;
		if (PathIndex >= PathPoints.Num())
		{
			Finish(true, FString::Printf(TEXT("enemy walked full ring elapsed=%.0fs"), Elapsed));
			return;
		}
	}
	else if (WaypointTime > 20.0f)
	{
		// Diagnose: what overlaps the walker capsule here?
		TArray<FOverlapResult> Ov;
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_WorldStatic);
		Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
		Obj.AddObjectTypesToQuery(ECC_PhysicsBody);
		GetWorld()->OverlapMultiByObjectType(Ov, Loc, FQuat::Identity, Obj,
			FCollisionShape::MakeSphere(90.0f),
			FCollisionQueryParams(SCENE_QUERY_STAT(RouteProbeStuck), false));
		{
			FHitResult SweepHit;
			FCollisionQueryParams SP(SCENE_QUERY_STAT(RouteProbeSweep), false, Enemy);
			const bool bHit = GetWorld()->SweepSingleByChannel(SweepHit, Loc,
				Loc + FVector(0.0f, 300.0f, 0.0f), FQuat::Identity,
				ECC_WorldDynamic,
				FCollisionShape::MakeCapsule(58.8f, 105.8f), SP);
			UE_LOG(LogRouteProbe, Display,
				TEXT("ROUTEPROBE stuck-sweep hit=%d actor=%s comp=%s at=(%.0f,%.0f,%.0f) normal=(%.2f,%.2f,%.2f)"),
				bHit ? 1 : 0,
				SweepHit.GetActor() ? *SweepHit.GetActor()->GetClass()->GetName() : TEXT("none"),
				SweepHit.GetComponent() ? *SweepHit.GetComponent()->GetName() : TEXT("none"),
				SweepHit.ImpactPoint.X, SweepHit.ImpactPoint.Y, SweepHit.ImpactPoint.Z,
				SweepHit.ImpactNormal.X, SweepHit.ImpactNormal.Y, SweepHit.ImpactNormal.Z);
		}
		for (const FOverlapResult& O : Ov)
		{
			if (AActor* A = O.GetActor())
			{
				const FVector AL = A->GetActorLocation();
				UE_LOG(LogRouteProbe, Display,
					TEXT("ROUTEPROBE stuck-overlap %s:%s at=(%.0f,%.0f,%.0f)"),
					*A->GetClass()->GetName(),
					O.GetComponent() ? *O.GetComponent()->GetName() : TEXT("?"),
					AL.X, AL.Y, AL.Z);
			}
		}
		Finish(false, FString::Printf(
			TEXT("walker stuck waypoint %d loc=(%.0f,%.0f) target=(%.0f,%.0f)"),
			PathIndex, Loc.X, Loc.Y, Target.X, Target.Y));
		return;
	}
	Enemy->SetWanderDirection(FVector(ToTarget.X, ToTarget.Y, 0.0f));
	Enemy->SetTimeUntilRetarget(10000.0f);
	if (LogTimer > 5.0f)
	{
		LogTimer = 0.0f;
		UE_LOG(LogRouteProbe, Display,
			TEXT("ROUTEPROBE walk pos=(%.0f,%.0f) waypoint=%d/%d"),
			Loc.X, Loc.Y, PathIndex, PathPoints.Num() - 1);
	}
	if (Elapsed > 240.0f)
	{
		Finish(false, TEXT("walk timeout 240s"));
	}
}
