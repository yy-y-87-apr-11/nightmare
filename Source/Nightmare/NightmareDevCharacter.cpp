// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareDevCharacter.h"
#include "EngineUtils.h"
#include "NightmareSpectatorPawn.h"
#include "NightmareEnemyActor.h"
#include "Net/UnrealNetwork.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "NightmareDevGameMode.h"
#include "NightmareEnemySpawner.h"
#include "NightmareFlowGameMode.h"
#include "NightmareFlowPlayerController.h"
#include "NightmareGameState.h"
#include "NightmareHudLayout.h"
#include "NightmareHudWidget.h"
#include "NightmareItemPresentation.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemEffectApply.h"
#include "NightmareItemInstance.h"
#include "NightmareMatchComponent.h"
#include "NightmarePickupActor.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareProjectileActor.h"
#include "NightmareAmmoComponent.h"
#include "NightmareGrenadeActor.h"
#include "NightmareCompanionActor.h"
#include "NightmareSceneLayout.h"
#include "NightmareDestructibleCrate.h"
#include "NightmareSfxSubsystem.h"
#include "NightmareSkeletalAnim.h"
#include "NightmareSpawnScheduler.h"
#include "NightmareStaminaComponent.h"
#include "NightmareWeaponComponent.h"
#include "UObject/ConstructorHelpers.h"

ANightmareDevCharacter::ANightmareDevCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	CollectRadius = 200.0f;
	bInvertLookY = false;
	SelectedInventorySlot = 0;
	bTestModeHud = false;
	ProjectileClass = ANightmareProjectileActor::StaticClass();
	ProjectileSpeed = 6000.0f;
	ProjectileDamage = 5.0f;
	ProjectileTrajectory = ENightmareProjectileTrajectory::StraightLine;
	ProjectileHalfExtents = FVector(40.0f, 8.0f, 8.0f);
	ProjectileSpawnForwardOffset = 120.0f;
	CameraViewMode = ENightmareCameraViewMode::ThirdPerson;
	CameraShoulder = ENightmareCameraShoulder::Right;
	ThirdPersonArmLength = 400.0f;
	ThirdPersonSocketOffset = FVector(0.0f, 70.0f, 55.0f);
	FirstPersonEyeOffset = FVector(12.0f, 0.0f, 64.0f);

	// Facing contract (2026-12-23, both camera views): the body
	// always faces the mouse/camera aim yaw, never the WASD
	// movement direction, so strafing/backpedalling cannot put
	// the torso across the bullet path. PlayerController drives
	// actor yaw from control rotation every tick (FaceRotation),
	// on the ground, airborne, and while rolling; movement input
	// only translates. Pitch/roll stay off so aiming up/down
	// does not tilt the body. ApplyCameraView() below re-applies
	// the same pair from the view pose, keeping one source of
	// truth if a future view ever needs different facing.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	// RotationRate only steers orient-to-movement / desired-
	// rotation turns, both off now; kept as the documented turn
	// speed if either is ever re-enabled.
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 700.0f;
	GetCharacterMovement()->AirControl = 0.35f;
	// Pilot crates: walking into a physics crate shoves it.
	GetCharacterMovement()->bEnablePhysicsInteraction = true;
	GetCharacterMovement()->PushForceFactor = 7.0f;
	GetCapsuleComponent()->SetNotifyRigidBodyCollision(true);

	GetCapsuleComponent()->SetGenerateOverlapEvents(true);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->bUsePawnControlRotation = true;
	// Slight follow looseness (2026-12-25 PIE: locked too stable).
	// Rollback: bEnableCameraLag=false, bEnableCameraRotationLag=false
	// (UE defaults; speeds below then inert).
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 8.0f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 12.0f;
	CameraBoom->CameraLagMaxDistance = 60.0f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	GrayboxBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxBody"));
	GrayboxBody->SetupAttachment(GetCapsuleComponent());
	GrayboxBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxBody->SetRelativeLocation(FVector(0.0f, 0.0f, -20.0f));
	GrayboxBody->SetRelativeScale3D(FVector(0.55f, 0.35f, 0.9f));
	if (CubeMesh.Succeeded())
	{
		GrayboxBody->SetStaticMesh(CubeMesh.Object);
	}

	GrayboxHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxHead"));
	GrayboxHead->SetupAttachment(GrayboxBody);
	GrayboxHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxHead->SetRelativeLocation(FVector(0.0f, 0.0f, 70.0f));
	GrayboxHead->SetRelativeScale3D(FVector(0.55f, 0.55f, 0.55f));
	if (CubeMesh.Succeeded())
	{
		GrayboxHead->SetStaticMesh(CubeMesh.Object);
	}

	// Skeletal visual: realistic MakeHuman survivor (CC0, 53-bone rig,
	// photo-textured shirt/jeans/shoes; Idle/Walk/Run clips, Walk is CMU
	// mocap). Replaces the cartoon Quaternius Lis. The GLB imports as
	// three skinned meshes on one skeleton: body is the leader, clothing
	// and shoes follow its pose. Capsule collision and movement are
	// unchanged; all visual components are NoCollision.
	SurvivorClothingMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SurvivorClothingMesh"));
	SurvivorClothingMesh->SetupAttachment(GetCapsuleComponent());
	SurvivorClothingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SurvivorClothingMesh->SetVisibility(false);
	SurvivorShoesMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SurvivorShoesMesh"));
	SurvivorShoesMesh->SetupAttachment(GetCapsuleComponent());
	SurvivorShoesMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SurvivorShoesMesh->SetVisibility(false);
	{
		const TCHAR* Base = TEXT("/Game/Art/Characters/survivor_suited/survivor_suited/SkeletalMeshes/");
		USkeletalMesh* BodyAsset = LoadObject<USkeletalMesh>(nullptr,
			*(FString(Base) + TEXT("Human.Human")));
		USkeletalMesh* ClothingAsset = LoadObject<USkeletalMesh>(nullptr,
			*(FString(Base) + TEXT("Human_male_casualsuit01.Human_male_casualsuit01")));
		USkeletalMesh* ShoesAsset = LoadObject<USkeletalMesh>(nullptr,
			*(FString(Base) + TEXT("Human_shoes01.Human_shoes01")));
		AnimIdle = NightmareSkeletalAnim::LoadAnim(*(FString(Base) + TEXT("survivor_suitedIdle.survivor_suitedIdle")));
		AnimWalk = NightmareSkeletalAnim::LoadAnim(*(FString(Base) + TEXT("survivor_suitedWalk.survivor_suitedWalk")));
		AnimAim = NightmareSkeletalAnim::LoadAnim(*(FString(Base) + TEXT("survivor_suitedAim.survivor_suitedAim")));
		AnimAimWalk = NightmareSkeletalAnim::LoadAnim(*(FString(Base) + TEXT("survivor_suitedAimWalk.survivor_suitedAimWalk")));
		AnimRun = NightmareSkeletalAnim::LoadAnim(*(FString(Base) + TEXT("survivor_suitedRun.survivor_suitedRun")));
		AnimRoll = NightmareSkeletalAnim::LoadAnim(*(FString(Base) + TEXT("survivor_suitedRollTuck.survivor_suitedRollTuck")));
		// Procedural jump clip (Scripts/add_jump_clip.py); nullptr
		// until the GLB is re-imported, airborne then falls back to Aim.
		AnimJump = NightmareSkeletalAnim::LoadAnim(*(FString(Base) + TEXT("survivor_suitedJump.survivor_suitedJump")));
		// GASP 8-way set (batch 3): Epic sample content retargeted
		// onto Human_Skeleton with the Aim upper body baked in,
		// agent-clone local only (gitignored, never in the public
		// repo). LoadAnim returns nullptr on a fresh clone and every
		// selection branch falls back to the legacy clips above.
		{
			const TCHAR* GaspBase = TEXT("/Game/Art/Characters/GASPPrototype/RetargetedSurvivorAim/");
			const TCHAR* DirNames[8] = {TEXT("F"), TEXT("FL"), TEXT("FR"),
				TEXT("LL"), TEXT("RR"), TEXT("BL"), TEXT("BR"), TEXT("B")};
			int32 LoadedGait = 0;
			for (int32 Index = 0; Index < 8; ++Index)
			{
				const FString WalkName = FString::Printf(
					TEXT("SVA_M_Neutral_Walk_Loop_%s"), DirNames[Index]);
				const FString RunName = FString::Printf(
					TEXT("SVA_M_Neutral_Run_Loop_%s"), DirNames[Index]);
				AnimGaspWalk[Index] = NightmareSkeletalAnim::LoadAnim(
					*(FString(GaspBase) + WalkName + TEXT(".") + WalkName));
				AnimGaspRun[Index] = NightmareSkeletalAnim::LoadAnim(
					*(FString(GaspBase) + RunName + TEXT(".") + RunName));
				LoadedGait += (AnimGaspWalk[Index] ? 1 : 0)
					+ (AnimGaspRun[Index] ? 1 : 0);
			}
			auto LoadGasp = [GaspBase](const TCHAR* Name)
			{
				return NightmareSkeletalAnim::LoadAnim(
					*(FString(GaspBase) + Name + TEXT(".") + Name));
			};
			AnimGaspIdle = LoadGasp(TEXT("SVA_M_Neutral_Stand_Idle_Loop"));
			AnimGaspCrouchIdle = LoadGasp(TEXT("SVA_M_Neutral_Crouch_Idle_Loop"));
			AnimGaspFall = LoadGasp(TEXT("SVA_M_Neutral_Jump_Loop_Fall"));
			AnimGaspLand = LoadGasp(TEXT("SVA_M_Neutral_Jump_F_Land_Stand_Light_Lfoot"));
			bGaspAvailable = LoadedGait == 16;
		}
		// Death fall: MC Sample InjuredBelly DropToFloor retargeted
		// onto Human_Skeleton (agent-clone local, gitignored;
		// Scripts/retarget_mc_death_clips.py). Neither GASP nor MC
		// ships a death clip; DropToFloor (clutch belly, sink to
		// the floor, end prone) is the closest existing clip.
		AnimDeathFall = NightmareSkeletalAnim::LoadAnim(
			TEXT("/Game/Art/Characters/MCDeathRetargeted/SVM_am_InjuredBelly_DropToFloor.SVM_am_InjuredBelly_DropToFloor"));
		if (BodyAsset && ClothingAsset && ShoesAsset && AnimIdle && AnimWalk && AnimRun)
		{
			bSkeletalVisual = true;
			USkeletalMeshComponent* BodyMesh = GetMesh();
			BodyMesh->SetSkeletalMesh(BodyAsset);
			BodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			BodyMesh->SetVisibility(true);
			// Capsule half-height is 88cm; the model is ~193cm tall, so
			// 0.93 scale puts a ~180cm survivor's feet at -88.
			BodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
			BodyMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
			BodyMesh->SetRelativeScale3D(FVector(0.93f));
			// Mild warm desaturation under the L4D2 grade; keep the photo
			// textures readable (no cartoon-style dark tint).
			NightmareSkeletalAnim::ApplyTint(BodyMesh, FLinearColor(1.05f, 0.98f, 0.88f));
			for (auto [Follower, Asset] : {TPair<USkeletalMeshComponent*, USkeletalMesh*>{SurvivorClothingMesh, ClothingAsset},
										   TPair<USkeletalMeshComponent*, USkeletalMesh*>{SurvivorShoesMesh, ShoesAsset}})
			{
				Follower->SetSkeletalMesh(Asset);
				Follower->SetRelativeLocation(BodyMesh->GetRelativeLocation());
				Follower->SetRelativeRotation(BodyMesh->GetRelativeRotation());
				Follower->SetRelativeScale3D(BodyMesh->GetRelativeScale3D());
				Follower->SetLeaderPoseComponent(BodyMesh);
				Follower->SetVisibility(true);
				NightmareSkeletalAnim::ApplyTint(Follower, FLinearColor(1.05f, 0.98f, 0.88f));
			}
			GrayboxBody->SetVisibility(false);
			GrayboxHead->SetVisibility(false);
		}
		else if (UStaticMesh* RM = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Characters/post_apocalyptic_survivor/post-apocalyptic-survivor/StaticMeshes/post-apocalyptic-survivor.post-apocalyptic-survivor")))
		{
			// Fallback only: Mint static survivor (no skeleton) if the
			// skeletal assets have not been imported in this clone.
			GrayboxBody->SetStaticMesh(RM);
			GrayboxBody->SetVisibility(true);
			GrayboxBody->SetRelativeLocation(FVector(0, 0, 2));
			GrayboxBody->SetRelativeRotation(FRotator(0, -90, 0));
			GrayboxBody->SetRelativeScale3D(FVector(0.95f));
			GrayboxHead->SetVisibility(false);
			GetMesh()->SetVisibility(false);
		}
	}

	Stamina = CreateDefaultSubobject<UNightmareStaminaComponent>(TEXT("NightmareStamina"));
	Inventory = CreateDefaultSubobject<UNightmareInventoryComponent>(TEXT("NightmareInventory"));
	Match = CreateDefaultSubobject<UNightmareMatchComponent>(TEXT("NightmareMatch"));
	PlayerEffects = CreateDefaultSubobject<UNightmarePlayerEffectComponent>(TEXT("NightmarePlayerEffects"));
	Ammo = CreateDefaultSubobject<UNightmareAmmoComponent>(TEXT("NightmareAmmo"));
	Weapon = CreateDefaultSubobject<UNightmareWeaponComponent>(TEXT("NightmareWeapon"));

	ApplyCameraView();
}

