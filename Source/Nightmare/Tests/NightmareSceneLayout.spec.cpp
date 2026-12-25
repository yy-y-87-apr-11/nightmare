// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareSceneLayout.h"

namespace Layout = NightmareSceneLayout;

BEGIN_DEFINE_SPEC(FNightmareSceneLayoutSpec,
	"Nightmare.SceneLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareSceneLayoutSpec)

void FNightmareSceneLayoutSpec::Define()
{
	Describe("Doubled bounded play area with backyard", [this]()
	{
		It("is double the compact venue area, still bounded", [this]()
		{
			// Compact venue was 40x30m = 1200m2; the 2026-12-23
			// doubling (Hotel at native 1.0 + backyard) targets ~2x
			// area, far below the old unbounded desert scene
			// (background buildings to +/-3800, mesa rocks to +/-7400).
			const float AreaM2 = Layout::PlayHalfExtentX * 2.0f
				* (Layout::PlayMaxY - Layout::PlayMinY) / 10000.0f;
			TestTrue(TEXT("area about double 1200m2"),
				AreaM2 >= 2200.0f && AreaM2 <= 2600.0f);
			TestTrue(TEXT("width <= 56m"),
				Layout::PlayHalfExtentX * 2.0f <= 5600.0f);
			TestTrue(TEXT("depth <= 46m"),
				Layout::PlayMaxY - Layout::PlayMinY <= 4600.0f);
			// Backyard strip behind the Hotel back wall.
			TestTrue(TEXT("backyard strip at least 800cm deep"),
				Layout::PlayMaxY - Layout::BackyardMinY >= 800.0f);
			TestTrue(TEXT("backyard fence behind hotel back wall"),
				Layout::BackyardMinY > Layout::LargeBuildingCentre.Y
					+ Layout::LargeBuildingDepth * 0.5f);
		});

		It("boundary wall defeats jump apex plus capsule", [this]()
		{
			// JumpZVelocity 700 under 980 gravity peaks near 250cm;
			// capsule half height is 88cm.
			TestTrue(TEXT("wall taller than jump + capsule"),
				Layout::BoundaryWallHeight > 250.0f + 176.0f);
		});
	});

	Describe("Two buildings, spawn in the clearing", [this]()
	{
		It("measured Fab footprints fit inside the fence", [this]()
		{
			FVector2D Min, Max;
			Layout::BuildingRect(Layout::LargeBuildingCentre,
				Layout::LargeBuildingWidth, Layout::LargeBuildingDepth, Min, Max);
			TestTrue(TEXT("large min inside"), Layout::IsInsidePlayArea(Min, 40.0f));
			TestTrue(TEXT("large max inside"), Layout::IsInsidePlayArea(Max, 40.0f));

			Layout::BuildingRect(Layout::SmallBuildingCentre,
				Layout::SmallBuildingWidth, Layout::SmallBuildingDepth, Min, Max);
			TestTrue(TEXT("small min inside"), Layout::IsInsidePlayArea(Min, 150.0f));
			TestTrue(TEXT("small max inside"), Layout::IsInsidePlayArea(Max, 150.0f));
		});

		It("buildings do not overlap and leave an alley", [this]()
		{
			const float LargeEast = Layout::LargeBuildingCentre.X
				+ Layout::LargeBuildingWidth * 0.5f;
			const float SmallWest = Layout::SmallBuildingCentre.X
				- Layout::SmallBuildingWidth * 0.5f;
			TestTrue(TEXT("alley at least 300cm wide"), SmallWest - LargeEast >= 300.0f);
			TestEqual(TEXT("hotel at native scale"),
				Layout::LargeBuildingScale, 1.0f);
			// Measured Fab reality: the hotel (1700x1689cm at native
			// 1.0 scale) is the deeper, larger building; the house
			// stays a clearly smaller, different-sized neighbour and
			// neither footprint may swallow the alley.
			TestTrue(TEXT("hotel is the deeper building"),
				Layout::LargeBuildingDepth > Layout::SmallBuildingDepth);
			TestTrue(TEXT("hotel footprint larger than house"),
				Layout::LargeBuildingWidth * Layout::LargeBuildingDepth
					> Layout::SmallBuildingWidth * Layout::SmallBuildingDepth * 1.4f);
		});

		It("player spawns south of both facades, inside the fence", [this]()
		{
			const FVector2D Spawn(Layout::PlayerSpawn.X, Layout::PlayerSpawn.Y);
			TestTrue(TEXT("spawn inside"), Layout::IsInsidePlayArea(Spawn, 300.0f));
			TestTrue(TEXT("spawn south of large facade"),
				Layout::PlayerSpawn.Y < Layout::LargeBuildingCentre.Y
					- Layout::LargeBuildingDepth * 0.5f - 500.0f);
			TestTrue(TEXT("spawn south of small facade"),
				Layout::PlayerSpawn.Y < Layout::SmallBuildingCentre.Y
					- Layout::SmallBuildingDepth * 0.5f - 500.0f);
		});
	});

	Describe("Enterable doorways (procedural fallback contract)", [this]()
	{
		It("front wall segments leave the full door width open", [this]()
		{
			for (const TPair<float, float> Case : {
					TPair<float, float>(Layout::LargeBuildingWidth, Layout::LargeDoorWidth),
					TPair<float, float>(Layout::SmallBuildingWidth, Layout::SmallDoorWidth) })
			{
				float LeftOff = 0.0f, LeftW = 0.0f, RightOff = 0.0f, RightW = 0.0f;
				Layout::FrontWallSegments(Case.Key, Case.Value,
					LeftOff, LeftW, RightOff, RightW);
				TestEqual(TEXT("left segment ends at door edge"),
					LeftOff + LeftW * 0.5f, -Case.Value * 0.5f);
				TestEqual(TEXT("right segment starts at door edge"),
					RightOff - RightW * 0.5f, Case.Value * 0.5f);
				TestTrue(TEXT("door fits the capsule with room"),
					Case.Value >= 120.0f);
			}
			TestTrue(TEXT("door clear height fits the capsule"),
				Layout::DoorClearHeight >= 210.0f);
		});
	});

	Describe("Spawner fit", [this]()
	{
		It("enemy edge band stays inside the fence, clear of buildings", [this]()
		{
			const float OriginX = Layout::EnemySpawnerOrigin.X;
			const float OriginY = Layout::EnemySpawnerOrigin.Y;
			const float Band = Layout::EnemyEdgeBandWidth;
			TestTrue(TEXT("west edge inside"),
				OriginX - Layout::EnemyPlayHalfExtentX > -Layout::PlayHalfExtentX);
			TestTrue(TEXT("east edge inside"),
				OriginX + Layout::EnemyPlayHalfExtentX < Layout::PlayHalfExtentX);
			TestTrue(TEXT("south edge inside"),
				OriginY - Layout::EnemyPlayHalfExtentY > Layout::PlayMinY);
			TestTrue(TEXT("north edge inside"),
				OriginY + Layout::EnemyPlayHalfExtentY < Layout::PlayMaxY);
			// No band segment may fall inside a building footprint:
			// west/east bands clear the outer walls, the north band
			// is in the backyard behind the Hotel, the south band in
			// the clearing south of both facades.
			TestTrue(TEXT("west band west of hotel"),
				OriginX - Layout::EnemyPlayHalfExtentX + Band
					< Layout::LargeBuildingCentre.X
						- Layout::LargeBuildingWidth * 0.5f);
			TestTrue(TEXT("east band east of house"),
				OriginX + Layout::EnemyPlayHalfExtentX - Band
					> Layout::SmallBuildingCentre.X
						+ Layout::SmallBuildingWidth * 0.5f);
			TestTrue(TEXT("north band behind hotel back wall"),
				OriginY + Layout::EnemyPlayHalfExtentY - Band
					> Layout::LargeBuildingCentre.Y
						+ Layout::LargeBuildingDepth * 0.5f);
			TestTrue(TEXT("south band south of both facades"),
				OriginY - Layout::EnemyPlayHalfExtentY + Band
					< Layout::LargeBuildingCentre.Y
						- Layout::LargeBuildingDepth * 0.5f);
		});

		It("item placement disperses across zones with separation", [this]()
		{
			// Roll a full live set the way the spawner does (sequential,
			// each new pickup joins Existing) and check the contract:
			// inside the fence, pairwise separation, spread over the
			// play area instead of the old 11m spawn disc, indoor cap.
			FRandomStream Stream(20261223);
			TArray<FVector2D> Existing;
			int32 Indoor = 0;
			int32 SecondFloor = 0;
			float MinX = 1e9f, MaxX = -1e9f, MinY = 1e9f, MaxY = -1e9f;
			for (int32 i = 0; i < 40; ++i) // full doubled-twice live cap
			{
				const FVector P = Layout::RollItemSpawnLocation(
					Stream, Existing, Indoor, Existing.Num(), SecondFloor);
				const FVector2D P2(P.X, P.Y);
				TestTrue(TEXT("item inside fence"),
					Layout::IsInsidePlayArea(P2, 100.0f));
				TestTrue(TEXT("item hover height ground or 2F"),
					FMath::IsNearlyEqual(static_cast<float>(P.Z), Layout::ItemHoverZ)
					|| FMath::IsNearlyEqual(static_cast<float>(P.Z), Layout::ItemSecondFloorHoverZ));
				if (P.Z > Layout::ItemHoverZ + 50.0f) { ++SecondFloor; }
				for (const FVector2D& Other : Existing)
				{
					// 6m is the sampler target; at 40 live pickups
					// the farthest-candidate fallback can land
					// closer, but never in a cluster.
					TestTrue(TEXT("pairwise separation >= 400"),
						FVector2D::Distance(P2, Other) >= 400.0f);
				}
				if (Layout::IsInsideBuildingFootprint(P2))
				{
					++Indoor;
					TestTrue(TEXT("indoor only after 16 alive"), i >= 16);
				}
				Existing.Add(P2);
				MinX = FMath::Min(MinX, P.X); MaxX = FMath::Max(MaxX, P.X);
				MinY = FMath::Min(MinY, P.Y); MaxY = FMath::Max(MaxY, P.Y);
			}
			TestTrue(TEXT("indoor cap 12"), Indoor <= 12);
			TestTrue(TEXT("second floor items appear"), SecondFloor > 0);
			TestTrue(TEXT("spread wider than old 11m disc"),
				(MaxX - MinX) > 1600.0f || (MaxY - MinY) > 1600.0f);
		});
	});

	Describe("Dense nature scatter", [this]()
	{
		It("is dense, deterministic and keeps play space clear", [this]()
		{
			const TArray<Layout::FScatterPoint> First = Layout::BuildScatter();
			const TArray<Layout::FScatterPoint> Second = Layout::BuildScatter();
			TestTrue(TEXT("at least 90 scatter points"), First.Num() >= 90);
			TestEqual(TEXT("deterministic count"), First.Num(), Second.Num());
			if (First.Num() > 0 && Second.Num() > 0)
			{
				TestEqual(TEXT("deterministic first point X"),
					First[0].Location.X, Second[0].Location.X);
				TestEqual(TEXT("deterministic first point Y"),
					First[0].Location.Y, Second[0].Location.Y);
			}

			int32 Inside = 0;
			int32 Outside = 0;
			for (const Layout::FScatterPoint& Point : First)
			{
				if (Layout::IsInsidePlayArea(Point.Location))
				{
					++Inside;
					// Never in the clearing / street / boardwalk.
					TestFalse(TEXT("clearing stays clear"),
						Layout::IsInRect(Point.Location,
							FVector2D(-2200.0f, -1600.0f),
							FVector2D(2200.0f, 150.0f)));
					// Never in the backyard facilities strip.
					TestFalse(TEXT("backyard stays clear"),
						Layout::IsInRect(Point.Location,
							FVector2D(-2550.0f, Layout::BackyardMinY - 30.0f),
							FVector2D(2550.0f, Layout::PlayMaxY)));
					// Never inside either building footprint.
					FVector2D Min, Max;
					Layout::BuildingRect(Layout::LargeBuildingCentre,
						Layout::LargeBuildingWidth, Layout::LargeBuildingDepth, Min, Max);
					TestFalse(TEXT("large interior clear"),
						Layout::IsInRect(Point.Location, Min, Max));
					Layout::BuildingRect(Layout::SmallBuildingCentre,
						Layout::SmallBuildingWidth, Layout::SmallBuildingDepth, Min, Max);
					TestFalse(TEXT("small interior clear"),
						Layout::IsInRect(Point.Location, Min, Max));
				}
				else
				{
					++Outside;
				}
			}
			TestTrue(TEXT("dense inside the fence"), Inside >= 48);
			TestTrue(TEXT("silhouette ring outside the fence"), Outside >= 25);
		});
	});
}

#endif
