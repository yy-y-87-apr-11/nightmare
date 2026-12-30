// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareProjectileActor.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "NightmareEnemyActor.h"
#include "NightmareDestructibleCrate.h"
#include "NightmareDevCharacter.h"
#include "UObject/ConstructorHelpers.h"

ANightmareProjectileActor::ANightmareProjectileActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	bConsumed = false;
	FlightDirection = FVector(1.0f, 0.0f, 0.0f);
	Speed = 6000.0f;
	Damage = 5.0f;
	Trajectory = ENightmareProjectileTrajectory::StraightLine;
	HalfExtents = FVector(40.0f, 4.0f, 4.0f);
	MaxLifetime = 3.0f;
	Age = 0.0f;

	HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
	SetRootComponent(HitBox);
	HitBox->SetMobility(EComponentMobility::Movable);
	HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitBox->SetCollisionObjectType(ECC_WorldDynamic);
	HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitBox->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	HitBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	HitBox->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Overlap);
	HitBox->SetGenerateOverlapEvents(true);

	GrayboxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxMesh"));
	GrayboxMesh->SetupAttachment(HitBox);
	GrayboxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		GrayboxMesh->SetStaticMesh(CubeMesh.Object);
	}

	ApplyVisualFromHalfExtents();
}

float ANightmareProjectileActor::ComputeDefaultSpeed(float WalkSpeed)
{
	return FMath::Max(0.0f, WalkSpeed) * 10.0f;
}

float ANightmareProjectileActor::ComputeDefaultDamage(float PlayerMaxStamina)
{
	return FMath::Max(0.0f, PlayerMaxStamina) / 20.0f;
}

FVector ANightmareProjectileActor::ComputeConvergedAimDirection(
	const FVector& SpawnLocation,
	const FVector& CameraDirection,
	const FVector& AimPoint,
	bool bHasAimPoint)
{
	const FVector CamDir = CameraDirection.GetSafeNormal();
	if (CamDir.IsNearlyZero())
	{
		return FVector(1.0f, 0.0f, 0.0f);
	}
	if (!bHasAimPoint)
	{
		return CamDir;
	}
	const FVector ToAim = AimPoint - SpawnLocation;
	const float Distance = static_cast<float>(ToAim.Size());
	if (Distance < 60.0f)
	{
		return CamDir; // Point-blank: parallel ray already connects.
	}
	const FVector Converged = ToAim / Distance;
	// Reject aim points that would bend the shot implausibly far off
	// the crosshair ray (cos 35deg ~ 0.82): those come from geometry
	// between the camera and the muzzle, not from the target.
	if (FVector::DotProduct(Converged, CamDir) < 0.82f)
	{
		return CamDir;
	}
	return Converged;
}

float ANightmareProjectileActor::ComputeSweepRadius(const FVector& InHalfExtents)
{
	const float HalfWidth = FMath::Max(
		static_cast<float>(InHalfExtents.Y), static_cast<float>(InHalfExtents.Z));
	return FMath::Clamp(HalfWidth * 2.0f, 14.0f, 24.0f);
}

void ANightmareProjectileActor::ApplyVisualFromHalfExtents()
{
	if (HitBox)
	{
		HitBox->SetBoxExtent(HalfExtents, true);
	}
	if (GrayboxMesh)
	{
		constexpr float DefaultCubeExtent = 50.0f;
		GrayboxMesh->SetRelativeScale3D(FVector(
			(HalfExtents.X * 2.0f) / DefaultCubeExtent,
			(HalfExtents.Y * 2.0f) / DefaultCubeExtent,
			(HalfExtents.Z * 2.0f) / DefaultCubeExtent));
	}
}

void ANightmareProjectileActor::ConfigureProjectile(
	const FVector& InDirection,
	float InSpeed,
	float InDamage,
	ENightmareProjectileTrajectory InTrajectory,
	const FVector& InHalfExtents)
{
	FVector Dir = InDirection;
	if (!Dir.Normalize())
	{
		Dir = FVector(1.0f, 0.0f, 0.0f);
	}
	FlightDirection = Dir;
	Speed = FMath::Max(0.0f, InSpeed);
	Damage = FMath::Max(0.0f, InDamage);
	Trajectory = InTrajectory;
	HalfExtents = InHalfExtents.ComponentMax(FVector::ZeroVector);
	ApplyVisualFromHalfExtents();
	SetActorRotation(Dir.Rotation());
}

void ANightmareProjectileActor::BeginPlay()
{
	Super::BeginPlay();
	if (HitBox)
	{
		HitBox->OnComponentBeginOverlap.AddDynamic(this, &ANightmareProjectileActor::OnHitBeginOverlap);
	}
}

void ANightmareProjectileActor::TryResolveSweepHit(const FHitResult& Hit)
{
	if (bConsumed || !Hit.bBlockingHit)
	{
		return;
	}

	AActor* HitActor = Hit.GetActor();
	if (HitActor == GetOwner() || HitActor == GetInstigator())
	{
		return;
	}

	if (ANightmareEnemyActor* Enemy = Cast<ANightmareEnemyActor>(HitActor))
	{
		TryApplyHitToEnemy(Enemy);
		return;
	}

	if (ANightmareDestructibleCrate* Crate = Cast<ANightmareDestructibleCrate>(HitActor))
	{
		// Pilot destructible crates: damage plus a shove along
		// the shot so a hit visibly moves the crate.
		Crate->ApplyCrateDamage(Damage, FlightDirection * 420.0f
			+ FVector(0.0f, 0.0f, 60.0f));
		Consume();
		return;
	}

	// Walls / pad — stop the projectile so high speed does not tunnel through geometry.
	Consume();
}