ANightmareDevCharacter::ELocomotionAnim ANightmareDevCharacter::SelectLocomotionAnim(
	float Speed2D, bool bAirborne)
{
	return SelectLocomotionAnim(Speed2D, bAirborne, false, false);
}

ANightmareDevCharacter::ELocomotionAnim ANightmareDevCharacter::SelectLocomotionAnim(
	float Speed2D, bool bAirborne, bool bRolling, bool bLanding)
{
	// Priority: Roll > Jump (airborne + landing tail) > ground gait.
	if (bRolling)
	{
		return ELocomotionAnim::Roll;
	}
	if (bAirborne || bLanding)
	{
		return ELocomotionAnim::Jump;
	}
	if (Speed2D < 20.0f)
	{
		return ELocomotionAnim::Idle;
	}
	if (Speed2D < 320.0f)
	{
		return ELocomotionAnim::Walk;
	}
	return ELocomotionAnim::Run;
}

ANightmareDevCharacter::EGaspDirection
ANightmareDevCharacter::SelectGaspDirection(float LocalForward,
	float LocalRight, EGaspDirection Previous)
{
	// Angle from actor forward, positive toward actor right.
	// Sectors are 45 degrees wide centered on F/FR/RR/BR/B/BL/LL/FL.
	const float AngleDeg = FMath::RadiansToDegrees(
		FMath::Atan2(LocalRight, LocalForward));
	auto SectorCenter = [](EGaspDirection Dir) -> float
	{
		switch (Dir)
		{
		case EGaspDirection::F: return 0.0f;
		case EGaspDirection::FR: return 45.0f;
		case EGaspDirection::RR: return 90.0f;
		case EGaspDirection::BR: return 135.0f;
		case EGaspDirection::B: return 180.0f;
		case EGaspDirection::BL: return -135.0f;
		case EGaspDirection::LL: return -90.0f;
		case EGaspDirection::FL: return -45.0f;
		}
		return 0.0f;
	};
	// Hysteresis: keep the current sector until the velocity angle
	// is clearly inside a neighbour (30 > 22.5 half-sector), so
	// diagonal boundary movement does not restart clips per tick.
	const float DeltaFromPrevious = FMath::Abs(FMath::FindDeltaAngleDegrees(
		SectorCenter(Previous), AngleDeg));
	if (DeltaFromPrevious <= 30.0f)
	{
		return Previous;
	}
	const int32 Sector = FMath::RoundToInt(AngleDeg / 45.0f);
	switch (((Sector % 8) + 8) % 8)
	{
	case 0: return EGaspDirection::F;
	case 1: return EGaspDirection::FR;
	case 2: return EGaspDirection::RR;
	case 3: return EGaspDirection::BR;
	case 4: return EGaspDirection::B;
	case 5: return EGaspDirection::BL;
	case 6: return EGaspDirection::LL;
	default: return EGaspDirection::FL;
	}
}

float ANightmareDevCharacter::GaspClipSpeed(bool bRun, EGaspDirection Direction)
{
	// Measured 2026-12-24 by sampling root travel of the retargeted
	// clips (Scripts/gasp_batch3_probe5.py): forward-biased gaits
	// are fastest, backpedal slowest, matching the source mocap.
	// Index order: F, FL, FR, LL, RR, BL, BR, B.
	static constexpr float WalkSpeeds[8] = {
		226.5f, 226.5f, 226.5f, 203.9f, 203.9f, 169.9f, 169.9f, 169.9f};
	static constexpr float RunSpeeds[8] = {
		566.3f, 566.3f, 566.3f, 396.4f, 396.4f, 339.7f, 339.7f, 339.7f};
	const int32 Index = FMath::Clamp(static_cast<int32>(Direction), 0, 7);
	return bRun ? RunSpeeds[Index] : WalkSpeeds[Index];
}

float ANightmareDevCharacter::ComputeGaspPlayRate(float Speed2D, bool bRun,
	EGaspDirection Direction)
{
	// CMC speed is direction-independent (600 cm/s baseline), so
	// backpedal/strafe run clips play faster than authored; the
	// clamp keeps leg cadence sane at the cost of some foot slide
	// rather than frantic legs. PIE feel still to be judged.
	return FMath::Clamp(Speed2D / GaspClipSpeed(bRun, Direction),
		0.55f, 1.8f);
}

float ANightmareDevCharacter::ComputeJumpClipTime(float VerticalVelocity, float JumpZVelocity)
{
	const float Denominator = JumpZVelocity > 1.0f ? JumpZVelocity : 700.0f;
	const float Normalized = FMath::Clamp(VerticalVelocity / Denominator, -1.0f, 1.0f);
	return (1.0f - Normalized) * 0.5f * JumpClipTouchdownTime;
}

float ANightmareDevCharacter::ComputeLandClipTime(float LandElapsed, float InLandDuration)
{
	const float Alpha = FMath::Clamp(
		LandElapsed / FMath::Max(InLandDuration, 0.01f), 0.0f, 1.0f);
	return JumpClipTouchdownTime + Alpha * (JumpClipEndTime - JumpClipTouchdownTime);
}

float ANightmareDevCharacter::ComputeLandDuration(float ImpactSpeed)
{
	// Soft hop absorbs fast; a full-height fall takes longer to
	// cushion and recover. Absorption peak sits mid-tail either way.
	const float Alpha = FMath::Clamp((ImpactSpeed - 300.0f) / 600.0f, 0.0f, 1.0f);
	return FMath::Lerp(0.20f, 0.34f, Alpha);
}

bool ANightmareDevCharacter::IsLanding() const
{
	if (LandStartTime < 0.0f || !GetWorld())
	{
		return false;
	}
	if (GetCharacterMovement() && GetCharacterMovement()->IsFalling())
	{
		return false;
	}
	return GetWorld()->GetTimeSeconds() - LandStartTime < LandDuration;
}

FString ANightmareDevCharacter::GetCurrentAnimName() const
{
	return CurrentAnim ? CurrentAnim->GetName() : FString(TEXT("<none>"));
}

float ANightmareDevCharacter::ComputeDeathArmLength(float Alpha, float StartArmLength)
{
	const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);
	const float Smooth = A * A * (3.0f - 2.0f * A);
	const float End = FMath::Max(StartArmLength, DeathCameraEndArmLength);
	return FMath::Lerp(StartArmLength, End, Smooth);
}

float ANightmareDevCharacter::ComputeDeathCameraPitch(float Alpha, float StartPitch)
{
	const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);
	const float Smooth = A * A * (3.0f - 2.0f * A);
	return FMath::Lerp(StartPitch, DeathCameraEndPitch, Smooth);
}

FString ANightmareDevCharacter::GetDeathClipName() const
{
	if (AnimDeathFall) { return AnimDeathFall->GetName(); }
	if (AnimGaspLand) { return AnimGaspLand->GetName() + TEXT(" (fallback)"); }
	return TEXT("<none>");
}

bool ANightmareDevCharacter::BeginDeathFall()
{
	// Borrowed companion body: never the player death fall. Its
	// death is owned by GameMode TickPossessedBodies, which
	// returns the observer straight to the spectator pawn.
	if (bPossessedBody || bDying || bDeathCorpse)
	{
		return false;
	}
	bDying = true;
	StartDeathPresentation();
	UE_LOG(LogTemp, Display,
		TEXT("DEATHFALL start clip=%s fallback=%d duration=%.2f loc=%s"),
		*GetDeathClipName(), AnimDeathFall ? 0 : 1, DeathFallDuration,
		*GetActorLocation().ToCompactString());
	return true;
}

void ANightmareDevCharacter::OnRep_Dying()
{
	if (bDying && !bDeathPresentationStarted)
	{
		StartDeathPresentation();
	}
}

void ANightmareDevCharacter::StartDeathPresentation()
{
	bDeathPresentationStarted = true;
	DeathElapsed = 0.0f;
	RollUntilTime = -1.0f;
	if (Weapon) { Weapon->SetPartsVisible(false); }
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		// Died mid-air: keep falling to the ground first; Tick
		// disables movement once grounded. On the ground the
		// collapse owns the body from this frame.
		if (Movement->IsMovingOnGround())
		{
			Movement->DisableMovement();
		}
	}
	// Camera lock + pull-back start pose (local owner only; the
	// boom is a local visual, simulated proxies just play the
	// collapse clip). First person pulls out to third person so
	// the fall is actually seen.
	if (IsLocallyControlled())
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->SetIgnoreMoveInput(true);
			PC->SetIgnoreLookInput(true);
			const FRotator Control = PC->GetControlRotation();
			DeathLockedYaw = Control.Yaw;
			DeathStartPitch = Control.Pitch;
		}
		if (CameraBoom)
		{
			DeathStartArmLength = CameraBoom->TargetArmLength;
			DeathStartSocketOffset = CameraBoom->SocketOffset;
			CameraBoom->bEnableCameraLag = false;
			CameraBoom->bEnableCameraRotationLag = false;
			CameraBoom->bDoCollisionTest = true;
		}
		if (GetMesh()) { GetMesh()->SetOwnerNoSee(false); }
		if (SurvivorClothingMesh) { SurvivorClothingMesh->SetOwnerNoSee(false); }
		if (SurvivorShoesMesh) { SurvivorShoesMesh->SetOwnerNoSee(false); }
		if (GrayboxBody) { GrayboxBody->SetOwnerNoSee(false); }
		if (GrayboxHead) { GrayboxHead->SetOwnerNoSee(false); }
	}
}

