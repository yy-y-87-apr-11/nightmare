// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareArtSubsystem.h"

#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/DecalActor.h"
#include "Components/ChildActorComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NightmareSceneLayout.h"
#include "NightmareDestructibleCrate.h"
#include "PhysicsEngine/BodySetup.h"

#include <initializer_list>

DEFINE_LOG_CATEGORY_STATIC(LogNightmareArt, Log, All);

namespace Layout = NightmareSceneLayout;

namespace
{
// Replacement visuals must block like the geometry they replaced.
// Imported meshes usually have no simple collision, so enable
// complex-as-simple on the mesh; callers may add an invisible bounds
// box for props where the tri-mesh alone could let the capsule slip.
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
						TEXT("WESTERN COLLISION no BodySetup on %s"), *Mesh->GetName());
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

void DisableCollision(UPrimitiveComponent* Comp)
{
	if (Comp)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCollisionResponseToAllChannels(ECR_Ignore);
		Comp->SetCanEverAffectNavigation(false);
		// Without recreating physics state the already-registered
		// body kept blocking: carpet/rug prims logged as
		// pass-through still formed an invisible frame on all
		// four sides (PIE 2026-12-26, perimeter overlap probe
		// still hit SM_Rug_01a after DisableCollision).
		Comp->RecreatePhysicsState();
	}
}

// Invisible blocking box matching a mesh's local bounds. Never box a
// whole-building-sized mesh: its bounds box would seal the doorway.
UBoxComponent* AddBoundsCollisionBox(AActor* Actor, const FBoxSphereBounds& Bounds)
{
	if (!Actor)
	{
		return nullptr;
	}
	if (Bounds.BoxExtent.Z * 2.0f > 300.0f
		&& FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * 2.0f > 1600.0f)
	{
		UE_LOG(LogNightmareArt, Warning,
			TEXT("WESTERN COLLISION bounds box skipped for large mesh extent=%s"),
			*(Bounds.BoxExtent * 2.0f).ToCompactString());
		return nullptr;
	}
	UBoxComponent* Box = NewObject<UBoxComponent>(Actor, TEXT("BoundsCollision"));
	Box->SetMobility(EComponentMobility::Movable);
	FVector Extent = Bounds.BoxExtent;
	if (Extent.Z > 175.0f)
	{
		// Tall nature (dead trees, big cactus): block with a trunk
		// column, not the full canopy bounds, or the capsule snags on
		// invisible corners far from the visible trunk.
		Extent.X = FMath::Min(Extent.X, 45.0f);
		Extent.Y = FMath::Min(Extent.Y, 45.0f);
	}
	Extent.X = FMath::Max(Extent.X, 2.0f);
	Extent.Y = FMath::Max(Extent.Y, 2.0f);
	Extent.Z = FMath::Max(Extent.Z, 2.0f);
	Box->SetBoxExtent(Extent);
	if (USceneComponent* Root = Actor->GetRootComponent())
	{
		Box->SetupAttachment(Root);
	}
	Box->SetRelativeLocation(Bounds.Origin);
	Box->SetVisibility(false);
	Box->SetHiddenInGame(true);
	Actor->AddInstanceComponent(Box);
	Box->RegisterComponent();
	EnableBlockingCollision(Box, false);
	return Box;
}

// ---- Legacy station graybox identification ------------------------------
// The level still contains the old modern roadside-station graybox.
// Runtime labels are BP_GrayCube, so parts are matched by the known
// location+scale table. Every matched actor is hidden AND stripped of
// collision: no invisible canopy / pump / storefront walls may remain
// inside the western play space.
struct FLegacyPart { FVector Location; FVector Scale; };
const FLegacyPart LegacyStationParts[] = {
	{ FVector(0.0f, 400.0f, 105.0f), FVector(12.0f, 10.0f, 0.1f) },
	{ FVector(0.0f, 900.0f, 250.0f), FVector(12.0f, 0.2f, 3.0f) },
	{ FVector(-600.0f, 400.0f, 250.0f), FVector(0.2f, 10.0f, 3.0f) },
	{ FVector(600.0f, 400.0f, 250.0f), FVector(0.2f, 10.0f, 3.0f) },
	{ FVector(-400.0f, -100.0f, 250.0f), FVector(4.0f, 0.2f, 3.0f) },
	{ FVector(400.0f, -100.0f, 250.0f), FVector(4.0f, 0.2f, 3.0f) },
	{ FVector(0.0f, -100.0f, 380.0f), FVector(2.0f, 0.25f, 0.4f) },
	{ FVector(-100.0f, -100.0f, 240.0f), FVector(0.25f, 0.25f, 2.8f) },
	{ FVector(100.0f, -100.0f, 240.0f), FVector(0.25f, 0.25f, 2.8f) },
	{ FVector(0.0f, 400.0f, 420.0f), FVector(12.5f, 10.5f, 0.15f) },
	{ FVector(0.0f, -120.0f, 405.0f), FVector(12.8f, 0.4f, 0.2f) },
	{ FVector(0.0f, 920.0f, 405.0f), FVector(12.8f, 0.4f, 0.2f) },
	{ FVector(-250.0f, -115.0f, 280.0f), FVector(1.6f, 0.08f, 1.2f) },
	{ FVector(250.0f, -115.0f, 280.0f), FVector(1.6f, 0.08f, 1.2f) },
	{ FVector(0.0f, -200.0f, 550.0f), FVector(20.0f, 16.0f, 0.2f) },
	{ FVector(0.0f, 580.0f, 565.0f), FVector(20.2f, 0.35f, 0.45f) },
	{ FVector(0.0f, -980.0f, 565.0f), FVector(20.2f, 0.35f, 0.45f) },
	{ FVector(1000.0f, -200.0f, 565.0f), FVector(0.35f, 16.2f, 0.45f) },
	{ FVector(-1000.0f, -200.0f, 565.0f), FVector(0.35f, 16.2f, 0.45f) },
	{ FVector(-900.0f, -900.0f, 325.0f), FVector(0.4f, 0.4f, 4.5f) },
	{ FVector(900.0f, -900.0f, 325.0f), FVector(0.4f, 0.4f, 4.5f) },
	{ FVector(-900.0f, 500.0f, 325.0f), FVector(0.4f, 0.4f, 4.5f) },
	{ FVector(900.0f, 500.0f, 325.0f), FVector(0.4f, 0.4f, 4.5f) },
	{ FVector(-300.0f, -200.0f, 115.0f), FVector(3.0f, 1.5f, 0.3f) },
	{ FVector(200.0f, -200.0f, 115.0f), FVector(3.0f, 1.5f, 0.3f) },
	{ FVector(-300.0f, -200.0f, 220.0f), FVector(0.8f, 0.6f, 1.8f) },
	{ FVector(200.0f, -200.0f, 220.0f), FVector(0.8f, 0.6f, 1.8f) },
	{ FVector(-300.0f, -200.0f, 320.0f), FVector(1.0f, 0.7f, 0.35f) },
	{ FVector(200.0f, -200.0f, 320.0f), FVector(1.0f, 0.7f, 0.35f) },
	{ FVector(-900.0f, -200.0f, 400.0f), FVector(0.5f, 0.5f, 6.0f) },
	{ FVector(-900.0f, -200.0f, 750.0f), FVector(4.0f, 0.3f, 2.0f) },
	{ FVector(-900.0f, -200.0f, 620.0f), FVector(2.0f, 0.2f, 1.0f) },
	{ FVector(-400.0f, -450.0f, 108.0f), FVector(10.0f, 0.35f, 0.16f) },
	{ FVector(400.0f, -450.0f, 108.0f), FVector(10.0f, 0.35f, 0.16f) },
	{ FVector(-160.0f, -40.0f, 140.0f), FVector(0.5f, 0.5f, 0.8f) },
	{ FVector(180.0f, -30.0f, 155.0f), FVector(1.2f, 0.8f, 1.1f) },
	{ FVector(0.0f, -100.0f, 75.0f), FVector(36.0f, 32.0f, 0.5f) },
};

bool IsLegacyStationActor(const AActor* Actor)
{
#if WITH_EDITOR
	const FString Label = Actor->GetActorLabel();
#else
	// GetActorLabel is editor-only; in a packaged/game build the actor
	// name still carries BP_GrayCube, and the location+scale table
	// below covers the labelled parts.
	const FString Label = Actor->GetName();
#endif
	if (Label.StartsWith(TEXT("GS_")) || Label.StartsWith(TEXT("BP_GrayCube"))
		|| Label.StartsWith(TEXT("StoreCeilLight")))
	{
		return true;
	}
	const FVector Loc = Actor->GetActorLocation();
	const FVector Scale = Actor->GetActorScale3D();
	for (const FLegacyPart& Part : LegacyStationParts)
	{
		const float Score = FVector::Dist(Loc, Part.Location)
			+ 200.0f * FVector::Dist(Scale, Part.Scale);
		if (Score < 60.0f)
		{
			return true;
		}
	}
	return false;
}

// ---- Fab building component classification ------------------------------
bool NameContainsAny(const FString& Name, std::initializer_list<const TCHAR*> Needles)
{
	for (const TCHAR* Needle : Needles)
	{
		if (Name.Contains(Needle))
		{
			return true;
		}
	}
	return false;
}

/** Door / gate leaves: hidden and stripped so the doorway is open. */
bool IsDoorLeafName(const FString& LowerName)
{
	if (NameContainsAny(LowerName,
		{ TEXT("frame"), TEXT("lintel"), TEXT("threshold"), TEXT("hinge"), TEXT("jamb") }))
	{
		return false;
	}
	return LowerName.Contains(TEXT("door")) || LowerName.Contains(TEXT("gate"));
}

bool IsPassThroughName(const FString& LowerName)
{
	return NameContainsAny(LowerName,
		{ TEXT("rug"), TEXT("carpet"), TEXT("curtain"), TEXT("decal"), TEXT("cobweb"),
		  TEXT("dust"), TEXT("smoke"), TEXT("lightshaft"), TEXT("text"),
		  TEXT("foliage"), TEXT("leaf"), TEXT("plant") });
}

bool IsStructuralName(const FString& LowerName)
{
	return NameContainsAny(LowerName,
		{ TEXT("wall"), TEXT("floor"), TEXT("roof"), TEXT("stair"),
		  TEXT("porch"), TEXT("deck"), TEXT("foundation"), TEXT("pillar"),
		  TEXT("post"), TEXT("beam"), TEXT("frame"), TEXT("window"),
		  TEXT("glass"), TEXT("chimney"), TEXT("balcony") });
}

