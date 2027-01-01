// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareEnemyActor.h"

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NightmareDevCharacter.h"
#include "NightmareCompanionActor.h"
#include "NightmareEnemyHealthComponent.h"
#include "NightmareGameState.h"
#include "NightmareEnemyRoller.h"
#include "EngineUtils.h"
#include "NightmareItemPresentation.h"
#include "NightmarePickupActor.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareSceneLayout.h"
#include "NightmareItemEffectApply.h"
#include "NightmareSfxSubsystem.h"
#include "NightmareSkeletalAnim.h"
#include "NightmareStaminaComponent.h"
#include "UObject/ConstructorHelpers.h"

ANightmareEnemyActor::ANightmareEnemyActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	bDespawned = false;
	bGameplayFrozen = false;
	MoveMode = ENightmareEnemyMoveMode::Chase;
	LocomotionType = ENightmareEnemyLocomotionType::Hover;
	ChaseTargetLocation = FVector::ZeroVector;
	WanderDirection = FVector(1.0f, 0.0f, 0.0f);
	TimeUntilRetarget = 2.0f;
	bHasChaseTarget = false;
	WanderSpeedScale = 0.55f;
	HoverHeight = 160.0f;
	GroundClearance = 4.0f;
	KnockbackHorizontalSpeed = 600.0f;
	KnockbackUpSpeed = 400.0f;
	bUseInjectedGroundZ = false;
	InjectedGroundZ = 0.0f;

	BodyCollision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyCollision"));
	SetRootComponent(BodyCollision);
	BodyCollision->SetMobility(EComponentMobility::Movable);
	BodyCollision->InitCapsuleSize(40.0f, 72.0f);
	BodyCollision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BodyCollision->SetCollisionObjectType(ECC_WorldDynamic);
	BodyCollision->SetCollisionResponseToAllChannels(ECR_Block);
	BodyCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	BodyCollision->SetGenerateOverlapEvents(true);
	BodyCollision->SetCanEverAffectNavigation(false);

	GrayboxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxMesh"));
	GrayboxMesh->SetupAttachment(BodyCollision);
	GrayboxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxMesh->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.6f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		GrayboxMesh->SetStaticMesh(CubeMesh.Object);
	}

	CharacterMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterMesh"));
	CharacterMesh->SetupAttachment(BodyCollision);
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetRelativeLocation(FVector(0, 0, -72));
	CharacterMesh->SetRelativeRotation(FRotator(0, -90, 0));
	CharacterMesh->SetRelativeScale3D(FVector(1.05f));
	CharacterMesh->SetVisibility(false);

	TouchSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TouchSphere"));
	TouchSphere->SetupAttachment(BodyCollision);
	TouchSphere->InitSphereRadius(60.0f);
	TouchSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TouchSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	TouchSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TouchSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	TouchSphere->SetGenerateOverlapEvents(true);

	// Prone-body hit capsule (Hover only, toggled in
	// RefreshVisualFromLocomotion): axis along actor forward,
	// centred slightly back like the mesh (head leads near the
	// capsule centre, legs trail). Radius 38 / half-height 78
	// covers the ~170cm swimming silhouette without fattening
	// the side profile past the visual torso.
	HoverHitCapsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("HoverHitCapsule"));
	HoverHitCapsule->SetupAttachment(BodyCollision);
	HoverHitCapsule->SetMobility(EComponentMobility::Movable);
	HoverHitCapsule->InitCapsuleSize(38.0f, 78.0f);
	HoverHitCapsule->SetRelativeLocation(FVector(-10.0f, 0.0f, -6.0f));
	HoverHitCapsule->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	HoverHitCapsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HoverHitCapsule->SetCollisionObjectType(ECC_WorldDynamic);
	HoverHitCapsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	HoverHitCapsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HoverHitCapsule->SetGenerateOverlapEvents(false);
	HoverHitCapsule->SetCanEverAffectNavigation(false);

	// Special tentacle: stretched cylinder from body to dragged
	// victim, body keeps ~320cm distance (no hug, no clipping).
	TentacleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TentacleMesh"));
	TentacleMesh->SetupAttachment(BodyCollision);
	TentacleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TentacleMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylMesh.Succeeded()) { TentacleMesh->SetStaticMesh(CylMesh.Object); }
	// Leap landing preview ring (flattened cylinder, no collision):
	// shown while charging/windup so distance is readable.
	LandingMarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LandingMarkerMesh"));
	LandingMarkerMesh->SetupAttachment(BodyCollision);
	LandingMarkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LandingMarkerMesh->SetVisibility(false);
	LandingMarkerMesh->SetAbsolute(false, true, true);
	if (CylMesh.Succeeded()) { LandingMarkerMesh->SetStaticMesh(CylMesh.Object); }

	EnemyHealth = CreateDefaultSubobject<UNightmareEnemyHealthComponent>(TEXT("EnemyHealth"));

	// Hover bioluminescence (see header). Intensity follows the pickup
	// EffectGlow precedent (2500 / 320cm) in this scene's physical units;
	// slightly softer and wider so it halos in fog without reading as a
	// lamp. Hidden until RefreshVisualFromLocomotion confirms Hover.
	HoverGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("HoverGlow"));
	HoverGlow->SetupAttachment(BodyCollision);
	HoverGlow->SetRelativeLocation(FVector(10.0f, 0.0f, 0.0f));
	HoverGlow->SetLightColor(FLinearColor(0.30f, 1.0f, 0.78f));
	HoverGlow->SetIntensity(1800.0f);
	HoverGlow->SetAttenuationRadius(420.0f);
	HoverGlow->SetCastShadows(false);
	// Perf 2026-12-26: alive cap grows 4 -> 18 across the round;
	// full volumetric injection per hover enemy is fog-phase cost.
	// Keep a faint halo (readability) at 0.35, cull past 45m.
	HoverGlow->VolumetricScatteringIntensity = 0.35f;
	HoverGlow->MaxDrawDistance = 4500.0f;
	HoverGlow->SetVisibility(false);
}

void ANightmareEnemyActor::BeginPlay()
{
	Super::BeginPlay();
	if (TouchSphere)
	{
		TouchSphere->OnComponentBeginOverlap.AddDynamic(this, &ANightmareEnemyActor::OnTouchBeginOverlap);
	}
	if (EnemyHealth && !(GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority()))
	{
		// Client proxies keep replicated health; resetting here would
		// refill the bar to the constructor default on join.
		EnemyHealth->ResetHealth();
	}
	ApplyLocomotionHeight();
	RefreshChaseTargetFromPlayer();
	RefreshVisualFromStats();
	RefreshVisualFromLocomotion();
	ApplyDebuffStackVisual();
}

void ANightmareEnemyActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmareEnemyActor, LocomotionType);
	DOREPLIFETIME(ANightmareEnemyActor, Stats);
	DOREPLIFETIME(ANightmareEnemyActor, bGameplayFrozen);
	DOREPLIFETIME(ANightmareEnemyActor, DebuffStacks);
	DOREPLIFETIME(ANightmareEnemyActor, Archetype);
	DOREPLIFETIME(ANightmareEnemyActor, DragVictim);
}

void ANightmareEnemyActor::OnRep_Stats() { RefreshVisualFromStats(); }
void ANightmareEnemyActor::OnRep_GameplayFrozen() { ApplyFrozenVisual(true); }

void ANightmareEnemyActor::MulticastHitReaction_Implementation()
{
	if (!HasAuthority())
	{
		HitReactionTime = 0.35f;
		UNightmareSfxSubsystem::PlaySfxAtLocation(this, ENightmareSfx::EnemyHit, GetActorLocation());
	}
}