void ANightmareDevCharacter::UpdateDeathFall(float DeltaSeconds)
{
	if (!bDying && !bDeathCorpse)
	{
		return;
	}
	if (!bDeathCorpse)
	{
		DeathElapsed = FMath::Min(DeathElapsed + DeltaSeconds, DeathFallDuration);
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			if (Movement->MovementMode != MOVE_None && Movement->IsMovingOnGround())
			{
				Movement->StopMovementImmediately();
				Movement->DisableMovement();
			}
		}
		// Locked camera: yaw frozen at the death facing, pitch
		// eases down, arm pulls back, shoulder offset centres.
		if (IsLocallyControlled() && CameraBoom)
		{
			const float Alpha = DeathElapsed / DeathFallDuration;
			CameraBoom->TargetArmLength =
				ComputeDeathArmLength(Alpha, DeathStartArmLength);
			CameraBoom->SocketOffset = FMath::Lerp(DeathStartSocketOffset,
				FVector(0.0f, 0.0f, 40.0f),
				Alpha * Alpha * (3.0f - 2.0f * FMath::Clamp(Alpha, 0.0f, 1.0f)));
			if (APlayerController* PC = Cast<APlayerController>(GetController()))
			{
				PC->SetControlRotation(FRotator(
					ComputeDeathCameraPitch(Alpha, DeathStartPitch),
					DeathLockedYaw, 0.0f));
			}
		}
	}
}

void ANightmareDevCharacter::FinishDeathFallToCorpse()
{
	bDeathCorpse = true;
	DeathElapsed = DeathFallDuration;
	// Player HUD belongs to the living pawn; the observer HUD
	// takes over (previously pawn destruction removed this).
	if (StatusHudWidget)
	{
		StatusHudWidget->RemoveFromParent();
		StatusHudWidget = nullptr;
	}
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	UE_LOG(LogTemp, Display, TEXT("DEATHFALL corpse loc=%s clip=%s"),
		*GetActorLocation().ToCompactString(), *GetDeathClipName());
}

void ANightmareDevCharacter::UpdateSkeletalAnimation()
{
	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (!BodyMesh)
	{
		return;
	}
	// Death fall owns the visual above every locomotion state:
	// scrub the collapse clip over DeathClipDuration, then hold
	// the final prone pose through the camera pull-back and as
	// a corpse. Scrubbing (not free play) keeps owner, proxies
	// and capture frames on the same pose for a given elapsed.
	if (bDying || bDeathCorpse)
	{
		const float Alpha = FMath::Clamp(DeathElapsed / DeathClipDuration, 0.0f, 1.0f);
		UAnimSequence* Current = CurrentAnim;
		if (AnimDeathFall)
		{
			NightmareSkeletalAnim::ScrubClip(BodyMesh, AnimDeathFall,
				Alpha * AnimDeathFall->GetPlayLength(), Current);
		}
		else if (AnimGaspLand)
		{
			// Degraded fallback (fresh clone without the MC
			// retarget): land absorption window, logged at
			// BeginDeathFall as fallback=1.
			NightmareSkeletalAnim::ScrubClip(BodyMesh, AnimGaspLand,
				FMath::Lerp(GaspLandScrubStart, GaspLandScrubEnd, Alpha), Current);
		}
		CurrentAnim = Current;
		return;
	}
	// Actor-space velocity drives the GASP direction sector: the
	// body always faces the aim yaw, so movement direction relative
	// to facing is what the legs must show. Preview overrides are
	// capture-only. Selection is a local visual derived from
	// replicated velocity/rotation; no new replicated state, so
	// simulated proxies animate the same way as before.
	const FVector WorldVelocity = GetVelocity();
	float LocalForward = FVector::DotProduct(WorldVelocity,
		GetActorForwardVector());
	float LocalRight = FVector::DotProduct(WorldVelocity,
		GetActorRightVector());
	float Speed = WorldVelocity.Size2D();
	const bool bPreviewVelocity = !AnimPreviewVelocity.IsNearlyZero();
	if (bPreviewVelocity)
	{
		LocalForward = AnimPreviewVelocity.X;
		LocalRight = AnimPreviewVelocity.Y;
		Speed = AnimPreviewVelocity.Size2D();
	}
	else if (AnimPreviewSpeed >= 0.0f)
	{
		Speed = FMath::Max(Speed, AnimPreviewSpeed);
		LocalForward = Speed;
		LocalRight = 0.0f;
	}
	if (Speed >= 20.0f)
	{
		CurrentGaspDirection = SelectGaspDirection(LocalForward,
			LocalRight, CurrentGaspDirection);
	}
	const bool bPreviewJump = AnimPreviewJumpVelocity > -90000.0f;
	const bool bAirborne = bPreviewJump
		|| (GetCharacterMovement() && GetCharacterMovement()->IsFalling()
			&& AnimPreviewSpeed < 0.0f && !bPreviewVelocity);
	const float VerticalVelocity = bPreviewJump
		? AnimPreviewJumpVelocity : WorldVelocity.Z;
	// Touchdown edge: start the landing-absorption tail, scaled by
	// the last airborne fall speed. Preview/capture driving must not
	// trigger it, and a roll already owns the visual if one is active.
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (bAirborne)
	{
		LastAirborneVelocityZ = WorldVelocity.Z;
	}
	else if (bWasAirborne && AnimPreviewSpeed < 0.0f
		&& !bPreviewVelocity && !IsRolling())
	{
		LandStartTime = Now;
		LandDuration = ComputeLandDuration(FMath::Abs(LastAirborneVelocityZ));
		if (AnimGaspLand)
		{
			// The GASP land scrub window (touchdown to recovered)
			// needs more time than the legacy tail to read.
			LandDuration = FMath::Max(LandDuration, 0.45f);
		}
	}
	bWasAirborne = bAirborne;
	const bool bPreviewLand = AnimPreviewLandAlpha >= 0.0f;
	const bool bLanding = bPreviewLand || (!bAirborne && IsLanding());
	UAnimSequence* Clip = AnimIdle;
	float PlayRate = 1.0f;
	CurrentJumpClipPosition = -1.0f;
	switch (SelectLocomotionAnim(Speed, bAirborne, IsRolling(), bLanding))
	{
	case ELocomotionAnim::Jump:
	{
		// Descending fast: GASP fall loop (aim upper body baked in)
		// instead of holding the jump clip's reach pose. Rising and
		// apex keep the scrubbed procedural jump clip contract.
		if (bAirborne && VerticalVelocity < -350.0f && AnimGaspFall)
		{
			Clip = AnimGaspFall;
			break;
		}
		// Landing tail: scrub the GASP land clip's touchdown-to-
		// recovered window when present.
		if (!bAirborne && AnimGaspLand)
		{
			const float Alpha = bPreviewLand
				? FMath::Clamp(AnimPreviewLandAlpha, 0.0f, 1.0f)
				: FMath::Clamp((Now - LandStartTime)
					/ FMath::Max(LandDuration, 0.01f), 0.0f, 1.0f);
			CurrentJumpClipPosition = FMath::Lerp(GaspLandScrubStart,
				GaspLandScrubEnd, Alpha);
			UAnimSequence* Current = CurrentAnim;
			NightmareSkeletalAnim::ScrubClip(BodyMesh, AnimGaspLand,
				CurrentJumpClipPosition, Current);
			CurrentAnim = Current;
			return;
		}
		// Scrub the jump clip by phase instead of free-running it:
		// airborne position follows vertical velocity (crouch-push ->
		// extension -> tuck -> reach), landing plays the absorption
		// tail. Without the imported clip, fall back to Aim (never a
		// stiff idle/T pose in the air).
		if (!AnimJump)
		{
			Clip = AnimAim ? AnimAim : AnimIdle;
			break;
		}
		const float JumpZ = GetCharacterMovement()
			? GetCharacterMovement()->JumpZVelocity : 700.0f;
		CurrentJumpClipPosition = bAirborne
			? ComputeJumpClipTime(VerticalVelocity, JumpZ)
			: ComputeLandClipTime(Now - LandStartTime, LandDuration);
		UAnimSequence* Current = CurrentAnim;
		NightmareSkeletalAnim::ScrubClip(BodyMesh, AnimJump,
			CurrentJumpClipPosition, Current);
		CurrentAnim = Current;
		return;
	}
	case ELocomotionAnim::Walk:
	case ELocomotionAnim::Run:
	{
		const bool bRun = Speed >= 320.0f;
		UAnimSequence* GaspClip = bRun
			? AnimGaspRun[static_cast<int32>(CurrentGaspDirection)]
			: AnimGaspWalk[static_cast<int32>(CurrentGaspDirection)];
		if (GaspClip)
		{
			Clip = GaspClip;
			PlayRate = ComputeGaspPlayRate(Speed, bRun,
				CurrentGaspDirection);
		}
		else if (bRun)
		{
			// Legacy fallback: hand-keyed Run bends limbs
			// implausibly; reuse the CMU mocap AimWalk faster.
			Clip = AnimAimWalk ? AnimAimWalk : AnimWalk;
			PlayRate = FMath::Clamp(Speed / 300.0f, 1.4f, 2.2f);
		}
		else
		{
			Clip = AnimAimWalk ? AnimAimWalk : AnimWalk;
			PlayRate = FMath::Clamp(Speed / 220.0f, 0.6f, 1.6f);
		}
		break;
	}
	case ELocomotionAnim::Roll:
		// Tucked-ball pose (knees to chest, arms hugging shins, chin
		// tucked); clip is 2.5s, rate maps it onto the 0.65s roll.
		// GASP has no dodge roll; the existing clip stays.
		Clip = AnimRoll ? AnimRoll : (AnimAimWalk ? AnimAimWalk : AnimWalk);
		PlayRate = AnimRoll ? (2.5f / 0.65f) : 1.6f;
		break;
	default:
		// Idle: GASP stand idle (weight shift, aim upper body baked
		// in) or the preview-only crouch idle; legacy Aim fallback.
		if (bAnimPreviewCrouch && AnimGaspCrouchIdle)
		{
			Clip = AnimGaspCrouchIdle;
		}
		else
		{
			Clip = AnimGaspIdle ? AnimGaspIdle
				: (AnimAim ? AnimAim : AnimIdle);
		}
		break;
	}
	UAnimSequence* Current = CurrentAnim;
	NightmareSkeletalAnim::PlayLoopIfChanged(BodyMesh, Clip, PlayRate, Current);
	CurrentAnim = Current;

}

float ANightmareDevCharacter::ComputeLookPitchInput(float MouseY, bool bInvertY)
{
	return bInvertY ? MouseY : -MouseY;
}

bool ANightmareDevCharacter::IsGameplaySimulationActive() const
{
	if (const ANightmareFlowGameMode* FlowGM = GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr)
	{
		return FlowGM->IsGameplayActive();
	}
	// Client: GameMode does not exist here; the replicated flow phase
	// is the truth (previously this returned true even in the menu,
	// so clients could fire/collect against a frozen world).
	if (const ANightmareGameState* GS = GetWorld() ? GetWorld()->GetGameState<ANightmareGameState>() : nullptr)
	{
		return GS->FlowPhase == ENightmareFlowPhase::Playing;
	}
	return true;
}

