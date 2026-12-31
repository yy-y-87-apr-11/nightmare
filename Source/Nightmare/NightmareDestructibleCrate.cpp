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
#include "NightmareItemRoller.h"
#include "NightmarePickupActor.h"
#include "NightmareWeaponTypes.h"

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
	DOREPLIFETIME(ANightmareDestructibleCrate, bAnchored);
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
		if (bAnchored)
		{
			// Anchored structure: static blocking body, never
			// simulates -- pushes and bullet impulses cannot move
			// it; damage still accumulates toward the break.
			MeshComp->SetSimulatePhysics(false);
			return;
		}
		MeshComp->SetSimulatePhysics(true);
		MeshComp->SetEnableGravity(true);
		MeshComp->SetMassOverrideInKg(NAME_None, MassKg, true);
		// Heavy tier (>=300kg, cart): high friction + damping so
		// pushing is laborious but possible (2026-12-30 PIE:
		// 180kg cart with 0.14 friction slid like a crate).
		const bool bHeavy = MassKg >= 300.0f;
		MeshComp->SetLinearDamping(bHeavy ? 0.35f : (MassKg >= 150.0f ? 0.04f : 0.02f));
		MeshComp->SetAngularDamping(bHeavy ? 1.5f : (MassKg >= 150.0f ? 0.3f : 0.15f));
		static UPhysicalMaterial* PropPhysMat = nullptr;
		if (!PropPhysMat) { PropPhysMat = NewObject<UPhysicalMaterial>(); PropPhysMat->Friction = 0.14f; PropPhysMat->StaticFriction = 0.18f; PropPhysMat->Restitution = 0.02f; PropPhysMat->AddToRoot(); }
		static UPhysicalMaterial* HeavyPhysMat = nullptr;
		if (!HeavyPhysMat) { HeavyPhysMat = NewObject<UPhysicalMaterial>(); HeavyPhysMat->Friction = 0.8f; HeavyPhysMat->StaticFriction = 1.0f; HeavyPhysMat->Restitution = 0.0f; HeavyPhysMat->AddToRoot(); }
		MeshComp->SetPhysMaterialOverride(bHeavy ? HeavyPhysMat : PropPhysMat);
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
	if (bAnchored)
	{
		MeshComp->SetSimulatePhysics(false);
		return;
	}
	MeshComp->SetSimulatePhysics(true);
	MeshComp->SetEnableGravity(true);
	MeshComp->SetMassOverrideInKg(NAME_None, MassKg, true);
	const bool bHeavy = MassKg >= 300.0f;
	MeshComp->SetLinearDamping(bHeavy ? 0.35f : (MassKg >= 150.0f ? 0.04f : 0.02f));
	MeshComp->SetAngularDamping(bHeavy ? 1.5f : (MassKg >= 150.0f ? 0.3f : 0.15f));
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