void ANightmareEnemyActor::OnRep_LocomotionType()
{
	RefreshVisualFromLocomotion();
	ApplyDebuffStackVisual();
}
void ANightmareEnemyActor::OnRep_Archetype()
{
	bSkeletalVisual = false; // force visual reload for new archetype
	RefreshBodyCollisionForArchetype();
	RefreshVisualFromLocomotion();
}
void ANightmareEnemyActor::RefreshBodyCollisionForArchetype()
{
	if (!BodyCollision) { return; }
	// Special = anchored solid body, like the outhouse
	// (ANightmareDestructibleCrate bAnchored): WorldDynamic,
	// blocks every channel including Pawn, never simulates
	// physics, so neither side can push it and its own swept
	// movement stops at the survivor capsule instead of
	// penetrating and depenetrating onto their head. No
	// min-distance position refresh: contact is just contact
	// (PIE 2027-01-01: the 320cm floor pushed the special out
	// through the fence when the player walked at it).
	// Basic/hover keep ignoring Pawn so their suicide touch
	// can reach the capsule.
	BodyCollision->SetSimulatePhysics(false);
	BodyCollision->SetCollisionResponseToChannel(ECC_Pawn,
		IsSpecial() ? ECR_Block : ECR_Ignore);
}
void ANightmareEnemyActor::SetArchetype(ENightmareEnemyArchetype InType)
{
	Archetype = InType;
	if (IsSpecial())
	{
		SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
		ApplyRolledHealth(SpecialMaxHealth);
		Stats.MoveSpeed = FMath::Max(Stats.MoveSpeed, SpecialMinMoveSpeed);
	}
	bSkeletalVisual = false;
	RefreshBodyCollisionForArchetype();
	RefreshVisualFromLocomotion();
}
ANightmareEnemyActor::ESpecialAction ANightmareEnemyActor::ChooseSpecialAction(
	float DistanceCm, bool bLeapReady, bool bGrabReady)
{
	if (bGrabReady && DistanceCm <= 550.0f) { return ESpecialAction::Grab; }
	if (bLeapReady && DistanceCm > 900.0f && DistanceCm <= 1800.0f) { return ESpecialAction::Leap; }
	return ESpecialAction::Chase;
}
float ANightmareEnemyActor::SpecialDragRemaining(float Elapsed, float StruggleInputs)
{
	// 4s drag; every 3 directional presses cut 1s (observer rule).
	return 4.0f - Elapsed - FMath::FloorToFloat(StruggleInputs / 3.0f);
}
FVector ANightmareEnemyActor::ComputeSpecialDragVictimTarget(
	const FVector& EnemyLocation, const FVector& VictimLocation,
	const FVector& FallbackDragDirection)
{
	FVector Radial = VictimLocation - EnemyLocation;
	Radial.Z = 0.0f;
	if (Radial.SizeSquared() < 1.0f)
	{
		// Stacked directly overhead: the horizontal direction is
		// undefined, so put the victim back on the side it was
		// grabbed from (DragDirection points enemy-away-from-victim).
		Radial = -FallbackDragDirection;
		Radial.Z = 0.0f;
	}
	if (Radial.SizeSquared() < 1.0f) { Radial = FVector::ForwardVector; }
	const FVector Dir = Radial.GetSafeNormal();
	return FVector(EnemyLocation.X + Dir.X * SpecialDragDistanceCm,
		EnemyLocation.Y + Dir.Y * SpecialDragDistanceCm,
		VictimLocation.Z);
}
void ANightmareEnemyActor::SetDragCollisionIgnore(AActor* Victim, bool bIgnore)
{
	if (!Victim) { return; }
	// Mutual movement ignore for the drag pair only: the victim's
	// capsule blocks WorldDynamic, so walking into the special used
	// to step up / depenetrate onto its head. World collision for
	// both actors is untouched.
	if (BodyCollision) { BodyCollision->IgnoreActorWhenMoving(Victim, bIgnore); }
	if (TouchSphere) { TouchSphere->IgnoreActorWhenMoving(Victim, bIgnore); }
	UPrimitiveComponent* VictimRoot = nullptr;
	if (ACharacter* Character = Cast<ACharacter>(Victim))
	{
		VictimRoot = Character->GetCapsuleComponent();
	}
	if (!VictimRoot)
	{
		VictimRoot = Cast<UPrimitiveComponent>(Victim->GetRootComponent());
	}
	if (VictimRoot) { VictimRoot->IgnoreActorWhenMoving(this, bIgnore); }
}
void ANightmareEnemyActor::RefreshDragCollisionIgnore()
{
	AActor* Desired = DragVictim.Get();
	if (DragCollisionVictim.Get() == Desired) { return; }
	if (AActor* Previous = DragCollisionVictim.Get())
	{
		SetDragCollisionIgnore(Previous, false);
	}
	DragCollisionVictim = Desired;
	if (Desired) { SetDragCollisionIgnore(Desired, true); }
}
void ANightmareEnemyActor::OnRep_DragVictim()
{
	// Clients never run TickSpecial, but their locally predicted
	// victim movement needs the same pair ignore as the host.
	RefreshDragCollisionIgnore();
}
void ANightmareEnemyActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Previous = DragCollisionVictim.Get())
	{
		SetDragCollisionIgnore(Previous, false);
	}
	DragCollisionVictim.Reset();
	Super::EndPlay(EndPlayReason);
}
void ANightmareEnemyActor::EnforceSpecialDragSeparation()
{
	if (!DragVictim) { return; }
	// Tentacle constraint is swept movement only, never a
	// teleport/refresh: if a fence or prop blocks the correction
	// the victim stays put and the tentacle stretches until the
	// drag timer ends. The pair ignores each other for movement
	// while dragging, so closing in cannot stack either body.
	const FVector Target = ComputeSpecialDragVictimTarget(
		GetActorLocation(), DragVictim->GetActorLocation(), DragDirection);
	FVector Correction = Target - DragVictim->GetActorLocation();
	Correction.Z = 0.0f;
	if (!Correction.IsNearlyZero(0.5f))
	{
		FHitResult Hit;
		DragVictim->AddActorWorldOffset(Correction, true, &Hit);
		if (Hit.bBlockingHit && !Hit.bStartPenetrating)
		{
			// Slide around the blocking prop/fence instead of
			// stopping dead short of tentacle length.
			const FVector Slide = FVector::VectorPlaneProject(
				Correction * (1.0f - Hit.Time), Hit.ImpactNormal);
			if (!Slide.IsNearlyZero())
			{
				DragVictim->AddActorWorldOffset(Slide, true);
			}
		}
	}
}
AActor* ANightmareEnemyActor::FindNearestSurvivor(float& OutDistance) const
{
	OutDistance = TNumericLimits<float>::Max();
	AActor* Best = nullptr;
	if (!GetWorld()) { return nullptr; }
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (!Pawn || !Pawn->IsA<ANightmareDevCharacter>()
			|| Cast<ANightmareDevCharacter>(Pawn)->IsDeathFallActive()) { continue; }
		const float D = FVector::Dist2D(GetActorLocation(), Pawn->GetActorLocation());
		if (D < OutDistance) { OutDistance = D; Best = Pawn; }
	}
	return Best;
}
void ANightmareEnemyActor::ReleaseDrag(bool bInterrupted)
{
	if (SpecialState != ESpecialState::Dragging) { return; }
	UE_LOG(LogTemp, Display, TEXT("SPECIAL drag release interrupted=%d struggle=%.0f elapsed=%.2f"),
		bInterrupted ? 1 : 0, DragStruggleInputs, DragElapsed);
	SpecialState = bInterrupted ? ESpecialState::Staggered : ESpecialState::None;
	SpecialStateTime = 0.0f;
	DragVictim = nullptr;
	RefreshDragCollisionIgnore();
	GrabCooldown = 6.0f;
	if (TentacleMesh) { TentacleMesh->SetVisibility(false); }
}
void ANightmareEnemyActor::RegisterStruggle(AActor* Victim)
{
	if (SpecialState == ESpecialState::Dragging && DragVictim == Victim)
	{
		DragStruggleInputs += 1.0f;
	}
}
void ANightmareEnemyActor::ForceSpecialGrabForTest(AActor* Victim)
{
	if (!Victim) { return; }
	FVector Away = GetActorLocation() - Victim->GetActorLocation(); Away.Z = 0.0f;
	if (!Away.GetSafeNormal().IsNearlyZero())
	{
		DragDirection = Away.GetSafeNormal();
	}
	if (DragDirection.IsNearlyZero()) { DragDirection = FVector::ForwardVector; }
	// No pre-grab push-out: the anchored body collision already
	// keeps the capsules apart, so the grab starts at whatever
	// contact distance the tentacle reached.
	DragVictim = Victim;
	RefreshDragCollisionIgnore();
	DragElapsed = 0.0f; DragStruggleInputs = 0.0f;
	SpecialState = ESpecialState::Dragging; SpecialStateTime = 0.0f;
	UE_LOG(LogTemp, Display, TEXT("SPECIAL grab start dist=%.0f"),
		FVector::Dist2D(GetActorLocation(), Victim->GetActorLocation()));
}
void ANightmareEnemyActor::ForceSpecialLeapForTest(const FVector& TargetLocation)
{
	LeapStart = GetActorLocation(); LeapTarget = SanitizeLeapLanding(TargetLocation);
	LeapWindupDuration = 0.6f; LeapDuration = 0.7f; bPossessedLeapCharge = false;
	SpecialState = ESpecialState::LeapWindup; SpecialStateTime = 0.0f;
	UE_LOG(LogTemp, Display, TEXT("SPECIAL leap windup dist=%.0f"),
		FVector::Dist2D(LeapStart, LeapTarget));
}