void ANightmareDevCharacter::ResetForNewRound()
{
	if (Stamina)
	{
		Stamina->ResetStamina();
	}
	if (Match)
	{
		Match->ResetMatch();
	}
	if (Inventory)
	{
		Inventory->ClearAll();
	}
	if (PlayerEffects)
	{
		PlayerEffects->ClearAllEffects(GetCharacterMovement());
	}
	if (Ammo)
	{
		Ammo->ResetAmmo();
	}
	FireCooldownRemaining = 0.0f;
	GrenadeCooldownRemaining = 0.0f;
	bTriggerHeld = false;
	BurstShotsRemaining = 0;
	WeaponMode = ENightmareWeaponMode::Single;
	if (Ammo)
	{
		const FNightmareWeaponParams P = NightmareWeapon::ParamsFor(WeaponMode);
		Ammo->SetMagazineProfile(P.MagazineCapacity, P.ReloadDuration);
	}
	LastSafeGround = FVector::ZeroVector;
	bHasLastSafeGround = false;
	BoundsRecoveryCooldown = 0.0f;
	SelectedInventorySlot = 0;
	LandStartTime = -1.0f;
	bWasAirborne = false;
	CurrentJumpClipPosition = -1.0f;
	bDying = false;
	bDeathCorpse = false;
	bDeathPresentationStarted = false;
	DeathElapsed = 0.0f;
	if (Weapon) { Weapon->SetPartsVisible(true); }
	if (GetCapsuleComponent())
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	if (CameraBoom)
	{
		CameraBoom->bEnableCameraLag = true;
		CameraBoom->bEnableCameraRotationLag = true;
	}
	ApplyCameraView();

	ClampSelectedInventorySlot();
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
}

bool ANightmareDevCharacter::IsOutsidePlayBounds(const FVector& Location)
{
	namespace Layout = NightmareSceneLayout;
	return FMath::Abs(Location.X) > Layout::PlayHalfExtentX
		|| Location.Y < Layout::PlayMinY
		|| Location.Y > Layout::PlayMaxY
		|| Location.Z < Layout::GroundZ - 300.0f;
}

FVector ANightmareDevCharacter::ChooseBoundsRecoveryDestination(
	const FVector& LastSafeGround, bool bHasLastSafeGround,
	const FVector& Spawn)
{
	return bHasLastSafeGround ? LastSafeGround : Spawn;
}

void ANightmareDevCharacter::UpdateBoundsRecovery(float DeltaSeconds)
{
	BoundsRecoveryCooldown = FMath::Max(0.0f, BoundsRecoveryCooldown - DeltaSeconds);
	if (bBoundsRecoveryPausedForCapture)
	{
		return;
	}
	if (IsOutsidePlayBounds(GetActorLocation()))
	{
		TryBoundsRecovery();
		return;
	}
	// Record the last safe grounded spot inside the fence (120cm
	// margin so recovery never lands pressed against the wall).
	// Airborne positions are not recorded: a super-jump arc that
	// leaves the map must return to where the player last stood,
	// not to mid-air over the fence.
	namespace Layout = NightmareSceneLayout;
	const FVector Loc = GetActorLocation();
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move && Move->IsMovingOnGround()
		&& FMath::Abs(Loc.X) <= Layout::PlayHalfExtentX - 120.0f
		&& Loc.Y >= Layout::PlayMinY + 120.0f
		&& Loc.Y <= Layout::PlayMaxY - 120.0f)
	{
		LastSafeGround = Loc;
		bHasLastSafeGround = true;
	}
}

bool ANightmareDevCharacter::TryBoundsRecovery()
{
	if (BoundsRecoveryCooldown > 0.0f || !IsOutsidePlayBounds(GetActorLocation()))
	{
		return false;
	}
	namespace Layout = NightmareSceneLayout;
	const FVector From = GetActorLocation();
	FVector Destination = ChooseBoundsRecoveryDestination(
		LastSafeGround, bHasLastSafeGround, Layout::PlayerSpawn);
	// Ground-snap from just above the capsule centre down, so a
	// second-floor safe spot snaps to its own floor, not the roof.
	if (UWorld* World = GetWorld())
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmarePlayerRecovery), false, this);
		if (World->LineTraceSingleByChannel(Hit,
				Destination + FVector(0, 0, 50.0f),
				Destination - FVector(0, 0, 400.0f), ECC_WorldStatic, Params))
		{
			const float HalfHeight = GetCapsuleComponent()
				? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
			Destination.Z = Hit.ImpactPoint.Z + HalfHeight + 2.0f;
		}
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Walking);
	}
	SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
	BoundsRecoveryCooldown = 2.0f;
	++BoundsRecoveries;
	UE_LOG(LogTemp, Warning,
		TEXT("PLAYER_RECOVERY outside bounds from=%s to=%s safe=%d total=%d"),
		*From.ToCompactString(), *Destination.ToCompactString(),
		bHasLastSafeGround ? 1 : 0, BoundsRecoveries);
	return true;
}

void ANightmareDevCharacter::ApplyCameraView()
{
	if (IsDying())
	{
		return; // death camera lock owns boom/visibility
	}
	const FNightmareCameraViewPose Pose = FNightmareCameraViewPose::Compute(
		CameraViewMode,
		CameraShoulder,
		ThirdPersonArmLength,
		ThirdPersonSocketOffset,
		FirstPersonEyeOffset);

	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = Pose.TargetArmLength;
		CameraBoom->SocketOffset = Pose.SocketOffset;
		CameraBoom->bDoCollisionTest = Pose.bDoCollisionTest;
	}

	if (GrayboxBody)
	{
		GrayboxBody->SetOwnerNoSee(Pose.bHideOwnerMesh);
	}
	if (GrayboxHead)
	{
		GrayboxHead->SetOwnerNoSee(Pose.bHideOwnerMesh);
	}
	if (GetMesh())
	{
		GetMesh()->SetOwnerNoSee(Pose.bHideOwnerMesh);
	}
	if (SurvivorClothingMesh)
	{
		SurvivorClothingMesh->SetOwnerNoSee(Pose.bHideOwnerMesh);
	}
	if (SurvivorShoesMesh)
	{
		SurvivorShoesMesh->SetOwnerNoSee(Pose.bHideOwnerMesh);
	}

	bUseControllerRotationYaw = Pose.bUseControllerRotationYaw;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = Pose.bOrientRotationToMovement;
	}
}

void ANightmareDevCharacter::ToggleCameraView()
{
	if (IsDeathFallActive()) { return; }
	CameraViewMode = (CameraViewMode == ENightmareCameraViewMode::ThirdPerson)
		? ENightmareCameraViewMode::FirstPerson
		: ENightmareCameraViewMode::ThirdPerson;
	ApplyCameraView();
}

void ANightmareDevCharacter::SetCameraViewMode(ENightmareCameraViewMode NewMode)
{
	CameraViewMode = NewMode;
	ApplyCameraView();
}

void ANightmareDevCharacter::SetCameraShoulder(ENightmareCameraShoulder NewShoulder)
{
	CameraShoulder = NewShoulder;
	ApplyCameraView();
}

bool ANightmareDevCharacter::IsViewHidingOwnerMesh() const
{
	return (GrayboxBody && GrayboxBody->bOwnerNoSee) || (GetMesh() && GetMesh()->bOwnerNoSee);
}

void ANightmareDevCharacter::SetTestModeHud(bool bEnabled)
{
	bTestModeHud = bEnabled;
}

void ANightmareDevCharacter::EnsureInputAssets()
{
	if (MoveAction && LookAction && JumpAction && CollectAction && UseSlot0Action && UseSlot1Action && UseSlot2Action && FireAction && ToggleViewAction && RollAction && ReloadAction && MappingContext)
	{
		return;
	}

	MoveAction = NewObject<UInputAction>(this, TEXT("IA_DevMove"), RF_Transient);
	MoveAction->ValueType = EInputActionValueType::Axis2D;

	LookAction = NewObject<UInputAction>(this, TEXT("IA_DevLook"), RF_Transient);
	LookAction->ValueType = EInputActionValueType::Axis2D;

	JumpAction = NewObject<UInputAction>(this, TEXT("IA_DevJump"), RF_Transient);
	JumpAction->ValueType = EInputActionValueType::Boolean;

	CollectAction = NewObject<UInputAction>(this, TEXT("IA_DevCollect"), RF_Transient);
	CollectAction->ValueType = EInputActionValueType::Boolean;

	// Number keys use the item directly (2026-12-25 user: simplify,
	// no select-then-F two-step).
	UseSlot0Action = NewObject<UInputAction>(this, TEXT("IA_DevUseSlot0"), RF_Transient);
	UseSlot0Action->ValueType = EInputActionValueType::Boolean;

	UseSlot1Action = NewObject<UInputAction>(this, TEXT("IA_DevUseSlot1"), RF_Transient);
	UseSlot1Action->ValueType = EInputActionValueType::Boolean;

	UseSlot2Action = NewObject<UInputAction>(this, TEXT("IA_DevUseSlot2"), RF_Transient);
	UseSlot2Action->ValueType = EInputActionValueType::Boolean;

	FireAction = NewObject<UInputAction>(this, TEXT("IA_DevFire"), RF_Transient);
	FireAction->ValueType = EInputActionValueType::Boolean;

	ToggleViewAction = NewObject<UInputAction>(this, TEXT("IA_DevToggleView"), RF_Transient);
	ToggleViewAction->ValueType = EInputActionValueType::Boolean;

	RollAction = NewObject<UInputAction>(this, TEXT("IA_DevRoll"), RF_Transient);
	RollAction->ValueType = EInputActionValueType::Boolean;

	ReloadAction = NewObject<UInputAction>(this, TEXT("IA_DevReload"), RF_Transient);
	ReloadAction->ValueType = EInputActionValueType::Boolean;

	GrenadeAction = NewObject<UInputAction>(this, TEXT("IA_DevGrenade"), RF_Transient);
	GrenadeAction->ValueType = EInputActionValueType::Boolean;

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Dev"), RF_Transient);

	auto AddAxis2DKey = [this](UInputAction* Action, const FKey& Key, bool bNegate, bool bSwizzleToY)
	{
		FEnhancedActionKeyMapping& Mapping = MappingContext->MapKey(Action, Key);
		if (bSwizzleToY)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(MappingContext);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
		if (bNegate)
		{
			UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(MappingContext);
			Mapping.Modifiers.Add(Negate);
		}
	};

	AddAxis2DKey(MoveAction, EKeys::W, false, true);
	AddAxis2DKey(MoveAction, EKeys::S, true, true);
	AddAxis2DKey(MoveAction, EKeys::D, false, false);
	AddAxis2DKey(MoveAction, EKeys::A, true, false);

	MappingContext->MapKey(LookAction, EKeys::Mouse2D);
	MappingContext->MapKey(JumpAction, EKeys::SpaceBar);
	MappingContext->MapKey(CollectAction, EKeys::E);
	MappingContext->MapKey(UseSlot0Action, EKeys::One);
	MappingContext->MapKey(UseSlot1Action, EKeys::Two);
	MappingContext->MapKey(UseSlot2Action, EKeys::Three);
	MappingContext->MapKey(FireAction, EKeys::LeftMouseButton);
	MappingContext->MapKey(ToggleViewAction, EKeys::V);
	MappingContext->MapKey(RollAction, EKeys::LeftShift);
	MappingContext->MapKey(RollAction, EKeys::C);
	MappingContext->MapKey(ReloadAction, EKeys::RightMouseButton);
	MappingContext->MapKey(GrenadeAction, EKeys::G);
}

void ANightmareDevCharacter::AddMappingContext()
{
	EnsureInputAssets();

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
				ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
		}
	}
}

void ANightmareDevCharacter::RemoveMappingContext(APlayerController* PC)
{
	if (!PC || !MappingContext) { return; }
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		Subsystem->RemoveMappingContext(MappingContext);
	}
}

bool ANightmareDevCharacter::IsInputMappingActive() const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !MappingContext) { return false; }
	const UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	return Subsystem && Subsystem->HasMappingContext(MappingContext);
}

