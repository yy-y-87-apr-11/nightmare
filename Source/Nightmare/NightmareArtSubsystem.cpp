// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareArtSubsystem.h"

#include "Components/BoxComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/PostProcessVolume.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Modules/ModuleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/TextRenderActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogNightmareArt, Log, All);

namespace
{
// Faded Southern gas-station palette: low-saturation surfaces, small
// high-warning accents. All original colors, no brand references.
FLinearColor PaletteForLabel(const FString& Label, bool& bOutMatched)
{
	bOutMatched = true;
	if (Label == TEXT("GS_LotPad")) return FLinearColor(0.16f, 0.16f, 0.17f);          // asphalt
	if (Label.Contains(TEXT("StoreFloor"))) return FLinearColor(0.32f, 0.30f, 0.27f);     // worn tile
	if (Label.Contains(TEXT("StoreWall"))) return FLinearColor(0.55f, 0.52f, 0.44f);      // faded cream stucco
	if (Label.Contains(TEXT("StoreRoof")) || Label.Contains(TEXT("StoreEave"))) return FLinearColor(0.16f, 0.15f, 0.14f);
	if (Label.Contains(TEXT("StoreWindow"))) return FLinearColor(0.04f, 0.09f, 0.13f);    // dark glass
	if (Label.Contains(TEXT("StoreDoor"))) return FLinearColor(0.10f, 0.28f, 0.27f);      // faded teal
	if (Label.Contains(TEXT("CanopyEdge"))) return FLinearColor(0.55f, 0.13f, 0.07f);     // faded red band
	if (Label.Contains(TEXT("CanopyDeck"))) return FLinearColor(0.62f, 0.60f, 0.55f);     // dirty off-white
	if (Label.Contains(TEXT("CanopyPost"))) return FLinearColor(0.30f, 0.16f, 0.10f);     // rust
	if (Label.Contains(TEXT("PumpIsland"))) return FLinearColor(0.38f, 0.37f, 0.35f);     // concrete
	if (Label.Contains(TEXT("PumpBody"))) return FLinearColor(0.58f, 0.55f, 0.48f);        // pump cream
	if (Label.Contains(TEXT("PumpHead"))) return FLinearColor(0.60f, 0.14f, 0.08f);        // pump red
	if (Label.Contains(TEXT("SignBoard"))) return FLinearColor(0.08f, 0.32f, 0.31f);      // teal sign
	if (Label.Contains(TEXT("PriceBoard"))) return FLinearColor(0.75f, 0.72f, 0.64f);     // price board
	if (Label.Contains(TEXT("SignPole"))) return FLinearColor(0.22f, 0.14f, 0.10f);       // rust pole
	if (Label.Contains(TEXT("Curb"))) return FLinearColor(0.42f, 0.41f, 0.39f);
	if (Label.Contains(TEXT("Trash"))) return FLinearColor(0.14f, 0.20f, 0.15f);          // dumpster green
	if (Label.Contains(TEXT("IceBox"))) return FLinearColor(0.65f, 0.70f, 0.72f);         // ice box white-blue
	bOutMatched = false;
	return FLinearColor::White;
}

// Replacement visuals must block like the graybox they replaced.
// Imported CC0 / generated meshes usually have no simple collision, so
// enable complex-as-simple on the mesh AND (for imported props and
// station parts) add an invisible bounds box: the box guarantees the
// capsule is blocked even if the imported BodySetup has no cooked
// simple geometry, the complex mesh keeps the shape honest.
void EnableBlockingCollision(UPrimitiveComponent* Comp, bool bUseComplexAsSimple)
{
	if (!Comp)
	{
		return;
	}
	if (bUseComplexAsSimple)
	{
		if (UStaticMeshComponent* MeshComp = Cast<UStaticMeshComponent>(Comp))
		{
			if (UStaticMesh* Mesh = MeshComp->GetStaticMesh())
			{
				if (UBodySetup* Body = Mesh->GetBodySetup())
				{
					Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
				}
				else
				{
					UE_LOG(LogNightmareArt, Warning,
						TEXT("ART COLLISION no BodySetup on %s (bounds box still blocks)"),
						*Mesh->GetName());
				}
			}
		}
	}
	Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Comp->SetCollisionObjectType(ECC_WorldStatic);
	Comp->SetCollisionResponseToAllChannels(ECR_Block);
	Comp->SetCanEverAffectNavigation(false);
	Comp->RecreatePhysicsState();
}

// Invisible blocking box matching a mesh's local bounds. HalfExtentXY
// > 0 overrides the XY footprint (street lamp: pole column instead of
// the full arm bounds, which would be an invisible wall in mid-air).
UBoxComponent* AddBoundsCollisionBox(AActor* Actor, const FBoxSphereBounds& Bounds,
	const FVector2D& HalfExtentXY = FVector2D::ZeroVector)
{
	if (!Actor)
	{
		return nullptr;
	}
	// Never box a whole-building-sized mesh: if an import ever merges
	// the station into one mesh, its bounds box would seal the door and
	// broken window. Large flat parts (lot, road, canopy deck) and tall
	// narrow parts (lamp pole) still get boxes; a merged building
	// relies on its complex-as-simple mesh collision alone.
	if (Bounds.BoxExtent.Z * 2.0f > 300.0f
		&& FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * 2.0f > 2500.0f)
	{
		UE_LOG(LogNightmareArt, Warning,
			TEXT("ART COLLISION bounds box skipped for building-sized mesh extent=%s"),
			*(Bounds.BoxExtent * 2.0f).ToCompactString());
		return nullptr;
	}
	UBoxComponent* Box = NewObject<UBoxComponent>(Actor, TEXT("BoundsCollision"));
	Box->SetMobility(EComponentMobility::Movable);
	FVector Extent = Bounds.BoxExtent;
	FVector Centre = Bounds.Origin;
	if (HalfExtentXY.X > 0.0f && HalfExtentXY.Y > 0.0f)
	{
		Extent.X = HalfExtentXY.X;
		Extent.Y = HalfExtentXY.Y;
		Centre.X = 0.0f;
		Centre.Y = 0.0f;
	}
	// Guard against degenerate (flat) bounds producing a zero box.
	Extent.X = FMath::Max(Extent.X, 2.0f);
	Extent.Y = FMath::Max(Extent.Y, 2.0f);
	Extent.Z = FMath::Max(Extent.Z, 2.0f);
	Box->SetBoxExtent(Extent);
	if (USceneComponent* Root = Actor->GetRootComponent())
	{
		Box->SetupAttachment(Root);
	}
	Box->SetRelativeLocation(Centre);
	Box->SetVisibility(false);
	Box->SetHiddenInGame(true);
	Actor->AddInstanceComponent(Box);
	Box->RegisterComponent();
	EnableBlockingCollision(Box, false);
	return Box;
}

// Station sub-meshes that must stay passable so the door and the broken
// east window remain entries. The generated station parts are unnamed
// (geometry_N), so classify by local bounds size/height (cm, from
// Scripts/build_station.py): open door leaf, broken-window upper pane
// and shards, door window, pump screens, handle/hose, road paint.
// Everything else (walls, intact glass, shelves, pumps, canopy, lot)
// blocks.
bool IsStationPassThroughPart(const UStaticMesh* Mesh)
{
	if (!Mesh)
	{
		return true;
	}
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const FVector Full = Bounds.BoxExtent * 2.0f;
	const float CentreZ = Bounds.Origin.Z;
	const float MinHorizontal = FMath::Min(Full.X, Full.Y);
	const float MaxHorizontal = FMath::Max(Full.X, Full.Y);

	// Road paint lines lying on the asphalt.
	if (Full.Z <= 6.0f && CentreZ < 20.0f)
	{
		return true;
	}
	// Small fittings at body height: window shards, door window, pump
	// screens, door handle, pump hose. (Column bases sit lower, pump
	// heads higher, shelf goods are wider: all still block.)
	if (Full.X < 110.0f && Full.Y < 110.0f && Full.Z < 110.0f
		&& CentreZ >= 60.0f && CentreZ <= 180.0f)
	{
		return true;
	}
	// Open door leaf (thin, tall, door-width), swung inside the frame.
	if (Full.Z > 200.0f && MinHorizontal < 15.0f
		&& MaxHorizontal >= 100.0f && MaxHorizontal <= 170.0f)
	{
		return true;
	}
	// Broken east window: remaining upper glass pane. Its lower edge is
	// below head height, so blocking it would seal the broken-window
	// entry. Intact west glass is full height and still blocks.
	if (MaxHorizontal >= 380.0f && MaxHorizontal <= 500.0f
		&& MinHorizontal < 15.0f && Full.Z >= 60.0f && Full.Z <= 100.0f
		&& CentreZ >= 150.0f && CentreZ <= 230.0f)
	{
		return true;
	}
	return false;
}
} // namespace

void UNightmareArtSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

TStatId UNightmareArtSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNightmareArtSubsystem, STATGROUP_Tickables);
}

void UNightmareArtSubsystem::Tick(float DeltaTime)
{
	if (bApplied)
	{
		return;
	}
	Elapsed += DeltaTime;
	// Wait for the level actors to exist.
	if (Elapsed < 0.5f || !GetWorld())
	{
		return;
	}
	ApplyArtPass();
	bApplied = true;
}


namespace
{
struct FStationPart { const TCHAR* Name; FVector Location; FVector Scale; };
// Runtime actor labels are BP_GrayCube, not GS_*; match parts by
// location+scale from nightmare_g1_ground_station.py (Z + STATION_Z).
const FStationPart StationParts[] = {
		{ TEXT("GS_StoreFloor"), FVector(0.0f, 400.0f, 5.0f + 100.0f), FVector(12.0f, 10.0f, 0.1f) },
		{ TEXT("GS_StoreWall_N"), FVector(0.0f, 900.0f, 150.0f + 100.0f), FVector(12.0f, 0.2f, 3.0f) },
		{ TEXT("GS_StoreWall_W"), FVector(-600.0f, 400.0f, 150.0f + 100.0f), FVector(0.2f, 10.0f, 3.0f) },
		{ TEXT("GS_StoreWall_E"), FVector(600.0f, 400.0f, 150.0f + 100.0f), FVector(0.2f, 10.0f, 3.0f) },
		{ TEXT("GS_StoreWall_S_L"), FVector(-400.0f, -100.0f, 150.0f + 100.0f), FVector(4.0f, 0.2f, 3.0f) },
		{ TEXT("GS_StoreWall_S_R"), FVector(400.0f, -100.0f, 150.0f + 100.0f), FVector(4.0f, 0.2f, 3.0f) },
		{ TEXT("GS_StoreDoorLintel"), FVector(0.0f, -100.0f, 280.0f + 100.0f), FVector(2.0f, 0.25f, 0.4f) },
		{ TEXT("GS_StoreDoorJamb_L"), FVector(-100.0f, -100.0f, 140.0f + 100.0f), FVector(0.25f, 0.25f, 2.8f) },
		{ TEXT("GS_StoreDoorJamb_R"), FVector(100.0f, -100.0f, 140.0f + 100.0f), FVector(0.25f, 0.25f, 2.8f) },
		{ TEXT("GS_StoreRoof"), FVector(0.0f, 400.0f, 320.0f + 100.0f), FVector(12.5f, 10.5f, 0.15f) },
		{ TEXT("GS_StoreEave_S"), FVector(0.0f, -120.0f, 305.0f + 100.0f), FVector(12.8f, 0.4f, 0.2f) },
		{ TEXT("GS_StoreEave_N"), FVector(0.0f, 920.0f, 305.0f + 100.0f), FVector(12.8f, 0.4f, 0.2f) },
		{ TEXT("GS_StoreWindow_L"), FVector(-250.0f, -115.0f, 180.0f + 100.0f), FVector(1.6f, 0.08f, 1.2f) },
		{ TEXT("GS_StoreWindow_R"), FVector(250.0f, -115.0f, 180.0f + 100.0f), FVector(1.6f, 0.08f, 1.2f) },
		{ TEXT("GS_CanopyDeck"), FVector(0.0f, -200.0f, 450.0f + 100.0f), FVector(20.0f, 16.0f, 0.2f) },
		{ TEXT("GS_CanopyEdge_N"), FVector(0.0f, 580.0f, 465.0f + 100.0f), FVector(20.2f, 0.35f, 0.45f) },
		{ TEXT("GS_CanopyEdge_S"), FVector(0.0f, -980.0f, 465.0f + 100.0f), FVector(20.2f, 0.35f, 0.45f) },
		{ TEXT("GS_CanopyEdge_E"), FVector(1000.0f, -200.0f, 465.0f + 100.0f), FVector(0.35f, 16.2f, 0.45f) },
		{ TEXT("GS_CanopyEdge_W"), FVector(-1000.0f, -200.0f, 465.0f + 100.0f), FVector(0.35f, 16.2f, 0.45f) },
		{ TEXT("GS_CanopyPost_FL"), FVector(-900.0f, -900.0f, 225.0f + 100.0f), FVector(0.4f, 0.4f, 4.5f) },
		{ TEXT("GS_CanopyPost_FR"), FVector(900.0f, -900.0f, 225.0f + 100.0f), FVector(0.4f, 0.4f, 4.5f) },
		{ TEXT("GS_CanopyPost_BL"), FVector(-900.0f, 500.0f, 225.0f + 100.0f), FVector(0.4f, 0.4f, 4.5f) },
		{ TEXT("GS_CanopyPost_BR"), FVector(900.0f, 500.0f, 225.0f + 100.0f), FVector(0.4f, 0.4f, 4.5f) },
		{ TEXT("GS_PumpIsland_1"), FVector(-300.0f, -200.0f, 15.0f + 100.0f), FVector(3.0f, 1.5f, 0.3f) },
		{ TEXT("GS_PumpIsland_2"), FVector(200.0f, -200.0f, 15.0f + 100.0f), FVector(3.0f, 1.5f, 0.3f) },
		{ TEXT("GS_PumpBody_1"), FVector(-300.0f, -200.0f, 120.0f + 100.0f), FVector(0.8f, 0.6f, 1.8f) },
		{ TEXT("GS_PumpBody_2"), FVector(200.0f, -200.0f, 120.0f + 100.0f), FVector(0.8f, 0.6f, 1.8f) },
		{ TEXT("GS_PumpHead_1"), FVector(-300.0f, -200.0f, 220.0f + 100.0f), FVector(1.0f, 0.7f, 0.35f) },
		{ TEXT("GS_PumpHead_2"), FVector(200.0f, -200.0f, 220.0f + 100.0f), FVector(1.0f, 0.7f, 0.35f) },
		{ TEXT("GS_SignPole"), FVector(-900.0f, -200.0f, 300.0f + 100.0f), FVector(0.5f, 0.5f, 6.0f) },
		{ TEXT("GS_SignBoard"), FVector(-900.0f, -200.0f, 650.0f + 100.0f), FVector(4.0f, 0.3f, 2.0f) },
		{ TEXT("GS_PriceBoard"), FVector(-900.0f, -200.0f, 520.0f + 100.0f), FVector(2.0f, 0.2f, 1.0f) },
		{ TEXT("GS_Curb_A"), FVector(-400.0f, -450.0f, 8.0f + 100.0f), FVector(10.0f, 0.35f, 0.16f) },
		{ TEXT("GS_Curb_B"), FVector(400.0f, -450.0f, 8.0f + 100.0f), FVector(10.0f, 0.35f, 0.16f) },
		{ TEXT("GS_Trash_1"), FVector(-160.0f, -40.0f, 40.0f + 100.0f), FVector(0.5f, 0.5f, 0.8f) },
		{ TEXT("GS_IceBox"), FVector(180.0f, -30.0f, 55.0f + 100.0f), FVector(1.2f, 0.8f, 1.1f) },
		{ TEXT("GS_LotPad"), FVector(0.0f, -100.0f, 75.0f), FVector(36.0f, 32.0f, 0.5f) }
};

FString MatchStationPart(const AActor* Actor)
{
	const FVector Loc = Actor->GetActorLocation();
	const FVector Scale = Actor->GetActorScale3D();
	FString Best;
	float BestScore = 1e9f;
	for (const FStationPart& Part : StationParts)
	{
		const float Score = FVector::Dist(Loc, Part.Location) + 200.0f * FVector::Dist(Scale, Part.Scale);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Part.Name;
		}
	}
	return BestScore < 60.0f ? Best : FString();
}
} // namespace