float ANightmareEnemyActor::PossessedLeapDistanceForCharge(float Charge01)
{
	return FMath::Lerp(PossessedLeapMinDistanceCm, PossessedLeapMaxDistanceCm,
		FMath::Clamp(Charge01, 0.0f, 1.0f));
}
float ANightmareEnemyActor::GetPossessedLeapCharge01() const
{
	return bPossessedLeapCharge
		? FMath::Clamp(SpecialStateTime / PossessedLeapChargeMaxSeconds, 0.0f, 1.0f) : 0.0f;
}
bool ANightmareEnemyActor::BeginPossessedLeapCharge(float ViewYawDegrees)
{
	if (!IsSpecial() || !bPossessedDrive || SpecialState != ESpecialState::None
		|| LeapCooldown > 0.0f) { return false; }
	bPossessedLeapCharge = true;
	PossessedLeapYaw = ViewYawDegrees;
	LeapWindupDuration = PossessedLeapChargeMaxSeconds;
	SpecialState = ESpecialState::LeapWindup; SpecialStateTime = 0.0f;
	SetActorRotation(FRotator(0.0f, ViewYawDegrees, 0.0f));
	UE_LOG(LogTemp, Display, TEXT("SPECIAL possessed charge start yaw=%.0f"), ViewYawDegrees);
	return true;
}
void ANightmareEnemyActor::LaunchSpecialLeap()
{
	const float Charge01 = bPossessedLeapCharge ? GetPossessedLeapCharge01() : 1.0f;
	if (bPossessedLeapCharge)
	{
		const FVector Dir = FRotator(0.0f, PossessedLeapYaw, 0.0f).Vector();
		LeapStart = GetActorLocation();
		LeapTarget = SanitizeLeapLanding(LeapStart + Dir * PossessedLeapDistanceForCharge(Charge01));
		LeapDuration = FMath::Lerp(0.45f, 0.95f, Charge01);
	}
	bPossessedLeapCharge = false;
	SpecialState = ESpecialState::Leaping; SpecialStateTime = 0.0f;
	UE_LOG(LogTemp, Display, TEXT("SPECIAL leap launch charge=%.2f dist=%.0f"),
		Charge01, FVector::Dist2D(LeapStart, LeapTarget));
}
bool ANightmareEnemyActor::ReleasePossessedLeapCharge(float ViewYawDegrees)
{
	if (!bPossessedLeapCharge || SpecialState != ESpecialState::LeapWindup) { return false; }
	PossessedLeapYaw = ViewYawDegrees;
	SetActorRotation(FRotator(0.0f, ViewYawDegrees, 0.0f));
	LaunchSpecialLeap();
	return true;
}
void ANightmareEnemyActor::CancelPossessedLeapCharge()
{
	if (bPossessedLeapCharge)
	{
		bPossessedLeapCharge = false;
		SpecialState = ESpecialState::None; SpecialStateTime = 0.0f;
	}
}
bool ANightmareEnemyActor::TryPossessedSpecialGrab()
{
	if (!IsSpecial() || !bPossessedDrive || SpecialState != ESpecialState::None
		|| GrabCooldown > 0.0f) { return false; }
	// Nearest survivor incl. NPC companions within tentacle range.
	AActor* Best = nullptr; float BestDist = 550.0f;
	for (TActorIterator<ANightmareDevCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsDeathFallActive()) { continue; }
		const float D = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
		if (D < BestDist && IsTouchHeightCompatible((float)GetActorLocation().Z, (float)It->GetActorLocation().Z))
		{ BestDist = D; Best = *It; }
	}
	for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
	{
		if (!It->GetStamina() || It->GetStamina()->IsDepleted()) { continue; }
		const float D = FVector::Dist2D(GetActorLocation(), It->GetActorLocation());
		if (D < BestDist && IsTouchHeightCompatible((float)GetActorLocation().Z, (float)It->GetActorLocation().Z))
		{ BestDist = D; Best = *It; }
	}
	if (!Best) { return false; }
	ForceSpecialGrabForTest(Best);
	UE_LOG(LogTemp, Display, TEXT("SPECIAL possessed grab dist=%.0f"), BestDist);
	return true;
}
void ANightmareEnemyActor::UpdateTentacleVisual()
{
	if (!TentacleMesh) { return; }
	const bool bShow = (SpecialState == ESpecialState::Dragging && DragVictim);
	TentacleMesh->SetVisibility(bShow);
	if (!bShow) { return; }
	const FVector From = GetActorLocation() + FVector(0,0,30);
	const FVector To = DragVictim->GetActorLocation() + FVector(0,0,20);
	const FVector Mid = (From + To) * 0.5f;
	const FVector Dir = To - From;
	const float Len = FMath::Max(Dir.Size(), 1.0f);
	TentacleMesh->SetWorldLocation(Mid);
	TentacleMesh->SetWorldRotation(FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).Rotator());
	TentacleMesh->SetWorldScale3D(FVector(0.09f, 0.09f, Len / 100.0f));
}
FVector ANightmareEnemyActor::ClampLeapLandingToPlayArea(const FVector& Landing)
{
	namespace Layout = NightmareSceneLayout;
	constexpr float Margin = 320.0f; // clear of fence/boundary wall
	return FVector(
		FMath::Clamp(Landing.X, -Layout::PlayHalfExtentX + Margin,
			Layout::PlayHalfExtentX - Margin),
		FMath::Clamp(Landing.Y, Layout::PlayMinY + Margin,
			Layout::PlayMaxY - Margin),
		Landing.Z);
}
bool ANightmareEnemyActor::IsLandingFree(const FVector& Candidate) const
{
	if (!GetWorld()) { return true; }
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareLeapLanding), false, this);
	// Sphere at body centre height: walls/fences/furniture block,
	// ground below does not (centre ~90cm over the floor).
	return !GetWorld()->OverlapBlockingTestByChannel(
		Candidate + FVector(0.0f, 0.0f, 10.0f), FQuat::Identity,
		ECC_WorldStatic, FCollisionShape::MakeSphere(46.0f), Params);
}
FVector ANightmareEnemyActor::SanitizeLeapLanding(const FVector& Desired) const
{
	const FVector Start = GetActorLocation();
	const FVector Clamped = ClampLeapLandingToPlayArea(Desired);
	if (IsLandingFree(Clamped)) { return Clamped; }
	// Shorten / sidestep until a free spot: never land wedged in a
	// fence, wall or furniture pile (PIE 2027-01-01).
	FVector Dir = Clamped - Start; Dir.Z = 0.0f;
	const float Dist = Dir.Size();
	Dir = Dist > 1.0f ? Dir / Dist : FVector::ForwardVector;
	const FVector Side(-Dir.Y, Dir.X, 0.0f);
	for (float Scale : {0.85f, 0.7f, 0.55f, 0.4f, 0.25f})
	{
		for (float Lateral : {0.0f, 180.0f, -180.0f, 360.0f, -360.0f})
		{
			FVector Cand = ClampLeapLandingToPlayArea(
				Start + Dir * (Dist * Scale) + Side * Lateral);
			Cand.Z = Desired.Z;
			if (IsLandingFree(Cand)) { return Cand; }
		}
	}
	return ClampLeapLandingToPlayArea(Start + Dir * 200.0f);
}
FVector ANightmareEnemyActor::GetLeapLandingPreview(float ViewYawDegrees) const
{
	const FVector Dir = FRotator(0.0f, ViewYawDegrees, 0.0f).Vector();
	return SanitizeLeapLanding(GetActorLocation()
		+ Dir * PossessedLeapDistanceForCharge(GetPossessedLeapCharge01()));
}
float ANightmareEnemyActor::GetLeapPreviewDistanceCm(float ViewYawDegrees) const
{
	return FVector::Dist2D(GetActorLocation(),
		GetLeapLandingPreview(ViewYawDegrees));
}
void ANightmareEnemyActor::UpdateLandingMarker()
{
	if (!LandingMarkerMesh) { return; }
	const bool bShow = IsSpecial()
		&& SpecialState == ESpecialState::LeapWindup;
	LandingMarkerMesh->SetVisibility(bShow);
	if (!bShow) { return; }
	const FVector Landing = bPossessedLeapCharge
		? GetLeapLandingPreview(PossessedLeapYaw) : LeapTarget;
	LandingMarkerMesh->SetWorldLocation(FVector(Landing.X, Landing.Y,
		NightmareSceneLayout::GroundZ + 8.0f));
	LandingMarkerMesh->SetWorldRotation(FRotator::ZeroRotator);
	const float Pulse = 2.6f + 0.35f * FMath::Sin(
		(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f) * 10.0f);
	LandingMarkerMesh->SetWorldScale3D(FVector(Pulse, Pulse, 0.08f));
}
bool ANightmareEnemyActor::ShouldRecoverFromStuck(float NetDisplacementCm,
	float IntendedSeconds, float WindowSeconds)
{
	return WindowSeconds >= 5.0f && IntendedSeconds >= 3.5f
		&& NetDisplacementCm < 220.0f;
}
bool ANightmareEnemyActor::RecoverFromStuck(const TCHAR* Reason)
{
	if (!HasAuthority() || bDespawned) { return false; }
	const FVector From = GetActorLocation();
	namespace Layout = NightmareSceneLayout;
	const FVector Centre(0.0f, 300.0f, From.Z);
	FVector ToCentre = Centre - From; ToCentre.Z = 0.0f;
	ToCentre = ToCentre.GetSafeNormal();
	if (ToCentre.IsNearlyZero()) { ToCentre = FVector::ForwardVector; }
	const FVector Side(-ToCentre.Y, ToCentre.X, 0.0f);
	// Candidates: pulled inside the fence, then toward centre,
	// then lateral rings -- first free capsule spot wins.
	TArray<FVector> Candidates;
	Candidates.Add(ClampLeapLandingToPlayArea(From + ToCentre * 500.0f));
	Candidates.Add(ClampLeapLandingToPlayArea(From + ToCentre * 1000.0f));
	for (float Lateral : {500.0f, -500.0f, 1000.0f, -1000.0f})
	{
		Candidates.Add(ClampLeapLandingToPlayArea(
			From + ToCentre * 700.0f + Side * Lateral));
	}
	Candidates.Add(FVector(0.0f, -950.0f, From.Z));
	FVector Dest = Candidates.Last();
	for (const FVector& Cand : Candidates)
	{
		FVector C = Cand; C.Z = From.Z;
		if (IsLandingFree(C)) { Dest = C; break; }
	}
	SetActorLocation(Dest, false);
	ApplyLocomotionHeight();
	StuckWatchAnchor = GetActorLocation();
	StuckWatchTime = 0.0f; StuckWatchIntended = 0.0f;
	StuckAccumSeconds = 0.0f; UnstuckBurstRemaining = 0.0f;
	++StuckRecoveries;
	UE_LOG(LogTemp, Display,
		TEXT("ENEMY_STUCK_RECOVER reason=%s from=(%.0f,%.0f) to=(%.0f,%.0f) count=%d"),
		Reason, From.X, From.Y, Dest.X, Dest.Y, StuckRecoveries);
	return true;
}
void ANightmareEnemyActor::TickSpecial(float DeltaSeconds)
{
	LeapCooldown = FMath::Max(0.0f, LeapCooldown - DeltaSeconds);
	GrabCooldown = FMath::Max(0.0f, GrabCooldown - DeltaSeconds);
	SpecialStateTime += DeltaSeconds;
	switch (SpecialState)
	{
	case ESpecialState::LeapWindup:
		if (SpecialStateTime >= LeapWindupDuration)
		{
			LaunchSpecialLeap(); // full charge auto-launches
		}
		return;
	case ESpecialState::Leaping:
	{
		const float T = FMath::Clamp(SpecialStateTime / LeapDuration, 0.0f, 1.0f);
		FVector Pos = FMath::Lerp(LeapStart, LeapTarget, T);
		Pos.Z += FMath::Sin(T * PI) * 260.0f;
		SetActorLocation(Pos, false);
		if (T >= 1.0f)
		{
			float Dist = 0.0f; AActor* Victim = FindNearestSurvivor(Dist);
			UE_LOG(LogTemp, Display, TEXT("SPECIAL leap land dist=%.0f dmgMult=%.1f"), Dist, SpecialLeapDamageMultiplier);
			if (Victim && Dist <= 220.0f)
			{
				// Landed on the player: suicide attack like basic.
				if (UNightmareStaminaComponent* St = Victim->FindComponentByClass<UNightmareStaminaComponent>())
				{
					TryAttackPlayer(St, Cast<ACharacter>(Victim), SpecialLeapDamageMultiplier);
					return;
				}
			}
			SpecialState = ESpecialState::LeapRecovery; SpecialStateTime = 0.0f;
			LeapCooldown = SpecialLeapCooldownSeconds;
		}
		return;
	}
	case ESpecialState::LeapRecovery:
		if (SpecialStateTime >= 1.0f) { SpecialState = ESpecialState::None; }
		return;
	case ESpecialState::Staggered:
		if (SpecialStateTime >= 0.8f) { SpecialState = ESpecialState::None; }
		return;
	case ESpecialState::Dragging:
	{
		DragElapsed += DeltaSeconds;
		if (!DragVictim || SpecialDragRemaining(DragElapsed, DragStruggleInputs) <= 0.0f)
		{
			ReleaseDrag(false);
			return;
		}
		// Drag away: AI retreats along DragDirection; a possessed
		// special is driven by the observer's WASD instead. The
		// tentacle holds exactly 320cm in both directions: pull in
		// when farther, push back when the victim walks (or is
		// driven) closer. The pair ignores each other for movement
		// (RefreshDragCollisionIgnore), so neither capsule can step
		// up / depenetrate onto the other's head while closing in.
		RefreshDragCollisionIgnore();
		if (!bPossessedDrive)
		{
			AddActorWorldOffset(DragDirection * 260.0f * DeltaSeconds, true);
			ApplyLocomotionHeight();
			SetActorRotation(FRotator(0.0f, DragDirection.Rotation().Yaw, 0.0f));
		}
		EnforceSpecialDragSeparation();
		return;
	}
	default:
		break;
	}
	if (bPossessedDrive)
	{
		// Observer drives; the swept drive offset stops at the
		// survivor capsule because the special blocks Pawn.
		return;
	}
	// None: decide by distance to nearest survivor. Chase
	// contact is ordinary collision now (anchored body), so
	// during grab cooldown it just stands against the capsule.
	float Dist = 0.0f;
	AActor* Victim = FindNearestSurvivor(Dist);
	if (!Victim) { return; }
	const ESpecialAction Action = ChooseSpecialAction(Dist, LeapCooldown <= 0.0f, GrabCooldown <= 0.0f);
	if (Action == ESpecialAction::Grab
		&& IsTouchHeightCompatible((float)GetActorLocation().Z, (float)Victim->GetActorLocation().Z))
	{
		ForceSpecialGrabForTest(Victim);
	}
	else if (Action == ESpecialAction::Leap)
	{
		ForceSpecialLeapForTest(Victim->GetActorLocation());
	}
}