void ANightmareDevCharacter::UnPossessed()
{
	// Stale contexts consume keys for the next pawn (spectator
	// priority-1 context ate WASD/mouse after companion
	// possession, PIE 2026-12-29): always remove ours.
	RemoveMappingContext(Cast<APlayerController>(GetController()));
	Super::UnPossessed();
}

void ANightmareDevCharacter::SyncProjectileDefaultsFromBaselines()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		ProjectileSpeed = ANightmareProjectileActor::ComputeDefaultSpeed(Movement->MaxWalkSpeed);
	}
	// Damage is decoupled from the stamina pool (2026-12-27): the pool
	// was cut to 200, but enemy health bands did not change, so deriving
	// damage as MaxStamina/20 would silently quintuple time-to-kill.
	// 50 matches the companion's absolute ProjectileDamage.
	ProjectileDamage = 50.0f;
}

void ANightmareDevCharacter::OnCapsuleHitProp(UPrimitiveComponent*,
	AActor* OtherActor, UPrimitiveComponent*, FVector, const FHitResult& Hit)
{
	ANightmareDestructibleCrate* Prop = Cast<ANightmareDestructibleCrate>(OtherActor);
	if (!Prop || !GetWorld() || !HasAuthority()) { return; } // host physics shoves; movement replicates
	const double Now = GetWorld()->GetTimeSeconds();
	if (double* Last = PropShoveCooldown.Find(Prop))
	{
		if (Now - *Last < 0.45) { return; }
	}
	PropShoveCooldown.Add(Prop, Now);
	FVector Dir = GetVelocity(); Dir.Z = 0.0f;
	if (Dir.SizeSquared() < 400.0f)
	{
		Dir = Prop->GetActorLocation() - GetActorLocation(); Dir.Z = 0.0f;
	}
	Prop->ApplyPlayerShove(Dir);
}

void ANightmareDevCharacter::BeginPlay()
{
	Super::BeginPlay();
	GetCapsuleComponent()->OnComponentHit.AddDynamic(
		this, &ANightmareDevCharacter::OnCapsuleHitProp);
	if (bSkeletalVisual)
	{
		// Spawn must never show the bind/T pose: start the two-hand
		// aim idle before the weapon attaches or the first frame
		// renders (PIE 2026-12-25). GASP idle has the aim upper
		// body baked in; legacy Aim is the fresh-clone fallback.
		UAnimSequence* SpawnClip = AnimGaspIdle ? AnimGaspIdle : AnimAim;
		UAnimSequence* Current = CurrentAnim;
		NightmareSkeletalAnim::PlayLoopIfChanged(GetMesh(), SpawnClip, 1.0f, Current);
		CurrentAnim = Current;
		GetMesh()->RefreshBoneTransforms();
		UE_LOG(LogTemp, Display, TEXT("SPAWNPOSE clip=%s gasp=%d aim=%d"),
			*GetCurrentAnimName(), AnimGaspIdle ? 1 : 0, AnimAim ? 1 : 0);
	}
	if (bSkeletalVisual && Weapon)
	{
		Weapon->AttachToHand(GetMesh());
	}
	EnsureInputAssets();
	ClampSelectedInventorySlot();
	if (PlayerEffects)
	{
		PlayerEffects->CaptureBaselineFromMovement(GetCharacterMovement());
	}
	SyncProjectileDefaultsFromBaselines();
	ApplyCameraView();
	EnsureStatusHudWidget();
}

void ANightmareDevCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (StatusHudWidget)
	{
		StatusHudWidget->RemoveFromParent();
		StatusHudWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ANightmareDevCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	AddMappingContext();
	EnsureStatusHudWidget();
}

void ANightmareDevCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Host authority: stamina/match/effects simulate only on the server
	// (standalone counts as authority). Clients receive replicated state.
	if (HasAuthority() && IsGameplaySimulationActive())
	{
		if (Stamina)
		{
			Stamina->TickStamina(DeltaSeconds);
		}
		if (Match)
		{
			Match->TickMatch(DeltaSeconds, Stamina);
		}
		if (PlayerEffects)
		{
			PlayerEffects->TickEffects(DeltaSeconds, GetCharacterMovement());
		}
	}

	UpdateDeathFall(DeltaSeconds);
	if (HasAuthority() && !IsDeathFallActive())
	{
		UpdateBoundsRecovery(DeltaSeconds);
	}
	ClampSelectedInventorySlot();
	FireCooldownRemaining = FMath::Max(0.0f, FireCooldownRemaining - DeltaSeconds);
	GrenadeCooldownRemaining = FMath::Max(0.0f, GrenadeCooldownRemaining - DeltaSeconds);
	// n-shot state machine (burst/auto): owning pawn schedules,
	// each shot is its own consume + RPC (auto = n until empty).
	if ((BurstShotsRemaining > 0 || (bTriggerHeld
			&& WeaponMode == ENightmareWeaponMode::Auto))
		&& IsLocallyControlled())
	{
		BurstTimer -= DeltaSeconds;
		if (BurstTimer <= 0.0f)
		{
			FireOneShot();
		}
	}
	if (Ammo && HasAuthority())
	{
		// Reload timer is host-simulated; clients receive replicated
		// magazine/reloading state (local ticking fought the rep).
		Ammo->TickAmmo(DeltaSeconds);
	}
	UpdateRollVisual();
	if (Weapon && FollowCamera)
	{
		Weapon->SetAimDirection(FollowCamera->GetComponentRotation().Vector());
	}
	if (bSkeletalVisual)
	{
		UpdateSkeletalAnimation();
	}
	// Procedural bob only for the static-mesh fallback (no skeleton).
	else if (GrayboxBody && GrayboxBody->IsVisible())
	{
		const float Speed = GetVelocity().Size2D();
		const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		const float MoveAlpha = FMath::Clamp(Speed / 600.0f, 0.0f, 1.0f);
		const float Bob = FMath::Sin(T * (6.0f + MoveAlpha * 10.0f)) * (2.0f + MoveAlpha * 8.0f);
		const float Breathe = FMath::Sin(T * 1.6f) * 0.8f * (1.0f - MoveAlpha);
		const float Lean = MoveAlpha * 10.0f + FMath::Sin(T * (6.0f + MoveAlpha * 10.0f) * 0.5f) * MoveAlpha * 2.0f;
		const float Sway = FMath::Sin(T * (6.0f + MoveAlpha * 10.0f) * 0.5f) * (0.5f + MoveAlpha * 2.5f);
		GrayboxBody->SetRelativeLocation(FVector(0, 0, 2 + Bob + Breathe));
		GrayboxBody->SetRelativeRotation(FRotator(Lean, -90, Sway));
	}

	if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(GetController()))
	{
		FlowPC->TryDetectMatchFailed();
	}

	DrawDevStatusHud();
}

void ANightmareDevCharacter::ClampSelectedInventorySlot()
{
	const int32 SlotCount = Inventory ? Inventory->GetSlotCount() : 1;
	SelectedInventorySlot = FMath::Clamp(SelectedInventorySlot, 0, FMath::Max(0, SlotCount - 1));
}

void ANightmareDevCharacter::SelectInventorySlot(int32 SlotIndex)
{
	SelectedInventorySlot = SlotIndex;
	ClampSelectedInventorySlot();
}

void ANightmareDevCharacter::UseSlot0() { TryUseInventorySlot(0); }
void ANightmareDevCharacter::UseSlot1() { TryUseInventorySlot(1); }
void ANightmareDevCharacter::UseSlot2() { TryUseInventorySlot(2); }

void ANightmareDevCharacter::StartJump() { if (!IsDeathFallActive()) { Jump(); } }
void ANightmareDevCharacter::StopJump() { StopJumping(); }

void ANightmareDevCharacter::TryReload()
{
	if (!HasAuthority())
	{
		ServerTryReload();
		return;
	}
	ReloadAuthority();
}

void ANightmareDevCharacter::ServerTryReload_Implementation()
{
	ReloadAuthority();
}

void ANightmareDevCharacter::ReloadAuthority()
{
	if (!IsGameplaySimulationActive() || IsRolling() || IsDeathFallActive() || !Ammo)
	{
		return;
	}
	if (Ammo->TryStartReload())
	{
		DeliverHudFeedback(TEXT("換彈匣中…"), FLinearColor(0.85f, 0.78f, 0.62f, 1.0f), 0);
		UE_LOG(LogTemp, Display, TEXT("RELOAD start ammo=%d/%d"),
			Ammo->GetAmmoInMagazine(), Ammo->MagazineCapacity);
	}
}

void ANightmareDevCharacter::TryFireProjectile()
{
	// Trigger press: start the n-shot state machine. Burst fires
	// its 3 even if released; auto continues while held.
	if (!IsGameplaySimulationActive() || IsRolling() || IsDeathFallActive()
		|| FireCooldownRemaining > 0.0f || BurstShotsRemaining > 0)
	{
		return;
	}
	bTriggerHeld = true;
	const FNightmareWeaponParams Params = NightmareWeapon::ParamsFor(WeaponMode);
	BurstShotsRemaining = Params.BurstCount; // 0 = auto until empty
	BurstShotIndex = 0;
	BurstTimer = 0.0f;
	FireOneShot();
}

void ANightmareDevCharacter::StopFireProjectile()
{
	bTriggerHeld = false;
	if (WeaponMode == ENightmareWeaponMode::Auto)
	{
		BurstShotsRemaining = 0;
	}
}

void ANightmareDevCharacter::FireOneShot()
{
	const FNightmareWeaponParams Params = NightmareWeapon::ParamsFor(WeaponMode);
	if (!IsGameplaySimulationActive() || IsRolling() || IsDeathFallActive())
	{
		BurstShotsRemaining = 0;
		bTriggerHeld = false;
		return;
	}
	// Magazine gate: every burst/auto shot consumes one round;
	// shotgun consumes one round for all pellets. Reserve
	// unlimited, empty magazine still needs a reload.
	if (Ammo && !Ammo->TryConsumeRound())
	{
		if (Ammo->IsEmpty() && !Ammo->IsReloading())
		{
			ShowHudToast(TEXT("彈匣已空 — 按滑鼠右鍵換彈匣"),
				FLinearColor(1.0f, 0.55f, 0.15f, 1.0f));
		}
		BurstShotsRemaining = 0;
		bTriggerHeld = false;
		return;
	}
	++ShotsFired;
	const int32 ShotIndex = BurstShotIndex++;
	if (BurstShotsRemaining > 0)
	{
		--BurstShotsRemaining;
	}
	const bool bMoreComing = BurstShotsRemaining > 0
		|| (bTriggerHeld && WeaponMode == ENightmareWeaponMode::Auto
			&& Ammo && !Ammo->IsEmpty());
	BurstTimer = Params.ShotInterval;
	FireCooldownRemaining = bMoreComing
		? Params.ShotInterval : Params.PostBurstCooldown;

	UWorld* World = GetWorld();
	if (!World || !FollowCamera || !ProjectileClass)
	{
		return;
	}
	const FRotator AimRot = FollowCamera->GetComponentRotation();
	const FVector CameraDirection = AimRot.Vector();
	const FVector CameraLoc = FollowCamera->GetComponentLocation();
	const FVector SpawnLoc = (Weapon && Weapon->IsAttached())
		? Weapon->GetMuzzleLocation() + CameraDirection * 20.0f
		: CameraLoc + CameraDirection * ProjectileSpawnForwardOffset;
	// Crosshair convergence (see ComputeConvergedAimDirection):
	// trace the camera ray, converge the muzzle ray onto it.
	FVector AimPoint = CameraLoc + CameraDirection * 8000.0f;
	{
		FCollisionQueryParams AimParams(SCENE_QUERY_STAT(NightmareCrosshairAim), false, this);
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			if (APawn* PawnActor = *It)
			{
				AimParams.AddIgnoredActor(PawnActor);
			}
		}
		TArray<FHitResult> AimHits;
		World->LineTraceMultiByChannel(
			AimHits, CameraLoc, CameraLoc + CameraDirection * 12000.0f,
			ECC_Visibility, AimParams);
		for (const FHitResult& AimHit : AimHits)
		{
			if (!AimHit.bBlockingHit)
			{
				continue;
			}
			AActor* HitActor = AimHit.GetActor();
			if (!HitActor || HitActor == this || HitActor->IsA<APawn>())
			{
				continue;
			}
			AimPoint = AimHit.ImpactPoint;
			break;
		}
	}
	const FVector Direction = ANightmareProjectileActor::ComputeConvergedAimDirection(
		SpawnLoc, CameraDirection, AimPoint, true);
	if (Weapon)
	{
		Weapon->PlayFireFX(Direction);
	}
	UNightmareSfxSubsystem::PlaySfxAtLocation(this, ENightmareSfx::RifleFire, SpawnLoc);
	AddControllerPitchInput(-Params.RecoilPitchPerShot);
	const int32 SpreadSeed = FMath::Rand();
	UE_LOG(LogTemp, Display,
		TEXT("WEAPONFIRE mode=%d shot=%d pellets=%d ammo=%d/%d"),
		static_cast<int32>(WeaponMode), ShotIndex, Params.PelletsPerRound,
		Ammo ? Ammo->GetAmmoInMagazine() : -1,
		Ammo ? Ammo->MagazineCapacity : -1);
	if (!HasAuthority())
	{
		ServerFireProjectile(FVector_NetQuantizeNormal(Direction),
			FVector_NetQuantize(SpawnLoc), SpreadSeed);
		return;
	}
	SpawnProjectilesAuthority(Direction, SpawnLoc, SpreadSeed, ShotIndex);
}