void UNightmareArtSubsystem::ApplyArtPass()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(
		nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMaterial)
	{
		UE_LOG(LogNightmareArt, Warning, TEXT("ART PASS skipped: BasicShapeMaterial not found"));
		return;
	}

	int32 Painted = 0;
	TSet<AActor*> PaintedActors;
	TMap<AActor*, FString> PaintedLabels;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		FString Label = Actor->GetActorLabel();
		if (!Label.StartsWith(TEXT("GS_")))
		{
			Label = MatchStationPart(Actor);
			if (Label.IsEmpty())
			{
				continue;
			}
		}
		bool bMatched = false;
		const FLinearColor Color = PaletteForLabel(Label, bMatched);
		// Prefer imported CC0 PBR materials where they fit the part.
		const TCHAR* PbrPath = nullptr;
		if (Label == TEXT("GS_LotPad")) PbrPath = TEXT("/Game/Art/Materials/M_Asphalt025C.M_Asphalt025C");
		else if (Label.Contains(TEXT("StoreWall"))) PbrPath = TEXT("/Game/Art/Materials/M_Bricks059.M_Bricks059");
		else if (Label.Contains(TEXT("PumpIsland")) || Label.Contains(TEXT("Curb")) || Label.Contains(TEXT("StoreFloor"))) PbrPath = TEXT("/Game/Art/Materials/M_Concrete034.M_Concrete034");
		else if (Label.Contains(TEXT("CanopyDeck")) || Label.Contains(TEXT("StoreRoof"))) PbrPath = TEXT("/Game/Art/Materials/M_MetalPlates013.M_MetalPlates013");
		else if (Label.Contains(TEXT("PumpBody")) || Label.Contains(TEXT("IceBox"))) PbrPath = TEXT("/Game/Art/Materials/M_PaintedMetal004.M_PaintedMetal004");
		UMaterialInterface* PbrMaterial = PbrPath ? LoadObject<UMaterialInterface>(nullptr, PbrPath) : nullptr;
		if (!bMatched)
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Meshes;
		Actor->GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (PbrMaterial)
			{
				Mesh->SetMaterial(0, PbrMaterial);
			}
			else
			{
				UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
				Mid->SetVectorParameterValue(TEXT("Color"), Color);
				Mesh->SetMaterial(0, Mid);
			}
			++Painted;
			PaintedActors.Add(Actor); PaintedLabels.Add(Actor, Label);
		}
	}

	// Dusk sun: warm, low, dimmer than noon.
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		if (ULightComponent* Light = It->GetLightComponent())
		{
			Light->SetLightColor(FLinearColor(0.62f, 0.72f, 0.95f));
			Light->SetIntensity(1.2f);
		}
		It->SetActorRotation(FRotator(-32.0f, 45.0f, 0.0f));
	}

	// Store ceiling lights: warm fluorescent.
	for (TActorIterator<APointLight> It(World); It; ++It)
	{
		if (It->GetActorLabel().StartsWith(TEXT("StoreCeilLight")))
		{
			if (ULightComponent* Light = It->GetLightComponent())
			{
				Light->SetLightColor(FLinearColor(1.0f, 0.88f, 0.70f));
			}
		}
	}


	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0, 0, 800), FRotator::ZeroRotator))
	{
		if (USkyLightComponent* SkyComp = Sky->GetLightComponent())
		{
			SkyComp->SetIntensity(0.5f);
			SkyComp->SetLightColor(FLinearColor(0.55f, 0.62f, 0.8f));
			SkyComp->RecaptureSky();
		}
	}

	// Batch 2: canopy lights, sign text, and set dressing props.
	// All spawned at runtime with blocking collision, original fictional signage.
	auto SpawnProp = [&](const TCHAR* MeshPath, const FVector& Loc, const FVector& Scale,
		const FLinearColor& Color, const FRotator& Rot = FRotator::ZeroRotator)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
		if (!Mesh)
		{
			return;
		}
		AActor* Prop = World->SpawnActor<AActor>(AActor::StaticClass(), Loc, Rot);
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Prop);
		Comp->SetStaticMesh(Mesh);
		EnableBlockingCollision(Comp, false);
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Comp->SetMaterial(0, Mid);
		Prop->SetRootComponent(Comp);
		Prop->AddInstanceComponent(Comp);
		Comp->RegisterComponent();
		Prop->SetActorScale3D(Scale);
	};

	const FLinearColor BarrelBlue(0.08f, 0.22f, 0.45f);
	const FLinearColor BarrelRust(0.38f, 0.18f, 0.08f);
	const FLinearColor CrateWood(0.42f, 0.30f, 0.17f);
	const FLinearColor ConeOrange(0.85f, 0.32f, 0.05f);
	// Barrels by the store wall and pump islands (station Z=100).
	SpawnProp(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(-520, -60, 145), FVector(0.6f, 0.6f, 0.9f), BarrelBlue);
	SpawnProp(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(-450, -40, 145), FVector(0.6f, 0.6f, 0.9f), BarrelRust);
	SpawnProp(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(420, -320, 145), FVector(0.6f, 0.6f, 0.9f), BarrelRust);
	SpawnProp(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(-620, -350, 145), FVector(0.6f, 0.6f, 0.9f), BarrelBlue);
	// Crates near the door.
	SpawnProp(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(320, -60, 140), FVector(0.8f, 0.8f, 0.8f), CrateWood, FRotator(0, 15, 0));
	SpawnProp(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(320, -60, 220), FVector(0.7f, 0.7f, 0.7f), CrateWood, FRotator(0, -10, 0));
	SpawnProp(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(-350, -500, 140), FVector(0.8f, 0.8f, 0.8f), CrateWood, FRotator(0, 30, 0));
	// Traffic cones on the lot.
	for (const FVector& ConeLoc : { FVector(-700, -700, 135), FVector(650, -650, 135), FVector(100, -850, 135), FVector(-150, 150, 135) })
	{
		SpawnProp(TEXT("/Engine/BasicShapes/Cone.Cone"), ConeLoc, FVector(0.45f, 0.45f, 0.7f), ConeOrange);
	}


	// CC0 prop models (Poly Haven): fence/barrels/shelf/car/lamp etc.
	// block the capsule like the graybox they replaced.
	auto SpawnModel = [&](const TCHAR* MeshPath, const FVector& Loc, float Scale = 1.0f, float Yaw = 0.0f,
		const FVector2D& CollisionHalfExtentXY = FVector2D::ZeroVector)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
		if (!Mesh) { UE_LOG(LogNightmareArt, Warning, TEXT("PROP MISSING %s"), MeshPath); return; }
		UE_LOG(LogNightmareArt, Display, TEXT("PROP %s origin=%s bounds=%s"), MeshPath, *Mesh->GetBounds().Origin.ToString(), *Mesh->GetBounds().BoxExtent.ToString());
		FVector SpawnLoc = Loc; SpawnLoc.Z -= (Mesh->GetBounds().Origin.Z - Mesh->GetBounds().BoxExtent.Z) * Scale;
		AStaticMeshActor* Prop = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), SpawnLoc, FRotator(0, Yaw, 0));
		if (!Prop) return;
		Prop->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Prop->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		Prop->GetStaticMeshComponent()->SetVisibility(true);
		EnableBlockingCollision(Prop->GetStaticMeshComponent(), true);
		Prop->SetActorScale3D(FVector(Scale));
		// Bounds box is in local space; actor scale applies on top.
		AddBoundsCollisionBox(Prop, Mesh->GetBounds(), CollisionHalfExtentXY);
	};
	SpawnModel(TEXT("/Game/Art/Props/Barrel_01/Barrel_01_1k/StaticMeshes/Barrel_01_1k.Barrel_01_1k"), FVector(-650, -650, 100));
	SpawnModel(TEXT("/Game/Art/Props/Barrel_01/Barrel_01_1k/StaticMeshes/Barrel_01_1k.Barrel_01_1k"), FVector(-560, -620, 100), 1.0f, 70.0f);
	SpawnModel(TEXT("/Game/Art/Props/old_tyre/old_tyre_1k/StaticMeshes/old_tyre_1k.old_tyre_1k"), FVector(650, -650, 100), 1.0f, 30.0f);
	SpawnModel(TEXT("/Game/Art/Props/old_tyre/old_tyre_1k/StaticMeshes/old_tyre_1k.old_tyre_1k"), FVector(740, -580, 100), 1.0f, 110.0f);
	SpawnModel(TEXT("/Game/Art/Props/wooden_crate_01/wooden_crate_01_1k/StaticMeshes/wooden_crate_01.wooden_crate_01"), FVector(350, -700, 100), 1.0f, 15.0f);
	SpawnModel(TEXT("/Game/Art/Props/cardboard_box_01/cardboard_box_01_1k/StaticMeshes/cardboard_box_01_1k.cardboard_box_01_1k"), FVector(450, -670, 100), 1.0f, -20.0f);
	SpawnModel(TEXT("/Game/Art/Props/plastic_crate_01/plastic_crate_01_1k/StaticMeshes/plastic_crate_01_1k.plastic_crate_01_1k"), FVector(-850, -500, 100), 1.0f, 40.0f);
	SpawnModel(TEXT("/Game/Art/Props/trashbag/trashbag_1k/StaticMeshes/trashbag_1k.trashbag_1k"), FVector(-900, -650, 100));
	SpawnModel(TEXT("/Game/Art/Props/metal_trash_can/metal_trash_can_1k/StaticMeshes/metal_trash_can.metal_trash_can"), FVector(850, -450, 100));
	SpawnModel(TEXT("/Game/Art/Props/Shelf_01/Shelf_01_1k/StaticMeshes/Shelf_01_1k.Shelf_01_1k"), FVector(-150, -750, 100), 1.0f, 180.0f);


	SpawnModel(TEXT("/Game/Art/Props/covered_car/covered_car_1k/StaticMeshes/covered_car.covered_car"), FVector(-950, -950, 100), 1.0f, 35.0f);
	SpawnModel(TEXT("/Game/Art/Props/street_lamp_01/street_lamp_01_1k/StaticMeshes/street_lamp_01_1k.street_lamp_01_1k"), FVector(-1050, -450, 100), 1.0f, 0.0f, FVector2D(25.0f, 25.0f));
	SpawnModel(TEXT("/Game/Art/Props/street_lamp_01/street_lamp_01_1k/StaticMeshes/street_lamp_01_1k.street_lamp_01_1k"), FVector(1050, -450, 100), 1.0f, 180.0f, FVector2D(25.0f, 25.0f));
	// Chainlink fence L-shape behind store: back row + side row.
	// Panel geometry comes from the imported mesh bounds, not a guessed
	// 200cm step: width = 2*Extent.X (~93cm), and the mesh origin is
	// offset from the panel centre, so each actor location compensates
	// the rotated bounds origin. Spacing = panel width, bottom on the
	// lot pad (Z=100), one yaw per row.
	{
		const TCHAR* FencePath = TEXT("/Game/Art/Props/modular_chainlink_fence/modular_chainlink_fence_1k/StaticMeshes/modular_chainlink_fence.modular_chainlink_fence");
		UStaticMesh* FenceMesh = LoadObject<UStaticMesh>(nullptr, FencePath);
		if (!FenceMesh)
		{
			UE_LOG(LogNightmareArt, Warning, TEXT("FENCE MISSING %s"), FencePath);
		}
		else
		{
			const FBoxSphereBounds B = FenceMesh->GetBounds();
			const float PanelWidth = 2.0f * B.BoxExtent.X;
			const float GroundZ = 100.0f;
			const float BackY = 1150.0f;
			const int32 BackCount = 17; // ~17*93cm spans the old +/-800 row
			const int32 SideCount = 8;
			UE_LOG(LogNightmareArt, Display,
				TEXT("FENCE bounds origin=%s extent=%s panelWidth=%.2f height=%.2f back=%d side=%d"),
				*B.Origin.ToString(), *B.BoxExtent.ToString(),
				PanelWidth, 2.0f * B.BoxExtent.Z, BackCount, SideCount);
			auto SpawnFencePanel = [&](const FVector& CentreXY, float Yaw, const TCHAR* Row, int32 Index)
			{
				const FVector RotatedOrigin = FRotator(0.0f, Yaw, 0.0f).RotateVector(
					FVector(B.Origin.X, B.Origin.Y, 0.0f));
				const FVector Loc(CentreXY.X - RotatedOrigin.X,
					CentreXY.Y - RotatedOrigin.Y,
					GroundZ - (B.Origin.Z - B.BoxExtent.Z));
				AStaticMeshActor* Panel = World->SpawnActor<AStaticMeshActor>(
					AStaticMeshActor::StaticClass(), Loc, FRotator(0.0f, Yaw, 0.0f));
				if (!Panel) { return; }
				UStaticMeshComponent* Comp = Panel->GetStaticMeshComponent();
				Comp->SetMobility(EComponentMobility::Movable);
				// Wire material is translucent and lacks the Nanite usage
				// flag; Nanite rendering replaced it with the default
				// opaque gray material (solid door-panel look).
				Comp->SetForceDisableNanite(true);
				Comp->SetStaticMesh(FenceMesh);
				Comp->SetVisibility(true);
				EnableBlockingCollision(Comp, true);
				AddBoundsCollisionBox(Panel, FenceMesh->GetBounds());
				Comp->MarkRenderStateDirty();
				if (Index == 0)
				{
					UE_LOG(LogNightmareArt, Display,
						TEXT("FENCE %s first centre=%s actor=%s worldOrigin=%s worldExtent=%s bottomZ=%.1f"),
						Row, *CentreXY.ToString(), *Loc.ToString(),
						*Comp->Bounds.Origin.ToString(), *Comp->Bounds.BoxExtent.ToString(),
						Comp->Bounds.Origin.Z - Comp->Bounds.BoxExtent.Z);
				}
			};
			for (int32 i = 0; i < BackCount; ++i)
			{
				const float X = (i - (BackCount - 1) * 0.5f) * PanelWidth;
				SpawnFencePanel(FVector(X, BackY, 0.0f), 0.0f, TEXT("back"), i);
			}
			const float SideX = BackCount * 0.5f * PanelWidth;
			for (int32 i = 0; i < SideCount; ++i)
			{
				const float Y = BackY - (i + 0.5f) * PanelWidth;
				SpawnFencePanel(FVector(SideX, Y, 0.0f), 90.0f, TEXT("side"), i);
			}
		}
	}
	SpawnModel(TEXT("/Game/Art/Props/rollershutter_door/rollershutter_door_1k/StaticMeshes/rollershutter_door_graffiti.rollershutter_door_graffiti"), FVector(620, 120, 100), 1.0f, 180.0f);


	// L4D2 grade: desaturated green-brown dusk, fog, vignette, grain.
	AExponentialHeightFog* FogActor = nullptr;
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { FogActor = *It; break; }
	if (!FogActor) { FogActor = World->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FVector(0, 0, 100), FRotator::ZeroRotator); }
	if (FogActor)
	{
		if (UExponentialHeightFogComponent* Fog = FogActor->GetComponent())
		{
			FogActor->SetActorLocation(FVector(0,0,100)); Fog->SetFogDensity(0.50f);
			Fog->SetStartDistance(0.0f);
			Fog->SetFogInscatteringColor(FLinearColor(0.45f, 0.52f, 0.58f));
			Fog->SetFogHeightFalloff(0.001f);
			Fog->SetFogMaxOpacity(1.0f); Fog->FogCutoffDistance = 0.0f; Fog->bEnableVolumetricFog = true; Fog->VolumetricFogExtinctionScale = 4.0f;
			Fog->SetVisibility(true);
			Fog->RegisterComponent();
			Fog->MarkRenderStateDirty();
			Fog->bEnableVolumetricFog = true;
			if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Fog")))
			{
				CVar->Set(1, ECVF_SetByCode);
			}
			UE_LOG(LogTemp, Warning, TEXT("ART FOG spawned density=%f"), Fog->FogDensity);
		}
	}
	if (APostProcessVolume* PP = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator))
	{
		PP->bUnbound = true;
		FPostProcessSettings& S = PP->Settings;
		S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(0.38f, 0.42f, 0.34f, 1.0f);
		S.bOverride_ColorContrast = true; S.ColorContrast = FVector4(1.25f, 1.22f, 1.18f, 1.0f);
		S.bOverride_ColorGain = true; S.ColorGain = FVector4(0.92f, 1.0f, 0.88f, 1.0f);
		S.bOverride_ColorGamma = true; S.ColorGamma = FVector4(0.98f, 1.0f, 0.95f, 1.0f);
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.75f;
		S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.5f;
		S.bOverride_SceneFringeIntensity = true; S.SceneFringeIntensity = 0.6f;
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = -0.6f;
	}

	// Hide graybox visuals, spawn replacement station meshes
	for (TActorIterator<AActor> It(World); It; ++It) { if (It->GetActorLabel().StartsWith(TEXT("BP_GrayCube"))) { PaintedActors.Add(*It); } }
	for (AActor* A : PaintedActors) { A->SetActorHiddenInGame(true); const FString* L = PaintedLabels.Find(A); const bool bEntrance = L && (L->Contains(TEXT("StoreWall_S_R")) || L->Contains(TEXT("StoreWindow"))); TArray<UPrimitiveComponent*> Prims; A->GetComponents<UPrimitiveComponent>(Prims); for (UPrimitiveComponent* Prim : Prims) { Prim->SetVisibility(false, true); Prim->SetHiddenInGame(true, true); if (bEntrance || !L) { Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision); } } }
	{
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName("/Game/Art/Props/bayou_station"), Assets, true);
		int32 SpawnedStation = 0;
		int32 BlockedStation = 0;
		int32 PassThroughStation = 0;
		for (const FAssetData& AD : Assets)
		{
			if (AD.AssetClassPath.GetAssetName() != FName("StaticMesh")) { continue; }
			UStaticMesh* Mesh = Cast<UStaticMesh>(AD.GetAsset());
			if (!Mesh) { continue; }
			FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(FVector(0, 0, 100), FRotator(0, 0, 0), Params);
			if (A)
			{
				UStaticMeshComponent* Comp = A->GetStaticMeshComponent();
				Comp->SetMobility(EComponentMobility::Movable);
				Comp->SetStaticMesh(Mesh);
				Comp->SetVisibility(true);
				if (IsStationPassThroughPart(Mesh))
				{
					// Door leaf / broken-window pane+shards / small
					// fittings / road paint stay passable.
					Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					++PassThroughStation;
					UE_LOG(LogNightmareArt, Display,
						TEXT("ART STATION PASS-THROUGH %s extent=%s centreZ=%.0f"),
						*Mesh->GetName(), *(Mesh->GetBounds().BoxExtent * 2.0f).ToCompactString(),
						Mesh->GetBounds().Origin.Z);
				}
				else
				{
					EnableBlockingCollision(Comp, true);
					AddBoundsCollisionBox(A, Mesh->GetBounds());
					++BlockedStation;
				}
				++SpawnedStation;
			}
		}
		UE_LOG(LogTemp, Log, TEXT("ART STATION spawned=%d assets=%d blocked=%d passThrough=%d"),
			SpawnedStation, Assets.Num(), BlockedStation, PassThroughStation);
	}

	// Canopy underside lights so the pump area reads at dusk.
	for (const FVector& LightLoc : { FVector(-450, -200, 520), FVector(450, -200, 520), FVector(0, -650, 520), FVector(0, 250, 520) })
	{
		if (APointLight* CanopyLight = World->SpawnActor<APointLight>(APointLight::StaticClass(), LightLoc, FRotator::ZeroRotator))
		{
			if (UPointLightComponent* Light = Cast<UPointLightComponent>(CanopyLight->GetLightComponent()))
			{
				Light->SetLightColor(FLinearColor(1.0f, 0.85f, 0.62f));
				Light->SetIntensity(25000.0f);
				Light->SetAttenuationRadius(2000.0f);
			}
		}
	}

	// Original fictional signage text on the tall sign board.
	auto SpawnSignText = [&](const FString& Text, const FVector& Loc, float Size, const FColor& Color)
	{
		if (ATextRenderActor* Sign = World->SpawnActor<ATextRenderActor>(
			ATextRenderActor::StaticClass(), Loc, FRotator(0.0f, -90.0f, 0.0f)))
		{
			UTextRenderComponent* Comp = Sign->GetTextRender();
			Comp->SetText(FText::FromString(Text));
			Comp->SetWorldSize(Size);
			Comp->SetTextRenderColor(Color);
			Comp->SetHorizontalAlignment(EHTA_Center);
			Comp->SetVerticalAlignment(EVRTA_TextCenter);
		}
	};
	SpawnSignText(TEXT("BAYOU GAS"), FVector(900, -230, 780), 90.0f, FColor(240, 230, 200));
	SpawnSignText(TEXT("EAT  •  ICE  •  BAIT"), FVector(900, -230, 720), 42.0f, FColor(255, 170, 90));
	SpawnSignText(TEXT("3.49"), FVector(900, -230, 670), 64.0f, FColor(120, 255, 170));

	UE_LOG(LogNightmareArt, Display, TEXT("ART PASS applied painted=%d"), Painted);
}