FVector ANightmareProjectileActor::TickFlight(float DeltaSeconds)
{
	if (bConsumed || DeltaSeconds <= 0.0f || Speed <= 0.0f)
	{
		return FVector::ZeroVector;
	}

	FVector Delta = FVector::ZeroVector;
	switch (Trajectory)
	{
	case ENightmareProjectileTrajectory::StraightLine:
		Delta = FlightDirection * (Speed * DeltaSeconds);
		break;
	default:
		Delta = FlightDirection * (Speed * DeltaSeconds);
		break;
	}

	const FVector Before = GetActorLocation();
	const FVector Target = Before + Delta;

	// Specs use NewObject without a World — keep teleport so TickFlight math stays deterministic.
	if (UWorld* World = GetWorld())
	{
		// Swept-sphere flight collision. The old path relied on
		// AddActorWorldOffset(sweep=true) plus overlap events, but the
		// HitBox only *overlaps* WorldDynamic/WorldStatic, so the sweep
		// never produced a blocking hit (TryResolveSweepHit was dead
		// code) and overlaps only test the destination: at 6000cm/s a
		// 30fps step is 200cm, wider than projectile length (80) +
		// enemy capsule diameter (80), so shots tunnelled through
		// enemies on frame hitches. Sweep a sphere along the whole
		// step on the Visibility channel instead — enemy capsules and
		// level geometry block Visibility, while touch spheres,
		// pickups and other projectiles ignore it. Pawns are skipped
		// so friendly bodies never eat the shot (the projectile has
		// always ignored ECC_Pawn).
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareProjectileSweep), false, this);
		if (AActor* OwnerActor = GetOwner())
		{
			Params.AddIgnoredActor(OwnerActor);
		}
		if (APawn* InstigatorPawn = GetInstigator())
		{
			Params.AddIgnoredActor(InstigatorPawn);
		}
		// Ignore every pawn up front: a multi-sweep stops at the first
		// blocking hit, so a friendly body in front would otherwise
		// hide an enemy behind them within the same step.
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			if (APawn* PawnActor = *It)
			{
				Params.AddIgnoredActor(PawnActor);
			}
		}
		TArray<FHitResult> Hits;
		World->SweepMultiByChannel(
			Hits, Before, Target, FQuat::Identity, ECC_Visibility,
			FCollisionShape::MakeSphere(ComputeSweepRadius(HalfExtents)), Params);

		const FHitResult* BestHit = nullptr;
		for (const FHitResult& Hit : Hits)
		{
			if (!Hit.bBlockingHit)
			{
				continue;
			}
			AActor* HitActor = Hit.GetActor();
			if (!HitActor || HitActor == GetOwner() || HitActor == GetInstigator()
				|| HitActor->IsA<APawn>())
			{
				continue;
			}
			if (const ANightmareEnemyActor* Enemy = Cast<ANightmareEnemyActor>(HitActor))
			{
				if (Enemy->IsDespawned()
					|| (Enemy->IsGameplayFrozen() && !Enemy->IsPossessedDrive()))
				{
					continue; // Pass through frozen (not possessed) enemies.
				}
			}
			if (!BestHit || Hit.Time < BestHit->Time)
			{
				BestHit = &Hit;
			}
		}

		if (BestHit)
		{
			const FHitResult Hit = *BestHit;
			const FVector Displacement = Hit.Location - Before;
			SetActorLocation(Hit.Location, false, nullptr, ETeleportType::TeleportPhysics);
			TryResolveSweepHit(Hit);
			return Displacement;
		}

		// No blocking hit along the step. Plain move; destination
		// overlaps still fire as a point-blank backup.
		SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);

#if ENABLE_DRAW_DEBUG
		DrawDebugLine(
			World,
			Before,
			GetActorLocation(),
			FColor::Yellow,
			false,
			0.35f,
			0,
			3.0f);
#endif
	}
	else
	{
		SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
	}

	return GetActorLocation() - Before;
}

bool ANightmareProjectileActor::TryApplyHitToEnemy(ANightmareEnemyActor* Enemy)
{
	if (bConsumed || !Enemy || Enemy->IsDespawned())
	{
		return false;
	}

	if (!Enemy->TryTakeProjectileHit(Damage))
	{
		return false;
	}
	if (ANightmareDevCharacter* Shooter = Cast<ANightmareDevCharacter>(GetOwner()))
	{
		Shooter->NotifyProjectileHitEnemy();
	}

	Consume();
	return true;
}

void ANightmareProjectileActor::Consume()
{
	if (bConsumed)
	{
		return;
	}
	bConsumed = true;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	if (HitBox)
	{
		HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (GetWorld())
	{
		Destroy();
	}
}

void ANightmareProjectileActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return; // Host simulates projectile; clients replicate movement.
	}
	if (bConsumed)
	{
		return;
	}

	Age += DeltaSeconds;
	if (Age >= MaxLifetime)
	{
		Consume();
		return;
	}

	TickFlight(DeltaSeconds);
}

void ANightmareProjectileActor::OnHitBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	(void)OverlappedComponent;
	(void)OtherComp;
	(void)OtherBodyIndex;
	(void)bFromSweep;
	(void)SweepResult;

	if (bConsumed || !OtherActor || OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		return;
	}

	if (ANightmareEnemyActor* Enemy = Cast<ANightmareEnemyActor>(OtherActor))
	{
		TryApplyHitToEnemy(Enemy);
	}
}