void ANightmareDevCharacter::SpawnProjectilesAuthority(
	const FVector& Direction, const FVector& SpawnLoc,
	int32 SpreadSeed, int32 ShotIndex)
{
	UWorld* World = GetWorld();
	if (!World || !ProjectileClass)
	{
		return;
	}
	const FNightmareWeaponParams Params = NightmareWeapon::ParamsFor(WeaponMode);
	const float SpreadDeg = Params.BaseSpreadDeg
		+ Params.SpreadPerShotDeg * static_cast<float>(ShotIndex);
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < FMath::Max(1, Params.PelletsPerRound); ++i)
	{
		const FVector PelletDir = NightmareWeapon::ApplySpread(
			Direction, SpreadDeg, SpreadSeed, i);
		if (ANightmareProjectileActor* Projectile =
			World->SpawnActor<ANightmareProjectileActor>(
				ProjectileClass, SpawnLoc, PelletDir.Rotation(), SpawnParams))
		{
			Projectile->ConfigureProjectile(PelletDir, Params.BulletSpeed,
				Params.DamagePerBullet, ProjectileTrajectory,
				ProjectileHalfExtents, Params.ProjectileLifetime,
				Params.GravityScale);
		}
	}
}

bool ANightmareDevCharacter::SwapWeaponModeAuthority(
	ENightmareWeaponMode NewMode, bool bDropOld)
{
	if (!HasAuthority() || NewMode == ENightmareWeaponMode::None
		|| NewMode == WeaponMode || IsDeathFallActive())
	{
		return false;
	}
	const ENightmareWeaponMode OldMode = WeaponMode;
	WeaponMode = NewMode;
	BurstShotsRemaining = 0;
	bTriggerHeld = false;
	FireCooldownRemaining = 0.0f;
	const FNightmareWeaponParams Params = NightmareWeapon::ParamsFor(NewMode);
	if (Ammo)
	{
		Ammo->SetMagazineProfile(Params.MagazineCapacity, Params.ReloadDuration);
	}
	if (bDropOld && GetWorld())
	{
		// Current weapon drops as a pickup: swap back by collecting it.
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector DropLoc = GetActorLocation()
			+ GetActorForwardVector() * 90.0f + FVector(0, 0, -40.0f);
		if (ANightmarePickupActor* Drop =
			GetWorld()->SpawnActor<ANightmarePickupActor>(
				ANightmarePickupActor::StaticClass(), DropLoc,
				FRotator::ZeroRotator, SpawnParams))
		{
			Drop->SetWeaponMode(OldMode);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("WEAPONSWAP %d -> %d mag=%d"),
		static_cast<int32>(OldMode), static_cast<int32>(NewMode),
		Params.MagazineCapacity);
	DeliverHudFeedback(FString::Printf(TEXT("換上 %s（彈匣 %d）"),
		*NightmareWeapon::DisplayName(NewMode), Params.MagazineCapacity),
		FLinearColor(1.0f, 0.72f, 0.32f, 1.0f), 1);
	return true;
}

FNightmareHudBuildInput ANightmareDevCharacter::BuildHudInput() const
{
	FNightmareHudBuildInput Input;
	Input.bTestMode = bTestModeHud;
	Input.StaminaCurrent = Stamina ? Stamina->GetCurrentStamina() : 0.0f;
	Input.StaminaMax = Stamina ? Stamina->GetMaxStamina() : 0.0f;
	Input.StaminaActiveBlocks = NightmareHudDefaults::ActiveStaminaBlocks;
	Input.StaminaReservedBlocks = NightmareHudDefaults::ReservedStaminaBlocks;
	Input.SelectedInventorySlot = SelectedInventorySlot;
	Input.bSpeedEffectActive = PlayerEffects && PlayerEffects->HasActiveSpeedEffect();
	Input.bJumpEffectActive = PlayerEffects && PlayerEffects->HasActiveJumpEffect();
	Input.SpeedTimeRemaining = PlayerEffects ? PlayerEffects->GetSpeedTimeRemaining() : 0.0f;
	Input.JumpTimeRemaining = PlayerEffects ? PlayerEffects->GetJumpTimeRemaining() : 0.0f;
	Input.MatchState = Match ? Match->GetMatchState() : ENightmareMatchState::Playing;
	Input.MatchElapsedSeconds = Match ? Match->GetElapsedSeconds() : 0.0f;
	Input.SurviveDurationSeconds = Match ? Match->GetSurviveDurationSeconds() : 0.0f;
	// Round clock single source: GameMode on the authority (smooth,
	// every frame), replicated GameState on clients (4 Hz sync is
	// plenty for an m:ss label). The per-pawn MatchComponent clock is
	// no longer what the player sees, so HUD countdown, phase label
	// and the GameMode win check can never disagree.
	Input.RoundDurationSeconds = NightmareRound::SurviveDurationSeconds;
	if (const ANightmareFlowGameMode* FlowGM = GetWorld()
		? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr)
	{
		Input.RoundElapsedSeconds = FlowGM->GetRoundElapsedSeconds();
		Input.RoundPhase = FlowGM->GetRoundPhase();
		Input.bRoundClockActive = FlowGM->IsGameplayActive();
	}
	else if (const ANightmareGameState* GS = GetWorld()
		? GetWorld()->GetGameState<ANightmareGameState>() : nullptr)
	{
		Input.RoundElapsedSeconds = GS->ElapsedSeconds;
		if (GS->SurviveDurationSeconds > 0.0f)
		{
			Input.RoundDurationSeconds = GS->SurviveDurationSeconds;
		}
		Input.RoundPhase = GS->RoundPhase;
		Input.bRoundClockActive = GS->FlowPhase == ENightmareFlowPhase::Playing;
	}
	Input.CameraViewMode = CameraViewMode;
	Input.CameraShoulder = CameraShoulder;
	Input.AmmoInMagazine = Ammo ? Ammo->GetAmmoInMagazine() : 0;
	Input.MagazineCapacity = Ammo ? Ammo->MagazineCapacity : 0;
	Input.bReloading = Ammo && Ammo->IsReloading();
	Input.GrenadesRemaining = Ammo ? Ammo->GetGrenadesRemaining() : 0;
	Input.GrenadeCapacity = UNightmareAmmoComponent::GrenadeCapacity;
	Input.ProjectileSpeed = ProjectileSpeed;
	Input.ProjectileDamage = ProjectileDamage;

	UNightmareHudLayout::ApplyInventoryToInput(Input, Inventory, SelectedInventorySlot);

	// Teammate ledger rows from companion actors (NPC teammates; human
	// teammates have no companion actor yet and arrive via toast/labels).
	if (GetWorld())
	{
		TArray<ANightmareCompanionActor*> Companions;
		for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
		{
			Companions.Add(*It);
		}
		Companions.Sort([](const ANightmareCompanionActor& A, const ANightmareCompanionActor& B)
		{
			return A.GetSlotIndex() < B.GetSlotIndex();
		});
		for (ANightmareCompanionActor* Companion : Companions)
		{
			FNightmareHudTeammate Row;
			Row.Name = FString::Printf(TEXT("隊友 %d"), Companion->GetSlotIndex());
			const UNightmareStaminaComponent* MateStamina = Companion->GetStamina();
			Row.StaminaRatio = (MateStamina && MateStamina->GetMaxStamina() > 0.0f)
				? MateStamina->GetCurrentStamina() / MateStamina->GetMaxStamina() : 0.0f;
			Row.bAlive = Row.StaminaRatio > 0.0f;
			if (const UNightmareInventoryComponent* MateInv = Companion->GetInventory())
			{
				for (int32 Slot = 0; Slot < MateInv->GetSlotCount(); ++Slot)
				{
					if (MateInv->GetSlotItem(Slot))
					{
						++Row.ItemCount;
					}
				}
			}
			Input.Teammates.Add(Row);
		}
	}

	if (const ANightmareDevGameMode* DevGM = Cast<ANightmareDevGameMode>(GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr))
	{
		if (const ANightmareEnemySpawner* Spawner = DevGM->GetEnemySpawner())
		{
			Input.bHasEnemySpawner = true;
			Input.EnemyAliveCount = Spawner->GetAliveEnemyCount();
			Input.EnemyNextSpawnSeconds = Spawner->GetScheduler() ? Spawner->GetScheduler()->GetTimeUntilNextSpawn() : -1.0f;
		}
	}

	return Input;
}

void ANightmareDevCharacter::EnsureStatusHudWidget()
{
	// Remote pawns on the host have a non-local PC; CreateWidget
	// with it errors every tick (10k log lines in dual test).
	if (!IsLocallyControlled() || StatusHudWidget)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	StatusHudWidget = CreateWidget<UNightmareHudWidget>(PC, UNightmareHudWidget::StaticClass());
	if (!StatusHudWidget)
	{
		return;
	}

	StatusHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	StatusHudWidget->AddToViewport(50);
	StatusHudWidget->ApplySnapshot(UNightmareHudLayout::BuildSnapshot(BuildHudInput()));
}

void ANightmareDevCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmareDevCharacter, bPossessedBody);
	DOREPLIFETIME(ANightmareDevCharacter, bDying);
	DOREPLIFETIME(ANightmareDevCharacter, bDeathCorpse);
	DOREPLIFETIME(ANightmareDevCharacter, WeaponMode);
}
bool ANightmareDevCharacter::IsPossessionVeinsVisible() const
{
	return StatusHudWidget && StatusHudWidget->IsPossessionVeinsVisible();
}
void ANightmareDevCharacter::RefreshStatusHud()
{
	if (bDeathCorpse) { return; }
	EnsureStatusHudWidget();
	if (!StatusHudWidget)
	{
		return;
	}

	bool bHideForFailPopup = false;
	if (const ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(GetController()))
	{
		bHideForFailPopup = FlowPC->IsFailPopupVisible();
	}

	if (bHideForFailPopup)
	{
		StatusHudWidget->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	StatusHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	StatusHudWidget->SetPossessionVeinsVisible(bPossessedBody);
	StatusHudWidget->ApplySnapshot(UNightmareHudLayout::BuildSnapshot(BuildHudInput()));
}

void ANightmareDevCharacter::DrawDevStatusHud()
{
	RefreshStatusHud();
}

void ANightmareDevCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	EnsureInputAssets();

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC)
	{
		UE_LOG(LogTemp, Error, TEXT("NightmareDevCharacter expects EnhancedInputComponent (check DefaultInput.ini)."));
		return;
	}

	EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ANightmareDevCharacter::Move);
	EIC->BindAction(MoveAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::StruggleStarted);
	EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ANightmareDevCharacter::Look);
	EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::StartJump);
	EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ANightmareDevCharacter::StopJump);
	EIC->BindAction(CollectAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::TryCollectNearbyPickups);
	EIC->BindAction(UseSlot0Action, ETriggerEvent::Started, this, &ANightmareDevCharacter::UseSlot0);
	EIC->BindAction(UseSlot1Action, ETriggerEvent::Started, this, &ANightmareDevCharacter::UseSlot1);
	EIC->BindAction(UseSlot2Action, ETriggerEvent::Started, this, &ANightmareDevCharacter::UseSlot2);
	EIC->BindAction(FireAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::TryFireProjectile);
	EIC->BindAction(FireAction, ETriggerEvent::Completed, this, &ANightmareDevCharacter::StopFireProjectile);
	EIC->BindAction(ToggleViewAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::ToggleCameraView);
	EIC->BindAction(RollAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::StartRoll);
	EIC->BindAction(ReloadAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::TryReload);
	EIC->BindAction(GrenadeAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::TryThrowGrenade);
}

