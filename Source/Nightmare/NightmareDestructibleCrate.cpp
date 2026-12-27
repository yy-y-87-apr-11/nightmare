// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareDestructibleCrate.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicsEngine/BoxElem.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Net/UnrealNetwork.h"

DEFINE_LOG_CATEGORY_STATIC(LogNightmareCrate, Log, All);

ANightmareDestructibleCrate::ANightmareDestructibleCrate()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);
	Tags.Add(TEXT("PilotCrate"));

	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrateMesh"));
	SetRootComponent(MeshComp);
	MeshComp->SetMobility(EComponentMobility::Movable);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComp->SetCollisionObjectType(ECC_WorldDynamic);
	MeshComp->SetCollisionResponseToAllChannels(ECR_Block);
	MeshComp->SetGenerateOverlapEvents(false);
	MeshComp->SetNotifyRigidBodyCollision(true);
	MeshComp->bUseAsOccluder = false;
}

bool ANightmareDestructibleCrate::IsClientLocalDuplicate() const
{
	// Art placement spawns crates on every machine. On a client the
	// locally spawned copy has local authority, while the host's
	// replicated copy is a simulated proxy: keep only the proxy.
	return GetWorld() && GetWorld()->GetNetMode() == NM_Client && HasAuthority();
}

void ANightmareDestructibleCrate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmareDestructibleCrate, InitMesh);
	DOREPLIFETIME(ANightmareDestructibleCrate, InitScale);
	DOREPLIFETIME(ANightmareDestructibleCrate, CrateTag);
	DOREPLIFETIME(ANightmareDestructibleCrate, ExtraMesh);
	DOREPLIFETIME(ANightmareDestructibleCrate, ExtraRelativeLoc);
	DOREPLIFETIME(ANightmareDestructibleCrate, MassKg);
	DOREPLIFETIME(ANightmareDestructibleCrate, Health);
	DOREPLIFETIME(ANightmareDestructibleCrate, MaxHealth);
}

void ANightmareDestructibleCrate::OnRep_CrateInit()
{
	ApplyCrateInit();
	ApplyExtraMesh();
}

void ANightmareDestructibleCrate::InitCrate(UStaticMesh* Mesh, float InScale, float InHealth,
	float InMassKg, const FName& InTag)
{
	if (IsClientLocalDuplicate())
	{
		return;
	}
	InitMesh = Mesh;
	InitScale = FMath::Max(0.1f, InScale);
	MaxHealth = FMath::Max(1.0f, InHealth);
	Health = MaxHealth;
	MassKg = FMath::Max(0.5f, InMassKg);
	CrateTag = InTag;
	ApplyCrateInit();
}

