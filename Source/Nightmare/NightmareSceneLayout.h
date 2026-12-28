// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/**
 * Single source of truth for the western-town play space.
 *
 * Two enterable timber buildings stand on the north side facing south
 * (-Y) onto a dirt main street and an open clearing where the player
 * spawns; behind them (north) is a fenced backyard strip with the
 * water tower, well, woodpile, laundry, vegetable garden and stable
 * shed. A split-rail fence, dense rocks / cactus / scrub and an
 * invisible blocking wall ring the whole space. The venue was doubled
 * in area on 2026-12-23 (user decision) so the Hotel can stand at its
 * native 1.0 scale with a real backyard: 54x44m = 2376m2, vs the
 * previous compact 40x30m = 1200m2 (1.98x area).
 *
 * Pure constants + deterministic scatter: no World required, so the
 * layout contract is covered by Nightmare.SceneLayout specs and the
 * art subsystem, dev game mode and spawners all read the same numbers.
 * All units are centimetres; ground top is Z=100 (the old lot pad
 * height, kept so pawn / pickup heights do not change).
 */
namespace NightmareSceneLayout
{
// ---- Ground / boundary -------------------------------------------------
inline constexpr float GroundZ = 100.0f;
/** Playable rectangle: X in [-2700, 2700], Y in [-1900, 2500] (54x44 m).
 * The extra depth is mostly north of the buildings: the backyard. */
inline constexpr float PlayHalfExtentX = 2700.0f;
inline constexpr float PlayMinY = -1900.0f;
inline constexpr float PlayMaxY = 2500.0f;
/** Backyard strip: north of this Y, behind both buildings. The
 * backyard fence runs on this line (with gate gaps); facilities and
 * the backyard item zone live between it and the north fence. */
inline constexpr float BackyardMinY = 1650.0f;
/** Invisible boundary wall: taller than jump apex (~250) + capsule. */
inline constexpr float BoundaryWallHeight = 700.0f;
inline constexpr float BoundaryWallThickness = 60.0f;

// ---- Buildings (facades face south, -Y; yaw 0 for the Fab pack) --------
/** Large building: BP_B_Hotel, the biggest building in the pack
 * (GeneralStore, then the procedural fallback, if it is absent). */
inline const FVector LargeBuildingCentre(-1100.0f, 750.0f, GroundZ);
/** Measured Fab footprints (2026-12-22, Scripts/measure_buildings.py
 * spawn bounds): Hotel 1700x1689x1303cm (287m2, 225 components,
 * ground-floor double door), GeneralStore 1203x1465cm (176m2),
 * Storage 1200x1058cm, CommonHouse1 1411x859cm. Full-pack
 * re-measurement 2026-12-23 (all 9 BP_B_* buildings, spawn bounds):
 * Hotel is still the largest footprint; unmigrated Church
 * 1629x1657x2053cm (94% footprint, taller tower), Saloon
 * 1700x1496x1303cm (89%), Sheriff 1320x1865cm (86%), Bank
 * 1400x1089cm, CommonHouse2 1411x858cm -- none bigger than Hotel
 * at equal scale. It used to be shrunk to 0.86 to fit the compact
 * 40x30m fence; since the 2026-12-23 venue doubling it stands at
 * native 1.0 scale (user decision: bigger house, bigger yard, no
 * shrink), so its 220cm doors keep full clear height over the 176cm
 * capsule. Footprint X[-1950,-250], Y[-94,1594]: facade on the
 * boardwalk, back wall ~900cm south of the north fence with the
 * backyard strip behind it. The art subsystem aligns the Fab actor's
 * bounds centre onto LargeBuildingCentre, so these are the in-world
 * extents; the unscaled GeneralStore fallback (1203x1465cm) fits the
 * same centre. */
inline constexpr float LargeBuildingScale = 1.0f;
inline constexpr float LargeBuildingWidth = 1700.0f;  // X, native
inline constexpr float LargeBuildingDepth = 1689.0f;  // Y, native
inline constexpr float LargeBuildingWallHeight = 560.0f;
inline constexpr float LargeDoorWidth = 200.0f;

/** Small building: BP_B_CommonHouse1 (Storage, then fallback). */
inline const FVector SmallBuildingCentre(1150.0f, 700.0f, GroundZ);
/* Measured Fab footprint (half-extents 706x429cm): wider and taller
 * than the store, shallower front-to-back. */
inline constexpr float SmallBuildingWidth = 1410.0f;
inline constexpr float SmallBuildingDepth = 860.0f;
inline constexpr float SmallBuildingWallHeight = 360.0f;
inline constexpr float SmallDoorWidth = 130.0f;

/** Doorway clear height in the procedural fallback (lintel above). */
inline constexpr float DoorClearHeight = 260.0f;

// ---- Spawn / street -----------------------------------------------------
/** Player spawn: open clearing / dirt street in front of both doors. */
inline const FVector PlayerSpawn(0.0f, -950.0f, 220.0f);
/** Dirt main street strip (visual), running east-west. */
inline constexpr float StreetCentreY = -800.0f;
inline constexpr float StreetWidthY = 800.0f;
/** Boardwalk strip along the facades (visual + shallow step). */
inline constexpr float BoardwalkCentreY = -200.0f;
inline constexpr float BoardwalkWidthY = 280.0f;

// ---- Spawner fit (kept inside the fence, out of the buildings) ---------
inline const FVector EnemySpawnerOrigin(0.0f, 300.0f, GroundZ);
/** Edge-band rectangle X[-2400,2400], Y[-1600,2200]: enemies now also
 * come over the backyard (north band Y[1900,2200]) and down both side
 * yards, not just from the south clearing. The band clears both
 * building footprints (west band ends -2100 < hotel west -1950; east
 * band starts 2100 > house east 1855; north band starts 1900 > hotel
 * back 1594), so nothing spawns inside a building. */
inline constexpr float EnemyPlayHalfExtentX = 2400.0f;
inline constexpr float EnemyPlayHalfExtentY = 1900.0f;
inline constexpr float EnemyEdgeBandWidth = 300.0f;
inline const FVector ItemSpawnerOrigin(0.0f, -800.0f, 150.0f);
/** Legacy disc radius, kept for the spawner actor property only.
 * Placement uses RollItemSpawnLocation below: the old 11m disc in
 * front of the spawn packed up to 12 pickups (plus the +6 event
 * drop) into one cluster the user flagged in PIE (2026-12-23). */
inline constexpr float ItemSpawnRadius = 550.0f;
/** Minimum separation between live pickups (glow diameter is 640). */
inline constexpr float ItemMinSeparation = 600.0f;
/** Absolute hover height: 110cm over the ground, labels clear the
 * ~189cm door lintels indoors. */
inline constexpr float ItemHoverZ = GroundZ + 110.0f;
/** Hotel second-floor hover: floor slab ~350cm over ground + 110 hover.
 * The spawner snaps this to the real floor surface by trace, so the
 * constant only needs to be in the right storey band. Items never
 * appeared on 2F before: every zone returned ItemHoverZ
 * (2026-12-25 user report). */
inline constexpr float ItemSecondFloorHoverZ = GroundZ + 350.0f + 110.0f;

// ---- Helpers ------------------------------------------------------------
inline bool IsInsidePlayArea(const FVector2D& P, float Margin = 0.0f)
{
	return FMath::Abs(P.X) <= PlayHalfExtentX - Margin
		&& P.Y >= PlayMinY + Margin && P.Y <= PlayMaxY - Margin;
}

/** Axis-aligned footprint rectangle (min, max) for a building centre. */
inline void BuildingRect(const FVector& Centre, float Width, float Depth,
	FVector2D& OutMin, FVector2D& OutMax)
{
	OutMin = FVector2D(Centre.X - Width * 0.5f, Centre.Y - Depth * 0.5f);
	OutMax = FVector2D(Centre.X + Width * 0.5f, Centre.Y + Depth * 0.5f);
}

inline bool IsInRect(const FVector2D& P, const FVector2D& Min, const FVector2D& Max)
{
	return P.X >= Min.X && P.X <= Max.X && P.Y >= Min.Y && P.Y <= Max.Y;
}

/**
 * Front-wall segments for the procedural fallback, as (centre offset X,
 * width) pairs relative to the building centre. The two segments leave
 * exactly DoorWidth open in the middle: the doorway is never sealed.
 */
inline void FrontWallSegments(float BuildingWidth, float DoorWidth,
	float& OutLeftCentreOffset, float& OutLeftWidth,
	float& OutRightCentreOffset, float& OutRightWidth)
{
	const float SegmentWidth = (BuildingWidth - DoorWidth) * 0.5f;
	OutLeftWidth = SegmentWidth;
	OutRightWidth = SegmentWidth;
	OutLeftCentreOffset = -(DoorWidth * 0.5f + SegmentWidth * 0.5f);
	OutRightCentreOffset = DoorWidth * 0.5f + SegmentWidth * 0.5f;
}

// ---- Deterministic nature scatter --------------------------------------
enum class EScatterKind : uint8
{
	Rock,
	Cactus,
	Bush,
	DeadTree,
	HayBall,
};

struct FScatterPoint
{
	FVector2D Location;
	EScatterKind Kind;
	float Scale;
	float Yaw;
	/** Large kinds block the capsule; scrub / small rocks are visual. */
	bool bBlocking;
};

/**
 * Dense rocks / cactus / scrub: a thick band just inside the fence,
 * corner and side-yard clusters, and a silhouette ring just outside
 * the fence. The clearing, street, boardwalk, door paths and both
 * building footprints stay clear. Deterministic (fixed seed) so PIE,
 * captures and specs see the same layout.
 */
inline TArray<FScatterPoint> BuildScatter()
{
	FRandomStream Stream(20261222);
	TArray<FScatterPoint> Points;

	auto IsClearOfPlaySpace = [](const FVector2D& P) -> bool
	{
		// Open clearing + street + boardwalk in front of the doors.
		if (IsInRect(P, FVector2D(-2200.0f, -1600.0f), FVector2D(2200.0f, 150.0f)))
		{
			return false;
		}
		// Backyard facilities strip stays clear of nature scatter.
		if (IsInRect(P, FVector2D(-2550.0f, BackyardMinY - 30.0f),
				FVector2D(2550.0f, PlayMaxY)))
		{
			return false;
		}
		FVector2D Min, Max;
		BuildingRect(LargeBuildingCentre, LargeBuildingWidth + 260.0f,
			LargeBuildingDepth + 260.0f, Min, Max);
		if (IsInRect(P, Min, Max))
		{
			return false;
		}
		BuildingRect(SmallBuildingCentre, SmallBuildingWidth + 260.0f,
			SmallBuildingDepth + 260.0f, Min, Max);
		if (IsInRect(P, Min, Max))
		{
			return false;
		}
		// Door paths: from each facade south to the street.
		if (FMath::Abs(P.X - LargeBuildingCentre.X) < 190.0f && P.Y < 200.0f)
		{
			return false;
		}
		if (FMath::Abs(P.X - SmallBuildingCentre.X) < 190.0f && P.Y < 400.0f)
		{
			return false;
		}
		// Alley path between the buildings, street to backyard gate.
		if (P.X > -320.0f && P.X < 520.0f && P.Y > -400.0f && P.Y < BackyardMinY + 200.0f)
		{
			return false;
		}
		return true;
	};

	auto AddPoint = [&](const FVector2D& P, bool bOutsideFence)
	{
		if (!bOutsideFence && !IsClearOfPlaySpace(P))
		{
			return;
		}
		const float Roll = Stream.FRand();
		FScatterPoint Point;
		Point.Location = P;
		Point.Yaw = Stream.FRandRange(0.0f, 360.0f);
		if (Roll < 0.34f)
		{
			Point.Kind = EScatterKind::Rock;
			Point.Scale = Stream.FRandRange(0.35f, 0.9f);
			Point.bBlocking = Point.Scale > 0.62f;
		}
		else if (Roll < 0.58f)
		{
			Point.Kind = EScatterKind::Cactus;
			Point.Scale = Stream.FRandRange(0.55f, 1.15f);
			Point.bBlocking = true;
		}
		else if (Roll < 0.86f)
		{
			Point.Kind = EScatterKind::Bush;
			Point.Scale = Stream.FRandRange(0.7f, 1.4f);
			Point.bBlocking = false;
		}
		else if (Roll < 0.94f)
		{
			Point.Kind = EScatterKind::DeadTree;
			Point.Scale = Stream.FRandRange(0.6f, 1.0f);
			Point.bBlocking = true;
		}
		else
		{
			Point.Kind = EScatterKind::HayBall;
			Point.Scale = Stream.FRandRange(0.8f, 1.2f);
			Point.bBlocking = false;
		}
		// Ground-enemy ring route (user 2026-12-28): keep a
		// no-stuck-width lane up both side yards. Blocking scatter
		// (rock/cactus/dead tree) inside the lane bands is dropped;
		// non-blocking scrub/hay stays, so the yards keep their
		// dressing outside the lane. Lane centres X=+/-2150, band
		// covers object radius + 80cm route clearance.
		const bool bInRouteLane =
			FMath::Abs(FMath::Abs(P.X) - 2150.0f) < 330.0f
			&& P.Y > -1300.0f && P.Y < 1800.0f;
		if (bInRouteLane && Point.bBlocking && !bOutsideFence)
		{
			return;
		}
		Points.Add(Point);
	};

	// Thick band just inside the fence line (inset 90-320cm).
	for (float X = -PlayHalfExtentX + 140.0f; X <= PlayHalfExtentX - 140.0f; X += 210.0f)
	{
		AddPoint(FVector2D(X + Stream.FRandRange(-55.0f, 55.0f),
			PlayMinY + Stream.FRandRange(95.0f, 300.0f)), false);
		AddPoint(FVector2D(X + Stream.FRandRange(-55.0f, 55.0f),
			PlayMaxY - Stream.FRandRange(95.0f, 300.0f)), false);
	}
	for (float Y = PlayMinY + 320.0f; Y <= PlayMaxY - 320.0f; Y += 210.0f)
	{
		AddPoint(FVector2D(-PlayHalfExtentX + Stream.FRandRange(95.0f, 300.0f),
			Y + Stream.FRandRange(-55.0f, 55.0f)), false);
		AddPoint(FVector2D(PlayHalfExtentX - Stream.FRandRange(95.0f, 300.0f),
			Y + Stream.FRandRange(-55.0f, 55.0f)), false);
	}

	// Side-yard / corner clusters between the buildings and the fence.
	const FVector2D ClusterCentres[] = {
		FVector2D(-2350.0f, 650.0f), FVector2D(2350.0f, 600.0f),
		FVector2D(-2350.0f, -1450.0f), FVector2D(2350.0f, -1450.0f),
		FVector2D(-2350.0f, 1350.0f), FVector2D(2350.0f, 1300.0f),
		FVector2D(-600.0f, -1720.0f), FVector2D(700.0f, -1720.0f),
	};
	for (const FVector2D& Centre : ClusterCentres)
	{
		for (int32 i = 0; i < 7; ++i)
		{
			AddPoint(Centre + FVector2D(Stream.FRandRange(-190.0f, 190.0f),
				Stream.FRandRange(-190.0f, 190.0f)), false);
		}
	}

	// Silhouette ring just outside the fence (visible, never reachable).
	for (float X = -PlayHalfExtentX - 250.0f; X <= PlayHalfExtentX + 250.0f; X += 330.0f)
	{
		AddPoint(FVector2D(X + Stream.FRandRange(-80.0f, 80.0f),
			PlayMinY - Stream.FRandRange(260.0f, 620.0f)), true);
		AddPoint(FVector2D(X + Stream.FRandRange(-80.0f, 80.0f),
			PlayMaxY + Stream.FRandRange(260.0f, 620.0f)), true);
	}
	for (float Y = PlayMinY - 250.0f; Y <= PlayMaxY + 250.0f; Y += 330.0f)
	{
		AddPoint(FVector2D(-PlayHalfExtentX - Stream.FRandRange(260.0f, 620.0f),
			Y + Stream.FRandRange(-80.0f, 80.0f)), true);
		AddPoint(FVector2D(PlayHalfExtentX + Stream.FRandRange(260.0f, 620.0f),
			Y + Stream.FRandRange(-80.0f, 80.0f)), true);
	}

	return Points;
}

// ---- Pickup placement (dispersed, zoned) --------------------------------
inline bool IsInsideBuildingFootprint(const FVector2D& P, float Margin = 0.0f)
{
	FVector2D Min, Max;
	BuildingRect(LargeBuildingCentre, LargeBuildingWidth + Margin * 2.0f,
		LargeBuildingDepth + Margin * 2.0f, Min, Max);
	if (IsInRect(P, Min, Max))
	{
		return true;
	}
	BuildingRect(SmallBuildingCentre, SmallBuildingWidth + Margin * 2.0f,
		SmallBuildingDepth + Margin * 2.0f, Min, Max);
	return IsInRect(P, Min, Max);
}

/**
 * Dispersed pickup placement across the whole fenced space instead of
 * the old 11m disc in front of the spawn. Weighted zones: street /
 * clearing, boardwalk frontage, both building interiors, side yards
 * and the backyard facilities strip.
 * Indoor rolls only start once 16 pickups are alive and cap
 * at 12 indoors (doubled twice with item density), so items never
 * all lock inside (companion indoor pathing is unverified).
 * Candidates must clear ItemMinSeparation from live pickups and
 * stay 450cm from the player spawn; if no candidate in 128 tries
 * clears it (40 live pickups crowd the 6m separation), the
 * farthest-from-neighbours candidate wins (event drops roll sequentially, each new pickup
 * joins Existing, so a burst spreads instead of stringing).
 */
inline FVector RollItemSpawnLocation(FRandomStream& Stream,
	const TArray<FVector2D>& Existing, int32 IndoorAlive, int32 AliveTotal,
	int32 SecondFloorAlive = 0)
{
	struct FZone { FVector2D Min; FVector2D Max; float Weight; bool bIndoor; float HoverZ; };
	const bool bIndoorAllowed = AliveTotal >= 16 && IndoorAlive < 12;
	// Guarantee: once the indoor phase starts, if no 2F item is alive
	// the next roll is forced upstairs (weight alone could starve 2F
	// for a whole round by chance).
	const bool bForceSecondFloor = bIndoorAllowed && SecondFloorAlive == 0;
	const FZone Zones[] = {
		// Street / clearing (outdoor main area).
		{ FVector2D(-2350.0f, -1750.0f), FVector2D(2350.0f, -450.0f), 35.0f, false, ItemHoverZ },
		// Boardwalk / facade frontage.
		{ FVector2D(-2350.0f, -400.0f), FVector2D(2350.0f, 200.0f), 12.0f, false, ItemHoverZ },
		// Large building interior (native-scale Hotel footprint).
		{ FVector2D(-1750.0f, 150.0f), FVector2D(-450.0f, 1400.0f), 14.0f, true, ItemHoverZ },
		// Hotel second floor (same footprint, upper storey).
		{ FVector2D(-1750.0f, 150.0f), FVector2D(-450.0f, 1400.0f), 10.0f, true, ItemSecondFloorHoverZ },
		// Small building interior.
		{ FVector2D(650.0f, 450.0f), FVector2D(1650.0f, 950.0f), 12.0f, true, ItemHoverZ },
		// Side yards / alley.
		{ FVector2D(-2500.0f, 200.0f), FVector2D(2500.0f, 1600.0f), 8.0f, false, ItemHoverZ },
		// Backyard facilities strip.
		{ FVector2D(-2400.0f, 1750.0f), FVector2D(2400.0f, 2350.0f), 15.0f, false, ItemHoverZ },
	};
	float TotalWeight = 0.0f;
	for (const FZone& Zone : Zones)
	{
		if (bForceSecondFloor)
		{
			if (Zone.HoverZ > ItemHoverZ + 50.0f) { TotalWeight += Zone.Weight; }
		}
		else if (!Zone.bIndoor || bIndoorAllowed)
		{
			TotalWeight += Zone.Weight;
		}
	}

	static const TArray<FScatterPoint> Scatter = BuildScatter();
	const FVector2D SpawnXY(PlayerSpawn.X, PlayerSpawn.Y);
	FVector2D Best(0.0f, -1400.0f);
	float BestZ = ItemHoverZ;
	float BestScore = -1.0f;
	for (int32 Try = 0; Try < 128; ++Try)
	{
		float Roll = Stream.FRandRange(0.0f, TotalWeight);
		const FZone* Picked = &Zones[0];
		for (const FZone& Zone : Zones)
		{
			if (bForceSecondFloor && Zone.HoverZ <= ItemHoverZ + 50.0f)
			{
				continue;
			}
			if (Zone.bIndoor && !bIndoorAllowed)
			{
				continue;
			}
			Roll -= Zone.Weight;
			if (Roll <= 0.0f)
			{
				Picked = &Zone;
				break;
			}
		}
		const FVector2D P(
			Stream.FRandRange(Picked->Min.X, Picked->Max.X),
			Stream.FRandRange(Picked->Min.Y, Picked->Max.Y));
		if (!IsInsidePlayArea(P, 150.0f))
		{
			continue;
		}
		if (!Picked->bIndoor && IsInsideBuildingFootprint(P, 80.0f))
		{
			continue;
		}
		// Keep both doorways themselves clear.
		if (P.Y > -350.0f && P.Y < 450.0f
			&& (FMath::Abs(P.X - LargeBuildingCentre.X) < 150.0f
				|| FMath::Abs(P.X - SmallBuildingCentre.X) < 150.0f))
		{
			continue;
		}
		bool bBlockedByScatter = false;
		for (const FScatterPoint& Point : Scatter)
		{
			if (Point.bBlocking && IsInsidePlayArea(Point.Location)
				&& FVector2D::Distance(P, Point.Location) < 130.0f)
			{
				bBlockedByScatter = true;
				break;
			}
		}
		if (bBlockedByScatter)
		{
			continue;
		}
		float Nearest = FVector2D::Distance(P, SpawnXY);
		for (const FVector2D& Other : Existing)
		{
			Nearest = FMath::Min(Nearest, FVector2D::Distance(P, Other));
		}
		if (Nearest >= ItemMinSeparation
			&& FVector2D::Distance(P, SpawnXY) >= 450.0f)
		{
			return FVector(P.X, P.Y, Picked->HoverZ);
		}
		if (Nearest > BestScore)
		{
			BestScore = Nearest;
			Best = P;
			BestZ = Picked->HoverZ;
		}
	}
	return FVector(Best.X, Best.Y, BestZ);
}
} // namespace NightmareSceneLayout