void ANightmareDevCharacter::Move(const FInputActionValue& Value)
{
	if (IsDeathFallActive()) { return; } // death camera/input lock
	const FVector2D Axis = Value.Get<FVector2D>();
	if (Controller == nullptr)
	{
		return;
	}

	const FRotator YawRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	AddMovementInput(Forward, Axis.Y);
	AddMovementInput(Right, Axis.X);
	const FVector InputDir = Forward * Axis.Y + Right * Axis.X;
	if (!InputDir.IsNearlyZero())
	{
		LastMoveInputDirection = InputDir.GetSafeNormal2D();
	}
}

void ANightmareDevCharacter::Look(const FInputActionValue& Value)
{
	if (IsDeathFallActive()) { return; } // death camera lock
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(ComputeLookPitchInput(Axis.Y, bInvertLookY));
}

void ANightmareDevCharacter::TryCollectNearbyPickups()
{
	if (!HasAuthority())
	{
		ServerTryCollectNearbyPickups();
		return;
	}
	CollectNearbyPickupsAuthority();
}

void ANightmareDevCharacter::ServerTryCollectNearbyPickups_Implementation()
{
	if (!IsGameplaySimulationActive())
	{
		return;
	}
	CollectNearbyPickupsAuthority();
}

void ANightmareDevCharacter::CollectNearbyPickupsAuthority()
{
	if (IsDeathFallActive() || !Inventory || !GetWorld())
	{
		return;
	}

	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ANightmarePickupActor::StaticClass(), Found);
	const FVector MyLocation = GetActorLocation();
	const float RadiusSq = CollectRadius * CollectRadius;
	int32 NearbyUncollected = 0;
	int32 CollectedCount = 0;
	TArray<FNightmareItemDef> CollectedDefs;
	int32 RejectedFull = 0;
	int32 RejectedTouchOnly = 0;

	for (AActor* Actor : Found)
	{
		ANightmarePickupActor* Pickup = Cast<ANightmarePickupActor>(Actor);
		if (!Pickup || Pickup->IsCollected())
		{
			continue;
		}
		if (FVector::DistSquared(MyLocation, Pickup->GetActorLocation()) > RadiusSq)
		{
			continue;
		}

		++NearbyUncollected;
		if (Pickup->IsWeaponPickup())
		{
			// Weapon swap: collect-only, old mode drops at feet.
			const ENightmareWeaponMode NewMode = Pickup->GetWeaponMode();
			if (SwapWeaponModeAuthority(NewMode, true))
			{
				Pickup->MarkWeaponCollected();
				++CollectedCount;
			}
			continue;
		}
		if (Pickup->GetItemDef().InteractMode != ENightmareItemInteractMode::HoldToUse)
		{
			++RejectedTouchOnly;
			continue;
		}
		if (Inventory->IsFull())
		{
			++RejectedFull;
			continue;
		}
		const FNightmareItemDef DefBefore = Pickup->GetItemDef();
		if (Pickup->TryCollectInto(Inventory))
		{
			++CollectedCount;
			CollectedDefs.Add(DefBefore);
		}
		else if (Inventory->IsFull())
		{
			++RejectedFull;
		}
	}

	if (CollectedDefs.Num() > 0)
	{
		FString Toast;
		FLinearColor ToastColor = FLinearColor::White;
		for (const FNightmareItemDef& Def : CollectedDefs)
		{
			const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(Def);
			if (!Toast.IsEmpty()) { Toast += TEXT("、"); }
			Toast += FString::Printf(TEXT("撿到 %s %s"), *Pres.ItemName, *Pres.Label);
			ToastColor = Pres.Color;
		}
		Toast += TEXT("（按 1/2/3 直接使用）");
		UE_LOG(LogTemp, Display, TEXT("NET collect ok count=%d owner=%s"), CollectedCount, *GetName());
		DeliverHudFeedback(Toast, ToastColor, 1);
	}
	else if (RejectedFull > 0 || (NearbyUncollected > 0 && Inventory->IsFull()))
	{
		DeliverHudFeedback(TEXT("物品欄已滿，無法撿取"), FLinearColor(1.0f, 0.55f, 0.15f, 1.0f), 0);
	}
	else if (RejectedTouchOnly > 0)
	{
		DeliverHudFeedback(TEXT("觸碰型物品：直接走過去觸碰"), FLinearColor(1.0f, 0.85f, 0.4f, 1.0f), 0);
	}
}

void ANightmareDevCharacter::TryUseSelectedInventorySlot()
{
	ClampSelectedInventorySlot();
	TryUseInventorySlot(SelectedInventorySlot);
}

void ANightmareDevCharacter::TryUseInventorySlot(int32 SlotIndex)
{
	SelectInventorySlot(SlotIndex);
	if (!HasAuthority())
	{
		ServerTryUseInventorySlot(SelectedInventorySlot);
		return;
	}
	UseInventorySlotAuthority(SelectedInventorySlot);
}

void ANightmareDevCharacter::ServerTryUseInventorySlot_Implementation(int32 SlotIndex)
{
	if (!IsGameplaySimulationActive())
	{
		return;
	}
	UseInventorySlotAuthority(SlotIndex);
}

void ANightmareDevCharacter::UseInventorySlotAuthority(int32 SlotIndex)
{
	if (IsDeathFallActive() || !Inventory || !Stamina)
	{
		return;
	}
	SelectInventorySlot(SlotIndex);
	SlotIndex = SelectedInventorySlot;
	const UNightmareItemInstance* Held = Inventory->GetSlotItem(SlotIndex);
	const FNightmareItemDef HeldDef = Held ? Held->GetDef() : FNightmareItemDef();
	const bool bUsed = Inventory->TryUseSlot(SlotIndex, Stamina, PlayerEffects);
	if (bUsed)
	{
		const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(HeldDef);
		UE_LOG(LogTemp, Display, TEXT("NET use ok slot=%d owner=%s"), SlotIndex, *GetName());
		DeliverHudFeedback(
			FString::Printf(TEXT("使用 %s %s"), *Pres.ItemName, *Pres.Label), Pres.Color, 2);
	}
	else
	{
		DeliverHudFeedback(
			FString::Printf(TEXT("欄位 %d 是空的"), SlotIndex + 1),
			FLinearColor(1.0f, 0.55f, 0.15f, 1.0f), 0);
	}
}

void ANightmareDevCharacter::DeliverHudFeedback(const FString& Text, const FLinearColor& Color, int32 SfxKind)
{
	++HudFeedbackCount;
	if (IsLocallyControlled() || !GetWorld() || GetWorld()->GetNetMode() == NM_Standalone)
	{
		if (SfxKind == 1) { UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::Pickup); }
		else if (SfxKind == 2) { UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::UseItem); }
		ShowHudToast(Text, Color);
		RefreshStatusHud();
	}
	else
	{
		ClientShowHudFeedback(Text, Color, SfxKind);
	}
}

void ANightmareDevCharacter::ClientShowHudFeedback_Implementation(const FString& Text, FLinearColor Color, int32 SfxKind)
{
	++HudFeedbackCount;
	if (SfxKind == 1) { UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::Pickup); }
	else if (SfxKind == 2) { UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::UseItem); }
	ShowHudToast(Text, Color);
	RefreshStatusHud();
	UE_LOG(LogTemp, Display, TEXT("NET feedback %s"), *Text);
}

void ANightmareDevCharacter::ShowHudToast(const FString& Text, const FLinearColor& Color)
{
	if (!IsLocallyControlled())
	{
		return;
	}
	EnsureStatusHudWidget();
	if (StatusHudWidget)
	{
		StatusHudWidget->ShowToast(Text, Color);
	}
	UE_LOG(LogTemp, Display, TEXT("HUDTOAST %s"), *Text);
}

void ANightmareDevCharacter::ShowHudAnnouncement(
	const FString& Title, const FString& Subtitle, const FLinearColor& Color)
{
	if (!IsLocallyControlled())
	{
		return;
	}
	EnsureStatusHudWidget();
	if (StatusHudWidget)
	{
		StatusHudWidget->ShowAnnouncement(Title, Subtitle, Color);
	}
	UE_LOG(LogTemp, Display, TEXT("HUDANNOUNCE %s | %s"), *Title, *Subtitle);
}

void ANightmareDevCharacter::NotifyTouchItemApplied(const FNightmareItemDef& Def)
{
	if (HasAuthority() && !IsLocallyControlled()
		&& GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
	{
		ClientNotifyTouchItemApplied(Def);
		return;
	}
	if (IsLocallyControlled())
	{
		UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::Pickup);
	}
	const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(Def);
	ShowHudToast(
		FString::Printf(TEXT("觸碰 %s %s"), *Pres.ItemName, *Pres.Label), Pres.Color);
	RefreshStatusHud();
}

void ANightmareDevCharacter::ClientNotifyTouchItemApplied_Implementation(FNightmareItemDef Def)
{
	NotifyTouchItemApplied(Def);
}

void ANightmareDevCharacter::ApplyKnockbackFrom(const FVector& SourceLocation, float HorizontalSpeed, float UpSpeed)
{
	if (IsDeathFallActive()) { return; } // the falling body stays put
	if (HasAuthority() && !IsLocallyControlled()
		&& GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
	{
		ClientApplyKnockback(FVector_NetQuantize(SourceLocation), HorizontalSpeed, UpSpeed);
		return;
	}
	NightmareItemEffectApply::ApplyHitKnockback(this, SourceLocation, HorizontalSpeed, UpSpeed);
}

void ANightmareDevCharacter::ClientApplyKnockback_Implementation(FVector_NetQuantize SourceLocation, float HorizontalSpeed, float UpSpeed)
{
	NightmareItemEffectApply::ApplyHitKnockback(this, FVector(SourceLocation), HorizontalSpeed, UpSpeed);
}

void ANightmareDevCharacter::ClientNotifyHurt_Implementation()
{
	UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::PlayerHurt);
}