void ANightmareEnemyActor::Despawn()
{
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
	{
		return; // host destroys; the destroy replicates
	}
	if (bDespawned)
	{
		return;
	}
	bDespawned = true;
	// Killed mid-drag: free the victim and undo the pair ignore
	// before the actor goes away.
	if (SpecialState == ESpecialState::Dragging)
	{
		SpecialState = ESpecialState::None;
		DragVictim = nullptr;
		RefreshDragCollisionIgnore();
		if (TentacleMesh) { TentacleMesh->SetVisibility(false); }
	}
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	if (TouchSphere)
	{
		TouchSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (BodyCollision)
	{
		BodyCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (HoverHitCapsule)
	{
		HoverHitCapsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (GetWorld())
	{
		Destroy();
	}
}

void ANightmareEnemyActor::ApplyRolledHealth(float MaxHealth)
{
	if (EnemyHealth)
	{
		EnemyHealth->SetMaxHealth(MaxHealth);
	}
}

void ANightmareEnemyActor::RefreshVisualFromStats()
{
	if (!GrayboxMesh)
	{
		return;
	}
	const float Alpha = FMath::GetMappedRangeValueClamped(
		FVector2D(90.0, 520.0),
		FVector2D(0.0, 1.0),
		Stats.MoveSpeed);
	const float XY = FMath::Lerp(1.05f, 0.55f, Alpha);
	const float Z = FMath::Lerp(1.15f, 2.0f, Alpha);
	GrayboxMesh->SetRelativeScale3D(FVector(XY, XY, Z));
}

void ANightmareEnemyActor::RefreshVisualFromLocomotion()
{
	if (!GrayboxMesh || !GetWorld())
	{
		return;
	}
	// Skeletal visual: Polyy.AI zombie (CC0, PBR, rigged + Idle/Shamble/
	// Drag/Reach/Attack). The two locomotion types must read apart at a
	// glance, head-on, in the moonlit fog (2026-12-20: runner vs ragged
	// alone looked like one species; 2026-12-21 PIE: the first Hover pass
	// still did not read apart in fog). Why the first pass failed:
	//   - 55deg pitch + mesh origin 48cm below the capsule left the body
	//     diagonal at waist height, reading as a crouching Walk zombie;
	//     head-on, the prone body foreshortens to a torso-sized blob.
	//   - The blue-grey tint (0.35,0.48,0.62) matched the fog
	//     inscattering colour (0.45,0.52,0.58), so Hover camouflaged.
	//   - Within 260cm SelectEnemyAnim swapped Drag for the same Reach
	//     clip Walk uses, exactly where the fog clears enough to judge.
	//   Walk  = zombie_ragged, upright Shamble/Reach, bulky 1.08 scale,
	//           warm decayed-olive tint, feet on the ground, no glow.
	//   Hover = zombie_runner pitched ~78deg (near-horizontal swimming
	//           posture) with the Zombie Drag clip at every range, body
	//           centred on the capsule so it floats at face height with
	//           clear air underneath, pale cyan-green bioluminescent
	//           tint brighter than the fog plus a matching point glow,
	//           and a procedural swim bob/sway (UpdateSkeletalAnimation).
	// Capsule/touch collision and movement are unchanged.
	const bool bHover = (LocomotionType == ENightmareEnemyLocomotionType::Hover);
	// Fab archetype models (corrected 2027-01-01): Special =
	// Enemy_Entity_from_Spa (slender, leaps + long-arm grab),
	// Basic = Alien_Apparition (hunched tentacle, walks).
	// Standard License, free. Imported under /Game/Art/Characters/Fab/;
	// if absent in this clone, fall through to the Polyy zombie visual
	// and log it -- never silently claim the Fab model is in.
	if (!bHover && CharacterMesh)
	{
		const TCHAR* FabName = IsSpecial() ? TEXT("Enemy_Entity_from_Spa") : TEXT("Alien_Apparition");
		const FString FabBase = FString::Printf(TEXT("/Game/Art/Characters/Fab/%s"), FabName);
		USkeletalMesh* FabMesh = LoadObject<USkeletalMesh>(nullptr, *(FabBase + TEXT("/") + FabName + TEXT(".") + FabName));
		if (!FabMesh)
		{
			FabMesh = LoadObject<USkeletalMesh>(nullptr,
				*(FabBase + TEXT("/SkeletalMeshes/") + FabName + TEXT(".") + FabName));
		}
		if (FabMesh)
		{
			CharacterMesh->SetSkeletalMesh(FabMesh);
			CharacterMesh->SetVisibility(true);
			MeshBaseLocation = FVector(0.0f, 0.0f, -72.0f);
			MeshBaseRotation = FRotator(0, -90, 0);
			CharacterMesh->SetRelativeLocation(MeshBaseLocation);
			CharacterMesh->SetRelativeRotation(MeshBaseRotation);
			CharacterMesh->SetRelativeScale3D(FVector(IsSpecial() ? 1.05f : 1.0f));
			NightmareSkeletalAnim::ApplyTint(CharacterMesh,
				IsSpecial() ? FLinearColor(0.45f, 0.55f, 0.40f) : FLinearColor(0.55f, 0.60f, 0.42f));
			if (GrayboxMesh) { GrayboxMesh->SetVisibility(false); }
			// Fab clips: Walking (<Name>_Anim) + Running
			// (<Name>_Running_Anim), imported by
			// Scripts/import_fab_enemies.py. Map onto the existing
			// clip slots so UpdateSkeletalAnimation plays them:
			// idle/shamble/drag = walk, reach/attack = run.
			UAnimSequence* FabWalk = NightmareSkeletalAnim::LoadAnim(
				*(FabBase + TEXT("/") + FabName + TEXT("_Anim.") + FabName + TEXT("_Anim")));
			UAnimSequence* FabRun = NightmareSkeletalAnim::LoadAnim(
				*(FabBase + TEXT("Run/") + FabName + TEXT("_Running_Anim.") + FabName + TEXT("_Running_Anim")));
			AnimIdle = FabWalk;
			AnimShamble = FabWalk;
			AnimDrag = FabWalk;
			AnimReach = FabRun ? FabRun : FabWalk;
			AnimAttack = FabRun ? FabRun : FabWalk;
			CurrentAnim = nullptr;
			bSkeletalVisual = true;
			bSkeletalForHover = false;
			UE_LOG(LogTemp, Display, TEXT("SPECIAL visual fab=%s archetype=%d walk=%d run=%d"),
				FabName, (int32)Archetype, FabWalk ? 1 : 0, FabRun ? 1 : 0);
			return;
		}
		static bool bLoggedFabMissing = false;
		if (!bLoggedFabMissing)
		{
			bLoggedFabMissing = true;
			UE_LOG(LogTemp, Warning,
				TEXT("SPECIAL visual fab model missing in clone (%s); using zombie fallback"), FabName);
		}
	}
	if (HoverHitCapsule && !bDespawned)
	{
		HoverHitCapsule->SetCollisionEnabled(bHover
			? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
	if (HoverGlow)
	{
		// Set even on the static-mesh fallback path below, where both
		// types share one model and the glow is the distinguishing cue.
		HoverGlow->SetVisibility(bHover);
	}
	if (!bSkeletalVisual || bSkeletalForHover != bHover)
	{
		const FString Name = bHover ? TEXT("zombie_runner") : TEXT("zombie_ragged");
		const FString Base = FString::Printf(
			TEXT("/Game/Art/Characters/%s/%s/SkeletalMeshes/%s"), *Name, *Name, *Name);
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *(Base + TEXT(".") + Name));
		UAnimSequence* Idle = NightmareSkeletalAnim::LoadAnim(*(Base + TEXT("Zombie_Idle.") + Name + TEXT("Zombie_Idle")));
		UAnimSequence* Shamble = NightmareSkeletalAnim::LoadAnim(*(Base + TEXT("Zombie_Shamble.") + Name + TEXT("Zombie_Shamble")));
		UAnimSequence* Drag = NightmareSkeletalAnim::LoadAnim(*(Base + TEXT("Zombie_Drag.") + Name + TEXT("Zombie_Drag")));
		UAnimSequence* Reach = NightmareSkeletalAnim::LoadAnim(*(Base + TEXT("Zombie_Reach.") + Name + TEXT("Zombie_Reach")));
		UAnimSequence* Attack = NightmareSkeletalAnim::LoadAnim(*(Base + TEXT("Zombie_Attack.") + Name + TEXT("Zombie_Attack")));
		if (Mesh && Idle && Shamble && Reach && Attack && CharacterMesh)
		{
			bSkeletalVisual = true;
			bSkeletalForHover = bHover;
			AnimIdle = Idle;
			AnimShamble = Shamble;
			// Drag is the Hover locomotion clip; fall back to Shamble
			// (still prone-tilted) if an older import lacks it.
			AnimDrag = Drag ? Drag : Shamble;
			AnimReach = Reach;
			AnimAttack = Attack;
			CurrentAnim = nullptr;
			CharacterMesh->SetSkeletalMesh(Mesh);
			CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			CharacterMesh->SetVisibility(true);
			if (bHover)
			{
				// Prone pitch about the actor-local right axis, applied
				// outside the mesh yaw so the head tips toward actor
				// forward (+X) regardless of the model's local axes.
				// Sign verified by capture bone sampling: +55 tips the
				// head toward actor forward, -66 trails it backward.
				// 78deg brings the body near-horizontal (swimming)
				// instead of the old 55deg diagonal crouch read.
				const FQuat Prone(FVector::RightVector, FMath::DegreesToRadians(78.0f));
				const FQuat MeshYaw = FRotator(0, -90, 0).Quaternion();
				// Body centred on the capsule (HoverHeight 160cm), not
				// sunk 48cm below it: floats at face height with clear
				// air underneath, where Walk has legs to the ground.
				// Slightly back so the head leads near the capsule
				// centre and the legs trail behind.
				MeshBaseLocation = FVector(-35.0f, 0.0f, -12.0f);
				MeshBaseRotation = (Prone * MeshYaw).Rotator();
				CharacterMesh->SetRelativeLocation(MeshBaseLocation);
				CharacterMesh->SetRelativeRotation(MeshBaseRotation);
				CharacterMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.08f));
				// Pale bioluminescent cyan-green, deliberately brighter
				// and greener than the fog colour so it cannot blend
				// into it; matches the HoverGlow point light.
				NightmareSkeletalAnim::ApplyTint(CharacterMesh, FLinearColor(0.50f, 1.05f, 0.90f));
			}
			else
			{
				MeshBaseLocation = FVector(0.0f, 0.0f, -72.0f);
				MeshBaseRotation = FRotator(0, -90, 0);
				CharacterMesh->SetRelativeLocation(MeshBaseLocation);
				CharacterMesh->SetRelativeRotation(MeshBaseRotation);
				CharacterMesh->SetRelativeScale3D(FVector(1.08f));
				// Warm decayed olive-brown L4D2 infected tint.
				NightmareSkeletalAnim::ApplyTint(CharacterMesh,
					IsSpecial() ? FLinearColor(0.40f, 0.62f, 0.38f) : FLinearColor(0.55f, 0.62f, 0.42f));
				if (IsSpecial()) { CharacterMesh->SetRelativeScale3D(FVector(1.18f)); }
			}
			GrayboxMesh->SetVisibility(false);
			return;
		}
		bSkeletalVisual = false;
	}
	else
	{
		return;
	}
	if (UStaticMesh* RM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Characters/realistic_zombie_man/realistic-zombie-man/StaticMeshes/realistic-zombie-man.realistic-zombie-man")))
	{
		// Fallback only: Mint static zombie (no skeleton) if the Polyy
		// assets have not been imported in this clone.
		GrayboxMesh->SetStaticMesh(RM);
		GrayboxMesh->SetVisibility(true);
		GrayboxMesh->SetRelativeLocation(FVector(0, 0, 18));
		GrayboxMesh->SetRelativeRotation(FRotator(8, 90, 3));
		GrayboxMesh->SetRelativeScale3D(FVector(0.95f));
		if (CharacterMesh) CharacterMesh->SetVisibility(false);
		return;
	}
	const TCHAR* Path = (LocomotionType == ENightmareEnemyLocomotionType::Hover)
		? TEXT("/Engine/BasicShapes/Sphere.Sphere")
		: TEXT("/Engine/BasicShapes/Cube.Cube");
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path))
	{
		GrayboxMesh->SetStaticMesh(Mesh);
	}
}

void ANightmareEnemyActor::ApplyStats(const FNightmareEnemyStats& InStats)
{
	Stats.MoveSpeed = FMath::Max(0.0f, InStats.MoveSpeed);
	Stats.AttackPower = FMath::Max(0.0f, InStats.AttackPower);
	RefreshVisualFromStats();
}

float ANightmareEnemyActor::GetEffectiveMoveSpeed() const
{
	const float Scale = (MoveMode == ENightmareEnemyMoveMode::Wander && !DebuffTargetPickup.IsValid()) ? WanderSpeedScale : 1.0f;
	return Stats.MoveSpeed * DebuffSpeedMultiplier(DebuffStacks) * Scale;
}

bool ANightmareEnemyActor::IsDebuffItem(const FNightmareItemDef& Def)
{
	// Same classification the player sees (red label): stamina < 0,
	// speed multiplier < 1, jump/gravity effective ratio < 1, each
	// outside the presentation dead band.
	return NightmareItemPresentation::Describe(Def).bHarmful;
}

float ANightmareEnemyActor::DebuffSpeedMultiplier(int32 Stacks)
{
	return FMath::Pow(DebuffSpeedMultPerStack,
		static_cast<float>(FMath::Clamp(Stacks, 0, MaxDebuffStacks)));
}

float ANightmareEnemyActor::DebuffScaleMultiplier(int32 Stacks)
{
	return FMath::Pow(DebuffScalePerStack,
		static_cast<float>(FMath::Clamp(Stacks, 0, MaxDebuffStacks)));
}

float ANightmareEnemyActor::GetEffectiveAttackPower() const
{
	return Stats.AttackPower
		+ DebuffAttackPerStack * static_cast<float>(FMath::Clamp(DebuffStacks, 0, MaxDebuffStacks));
}

void ANightmareEnemyActor::SetDebuffStacks(int32 Stacks)
{
	DebuffStacks = FMath::Clamp(Stacks, 0, GetMaxDebuffStacks());
	ApplyDebuffStackVisual();
	ApplyLocomotionHeight();
}

void ANightmareEnemyActor::OnRep_DebuffStacks()
{
	ApplyDebuffStackVisual();
	ApplyLocomotionHeight();
}

void ANightmareEnemyActor::ApplyDebuffStackVisual()
{
	const float Scale = DebuffScaleMultiplier(DebuffStacks);
	SetActorScale3D(FVector(Scale));
	// Blood-red emissive tint, intensity by stack (material emissive
	// only, no per-enemy point light). Base tint lerps toward dark
	// blood so the read survives fog without turning neon.
	const float Alpha = static_cast<float>(DebuffStacks)
		/ static_cast<float>(FMath::Max(1, GetMaxDebuffStacks()));
	const FLinearColor BaseTint = (LocomotionType == ENightmareEnemyLocomotionType::Hover)
		? FLinearColor(0.50f, 1.05f, 0.90f)
		: FLinearColor(0.66f, 0.58f, 0.38f);
	const FLinearColor Tint = FMath::Lerp(BaseTint,
		FLinearColor(0.85f, 0.22f, 0.18f), Alpha * 0.85f);
	const FLinearColor Emissive(1.0f, 0.08f, 0.06f);
	UMeshComponent* Mesh = (CharacterMesh && CharacterMesh->IsVisible())
		? static_cast<UMeshComponent*>(CharacterMesh.Get())
		: static_cast<UMeshComponent*>(GrayboxMesh.Get());
	if (!Mesh)
	{
		return;
	}
	// Blood rim glow overlay (self-made M_EnemyDebuffGlow, fresnel
	// unlit translucent): the glTF emissive path is multiplied by an
	// empty emissive texture and never showed (capture-verified), so
	// the readable glow lives in the overlay, intensity by stack.
	if (DebuffStacks > 0)
	{
		if (UMaterialInterface* GlowMat = LoadObject<UMaterialInterface>(
				nullptr, TEXT("/Game/Art/Materials/M_EnemyDebuffGlow.M_EnemyDebuffGlow")))
		{
			UMaterialInstanceDynamic* GlowMid =
				UMaterialInstanceDynamic::Create(GlowMat, this);
			if (GlowMid)
			{
				// 2026-12-28 PIE: only bigger/redder, no visible glow
				// under Low preset (r.BloomQuality=0) + gameplay fog.
				// Rim overlay carries the read without bloom: raise
				// it well past the old 0.45 cap, still blood-red.
				GlowMid->SetScalarParameterValue(TEXT("GlowIntensity"), Alpha * 0.7f);
				GlowMid->SetVectorParameterValue(TEXT("GlowColor"),
					FLinearColor(1.0f, 0.08f, 0.06f));
				Mesh->SetOverlayMaterial(GlowMid);
				UE_LOG(LogTemp, Display,
					TEXT("ENEMY_DEBUFF glow overlay stacks=%d alpha=%.2f mesh=%s"),
					DebuffStacks, Alpha, *Mesh->GetName());
			}
		}
	}
	else
	{
		Mesh->SetOverlayMaterial(nullptr);
	}
	for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
	{
		UMaterialInterface* Base = Mesh->GetMaterial(Index);
		if (!Base) { continue; }
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
		if (!Mid) { continue; }
		Mid->SetVectorParameterValue(TEXT("BaseColorFactor"), Tint);
		Mid->SetVectorParameterValue(TEXT("BaseColorTint"), Tint);
		Mid->SetVectorParameterValue(TEXT("Color"), Tint);
		Mid->SetVectorParameterValue(TEXT("Tint"), Tint);
		Mid->SetVectorParameterValue(TEXT("EmissiveFactor"), Emissive);
		Mid->SetVectorParameterValue(TEXT("EmissiveColor"), Emissive);
		// Interchange glTF parent: EmissiveFactor is gated by the
		// EmissiveStrength scalar (verified parameter list on
		// zombie_ragged material); without it the glow never shows.
		Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), Alpha * 0.9f);
		// glTF emissive = EmissiveTexture * EmissiveFactor * strength;
		// the imported zombie has no emissive texture (black), so bind
		// white or the glow is multiplied away (capture-verified).
		if (UTexture2D* White = LoadObject<UTexture2D>(
				nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")))
		{
			Mid->SetTextureParameterValue(TEXT("EmissiveTexture"), White);
			UE_LOG(LogTemp, Display, TEXT("ENEMY_DEBUFF white tex loaded"));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("ENEMY_DEBUFF white tex MISSING"));
		}
		Mid->SetScalarParameterValue(TEXT("EmissiveIntensity"), Alpha * 1.8f);
		Mesh->SetMaterial(Index, Mid);
		FLinearColor Readback;
		Mid->GetVectorParameterValue(TEXT("EmissiveFactor"), Readback);
		float StrengthReadback = -1.0f;
		Mid->GetScalarParameterValue(TEXT("EmissiveStrength"), StrengthReadback);
		UE_LOG(LogTemp, Display,
			TEXT("ENEMY_DEBUFF mat slot=%d base=%s emissive=(%.2f,%.2f,%.2f) strength=%.2f"),
			Index, *Base->GetName(), Readback.R, Readback.G, Readback.B,
			StrengthReadback);
	}
}