bool IsFurnitureName(const FString& LowerName)
{
	return NameContainsAny(LowerName,
		{ TEXT("shelf"), TEXT("desk"), TEXT("table"), TEXT("chair"),
		  TEXT("counter"), TEXT("barrel"), TEXT("crate"), TEXT("stove"),
		  TEXT("bed"), TEXT("cabinet"), TEXT("wardrobe"), TEXT("register"),
		  TEXT("box"), TEXT("sack"), TEXT("stool"), TEXT("bench") });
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
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (bApplied && AppliedWorld.Get() == World)
	{
		return;
	}
	if (AppliedWorld.Get() != World)
	{
		// New world after travel (host room ServerTravel, client join,
		// return to menu): previous world's scene is gone, re-run.
		bApplied = false;
		Elapsed = 0.0f;
		AppliedWorld = World;
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN art pass re-arm for new world %s"), *World->GetName());
	}
	Elapsed += DeltaTime;
	// Wait for the level actors to exist.
	if (Elapsed < 0.5f)
	{
		return;
	}
	ApplyArtPass();
	bApplied = true;
}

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
		UE_LOG(LogNightmareArt, Warning, TEXT("WESTERN PASS skipped: BasicShapeMaterial not found"));
		return;
	}
	const float GroundZ = Layout::GroundZ;

	// ---- 1. Retire the modern station ----------------------------------
	// Hide every legacy graybox actor and strip its collision, so the
	// canopy, pumps, modern storefront and tall sign leave neither
	// visuals nor invisible walls in the western scene. The imported
	// modern station mesh set is simply never spawned any more.
	int32 LegacyHidden = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsLegacyStationActor(Actor))
		{
			continue;
		}
		Actor->SetActorHiddenInGame(true);
		TArray<UPrimitiveComponent*> Prims;
		Actor->GetComponents<UPrimitiveComponent>(Prims);
		for (UPrimitiveComponent* Prim : Prims)
		{
			Prim->SetVisibility(false, true);
			Prim->SetHiddenInGame(true, true);
			DisableCollision(Prim);
		}
		if (APointLight* LightActor = Cast<APointLight>(Actor))
		{
			if (ULightComponent* Light = LightActor->GetLightComponent())
			{
				Light->SetIntensity(0.0f);
				Light->SetVisibility(false);
			}
		}
		++LegacyHidden;
	}
	UE_LOG(LogNightmareArt, Display, TEXT("WESTERN legacy station hidden=%d"), LegacyHidden);

	// ---- 2. Dusk lighting, fog, grade -----------------------------------
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		if (ULightComponent* Light = It->GetLightComponent())
		{
			Light->SetLightColor(FLinearColor(0.62f, 0.72f, 0.95f));
			Light->SetIntensity(1.45f);
		}
		It->SetActorRotation(FRotator(-32.0f, 45.0f, 0.0f));
	}
	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(
		ASkyLight::StaticClass(), FVector(0, 0, 800), FRotator::ZeroRotator))
	{
		if (USkyLightComponent* SkyComp = Sky->GetLightComponent())
		{
			SkyComp->SetIntensity(0.68f);
			SkyComp->SetLightColor(FLinearColor(0.55f, 0.62f, 0.8f));
			SkyComp->RecaptureSky();
		}
	}
	// Dense moonlit fog is the user-approved baseline (PIE 2026-12-20:
	// visibility about half a building, ~10m). The western-town batch
	// silently thinned it to 0.012 for building readability and the
	// user reported the fog gone (2026-12-23); restore the baseline.
	AExponentialHeightFog* FogActor = nullptr;
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { FogActor = *It; break; }
	if (!FogActor)
	{
		FogActor = World->SpawnActor<AExponentialHeightFog>(
			AExponentialHeightFog::StaticClass(), FVector(0, 0, GroundZ), FRotator::ZeroRotator);
	}
	if (FogActor)
	{
		if (UExponentialHeightFogComponent* Fog = FogActor->GetComponent())
		{
			FogActor->SetActorLocation(FVector(0, 0, GroundZ));
			// Density stays at the user-approved 0.50 baseline.
			// Layering (2026-12-23 ground-detail batch): a 2.5m
			// clear bubble keeps near-ground detail readable, and
			// height falloff makes the fog hug the ground so
			// rooftops read as a thinner layer above it. Both are
			// flagged for PIE judgement; density is untouched.
			Fog->SetFogDensity(0.50f);
			Fog->SetStartDistance(250.0f);
			Fog->SetFogInscatteringColor(FLinearColor(0.34f, 0.40f, 0.46f));
			Fog->SetFogHeightFalloff(0.0035f);
			Fog->SetFogMaxOpacity(1.0f);
			Fog->FogCutoffDistance = 0.0f;
			Fog->bEnableVolumetricFog = true;
			Fog->VolumetricFogExtinctionScale = 4.0f;
			Fog->SetVisibility(true);
			Fog->MarkRenderStateDirty();
			if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Fog")))
			{
				CVar->Set(1, ECVF_SetByCode);
			}
			UE_LOG(LogNightmareArt, Display, TEXT("WESTERN fog density=%f startDistance=%f"), Fog->FogDensity, Fog->StartDistance);
		}
	}
	if (APostProcessVolume* PP = World->SpawnActor<APostProcessVolume>(
		APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator))
	{
		PP->bUnbound = true;
		FPostProcessSettings& S = PP->Settings;
		S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(0.56f, 0.60f, 0.50f, 1.0f);
		S.bOverride_ColorContrast = true; S.ColorContrast = FVector4(1.10f, 1.08f, 1.05f, 1.0f);
		S.bOverride_ColorGain = true; S.ColorGain = FVector4(0.98f, 1.01f, 0.92f, 1.0f);
		S.bOverride_ColorGamma = true; S.ColorGamma = FVector4(0.98f, 1.0f, 0.95f, 1.0f);
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.52f;
		S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.30f;
		S.bOverride_SceneFringeIntensity = true; S.SceneFringeIntensity = 0.22f;
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = -0.35f;
	}

	// ---- Spawn helpers ----------------------------------------------------
	TMap<uint32, UMaterialInstanceDynamic*> MaterialCache;
	auto GetMaterial = [&](const FLinearColor& Color) -> UMaterialInstanceDynamic*
	{
		const uint32 Key = (uint32(FMath::Clamp(Color.R, 0.0f, 1.0f) * 255.0f) << 16)
			| (uint32(FMath::Clamp(Color.G, 0.0f, 1.0f) * 255.0f) << 8)
			| uint32(FMath::Clamp(Color.B, 0.0f, 1.0f) * 255.0f);
		if (UMaterialInstanceDynamic** Found = MaterialCache.Find(Key))
		{
			return *Found;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		MaterialCache.Add(Key, Mid);
		return Mid;
	};
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (!CubeMesh || !SphereMesh || !CylinderMesh || !ConeMesh)
	{
		UE_LOG(LogNightmareArt, Warning, TEXT("WESTERN PASS skipped: basic shape meshes missing"));
		return;
	}

	// Primitive with explicit size in cm (basic shapes are 100cm).
	auto SpawnPrim = [&](UStaticMesh* Mesh, const FVector& Loc, const FVector& SizeCm,
		const FLinearColor& Color, const FRotator& Rot, bool bBlock, bool bVisible = true)
		-> AStaticMeshActor*
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(Loc, Rot, P);
		if (!A)
		{
			return nullptr;
		}
		UStaticMeshComponent* Comp = A->GetStaticMeshComponent();
		// AStaticMeshActor ships Static, and a Static root refuses
		// the scale below: every prim stayed a 100cm cube, so the
		// ground sheets never covered the level floor and PIE
		// 2026-12-26 showed bare checkerboard tiles everywhere
		// (user: all broken). Movable FIRST for the transform,
		// Static after placement for the draw path (late PERFCAP:
		// Draw thread 14.26ms = Frame, GPU only 8.06, 1351 draws).
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetStaticMesh(Mesh);
		Comp->SetMaterial(0, GetMaterial(Color));
		A->SetActorScale3D(SizeCm / 100.0f);
		Comp->SetMobility(EComponentMobility::Static);
		Comp->SetVisibility(bVisible);
		Comp->SetHiddenInGame(!bVisible);
		// Perf (2026-12-23 profile: draw-thread bound, 831 draws):
		// small dressing does not cast into the virtual shadow map
		// and nothing occludes; fog hides beyond ~15m in gameplay.
		Comp->SetCastShadow(SizeCm.GetMax() > 260.0f);
		Comp->bUseAsOccluder = false;
		Comp->bAffectDistanceFieldLighting = false;
		// Draw-call trim 2026-12-26 (late draws 1647-1725): small
		// dressing culls at 50m, building-scale pieces stay.
		Comp->SetCachedMaxDrawDistance(
			SizeCm.GetMax() > 260.0f ? 22000.0f : 5000.0f);
		if (bBlock)
		{
			EnableBlockingCollision(Comp, false);
		}
		else
		{
			DisableCollision(Comp);
		}
		return A;
	};
	auto SpawnBox = [&](const FVector& Loc, const FVector& SizeCm,
		const FLinearColor& Color, bool bBlock = true, const FRotator& Rot = FRotator::ZeroRotator)
		-> AStaticMeshActor*
	{
		return SpawnPrim(CubeMesh, Loc, SizeCm, Color, Rot, bBlock);
	};

	// Fab / imported model by local path only. Missing assets degrade
	// to a log line and a false return so callers can fall back to
	// code-built western geometry; nothing here is committed.
	TSet<FString> MissingLogged;
	auto SpawnModel = [&](const TCHAR* MeshPath, const FVector& Loc, float Scale,
		float Yaw, bool bBlock) -> bool
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
		if (!Mesh)
		{
			if (!MissingLogged.Contains(MeshPath))
			{
				MissingLogged.Add(MeshPath);
				UE_LOG(LogNightmareArt, Warning,
					TEXT("WESTERN MISSING %s (fallback geometry)"), MeshPath);
			}
			return false;
		}
		FVector SpawnLoc = Loc;
		SpawnLoc.Z -= (Mesh->GetBounds().Origin.Z - Mesh->GetBounds().BoxExtent.Z) * Scale;
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Prop = World->SpawnActor<AStaticMeshActor>(
			SpawnLoc, FRotator(0.0f, Yaw, 0.0f), P);
		if (!Prop)
		{
			return false;
		}
		UStaticMeshComponent* Comp = Prop->GetStaticMeshComponent();
		Comp->SetMobility(EComponentMobility::Movable); // scale below; see SpawnPrim
		Comp->SetStaticMesh(Mesh);
		Comp->SetVisibility(true);
		Comp->bUseAsOccluder = false;
		Comp->SetCachedMaxDrawDistance(8000.0f); // props, fog-capped
		Prop->SetActorScale3D(FVector(Scale));
		Comp->SetMobility(EComponentMobility::Static); // see SpawnPrim
		if (bBlock)
		{
			EnableBlockingCollision(Comp, true);
			AddBoundsCollisionBox(Prop, Mesh->GetBounds());
		}
		else
		{
			DisableCollision(Comp);
			Comp->SetCollisionProfileName(TEXT("NoCollision"));
			Prop->SetActorEnableCollision(false);
			UE_LOG(LogNightmareArt, Display,
				TEXT("PROPLOC nocollision %s enabled=%d actorCollision=%d"),
				MeshPath, (int32)Comp->GetCollisionEnabled(),
				Prop->GetActorEnableCollision() ? 1 : 0);
		}
		UE_LOG(LogNightmareArt, Display, TEXT("PROPLOC static %s at (%.0f,%.0f,%.0f) size=(%.0fx%.0fx%.0f) origin=(%.0f,%.0f,%.0f)"), MeshPath, Loc.X, Loc.Y, SpawnLoc.Z, Mesh->GetBounds().BoxExtent.X*2, Mesh->GetBounds().BoxExtent.Y*2, Mesh->GetBounds().BoxExtent.Z*2, Mesh->GetBounds().Origin.X, Mesh->GetBounds().Origin.Y, Mesh->GetBounds().Origin.Z);
		return true;
	};

	// Trace the real floor surface near a desired Z so props align
	// to wall/floor by measured dimensions, not guessed GroundZ
	// (PIE 2026-12-26 candelabra sunk / chest lost). Returns the
	// upward-facing hit closest to DesiredZ, else DesiredZ.
	auto TraceFloorZ = [&](const TCHAR* Label, float X, float Y,
		float DesiredZ) -> float
	{
		TArray<FHitResult> Hits;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmarePropFloor), false);
		World->LineTraceMultiByChannel(Hits,
			FVector(X, Y, DesiredZ + 700.0f),
			FVector(X, Y, GroundZ - 80.0f), ECC_WorldStatic, Params);
		float BestZ = DesiredZ;
		float BestDelta = 1e9f;
		FString BestActor;
		for (const FHitResult& Hit : Hits)
		{
			if (Hit.ImpactNormal.Z < 0.7f) { continue; }
			const float Delta = FMath::Abs(
				static_cast<float>(Hit.ImpactPoint.Z) - DesiredZ);
			if (Delta < BestDelta)
			{
				BestDelta = Delta;
				BestZ = static_cast<float>(Hit.ImpactPoint.Z);
				BestActor = Hit.GetActor() ? Hit.GetActor()->GetName() : TEXT("?");
			}
		}
		UE_LOG(LogNightmareArt, Display,
			TEXT("FLOORTRACE %s xy=(%.0f,%.0f) desired=%.0f floor=%.0f delta=%.0f actor=%s hits=%d"),
			Label, X, Y, DesiredZ, BestZ, BestDelta, *BestActor, Hits.Num());
		return (BestDelta <= 220.0f) ? BestZ : DesiredZ;
	};

	// Movable physics prop (user 2026-12-25/26: Dekogon items
	// must be pushable physics movable objects, mass is the
	// parameter). Uses ANightmareDestructibleCrate as the generic
	// physics-prop actor (static mesh component root -- the
	// proven render path; box-root+attached mesh rendered
	// nothing) with effectively infinite health, so these props
	// shove/topple but do not break. Loc.Z is the resting surface.
	auto SpawnPhysicsModel = [&](const TCHAR* MeshPath, const FVector& Loc,
		float Yaw, float MassKg, const FName& Tag = TEXT("MovableProp"),
		float Health = 100000.0f, bool bAnchored = false) -> bool
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
		if (!Mesh)
		{
			UE_LOG(LogNightmareArt, Warning, TEXT("WESTERN MISSING %s"), MeshPath);
			return false;
		}
		const FBoxSphereBounds B = Mesh->GetBounds();
		const FVector SpawnLoc(Loc.X, Loc.Y,
			Loc.Z - (B.Origin.Z - B.BoxExtent.Z) + 2.0f);
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmareDestructibleCrate* Prop =
			World->SpawnActor<ANightmareDestructibleCrate>(
				SpawnLoc, FRotator(0.0f, Yaw, 0.0f), P);
		if (!Prop)
		{
			return false;
		}
		Prop->InitCrate(Mesh, 1.0f, Health, MassKg, Tag);
		if (bAnchored) { Prop->SetAnchored(true); }
		UE_LOG(LogNightmareArt, Display,
			TEXT("PROPLOC movable-physics %s at (%.0f,%.0f,%.0f) mass=%.0f size=(%.0fx%.0fx%.0f) origin=(%.0f,%.0f,%.0f)"),
			MeshPath, Loc.X, Loc.Y, Loc.Z, MassKg,
			B.BoxExtent.X * 2.0f, B.BoxExtent.Y * 2.0f, B.BoxExtent.Z * 2.0f,
			B.Origin.X, B.Origin.Y, B.Origin.Z);
		return true;
	};

	// Upright hexagonal coffin: SM_Coffin_01a is the flat lid
	// (75x217x6cm probed 2026-12-26), 01b the open body
	// (77x217x51). Both pivots sit on the BACK face (geometry
	// local Z 0..depth, length local Y centred), so the lid pivot
	// must sit a full body-depth in front of the body pivot or it
	// ends up recessed inside the open body and the pair reads as
	// a trough from the player view (PIE 2026-12-26). Roll -90
	// stands local +Y up and faces local +Z (the opening/lid)
	// toward -Y at yaw 0; LeanDeg tips the top back against its
	// support. Loc is the ground contact point of the back-bottom
	// edge. Blocking collision, not pushable physics (same honest
	// tradeoff as SpawnPhysicsModel).
	auto SpawnUprightCoffin = [&](const FVector& Loc, float Yaw, float LeanDeg) -> bool
	{
		UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/OldWest/VOL2/Meshes/SM_Coffin_01b.SM_Coffin_01b"));
		UStaticMesh* Lid = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/OldWest/VOL2/Meshes/SM_Coffin_01a.SM_Coffin_01a"));
		if (!Body || !Lid) { UE_LOG(LogNightmareArt, Warning, TEXT("WESTERN MISSING coffin body/lid")); return false; }
		const FRotator Rot(0.0f, Yaw, -90.0f + LeanDeg);
		const float HalfLen = Body->GetBounds().BoxExtent.Y;
		const float Depth = Body->GetBounds().BoxExtent.Z * 2.0f;
		const FVector LengthDir = Rot.RotateVector(FVector(0.0f, 1.0f, 0.0f));
		const FVector BodyPivot = Loc + LengthDir * HalfLen + FVector(0.0f, 0.0f, 3.0f);
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmareDestructibleCrate* Prop =
			World->SpawnActor<ANightmareDestructibleCrate>(BodyPivot, Rot, P);
		if (!Prop) return false;
		// Pushable + destructible physics compound (PIE
		// 2026-12-26: static upright coffins could not be
		// interacted with; 2026-12-30 sleep batch: 100hp =
		// two default projectile hits, same as crates/barrels,
		// 80kg medium-prop mass, ~7 debris planks, no respawn).
		Prop->InitCrate(Body, 1.0f, 100.0f, 80.0f, TEXT("CoffinProp"));
		Prop->AttachExtraMesh(Lid, FVector(0.0f, 0.0f, Depth));
		Prop->SetStartStaticUntilShove();
		UE_LOG(LogNightmareArt, Display, TEXT("PROPLOC upright coffin destructible hp=100 mass=80 ground=(%.0f,%.0f,%.0f) yaw=%.0f lean=%.0f"),
			Loc.X, Loc.Y, Loc.Z, Yaw, LeanDeg);
		return true;
	};

	// Single lying coffin (proper body+lid) at the old trough
	// spot south of the water tower, to test visual feel
	// (2026-12-26). Mesh local axes already lie flat: width X
	// 77, length Y 217, depth/opening Z 51 with pivot on the
	// back face (Z 0..51), so identity rotation rests the back
	// on the floor and the lid sits on top at +51 Z. The old
	// pitch -90 turned the width vertical (sunk 38cm, opening
	// sideways) and read as a trough. Pushable + destructible
	// physics compound (body simulates, lid attached visual),
	// 80kg, 100hp = two default projectile hits (2026-12-30).
	auto SpawnLyingCoffin = [&](const FVector& Loc, float Yaw) -> bool
	{
		UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/OldWest/VOL2/Meshes/SM_Coffin_01b.SM_Coffin_01b"));
		UStaticMesh* Lid = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/OldWest/VOL2/Meshes/SM_Coffin_01a.SM_Coffin_01a"));
		if (!Body || !Lid) return false;
		const FBoxSphereBounds B = Body->GetBounds();
		const float Depth = B.BoxExtent.Z * 2.0f;
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmareDestructibleCrate* Prop =
			World->SpawnActor<ANightmareDestructibleCrate>(
				FVector(Loc.X, Loc.Y, Loc.Z + 2.0f),
				FRotator(0.0f, Yaw, 0.0f), P);
		if (!Prop) return false;
		Prop->InitCrate(Body, 1.0f, 100.0f, 80.0f, TEXT("CoffinProp"));
		Prop->AttachExtraMesh(Lid, FVector(0.0f, 0.0f, Depth));
		UE_LOG(LogNightmareArt, Display,
			TEXT("PROPLOC lying coffin destructible hp=100 mass=80 at=(%.0f,%.0f,%.0f) size=(%.0fx%.0fx%.0f) lidZ=+%.0f"),
			Loc.X, Loc.Y, Loc.Z, B.BoxExtent.X * 2.0f,
			B.BoxExtent.Y * 2.0f, Depth, Depth);
		return true;
	};

	// Instanced scatter: one draw call per mesh type, no shadow, no
	// collision. Used for ground detail (stains/ruts/footprints/
	// gravel/scrub) and the distant backdrop ring alike.
	auto SpawnISM = [&](const TCHAR* MeshPath, const TArray<FTransform>& Xforms,
		UMaterialInterface* OverrideMat = nullptr,
		float MaxDrawDistance = 40000.0f) -> int32
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
		if (!Mesh || Xforms.Num() == 0)
		{
			UE_LOG(LogNightmareArt, Warning, TEXT("WESTERN ISM missing %s"), MeshPath);
			return 0;
		}
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Holder = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(Holder);
		ISM->SetMobility(EComponentMobility::Movable);
		ISM->SetStaticMesh(Mesh);
		if (OverrideMat)
		{
			ISM->SetMaterial(0, OverrideMat);
		}
		ISM->SetCastShadow(false);
		ISM->bUseAsOccluder = false;
		ISM->bAffectDistanceFieldLighting = false;
		ISM->SetCachedMaxDrawDistance(MaxDrawDistance);
		DisableCollision(ISM);
		Holder->AddInstanceComponent(ISM);
		ISM->RegisterComponent();
		for (const FTransform& Xf : Xforms)
		{
			ISM->AddInstance(Xf, true);
		}
		return Xforms.Num();
	};

	auto SpawnWarmLight = [&](const FVector& Loc, float Intensity, float Radius)
	{
		if (APointLight* LightActor = World->SpawnActor<APointLight>(
			APointLight::StaticClass(), Loc, FRotator::ZeroRotator))
		{
			if (UPointLightComponent* Light =
				Cast<UPointLightComponent>(LightActor->GetLightComponent()))
			{
				Light->SetLightColor(FLinearColor(1.0f, 0.56f, 0.24f));
				Light->SetIntensity(Intensity);
				Light->SetAttenuationRadius(Radius);
				Light->SetCastShadows(false);
				// Lanterns keep volumetric injection (mood), but
				// cull past 70m: menu/far views skip the froxel work.
				Light->MaxDrawDistance = 7000.0f;
			}
		}
	};

	// Painted wooden-sign lettering: warm cream, no glow.
	auto SpawnSignText = [&](const FString& Text, const FVector& Loc, float Size,
		float Yaw = -90.0f)
	{
		if (ATextRenderActor* Sign = World->SpawnActor<ATextRenderActor>(
			ATextRenderActor::StaticClass(), Loc, FRotator(0.0f, Yaw, 0.0f)))
		{
			UTextRenderComponent* Comp = Sign->GetTextRender();
			Comp->SetText(FText::FromString(Text));
			Comp->SetWorldSize(Size);
			Comp->SetTextRenderColor(FColor(232, 214, 178));
			Comp->SetHorizontalAlignment(EHTA_Center);
			Comp->SetVerticalAlignment(EVRTA_TextCenter);
		}
	};

	// Western timber palette.
	const FLinearColor Sand(0.30f, 0.23f, 0.15f);
	const FLinearColor DirtStreet(0.26f, 0.19f, 0.12f);
	const FLinearColor DirtRut(0.17f, 0.12f, 0.08f);
	const FLinearColor WoodWall(0.36f, 0.25f, 0.15f);
	const FLinearColor WoodWallAlt(0.32f, 0.22f, 0.13f);
	const FLinearColor WoodDark(0.22f, 0.15f, 0.09f);
	const FLinearColor WoodTrim(0.52f, 0.42f, 0.28f);
	const FLinearColor WoodRoof(0.18f, 0.13f, 0.09f);
	const FLinearColor BoardwalkWood(0.34f, 0.24f, 0.15f);
	const FLinearColor WindowDark(0.05f, 0.08f, 0.11f);
	const FLinearColor RockGrey(0.32f, 0.29f, 0.26f);
	const FLinearColor CactusGreen(0.16f, 0.32f, 0.18f);
	const FLinearColor ScrubOlive(0.20f, 0.26f, 0.13f);
	const FLinearColor HayTan(0.55f, 0.44f, 0.24f);

	// ---- 3. Ground, dirt street, boardwalk ------------------------------
	// Textured ground zones (2026-12-23, user: no plain surfaces).
	// Reference method (L4D2 Chernobyl campaign page): layered ground
	// breakup -- soil / road / paths / vegetation -- and a distant
	// silhouette ring, borrowing the method, not any asset. Materials:
	// local WesterTown soil/terrace instances (Fab, local only) with
	// CC0 ambientCG asphalt/concrete fallbacks, flat colour last.
	auto LoadMat = [](const TCHAR* Path) -> UMaterialInterface*
	{
		return LoadObject<UMaterialInterface>(nullptr, Path);
	};
	// World-space procedural ground (2026-12-23 fix): the WesterTown
	// soil/asphalt instances on huge scaled cubes showed obvious
	// checkerboard tiling in PIE, and the dry-grass turf was too dark
	// to see. These materials sample noise in world XY (no UVs, no
	// tiling, no checker) and bake dry-grass tint into the soil.
	// WesterTown/CC0 stay as fallbacks only.
	// Western real-texture ground (PIE 2026-12-25: procedural noise
	// read as smooth asphalt, style-inconsistent). Local-only
	// materials sampling WesterTown dirt/plank/rock textures in
	// world XY; procedural world materials are the fallback.
	UMaterialInterface* SoilWorld = LoadMat(TEXT("/Game/Art/Materials/WesternLocal/M_WesternDirtWorld.M_WesternDirtWorld"));
	if (!SoilWorld) { SoilWorld = LoadMat(TEXT("/Game/Art/Materials/M_GroundSoilWorld.M_GroundSoilWorld")); }
	UMaterialInterface* StreetWorld = LoadMat(TEXT("/Game/Art/Materials/WesternLocal/M_WesternStreetWorld.M_WesternStreetWorld"));
	if (!StreetWorld) { StreetWorld = LoadMat(TEXT("/Game/Art/Materials/M_GroundStreetWorld.M_GroundStreetWorld")); }
	UMaterialInterface* PathWorld = LoadMat(TEXT("/Game/Art/Materials/WesternLocal/M_WesternPathWorld.M_WesternPathWorld"));
	if (!PathWorld) { PathWorld = LoadMat(TEXT("/Game/Art/Materials/M_GroundPathWorld.M_GroundPathWorld")); }
	UMaterialInterface* WoodWorld = LoadMat(TEXT("/Game/Art/Materials/WesternLocal/M_WesternWoodWorld.M_WesternWoodWorld"));
	if (!WoodWorld) { WoodWorld = LoadMat(TEXT("/Game/Art/Materials/M_GroundWoodWorld.M_GroundWoodWorld")); }
	UMaterialInterface* SoilDesert = LoadMat(TEXT("/Game/WesterTown/Materials/Nature/Ground/MI_Soil_Desert.MI_Soil_Desert"));
	UMaterialInterface* Soil = LoadMat(TEXT("/Game/WesterTown/Materials/Nature/Ground/MI_Soil.MI_Soil"));
	UMaterialInterface* Terrace = LoadMat(TEXT("/Game/WesterTown/Materials/Structure/Exterior/M_Building_Terrace.M_Building_Terrace"));
	UMaterialInterface* Asphalt = LoadMat(TEXT("/Game/Art/Materials/M_Asphalt025C.M_Asphalt025C"));
	UMaterialInterface* Concrete = LoadMat(TEXT("/Game/Art/Materials/M_Concrete034.M_Concrete034"));
	UMaterialInterface* SoilMat = SoilWorld ? SoilWorld : (SoilDesert ? SoilDesert : Concrete);
	UMaterialInterface* StreetMat = StreetWorld ? StreetWorld : (Asphalt ? Asphalt : Soil);
	UMaterialInterface* PathMat = PathWorld ? PathWorld : Soil;
	auto SpawnGround = [&](const FVector& Loc, const FVector& SizeCm,
		UMaterialInterface* Mat, const FLinearColor& Fallback, bool bBlock = true)
	{
		AStaticMeshActor* A = SpawnBox(Loc, SizeCm, Fallback, bBlock);
		if (A && Mat)
		{
			A->GetStaticMeshComponent()->SetMaterial(0, Mat);
			A->GetStaticMeshComponent()->SetCastShadow(false);
			A->GetStaticMeshComponent()->bAffectDistanceFieldLighting = false;
		}
		return A;
	};
	// Far desert sheet: covers the level checkerboard to the horizon
	// so no plain/blank surface shows past the fence (fog + backdrop
	// ring sit on it). Top just under the play ground.
	SpawnGround(FVector(0.0f, 300.0f, GroundZ - 16.0f),
		FVector(34000.0f, 30000.0f, 20.0f), SoilMat, Sand, false);
	// Play-area desert soil.
	SpawnGround(FVector(0.0f, 300.0f, GroundZ - 10.0f),
		FVector(7600.0f, 6400.0f, 20.0f), SoilMat, Sand);
	// Main street: worn asphalt/dirt road surface, east-west.
	// Ground sheets are visual only (2026-12-28 route probe): their
	// 4-8cm raised edges snagged the ground-enemy capsule (bottom
	// GroundZ+4, no step-up) across both side lanes. The play soil
	// sheet below stays the blocking floor.
	SpawnGround(FVector(0.0f, Layout::StreetCentreY, GroundZ),
		FVector(Layout::PlayHalfExtentX * 2.0f, Layout::StreetWidthY, 8.0f),
		StreetMat, DirtStreet, false);
	for (const float RutY : { -980.0f, -620.0f })
	{
		SpawnGround(FVector(0.0f, RutY, GroundZ + 5.0f),
			FVector(Layout::PlayHalfExtentX * 2.0f, 38.0f, 2.0f), PathMat, DirtRut, false);
	}
	// Boardwalk planks with terrace wood material; top 8cm over dirt.
	for (float X = -2484.0f; X <= 2484.0f; X += 92.0f)
	{
		SpawnGround(FVector(X, Layout::BoardwalkCentreY, GroundZ + 4.0f),
			FVector(86.0f, Layout::BoardwalkWidthY, 8.0f), WoodWorld,
			(FMath::RoundToInt(X) / 92) % 2 == 0 ? BoardwalkWood : WoodWallAlt, false);
	}
	SpawnBox(FVector(0.0f, Layout::BoardwalkCentreY - Layout::BoardwalkWidthY * 0.5f, GroundZ + 2.0f),
		FVector(5100.0f, 16.0f, 12.0f), WoodDark, false);
	// Backyard soil strip + dirt paths (alley, backyard facilities).
	SpawnGround(FVector(0.0f, 2050.0f, GroundZ + 1.0f),
		FVector(5400.0f, 900.0f, 4.0f), SoilMat, DirtStreet, false);
	SpawnGround(FVector(100.0f, 675.0f, GroundZ + 2.0f),
		FVector(440.0f, 2250.0f, 4.0f), PathMat, DirtStreet, false);
	SpawnGround(FVector(0.0f, 1800.0f, GroundZ + 2.0f),
		FVector(5000.0f, 260.0f, 4.0f), PathMat, DirtStreet, false);
	// PIE 2026-12-25: large-area textured zones carry the ground;
	// small pale radial discs are removed below. South apron, both
	// building fronts, garden soil and stable floor are single
	// world-space material sheets, not overlapping patch discs.
	SpawnGround(FVector(0.0f, -1520.0f, GroundZ + 1.0f),
		FVector(5400.0f, 620.0f, 4.0f), PathMat, DirtStreet, false);
	SpawnGround(FVector(-1100.0f, -20.0f, GroundZ + 1.0f),
		FVector(1900.0f, 420.0f, 4.0f), SoilMat, Sand, false);
	SpawnGround(FVector(1150.0f, 60.0f, GroundZ + 1.0f),
		FVector(1600.0f, 420.0f, 4.0f), SoilMat, Sand, false);
	SpawnGround(FVector(1150.0f, 2050.0f, GroundZ + 2.0f),
		FVector(760.0f, 700.0f, 4.0f), PathMat, DirtStreet, false);
	SpawnGround(FVector(2050.0f, 2100.0f, GroundZ + 2.0f),
		FVector(920.0f, 620.0f, 4.0f), WoodWorld, BoardwalkWood, false);
	UE_LOG(LogNightmareArt, Display,
		TEXT("WESTERN ground materials soilWorld=%d streetWorld=%d pathWorld=%d woodWorld=%d soilDesert=%d soil=%d terrace=%d asphalt=%d concrete=%d"),
		SoilWorld ? 1 : 0, StreetWorld ? 1 : 0, PathWorld ? 1 : 0, WoodWorld ? 1 : 0,
		SoilDesert ? 1 : 0, Soil ? 1 : 0, Terrace ? 1 : 0, Asphalt ? 1 : 0, Concrete ? 1 : 0);

	// ---- 3b. Ground detail: stains, ruts, footprints, puddles, gravel --
	// Near-ground breakup so the floor reads as a game surface in fog
	// (2026-12-23 user batch): high-contrast damp stains and pale dust
	// drifts, wagon ruts, footprint trails, reflective puddles, and
	// gravel/scrub ISM scatter. Materials are original procedural
	// (Scripts/import_ground_detail_materials.py); missing materials
	// degrade to no detail layer, never to plain-colour discs.
	{
		UMaterialInterface* StainMat = LoadMat(TEXT("/Game/Art/Materials/M_GroundStain.M_GroundStain"));
		UMaterialInterface* PuddleMat = LoadMat(TEXT("/Game/Art/Materials/M_GroundPuddle.M_GroundPuddle"));
		UMaterialInterface* StainDecalMat = LoadMat(TEXT("/Game/Art/Materials/M_GroundStainDecal.M_GroundStainDecal"));
		UMaterialInterface* TurfMat = LoadMat(TEXT("/Game/Art/Materials/M_DryGrassTurf.M_DryGrassTurf"));
		FRandomStream DetailRng(20261224);
		auto FlatXf = [](float X, float Y, float Z, float SizeX, float SizeY, float Yaw) {
			return FTransform(FRotator(0.0f, Yaw, 0.0f), FVector(X, Y, Z),
				FVector(SizeX / 100.0f, SizeY / 100.0f, 1.0f));
		};
		// Scatter zones: street, south apron, alley, backyard.
		auto ZonePoint = [&]() -> FVector2D {
			switch (DetailRng.RandRange(0, 3))
			{
			case 0: return FVector2D(DetailRng.FRandRange(-2600.0f, 2600.0f),
				DetailRng.FRandRange(-1250.0f, -350.0f));
			case 1: return FVector2D(DetailRng.FRandRange(-2600.0f, 2600.0f),
				DetailRng.FRandRange(-1650.0f, -1300.0f));
			case 2: return FVector2D(DetailRng.FRandRange(-250.0f, 450.0f),
				DetailRng.FRandRange(-300.0f, 1650.0f));
			default: return FVector2D(DetailRng.FRandRange(-2600.0f, 2600.0f),
				DetailRng.FRandRange(1700.0f, 2400.0f));
			}
		};
		int32 DetailCount = 0;
		if (StainMat)
		{
			TArray<FTransform> Stains;
			for (int32 i = 0; i < 20; ++i)
			{
				const FVector2D P = ZonePoint();
				const float S = DetailRng.FRandRange(90.0f, 210.0f);
				Stains.Add(FlatXf(P.X, P.Y, GroundZ + 6.0f + (i % 5),
					S, S * DetailRng.FRandRange(0.55f, 1.0f),
					DetailRng.FRandRange(0.0f, 360.0f)));
			}
			DetailCount += SpawnISM(TEXT("/Engine/BasicShapes/Plane.Plane"),
				Stains, StainMat, 9000.0f);
		}
		if (TurfMat)
		{
			// PIE 2026-12-25: turf radial discs removed (read as pale
			// snow/carpet patches); standing scrub clumps remain.
			// Standing dry scrub clumps (Fab bush at tuft scale)
			// give the turf height/silhouette in fog. (Squashed
			// straw cones were tried 2026-12-23 and read as party
			// hats in capture; removed.)
			TArray<FTransform> Clumps;
			for (int32 i = 0; i < 500; ++i)
			{
				FVector2D P;
				switch (DetailRng.RandRange(0, 3))
				{
				case 0: P = FVector2D(DetailRng.FRandRange(-2650.0f, 2650.0f),
					DetailRng.FRandRange(-1720.0f, -1200.0f)); break;
				case 1: P = FVector2D(DetailRng.FRandRange(-2650.0f, 2650.0f),
					DetailRng.FRandRange(-380.0f, 150.0f)); break;
				case 2: P = FVector2D(DetailRng.FRandRange(-2650.0f, 2650.0f),
					DetailRng.FRandRange(1680.0f, 2450.0f)); break;
				default: P = FVector2D(
					DetailRng.FRandRange(0.0f, 1.0f) < 0.5f
						? DetailRng.FRandRange(-2650.0f, -350.0f)
						: DetailRng.FRandRange(550.0f, 2650.0f),
					DetailRng.FRandRange(150.0f, 1680.0f)); break;
				}
				const float S = DetailRng.FRandRange(0.22f, 0.48f);
				Clumps.Add(FTransform(
					FRotator(0.0f, DetailRng.FRandRange(0.0f, 360.0f), 0.0f),
					FVector(P.X, P.Y, GroundZ + 2.0f), FVector(S)));
			}
			DetailCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Bush_1.SM_Fol_Bush_1"),
				Clumps, nullptr, 9000.0f);
		}
		if (StainMat)
		{
			// Wagon ruts: segmented dark lines along the street and
			// the alley, jittered so they read as worn tracks.
			TArray<FTransform> Ruts;
			for (const float RutY : { -980.0f, -620.0f })
			{
				for (float X = -2500.0f; X <= 2500.0f; X += 400.0f)
				{
					Ruts.Add(FlatXf(X + DetailRng.FRandRange(-40.0f, 40.0f),
						RutY + DetailRng.FRandRange(-14.0f, 14.0f), GroundZ + 11.0f,
						390.0f, 48.0f, DetailRng.FRandRange(-2.0f, 2.0f)));
				}
			}
			for (const float RutX : { 10.0f, 190.0f })
			{
				for (float Y = -250.0f; Y <= 1600.0f; Y += 400.0f)
				{
					Ruts.Add(FlatXf(RutX + DetailRng.FRandRange(-12.0f, 12.0f),
						Y, GroundZ + 11.0f, 390.0f, 44.0f,
						90.0f + DetailRng.FRandRange(-2.0f, 2.0f)));
				}
			}
			// Footprint trails: spawn to boardwalk, alley north,
			// backyard east-west. Alternating lateral offset.
			TArray<FTransform> Prints;
			auto Trail = [&](FVector2D From, FVector2D To) {
				const FVector2D Dir = (To - From).GetSafeNormal();
				const FVector2D Side(-Dir.Y, Dir.X);
				const float Len = (To - From).Size();
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
				for (float D = 0.0f, Step = 0.0f; D < Len; D += 78.0f, Step += 1.0f)
				{
					const FVector2D P = From + Dir * D
						+ Side * ((int32(Step) % 2 == 0) ? 17.0f : -17.0f);
					Prints.Add(FlatXf(P.X, P.Y, GroundZ + 12.0f, 36.0f, 16.0f,
						Yaw + DetailRng.FRandRange(-7.0f, 7.0f)));
				}
			};
			Trail(FVector2D(0.0f, -1450.0f), FVector2D(-120.0f, -320.0f));
			Trail(FVector2D(100.0f, -280.0f), FVector2D(60.0f, 1580.0f));
			Trail(FVector2D(-1900.0f, 1850.0f), FVector2D(1700.0f, 1920.0f));
			Trail(FVector2D(-1500.0f, -700.0f), FVector2D(1500.0f, -860.0f));
			DetailCount += SpawnISM(TEXT("/Engine/BasicShapes/Plane.Plane"),
				Ruts, StainMat, 9000.0f);
			DetailCount += SpawnISM(TEXT("/Engine/BasicShapes/Plane.Plane"),
				Prints, StainMat, 7000.0f);
		}
		if (PuddleMat)
		{
			// Reflective puddles sitting in the ruts and yard low
			// spots, each over a larger damp halo.
			TArray<FTransform> Puddles;
			TArray<FTransform> Halos;
			const FVector2D Spots[] = {
				{ -1750.0f, -970.0f }, { -820.0f, -640.0f }, { 240.0f, -990.0f },
				{ 1180.0f, -610.0f }, { 2050.0f, -960.0f }, { 90.0f, 420.0f },
				{ 40.0f, 1180.0f }, { -1250.0f, 1980.0f }, { 720.0f, 1880.0f },
				{ 1620.0f, 2150.0f }, { -420.0f, -1420.0f }, { 900.0f, -1480.0f },
			};
			for (const FVector2D& Spot : Spots)
			{
				const float D = DetailRng.FRandRange(48.0f, 82.0f);
				Puddles.Add(FTransform(
					FRotator(0.0f, DetailRng.FRandRange(0.0f, 360.0f), 0.0f),
					FVector(Spot.X, Spot.Y, GroundZ + 7.0f),
					FVector(D / 100.0f, D * 0.68f / 100.0f, 0.02f)));
				if (StainMat)
				{
					Halos.Add(FlatXf(Spot.X, Spot.Y, GroundZ + 6.0f,
						D * 1.35f, D * 1.0f, DetailRng.FRandRange(0.0f, 360.0f)));
				}
			}
			if (Halos.Num() > 0)
			{
				DetailCount += SpawnISM(TEXT("/Engine/BasicShapes/Plane.Plane"),
					Halos, StainMat, 9000.0f);
			}
			DetailCount += SpawnISM(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
				Puddles, PuddleMat, 9000.0f);
		}
		if (StainDecalMat)
		{
			// Hero decals at door fronts / well / barrels: true
			// projected decals wrap the boardwalk edge and props.
			int32 Decals = 0;
			const FVector2D HeroSpots[] = {
				{ -1100.0f, -300.0f }, { 1150.0f, -300.0f }, { -450.0f, 1980.0f },
				{ -2050.0f, -450.0f }, { 2000.0f, -460.0f }, { 100.0f, -380.0f },
				{ -1600.0f, 2050.0f }, { 1500.0f, 1800.0f },
			};
			for (const FVector2D& Spot : HeroSpots)
			{
				FActorSpawnParameters P;
				P.SpawnCollisionHandlingOverride =
					ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (ADecalActor* Decal = World->SpawnActor<ADecalActor>(
					FVector(Spot.X, Spot.Y, GroundZ + 60.0f),
					FRotator(-90.0f, DetailRng.FRandRange(0.0f, 360.0f), 0.0f), P))
				{
					Decal->SetDecalMaterial(StainDecalMat);
					const float S = DetailRng.FRandRange(180.0f, 300.0f);
					Decal->GetDecal()->DecalSize = FVector(90.0f, S, S * 0.75f);
					Decal->GetDecal()->SortOrder = 2;
					++Decals;
				}
			}
			DetailCount += Decals;
		}
		// Batch 1: tufts along street/boardwalk edges, where the
		// player actually looks; breaks the flat street slab edge.
		{
			TArray<FTransform> EdgeTufts;
			for (int32 i = 0; i < 170; ++i)
			{
				const float EdgeY = (i % 3 == 0) ? -1240.0f
					: ((i % 3 == 1) ? -360.0f : -1520.0f);
				const float S = DetailRng.FRandRange(0.20f, 0.42f);
				EdgeTufts.Add(FTransform(
					FRotator(0.0f, DetailRng.FRandRange(0.0f, 360.0f), 0.0f),
					FVector(DetailRng.FRandRange(-2620.0f, 2620.0f),
						EdgeY + DetailRng.FRandRange(-45.0f, 45.0f), GroundZ),
					FVector(S)));
			}
			DetailCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Bush_1.SM_Fol_Bush_1"),
				EdgeTufts, nullptr, 9000.0f);
		}
		// Gravel + scrub tufts hugging fence lines, street edges and
		// building fronts (ZBrush rock cluster at pebble scale, Fab
		// bush at tuft scale; both instanced, no collision/shadow).
		{
			TArray<FTransform> Gravel;
			TArray<FTransform> Tufts;
			for (int32 i = 0; i < 300; ++i)
			{
				const FVector2D P = ZonePoint();
				const float S = DetailRng.FRandRange(0.025f, 0.06f);
				Gravel.Add(FTransform(
					FRotator(0.0f, DetailRng.FRandRange(0.0f, 360.0f), 0.0f),
					FVector(P.X, P.Y, GroundZ + 2.0f), FVector(S)));
			}
			for (int32 i = 0; i < 240; ++i)
			{
				FVector2D P;
				switch (DetailRng.RandRange(0, 2))
				{
				case 0: P = FVector2D(DetailRng.FRandRange(-2650.0f, 2650.0f),
					DetailRng.FRandRange(-1720.0f, -1580.0f)); break;
				case 1: P = FVector2D(DetailRng.FRandRange(-2650.0f, 2650.0f),
					DetailRng.FRandRange(2380.0f, 2520.0f)); break;
				default: P = FVector2D(
					DetailRng.FRandRange(0.0f, 1.0f) < 0.5f
						? DetailRng.FRandRange(-2680.0f, -2540.0f)
						: DetailRng.FRandRange(2540.0f, 2680.0f),
					DetailRng.FRandRange(-1600.0f, 2400.0f)); break;
				}
				const float S = DetailRng.FRandRange(0.3f, 0.65f);
				Tufts.Add(FTransform(
					FRotator(0.0f, DetailRng.FRandRange(0.0f, 360.0f), 0.0f),
					FVector(P.X, P.Y, GroundZ), FVector(S)));
			}
			DetailCount += SpawnISM(TEXT("/Game/Art/Terrain/SM_ZB_RockCluster.SM_ZB_RockCluster"),
				Gravel, nullptr, 8000.0f);
			DetailCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Bush_1.SM_Fol_Bush_1"),
				Tufts, nullptr, 8000.0f);
			// ZBrush ground motifs (2026-12-23 batch, DynaMesh
			// sculpt): gravel clusters half-buried at edges, cracked
			// earth slabs breaking street/yard surfaces. OBJ origin
			// sits above the mesh (export Y flip), hence the Z lift
			// proportional to scale. Missing import degrades to a
			// log line via SpawnISM.
			TArray<FTransform> ZbGravel;
			TArray<FTransform> ZbCracked;
			for (int32 i = 0; i < 70; ++i)
			{
				const FVector2D P = ZonePoint();
				const float S = DetailRng.FRandRange(0.3f, 0.55f);
				ZbGravel.Add(FTransform(
					FRotator(0.0f, DetailRng.FRandRange(0.0f, 360.0f), 0.0f),
					FVector(P.X, P.Y, GroundZ + 48.0f * S), FVector(S)));
			}
			for (int32 i = 0; i < 46; ++i)
			{
				const FVector2D P = ZonePoint();
				const float S = DetailRng.FRandRange(0.45f, 0.8f);
				ZbCracked.Add(FTransform(
					FRotator(0.0f, DetailRng.FRandRange(0.0f, 360.0f), 0.0f),
					FVector(P.X, P.Y, GroundZ + 36.0f * S), FVector(S)));
			}
			DetailCount += SpawnISM(TEXT("/Game/Art/Terrain/SM_ZB_GravelCluster.SM_ZB_GravelCluster"),
				ZbGravel, nullptr, 8000.0f);
			DetailCount += SpawnISM(TEXT("/Game/Art/Terrain/SM_ZB_CrackedEarthSlab.SM_ZB_CrackedEarthSlab"),
				ZbCracked, nullptr, 8000.0f);
		}
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN ground detail instances=%d stain=%d puddle=%d decal=%d turf=%d"),
			DetailCount, StainMat ? 1 : 0,
			PuddleMat ? 1 : 0, StainDecalMat ? 1 : 0, TurfMat ? 1 : 0);
	}

	// ---- 3c. Self-made blood/grime decals (batch 4) -----------------------
	// Original procedural textures (Scripts/generate_selfmade_decals.py,
	// CC0, ThirdParty/CC0/SelfMadeDecals) imported as deferred-decal
	// materials by Scripts/import_selfmade_decals.py. NOT the rejected
	// personal-use Fab Blood Decals, NOT Megascans, NOT ZBrush.
	// Restrained storytelling set: thresholds, interiors, one street
	// pool, alley drag, backyard trail, facade drips/hand smears/grime.
	// Projection only: no collision, gameplay or spawn changes. Missing
	// materials degrade to no decal (fresh clone without the import).
	{
		struct FDecalSpot
		{
			const TCHAR* Material;
			FVector Location;
			FRotator Rotation;
			FVector Size; // X = projection depth, Y/Z = extent
		};
		auto FloorSpot = [](const TCHAR* Mat, float X, float Y, float W, float H, float Yaw)
		{
			return FDecalSpot{ Mat, FVector(X, Y, GroundZ + 40.0f),
				FRotator(0.0f, Yaw, -90.0f), FVector(140.0f, W, H) };
		};
		// Facades face south (-Y); project north into the wall (+Y).
		// Facade planes (layout header): Hotel Y=-94, CommonHouse Y=270.
		// Porch posts sit at the bounds edge; main walls are recessed
		// several metres north, so use a deep box centred past the porch.
		auto WallSpot = [](const TCHAR* Mat, float X, float Z, float W, float H)
		{
			const float WallY = (X < 0.0f) ? 120.0f : 480.0f;
			return FDecalSpot{ Mat, FVector(X, WallY, GroundZ + Z),
				FRotator(0.0f, 90.0f, 0.0f), FVector(640.0f, W, H) };
		};
		const TCHAR* Pool = TEXT("/Game/Art/Decals/M_DecalBloodPool.M_DecalBloodPool");
		const TCHAR* Splatter = TEXT("/Game/Art/Decals/M_DecalBloodSplatter.M_DecalBloodSplatter");
		const TCHAR* Drag = TEXT("/Game/Art/Decals/M_DecalBloodDrag.M_DecalBloodDrag");
		const TCHAR* Dry = TEXT("/Game/Art/Decals/M_DecalBloodDryStain.M_DecalBloodDryStain");
		const TCHAR* Prints = TEXT("/Game/Art/Decals/M_DecalBloodFootprints.M_DecalBloodFootprints");
		const TCHAR* Drips = TEXT("/Game/Art/Decals/M_DecalBloodDrips.M_DecalBloodDrips");
		const TCHAR* Hand = TEXT("/Game/Art/Decals/M_DecalBloodHandSmear.M_DecalBloodHandSmear");
		const TCHAR* Grime = TEXT("/Game/Art/Decals/M_DecalGrimeStreaks.M_DecalGrimeStreaks");
		const FDecalSpot Spots[] = {
			// Hotel: threshold pool + drag out the door, interior set.
			FloorSpot(Pool, -1100.0f, -260.0f, 260.0f, 200.0f, 20.0f),
			FloorSpot(Drag, -1040.0f, -560.0f, 430.0f, 175.0f, 96.0f),
			FloorSpot(Prints, -1100.0f, 330.0f, 520.0f, 180.0f, 90.0f),
			FloorSpot(Pool, -1380.0f, 680.0f, 300.0f, 235.0f, 140.0f),
			FloorSpot(Dry, -780.0f, 1080.0f, 390.0f, 330.0f, 55.0f),
			FloorSpot(Splatter, -1620.0f, 1150.0f, 230.0f, 230.0f, 200.0f),
			// CommonHouse: threshold drag, interior splatter + dry stain.
			FloorSpot(Drag, 1180.0f, -330.0f, 390.0f, 165.0f, 84.0f),
			FloorSpot(Splatter, 1360.0f, 720.0f, 245.0f, 245.0f, 30.0f),
			FloorSpot(Dry, 880.0f, 880.0f, 330.0f, 280.0f, 160.0f),
			FloorSpot(Prints, 1150.0f, 420.0f, 440.0f, 155.0f, 90.0f),
			// Street / alley: one pool, one splatter, crossing prints.
			FloorSpot(Pool, 320.0f, -860.0f, 245.0f, 190.0f, 75.0f),
			FloorSpot(Splatter, -620.0f, -700.0f, 205.0f, 205.0f, 310.0f),
			FloorSpot(Prints, -80.0f, -580.0f, 580.0f, 185.0f, 4.0f),
			FloorSpot(Drag, 110.0f, 720.0f, 490.0f, 185.0f, 90.0f),
			FloorSpot(Dry, 70.0f, 1380.0f, 310.0f, 265.0f, 115.0f),
			// Backyard: pool by the well side, drag + prints along path.
			FloorSpot(Pool, -460.0f, 1990.0f, 285.0f, 220.0f, 190.0f),
			FloorSpot(Drag, -1250.0f, 1910.0f, 470.0f, 180.0f, 2.0f),
			FloorSpot(Prints, 620.0f, 1915.0f, 630.0f, 190.0f, -3.0f),
			FloorSpot(Dry, 1520.0f, 2120.0f, 350.0f, 300.0f, 240.0f),
			// Facade walls: drips, hand smears, grime (beside doors).
		};
		int32 Placed = 0;
		int32 Missing = 0;
		for (const FDecalSpot& Spot : Spots)
		{
			UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, Spot.Material);
			if (!Mat)
			{
				++Missing;
				continue;
			}
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ADecalActor* Decal = World->SpawnActor<ADecalActor>(
					Spot.Location, Spot.Rotation, P))
			{
				Decal->SetDecalMaterial(Mat);
				Decal->GetDecal()->DecalSize = Spot.Size;
				Decal->GetDecal()->SortOrder = 3;
				++Placed;
			}
		}
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN selfmade decals placed=%d missing=%d"), Placed, Missing);
	}

	// ---- 3d. FabLibrary decals: Megascans blood + Dirt & Grime ----------
	// Megascans Texture Sets (Fab Standard License, agent-local only,
	// gitignored) imported by Scripts/import_fablibrary_decals.py into
	// /Game/Art/Decals/Megascans; Dirt & Grime instances bounded-copied
	// to /Game/DirtGrimeFree (no demo maps/showcase). Hero-detail layer
	// complementing the self-made set above: scanned spatter/hand/stain
	// at doors and thresholds, dirt at corners and facade bases.
	// Projection only; missing materials degrade to no decal.
	{
		struct FDecalSpot
		{
			const TCHAR* Material;
			FVector Location;
			FRotator Rotation;
			FVector Size;
		};
		auto FloorSpot = [](const TCHAR* Mat, float X, float Y, float W, float H, float Yaw)
		{
			return FDecalSpot{ Mat, FVector(X, Y, GroundZ + 40.0f),
				FRotator(0.0f, Yaw, -90.0f), FVector(140.0f, W, H) };
		};
		// Facade planes (layout header): Hotel Y=-94, CommonHouse Y=270.
		// Porch posts sit at the bounds edge; main walls are recessed
		// several metres north, so use a deep box centred past the porch.
		auto WallSpot = [](const TCHAR* Mat, float X, float Z, float W, float H)
		{
			const float WallY = (X < 0.0f) ? 120.0f : 480.0f;
			return FDecalSpot{ Mat, FVector(X, WallY, GroundZ + Z),
				FRotator(0.0f, 90.0f, 0.0f), FVector(640.0f, W, H) };
		};
		const TCHAR* MegaSpatter = TEXT("/Game/Art/Decals/Megascans/M_MegaBloodSpatter.M_MegaBloodSpatter");
		const TCHAR* MegaHand = TEXT("/Game/Art/Decals/Megascans/M_MegaHandSmear.M_MegaHandSmear");
		const TCHAR* MegaStain = TEXT("/Game/Art/Decals/Megascans/M_MegaBloodStain.M_MegaBloodStain");
		const TCHAR* DirtA = TEXT("/Game/DirtGrimeFree/Instances/F01/MI_D01_F01_001.MI_D01_F01_001");
		const TCHAR* DirtB = TEXT("/Game/DirtGrimeFree/Instances/F02/MI_D01_F02_001.MI_D01_F02_001");
		const TCHAR* DirtC = TEXT("/Game/DirtGrimeFree/Instances/F09/MI_D01_F09_001.MI_D01_F09_001");
		const TCHAR* DirtD = TEXT("/Game/DirtGrimeFree/Instances/F07/MI_D01_F07_001.MI_D01_F07_001");
		const TCHAR* DirtE = TEXT("/Game/DirtGrimeFree/Instances/F10/MI_D01_F10_001.MI_D01_F10_001");
		const FDecalSpot Spots[] = {
			// Megascans blood: facade spatter + hand smears by doors,
			// floor stains at thresholds / street / backyard.
			FloorSpot(MegaStain, -1150.0f, -430.0f, 225.0f, 225.0f, 35.0f),
			FloorSpot(MegaStain, 1050.0f, 650.0f, 210.0f, 210.0f, 120.0f),
			FloorSpot(MegaStain, -250.0f, -770.0f, 200.0f, 200.0f, 260.0f),
			FloorSpot(MegaStain, -700.0f, 2060.0f, 215.0f, 215.0f, 80.0f),
			// Floor hero spots (walls may not receive decals on this pack;
			// boardwalk/street floors verifiably do).
			FloorSpot(MegaSpatter, -1100.0f, -420.0f, 270.0f, 270.0f, 15.0f),
			FloorSpot(MegaSpatter, 1150.0f, 60.0f, 250.0f, 250.0f, 140.0f),
			FloorSpot(MegaStain, 0.0f, -800.0f, 310.0f, 310.0f, 200.0f),
			// Porch-threshold floor blood replaces wall planes (below):
			// projected on boardwalk, cannot float at oblique angles.
			FloorSpot(MegaSpatter, -1250.0f, -260.0f, 240.0f, 240.0f, 70.0f),
			FloorSpot(MegaHand, -680.0f, -300.0f, 120.0f, 120.0f, 210.0f),
			FloorSpot(MegaSpatter, 1050.0f, 80.0f, 230.0f, 230.0f, 160.0f),
			FloorSpot(MegaHand, 1560.0f, 40.0f, 110.0f, 110.0f, 300.0f),
			// Dirt families IDed from BC thumbs 2026-12-24: F01 corner dust,
			// F02 base-edge grime, F09 soot, F07 mud clumps (shrunk), F10 pale
			// dust. AVOID F03/F05 outline halos, F08 boot print, F04 sun.
			// Dirt & grime: facade bases, thresholds, interior corners,
			// street edges, backyard path.
			FloorSpot(DirtC, -1100.0f, -180.0f, 300.0f, 220.0f, 10.0f),
			FloorSpot(DirtD, 1180.0f, -160.0f, 210.0f, 160.0f, 170.0f),
			FloorSpot(DirtE, -1500.0f, 900.0f, 330.0f, 250.0f, 65.0f),
			FloorSpot(DirtA, 1450.0f, 950.0f, 320.0f, 240.0f, 210.0f),
			FloorSpot(DirtB, -450.0f, -650.0f, 360.0f, 260.0f, 300.0f),
			FloorSpot(DirtC, 650.0f, -720.0f, 340.0f, 250.0f, 45.0f),
			FloorSpot(DirtD, -100.0f, 1980.0f, 260.0f, 190.0f, 5.0f),
			FloorSpot(DirtE, 1100.0f, 2050.0f, 350.0f, 255.0f, 190.0f),
		};
		int32 Placed = 0;
		int32 Missing = 0;
		for (const FDecalSpot& Spot : Spots)
		{
			UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, Spot.Material);
			if (!Mat)
			{
				++Missing;
				continue;
			}
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ADecalActor* Decal = World->SpawnActor<ADecalActor>(
					Spot.Location, Spot.Rotation, P))
			{
				Decal->SetDecalMaterial(Mat);
				Decal->GetDecal()->DecalSize = Spot.Size;
				Decal->GetDecal()->SortOrder = 4;
				++Placed;
			}
		}
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN fablibrary decals placed=%d missing=%d"), Placed, Missing);
		// PIE 2026-12-25 (twice): hero wall-blood planes floated.
		// The porch facade plane is an opening between posts, not a
		// wall, so any plane there hangs in fog from oblique angles
		// no matter how much it shrinks; recessed main walls are
		// porch-occluded and pack walls do not receive deferred
		// decals. Wall blood is removed; hero blood is the projected
		// floor spatter/hand spots above (boardwalk receives decals).
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN wall blood planes placed=0 (floor hero blood)"));
	}

	// ---- 4. The two buildings ---------------------------------------------
	// Fab blueprint building, made enterable:
	//  - door / gate leaves are hidden and stripped of collision, so
	//    the doorway is open with no leaf blocking it;
	//  - building-sized invisible collision volumes are disabled (they
	//    would seal the interior), walls block via complex-as-simple
	//    mesh collision instead;
	//  - authored collision is otherwise respected: structural meshes
	//    that shipped with no collision are made blocking, decor that
	//    shipped pass-through (rugs, curtains) stays pass-through;
	//  - furniture standing in the door corridor loses collision so
	//    the entry path can never be sealed by dressing.
	auto SpawnBuildingBlueprint = [&](const TCHAR* ClassPath, const FVector& Centre,
		const TCHAR* Label, float Scale = 1.0f) -> bool
	{
		UClass* Cls = LoadClass<AActor>(nullptr, ClassPath);
		if (!Cls)
		{
			UE_LOG(LogNightmareArt, Warning,
				TEXT("WESTERN MISSING building %s (%s), using fallback"), ClassPath, Label);
			return false;
		}
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// Pack facades face -Y at yaw 0: south, onto the street.
		AActor* Building = World->SpawnActor<AActor>(Cls, Centre, FRotator::ZeroRotator, P);
		if (!Building)
		{
			UE_LOG(LogNightmareArt, Warning,
				TEXT("WESTERN building spawn failed %s (%s)"), ClassPath, Label);
			return false;
		}
		// Mobility warning fix (PIE 2026-12-23: BP_B_Hotel_C_0 /
		// BP_B_CommonHouse1_C_0 DefaultSceneRoot must be Movable):
		// the pack roots ship Static, and we scale/teleport the actor
		// right after spawn. Set the root Movable FIRST, before any
		// transform change; every primitive is set Movable below.
		if (USceneComponent* Root = Building->GetRootComponent())
		{
			Root->SetMobility(EComponentMobility::Movable);
		}
		// Uniform scale about the actor origin (its ground point, so
		// the floor stays on GroundZ). The Hotel now spawns at native
		// 1.0 scale in the doubled venue (was 0.86 in the compact one).
		if (!FMath::IsNearlyEqual(Scale, 1.0f))
		{
			Building->SetActorScale3D(FVector(Scale));
		}
		// The pack blueprints' origins are not their footprint centres
		// (measured 2026-12-22: Hotel bounds centre offset (+279,+400)
		// from its origin, GeneralStore (+130,+392), CommonHouse
		// (+366,+300), which pushed buildings past the fence). Shift
		// the actor so its bounds centre lands on the layout centre;
		// the measured extents then fit inside the fence (see
		// NightmareSceneLayout). Door and prim positions are captured
		// BEFORE the teleport as offsets from the raw bounds centre,
		// so the entry corridor does not depend on whether component
		// bounds refresh in the same frame as the teleport.
		FVector RawOrigin, RawExtent;
		Building->GetActorBounds(false, RawOrigin, RawExtent);
		const FVector AlignShift(Centre.X - RawOrigin.X, Centre.Y - RawOrigin.Y, 0.0f);

		TArray<UPrimitiveComponent*> Prims;
		Building->GetComponents<UPrimitiveComponent>(Prims);
		TMap<UPrimitiveComponent*, FVector> PrimCentreOffsets;
		for (UPrimitiveComponent* Prim : Prims)
		{
			PrimCentreOffsets.Add(Prim, Prim->Bounds.Origin - RawOrigin);
		}

		// Locate the ground-floor door. In this pack the door leaves
		// are child actors (BP_Building_Door* / DoubleDoor*), not
		// components of the building itself, so prims alone never
		// find them; the child doors are opened below.
		bool bHasDoor = false;
		bool bDoorPlaneAlongY = false;
		FVector2D DoorXY = FVector2D(Centre.X, Centre.Y);
		float GroundDoorZ = TNumericLimits<float>::Max();
		TArray<UChildActorComponent*> ChildDoors;
		{
			TArray<UChildActorComponent*> ChildActors;
			Building->GetComponents<UChildActorComponent>(ChildActors);
			for (UChildActorComponent* ChildComp : ChildActors)
			{
				AActor* Child = ChildComp->GetChildActor();
				if (!Child || !IsDoorLeafName(Child->GetClass()->GetName().ToLower()))
				{
					continue;
				}
				ChildDoors.Add(ChildComp);
				FVector DoorOrigin, DoorExtent;
				Child->GetActorBounds(false, DoorOrigin, DoorExtent);
				if (DoorOrigin.Z < GroundDoorZ)
				{
					GroundDoorZ = DoorOrigin.Z;
					DoorXY = FVector2D(Centre.X + DoorOrigin.X - RawOrigin.X,
						Centre.Y + DoorOrigin.Y - RawOrigin.Y);
					bDoorPlaneAlongY = DoorExtent.Y > DoorExtent.X;
					bHasDoor = true;
				}
			}
		}
		if (!bHasDoor)
		{
			for (UPrimitiveComponent* Prim : Prims)
			{
				if (IsDoorLeafName(Prim->GetName().ToLower()))
				{
					const FVector Offset = PrimCentreOffsets[Prim];
					DoorXY = FVector2D(Centre.X + Offset.X, Centre.Y + Offset.Y);
					bDoorPlaneAlongY = Prim->Bounds.BoxExtent.Y > Prim->Bounds.BoxExtent.X;
					bHasDoor = true;
					break;
				}
			}
		}

		Building->SetActorLocation(Centre + AlignShift, false, nullptr,
			ETeleportType::TeleportPhysics);
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN building %s scale=%.2f bounds-align shift=%s rawExtent=%s"),
			Label, Scale, *AlignShift.ToCompactString(),
			*RawExtent.ToCompactString());

		// Open every child door leaf (ground and upper floors): hide
		// it and strip collision so no doorway is sealed.
		int32 ChildDoorsOpened = 0;
		for (UChildActorComponent* ChildComp : ChildDoors)
		{
			if (AActor* Child = ChildComp->GetChildActor())
			{
				if (USceneComponent* ChildRoot = Child->GetRootComponent())
				{
					ChildRoot->SetMobility(EComponentMobility::Movable);
				}
				Child->SetActorHiddenInGame(true);
				TArray<UPrimitiveComponent*> ChildPrims;
				Child->GetComponents<UPrimitiveComponent>(ChildPrims);
				for (UPrimitiveComponent* ChildPrim : ChildPrims)
				{
					ChildPrim->SetMobility(EComponentMobility::Movable);
					ChildPrim->SetVisibility(false, true);
					ChildPrim->SetHiddenInGame(true, true);
					DisableCollision(ChildPrim);
				}
				++ChildDoorsOpened;
			}
		}

		int32 DoorsOpened = 0;
		int32 SealingVolumes = 0;
		int32 StructuralEnabled = 0;
		int32 AuthoredKept = 0;
		int32 PassThrough = 0;
		int32 FurnitureCleared = 0;
		for (UPrimitiveComponent* Prim : Prims)
		{
			Prim->SetMobility(EComponentMobility::Movable);
			const FString Name = Prim->GetName().ToLower();
			const bool bIsMesh = Prim->IsA<UStaticMeshComponent>();
			const FVector Extent = Prim->Bounds.BoxExtent * 2.0f;

			if (IsDoorLeafName(Name))
			{
				Prim->SetVisibility(false, true);
				Prim->SetHiddenInGame(true, true);
				DisableCollision(Prim);
				++DoorsOpened;
				continue;
			}
			if (!bIsMesh)
			{
				// Any non-mesh prim in a building BP is an invisible
				// collision volume (box/capsule). Mesh walls block
				// instead. The old size threshold (>450x450x160)
				// left smaller volumes alive -- PIE 2026-12-26 an
				// invisible blocking cube stood in front of the
				// player inside the Hotel.
				DisableCollision(Prim);
				++SealingVolumes;
				UE_LOG(LogNightmareArt, Warning,
					TEXT("WESTERN %s invisible collision volume off: %s extent=%s"),
					Label, *Prim->GetName(), *Extent.ToCompactString());
				continue;
			}
			// Pass-through decor is classified by mesh asset name
			// too, not only component name: pack BP components are
			// often generic (StaticMeshComponent_N) while the mesh
			// is SM_Rug_*; classifying by component name alone left
			// the building's own carpet blocking, so its authored
			// collision box formed an invisible step at the carpet
			// edge -- walk-in blocked, jump-in and walk-out fine
			// (PIE 2026-12-26).
			FString MeshName;
			if (UStaticMeshComponent* MeshComp = Cast<UStaticMeshComponent>(Prim))
			{
				if (UStaticMesh* Mesh = MeshComp->GetStaticMesh())
				{
					MeshName = Mesh->GetName().ToLower();
				}
			}
			if (IsPassThroughName(Name) || IsPassThroughName(MeshName))
			{
				DisableCollision(Prim);
				++PassThrough;
				UE_LOG(LogNightmareArt, Display,
					TEXT("WESTERN %s pass-through decor collision off: comp=%s mesh=%s extent=%s"),
					Label, *Prim->GetName(), *MeshName, *Extent.ToCompactString());
				continue;
			}
			// Entry corridor: 160cm outside the door to 420cm inside,
			// along whichever axis the door plane faces (the Hotel's
			// double door is in its west wall, CommonHouse's in its
			// east wall; neither is on the south facade). Prim
			// position is the pre-teleport offset from the bounds
			// centre, landed on the layout centre.
			const FVector PrimOffset = PrimCentreOffsets[Prim];
			const FVector PrimXY(Centre.X + PrimOffset.X,
				Centre.Y + PrimOffset.Y, Prim->Bounds.Origin.Z);
			const float InteriorDir = bDoorPlaneAlongY
				? FMath::Sign(Centre.X - DoorXY.X)
				: FMath::Sign(Centre.Y - DoorXY.Y);
			const bool bInDoorCorridor = bHasDoor && (bDoorPlaneAlongY
				? FMath::Abs(PrimXY.Y - DoorXY.Y) < 110.0f
					&& (PrimXY.X - DoorXY.X) * InteriorDir >= -160.0f
					&& (PrimXY.X - DoorXY.X) * InteriorDir <= 420.0f
				: FMath::Abs(PrimXY.X - DoorXY.X) < 110.0f
					&& (PrimXY.Y - DoorXY.Y) * InteriorDir >= -160.0f
					&& (PrimXY.Y - DoorXY.Y) * InteriorDir <= 420.0f);
			if (bInDoorCorridor && IsFurnitureName(Name)
				&& Prim->Bounds.Origin.Z < GroundZ + 230.0f)
			{
				DisableCollision(Prim);
				++FurnitureCleared;
				UE_LOG(LogNightmareArt, Warning,
					TEXT("WESTERN %s furniture in door corridor, collision off: %s"),
					Label, *Prim->GetName());
				continue;
			}
			if (Prim->GetCollisionEnabled() == ECollisionEnabled::NoCollision
				&& !IsStructuralName(Name))
			{
				// Authored decor / trigger: respect it.
				++AuthoredKept;
				continue;
			}
			if (Prim->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
			{
				++StructuralEnabled;
			}
			EnableBlockingCollision(Prim, bIsMesh);
			// Rug-edge diagnostic (PIE 2026-12-26): log every
			// blocking prim overlapping the Hotel carpet area.
			{
				const FVector O = Prim->Bounds.Origin + AlignShift;
				const FVector E = Prim->Bounds.BoxExtent;
				if (O.X + E.X > -1450.0f && O.X - E.X < -750.0f
					&& O.Y + E.Y > 250.0f && O.Y - E.Y < 1050.0f
					&& O.Z + E.Z > 150.0f && O.Z - E.Z < 380.0f)
				{
					UE_LOG(LogNightmareArt, Display,
						TEXT("RUGPRIM %s comp=%s mesh=%s origin=%s extent=%s"),
						Label, *Prim->GetName(), *MeshName,
						*O.ToCompactString(), *E.ToCompactString());
				}
			}
		}

		// Placement is final: return prims/root to Static so the
		// building leaves the dynamic draw path (late PERFCAP draw
		// thread was the frame; see SpawnPrim).
		for (UPrimitiveComponent* Prim : Prims)
		{
			Prim->SetMobility(EComponentMobility::Static);
		}
		if (USceneComponent* Root = Building->GetRootComponent())
		{
			Root->SetMobility(EComponentMobility::Static);
		}
		if (!bHasDoor)
		{
			UE_LOG(LogNightmareArt, Warning,
				TEXT("WESTERN building %s: no door/gate component found; "
					"doorway relies on authored collision"), Label);
		}
		FVector BoundsOrigin, BoundsExtent;
		Building->GetActorBounds(false, BoundsOrigin, BoundsExtent);
		// Component bounds are cached from before the bounds-align
		// teleport in this same frame; the aligned centre is the
		// layout centre by construction.
		BoundsOrigin.X = Centre.X;
		BoundsOrigin.Y = Centre.Y;
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN building %s centre=%s boundsOrigin=%s extent=%s prims=%d "
				"doorsOpened=%d childDoorsOpened=%d doorXY=(%.0f,%.0f) "
				"sealingVolumesOff=%d structuralEnabled=%d "
				"authoredKept=%d passThrough=%d furnitureCleared=%d"),
			Label, *Centre.ToCompactString(), *BoundsOrigin.ToCompactString(),
			*BoundsExtent.ToCompactString(), Prims.Num(), DoorsOpened,
			ChildDoorsOpened, DoorXY.X, DoorXY.Y,
			SealingVolumes, StructuralEnabled, AuthoredKept, PassThrough,
			FurnitureCleared);
		if (!Layout::IsInsidePlayArea(
				FVector2D(BoundsOrigin.X - BoundsExtent.X, BoundsOrigin.Y - BoundsExtent.Y), -40.0f)
			|| !Layout::IsInsidePlayArea(
				FVector2D(BoundsOrigin.X + BoundsExtent.X, BoundsOrigin.Y + BoundsExtent.Y), -40.0f))
		{
			UE_LOG(LogNightmareArt, Warning,
				TEXT("WESTERN building %s bounds reach past the fence line; check placement"),
				Label);
		}
		return true;
	};

	// Procedural timber building with the same footprint contract,
	// used only when the Fab blueprint is absent (fresh clone). False
	// front, porch, open doorway, furnished interior with a clear
	// centre aisle: enterable by construction.
	auto SpawnProceduralBuilding = [&](const FVector& Centre, float Width, float Depth,
		float WallHeight, float DoorWidth, const FString& SignText, bool bStore)
	{
		const float FrontY = Centre.Y - Depth * 0.5f;
		const float BackY = Centre.Y + Depth * 0.5f;
		const float WallT = 24.0f;
		const float WallCentreZ = GroundZ + WallHeight * 0.5f;

		// Floor (top 12cm over the dirt) and walls.
		SpawnBox(FVector(Centre.X, Centre.Y, GroundZ + 6.0f),
			FVector(Width, Depth, 12.0f), WoodDark);
		SpawnBox(FVector(Centre.X, BackY - WallT * 0.5f, WallCentreZ),
			FVector(Width, WallT, WallHeight), WoodWall);
		SpawnBox(FVector(Centre.X - Width * 0.5f + WallT * 0.5f, Centre.Y, WallCentreZ),
			FVector(WallT, Depth, WallHeight), WoodWallAlt);
		SpawnBox(FVector(Centre.X + Width * 0.5f - WallT * 0.5f, Centre.Y, WallCentreZ),
			FVector(WallT, Depth, WallHeight), WoodWallAlt);
		// Front wall: two segments + lintel, doorway left fully open.
		float LeftOff = 0.0f, LeftW = 0.0f, RightOff = 0.0f, RightW = 0.0f;
		Layout::FrontWallSegments(Width, DoorWidth, LeftOff, LeftW, RightOff, RightW);
		SpawnBox(FVector(Centre.X + LeftOff, FrontY + WallT * 0.5f, WallCentreZ),
			FVector(LeftW, WallT, WallHeight), WoodWall);
		SpawnBox(FVector(Centre.X + RightOff, FrontY + WallT * 0.5f, WallCentreZ),
			FVector(RightW, WallT, WallHeight), WoodWall);
		const float LintelHeight = WallHeight - Layout::DoorClearHeight;
		SpawnBox(FVector(Centre.X, FrontY + WallT * 0.5f,
				GroundZ + Layout::DoorClearHeight + LintelHeight * 0.5f),
			FVector(DoorWidth + 48.0f, WallT, LintelHeight), WoodWall);
		// Door frame trim + open leaf flat against the interior wall.
		for (const float Side : { -1.0f, 1.0f })
		{
			SpawnBox(FVector(Centre.X + Side * (DoorWidth * 0.5f + 9.0f), FrontY + 6.0f,
					GroundZ + Layout::DoorClearHeight * 0.5f),
				FVector(18.0f, 30.0f, Layout::DoorClearHeight), WoodTrim);
		}
		SpawnBox(FVector(Centre.X, FrontY + 6.0f, GroundZ + Layout::DoorClearHeight + 9.0f),
			FVector(DoorWidth + 36.0f, 30.0f, 18.0f), WoodTrim);
		SpawnBox(FVector(Centre.X - DoorWidth * 0.5f - (DoorWidth - 18.0f) * 0.5f,
				FrontY + WallT + 8.0f, GroundZ + (Layout::DoorClearHeight - 14.0f) * 0.5f + 6.0f),
			FVector(DoorWidth - 18.0f, 8.0f, Layout::DoorClearHeight - 14.0f),
			FLinearColor(0.20f, 0.30f, 0.27f), false);

		// Vertical battens + corner posts on the facade.
		for (float X = -Width * 0.5f + 55.0f; X < Width * 0.5f - 30.0f; X += 104.0f)
		{
			if (FMath::Abs(X) < DoorWidth * 0.5f + 40.0f
				|| FMath::Abs(FMath::Abs(X) - Width * 0.31f) < 115.0f)
			{
				continue; // keep the doorway and both windows clear
			}
			SpawnBox(FVector(Centre.X + X, FrontY - 4.0f, WallCentreZ),
				FVector(16.0f, 8.0f, WallHeight), WoodDark, false);
		}
		for (const float Side : { -1.0f, 1.0f })
		{
			SpawnBox(FVector(Centre.X + Side * (Width * 0.5f - 14.0f), FrontY + 10.0f, WallCentreZ),
				FVector(28.0f, 28.0f, WallHeight), WoodDark);
		}

		// False front with cornice and painted sign lettering.
		SpawnBox(FVector(Centre.X, FrontY + 14.0f, GroundZ + WallHeight + 82.0f),
			FVector(Width + 90.0f, 28.0f, 176.0f), WoodWallAlt);
		SpawnBox(FVector(Centre.X, FrontY + 12.0f, GroundZ + WallHeight + 178.0f),
			FVector(Width + 150.0f, 46.0f, 26.0f), WoodTrim);
		SpawnSignText(SignText, FVector(Centre.X, FrontY - 8.0f, GroundZ + WallHeight + 84.0f),
			bStore ? 68.0f : 56.0f);

		// Gabled roof (ridge east-west) + gable infill at both ends.
		const float RoofPitch = 22.0f;
		const float SlabLength = Depth * 0.5f / FMath::Cos(FMath::DegreesToRadians(RoofPitch)) + 90.0f;
		const float RidgeRise = Depth * 0.5f * FMath::Tan(FMath::DegreesToRadians(RoofPitch));
		for (const float Side : { -1.0f, 1.0f })
		{
			SpawnBox(FVector(Centre.X, Centre.Y + Side * Depth * 0.25f,
					GroundZ + WallHeight + RidgeRise * 0.5f),
				FVector(Width + 130.0f, SlabLength, 14.0f), WoodRoof, true,
				FRotator(0.0f, 0.0f, -Side * RoofPitch));
			SpawnBox(FVector(Centre.X + Side * (Width * 0.5f - 14.0f), Centre.Y,
					GroundZ + WallHeight + RidgeRise * 0.20f),
				FVector(24.0f, Depth * 0.60f, RidgeRise * 0.50f), WoodWallAlt);
		}

		// Porch: deck, sloped roof, posts clear of the door path.
		SpawnBox(FVector(Centre.X, FrontY - 150.0f, GroundZ + 5.0f),
			FVector(Width * 0.96f, 320.0f, 10.0f), BoardwalkWood);
		SpawnBox(FVector(Centre.X, FrontY - 150.0f, GroundZ + 312.0f),
			FVector(Width * 0.98f, 360.0f, 12.0f), WoodRoof, true, FRotator(0.0f, 0.0f, 7.0f));
		for (const float PostOff : { -Width * 0.5f + 70.0f, -(DoorWidth * 0.5f + 200.0f),
				DoorWidth * 0.5f + 200.0f, Width * 0.5f - 70.0f })
		{
			SpawnBox(FVector(Centre.X + PostOff, FrontY - 290.0f, GroundZ + 150.0f),
				FVector(20.0f, 20.0f, 300.0f), WoodDark);
		}

		// Windows: cream frame, dark glass, on front and both sides.
		auto SpawnWindow = [&](const FVector& Loc, bool bSideWall)
		{
			const FVector FrameSize = bSideWall ? FVector(10.0f, 176.0f, 196.0f)
				: FVector(176.0f, 10.0f, 196.0f);
			const FVector GlassSize = bSideWall ? FVector(14.0f, 150.0f, 170.0f)
				: FVector(150.0f, 14.0f, 170.0f);
			SpawnBox(Loc, FrameSize, WoodTrim, false);
			SpawnBox(Loc, GlassSize, WindowDark, false);
		};
		for (const float Side : { -1.0f, 1.0f })
		{
			SpawnWindow(FVector(Centre.X + Side * Width * 0.31f, FrontY + 4.0f,
				GroundZ + 215.0f), false);
			SpawnWindow(FVector(Centre.X + Side * (Width * 0.5f - 4.0f), Centre.Y,
				GroundZ + 215.0f), true);
		}

		// Interior furnishing against the walls; centre aisle and the
		// door corridor stay walkable.
		SpawnBox(FVector(Centre.X, Centre.Y - Depth * 0.08f, GroundZ + 14.0f),
			FVector(320.0f, Depth * 0.55f, 4.0f), FLinearColor(0.34f, 0.16f, 0.12f), false);
		// Back-wall shelves with goods.
		SpawnBox(FVector(Centre.X - Width * 0.14f, BackY - 62.0f, GroundZ + 125.0f),
			FVector(Width * 0.58f, 56.0f, 250.0f), WoodDark);
		for (int32 Shelf = 0; Shelf < 3; ++Shelf)
		{
			SpawnBox(FVector(Centre.X - Width * 0.14f, BackY - 95.0f,
					GroundZ + 34.0f + Shelf * 78.0f),
				FVector(Width * 0.60f, 72.0f, 8.0f), WoodTrim, false);
			for (int32 Item = 0; Item < 6; ++Item)
			{
				SpawnBox(FVector(Centre.X - Width * 0.14f - Width * 0.24f + Item * Width * 0.095f,
						BackY - 96.0f, GroundZ + 62.0f + Shelf * 78.0f),
					FVector(42.0f, 30.0f, 52.0f),
					(Item + Shelf) % 2 == 0 ? HayTan : FLinearColor(0.30f, 0.36f, 0.30f), false);
			}
		}
		// Counter / desk to one side, stove and crates in the corners.
		SpawnBox(FVector(Centre.X + Width * 0.30f, Centre.Y + Depth * 0.10f, GroundZ + 62.0f),
			FVector(Width * 0.30f, 84.0f, 112.0f), WoodWallAlt);
		SpawnBox(FVector(Centre.X + Width * 0.30f, Centre.Y + Depth * 0.10f, GroundZ + 122.0f),
			FVector(Width * 0.32f, 96.0f, 10.0f), WoodTrim, false);
		SpawnPrim(CylinderMesh,
			FVector(Centre.X - Width * 0.38f, BackY - 120.0f, GroundZ + 70.0f),
			FVector(96.0f, 96.0f, 140.0f), FLinearColor(0.10f, 0.10f, 0.11f),
			FRotator::ZeroRotator, true);
		SpawnPrim(CylinderMesh,
			FVector(Centre.X - Width * 0.38f, BackY - 120.0f, GroundZ + 230.0f),
			FVector(30.0f, 30.0f, 190.0f), FLinearColor(0.10f, 0.10f, 0.11f),
			FRotator::ZeroRotator, false);
		SpawnBox(FVector(Centre.X - Width * 0.38f, FrontY + 120.0f, GroundZ + 52.0f),
			FVector(92.0f, 92.0f, 92.0f), WoodWallAlt, true, FRotator(0.0f, 14.0f, 0.0f));
		SpawnBox(FVector(Centre.X - Width * 0.38f, FrontY + 120.0f, GroundZ + 140.0f),
			FVector(76.0f, 76.0f, 76.0f), WoodWall, true, FRotator(0.0f, -9.0f, 0.0f));
		SpawnPrim(CylinderMesh,
			FVector(Centre.X + Width * 0.40f, FrontY + 110.0f, GroundZ + 48.0f),
			FVector(66.0f, 66.0f, 96.0f), WoodDark, FRotator::ZeroRotator, true);
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN procedural building %s centre=%s size=%.0fx%.0f door=%.0f"),
			*SignText, *Centre.ToCompactString(), Width, Depth, DoorWidth);
	};

	// Large building: the Hotel, the biggest blueprint in the pack
	// (1700x1689cm, spawned at native Layout::LargeBuildingScale=1.0
	// in the doubled venue; see NightmareSceneLayout). The
	// GeneralStore remains the fallback if the Hotel package was
	// not migrated, then the procedural building.
	bool bLargeFab = SpawnBuildingBlueprint(
		TEXT("/Game/WesterTown/Blueprints/Buildings/BP_B_Hotel.BP_B_Hotel_C"),
		Layout::LargeBuildingCentre, TEXT("Hotel"), Layout::LargeBuildingScale);
	const TCHAR* LargeSignText = TEXT("HOTEL");
	if (!bLargeFab)
	{
		bLargeFab = SpawnBuildingBlueprint(
			TEXT("/Game/WesterTown/Blueprints/Buildings/BP_B_GeneralStore.BP_B_GeneralStore_C"),
			Layout::LargeBuildingCentre, TEXT("GeneralStore"));
		LargeSignText = TEXT("GENERAL STORE");
	}
	if (!bLargeFab)
	{
		SpawnProceduralBuilding(Layout::LargeBuildingCentre,
			Layout::LargeBuildingWidth, Layout::LargeBuildingDepth,
			Layout::LargeBuildingWallHeight, Layout::LargeDoorWidth,
			TEXT("HOTEL"), true);
	}
	bool bSmallFab = SpawnBuildingBlueprint(
		TEXT("/Game/WesterTown/Blueprints/Buildings/BP_B_CommonHouse1.BP_B_CommonHouse1_C"),
		Layout::SmallBuildingCentre, TEXT("CommonHouse"));
	if (!bSmallFab)
	{
		bSmallFab = SpawnBuildingBlueprint(
			TEXT("/Game/WesterTown/Blueprints/Buildings/BP_B_Storage.BP_B_Storage_C"),
			Layout::SmallBuildingCentre, TEXT("Storage"));
	}
	if (!bSmallFab)
	{
		SpawnProceduralBuilding(Layout::SmallBuildingCentre,
			Layout::SmallBuildingWidth, Layout::SmallBuildingDepth,
			Layout::SmallBuildingWallHeight, Layout::SmallDoorWidth,
			TEXT("HOMESTEAD"), false);
	}

	// Wooden hanging signs in front of Fab facades (the procedural
	// fallback carries its lettering on the false front instead).
	auto SpawnHangingSign = [&](const FVector& Centre, float FacadeY, const FString& Text)
	{
		// Just south of the facade (measured bounds front), not a
		// fixed boardwalk line the facades no longer share.
		const float SignY = FacadeY - 60.0f;
		for (const float Side : { -1.0f, 1.0f })
		{
			SpawnBox(FVector(Centre.X + Side * 205.0f, SignY, GroundZ + 215.0f),
				FVector(20.0f, 20.0f, 430.0f), WoodDark);
		}
		SpawnBox(FVector(Centre.X, SignY, GroundZ + 418.0f),
			FVector(470.0f, 18.0f, 22.0f), WoodDark, false);
		SpawnBox(FVector(Centre.X, SignY, GroundZ + 330.0f),
			FVector(450.0f, 14.0f, 118.0f), WoodWallAlt, false);
		SpawnSignText(Text, FVector(Centre.X, SignY - 12.0f, GroundZ + 330.0f), 54.0f);
	};
	if (bLargeFab)
	{
		SpawnHangingSign(Layout::LargeBuildingCentre,
			Layout::LargeBuildingCentre.Y - Layout::LargeBuildingDepth * 0.5f,
			LargeSignText);
	}
	if (bSmallFab)
	{
		SpawnHangingSign(Layout::SmallBuildingCentre,
			Layout::SmallBuildingCentre.Y - Layout::SmallBuildingDepth * 0.5f,
			TEXT("HOMESTEAD"));
	}

	// Lantern warm light: porches, interiors, boardwalk ends. Lantern
	// blueprints where the pack provides them, light pools regardless.
	auto SpawnLantern = [&](const FVector& Loc)
	{
		bool bFab = false;
		if (UClass* LanternClass = LoadClass<AActor>(nullptr,
				TEXT("/Game/WesterTown/Blueprints/Props/BP_Lantern.BP_Lantern_C")))
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AActor* Lantern = World->SpawnActor<AActor>(
					LanternClass, Loc, FRotator::ZeroRotator, P))
			{
				if (USceneComponent* LanternRoot = Lantern->GetRootComponent())
				{
					LanternRoot->SetMobility(EComponentMobility::Movable);
				}
				TArray<UPrimitiveComponent*> Prims;
				Lantern->GetComponents<UPrimitiveComponent>(Prims);
				for (UPrimitiveComponent* Prim : Prims)
				{
					Prim->SetMobility(EComponentMobility::Movable);
					DisableCollision(Prim);
				}
				bFab = true;
			}
		}
		if (!bFab)
		{
			UE_LOG(LogNightmareArt, Warning, TEXT("WESTERN MISSING BP_Lantern, post fallback"));
			// Post + glowing lantern box fallback.
			SpawnBox(FVector(Loc.X, Loc.Y, GroundZ + 95.0f),
				FVector(16.0f, 16.0f, 190.0f), WoodDark);
			SpawnBox(FVector(Loc.X, Loc.Y, GroundZ + 205.0f),
				FVector(34.0f, 34.0f, 44.0f), FLinearColor(0.95f, 0.70f, 0.36f), false);
			SpawnBox(FVector(Loc.X, Loc.Y, GroundZ + 234.0f),
				FVector(46.0f, 46.0f, 12.0f), WoodDark, false);
		}
		SpawnWarmLight(FVector(Loc.X, Loc.Y, GroundZ + 220.0f), 2100.0f, 680.0f);
	};
	SpawnLantern(FVector(-2400.0f, -320.0f, GroundZ));
	SpawnLantern(FVector(2400.0f, -320.0f, GroundZ));
	SpawnLantern(FVector(100.0f, -380.0f, GroundZ));
	// Porch + interior pools for both buildings, Fab or fallback.
	SpawnWarmLight(FVector(Layout::LargeBuildingCentre.X, -280.0f, GroundZ + 300.0f),
		5000.0f, 1300.0f);
	SpawnWarmLight(FVector(Layout::LargeBuildingCentre.X,
		Layout::LargeBuildingCentre.Y + 80.0f, GroundZ + 300.0f), 5600.0f, 1150.0f);
	// Batch 1 interior readability: side pools so Hotel/CommonHouse
	// interiors read as furnished rooms, not one blown centre pool
	// with black corners. No shadows (perf + no light leak change to
	// gameplay); positions are inside the measured footprints.
	SpawnWarmLight(FVector(Layout::LargeBuildingCentre.X - 520.0f,
		Layout::LargeBuildingCentre.Y + 420.0f, GroundZ + 300.0f), 3800.0f, 950.0f);
	SpawnWarmLight(FVector(Layout::LargeBuildingCentre.X + 520.0f,
		Layout::LargeBuildingCentre.Y - 260.0f, GroundZ + 300.0f), 3800.0f, 950.0f);
	SpawnWarmLight(FVector(Layout::SmallBuildingCentre.X, 120.0f, GroundZ + 280.0f),
		5800.0f, 1200.0f);
	SpawnWarmLight(FVector(Layout::SmallBuildingCentre.X,
		Layout::SmallBuildingCentre.Y + 60.0f, GroundZ + 280.0f), 5200.0f, 1050.0f);
	SpawnWarmLight(FVector(Layout::SmallBuildingCentre.X - 430.0f,
		Layout::SmallBuildingCentre.Y + 180.0f, GroundZ + 280.0f), 3000.0f, 850.0f);
	SpawnWarmLight(FVector(Layout::SmallBuildingCentre.X + 430.0f,
		Layout::SmallBuildingCentre.Y - 120.0f, GroundZ + 280.0f), 3000.0f, 850.0f);

	// ---- 5. Boundary: split-rail fence + invisible wall -------------------
	// The fence is the readable edge; the invisible wall on the same
	// line guarantees the player cannot leave, jump or roll included.
	const float HalfX = Layout::PlayHalfExtentX;
	const float MinY = Layout::PlayMinY;
	const float MaxY = Layout::PlayMaxY;
	auto SpawnFenceRun = [&](const FVector& From, const FVector& To, bool bBlock = false)
	{
		const float Length = FVector2D::Distance(
			FVector2D(From.X, From.Y), FVector2D(To.X, To.Y));
		const FVector Mid = (From + To) * 0.5f;
		const bool bAlongX = FMath::Abs(To.X - From.X) > FMath::Abs(To.Y - From.Y);
		for (const float RailZ : { 78.0f, 128.0f })
		{
			SpawnBox(FVector(Mid.X, Mid.Y, GroundZ + RailZ),
				bAlongX ? FVector(Length, 12.0f, 16.0f) : FVector(12.0f, Length, 16.0f),
				WoodWallAlt, bBlock);
		}
		const int32 PostCount = FMath::Max(2, FMath::RoundToInt(Length / 250.0f) + 1);
		for (int32 i = 0; i < PostCount; ++i)
		{
			const FVector PostLoc = FMath::Lerp(From, To,
				PostCount > 1 ? float(i) / float(PostCount - 1) : 0.0f);
			SpawnBox(FVector(PostLoc.X, PostLoc.Y, GroundZ + 82.0f),
				FVector(20.0f, 20.0f, 172.0f), WoodDark, bBlock,
				FRotator(0.0f, 0.0f, (i % 3 - 1) * 2.5f));
		}
	};
	SpawnFenceRun(FVector(-HalfX, MinY, GroundZ), FVector(HalfX, MinY, GroundZ));
	SpawnFenceRun(FVector(-HalfX, MaxY, GroundZ), FVector(HalfX, MaxY, GroundZ));
	SpawnFenceRun(FVector(-HalfX, MinY, GroundZ), FVector(-HalfX, MaxY, GroundZ));
	SpawnFenceRun(FVector(HalfX, MinY, GroundZ), FVector(HalfX, MaxY, GroundZ));
	// Closed gate on the south street axis: taller posts, crossbar and
	// a dated wooden board. The rails run straight through it.
	for (const float Side : { -1.0f, 1.0f })
	{
		SpawnBox(FVector(Side * 190.0f, MinY, GroundZ + 175.0f),
			FVector(26.0f, 26.0f, 350.0f), WoodDark);
	}
	SpawnBox(FVector(0.0f, MinY, GroundZ + 338.0f),
		FVector(450.0f, 20.0f, 24.0f), WoodDark, false);
	SpawnBox(FVector(0.0f, MinY + 10.0f, GroundZ + 262.0f),
		FVector(320.0f, 14.0f, 92.0f), WoodWallAlt, false);
	SpawnSignText(TEXT("EST. 1887"), FVector(0.0f, MinY + 22.0f, GroundZ + 262.0f), 46.0f, 90.0f);

	const float WallCentreZ = GroundZ + Layout::BoundaryWallHeight * 0.5f;
	const float WallT = Layout::BoundaryWallThickness;
	auto SpawnInvisibleWall = [&](const FVector& Loc, const FVector& SizeCm)
	{
		SpawnPrim(CubeMesh, Loc, SizeCm, WoodDark, FRotator::ZeroRotator, true, false);
	};
	SpawnInvisibleWall(FVector(0.0f, MinY, WallCentreZ),
		FVector(HalfX * 2.0f + WallT, WallT, Layout::BoundaryWallHeight));
	SpawnInvisibleWall(FVector(0.0f, MaxY, WallCentreZ),
		FVector(HalfX * 2.0f + WallT, WallT, Layout::BoundaryWallHeight));
	SpawnInvisibleWall(FVector(-HalfX, (MinY + MaxY) * 0.5f, WallCentreZ),
		FVector(WallT, MaxY - MinY + WallT, Layout::BoundaryWallHeight));
	SpawnInvisibleWall(FVector(HalfX, (MinY + MaxY) * 0.5f, WallCentreZ),
		FVector(WallT, MaxY - MinY + WallT, Layout::BoundaryWallHeight));

	// Backyard fence on the BackyardMinY line, behind both buildings.
	// Unlike the boundary fence (visual + invisible wall) these rails
	// block, with three gate gaps: west yard, the wide alley gate and
	// east yard / stable. Jumpable (top rail 128cm), so it reads as a
	// yard fence, not a second boundary.
	const float YardY = Layout::BackyardMinY;
	SpawnFenceRun(FVector(-HalfX, YardY, GroundZ), FVector(-2450.0f, YardY, GroundZ), true);
	SpawnFenceRun(FVector(-2150.0f, YardY, GroundZ), FVector(-500.0f, YardY, GroundZ), true);
	SpawnFenceRun(FVector(500.0f, YardY, GroundZ), FVector(2150.0f, YardY, GroundZ), true);
	SpawnFenceRun(FVector(2450.0f, YardY, GroundZ), FVector(HalfX, YardY, GroundZ), true);
	for (const float GateX : { -2450.0f, -2150.0f, -500.0f, 500.0f, 2150.0f, 2450.0f })
	{
		SpawnBox(FVector(GateX, YardY, GroundZ + 130.0f),
			FVector(24.0f, 24.0f, 260.0f), WoodDark);
	}
	// Alley gate crossbar + painted board, facing the alley approach.
	SpawnBox(FVector(0.0f, YardY, GroundZ + 292.0f),
		FVector(1080.0f, 18.0f, 22.0f), WoodDark, false);
	SpawnBox(FVector(0.0f, YardY - 6.0f, GroundZ + 232.0f),
		FVector(520.0f, 14.0f, 96.0f), WoodWallAlt, false);
	SpawnSignText(TEXT("BACKYARD"), FVector(0.0f, YardY - 18.0f, GroundZ + 232.0f), 46.0f);

	// ---- 6. Dense rocks / cactus / scrub ----------------------------------
	// Fab nature models where present; primitive western silhouettes
	// otherwise. Large pieces block, scrub and small rocks do not snag
	// the capsule.
	int32 ScatterFab = 0;
	int32 ScatterFallback = 0;
	const TArray<Layout::FScatterPoint> Scatter = Layout::BuildScatter();
	for (int32 Index = 0; Index < Scatter.Num(); ++Index)
	{
		const Layout::FScatterPoint& Point = Scatter[Index];
		const FVector Loc(Point.Location.X, Point.Location.Y, GroundZ);
		bool bFab = false;
		switch (Point.Kind)
		{
		case Layout::EScatterKind::Rock:
		{
			const TCHAR* Paths[] = {
				TEXT("/Game/WesterTown/Models/Nature/Rocks/SM_Medium_Rock_1.SM_Medium_Rock_1"),
				TEXT("/Game/WesterTown/Models/Nature/Rocks/SM_Rock_Boulder_1.SM_Rock_Boulder_1"),
			};
			bFab = SpawnModel(Paths[Index % 2], Loc, Point.Scale, Point.Yaw, Point.bBlocking);
			if (!bFab)
			{
				SpawnPrim(SphereMesh,
					FVector(Loc.X, Loc.Y, GroundZ + 34.0f * Point.Scale),
					FVector(190.0f, 150.0f, 110.0f) * Point.Scale, RockGrey,
					FRotator(0.0f, Point.Yaw, 0.0f), Point.bBlocking);
			}
			break;
		}
		case Layout::EScatterKind::Cactus:
		{
			const TCHAR* Paths[] = {
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Cactus_1.SM_Cactus_1"),
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Cactus_2.SM_Cactus_2"),
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Cactus_3.SM_Cactus_3"),
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Barrel_Cactus_1.SM_Fol_Barrel_Cactus_1"),
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Opuntia1.SM_Opuntia1"),
			};
			bFab = SpawnModel(Paths[Index % 5], Loc, Point.Scale, Point.Yaw, true);
			if (!bFab)
			{
				SpawnPrim(CylinderMesh,
					FVector(Loc.X, Loc.Y, GroundZ + 105.0f * Point.Scale),
					FVector(52.0f, 52.0f, 230.0f) * Point.Scale, CactusGreen,
					FRotator::ZeroRotator, true);
				SpawnPrim(CylinderMesh,
					FVector(Loc.X + 42.0f * Point.Scale, Loc.Y, GroundZ + 128.0f * Point.Scale),
					FVector(30.0f, 30.0f, 110.0f) * Point.Scale, CactusGreen,
					FRotator::ZeroRotator, false);
			}
			break;
		}
		case Layout::EScatterKind::Bush:
			bFab = SpawnModel(
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Bush_1.SM_Fol_Bush_1"),
				Loc, Point.Scale, Point.Yaw, false);
			if (!bFab)
			{
				SpawnPrim(SphereMesh,
					FVector(Loc.X, Loc.Y, GroundZ + 26.0f * Point.Scale),
					FVector(150.0f, 150.0f, 80.0f) * Point.Scale, ScrubOlive,
					FRotator(0.0f, Point.Yaw, 0.0f), false);
			}
			break;
		case Layout::EScatterKind::DeadTree:
		{
			const TCHAR* Paths[] = {
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Dead_Tree_1.SM_Fol_Dead_Tree_1"),
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Dead_Tree_2.SM_Fol_Dead_Tree_2"),
			};
			bFab = SpawnModel(Paths[Index % 2], Loc, Point.Scale, Point.Yaw, true);
			if (!bFab)
			{
				SpawnPrim(CylinderMesh,
					FVector(Loc.X, Loc.Y, GroundZ + 170.0f * Point.Scale),
					FVector(34.0f, 34.0f, 360.0f) * Point.Scale, WoodDark,
					FRotator(4.0f, Point.Yaw, 3.0f), true);
				SpawnPrim(CylinderMesh,
					FVector(Loc.X + 55.0f * Point.Scale, Loc.Y, GroundZ + 300.0f * Point.Scale),
					FVector(16.0f, 16.0f, 190.0f) * Point.Scale, WoodDark,
					FRotator(0.0f, Point.Yaw, 52.0f), false);
			}
			break;
		}
		case Layout::EScatterKind::HayBall:
			bFab = SpawnModel(
				TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Hay_Ball.SM_Fol_Hay_Ball"),
				Loc, Point.Scale, Point.Yaw, false);
			if (!bFab)
			{
				SpawnPrim(SphereMesh,
					FVector(Loc.X, Loc.Y, GroundZ + 42.0f * Point.Scale),
					FVector(110.0f, 110.0f, 92.0f) * Point.Scale, HayTan,
					FRotator::ZeroRotator, false);
			}
			break;
		}
		if (bFab)
		{
			++ScatterFab;
		}
		else
		{
			++ScatterFallback;
		}
	}

	// ---- 7. Exterior dressing ----------------------------------------------
	// Barrels / crates / sacks along the boardwalk edges and the
	// alley, clear of both door paths; hitching rails on the street.
	// (The well moved to the backyard, section 8.) Fab props with
	// code fallbacks.
	auto SpawnBarrel = [&](const FVector& Loc, float Yaw)
	{
		if (!SpawnModel(TEXT("/Game/WesterTown/Models/Props/SM_Barrel_Tall_Set1.SM_Barrel_Tall_Set1"),
				Loc, 1.0f, Yaw, true))
		{
			SpawnPrim(CylinderMesh, FVector(Loc.X, Loc.Y, GroundZ + 48.0f),
				FVector(68.0f, 68.0f, 96.0f), WoodDark, FRotator::ZeroRotator, true);
		}
	};
	auto SpawnCrate = [&](const FVector& Loc, float Yaw, float Size)
	{
		if (!SpawnModel(TEXT("/Game/WesterTown/Models/Props/SM_Supply_Box_Set1.SM_Supply_Box_Set1"),
				Loc, Size / 92.0f, Yaw, true))
		{
			SpawnBox(FVector(Loc.X, Loc.Y, Loc.Z + Size * 0.5f),
				FVector(Size, Size, Size), WoodWallAlt, true, FRotator(0.0f, Yaw, 0.0f));
		}
	};
	// Route lane (2026-12-28): barrels/crates moved wall-side out of
	// the X=+/-2150 ground-enemy ring lane; dressing kept, lane clear.
	SpawnBarrel(FVector(-1880.0f, -430.0f, GroundZ), 20.0f);
	SpawnBarrel(FVector(-1880.0f, -560.0f, GroundZ), 95.0f);
	SpawnCrate(FVector(1880.0f, -440.0f, GroundZ), 18.0f, 92.0f);
	SpawnCrate(FVector(1880.0f, -440.0f, GroundZ + 92.0f), -12.0f, 76.0f);
	SpawnBarrel(FVector(1920.0f, -480.0f, GroundZ), 60.0f);
	SpawnCrate(FVector(-140.0f, 120.0f, GroundZ), 24.0f, 84.0f);
	SpawnBarrel(FVector(360.0f, 100.0f, GroundZ), 140.0f);
	if (!SpawnModel(TEXT("/Game/WesterTown/Models/Props/SM_Fabric_Sack_Set1.SM_Fabric_Sack_Set1"),
			FVector(-160.0f, -60.0f, GroundZ), 1.0f, 0.0f, true))
	{
		SpawnPrim(SphereMesh, FVector(-160.0f, -60.0f, GroundZ + 34.0f),
			FVector(84.0f, 84.0f, 76.0f), HayTan, FRotator::ZeroRotator, true);
	}
	if (!SpawnModel(TEXT("/Game/WesterTown/Models/Props/SM_Milk_Container_Set1.SM_Milk_Container_Set1"),
			FVector(380.0f, 160.0f, GroundZ), 1.0f, 0.0f, true))
	{
		SpawnPrim(CylinderMesh, FVector(380.0f, 160.0f, GroundZ + 40.0f),
			FVector(44.0f, 44.0f, 80.0f), FLinearColor(0.42f, 0.44f, 0.45f),
			FRotator::ZeroRotator, true);
	}
	// Hitching rails along the south side of the street, with gaps.
	for (const float RailCentreX : { -1400.0f, 1400.0f })
	{
		SpawnBox(FVector(RailCentreX, -1350.0f, GroundZ + 108.0f),
			FVector(900.0f, 14.0f, 16.0f), WoodDark);
		for (const float PostOff : { -420.0f, 0.0f, 420.0f })
		{
			SpawnBox(FVector(RailCentreX + PostOff, -1350.0f, GroundZ + 55.0f),
				FVector(18.0f, 18.0f, 118.0f), WoodDark);
		}
	}
	// Horse water troughs by both hitching rails (hotel sign
	// corner x=-1400, homestead sign corner x=+1400, street
	// south side y=-1500). Hollow plank construction with the
	// water surface below the rim and short legs, so it reads
	// as a trough, not a solid coffin-like box (PIE 2026-12-26:
	// the old solid 300x72x60 box + blue top slab was mistaken
	// for a lying coffin at both sign corners).
	for (const float RailCentreX : { -1400.0f, 1400.0f })
	{
		const float TY = -1500.0f;
		// Long side planks (two stacked boards each side).
		for (const float SideY : { -32.0f, 32.0f })
		{
			SpawnBox(FVector(RailCentreX, TY + SideY, GroundZ + 34.0f),
				FVector(300.0f, 8.0f, 24.0f), WoodDark);
			SpawnBox(FVector(RailCentreX, TY + SideY, GroundZ + 56.0f),
				FVector(300.0f, 8.0f, 20.0f), WoodWallAlt);
			// Rim rail on top edge.
			SpawnBox(FVector(RailCentreX, TY + SideY, GroundZ + 68.0f),
				FVector(308.0f, 14.0f, 6.0f), WoodDark, false);
		}
		// End planks.
		for (const float EndX : { -146.0f, 146.0f })
		{
			SpawnBox(FVector(RailCentreX + EndX, TY, GroundZ + 45.0f),
				FVector(8.0f, 56.0f, 44.0f), WoodDark);
		}
		// Bottom + water surface below rim (rim top +71, water +58).
		SpawnBox(FVector(RailCentreX, TY, GroundZ + 24.0f),
			FVector(284.0f, 56.0f, 6.0f), WoodDark, false);
		SpawnBox(FVector(RailCentreX, TY, GroundZ + 58.0f),
			FVector(282.0f, 54.0f, 4.0f), FLinearColor(0.10f, 0.18f, 0.22f), false);
		// Legs.
		for (const float LegX : { -132.0f, 132.0f })
		{
			for (const float LegY : { -26.0f, 26.0f })
			{
				SpawnBox(FVector(RailCentreX + LegX, TY + LegY, GroundZ + 11.0f),
					FVector(14.0f, 14.0f, 22.0f), WoodDark);
			}
		}
		UE_LOG(LogNightmareArt, Display,
			TEXT("PROPLOC horse trough hollow-plank at (%.0f,%.0f) by hitching rail"), RailCentreX, TY);
	}

	// ---- 8. Backyard facilities (north strip, behind the buildings) -------
	// Western-consistent timber construction throughout. The pack's
	// water tower / stable were deliberately not migrated (see
	// Scripts/migrate_western_town.py), so those are procedural wood
	// in the same palette as the fence and boardwalk; the well, hay
	// balls, barrels, crates, sacks and milk cans are the migrated
	// WesterTown props with code fallbacks, same as section 7.
	const FLinearColor SoilDark(0.16f, 0.11f, 0.07f);
	const FLinearColor CropGreen(0.18f, 0.34f, 0.14f);
	const FLinearColor CropPale(0.34f, 0.42f, 0.18f);
	const FLinearColor ClothCream(0.72f, 0.68f, 0.58f);
	const FLinearColor ClothFadedBlue(0.36f, 0.44f, 0.52f);
	const FLinearColor ClothFadedRed(0.52f, 0.30f, 0.26f);
	const FLinearColor IronDark(0.12f, 0.12f, 0.13f);

	// Water tower, NW corner: four timber legs with cross braces,
	// banded wooden tank, cone roof, spout over a trough, ladder.
	{
		const FVector Tower(-2150.0f, 2075.0f, GroundZ);
		for (const float DX : { -150.0f, 150.0f })
		{
			for (const float DY : { -150.0f, 150.0f })
			{
				SpawnBox(FVector(Tower.X + DX, Tower.Y + DY, GroundZ + 280.0f),
					FVector(26.0f, 26.0f, 560.0f), WoodDark);
			}
		}
		// Cross braces on the south and east faces.
		for (const float Sign : { -1.0f, 1.0f })
		{
			SpawnBox(FVector(Tower.X, Tower.Y - 150.0f, GroundZ + 280.0f),
				FVector(430.0f, 12.0f, 18.0f), WoodWallAlt, false,
				FRotator(0.0f, 0.0f, Sign * 52.0f));
			SpawnBox(FVector(Tower.X + 150.0f, Tower.Y, GroundZ + 280.0f),
				FVector(12.0f, 430.0f, 18.0f), WoodWallAlt, false,
				FRotator(Sign * 52.0f, 0.0f, 0.0f));
		}
		SpawnBox(FVector(Tower.X, Tower.Y, GroundZ + 572.0f),
			FVector(470.0f, 470.0f, 24.0f), WoodDark);
		SpawnPrim(CylinderMesh, FVector(Tower.X, Tower.Y, GroundZ + 735.0f),
			FVector(420.0f, 420.0f, 300.0f), WoodWall,
			FRotator::ZeroRotator, true);
		for (const float BandZ : { 620.0f, 735.0f, 850.0f })
		{
			SpawnPrim(CylinderMesh, FVector(Tower.X, Tower.Y, GroundZ + BandZ),
				FVector(434.0f, 434.0f, 18.0f), IronDark,
				FRotator::ZeroRotator, false);
		}
		SpawnPrim(ConeMesh, FVector(Tower.X, Tower.Y, GroundZ + 975.0f),
			FVector(510.0f, 510.0f, 180.0f), WoodRoof,
			FRotator::ZeroRotator, true);
		SpawnBox(FVector(Tower.X, Tower.Y - 214.0f, GroundZ + 735.0f),
			FVector(300.0f, 12.0f, 92.0f), WoodWallAlt, false);
		SpawnSignText(TEXT("WATER"),
			FVector(Tower.X, Tower.Y - 224.0f, GroundZ + 735.0f), 44.0f);
		// Spout: arm out of the tank, drop pipe over the trough.
		SpawnPrim(CylinderMesh, FVector(Tower.X, Tower.Y - 250.0f, GroundZ + 600.0f),
			FVector(26.0f, 26.0f, 150.0f), IronDark,
			FRotator(90.0f, 0.0f, 0.0f), false);
		SpawnPrim(CylinderMesh, FVector(Tower.X, Tower.Y - 320.0f, GroundZ + 380.0f),
			FVector(24.0f, 24.0f, 440.0f), IronDark,
			FRotator::ZeroRotator, true);
		// Trough removed 2026-12-26 PIE: read as a lying coffin/
		// trough beside the upright coffin; user kept standing only.
		// Ladder up the south face.
		for (const float DX : { -32.0f, 32.0f })
		{
			SpawnBox(FVector(Tower.X + 90.0f + DX, Tower.Y - 172.0f, GroundZ + 280.0f),
				FVector(10.0f, 10.0f, 560.0f), WoodDark, false);
		}
		for (float RungZ = 60.0f; RungZ <= 540.0f; RungZ += 60.0f)
		{
			SpawnBox(FVector(Tower.X + 90.0f, Tower.Y - 172.0f, GroundZ + RungZ),
				FVector(74.0f, 8.0f, 8.0f), WoodWallAlt, false);
		}
	}

	// Woodpile behind the Hotel: stacked log rows between end posts,
	// chopping stump with an axe beside it.
	{
		const FVector Pile(-1250.0f, 1925.0f, GroundZ);
		for (const float DX : { -200.0f, 200.0f })
		{
			SpawnBox(FVector(Pile.X + DX, Pile.Y, GroundZ + 95.0f),
				FVector(20.0f, 20.0f, 190.0f), WoodDark);
		}
		const float RowY[3][4] = {
			{ -90.0f, -30.0f, 30.0f, 90.0f },
			{ -60.0f, 0.0f, 60.0f, 0.0f },
			{ -30.0f, 30.0f, 0.0f, 0.0f },
		};
		const int32 RowCount[3] = { 4, 3, 2 };
		for (int32 Row = 0; Row < 3; ++Row)
		{
			for (int32 i = 0; i < RowCount[Row]; ++i)
			{
				SpawnPrim(CylinderMesh,
					FVector(Pile.X, Pile.Y + RowY[Row][i],
						GroundZ + 28.0f + Row * 50.0f),
					FVector(54.0f, 54.0f, 360.0f),
					(Row + i) % 2 == 0 ? WoodWall : WoodDark,
					FRotator(90.0f, 0.0f, 0.0f), true);
			}
		}
		SpawnPrim(CylinderMesh, FVector(-900.0f, 1900.0f, GroundZ + 28.0f),
			FVector(74.0f, 74.0f, 56.0f), WoodWallAlt,
			FRotator::ZeroRotator, true);
		SpawnBox(FVector(-892.0f, 1900.0f, GroundZ + 92.0f),
			FVector(8.0f, 8.0f, 84.0f), WoodTrim, false, FRotator(0.0f, 0.0f, 24.0f));
		SpawnBox(FVector(-908.0f, 1900.0f, GroundZ + 62.0f),
			FVector(30.0f, 10.0f, 22.0f), IronDark, false);
		SpawnBarrel(FVector(-1520.0f, 2050.0f, GroundZ), 35.0f);
	}

	// Well (migrated SM_Well) centre-west, by the alley gate path.
	if (!SpawnModel(TEXT("/Game/WesterTown/Models/Structure/Outside/SM_Well.SM_Well"),
			FVector(-450.0f, 2080.0f, GroundZ), 1.0f, 0.0f, true))
	{
		SpawnPrim(CylinderMesh, FVector(-450.0f, 2080.0f, GroundZ + 45.0f),
			FVector(150.0f, 150.0f, 90.0f), RockGrey, FRotator::ZeroRotator, true);
		for (const float Side : { -1.0f, 1.0f })
		{
			SpawnBox(FVector(-450.0f + Side * 78.0f, 2080.0f, GroundZ + 140.0f),
				FVector(16.0f, 16.0f, 280.0f), WoodDark);
		}
		SpawnBox(FVector(-450.0f, 2080.0f, GroundZ + 292.0f),
			FVector(220.0f, 190.0f, 14.0f), WoodRoof, false, FRotator(0.0f, 0.0f, 10.0f));
	}
	SpawnBarrel(FVector(-270.0f, 1950.0f, GroundZ), 70.0f);
	if (!SpawnModel(TEXT("/Game/WesterTown/Models/Props/SM_Milk_Container_Set1.SM_Milk_Container_Set1"),
			FVector(-630.0f, 1950.0f, GroundZ), 1.0f, 0.0f, true))
	{
		SpawnPrim(CylinderMesh, FVector(-630.0f, 1950.0f, GroundZ + 40.0f),
			FVector(44.0f, 44.0f, 80.0f), FLinearColor(0.42f, 0.44f, 0.45f),
			FRotator::ZeroRotator, true);
	}

	// Laundry lines on T-posts, centre backyard. Sheets hang with
	// their hems above capsule height and never block movement.
	{
		for (const float PostX : { -50.0f, 550.0f })
		{
			SpawnBox(FVector(PostX, 2180.0f, GroundZ + 160.0f),
				FVector(18.0f, 18.0f, 320.0f), WoodDark);
			SpawnBox(FVector(PostX, 2180.0f, GroundZ + 305.0f),
				FVector(14.0f, 130.0f, 14.0f), WoodDark, false);
		}
		for (const float LineY : { 2140.0f, 2220.0f })
		{
			SpawnBox(FVector(250.0f, LineY, GroundZ + 300.0f),
				FVector(600.0f, 4.0f, 4.0f), IronDark, false);
		}
		const FLinearColor SheetColors[4] = {
			ClothCream, ClothFadedBlue, ClothCream, ClothFadedRed };
		for (int32 i = 0; i < 4; ++i)
		{
			SpawnBox(FVector(60.0f + i * 130.0f, 2140.0f, GroundZ + 238.0f),
				FVector(108.0f, 6.0f, 120.0f), SheetColors[i], false,
				FRotator(0.0f, 0.0f, (i % 2 == 0 ? 2.0f : -2.0f)));
			SpawnBox(FVector(95.0f + i * 130.0f, 2220.0f, GroundZ + 256.0f),
				FVector(72.0f, 6.0f, 86.0f), SheetColors[(i + 2) % 4], false,
				FRotator(0.0f, 0.0f, (i % 2 == 0 ? -3.0f : 3.0f)));
		}
	}

	// Vegetable garden behind the house: three soil beds with crop
	// rows inside a low picket fence (visual only, gate gap south, so
	// pickups and enemies never snag on it).
	{
		UMaterialInterface* GardenSoil = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Art/Materials/WesternLocal/M_WesternDirtWorld.M_WesternDirtWorld"));
		UMaterialInterface* GardenWood = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Art/Materials/WesternLocal/M_WesternWoodWorld.M_WesternWoodWorld"));
		for (const float BedX : { 950.0f, 1150.0f, 1350.0f })
		{
			// Segmented timber-edged beds (PIE: plain grey slabs).
			for (int32 Seg = 0; Seg < 4; ++Seg)
			{
				const float SegY = 1845.0f + Seg * 137.0f;
				if (AStaticMeshActor* Bed = SpawnBox(FVector(BedX, SegY, GroundZ + 13.0f),
						FVector(138.0f, 126.0f, 26.0f), SoilDark))
				{
					if (GardenSoil) { Bed->GetStaticMeshComponent()->SetMaterial(0, GardenSoil); }
				}
				for (const float EdgeX : { -72.0f, 72.0f })
				{
					if (AStaticMeshActor* Edge = SpawnBox(FVector(BedX + EdgeX, SegY, GroundZ + 22.0f),
							FVector(12.0f, 132.0f, 44.0f), WoodDark, false))
					{
						if (GardenWood) { Edge->GetStaticMeshComponent()->SetMaterial(0, GardenWood); }
					}
				}
			}
			// Low irregular soil mounds, not a continuous slab.
			for (float MoundY = 1835.0f; MoundY <= 2270.0f; MoundY += 87.0f)
			{
				const float Jx = FMath::Sin(MoundY * 0.41f + BedX) * 22.0f;
				if (AStaticMeshActor* Mound = SpawnPrim(SphereMesh,
						FVector(BedX + Jx, MoundY, GroundZ + 18.0f),
						FVector(96.0f, 78.0f, 34.0f), SoilDark,
						FRotator(0.0f, MoundY * 0.3f, 0.0f), false))
				{
					if (GardenSoil) { Mound->GetStaticMeshComponent()->SetMaterial(0, GardenSoil); }
				}
			}
			for (float CropY = 1840.0f; CropY <= 2260.0f; CropY += 105.0f)
			{
				const float Jitter = FMath::Sin(CropY * 0.37f + BedX) * 18.0f;
				if (!SpawnModel(TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Bush_1.SM_Fol_Bush_1"),
						FVector(BedX + Jitter, CropY, GroundZ + 30.0f),
						0.34f, CropY * 0.7f, false))
				{
					SpawnBox(FVector(BedX + Jitter, CropY, GroundZ + 58.0f),
						FVector(66.0f, 58.0f, 42.0f), CropGreen, false,
						FRotator(0.0f, CropY * 0.7f, 0.0f));
				}
			}
		}
		auto SpawnPicketRun = [&](const FVector& From, const FVector& To)
		{
			const float Length = FVector2D::Distance(
				FVector2D(From.X, From.Y), FVector2D(To.X, To.Y));
			const FVector Mid = (From + To) * 0.5f;
			const bool bAlongX = FMath::Abs(To.X - From.X) > FMath::Abs(To.Y - From.Y);
			for (const float RailZ : { 42.0f, 78.0f })
			{
				SpawnBox(FVector(Mid.X, Mid.Y, GroundZ + RailZ),
					bAlongX ? FVector(Length, 8.0f, 10.0f)
						: FVector(8.0f, Length, 10.0f),
					WoodTrim, false);
			}
			const int32 PicketCount = FMath::Max(2, FMath::RoundToInt(Length / 55.0f) + 1);
			for (int32 i = 0; i < PicketCount; ++i)
			{
				const FVector P = FMath::Lerp(From, To,
					float(i) / float(PicketCount - 1));
				SpawnBox(FVector(P.X, P.Y, GroundZ + 48.0f),
					FVector(12.0f, 6.0f, 96.0f), WoodTrim, false,
					FRotator(0.0f, bAlongX ? 0.0f : 90.0f, 0.0f));
			}
		};
		SpawnPicketRun(FVector(800.0f, 2380.0f, GroundZ), FVector(1500.0f, 2380.0f, GroundZ));
		SpawnPicketRun(FVector(800.0f, 1720.0f, GroundZ), FVector(800.0f, 2380.0f, GroundZ));
		SpawnPicketRun(FVector(1500.0f, 1720.0f, GroundZ), FVector(1500.0f, 2380.0f, GroundZ));
		SpawnPicketRun(FVector(800.0f, 1720.0f, GroundZ), FVector(1050.0f, 1720.0f, GroundZ));
		SpawnPicketRun(FVector(1250.0f, 1720.0f, GroundZ), FVector(1500.0f, 1720.0f, GroundZ));
		SpawnBarrel(FVector(1620.0f, 1800.0f, GroundZ), 110.0f);
	}

	// Stable shed, NE corner: open-front two-stall timber shed with a
	// sloped roof, stall divider, hay, trough and dressing. Enterable
	// from the south like the buildings.
	{
		const FVector Stable(2050.0f, 2100.0f, GroundZ);
		SpawnBox(FVector(Stable.X, 2413.0f, GroundZ + 170.0f),
			FVector(950.0f, 24.0f, 340.0f), WoodWallAlt);
		for (const float SideX : { 1587.0f, 2513.0f })
		{
			SpawnBox(FVector(SideX, Stable.Y, GroundZ + 170.0f),
				FVector(24.0f, 650.0f, 340.0f), WoodWall);
		}
		for (const float PostX : { 1600.0f, 2050.0f, 2500.0f })
		{
			SpawnBox(FVector(PostX, 1825.0f, GroundZ + 180.0f),
				FVector(24.0f, 24.0f, 360.0f), WoodDark);
		}
		SpawnBox(FVector(Stable.X, 1825.0f, GroundZ + 355.0f),
			FVector(950.0f, 20.0f, 24.0f), WoodDark, false);
		SpawnBox(FVector(Stable.X, Stable.Y, GroundZ + 398.0f),
			FVector(1030.0f, 730.0f, 16.0f), WoodRoof, true,
			FRotator(0.0f, 0.0f, 9.0f));
		// Stall divider and its top rail.
		SpawnBox(FVector(Stable.X, 2110.0f, GroundZ + 110.0f),
			FVector(16.0f, 540.0f, 220.0f), WoodWallAlt);
		SpawnBox(FVector(Stable.X, 2110.0f, GroundZ + 228.0f),
			FVector(20.0f, 540.0f, 16.0f), WoodDark, false);
		SpawnBox(FVector(Stable.X, 1812.0f, GroundZ + 292.0f),
			FVector(430.0f, 14.0f, 92.0f), WoodWallAlt, false);
		SpawnSignText(TEXT("STABLE"),
			FVector(Stable.X, 1800.0f, GroundZ + 292.0f), 46.0f);
		// Hay balls (migrated) in the stalls, bale stack by the front.
		for (const FVector2D& HayXY : { FVector2D(1800.0f, 2280.0f),
				FVector2D(2320.0f, 2300.0f) })
		{
			if (!SpawnModel(
					TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Hay_Ball.SM_Fol_Hay_Ball"),
					FVector(HayXY.X, HayXY.Y, GroundZ), 1.1f, 30.0f, false))
			{
				SpawnPrim(SphereMesh, FVector(HayXY.X, HayXY.Y, GroundZ + 46.0f),
					FVector(122.0f, 122.0f, 102.0f), HayTan,
					FRotator::ZeroRotator, false);
			}
		}
		// Grey-box bale stack removed (PIE 2026-12-26: pale stacked
		// slabs in the stable corner). Dekogon crates clustered
		// naturally at the west stall front, pushable physics.
		SpawnPhysicsModel(TEXT("/Game/OldWest/VOL5/Meshes/SM_Crate_01a.SM_Crate_01a"),
			FVector(1760.0f, 1920.0f, GroundZ), 14.0f, 18.0f);
		SpawnPhysicsModel(TEXT("/Game/OldWest/VOL5/Meshes/SM_Crate_02a.SM_Crate_02a"),
			FVector(1890.0f, 1975.0f, GroundZ), -21.0f, 15.0f);
		SpawnPhysicsModel(TEXT("/Game/OldWest/VOL5/Meshes/SM_Crate_03a.SM_Crate_03a"),
			FVector(1735.0f, 2060.0f, GroundZ), 37.0f, 12.0f);
		// Hollow plank trough (same construction as the sign
		// troughs), water below the rim -- not a solid grey box.
		{
			const float TX = 2280.0f, TY = 1920.0f;
			for (const float SideY : { -32.0f, 32.0f })
			{
				SpawnBox(FVector(TX, TY + SideY, GroundZ + 34.0f),
					FVector(280.0f, 8.0f, 24.0f), WoodDark);
				SpawnBox(FVector(TX, TY + SideY, GroundZ + 56.0f),
					FVector(280.0f, 8.0f, 20.0f), WoodWallAlt);
				SpawnBox(FVector(TX, TY + SideY, GroundZ + 68.0f),
					FVector(288.0f, 14.0f, 6.0f), WoodDark, false);
			}
			for (const float EndX : { -136.0f, 136.0f })
			{
				SpawnBox(FVector(TX + EndX, TY, GroundZ + 45.0f),
					FVector(8.0f, 56.0f, 44.0f), WoodDark);
			}
			SpawnBox(FVector(TX, TY, GroundZ + 24.0f),
				FVector(264.0f, 56.0f, 6.0f), WoodDark, false);
			SpawnBox(FVector(TX, TY, GroundZ + 58.0f),
				FVector(262.0f, 54.0f, 4.0f), FLinearColor(0.04f, 0.08f, 0.10f), false);
			for (const float LegX : { -122.0f, 122.0f })
			{
				for (const float LegY : { -26.0f, 26.0f })
				{
					SpawnBox(FVector(TX + LegX, TY + LegY, GroundZ + 11.0f),
						FVector(14.0f, 14.0f, 22.0f), WoodDark);
				}
			}
			UE_LOG(LogNightmareArt, Display,
				TEXT("PROPLOC stable trough hollow-plank at (%.0f,%.0f)"), TX, TY);
		}
		SpawnPhysicsModel(TEXT("/Game/OldWest/VOL5/Meshes/SM_Crate_01a.SM_Crate_01a"),
			FVector(2400.0f, 2050.0f, GroundZ), 20.0f, 18.0f);
		SpawnBarrel(FVector(1660.0f, 2050.0f, GroundZ), 45.0f);
		if (!SpawnModel(TEXT("/Game/WesterTown/Models/Props/SM_Fabric_Sack_Set1.SM_Fabric_Sack_Set1"),
				FVector(1660.0f, 2220.0f, GroundZ), 1.0f, 0.0f, true))
		{
			SpawnPrim(SphereMesh, FVector(1660.0f, 2220.0f, GroundZ + 34.0f),
				FVector(84.0f, 84.0f, 76.0f), HayTan, FRotator::ZeroRotator, true);
		}
	}

	// Dekogon VOL5/6 curated backyard props (agent-local, no NN
	// variants, missing assets degrade to existing dressing).
	{
		int32 DekogonPlaced = 0;
		auto TryProp = [&](const TCHAR* Path, const FVector& Loc, float Yaw, bool bBlock) {
			// Outhouse (2026-12-31): anchored sturdy destructible --
			// 600hp (12 rifle hits), 1200kg, cannot be pushed or
			// shot loose; sustained fire breaks it into debris.
			const bool bOuthouse = FCString::Strstr(Path, TEXT("Outhouse")) != nullptr;
			if (bOuthouse ? SpawnPhysicsModel(Path, Loc, Yaw, 1200.0f,
					TEXT("OuthouseProp"), 600.0f, true)
				: SpawnPhysicsModel(Path, Loc, Yaw,
				FCString::Strstr(Path, TEXT("Bench")) ? 25.0f
				: FCString::Strstr(Path, TEXT("Barrels")) ? 25.0f
				: FCString::Strstr(Path, TEXT("Crate")) ? 18.0f
				: 10.0f,
				FCString::Strstr(Path, TEXT("Bench")) ? FName(TEXT("BenchProp")) : FName(TEXT("MovableProp")),
				// Backyard bench destructible 100hp (2026-12-30
				// destructible-objects branch); others stay props.
				FCString::Strstr(Path, TEXT("Bench")) ? 100.0f : 100000.0f)) { ++DekogonPlaced; }
		};
		TryProp(TEXT("/Game/OldWest/VOL5/Meshes/SM_Outhouse_01a.SM_Outhouse_01a"),
			FVector(-1780.0f, 2280.0f, GroundZ), 180.0f, true);
		TryProp(TEXT("/Game/OldWest/VOL5/Meshes/SM_Barrels_01a.SM_Barrels_01a"),
			FVector(-2050.0f, 1820.0f, GroundZ), 25.0f, true);
		TryProp(TEXT("/Game/OldWest/VOL5/Meshes/SM_Crate_01a.SM_Crate_01a"),
			FVector(620.0f, 1840.0f, GroundZ), -15.0f, true);
		TryProp(TEXT("/Game/OldWest/VOL5/Meshes/SM_Bench_01a.SM_Bench_01a"),
			FVector(-250.0f, 2320.0f, GroundZ), 180.0f, true);
		TryProp(TEXT("/Game/OldWest/VOL6/Meshes/SM_Farm_Tool_01a.SM_Farm_Tool_01a"),
			FVector(1580.0f, 1900.0f, GroundZ), 40.0f, false);
		TryProp(TEXT("/Game/OldWest/VOL6/Meshes/SM_Toolbox_01a.SM_Toolbox_01a"),
			FVector(-1020.0f, 1840.0f, GroundZ), 70.0f, false);
		TryProp(TEXT("/Game/OldWest/VOL6/Meshes/SM_Saw_Blades_01a.SM_Saw_Blades_01a"),
			FVector(-1120.0f, 2060.0f, GroundZ), 10.0f, false);
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN deko backyard props placed=%d"), DekogonPlaced);
	}


	// Dekogon small-batch sets (2026-12-25 user: small quantity,
	// reasonable sets, interactive, perf first). Non-NN meshes only,
	// ~16 props, blocking collision = interactive cover/loot visual.
	// Cart/coffin in VOL2, not imported - pending user add.
	{
		int32 SetPlaced = 0;
		auto TrySet = [&](const TCHAR* Path, const FVector& Loc, float Yaw, bool bBlock) {
			const bool bStatic = FCString::Strstr(Path, TEXT("Rug")) || FCString::Strstr(Path, TEXT("Piano"))
				|| FCString::Strstr(Path, TEXT("Stove")) || FCString::Strstr(Path, TEXT("Candles_01a"));
			if (bStatic ? SpawnModel(Path, Loc, 1.0f, Yaw, bBlock)
				: SpawnPhysicsModel(Path, Loc, Yaw,
				FCString::Strstr(Path, TEXT("Pokertable")) ? 60.0f
				: FCString::Strstr(Path, TEXT("Table")) ? 40.0f
				: FCString::Strstr(Path, TEXT("Armchair")) ? 35.0f
				: FCString::Strstr(Path, TEXT("Chest")) ? 30.0f
				: FCString::Strstr(Path, TEXT("Chair")) ? 12.0f
				: FCString::Strstr(Path, TEXT("Candles_01a")) ? 15.0f
				: FCString::Strstr(Path, TEXT("Candles")) ? 3.0f
				: FCString::Strstr(Path, TEXT("Piano_01b")) ? 20.0f
				: 25.0f,
				FCString::Strstr(Path, TEXT("Chest")) ? FName(TEXT("ChestProp"))
				: FCString::Strstr(Path, TEXT("Armchair")) ? FName(TEXT("ArmchairProp"))
				: FCString::Strstr(Path, TEXT("Pokertable")) ? FName(TEXT("PokerTableProp"))
				: FCString::Strstr(Path, TEXT("Table")) ? FName(TEXT("TableProp"))
				: FCString::Strstr(Path, TEXT("Chair")) ? FName(TEXT("ChairProp"))
				: FName(TEXT("MovableProp")),
				// Destructible furniture tiers (2026-12-30):
				// chest 150hp/3 hits + loot, chair 50hp/1 hit,
				// armchair 100, poker table 150, table 100.
				// Piano bench (Piano_01b) excluded on purpose.
				FCString::Strstr(Path, TEXT("Chest")) ? 150.0f
				: FCString::Strstr(Path, TEXT("Pokertable")) ? 150.0f
				: FCString::Strstr(Path, TEXT("Armchair")) ? 100.0f
				: FCString::Strstr(Path, TEXT("Table")) ? 100.0f
				: FCString::Strstr(Path, TEXT("Chair")) ? 50.0f
				: 100000.0f)) { ++SetPlaced; }
		};
		// Hotel interior: poker table + 4 chairs set, piano, armchair, rug.
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Rug_01a.SM_Rug_01a"),
			FVector(-1100.0f, 650.0f, GroundZ + 122.0f), 0.0f, false);
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Pokertable_01a.SM_Pokertable_01a"),
			FVector(-1100.0f, 650.0f, GroundZ + 120.0f), 15.0f, true);
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Chair_04a.SM_Chair_04a"),
			FVector(-1100.0f, 520.0f, GroundZ + 120.0f), 0.0f, true);
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Chair_05a.SM_Chair_05a"),
			FVector(-1100.0f, 790.0f, GroundZ + 120.0f), 180.0f, true);
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Chair_04a.SM_Chair_04a"),
			FVector(-1240.0f, 650.0f, GroundZ + 120.0f), 90.0f, true);
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Chair_05a.SM_Chair_05a"),
			FVector(-960.0f, 650.0f, GroundZ + 120.0f), -90.0f, true);
		// Piano cluster in the Hotel lobby's east-wall corner,
		// clear of the bar counter (PIE 2026-12-26: at
		// -1100,1240 it was embedded in the curved counter --
		// "how do you do business"). Natural clutter principle
		// (user 2026-12-26): lived-in spaces are order inside
		// mess; props cluster with casual offsets/angles, not
		// test-grid spacing -- just no interpenetration.
		// Piano SM_Piano_01a 162x72x142, front local +Y
		// (geometry Y -24..48 probed 2026-12-26); yaw 86 turns
		// keys west into the lobby, back ~x=-314 with a casual
		// gap to the east wall (footprint east edge -250),
		// long axis along the wall at y~426, south of the bar
		// and east of the poker set, door path (x=-1100) clear.
		// Interior floor top is GroundZ+120 (grounded in the
		// 2026-12-26 capture at the old spot; floor trace hits
		// the mezzanine, so the measured value is used).
		// Bench SM_Piano_01b (80x33x52) askew in front of the
		// keys, offset north; table candlestick on the piano
		// top (top Z = floor+142) near its north end.
		// West-wall lobby cluster, clear of counter/pillar and
		// the door path (PIE 2026-12-26: east-wall piano read as
		// underground/hidden, only a fallen candlestick showed).
		// Inside, behind the west window left of the door
		// (user 2026-12-26, repeated): window wall x~-1473,
		// piano back to the window at (-1350,980), keys east
		// into the lobby (yaw 90, front local +Y -> +X), clear
		// of the curved bar counter (north y~1280 embedded it)
		// and the poker set (-1100,650).
		// Piano back against the west window wall (wall x~-1473,
		// piano back local -24 -> x=-1464, 9cm gap; was -1350
		// leaving ~99cm). Bench centred in front of the keys
		// (keys front x=-1392, bench centre -1320, ~45cm clear
		// of the key slip), slight casual angle/offset.
		// Yaw -90 (capture 2026-12-26: yaw +90 put the keys
		// against the window and the flat back to the room;
		// UE yaw +90 maps local +Y to -X, so -90 maps the
		// front/keys to +X east into the lobby).
		TrySet(TEXT("/Game/OldWest/VOL6/Meshes/SM_Piano_01a.SM_Piano_01a"),
			FVector(-1440.0f, 980.0f, GroundZ + 120.0f), -90.0f, true);
		TrySet(TEXT("/Game/OldWest/VOL6/Meshes/SM_Piano_01b.SM_Piano_01b"),
			FVector(-1320.0f, 972.0f, GroundZ + 120.0f), 86.0f, true);
		// Candlestick static on the piano top so it cannot fall
		// to the rug and orphan the group.
		if (SpawnModel(TEXT("/Game/OldWest/VOL6/Meshes/SM_Candles_01b.SM_Candles_01b"),
			FVector(-1440.0f, 1055.0f, GroundZ + 262.0f), 1.0f, 20.0f, false))
		{
			++SetPlaced;
		}
		// Floor candelabra removed (user 2026-12-26); the small
		// candlestick on the piano top above stays.
		// Armchair joins the piano lobby cluster, angled
		// casually toward the piano/poker area (natural
		// clutter, not aligned); resting on the interior
		// floor top GroundZ+120 like the piano set.
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Armchair_01a.SM_Armchair_01a"),
			FVector(-1420.0f, 1180.0f, GroundZ + 120.0f), -128.0f, true);
		// Table candlestick SM_Candles_01b (21x21x52) on the poker
		// table top (table height 85cm probed).
		TrySet(TEXT("/Game/OldWest/VOL6/Meshes/SM_Candles_01b.SM_Candles_01b"),
			FVector(-1100.0f, 650.0f, GroundZ + 205.0f), 0.0f, false);
		// CommonHouse interior: table + 2 chairs, stove, chest.
		TrySet(TEXT("/Game/OldWest/VOL1/Meshes/SM_Table_01a.SM_Table_01a"),
			FVector(1150.0f, 700.0f, GroundZ + 120.0f), 0.0f, true);
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Chair_04a.SM_Chair_04a"),
			FVector(1150.0f, 590.0f, GroundZ + 120.0f), 0.0f, true);
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Chair_05a.SM_Chair_05a"),
			FVector(1150.0f, 815.0f, GroundZ + 120.0f), 180.0f, true);
		// Stove SM_Stove_01a (96x122x145, flue pipe local -Y,
		// front local +Y; geometry Y -76..+46). History: floated
		// outside the CommonHouse east wall, then inside its NE
		// corner with the pipe facing into the room (user PIE
		// 2026-12-27: flue must exhaust outside, against a wall).
		// House wall survey (captures 2026-12-27): north wall =
		// window / built-in bookshelf / window, east = window /
		// door / window, south = door + window, west = staircase
		// partition -- no solid exterior segment fits the stove,
		// so it moves to the Hotel lobby east wall, solid segment
		// south of the bar. Yaw +90 turns pipe local -Y to +X
		// (east, into/through the wall; tip at centre+76=-259,
		// wall interior face ~-270) and the front west into the
		// lobby. Interior floor top GroundZ+120 like the piano.
		TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Stove_01a.SM_Stove_01a"),
			FVector(-335.0f, 300.0f, GroundZ + 120.0f), 90.0f, true);
		// Closed chest SM_Chest_05c (66x104x69 probed 2026-12-26):
		// 05a alone is the open body and 05b the lid; the open
		// body's inner faces are backface-culled (material
		// two_sided=False), which is why it read as an invisible
		// frame and a small crate was substituted. 05c is the
		// complete closed chest. Front is local +X (pivot at the
		// +X face), yaw 90 faces it north into the room, long
		// axis along the south wall. Pushable physics, 45kg.
		// Three chests together on the house second floor so
		// lighting cannot hide the judgement (user 2026-12-26).
		// Floor slab traced near GroundZ+600 (house 2F); spacing 180cm
		// clears the 66cm width at yaw 0 (long axis Y 104).
		// House 2F floor top is 600 absolute (GroundZ+500):
		// ground floor 220 + 380 storey. The old GroundZ+600
		// (=700) floated the chests 100cm on an invisible
		// support plate that also blocked the player (PIE
		// 2026-12-26) -- plate removed, chests rest on the
		// real floor collision, clustered naturally.
		{
			const FVector ChestSpots[] = {
				FVector(1120.0f, 835.0f, GroundZ + 500.0f),
				FVector(1215.0f, 868.0f, GroundZ + 500.0f),
				FVector(1305.0f, 828.0f, GroundZ + 500.0f),
			};
			const float ChestYaws[] = { 8.0f, -14.0f, 22.0f };
			for (int32 i = 0; i < 3; ++i)
			{
				TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Chest_05c.SM_Chest_05c"),
					ChestSpots[i], ChestYaws[i], true);
			}
		}
		// Weapon chests (2027-01-01): one each Hotel 2F room,
		// backyard stable, under the water tower. Same ChestProp
		// destructible (150hp), breaking drops a weapon pickup.
		// Hotel 2F floor ~GroundZ+350 (item second-floor zone);
		// stable centre (2050,2100); tower centre (-2150,2075).
		{
			const FVector WeaponChestSpots[] = {
				FVector(-1100.0f, 1100.0f, GroundZ + 520.0f),
				FVector(1900.0f, 2280.0f, GroundZ),
				FVector(-2150.0f, 1900.0f, GroundZ),
			};
			const float WeaponChestYaws[] = { -20.0f, 180.0f, 35.0f };
			for (int32 i = 0; i < 3; ++i)
			{
				TrySet(TEXT("/Game/OldWest/VOL5/Meshes/SM_Chest_05c.SM_Chest_05c"),
					WeaponChestSpots[i], WeaponChestYaws[i], true);
			}
			UE_LOG(LogNightmareArt, Display,
				TEXT("WEAPONCHESTS hotel2f=-1100,1100 stable=1900,2280 tower=-2150,1900"));
		}
		// VOL2 real assets (user added 2026-12-25): cart front
		// yard, coffin backyard. Heavy movable physics props.
		// Cart 450kg (2026-12-30 PIE: 180kg pushed too light);
		// heavy tier friction/damping in DestructibleCrate.
		if (SpawnPhysicsModel(TEXT("/Game/OldWest/VOL2/Meshes/SM_Cart_01a.SM_Cart_01a"),
			FVector(700.0f, -550.0f, GroundZ), 25.0f, 450.0f, TEXT("CartProp"))) { ++SetPlaced; }
		// Cart_Add omitted: overlapping physics boxes explode.
		// Coffin leaning back against the water tower's east
		// cross-braces (tower centre -2150,2075, east legs/brace
		// plane x=-2000), hexagonal lid facing east into the yard.
		if (SpawnUprightCoffin(FVector(-1935.0f, 2075.0f, GroundZ), 90.0f, 14.0f)) { ++SetPlaced; }
		if (SpawnUprightCoffin(FVector(-1935.0f, 1920.0f, GroundZ), 90.0f, 10.0f)) { ++SetPlaced; }
		if (SpawnUprightCoffin(FVector(-1935.0f, 2230.0f, GroundZ), 90.0f, 18.0f)) { ++SetPlaced; }
		if (SpawnLyingCoffin(FVector(-1750.0f, 1850.0f, GroundZ), 20.0f)) { ++SetPlaced; }
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN deko sets placed=%d (piano-cluster@hotel-west-window-1350,980 bench@-1185,965 lying-coffin@backyard-tower-se-1750,1850 chest05c-x3@house2f cart@700,-550 upright-coffin@-1935,2075)"),
			SetPlaced);
	}

	// First destructible batch (2026-12-26): 10 wooden crates +
	// 10 barrels, pushable + destructible (100hp = two default
	// projectile hits), distributed over five explicit locations
	// so one PIE session tests them all without restart; reduce
	// counts after the test. Crate SM_Crate_01a (60x39x45
	// probed) at 1.5x, barrel SM_Barrels_03a (65x71x81 probed)
	// at 1.1x. Loc.Z is the resting surface.
	{
		struct FBatchSpot { const TCHAR* Where; float X; float Y; float ZOff = 0.0f; };
		const FBatchSpot CrateSpots[] = {
			{TEXT("hotel-porch"), -1680.0f, 330.0f, 82.0f},
			{TEXT("hotel-porch"), -1680.0f, 970.0f, 82.0f},
			{TEXT("hotel-sign"), -1420.0f, -300.0f},
			{TEXT("hotel-sign"), -780.0f, -300.0f},
			{TEXT("house-sign-clearing"), 760.0f, -60.0f},
			{TEXT("house-sign-clearing"), 1540.0f, -60.0f},
			{TEXT("house-living-room"), 720.0f, 920.0f, 120.0f},
			{TEXT("house-living-room"), 720.0f, 760.0f, 120.0f},
			{TEXT("street-cluster"), 940.0f, -1030.0f},
			{TEXT("street-cluster"), 1080.0f, -880.0f},
		};
		const FBatchSpot BarrelSpots[] = {
			{TEXT("hotel-porch"), -1560.0f, 300.0f, 82.0f},
			{TEXT("hotel-porch"), -1560.0f, 1000.0f, 82.0f},
			{TEXT("hotel-sign"), -1280.0f, -340.0f},
			{TEXT("hotel-sign"), -920.0f, -340.0f},
			{TEXT("house-sign-clearing"), 900.0f, -110.0f},
			{TEXT("house-sign-clearing"), 1400.0f, -110.0f},
			{TEXT("house-living-room"), 860.0f, 950.0f, 120.0f},
			{TEXT("house-living-room"), 860.0f, 620.0f, 120.0f},
			{TEXT("street-cluster"), 800.0f, -880.0f},
			{TEXT("street-cluster"), 1220.0f, -1030.0f},
		};
		auto SpawnDestructible = [&](const TCHAR* MeshPath,
			const FBatchSpot& Spot, float Scale, float MassKg,
			const FName& Tag, float Yaw) -> bool
		{
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
			if (!Mesh)
			{
				UE_LOG(LogNightmareArt, Warning,
					TEXT("WESTERN MISSING destructible %s"), MeshPath);
				return false;
			}
			const FBoxSphereBounds B = Mesh->GetBounds();
			const FVector SpawnLoc(Spot.X, Spot.Y,
				GroundZ + Spot.ZOff - (B.Origin.Z - B.BoxExtent.Z) * Scale + 2.0f);
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmareDestructibleCrate* Prop =
				World->SpawnActor<ANightmareDestructibleCrate>(
					SpawnLoc, FRotator(0.0f, Yaw, 0.0f), P);
			if (!Prop)
			{
				return false;
			}
			Prop->InitCrate(Mesh, Scale, 100.0f, MassKg, Tag);
			UE_LOG(LogNightmareArt, Display,
				TEXT("DESTRUCTIBLE %s %s at (%.0f,%.0f)"),
				*Tag.ToString(), Spot.Where, Spot.X, Spot.Y);
			return true;
		};
		int32 CratesPlaced = 0;
		int32 BarrelsPlaced = 0;
		for (int32 i = 0; i < UE_ARRAY_COUNT(CrateSpots); ++i)
		{
			if (SpawnDestructible(
				TEXT("/Game/OldWest/VOL5/Meshes/SM_Crate_01a.SM_Crate_01a"),
				CrateSpots[i], 1.5f, 6.0f, TEXT("PilotCrate"),
				static_cast<float>(i * 23 % 70))) { ++CratesPlaced; }
		}
		for (int32 i = 0; i < UE_ARRAY_COUNT(BarrelSpots); ++i)
		{
			if (SpawnDestructible(
				TEXT("/Game/OldWest/VOL5/Meshes/SM_Barrels_03a.SM_Barrels_03a"),
				BarrelSpots[i], 1.1f, 10.0f, TEXT("PilotBarrel"),
				static_cast<float>(i * 31 % 80))) { ++BarrelsPlaced; }
		}
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN destructible batch crates=%d barrels=%d (hotel-porch,hotel-sign,house-sign-clearing,house-living-room,street-cluster)"),
			CratesPlaced, BarrelsPlaced);
	}

	// Backyard lanterns + warm pools so the strip reads in the fog.
	SpawnLantern(FVector(-1720.0f, 2075.0f, GroundZ)); // lights the coffin face
	SpawnLantern(FVector(-1650.0f, 1780.0f, GroundZ));
	SpawnLantern(FVector(420.0f, 1780.0f, GroundZ));
	SpawnLantern(FVector(1600.0f, 1720.0f, GroundZ));
	SpawnWarmLight(FVector(0.0f, 2100.0f, GroundZ + 320.0f), 4600.0f, 1250.0f);
	SpawnWarmLight(FVector(2050.0f, 2000.0f, GroundZ + 300.0f), 4000.0f, 1050.0f);
	UE_LOG(LogNightmareArt, Display,
		TEXT("WESTERN backyard applied fenceY=%.0f facilities="
			"waterTower,woodpile,well,laundry,garden,stable"),
		Layout::BackyardMinY);

	// ---- 9. Distant backdrop ring + ZBrush terrain ----------------------
	// No blank horizon: cliff/pillar/distant rocks, dead trees and
	// scrub ring the fence at 45-150m as fog silhouettes (instanced,
	// no shadow, no collision -- perf: one draw per mesh type).
	// ZBrush-sculpted RockCluster/RubbleSlab dress the near ground and
	// MesaSilhouette masses anchor the skyline (Tools/ZBrush/
	// TerrainBatchTemplate.txt, imported by import_zbrush_terrain.py;
	// missing assets degrade to the Fab ring alone).
	{
		FRandomStream BackdropRng(20261223);
		auto RingTransforms = [&](int32 Count, float MinR, float MaxR,
			float MinScale, float MaxScale, float BaseZ) -> TArray<FTransform>
		{
			TArray<FTransform> Out;
			for (int32 i = 0; i < Count; ++i)
			{
				const float Angle = (float(i) + BackdropRng.FRandRange(-0.4f, 0.4f))
					/ float(Count) * 2.0f * PI;
				const float R = BackdropRng.FRandRange(MinR, MaxR);
				const float Scale = BackdropRng.FRandRange(MinScale, MaxScale);
				Out.Add(FTransform(
					FRotator(0.0f, BackdropRng.FRandRange(0.0f, 360.0f), 0.0f),
					FVector(FMath::Cos(Angle) * R, 300.0f + FMath::Sin(Angle) * R, BaseZ),
					FVector(Scale)));
			}
			return Out;
		};
		int32 BackdropCount = 0;
		BackdropCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Rocks/SM_Cliff_Rock_1.SM_Cliff_Rock_1"),
			RingTransforms(14, 7500.0f, 13000.0f, 0.8f, 1.4f, GroundZ - 200.0f));
		BackdropCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Rocks/SM_Cliff_Rock_3.SM_Cliff_Rock_3"),
			RingTransforms(12, 8000.0f, 14000.0f, 0.7f, 1.2f, GroundZ - 200.0f));
		BackdropCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Rocks/SM_Pillar_Rock_1.SM_Pillar_Rock_1"),
			RingTransforms(10, 6500.0f, 11000.0f, 0.35f, 0.6f, GroundZ - 100.0f));
		BackdropCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Rocks/SM_Dist_Rock_Set1.SM_Dist_Rock_Set1"),
			RingTransforms(16, 9000.0f, 14000.0f, 0.35f, 0.6f, GroundZ - 100.0f));
		BackdropCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Dead_Tree_1.SM_Fol_Dead_Tree_1"),
			RingTransforms(26, 4200.0f, 8000.0f, 1.2f, 2.2f, GroundZ));
		BackdropCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Dead_Tree_2.SM_Fol_Dead_Tree_2"),
			RingTransforms(22, 4200.0f, 8500.0f, 1.2f, 2.2f, GroundZ));
		BackdropCount += SpawnISM(TEXT("/Game/WesterTown/Models/Nature/Foliage/SM_Fol_Bush_1.SM_Fol_Bush_1"),
			RingTransforms(70, 3600.0f, 7000.0f, 1.0f, 2.4f, GroundZ));
		// ZBrush mesa skyline (large, far, fog silhouette).
		BackdropCount += SpawnISM(TEXT("/Game/Art/Terrain/SM_ZB_MesaSilhouette.SM_ZB_MesaSilhouette"),
			RingTransforms(8, 13000.0f, 18000.0f, 5.0f, 8.0f, GroundZ - 300.0f));
		// ZBrush near-ground dressing: rock clusters at fence corners /
		// street ends, rubble slabs breaking the road and yard surfaces.
		int32 ZBrushNear = 0;
		for (const FVector& Loc : { FVector(-2550.0f, -1650.0f, GroundZ),
			FVector(2550.0f, -1650.0f, GroundZ), FVector(-2550.0f, 2350.0f, GroundZ),
			FVector(2550.0f, 2350.0f, GroundZ), FVector(-1900.0f, -1500.0f, GroundZ),
			FVector(1900.0f, 1500.0f, GroundZ) })
		{
			if (SpawnModel(TEXT("/Game/Art/Terrain/SM_ZB_RockCluster.SM_ZB_RockCluster"),
					Loc, 0.45f, BackdropRng.FRandRange(0.0f, 360.0f), true))
			{
				++ZBrushNear;
			}
		}
		for (const FVector& Loc : { FVector(-2100.0f, -1150.0f, GroundZ + 4.0f),
			FVector(2150.0f, -1100.0f, GroundZ + 4.0f), FVector(300.0f, 1900.0f, GroundZ + 4.0f),
			FVector(-1600.0f, 1750.0f, GroundZ + 4.0f) })
		{
			if (SpawnModel(TEXT("/Game/Art/Terrain/SM_ZB_RubbleSlab.SM_ZB_RubbleSlab"),
					Loc, 0.35f, BackdropRng.FRandRange(0.0f, 360.0f), false))
			{
				++ZBrushNear;
			}
		}
		UE_LOG(LogNightmareArt, Display,
			TEXT("WESTERN backdrop instances=%d zbrushNear=%d"), BackdropCount, ZBrushNear);
	}

	UE_LOG(LogNightmareArt, Display,
		TEXT("WESTERN scene applied legacyHidden=%d largeFab=%d smallFab=%d "
			"scatter=%d (fab=%d fallback=%d) playArea X[%.0f,%.0f] Y[%.0f,%.0f]"),
		LegacyHidden, bLargeFab ? 1 : 0, bSmallFab ? 1 : 0,
		Scatter.Num(), ScatterFab, ScatterFallback,
		-HalfX, HalfX, MinY, MaxY);
}