FQuat ANightmareDevCharacter::ComputeRollVisualQuat(
	float Alpha, float ActorYawDegrees, const FVector& RollDirection)
{
	// Conjugate the forward somersault pitch by the yaw offset
	// between aim facing and travel direction: pitch axis ends
	// up perpendicular to RollDirection in actor space. Offset 0
	// (roll toward the crosshair) reduces to the plain pitch.
	const float YawOffset = RollDirection.Rotation().Yaw - ActorYawDegrees;
	const FQuat YawQuat = FRotator(0.0f, YawOffset, 0.0f).Quaternion();
	const FQuat PitchQuat = FRotator(-360.0f * Alpha, 0.0f, 0.0f).Quaternion();
	return YawQuat * PitchQuat * YawQuat.Inverse();
}

bool ANightmareDevCharacter::TryStartRoll(const FVector& Direction)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (Direction.IsNearlyZero() || IsRolling() || IsDeathFallActive() || Now < RollCooldownUntilTime
		|| (!IsGameplaySimulationActive() && AnimPreviewSpeed < 0.0f))
	{
		return false;
	}
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (Movement->IsFalling())
		{
			return false;
		}
	}
	RollDirection = Direction.GetSafeNormal2D();
	RollStartTime = Now;
	RollUntilTime = Now + 0.65f;
	RollCooldownUntilTime = Now + 1.05f;
	++RollsPerformed;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->Velocity = RollDirection * 1100.0f;
	}
	// Do NOT face the roll direction: the body always faces the
	// aim yaw (see constructor). UpdateRollVisual pitches the
	// mesh around the axis perpendicular to RollDirection, so
	// strafe/back rolls still somersault toward travel while the
	// actor (and gun) stay on the crosshair.
	UNightmareSfxSubsystem::PlaySfxAtLocation(
		this, ENightmareSfx::RollCloth, GetActorLocation());
	UE_LOG(LogTemp, Display, TEXT("ROLL start dir=%s count=%d"),
		*RollDirection.ToCompactString(), RollsPerformed);
	if (GetWorld() && GetWorld()->GetNetMode() != NM_Standalone)
	{
		if (HasAuthority())
		{
			MulticastStartRollVisual(FVector_NetQuantizeNormal(RollDirection));
		}
		else
		{
			ServerStartRoll(FVector_NetQuantizeNormal(RollDirection));
		}
	}
	return true;
}

void ANightmareDevCharacter::ServerStartRoll_Implementation(FVector_NetQuantizeNormal Direction)
{
	if (!IsGameplaySimulationActive() || FVector(Direction).IsNearlyZero())
	{
		return;
	}
	MulticastStartRollVisual(Direction);
}

void ANightmareDevCharacter::MulticastStartRollVisual_Implementation(FVector_NetQuantizeNormal Direction)
{
	if (IsLocallyControlled() || !GetWorld())
	{
		return; // owner already rolling with velocity + visual
	}
	RollDirection = FVector(Direction).GetSafeNormal2D();
	const float Now = GetWorld()->GetTimeSeconds();
	RollStartTime = Now;
	RollUntilTime = Now + 0.65f;
	RollCooldownUntilTime = Now + 1.05f;
	++RollsPerformed;
	UE_LOG(LogTemp, Display, TEXT("NET roll visual pawn=%s count=%d"), *GetName(), RollsPerformed);
}

bool ANightmareDevCharacter::IsRolling() const
{
	return RollUntilTime > 0.0f && GetWorld() && GetWorld()->GetTimeSeconds() < RollUntilTime;
}

float ANightmareDevCharacter::GetRollCooldownRemaining() const
{
	if (!GetWorld())
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, RollCooldownUntilTime - GetWorld()->GetTimeSeconds());
}

void ANightmareDevCharacter::StartRoll()
{
	FVector Direction = LastMoveInputDirection;
	if (Direction.IsNearlyZero() && Controller)
	{
		Direction = FRotator(0.0f, Controller->GetControlRotation().Yaw, 0.0f).Vector();
	}
	TryStartRoll(Direction);
}

void ANightmareDevCharacter::UpdateRollVisual()
{
	if (!bSkeletalVisual || !GetMesh())
	{
		return;
	}
	USkeletalMeshComponent* BodyMesh = GetMesh();
	const FQuat BaseYaw = FRotator(0.0f, -90.0f, 0.0f).Quaternion();
	if (Weapon)
	{
		Weapon->SetRollAlpha(IsRolling()
			? FMath::Clamp((GetWorld()->GetTimeSeconds() - RollStartTime) / 0.65f, 0.0f, 1.0f)
			: -1.0f);
	}
	if (!IsRolling())
	{
		// Restore rest transform once the roll ends.
		if (BodyMesh->GetRelativeRotation() != FRotator(0.0f, -90.0f, 0.0f))
		{
			BodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
			BodyMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
			for (USkeletalMeshComponent* Follower : {SurvivorClothingMesh, SurvivorShoesMesh})
			{
				if (Follower)
				{
					Follower->SetRelativeLocation(BodyMesh->GetRelativeLocation());
					Follower->SetRelativeRotation(BodyMesh->GetRelativeRotation());
				}
			}
		}
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Alpha = FMath::Clamp((Now - RollStartTime) / 0.65f, 0.0f, 1.0f);
	// Tucked-ball roll around the capsule centre. The actor faces
	// the aim yaw, not the roll direction, so the pitch axis is
	// the horizontal axis perpendicular to RollDirection (see
	// ComputeRollVisualQuat, recomputed per tick so mouse turns
	// mid-roll do not skew the somersault). Mesh origin offset
	// counter-rotated so the body centre stays at capsule centre.
	// Limbs play the RollTuck clip (knees to chest, arms hugging
	// shins, chin tucked, rounded back), not straight-limb
	// somersault.
	const FQuat RollQuat = ComputeRollVisualQuat(
		Alpha, GetActorRotation().Yaw, RollDirection);
	const FQuat RelQuat = RollQuat * BaseYaw;
	const FVector CenterOffset = RollQuat.RotateVector(FVector(0.0f, 0.0f, 88.0f));
	BodyMesh->SetRelativeLocation(-CenterOffset);
	BodyMesh->SetRelativeRotation(RelQuat.Rotator());
	for (USkeletalMeshComponent* Follower : {SurvivorClothingMesh, SurvivorShoesMesh})
	{
		if (Follower)
		{
			Follower->SetRelativeLocation(BodyMesh->GetRelativeLocation());
			Follower->SetRelativeRotation(BodyMesh->GetRelativeRotation());
		}
	}
	// Keep roll velocity through the roll (friction / MaxWalkSpeed
	// clamp would kill it, especially at low frame rates).
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->Velocity = RollDirection * 1100.0f + FVector(0, 0, Movement->Velocity.Z);
	}
}

void ANightmareDevCharacter::NotifyProjectileHitEnemy()
{
	if (StatusHudWidget)
	{
		StatusHudWidget->ShowHitmarker();
	}
}

void ANightmareDevCharacter::ServerFireProjectile_Implementation(
	FVector_NetQuantizeNormal Direction, FVector_NetQuantize SpawnLocation,
	int32 SpreadSeed)
{
	// Host spawns replicated projectiles; client aim is a request.
	// Each burst/auto shot arrives as its own RPC and consumes its
	// own round; shotgun arrives once and spawns all pellets.
	if (!IsGameplaySimulationActive() || IsDeathFallActive()
		|| !ProjectileClass || !GetWorld())
	{
		return;
	}
	const FVector Dir = FVector(Direction).GetSafeNormal();
	if (Dir.IsNearlyZero()
		|| FVector::Dist(FVector(SpawnLocation), GetActorLocation()) > 600.0f)
	{
		return;
	}
	const FNightmareWeaponParams Params = NightmareWeapon::ParamsFor(WeaponMode);
	if (FireCooldownRemaining > 0.0f || IsRolling())
	{
		return;
	}
	if (Ammo && !Ammo->TryConsumeRound())
	{
		return;
	}
	++ShotsFired;
	// Slight tolerance so network jitter cannot eat a burst shot.
	FireCooldownRemaining = Params.ShotInterval * 0.75f;
	if (Weapon)
	{
		Weapon->PlayFireFX(Dir);
	}
	UNightmareSfxSubsystem::PlaySfxAtLocation(
		this, ENightmareSfx::RifleFire, FVector(SpawnLocation));
	SpawnProjectilesAuthority(Dir, FVector(SpawnLocation), SpreadSeed,
		BurstShotIndex++);
}

void ANightmareDevCharacter::TryThrowGrenade()
{
	if (!IsGameplaySimulationActive() || GrenadeCooldownRemaining > 0.0f
		|| IsRolling() || IsDeathFallActive() || !FollowCamera)
	{
		return;
	}
	if (Ammo && !Ammo->TryConsumeGrenade())
	{
		ShowHudToast(TEXT("手榴彈已用完"),
			FLinearColor(1.0f, 0.55f, 0.15f, 1.0f));
		return;
	}
	GrenadeCooldownRemaining = 0.6f;
	// Eject straight along the crosshair from just in front of the
	// chest; no throw animation by design.
	const FVector Direction = FollowCamera->GetComponentRotation().Vector();
	const FVector SpawnLoc = GetActorLocation() + FVector(0.0f, 0.0f, 55.0f)
		+ Direction * 70.0f;
	if (!HasAuthority())
	{
		ServerThrowGrenade(FVector_NetQuantizeNormal(Direction),
			FVector_NetQuantize(SpawnLoc));
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ANightmareGrenadeActor* Grenade = GetWorld()->SpawnActor<ANightmareGrenadeActor>(
			ANightmareGrenadeActor::StaticClass(), SpawnLoc, Direction.Rotation(), Params))
	{
		Grenade->Launch(Direction);
	}
}

void ANightmareDevCharacter::ServerThrowGrenade_Implementation(
	FVector_NetQuantizeNormal Direction, FVector_NetQuantize SpawnLocation)
{
	if (!IsGameplaySimulationActive() || IsDeathFallActive() || !GetWorld()
		|| GrenadeCooldownRemaining > 0.0f || IsRolling())
	{
		return;
	}
	const FVector Dir = FVector(Direction).GetSafeNormal();
	if (Dir.IsNearlyZero()
		|| FVector::Dist(FVector(SpawnLocation), GetActorLocation()) > 600.0f)
	{
		return;
	}
	// Host validates the per-player stock; the client's local
	// consume is prediction, replicated count corrects divergence.
	if (Ammo && !Ammo->TryConsumeGrenade())
	{
		return;
	}
	GrenadeCooldownRemaining = 0.6f;
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ANightmareGrenadeActor* Grenade = GetWorld()->SpawnActor<ANightmareGrenadeActor>(
			ANightmareGrenadeActor::StaticClass(), FVector(SpawnLocation),
			Dir.Rotation(), Params))
	{
		Grenade->Launch(Dir);
	}
}

void ANightmareDevCharacter::StruggleStarted() { ServerStruggle(); }
void ANightmareDevCharacter::ServerStruggle_Implementation()
{
	// Observer grab: each directional press counts toward escape
	// (3 presses cut 1s). Only matters while actually held.
	for (TActorIterator<ANightmareSpectatorPawn> It(GetWorld()); It; ++It)
	{
		It->ServerStruggleInput();
	}
	// Special tentacle drag: same directional presses escape it.
	for (TActorIterator<ANightmareEnemyActor> It(GetWorld()); It; ++It)
	{
		It->RegisterStruggle(this);
	}
}