FVector ANightmareEnemyActor::ComputeSeparationDirection(
	const FVector& SelfLocation, const TArray<FVector>& NeighbourLocations,
	float Radius)
{
	FVector Push = FVector::ZeroVector;
	for (const FVector& Other : NeighbourLocations)
	{
		FVector Away = SelfLocation - Other;
		Away.Z = 0.0f;
		const float Dist = Away.Size();
		if (Dist > 1.0f && Dist < Radius)
		{
			Push += (Away / Dist) * (1.0f - Dist / Radius);
		}
		else if (Dist <= 1.0f)
		{
			// Exactly stacked: deterministic split by position hash.
			const float Angle = FMath::Fmod(
				FMath::Abs(SelfLocation.X * 0.37f + SelfLocation.Y * 0.73f), 360.0f);
			Push += FVector(FMath::Cos(FMath::DegreesToRadians(Angle)),
				FMath::Sin(FMath::DegreesToRadians(Angle)), 0.0f);
		}
	}
	return Push;
}

FVector ANightmareEnemyActor::ComputeSeparationSteering() const
{
	if (!GetWorld())
	{
		return FVector::ZeroVector;
	}
	TArray<FVector> Neighbours;
	for (TActorIterator<ANightmareEnemyActor> It(GetWorld()); It; ++It)
	{
		const ANightmareEnemyActor* Other = *It;
		if (!Other || Other == this || Other->bDespawned
			|| FMath::Abs(Other->GetActorLocation().Z - GetActorLocation().Z) > 250.0f)
		{
			continue;
		}
		if (FVector::Dist2D(GetActorLocation(), Other->GetActorLocation()) < SeparationRadius)
		{
			Neighbours.Add(Other->GetActorLocation());
		}
	}
	return ComputeSeparationDirection(GetActorLocation(), Neighbours, SeparationRadius);
}

bool ANightmareEnemyActor::UpdateAggroPriority()
{
	bAggroLocked = false;
	if (!GetWorld() || bDespawned || bGameplayFrozen)
	{
		return false;
	}
	APawn* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		// Dying body (death fall) is already eliminated: never
		// chase/aggro it during the pull-back.
		if (!Pawn || !Pawn->IsA<ANightmareDevCharacter>()
			|| Cast<ANightmareDevCharacter>(Pawn)->IsDeathFallActive()) { continue; }
		const float Dist = FVector::Dist2D(GetActorLocation(), Pawn->GetActorLocation());
		if (Dist < BestDist) { BestDist = Dist; Best = Pawn; }
	}
	if (!Best || BestDist > AggroRange)
	{
		return false;
	}
	bool bSeen = BestDist <= AggroPointBlankRange;
	if (!bSeen)
	{
		const FVector From = GetActorLocation() + FVector(0, 0, 80.0f);
		const FVector To = Best->GetActorLocation() + FVector(0, 0, 80.0f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareEnemyAggro), false, this);
		Params.AddIgnoredActor(Best);
		bSeen = !GetWorld()->LineTraceSingleByChannel(
			Hit, From, To, ECC_WorldStatic, Params);
	}
	if (!bSeen)
	{
		return false;
	}
	bAggroLocked = true;
	if (DebuffTargetPickup.IsValid())
	{
		UE_LOG(LogTemp, Display,
			TEXT("ENEMY_AGGRO abandon-detour dist=%.0f loc=(%.0f,%.0f)"),
			BestDist, GetActorLocation().X, GetActorLocation().Y);
		DebuffTargetPickup.Reset();
		bHoverEasingZ = true;
	}
	MoveMode = ENightmareEnemyMoveMode::Chase;
	SetChaseTargetLocation(Best->GetActorLocation());
	// Wander rolls must not steal attention while the player is seen.
	TimeUntilRetarget = FMath::Max(TimeUntilRetarget, 1.0f);
	return true;
}

bool ANightmareEnemyActor::TryEatDebuffPickupAtFeet()
{
	if (!HasAuthority() || bDespawned || DebuffStacks >= GetMaxDebuffStacks() || !GetWorld())
	{
		return false;
	}
	for (TActorIterator<ANightmarePickupActor> It(GetWorld()); It; ++It)
	{
		ANightmarePickupActor* Pickup = *It;
		if (!Pickup || Pickup->IsCollected() || Pickup->IsGameplayFrozen()
			|| !IsDebuffItem(Pickup->GetItemDef()))
		{
			continue;
		}
		// Height gate first (PIE 2026-12-31): horizontal overlap
		// alone let a Hover body high overhead eat ground items.
		if (!IsPickupEatHeightCompatible(
				static_cast<float>(GetActorLocation().Z),
				static_cast<float>(Pickup->GetActorLocation().Z)))
		{
			continue;
		}
		// 210cm touch radius (PIE 2026-12-29: 130 read as cannot
		// pick up -- camera offset makes the body look closer to
		// the item than the capsule centre is).
		if (FVector::Dist2D(GetActorLocation(), Pickup->GetActorLocation())
			>= 210.0f * DebuffScaleMultiplier(DebuffStacks))
		{
			continue;
		}
		if (!Pickup->TryConsumeByEnemy())
		{
			continue;
		}
		++DebuffStacks;
		ApplyDebuffStackVisual();
		ApplyLocomotionHeight();
		UE_LOG(LogTemp, Display,
			TEXT("OBSERVER_POSSESS_EAT stacks=%d/%d attack=%.1f speed=%.1f scale=%.3f"),
			DebuffStacks, GetMaxDebuffStacks(), GetEffectiveAttackPower(),
			GetEffectiveMoveSpeed(), DebuffScaleMultiplier(DebuffStacks));
		return true;
	}
	return false;
}