bool ANightmareDestructibleCrate::EnsureSimulatingPhysics()
{
	if (!MeshComp) { return false; }
	if (!MeshComp->IsSimulatingPhysics())
	{
		MeshComp->SetSimulatePhysics(true);
		MeshComp->SetEnableGravity(true);
	}
	MeshComp->WakeRigidBody();
	return MeshComp->IsSimulatingPhysics();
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
	if (!bAnchored && MeshComp && !Impulse.IsNearlyZero() && EnsureSimulatingPhysics())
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
	if (GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
	{
		MulticastBreakFX(FVector_NetQuantize(Impulse));
	}
	LastDebrisCount = SpawnDebris(Impulse);
	// Chest loot (2026-12-31): breaking a chest drops a weapon
	// pickup (shotgun/burst/auto); collecting swaps fire mode and
	// drops the current weapon. Authority only.
	if (HasAuthority() && Tags.Contains(TEXT("ChestProp")) && GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector LootLoc = GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
		if (ANightmarePickupActor* Pickup = GetWorld()->SpawnActor<ANightmarePickupActor>(
			ANightmarePickupActor::StaticClass(), LootLoc, FRotator::ZeroRotator, Params))
		{
			const ENightmareWeaponMode Mode =
				NightmareWeapon::ModeForChestRoll(FMath::Rand());
			Pickup->SetWeaponMode(Mode);
			UE_LOG(LogNightmareCrate, Display,
				TEXT("CHESTLOOT weapon=%d dropped at %s"),
				static_cast<int32>(Mode), *LootLoc.ToCompactString());
		}
	}
	UE_LOG(LogNightmareCrate, Display,
		TEXT("CRATEBREAK tag=%s at %s mass=%.0f debris=%d"),
		Tags.Num() ? *Tags[0].ToString() : TEXT("?"),
		*GetActorLocation().ToCompactString(), MassKg, LastDebrisCount);
	Destroy();
}

void ANightmareDestructibleCrate::MulticastBreakFX_Implementation(FVector_NetQuantize Impulse)
{
	if (!HasAuthority() && !bBroken)
	{
		bBroken = true;
		LastDebrisCount = SpawnDebris(FVector(Impulse));
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
}

float ANightmareDestructibleCrate::ComputeDebrisLengthScale(float LongestDimCm)
{
	return FMath::Clamp(LongestDimCm / 100.0f, 0.55f, 1.7f);
}

float ANightmareDestructibleCrate::ComputeDebrisMassKg(float PropMassKg)
{
	return FMath::Clamp(PropMassKg / 7.0f, 2.0f, 12.0f);
}

int32 ANightmareDestructibleCrate::SpawnDebris(const FVector& Impulse)
{
	int32 Spawned = 0;
	UWorld* World = GetWorld();
	if (World && MeshComp)
	{
		// Plank debris: scaled engine cubes wearing the prop
		// material, physics-tossed, gone after a few seconds.
		// Size/mass/spread scale with the prop so a medium prop
		// (coffin 217cm/80kg) breaks into visibly larger, heavier
		// planks than a crate, at the same ~7 piece count.
		UStaticMesh* Cube = LoadObject<UStaticMesh>(
			nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UMaterialInterface* Mat = MeshComp->GetMaterial(0);
		FVector BoundsOrigin = GetActorLocation();
		FVector BoundsExtent(30.0f, 30.0f, 30.0f);
		GetActorBounds(false, BoundsOrigin, BoundsExtent);
		const float LongestDim = FMath::Max3(
			BoundsExtent.X, BoundsExtent.Y, BoundsExtent.Z) * 2.0f;
		const float LengthScale = ComputeDebrisLengthScale(LongestDim);
		const float DebrisMass = ComputeDebrisMassKg(MassKg);
		FRandomStream Rng(static_cast<int32>(BoundsOrigin.X * 7.0f + BoundsOrigin.Y * 13.0f));
		// Structure-class props (outhouse 1200kg) break into twice
		// the planks; coffin bounds exceed 220cm too, so mass --
		// not dimension -- is the tier key.
		const int32 DebrisTarget = MassKg >= 300.0f ? 14 : 7;
		for (int32 i = 0; Cube && i < DebrisTarget; ++i)
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector At = BoundsOrigin + FVector(
				Rng.FRandRange(-0.6f, 0.6f) * BoundsExtent.X,
				Rng.FRandRange(-0.6f, 0.6f) * BoundsExtent.Y,
				Rng.FRandRange(-0.3f, 0.6f) * BoundsExtent.Z);
			AStaticMeshActor* Plank = World->SpawnActor<AStaticMeshActor>(
				At, FRotator(Rng.FRandRange(0.0f, 180.0f),
					Rng.FRandRange(0.0f, 180.0f), 0.0f), P);
			if (!Plank)
			{
				continue;
			}
			Plank->Tags.Add(TEXT("CrateDebris"));
			UStaticMeshComponent* C = Plank->GetStaticMeshComponent();
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Cube);
			if (Mat)
			{
				C->SetMaterial(0, Mat);
			}
			Plank->SetActorScale3D(FVector(
				LengthScale * Rng.FRandRange(0.6f, 1.0f), 0.18f, 0.05f));
			C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			C->SetCollisionObjectType(ECC_WorldDynamic);
			C->SetCollisionResponseToAllChannels(ECR_Block);
			C->SetSimulatePhysics(true);
			C->SetMassOverrideInKg(NAME_None, DebrisMass, true);
			const FVector Toss = Impulse.GetSafeNormal() * Rng.FRandRange(180.0f, 320.0f)
				+ FVector(Rng.FRandRange(-90.0f, 90.0f),
					Rng.FRandRange(-90.0f, 90.0f), Rng.FRandRange(160.0f, 300.0f));
			if (C->IsSimulatingPhysics()) { C->AddImpulse(Toss, NAME_None, true); }
			C->AddAngularImpulseInDegrees(FVector(
				Rng.FRandRange(-240.0f, 240.0f),
				Rng.FRandRange(-240.0f, 240.0f), 0.0f), NAME_None, true);
			Plank->SetLifeSpan(5.0f);
			++Spawned;
			UE_LOG(LogNightmareCrate, Display,
				TEXT("CRATEDEBRIS simulating=%d vel=%.1f lenScale=%.2f mass=%.1f"),
				C->IsSimulatingPhysics() ? 1 : 0,
				C->GetPhysicsLinearVelocity().Size(), LengthScale, DebrisMass);
		}
	}
	return Spawned;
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
	// Floor lowered 95->45 (2026-12-30): 450kg cart shoves
	// at ~50cm/s, laborious but movable; lighter props unchanged.
	return FMath::Clamp(24000.0f / (FMath::Max(0.5f, InMassKg) + 25.0f), 45.0f, 320.0f);
}

float ANightmareDestructibleCrate::ApplyPlayerShove(const FVector& Direction)
{
	if (bBroken || bAnchored || !MeshComp || !HasAuthority()) { return 0.0f; }
	FVector Dir = Direction; Dir.Z = 0.0f;
	if (!Dir.Normalize()) { return 0.0f; }
	const float DeltaV = ComputeShoveDeltaV(MassKg);
	if (!EnsureSimulatingPhysics()) { return 0.0f; }
	MeshComp->AddImpulse(Dir * MassKg * DeltaV, NAME_None, false);
	UE_LOG(LogNightmareCrate, Display,
		TEXT("PROPSHOVE tag=%s mass=%.0f deltaV=%.0f at %s simulating=%d"),
		Tags.Num() ? *Tags[0].ToString() : TEXT("?"), MassKg, DeltaV,
		*GetActorLocation().ToCompactString(),
		MeshComp->IsSimulatingPhysics() ? 1 : 0);
	return DeltaV;
}

void ANightmareDestructibleCrate::SetAnchored(bool bInAnchored)
{
	bAnchored = bInAnchored;
	if (bAnchored && MeshComp)
	{
		MeshComp->SetSimulatePhysics(false);
	}
}

void ANightmareDestructibleCrate::SetStartStaticUntilShove()
{
	if (MeshComp)
	{
		MeshComp->SetSimulatePhysics(false);
	}
}
