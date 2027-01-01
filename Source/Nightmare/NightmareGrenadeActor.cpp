// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareGrenadeActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NightmareCompanionActor.h"
#include "NightmareDevCharacter.h"
#include "NightmareEnemyActor.h"
#include "NightmareSfxSubsystem.h"
#include "NightmareStaminaComponent.h"
#include "UObject/ConstructorHelpers.h"

ANightmareGrenadeActor::ANightmareGrenadeActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->InitSphereRadius(9.0f);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_WorldDynamic);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(
		TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetRelativeScale3D(FVector(0.18f, 0.18f, 0.22f));
	if (SphereMesh.Succeeded()) { Mesh->SetStaticMesh(SphereMesh.Object); }

	// Fuse blink: small emissive cap, pulses faster as the fuse runs
	// down so the timed detonation is readable in flight.
	BlinkMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blink"));
	BlinkMesh->SetupAttachment(Body);
	BlinkMesh->SetMobility(EComponentMobility::Movable);
	BlinkMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BlinkMesh->SetCastShadow(false);
	BlinkMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 11.0f));
	BlinkMesh->SetRelativeScale3D(FVector(0.07f));
	if (SphereMesh.Succeeded()) { BlinkMesh->SetStaticMesh(SphereMesh.Object); }
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Art/Materials/M_BulletGlow.M_BulletGlow")))
	{
		BlinkMesh->SetMaterial(0, Glow);
	}

	FlashMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flash"));
	FlashMesh->SetupAttachment(Body);
	FlashMesh->SetMobility(EComponentMobility::Movable);
	FlashMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlashMesh->SetCastShadow(false);
	FlashMesh->SetVisibility(false);
	if (SphereMesh.Succeeded()) { FlashMesh->SetStaticMesh(SphereMesh.Object); }
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Art/Materials/M_BulletGlow.M_BulletGlow")))
	{
		FlashMesh->SetMaterial(0, Glow);
	}

	FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
	FlashLight->SetupAttachment(Body);
	FlashLight->SetMobility(EComponentMobility::Movable);
	FlashLight->SetIntensity(0.0f);
	FlashLight->SetAttenuationRadius(BlastRadius * 2.2f);
	FlashLight->SetLightColor(FLinearColor(1.0f, 0.62f, 0.25f));
	FlashLight->SetCastShadows(false);
}

float ANightmareGrenadeActor::ComputeBlastDamage(float Distance, float Centre, float Edge)
{
	if (Distance >= BlastRadius) { return 0.0f; }
	const float Alpha = FMath::Clamp(Distance / BlastRadius, 0.0f, 1.0f);
	return FMath::Lerp(Centre, Edge, Alpha);
}

void ANightmareGrenadeActor::Launch(const FVector& Direction)
{
	Velocity = Direction.GetSafeNormal() * LaunchSpeed;
	FuseRemaining = FuseSeconds;
	bLaunched = true;
	UE_LOG(LogTemp, Display, TEXT("GRENADE launch dir=%s fuse=%.1f"),
		*Direction.GetSafeNormal().ToCompactString(), FuseSeconds);
}

void ANightmareGrenadeActor::LaunchWithVelocity(const FVector& InVelocity)
{
	Velocity = InVelocity;
	FuseRemaining = FuseSeconds;
	bLaunched = true;
}

void ANightmareGrenadeActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlashTimeRemaining > 0.0f)
	{
		FlashTimeRemaining -= DeltaSeconds;
		const float Alpha = FMath::Clamp(1.0f - FlashTimeRemaining / 0.35f, 0.0f, 1.0f);
		const float Scale = FMath::Lerp(0.6f, BlastRadius * 2.0f / 100.0f, Alpha);
		FlashMesh->SetRelativeScale3D(FVector(Scale));
		FlashLight->SetIntensity(FMath::Lerp(9000.0f, 0.0f, Alpha));
		if (FlashTimeRemaining <= 0.0f)
		{
			Destroy();
		}
		return;
	}
	if (!bLaunched || bExploded)
	{
		return;
	}
	// Fuse blink accelerates toward detonation.
	const float BlinkHz = FMath::Lerp(9.0f, 2.5f, FuseRemaining / FuseSeconds);
	BlinkMesh->SetVisibility(FMath::Fmod(GetWorld()->GetTimeSeconds() * BlinkHz, 1.0f) < 0.55f);

	if (!HasAuthority())
	{
		return; // movement replicates from the host
	}
	FuseRemaining -= DeltaSeconds;
	Velocity.Z -= 980.0f * DeltaSeconds;
	FHitResult Hit;
	AddActorWorldOffset(Velocity * DeltaSeconds, true, &Hit);
	if (Hit.bBlockingHit)
	{
		// Damped bounce: horizontal momentum mostly survives (a
		// real grenade skips forward), vertical reflects softer.
		const float NormalSpeed = FVector::DotProduct(Velocity, Hit.Normal);
		const FVector Tangent = Velocity - Hit.Normal * NormalSpeed;
		Velocity = Tangent * 0.72f - Hit.Normal * NormalSpeed * 0.45f;
		if (Velocity.SizeSquared() < 60.0f * 60.0f)
		{
			Velocity = FVector::ZeroVector;
		}
		AddActorWorldOffset(Hit.Normal * 2.0f, false);
	}
	if (FuseRemaining <= 0.0f)
	{
		Explode();
	}
}

void ANightmareGrenadeActor::Explode()
{
	if (bExploded || !HasAuthority() || !GetWorld())
	{
		return;
	}
	bExploded = true;
	const FVector Centre = GetActorLocation();
	int32 EnemiesHit = 0;
	int32 FriendliesHit = 0;
	for (TActorIterator<ANightmareEnemyActor> It(GetWorld()); It; ++It)
	{
		ANightmareEnemyActor* Enemy = *It;
		if (!Enemy || Enemy->IsDespawned()) { continue; }
		const float Damage = ComputeBlastDamage(
			FVector::Dist(Centre, Enemy->GetActorLocation()),
			EnemyDamageCentre, EnemyDamageEdge);
		if (Damage > 0.0f && Enemy->TryTakeProjectileHit(Damage))
		{
			++EnemiesHit;
		}
	}
	auto HurtFriendly = [&](AActor* Actor, UNightmareStaminaComponent* Stamina)
	{
		if (!Actor || !Stamina) { return; }
		const float Damage = ComputeBlastDamage(
			FVector::Dist(Centre, Actor->GetActorLocation()),
			FriendlyDamageCentre, FriendlyDamageEdge);
		if (Damage <= 0.0f) { return; }
		Stamina->ApplyDelta(-Damage);
		++FriendliesHit;
		if (ANightmareDevCharacter* Player = Cast<ANightmareDevCharacter>(Actor))
		{
			Player->ApplyKnockbackFrom(Centre, 520.0f, 260.0f);
			if (!Player->IsLocallyControlled()
				&& GetWorld()->GetNetMode() != NM_Standalone)
			{
				Player->ClientNotifyHurt();
			}
		}
	};
	for (TActorIterator<ANightmareDevCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDeathFallActive())
		{
			HurtFriendly(*It, It->GetNightmareStamina());
		}
	}
	for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
	{
		HurtFriendly(*It, It->GetStamina());
	}
	UE_LOG(LogTemp, Display,
		TEXT("GRENADE explode at=%s enemies=%d friendlies=%d"),
		*Centre.ToCompactString(), EnemiesHit, FriendliesHit);
	if (GetWorld()->GetNetMode() != NM_Standalone)
	{
		MulticastExplosionFX(FVector_NetQuantize(Centre));
	}
	ApplyExplosionFX(Centre);
}

void ANightmareGrenadeActor::MulticastExplosionFX_Implementation(FVector_NetQuantize Location)
{
	if (!HasAuthority())
	{
		ApplyExplosionFX(FVector(Location));
	}
}

void ANightmareGrenadeActor::ApplyExplosionFX(const FVector& Location)
{
	UNightmareSfxSubsystem::PlaySfxAtLocation(this, ENightmareSfx::GrenadeExplosion, Location);
	SetActorLocation(Location);
	Mesh->SetVisibility(false);
	BlinkMesh->SetVisibility(false);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlashMesh->SetVisibility(true);
	FlashMesh->SetRelativeScale3D(FVector(0.6f));
	FlashLight->SetIntensity(9000.0f);
	FlashTimeRemaining = 0.35f;
}
