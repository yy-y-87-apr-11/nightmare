// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareDevGameMode.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "NightmareDevCharacter.h"
#include "NightmareEnemySpawner.h"
#include "NightmareItemSpawner.h"
#include "NightmareSceneLayout.h"

ANightmareDevGameMode::ANightmareDevGameMode()
{
	DefaultPawnClass = ANightmareDevCharacter::StaticClass();
	// Western-town layout: player spawns in the open clearing / dirt
	// street in front of both building doors (see NightmareSceneLayout).
	ItemSpawnerLocation = NightmareSceneLayout::ItemSpawnerOrigin;
	EnemySpawnerLocation = NightmareSceneLayout::EnemySpawnerOrigin;
	SafeSpawnLocation = NightmareSceneLayout::PlayerSpawn;
	bForceSafeSpawnLocation = true;
	SpawnTraceHeight = 8000.0f;
	SpawnSurfacePadding = 92.0f;
}

void ANightmareDevGameMode::ApplySafeSpawnTransforms()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<AActor*> Starts;
	UGameplayStatics::GetAllActorsOfClass(World, APlayerStart::StaticClass(), Starts);
	for (AActor* Actor : Starts)
	{
		APlayerStart* Start = Cast<APlayerStart>(Actor);
		if (!Start)
		{
			continue;
		}

		FVector Loc = Start->GetActorLocation();
		if (bForceSafeSpawnLocation || Loc.Z < SafeSpawnLocation.Z)
		{
			Loc.X = SafeSpawnLocation.X;
			Loc.Y = SafeSpawnLocation.Y;
			Loc.Z = SafeSpawnLocation.Z;
			// PlayerStart capsules are often Static; moving them without Movable spams PIE warnings.
			if (USceneComponent* Root = Start->GetRootComponent())
			{
				Root->SetMobility(EComponentMobility::Movable);
			}
			Start->SetActorLocation(Loc, false, nullptr, ETeleportType::TeleportPhysics);
			Start->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
		}
	}
}