void ANightmareEnemyActor::UpdateDebuffSeeking(float DeltaSeconds)
{
	// Host only (called from the authority side of Tick). Walk cap 5,
	// Hover cap 4 (2026-12-28). Full stacks stop seeking entirely.
	if (DebuffStacks >= GetMaxDebuffStacks() || bGameplayFrozen || bDespawned)
	{
		DebuffTargetPickup.Reset();
		return;
	}
	if (ANightmarePickupActor* Target = DebuffTargetPickup.Get())
	{
		if (Target->IsCollected() || Target->IsGameplayFrozen())
		{
			DebuffTargetPickup.Reset();
		}
		else if (IsPickupEatHeightCompatible(
				static_cast<float>(GetActorLocation().Z),
				static_cast<float>(Target->GetActorLocation().Z))
			&& FVector::Dist2D(GetActorLocation(), Target->GetActorLocation())
			< 130.0f * DebuffScaleMultiplier(DebuffStacks))
		{
			if (Target->TryConsumeByEnemy())
			{
				++DebuffStacks;
				ApplyDebuffStackVisual();
				ApplyLocomotionHeight();
				DebuffSeekCooldown = 4.0f;
				bHoverEasingZ = true; // ease back up to flight height
				// Eating must convert into threat: immediately lock
				// onto the nearest player instead of drifting off.
				MoveMode = ENightmareEnemyMoveMode::Chase;
				RefreshChaseTargetFromPlayer();
				TimeUntilRetarget = FMath::Max(TimeUntilRetarget, 2.0f);
				UE_LOG(LogTemp, Display,
					TEXT("ENEMY_AGGRO lock-after-eat stacks=%d target=(%.0f,%.0f)"),
					DebuffStacks, ChaseTargetLocation.X, ChaseTargetLocation.Y);
				UE_LOG(LogTemp, Display,
					TEXT("ENEMY_DEBUFF eat loco=%s stacks=%d/%d attack=%.1f speed=%.1f scale=%.3f"),
					LocomotionType == ENightmareEnemyLocomotionType::Hover ? TEXT("hover") : TEXT("walk"),
					DebuffStacks, GetMaxDebuffStacks(), GetEffectiveAttackPower(),
					Stats.MoveSpeed * DebuffSpeedMultiplier(DebuffStacks),
					DebuffScaleMultiplier(DebuffStacks));
			}
			DebuffTargetPickup.Reset();
		}
		return;
	}
	DebuffSeekCooldown = FMath::Max(0.0f, DebuffSeekCooldown - DeltaSeconds);
	DebuffDecisionTimer -= DeltaSeconds;
	if (DebuffSeekCooldown > 0.0f || DebuffDecisionTimer > 0.0f || !GetWorld())
	{
		return;
	}
	DebuffDecisionTimer = 1.5f;
	// Outdoor only, both ends: no detouring into buildings where the
	// straight-line steering would grind on walls.
	if (NightmareSceneLayout::IsInsideBuildingFootprint(
			FVector2D(GetActorLocation().X, GetActorLocation().Y)))
	{
		return;
	}
	ANightmarePickupActor* Best = nullptr;
	float BestDist = 950.0f;
	for (TActorIterator<ANightmarePickupActor> It(GetWorld()); It; ++It)
	{
		ANightmarePickupActor* Pickup = *It;
		if (!Pickup || Pickup->IsCollected() || Pickup->IsGameplayFrozen()
			|| !IsDebuffItem(Pickup->GetItemDef()))
		{
			continue;
		}
		const FVector Loc = Pickup->GetActorLocation();
		// Hover flies above ground pickups and descends to them, so
		// allow items well below; Walk keeps the same-floor band.
		const float ZDiff = Loc.Z - GetActorLocation().Z;
		const bool bZOk = (LocomotionType == ENightmareEnemyLocomotionType::Hover)
			? (ZDiff > -450.0f && ZDiff < 200.0f)
			: (FMath::Abs(ZDiff) <= 200.0f);
		if (!bZOk
			|| NightmareSceneLayout::IsInsideBuildingFootprint(FVector2D(Loc.X, Loc.Y)))
		{
			continue;
		}
		const float Dist = FVector::Dist2D(GetActorLocation(), Loc);
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Pickup;
		}
	}
	if (Best && (bForceDebuffSeek || FMath::FRand() < 0.65f))
	{
		bForceDebuffSeek = false;
		DebuffTargetPickup = Best;
		bHoverEasingZ = true;
		UE_LOG(LogTemp, Display,
			TEXT("ENEMY_DEBUFF seek loco=%s dist=%.0f stacks=%d/%d"),
			LocomotionType == ENightmareEnemyLocomotionType::Hover ? TEXT("hover") : TEXT("walk"),
			BestDist, DebuffStacks, GetMaxDebuffStacks());
	}
}

void ANightmareEnemyActor::SetLocomotionType(ENightmareEnemyLocomotionType InType)
{
	LocomotionType = InType;
	RefreshVisualFromLocomotion();
	ApplyDebuffStackVisual();
	ApplyLocomotionHeight();
}

void ANightmareEnemyActor::SetHoverHeight(float Height)
{
	HoverHeight = FMath::Max(0.0f, Height);
	if (LocomotionType == ENightmareEnemyLocomotionType::Hover)
	{
		ApplyLocomotionHeight();
	}
}

void ANightmareEnemyActor::SetInjectedGroundZ(float GroundZ)
{
	bUseInjectedGroundZ = true;
	InjectedGroundZ = GroundZ;
}

float ANightmareEnemyActor::GetDesiredHeightAboveGround() const
{
	if (LocomotionType == ENightmareEnemyLocomotionType::Hover)
	{
		return FMath::Max(0.0f, HoverHeight);
	}

	float HalfHeight = 72.0f;
	if (BodyCollision)
	{
		HalfHeight = BodyCollision->GetUnscaledCapsuleHalfHeight()
			* DebuffScaleMultiplier(DebuffStacks);
	}
	return HalfHeight + FMath::Max(0.0f, GroundClearance);
}

float ANightmareEnemyActor::ComputeDesiredWorldZ(float GroundZ) const
{
	const float GroundDesiredZ = GroundZ + GetDesiredHeightAboveGround();
	// Hover detouring to a debuff pickup descends to item height to
	// trigger the eat, then ApplyLocomotionHeight eases it back up
	// to flight height once the target clears. Takes precedence
	// over chase height while the detour is active.
	if (LocomotionType == ENightmareEnemyLocomotionType::Hover)
	{
		if (const ANightmarePickupActor* Target = DebuffTargetPickup.Get())
		{
			return FMath::Min(GroundDesiredZ,
				static_cast<float>(Target->GetActorLocation().Z) + 20.0f);
		}
	}
	// Hover chasing a player on another floor rises to that floor instead of
	// staying pinned to the ground below (2026-12-20 PIE: hover could not
	// reach the second floor).
	if (LocomotionType == ENightmareEnemyLocomotionType::Hover
		&& MoveMode == ENightmareEnemyMoveMode::Chase && bHasChaseTarget)
	{
		return FMath::Max(GroundDesiredZ, static_cast<float>(ChaseTargetLocation.Z) + 70.0f);
	}
	return GroundDesiredZ;
}

bool ANightmareEnemyActor::IsTouchHeightCompatible(float EnemyZ, float PlayerZ)
{
	return FMath::Abs(EnemyZ - PlayerZ) <= 180.0f;
}

bool ANightmareEnemyActor::IsPickupEatHeightCompatible(float EnemyZ, float PickupZ)
{
	// Ground pickup centre ~190, Walk centre ~176 (diff 14), Hover
	// cruise centre 260 (diff 70, must descend), Hover detour
	// descend target pickup+20 (diff 20, eats). 60 keeps cruise
	// altitude from eating while the descend still connects.
	return FMath::Abs(EnemyZ - PickupZ) <= 60.0f;
}

bool ANightmareEnemyActor::IsHoverHitCapsuleEnabled() const
{
	// Desired state, not BodyInstance readback: unregistered
	// components (spec NewObject actors) do not retain the
	// collision-enabled flag. RefreshVisualFromLocomotion applies
	// QueryOnly/NoCollision from this same condition in-world.
	return HoverHitCapsule && !bDespawned
		&& LocomotionType == ENightmareEnemyLocomotionType::Hover;
}