void ANightmareDestructibleCrate::ApplyCrateInit()
{
	UStaticMesh* Mesh = InitMesh;
	if (MeshComp && Mesh)
	{
		MeshComp->SetStaticMesh(Mesh);
		// Imported props ship without simple collision, and
		// complex-as-simple bodies cannot simulate physics at
		// all (verified 2026-12-26: IsSimulatingPhysics=0,
		// impulse moved nothing). Give the shared body setup a
		// bounds box as simple collision instead.
		if (UBodySetup* Body = Mesh->GetBodySetup())
		{
			if (Body->AggGeom.BoxElems.Num() == 0
				&& Body->AggGeom.ConvexElems.Num() == 0
				&& Body->AggGeom.SphereElems.Num() == 0
				&& Body->AggGeom.SphylElems.Num() == 0)
			{
				const FBoxSphereBounds B = Mesh->GetBounds();
				FKBoxElem Box;
				Box.Center = B.Origin;
				Box.X = FMath::Max(4.0f, B.BoxExtent.X * 2.0f);
				Box.Y = FMath::Max(4.0f, B.BoxExtent.Y * 2.0f);
				Box.Z = FMath::Max(4.0f, B.BoxExtent.Z * 2.0f);
				Body->AggGeom.BoxElems.Add(Box);
			}
			Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
		}
	}
	SetActorScale3D(FVector(FMath::Max(0.1f, InitScale)));
	Tags.Remove(TEXT("PilotCrate"));
	Tags.AddUnique(CrateTag);
	// InitCrate runs after SpawnActor, i.e. after BeginPlay: the
	// physics body must be (re)created now that the mesh exists,
	// or the prop never simulates (verified 2026-12-26: impulse
	// moved nothing). Safe to call again from BeginPlay order too.
	if (MeshComp && GetWorld())
	{
		MeshComp->SetSimulatePhysics(false);
		MeshComp->RecreatePhysicsState();
		if (GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
		{
			// Client proxy: kinematic blocking body, host physics +
			// replicated movement own the transform (local simulation
			// fought the replication and duplicated every prop).
			MeshComp->SetSimulatePhysics(false);
			return;
		}
		MeshComp->SetSimulatePhysics(true);
		MeshComp->SetEnableGravity(true);
		MeshComp->SetMassOverrideInKg(NAME_None, MassKg, true);
		MeshComp->SetLinearDamping(MassKg >= 150.0f ? 0.04f : 0.02f);
		MeshComp->SetAngularDamping(MassKg >= 150.0f ? 0.3f : 0.15f);
		static UPhysicalMaterial* PropPhysMat = nullptr;
		if (!PropPhysMat) { PropPhysMat = NewObject<UPhysicalMaterial>(); PropPhysMat->Friction = 0.14f; PropPhysMat->StaticFriction = 0.18f; PropPhysMat->Restitution = 0.02f; PropPhysMat->AddToRoot(); }
		MeshComp->SetPhysMaterialOverride(PropPhysMat);
		MeshComp->BodyInstance.bStartAwake = true;
		MeshComp->WakeRigidBody();
	}
}

void ANightmareDestructibleCrate::BeginPlay()
{
	Super::BeginPlay();
	if (IsClientLocalDuplicate())
	{
		Destroy();
		return;
	}
	if (!MeshComp)
	{
		return;
	}
	MeshComp->OnComponentHit.AddDynamic(this, &ANightmareDestructibleCrate::OnCrateHit);
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
	{
		MeshComp->SetSimulatePhysics(false);
		if (InitMesh)
		{
			ApplyCrateInit();
			ApplyExtraMesh();
		}
		return;
	}
	MeshComp->SetSimulatePhysics(true);
	MeshComp->SetEnableGravity(true);
	MeshComp->SetMassOverrideInKg(NAME_None, MassKg, true);
	MeshComp->SetLinearDamping(MassKg >= 150.0f ? 0.04f : 0.02f);
	MeshComp->SetAngularDamping(MassKg >= 150.0f ? 0.3f : 0.15f);
	MeshComp->WakeRigidBody();
	UE_LOG(LogNightmareCrate, Display,
		TEXT("CRATELOC pilot crate at %s health=%.0f simulating=%d"),
		*GetActorLocation().ToCompactString(), Health,
		MeshComp->IsSimulatingPhysics() ? 1 : 0);
}

float ANightmareDestructibleCrate::ComputeImpactDamage(float ImpactSpeed)
{
	// Gentle pushes and settling never damage; a hard slam does.
	constexpr float Threshold = 650.0f;
	if (ImpactSpeed <= Threshold)
	{
		return 0.0f;
	}
	return (ImpactSpeed - Threshold) * 0.08f;
}

bool ANightmareDestructibleCrate::ApplyCrateDamage(float DamageAmount, const FVector& Impulse)
{
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
	{
		return false;
	}
	if (bBroken || DamageAmount <= 0.0f)
	{
		return false;
	}
	Health = FMath::Max(0.0f, Health - DamageAmount);
	if (MeshComp && !Impulse.IsNearlyZero())
	{
		MeshComp->AddImpulse(Impulse, NAME_None, true);
	}
	UE_LOG(LogNightmareCrate, Display,
		TEXT("CRATEHIT at %s damage=%.0f health=%.0f/%.0f"),
		*GetActorLocation().ToCompactString(), DamageAmount, Health, MaxHealth);
	if (Health <= 0.0f)
	{
		BreakCrate(Impulse);
		return true;
	}
	return false;
}

float ANightmareDestructibleCrate::TakeDamage(float DamageAmount,
	const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	ApplyCrateDamage(DamageAmount, FVector::ZeroVector);
	return DamageAmount;
}

void ANightmareDestructibleCrate::OnCrateHit(UPrimitiveComponent* HitComp,
	AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (bBroken || !MeshComp || !HasAuthority())
	{
		return;
	}
	const float Speed = static_cast<float>(MeshComp->GetPhysicsLinearVelocity().Size());
	const float Damage = ComputeImpactDamage(Speed);
	if (Damage > 0.0f)
	{
		UE_LOG(LogNightmareCrate, Display,
			TEXT("CRATEIMPACT speed=%.0f damage=%.0f other=%s"),
			Speed, Damage, OtherActor ? *OtherActor->GetName() : TEXT("none"));
		ApplyCrateDamage(Damage, FVector::ZeroVector);
	}
}

void ANightmareDestructibleCrate::BreakCrate(const FVector& Impulse)
{
	if (bBroken)
	{
		return;
	}
	bBroken = true;
	UE_LOG(LogNightmareCrate, Display,
		TEXT("CRATEBREAK at %s"), *GetActorLocation().ToCompactString());
	if (GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
	{
		MulticastBreakFX(FVector_NetQuantize(Impulse));
	}
	SpawnDebris(Impulse);
	Destroy();
}

void ANightmareDestructibleCrate::MulticastBreakFX_Implementation(FVector_NetQuantize Impulse)
{
	if (!HasAuthority() && !bBroken)
	{
		bBroken = true;
		SpawnDebris(FVector(Impulse));
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
}

void ANightmareDestructibleCrate::SpawnDebris(const FVector& Impulse)
{

	UWorld* World = GetWorld();
	if (World && MeshComp)
	{
		// Plank debris: scaled engine cubes wearing the crate
		// material, physics-tossed, gone after a few seconds.
		UStaticMesh* Cube = LoadObject<UStaticMesh>(
			nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UMaterialInterface* Mat = MeshComp->GetMaterial(0);
		const FVector Origin = GetActorLocation();
		FRandomStream Rng(static_cast<int32>(Origin.X * 7.0f + Origin.Y * 13.0f));
		for (int32 i = 0; Cube && i < 7; ++i)
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector At = Origin + FVector(
				Rng.FRandRange(-30.0f, 30.0f),
				Rng.FRandRange(-30.0f, 30.0f),
				Rng.FRandRange(-10.0f, 35.0f));
			AStaticMeshActor* Plank = World->SpawnActor<AStaticMeshActor>(
				At, FRotator(Rng.FRandRange(0.0f, 180.0f),
					Rng.FRandRange(0.0f, 180.0f), 0.0f), P);
			if (!Plank)
			{
				continue;
			}
			UStaticMeshComponent* C = Plank->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Cube);
			if (Mat)
			{
				C->SetMaterial(0, Mat);
			}
			Plank->SetActorScale3D(FVector(
				Rng.FRandRange(0.55f, 0.95f), 0.16f, 0.05f));
			C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			C->SetCollisionObjectType(ECC_WorldDynamic);
			C->SetCollisionResponseToAllChannels(ECR_Block);
			C->SetSimulatePhysics(true);
			C->SetMassOverrideInKg(NAME_None, 2.0f, true);
			const FVector Toss = Impulse.GetSafeNormal() * Rng.FRandRange(180.0f, 320.0f)
				+ FVector(Rng.FRandRange(-90.0f, 90.0f),
					Rng.FRandRange(-90.0f, 90.0f), Rng.FRandRange(160.0f, 300.0f));
			C->AddImpulse(Toss, NAME_None, true);
			C->AddAngularImpulseInDegrees(FVector(
				Rng.FRandRange(-240.0f, 240.0f),
				Rng.FRandRange(-240.0f, 240.0f), 0.0f), NAME_None, true);
			Plank->SetLifeSpan(5.0f);
		}
	}
}

void ANightmareDestructibleCrate::AttachExtraMesh(UStaticMesh* Mesh,
	const FVector& RelativeLoc)
{
	if (!Mesh || !MeshComp || IsClientLocalDuplicate())
	{
		return;
	}
	ExtraMesh = Mesh;
	ExtraRelativeLoc = RelativeLoc;
	ApplyExtraMesh();
}

void ANightmareDestructibleCrate::ApplyExtraMesh()
{
	if (!ExtraMesh || !MeshComp || bExtraApplied)
	{
		return;
	}
	bExtraApplied = true;
	UStaticMeshComponent* Extra = NewObject<UStaticMeshComponent>(this);
	Extra->SetMobility(EComponentMobility::Movable);
	Extra->SetStaticMesh(ExtraMesh);
	Extra->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Extra->bUseAsOccluder = false;
	Extra->SetupAttachment(MeshComp);
	Extra->SetRelativeLocation(ExtraRelativeLoc);
	AddInstanceComponent(Extra);
	Extra->RegisterComponent();
}

float ANightmareDestructibleCrate::ComputeShoveDeltaV(float InMassKg)
{
	return FMath::Clamp(24000.0f / (FMath::Max(0.5f, InMassKg) + 25.0f), 95.0f, 320.0f);
}

float ANightmareDestructibleCrate::ApplyPlayerShove(const FVector& Direction)
{
	if (bBroken || !MeshComp || !HasAuthority()) { return 0.0f; }
	FVector Dir = Direction; Dir.Z = 0.0f;
	if (!Dir.Normalize()) { return 0.0f; }
	const float DeltaV = ComputeShoveDeltaV(MassKg);
	if (!MeshComp->IsSimulatingPhysics())
	{
		MeshComp->SetSimulatePhysics(true);
		MeshComp->SetEnableGravity(true);
	}
	MeshComp->WakeRigidBody();
	MeshComp->AddImpulse(Dir * MassKg * DeltaV, NAME_None, false);
	UE_LOG(LogNightmareCrate, Display,
		TEXT("PROPSHOVE tag=%s mass=%.0f deltaV=%.0f at %s simulating=%d"),
		Tags.Num() ? *Tags[0].ToString() : TEXT("?"), MassKg, DeltaV,
		*GetActorLocation().ToCompactString(),
		MeshComp->IsSimulatingPhysics() ? 1 : 0);
	return DeltaV;
}

void ANightmareDestructibleCrate::SetStartStaticUntilShove()
{
	if (MeshComp)
	{
		MeshComp->SetSimulatePhysics(false);
	}
}