void ANightmareDevGameMode::EnsurePawnSafeSpawn(APawn* Pawn, const FVector& SlotOffset) const
{
	if (!Pawn || !GetWorld())
	{
		return;
	}
	UWorld* World = GetWorld();
	const FVector2D DesiredXY(
		SafeSpawnLocation.X + SlotOffset.X,
		SafeSpawnLocation.Y + SlotOffset.Y);

	float CapsuleRadius = 34.0f;
	float CapsuleHalfHeight = 88.0f;
	if (const ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
		{
			CapsuleRadius = Capsule->GetScaledCapsuleRadius();
			CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		}
	}

	// Ground under a candidate XY. Take every hit of a sky-down trace
	// and keep the highest surface at or below the intended spawn
	// centre: overhead porch / roof / sign geometry is ignored, the
	// street surface (Z~104) wins.
	auto GroundZAt = [&](const FVector2D& XY, float& OutGroundZ) -> bool
	{
		TArray<FHitResult> Hits;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareSafeSpawn), false, Pawn);
		World->LineTraceMultiByChannel(
			Hits,
			FVector(XY.X, XY.Y, SafeSpawnLocation.Z + SpawnTraceHeight),
			FVector(XY.X, XY.Y, SafeSpawnLocation.Z - SpawnTraceHeight),
			ECC_WorldStatic, Params);
		bool bFound = false;
		float BestZ = -1.0e9f;
		for (const FHitResult& Hit : Hits)
		{
			if (Hit.ImpactPoint.Z <= SafeSpawnLocation.Z && Hit.ImpactPoint.Z > BestZ)
			{
				BestZ = Hit.ImpactPoint.Z;
				bFound = true;
			}
		}
		OutGroundZ = BestZ;
		return bFound;
	};

	// A candidate is usable only if the pawn capsule (shrunk 2cm so
	// resting ground contact does not count) overlaps nothing blocking.
	// This keeps the pawn out of props/walls/other pawns whose collision
	// now blocks (fence, barrels, crates, lantern posts, ...).
	auto CandidateAt = [&](const FVector2D& XY, FVector& OutTarget) -> bool
	{
		float GroundZ = 0.0f;
		float TargetZ = SafeSpawnLocation.Z;
		if (GroundZAt(XY, GroundZ))
		{
			TargetZ = GroundZ + FMath::Max(SpawnSurfacePadding, CapsuleHalfHeight + 2.0f);
		}
		else if (!bForceSafeSpawnLocation && Pawn->GetActorLocation().Z >= SafeSpawnLocation.Z)
		{
			return false;
		}
		OutTarget = FVector(XY.X, XY.Y, TargetZ);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareSafeSpawnOverlap), false, Pawn);
		const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(
			FMath::Max(1.0f, CapsuleRadius - 2.0f),
			FMath::Max(CapsuleRadius, CapsuleHalfHeight - 2.0f));
		return !World->OverlapBlockingTestByChannel(
			OutTarget, FQuat::Identity, ECC_Pawn, CapsuleShape, Params);
	};

	// Desired spot first, then widening rings (open lot to the south /
	// behind the spawn facing first) until a free capsule spot is found.
	TArray<FVector2D> Offsets;
	Offsets.Add(FVector2D::ZeroVector);
	const FVector2D Directions[] = {
		FVector2D(0.0f, -1.0f), FVector2D(-1.0f, -1.0f), FVector2D(1.0f, -1.0f),
		FVector2D(-1.0f, 0.0f), FVector2D(1.0f, 0.0f),
		FVector2D(-1.0f, 1.0f), FVector2D(1.0f, 1.0f), FVector2D(0.0f, 1.0f),
	};
	for (const float Ring : {90.0f, 180.0f, 270.0f, 360.0f})
	{
		for (const FVector2D& Dir : Directions)
		{
			Offsets.Add(Dir.GetSafeNormal() * Ring);
		}
	}

	FVector Target = FVector(DesiredXY.X, DesiredXY.Y, SafeSpawnLocation.Z);
	bool bPlaced = false;
	for (const FVector2D& Offset : Offsets)
	{
		if (CandidateAt(DesiredXY + Offset, Target))
		{
			bPlaced = true;
			break;
		}
	}
	if (!bPlaced)
	{
		// Nothing free nearby: still put the pawn on the ground at the
		// desired XY rather than leaving it wherever it was.
		float GroundZ = 0.0f;
		if (GroundZAt(DesiredXY, GroundZ))
		{
			Target.Z = GroundZ + FMath::Max(SpawnSurfacePadding, CapsuleHalfHeight + 2.0f);
		}
		UE_LOG(LogTemp, Warning,
			TEXT("SAFE SPAWN no free capsule spot near %s, using %s"),
			*FVector(DesiredXY.X, DesiredXY.Y, SafeSpawnLocation.Z).ToCompactString(),
			*Target.ToCompactString());
	}

	Pawn->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}
	if (AController* Controller = Pawn->GetController())
	{
		Controller->SetControlRotation(FRotator(0.0f, 90.0f, 0.0f));
	}
	UE_LOG(LogTemp, Display, TEXT("SAFE SPAWN pawn=%s target=%s free=%d"),
		*Pawn->GetName(), *Target.ToCompactString(), bPlaced ? 1 : 0);
}

void ANightmareDevGameMode::BeginPlay()
{
	Super::BeginPlay();
	ApplySafeSpawnTransforms();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ItemSpawner = World->SpawnActor<ANightmareItemSpawner>(
		ANightmareItemSpawner::StaticClass(),
		ItemSpawnerLocation,
		FRotator::ZeroRotator,
		Params);
	EnemySpawner = World->SpawnActor<ANightmareEnemySpawner>(
		ANightmareEnemySpawner::StaticClass(),
		EnemySpawnerLocation,
		FRotator::ZeroRotator,
		Params);
}

void ANightmareDevGameMode::RestartPlayer(AController* NewPlayer)
{
	ApplySafeSpawnTransforms();
	Super::RestartPlayer(NewPlayer);
	if (NewPlayer)
	{
		EnsurePawnSafeSpawn(NewPlayer->GetPawn());
	}
}