bool ANightmareEnemyActor::TryResolveGroundZ(float& OutGroundZ) const
{
	if (bUseInjectedGroundZ)
	{
		OutGroundZ = InjectedGroundZ;
		return true;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector Loc = GetActorLocation();
	// Trace from the capsule centre down (2026-12-28 route probe):
	// starting 500cm above picked up the water-tower tank / roofs
	// overhead and teleported ground enemies on top of them.
	const FVector TraceStart(Loc.X, Loc.Y, Loc.Z);
	const FVector TraceEnd(Loc.X, Loc.Y, Loc.Z - 2000.0f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareEnemyGround), false, this);
	if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic, Params))
	{
		OutGroundZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

void ANightmareEnemyActor::ApplyLocomotionHeight()
{
	float GroundZ = 0.0f;
	if (!TryResolveGroundZ(GroundZ))
	{
		return;
	}

	const FVector Loc = GetActorLocation();
	float DesiredZ = ComputeDesiredWorldZ(GroundZ);
	// Hover eases vertically only around a debuff detour (descend /
	// climb back); otherwise it keeps the altitude snap tests and
	// chase-height logic rely on. Walk keeps the ground snap.
	if (LocomotionType == ENightmareEnemyLocomotionType::Hover && bHoverEasingZ)
	{
		const float MaxStep = 350.0f * FMath::Max(LastDeltaSeconds, 1.0f / 240.0f);
		DesiredZ = Loc.Z + FMath::Clamp(DesiredZ - Loc.Z, -MaxStep, MaxStep);
		if (!DebuffTargetPickup.IsValid()
			&& FMath::IsNearlyEqual(DesiredZ, ComputeDesiredWorldZ(GroundZ), 1.0f))
		{
			bHoverEasingZ = false;
		}
	}
	if (!FMath::IsNearlyEqual(Loc.Z, DesiredZ, 0.1f))
	{
		SetActorLocation(FVector(Loc.X, Loc.Y, DesiredZ), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void ANightmareEnemyActor::SetGameplayFrozen(bool bFrozen, bool bPauseAnims)
{
	bGameplayFrozen = bFrozen;
	ApplyFrozenVisual(bPauseAnims);
}

void ANightmareEnemyActor::SetPossessedDrive(bool bDriven)
{
	bPossessedDrive = bDriven;
	if (!bDriven) { PossessedDriveSpeed = 0.0f; }
	ApplyFrozenVisual(true);
}

void ANightmareEnemyActor::ApplyFrozenVisual(bool bPauseAnims)
{
	// Possessed bodies keep ticking for animation only (Tick
	// early-outs before AI); plain freeze still stops the tick.
	SetActorTickEnabled(!bGameplayFrozen || bPossessedDrive);
	if (CharacterMesh)
	{
		CharacterMesh->bPauseAnims = bGameplayFrozen && bPauseAnims && !bPossessedDrive;
	}
	if (TouchSphere && !bDespawned)
	{
		TouchSphere->SetCollisionEnabled(bGameplayFrozen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	}
}

bool ANightmareEnemyActor::IsDebugTextEnabled() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const ANightmareDevCharacter* Player = Cast<ANightmareDevCharacter>(
		UGameplayStatics::GetPlayerPawn(const_cast<UWorld*>(World), 0));
	return Player && Player->IsTestModeHud();
}

bool ANightmareEnemyActor::TryAttackPlayer(UNightmareStaminaComponent* Stamina, ACharacter* KnockbackCharacter, float DamageMultiplier)
{
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
	{
		return false;
	}
	if (bDespawned || bGameplayFrozen || !Stamina)
	{
		return false;
	}

	// No hitting through floors: a first-floor enemy cannot touch a
	// second-floor player (2026-12-20 PIE).
	if (KnockbackCharacter && !IsTouchHeightCompatible(
		static_cast<float>(GetActorLocation().Z),
		static_cast<float>(KnockbackCharacter->GetActorLocation().Z)))
	{
		return false;
	}

	AttackAnimTime = 1.2f;
	const float EffectiveAttack = GetEffectiveAttackPower() * FMath::Max(0.0f, DamageMultiplier);
	Stamina->ApplyDelta(-EffectiveAttack);
	if (DebuffStacks > 0 && KnockbackCharacter)
	{
		// Chain: stacked hit slows the victim so following enemies
		// connect (frenzy pressure). Unstacked enemies never slow.
		if (UNightmarePlayerEffectComponent* Effects =
			KnockbackCharacter->FindComponentByClass<UNightmarePlayerEffectComponent>())
		{
			Effects->ApplySpeedEffect(DebuffHitSlowMultiplier, DebuffHitSlowSeconds);
			UE_LOG(LogTemp, Display,
				TEXT("ENEMY_DEBUFF hit slow x%.2f %.1fs stacks=%d attack=%.1f"),
				DebuffHitSlowMultiplier, DebuffHitSlowSeconds,
				DebuffStacks, EffectiveAttack);
		}
	}
	if (KnockbackCharacter && KnockbackCharacter->IsLocallyControlled())
	{
		UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::PlayerHurt);
	}

	if (KnockbackCharacter && EffectiveAttack > 0.0f)
	{
		if (ANightmareDevCharacter* Player = Cast<ANightmareDevCharacter>(KnockbackCharacter))
		{
			Player->ApplyKnockbackFrom(GetActorLocation(), KnockbackHorizontalSpeed, KnockbackUpSpeed);
			if (!Player->IsLocallyControlled() && GetWorld()
				&& GetWorld()->GetNetMode() != NM_Standalone)
			{
				Player->ClientNotifyHurt();
			}
		}
		else
		{
			NightmareItemEffectApply::ApplyHitKnockback(
				KnockbackCharacter,
				GetActorLocation(),
				KnockbackHorizontalSpeed,
				KnockbackUpSpeed);
		}
	}

	if (GEngine && IsDebugTextEnabled())
	{
		GEngine->AddOnScreenDebugMessage(
			210,
			2.0f,
			FColor::Red,
			FString::Printf(TEXT("Enemy hit! stamina -%.0f -> %.1f"), EffectiveAttack, Stamina->GetCurrentStamina()));
	}

	Despawn();
	return true;
}

bool ANightmareEnemyActor::TryTakeProjectileHit(float DamageAmount)
{
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
	{
		return false;
	}
	if (bDespawned || (bGameplayFrozen && !bPossessedDrive) || !EnemyHealth || DamageAmount <= 0.0f)
	{
		return false;
	}

	EnemyHealth->ApplyDamage(DamageAmount);
	HitReactionTime = 0.35f;
	if (SpecialState == ESpecialState::Dragging)
	{
		ReleaseDrag(true); // teammate shot breaks the tentacle grip
	}
	UNightmareSfxSubsystem::PlaySfxAtLocation(
		this, ENightmareSfx::EnemyHit, GetActorLocation());
	if (GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
	{
		MulticastHitReaction();
	}

	if (GEngine && IsDebugTextEnabled())
	{
		GEngine->AddOnScreenDebugMessage(
			211,
			1.5f,
			FColor::Yellow,
			FString::Printf(
				TEXT("Enemy shot! -%.0f HP -> %.1f"),
				DamageAmount,
				EnemyHealth->GetCurrentHealth()));
	}

	if (EnemyHealth->IsDepleted())
	{
		if (UWorld* World = GetWorld())
		{
			if (ANightmareGameState* GS = World->GetGameState<ANightmareGameState>())
			{
				GS->RecordRoundKill();
			}
		}
		Despawn();
	}

	return true;
}

void ANightmareEnemyActor::SetBehaviorRoller(UNightmareEnemyRoller* InRoller)
{
	BehaviorRoller = InRoller;
}

void ANightmareEnemyActor::SetMoveMode(ENightmareEnemyMoveMode InMode)
{
	MoveMode = InMode;
}

void ANightmareEnemyActor::SetChaseTargetLocation(const FVector& WorldLocation)
{
	ChaseTargetLocation = WorldLocation;
	bHasChaseTarget = true;
}

void ANightmareEnemyActor::SetWanderDirection(const FVector& WorldDirectionXY)
{
	FVector Dir = WorldDirectionXY;
	Dir.Z = 0.0f;
	if (!Dir.Normalize())
	{
		Dir = FVector(1.0f, 0.0f, 0.0f);
	}
	WanderDirection = Dir;
}

void ANightmareEnemyActor::SetWanderSpeedScale(float Scale)
{
	WanderSpeedScale = FMath::Clamp(Scale, 0.1f, 1.0f);
}

void ANightmareEnemyActor::SetTimeUntilRetarget(float Seconds)
{
	TimeUntilRetarget = FMath::Max(0.0f, Seconds);
}

void ANightmareEnemyActor::RetargetFromRoller(UNightmareEnemyRoller* Roller)
{
	if (!Roller)
	{
		return;
	}
	MoveMode = Roller->RollMoveMode();
	TimeUntilRetarget = Roller->RollRetargetInterval();
	if (MoveMode == ENightmareEnemyMoveMode::Wander)
	{
		SetWanderDirection(Roller->RollWanderDirection());
	}
}

void ANightmareEnemyActor::RefreshChaseTargetFromPlayer()
{
	if (!GetWorld())
	{
		return;
	}
	// Multiplayer: chase the nearest alive survivor pawn (spectators are
	// not DevCharacters, so eliminated observers are never targeted).
	APawn* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		// Dying body (death fall) is already eliminated: never
		// chase/aggro it during the pull-back.
		if (!Pawn || !Pawn->IsA<ANightmareDevCharacter>()
			|| Cast<ANightmareDevCharacter>(Pawn)->IsDeathFallActive()) { continue; }
		const float DistSq = FVector::DistSquared2D(GetActorLocation(), Pawn->GetActorLocation());
		if (DistSq < BestDistSq) { BestDistSq = DistSq; Best = Pawn; }
	}
	if (Best)
	{
		SetChaseTargetLocation(Best->GetActorLocation());
	}
}

bool ANightmareEnemyActor::IsStuckSample(float IntendedDist, float ActualDist)
{
	// Per-frame intended distance shrinks with frame rate (and enemy
	// speed): a 1cm floor made detection never fire at high FPS or
	// for slow enemies. Any real intent with near-zero result counts.
	return IntendedDist > 0.05f && ActualDist < IntendedDist * UnstuckMoveRatio;
}

FVector ANightmareEnemyActor::ComputeUnstuckDirection(const FVector& ObstacleNormal, float SideSign)
{
	FVector Normal = ObstacleNormal;
	Normal.Z = 0.0f;
	if (!Normal.Normalize())
	{
		Normal = FVector(1.0f, 0.0f, 0.0f);
	}
	const float Sign = (SideSign < 0.0f) ? -1.0f : 1.0f;
	// Tangent along the obstacle face, biased away from it so the burst
	// both slides around the corner and breaks contact.
	const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Normal) * Sign;
	FVector Dir = Tangent + Normal * 0.35f;
	Dir.Z = 0.0f;
	Dir.Normalize();
	return Dir;
}

bool ANightmareEnemyActor::IsSpecialHeldByContact() const
{
	// Capsule contact (enemy radius 40 + survivor 34 = ~74cm,
	// plus slide margin): chase intent with no net movement
	// here is the anchored body doing its job during grab
	// cooldown, not wedging -- watchdog/unstuck must not
	// teleport or sidestep it away before the next grab.
	if (!IsSpecial()) { return false; }
	float Dist = 0.0f;
	AActor* Victim = FindNearestSurvivor(Dist);
	return Victim && Dist <= 120.0f
		&& IsTouchHeightCompatible((float)GetActorLocation().Z,
			(float)Victim->GetActorLocation().Z);
}
FVector ANightmareEnemyActor::TickMovement(float DeltaSeconds)
{
	if (bDespawned || DeltaSeconds <= 0.0f || Stats.MoveSpeed <= 0.0f)
	{
		return FVector::ZeroVector;
	}

	ApplyLocomotionHeight();

	const bool bWalk = (LocomotionType == ENightmareEnemyLocomotionType::Walk);
	if (bWalk)
	{
		UnstuckCooldownRemaining = FMath::Max(0.0f, UnstuckCooldownRemaining - DeltaSeconds);
	}

	FVector Direction = FVector::ZeroVector;
	if (ANightmarePickupActor* DebuffTarget = DebuffTargetPickup.Get())
	{
		FVector ToTarget = DebuffTarget->GetActorLocation() - GetActorLocation();
		ToTarget.Z = 0.0f;
		if (!ToTarget.Normalize())
		{
			return FVector::ZeroVector;
		}
		Direction = ToTarget;
	}
	else if (MoveMode == ENightmareEnemyMoveMode::Chase && bHasChaseTarget)
	{
		FVector ToTarget = ChaseTargetLocation - GetActorLocation();
		ToTarget.Z = 0.0f;
		if (!ToTarget.Normalize())
		{
			return FVector::ZeroVector;
		}
		Direction = ToTarget;
	}
	else
	{
		Direction = WanderDirection;
	}

	// Separation: neighbours push apart so a cluster wedged in a
	// corner (water tower, 2026-12-28 PIE) spreads instead of
	// mutually blocking. Blended, chase intent still dominates.
	{
		const FVector Separation = ComputeSeparationSteering();
		if (!Separation.IsNearlyZero() && !Direction.IsNearlyZero())
		{
			FVector Blended = Direction + Separation * SeparationWeight;
			Blended.Z = 0.0f;
			if (Blended.Normalize())
			{
				Direction = Blended;
			}
		}
	}

	// Unstuck burst overrides steering briefly (Walk only). The burst
	// direction was fixed at trigger time from the obstacle normal.
	if (bWalk && UnstuckBurstRemaining > 0.0f)
	{
		UnstuckBurstRemaining = FMath::Max(0.0f, UnstuckBurstRemaining - DeltaSeconds);
		Direction = UnstuckDirection;
	}

	if (!Direction.IsNearlyZero())
	{
		const FRotator DesiredYaw(0.0f, Direction.Rotation().Yaw, 0.0f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), DesiredYaw, DeltaSeconds, 6.0f));
	}
	const FVector Delta = Direction * (GetEffectiveMoveSpeed() * DeltaSeconds);
	const FVector Before = GetActorLocation();

	FHitResult Hit;
	AddActorWorldOffset(Delta, true, &Hit);
	if (Hit.bStartPenetrating)
	{
		const float Push = Hit.PenetrationDepth + 4.0f;
		AddActorWorldOffset(Hit.Normal * Push, false);
		AddActorWorldOffset(Delta, true, &Hit);
	}
	else if (Hit.bBlockingHit)
	{
		const FVector Slide = FVector::VectorPlaneProject(Delta * (1.0f - Hit.Time), Hit.ImpactNormal);
		if (!Slide.IsNearlyZero())
		{
			AddActorWorldOffset(Slide, true);
		}
	}
	if (Hit.bBlockingHit)
	{
		LastObstacleNormal = Hit.ImpactNormal;
	}

	ApplyLocomotionHeight();
	const FVector ActualDelta = GetActorLocation() - Before;

	// Stuck detection (Walk only, not during a burst): intended motion
	// that mostly did not happen, sustained, means wedged. Trigger a
	// tangent sidestep burst; alternate side so a corner that defeats
	// one direction gets tried from the other next time.
	if (bWalk && UnstuckBurstRemaining <= 0.0f && !IsSpecialHeldByContact())
	{
		const float IntendedDist = FVector(Delta.X, Delta.Y, 0.0f).Size();
		const float ActualDist = FVector(ActualDelta.X, ActualDelta.Y, 0.0f).Size();
		if (IsStuckSample(IntendedDist, ActualDist))
		{
			StuckAccumSeconds += DeltaSeconds;
			if (StuckAccumSeconds >= UnstuckDetectSeconds
				&& UnstuckCooldownRemaining <= 0.0f)
			{
				UnstuckDirection = ComputeUnstuckDirection(LastObstacleNormal, UnstuckSideSign);
				UE_LOG(LogTemp, Display,
					TEXT("ENEMY_UNSTUCK trigger side=%.0f normal=(%.2f,%.2f) dir=(%.2f,%.2f) loc=(%.0f,%.0f)"),
					UnstuckSideSign, LastObstacleNormal.X, LastObstacleNormal.Y,
					UnstuckDirection.X, UnstuckDirection.Y,
					GetActorLocation().X, GetActorLocation().Y);
				UnstuckSideSign = -UnstuckSideSign;
				UnstuckBurstRemaining = UnstuckBurstSeconds;
				UnstuckCooldownRemaining = UnstuckBurstSeconds + UnstuckCooldownSeconds;
				StuckAccumSeconds = 0.0f;
			}
		}
		else
		{
			StuckAccumSeconds = 0.0f;
		}
	}

	// Net-displacement watchdog (all locomotion): sidesteps that
	// never free the enemy (fence/boundary piles) escalate to a
	// teleport back inside the play area. Out-of-bounds recovers
	// immediately. Possessed/special-busy bodies never reach here
	// (TickMovement is AI-only), so no false positives on drags.
	if (HasAuthority() && !bGameplayFrozen && IsSpecialHeldByContact())
	{
		// Held by capsule contact during grab cooldown: intended
		// chase with ~no net movement is the design, not wedged.
		// Without this the 5s watchdog teleported the special
		// away before the 6s grab cooldown expired (acceptance
		// SPECIAL_RECLOSE regrab never fired).
		StuckWatchAnchor = GetActorLocation();
		StuckWatchTime = 0.0f;
		StuckWatchIntended = 0.0f;
		bStuckWatchInit = true;
	}
	else if (HasAuthority() && !bGameplayFrozen)
	{
		const FVector Loc = GetActorLocation();
		namespace Layout = NightmareSceneLayout;
		const bool bOutside = Loc.X < -Layout::PlayHalfExtentX
			|| Loc.X > Layout::PlayHalfExtentX
			|| Loc.Y < Layout::PlayMinY || Loc.Y > Layout::PlayMaxY;
		if (bOutside)
		{
			RecoverFromStuck(TEXT("outside-bounds"));
		}
		else
		{
			if (!bStuckWatchInit)
			{
				bStuckWatchInit = true;
				StuckWatchAnchor = Loc;
			}
			StuckWatchTime += DeltaSeconds;
			if (FVector(Delta.X, Delta.Y, 0.0f).Size() > 0.05f)
			{
				StuckWatchIntended += DeltaSeconds;
			}
			if (StuckWatchTime >= 5.0f)
			{
				const float Net = FVector::Dist2D(Loc, StuckWatchAnchor);
				if (ShouldRecoverFromStuck(Net, StuckWatchIntended, StuckWatchTime))
				{
					RecoverFromStuck(TEXT("net-displacement"));
				}
				else
				{
					StuckWatchAnchor = Loc;
					StuckWatchTime = 0.0f;
					StuckWatchIntended = 0.0f;
				}
			}
		}
	}
	return ActualDelta;
}

void ANightmareEnemyActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	LastDeltaSeconds = DeltaSeconds;
	if (bDespawned)
	{
		return;
	}

	if (bPossessedDrive)
	{
		// AI stays frozen, observer drives by actor offset; a
		// possessed special still runs its leap/drag state machine
		// (charge timing, arc, tentacle) on authority.
		if (HasAuthority() && IsSpecial())
		{
			TickSpecial(DeltaSeconds);
			UpdateTentacleVisual();
			UpdateLandingMarker();
		}
		if (bSkeletalVisual) { UpdateSkeletalAnimation(DeltaSeconds); }
		return;
	}
	if (bSkeletalVisual && !bGameplayFrozen)
	{
		HitReactionTime = FMath::Max(0.0f, HitReactionTime - DeltaSeconds);
		UpdateSkeletalAnimation(DeltaSeconds);
	}
	else if (GrayboxMesh && !bGameplayFrozen)
	{
		// Static-mesh fallback only: procedural bob/sway (no skeleton).
		const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		const float Phase = T * 7.0f + GetActorLocation().X * 0.01f;
		HitReactionTime = FMath::Max(0.0f, HitReactionTime - DeltaSeconds);
		const float HitAlpha = HitReactionTime / 0.35f;
		const float Recoil = FMath::Sin(HitAlpha * PI) * 18.0f;
		GrayboxMesh->SetRelativeLocation(FVector(-Recoil, 0, 18 + FMath::Sin(Phase) * 12.0f + Recoil * 0.3f));
		GrayboxMesh->SetRelativeRotation(FRotator(8 + FMath::Sin(Phase * 0.5f) * 10.0f - Recoil * 0.8f, 90, 3 + FMath::Sin(Phase * 0.5f) * 12.0f + Recoil * 0.5f));
	}
	UpdateTentacleVisual();
	UpdateLandingMarker();
	if (!HasAuthority()) { return; } // Host simulates AI/movement; clients replicate.
	if (IsSpecial() && !bGameplayFrozen && !bPossessedDrive)
	{
		TickSpecial(DeltaSeconds);
		if (SpecialState != ESpecialState::None)
		{
			UpdateTentacleVisual();
			return; // leap/drag/recovery own movement this tick
		}
	}
	const bool bAggro = UpdateAggroPriority();
	if (!bAggro)
	{
		UpdateDebuffSeeking(DeltaSeconds);
	}
	TimeUntilRetarget -= DeltaSeconds;
	if (bAggro)
	{
		// Player seen: no wander roll, keep chasing.
	}
	else if (TimeUntilRetarget <= 0.0f)
	{
		RefreshChaseTargetFromPlayer();
		if (BehaviorRoller)
		{
			RetargetFromRoller(BehaviorRoller);
		}
		else
		{
			MoveMode = ENightmareEnemyMoveMode::Chase;
			TimeUntilRetarget = 2.0f;
		}
	}
	else if (MoveMode == ENightmareEnemyMoveMode::Chase)
	{
		RefreshChaseTargetFromPlayer();
	}

	TickMovement(DeltaSeconds);

	if (GetWorld() && EnemyHealth && IsDebugTextEnabled())
	{
		const TCHAR* LocoLabel = (LocomotionType == ENightmareEnemyLocomotionType::Hover)
			? TEXT("HOVER")
			: TEXT("WALK");
		const TCHAR* ModeLabel = (MoveMode == ENightmareEnemyMoveMode::Chase)
			? TEXT("CHASE")
			: TEXT("WANDER");
		const FString Label = FString::Printf(
			TEXT("%s %s HP%.0f/%.0f"),
			LocoLabel,
			ModeLabel,
			EnemyHealth->GetCurrentHealth(),
			EnemyHealth->GetMaxHealth());
		const FColor Color = (LocomotionType == ENightmareEnemyLocomotionType::Hover)
			? FColor::Cyan
			: FColor::Orange;
		DrawDebugString(GetWorld(), GetActorLocation() + FVector(0.0f, 0.0f, 120.0f), Label, nullptr, Color, 0.0f, true);
	}
}

void ANightmareEnemyActor::OnTouchBeginOverlap(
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

	if (bDespawned || !OtherActor || !HasAuthority())
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character)
	{
		return;
	}
	if (IsSpecial())
	{
		// Special never suicide-touches: contact range is grab range.
		if (SpecialState == ESpecialState::None
			&& Character->IsA<ANightmareDevCharacter>())
		{
			if (GrabCooldown <= 0.0f)
			{
				ForceSpecialGrabForTest(Character);
			}
			// Grab cooldown: contact collision holds it here.
		}
		return;
	}

	UNightmareStaminaComponent* Stamina = Character->FindComponentByClass<UNightmareStaminaComponent>();
	TryAttackPlayer(Stamina, Character);
}

ANightmareEnemyActor::EEnemyAnim ANightmareEnemyActor::SelectEnemyAnim(
	float DistanceToPlayer, float MoveSpeed, bool bAttacking, bool bHover)
{
	if (bAttacking)
	{
		return EEnemyAnim::Attack;
	}
	if (bHover)
	{
		// Prone Drag swim at every range, even at rest (slowed in
		// UpdateSkeletalAnimation) and even inside Walk's Reach range:
		// swapping to Reach up close made Hover play Walk's clip exactly
		// where the fog clears enough to tell them apart (2026-12-21).
		return EEnemyAnim::Drag;
	}
	if (DistanceToPlayer < 260.0f)
	{
		return EEnemyAnim::Reach;
	}
	if (MoveSpeed > 5.0f)
	{
		return EEnemyAnim::Shamble;
	}
	return EEnemyAnim::Idle;
}

FString ANightmareEnemyActor::GetCurrentAnimName() const
{
	return CurrentAnim ? CurrentAnim->GetName() : FString(TEXT("<none>"));
}

void ANightmareEnemyActor::UpdateSkeletalAnimation(float DeltaSeconds)
{
	if (!CharacterMesh)
	{
		return;
	}
	AttackCooldown = FMath::Max(0.0f, AttackCooldown - DeltaSeconds);
	AttackAnimTime = FMath::Max(0.0f, AttackAnimTime - DeltaSeconds);

	float Distance = 1.0e9f;
	if (bPossessedDrive)
	{
		// No chase target while possessed: distance stays huge so
		// reach/attack clips never trigger; speed below comes from
		// the observer drive input.
	}
	else if (AnimPreviewDistance >= 0.0f)
	{
		Distance = AnimPreviewDistance;
	}
	else if (bHasChaseTarget)
	{
		Distance = FVector::Dist2D(GetActorLocation(), ChaseTargetLocation);
	}

	const bool bHover = (LocomotionType == ENightmareEnemyLocomotionType::Hover);
	// Mesh transform on top of the skeletal pose, from the per-locomotion
	// origin (prone Hover is recentered): small hit recoil for both, plus
	// a Hover-only swim bob/sway. The vertical undulation is the motion
	// cue that survives head-on foreshortening in fog, where Walk instead
	// stays planted at a fixed height. Applied before the attack early
	// returns so the body never freezes mid-bob during a swipe.
	const float HitAlpha = HitReactionTime / 0.35f;
	const float Recoil = FMath::Sin(HitAlpha * PI) * 14.0f;
	FVector MeshLocation = MeshBaseLocation + FVector(-Recoil, 0.0f, 0.0f);
	if (bHover)
	{
		const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		// Per-enemy phase from spawn position so a pack does not bob in
		// lockstep.
		const float Phase = T * 2.4f
			+ static_cast<float>(GetActorLocation().X) * 0.013f
			+ static_cast<float>(GetActorLocation().Y) * 0.007f;
		MeshLocation.Z += FMath::Sin(Phase) * 11.0f;
		const FQuat Sway(FVector::RightVector,
			FMath::DegreesToRadians(FMath::Sin(Phase) * 7.0f));
		CharacterMesh->SetRelativeRotation((Sway * MeshBaseRotation.Quaternion()).Rotator());
	}
	else
	{
		CharacterMesh->SetRelativeRotation(MeshBaseRotation);
	}
	CharacterMesh->SetRelativeLocation(MeshLocation);

	// Swipe when in striking range, before the touch overlap despawns us.
	if (Distance < 170.0f && AttackCooldown <= 0.0f && AttackAnimTime <= 0.0f)
	{
		AttackAnimTime = 1.2f;
		AttackCooldown = 1.8f;
		UNightmareSfxSubsystem::PlaySfxAtLocation(
			this, ENightmareSfx::EnemyGrowl, GetActorLocation());
		UAnimSequence* Current = CurrentAnim;
		NightmareSkeletalAnim::PlayOnce(CharacterMesh, AnimAttack, 1.15f, Current);
		CurrentAnim = Current;
		return;
	}
	if (AttackAnimTime > 0.0f)
	{
		return; // let the swipe finish
	}

	const float Speed = bPossessedDrive ? PossessedDriveSpeed : GetEffectiveMoveSpeed();
	UAnimSequence* Clip = AnimIdle;
	float PlayRate = 1.0f;
	switch (SelectEnemyAnim(Distance, Speed, false, bHover))
	{
	case EEnemyAnim::Reach:
		Clip = AnimReach;
		PlayRate = 1.1f;
		break;
	case EEnemyAnim::Drag:
		Clip = AnimDrag;
		// Frantic prone crawl while moving; slow drag in place at rest.
		PlayRate = (Speed > 5.0f) ? FMath::Clamp(Speed / 150.0f, 0.8f, 2.0f) : 0.45f;
		break;
	case EEnemyAnim::Shamble:
		Clip = AnimShamble;
		PlayRate = FMath::Clamp(Speed / 170.0f, 0.7f, 1.9f);
		break;
	default:
		break;
	}
	UAnimSequence* Current = CurrentAnim;
	NightmareSkeletalAnim::PlayLoopIfChanged(CharacterMesh, Clip, PlayRate, Current);
	CurrentAnim = Current;
}
