// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareDevCharacter.h"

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
#include "NightmareHudLayout.h"
#include "NightmareHudWidget.h"
#include "NightmareItemPresentation.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "NightmareMatchComponent.h"
#include "NightmarePickupActor.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareProjectileActor.h"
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

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 700.0f;
	GetCharacterMovement()->AirControl = 0.35f;

	GetCapsuleComponent()->SetGenerateOverlapEvents(true);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->bUsePawnControlRotation = true;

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
		// No jump clip in the pack; airborne falls back to Idle.
		AnimAirborne = nullptr;
		if (BodyAsset && ClothingAsset && ShoesAsset && AnimIdle && AnimWalk && AnimRun)
		{
			bSkeletalVisual = true;
			USkeletalMeshComponent* BodyMesh = GetMesh();
			BodyMesh->SetSkeletalMesh(BodyAsset);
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
	Weapon = CreateDefaultSubobject<UNightmareWeaponComponent>(TEXT("NightmareWeapon"));

	ApplyCameraView();
}

ANightmareDevCharacter::ELocomotionAnim ANightmareDevCharacter::SelectLocomotionAnim(
	float Speed2D, bool bAirborne)
{
	if (bAirborne)
	{
		return ELocomotionAnim::Airborne;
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

FString ANightmareDevCharacter::GetCurrentAnimName() const
{
	return CurrentAnim ? CurrentAnim->GetName() : FString(TEXT("<none>"));
}

void ANightmareDevCharacter::UpdateSkeletalAnimation()
{
	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (!BodyMesh)
	{
		return;
	}
	float Speed = GetVelocity().Size2D();
	if (AnimPreviewSpeed >= 0.0f)
	{
		Speed = FMath::Max(Speed, AnimPreviewSpeed);
	}
	const bool bAirborne = GetCharacterMovement() && GetCharacterMovement()->IsFalling()
		&& AnimPreviewSpeed < 0.0f;
	UAnimSequence* Clip = AnimIdle;
	float PlayRate = 1.0f;
	switch (IsRolling() ? ELocomotionAnim::Roll : SelectLocomotionAnim(Speed, bAirborne))
	{
	case ELocomotionAnim::Airborne:
		Clip = AnimAirborne ? AnimAirborne : AnimIdle;
		break;
	case ELocomotionAnim::Walk:
		Clip = AnimAimWalk ? AnimAimWalk : AnimWalk;
		PlayRate = FMath::Clamp(Speed / 220.0f, 0.6f, 1.6f);
		break;
	case ELocomotionAnim::Run:
		// Hand-keyed Run clip bends limbs implausibly; reuse the CMU
		// mocap Walk clip at a higher rate for anatomically sane gait.
		Clip = AnimAimWalk ? AnimAimWalk : AnimWalk;
		PlayRate = FMath::Clamp(Speed / 300.0f, 1.4f, 2.2f);
		break;
	case ELocomotionAnim::Roll:
		// Tucked-ball pose (knees to chest, arms hugging shins, chin
		// tucked); clip is 2.5s, rate maps it onto the 0.65s roll.
		Clip = AnimRoll ? AnimRoll : (AnimAimWalk ? AnimAimWalk : AnimWalk);
		PlayRate = AnimRoll ? (2.5f / 0.65f) : 1.6f;
		break;
	default:
		Clip = AnimAim ? AnimAim : AnimIdle;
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
	SelectedInventorySlot = 0;

	ClampSelectedInventorySlot();
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
}

void ANightmareDevCharacter::ApplyCameraView()
{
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
	if (MoveAction && LookAction && JumpAction && CollectAction && UseSelectedSlotAction && SelectSlot0Action
		&& SelectSlot1Action && SelectSlot2Action && FireAction && ToggleViewAction && RollAction && MappingContext)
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

	UseSelectedSlotAction = NewObject<UInputAction>(this, TEXT("IA_DevUseSelectedSlot"), RF_Transient);
	UseSelectedSlotAction->ValueType = EInputActionValueType::Boolean;

	SelectSlot0Action = NewObject<UInputAction>(this, TEXT("IA_DevSelectSlot0"), RF_Transient);
	SelectSlot0Action->ValueType = EInputActionValueType::Boolean;

	SelectSlot1Action = NewObject<UInputAction>(this, TEXT("IA_DevSelectSlot1"), RF_Transient);
	SelectSlot1Action->ValueType = EInputActionValueType::Boolean;

	SelectSlot2Action = NewObject<UInputAction>(this, TEXT("IA_DevSelectSlot2"), RF_Transient);
	SelectSlot2Action->ValueType = EInputActionValueType::Boolean;

	FireAction = NewObject<UInputAction>(this, TEXT("IA_DevFire"), RF_Transient);
	FireAction->ValueType = EInputActionValueType::Boolean;

	ToggleViewAction = NewObject<UInputAction>(this, TEXT("IA_DevToggleView"), RF_Transient);
	ToggleViewAction->ValueType = EInputActionValueType::Boolean;

	RollAction = NewObject<UInputAction>(this, TEXT("IA_DevRoll"), RF_Transient);
	RollAction->ValueType = EInputActionValueType::Boolean;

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
	MappingContext->MapKey(UseSelectedSlotAction, EKeys::F);
	MappingContext->MapKey(SelectSlot0Action, EKeys::One);
	MappingContext->MapKey(SelectSlot1Action, EKeys::Two);
	MappingContext->MapKey(SelectSlot2Action, EKeys::Three);
	MappingContext->MapKey(FireAction, EKeys::LeftMouseButton);
	MappingContext->MapKey(ToggleViewAction, EKeys::V);
	MappingContext->MapKey(RollAction, EKeys::LeftShift);
	MappingContext->MapKey(RollAction, EKeys::C);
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

void ANightmareDevCharacter::SyncProjectileDefaultsFromBaselines()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		ProjectileSpeed = ANightmareProjectileActor::ComputeDefaultSpeed(Movement->MaxWalkSpeed);
	}
	if (Stamina)
	{
		ProjectileDamage = ANightmareProjectileActor::ComputeDefaultDamage(Stamina->GetMaxStamina());
	}
}

void ANightmareDevCharacter::BeginPlay()
{
	Super::BeginPlay();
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

	ClampSelectedInventorySlot();
	FireCooldownRemaining = FMath::Max(0.0f, FireCooldownRemaining - DeltaSeconds);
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

void ANightmareDevCharacter::SelectSlot0() { SelectInventorySlot(0); }
void ANightmareDevCharacter::SelectSlot1() { SelectInventorySlot(1); }
void ANightmareDevCharacter::SelectSlot2() { SelectInventorySlot(2); }

void ANightmareDevCharacter::StartJump() { Jump(); }
void ANightmareDevCharacter::StopJump() { StopJumping(); }

void ANightmareDevCharacter::TryFireProjectile()
{
	if (!IsGameplaySimulationActive() || FireCooldownRemaining > 0.0f || IsRolling())
	{
		return;
	}
	FireCooldownRemaining = 0.32f; // bolt-action cadence

	UWorld* World = GetWorld();
	if (!World || !FollowCamera || !ProjectileClass)
	{
		return;
	}

	const FRotator AimRot = FollowCamera->GetComponentRotation();
	const FVector Direction = AimRot.Vector();
	// Spawn at the rifle muzzle so tracer origin matches the held gun;
	// fall back to camera-forward when the weapon asset is absent.
	const FVector SpawnLoc = (Weapon && Weapon->IsAttached())
		? Weapon->GetMuzzleLocation() + Direction * 20.0f
		: FollowCamera->GetComponentLocation() + Direction * ProjectileSpawnForwardOffset;
	if (Weapon)
	{
		Weapon->PlayFireFX(Direction);
	}
	AddControllerPitchInput(-0.55f); // recoil kick (look pitch sign: up)
	if (!HasAuthority())
	{
		ServerFireProjectile(FVector_NetQuantizeNormal(Direction), FVector_NetQuantize(SpawnLoc));
		return;
	}

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ANightmareProjectileActor* Projectile = World->SpawnActor<ANightmareProjectileActor>(
		ProjectileClass,
		SpawnLoc,
		AimRot,
		Params);
	if (!Projectile)
	{
		return;
	}

	Projectile->ConfigureProjectile(
		Direction,
		ProjectileSpeed,
		ProjectileDamage,
		ProjectileTrajectory,
		ProjectileHalfExtents);

	if (bTestModeHud && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			203,
			0.5f,
			FColor::White,
			FString::Printf(TEXT("Fire! spd=%.0f dmg=%.0f"), ProjectileSpeed, ProjectileDamage));
	}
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
	Input.CameraViewMode = CameraViewMode;
	Input.CameraShoulder = CameraShoulder;
	Input.ProjectileSpeed = ProjectileSpeed;
	Input.ProjectileDamage = ProjectileDamage;

	UNightmareHudLayout::ApplyInventoryToInput(Input, Inventory, SelectedInventorySlot);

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
	if (StatusHudWidget)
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

void ANightmareDevCharacter::RefreshStatusHud()
{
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
	EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ANightmareDevCharacter::Look);
	EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::StartJump);
	EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ANightmareDevCharacter::StopJump);
	EIC->BindAction(CollectAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::TryCollectNearbyPickups);
	EIC->BindAction(UseSelectedSlotAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::TryUseSelectedInventorySlot);
	EIC->BindAction(SelectSlot0Action, ETriggerEvent::Started, this, &ANightmareDevCharacter::SelectSlot0);
	EIC->BindAction(SelectSlot1Action, ETriggerEvent::Started, this, &ANightmareDevCharacter::SelectSlot1);
	EIC->BindAction(SelectSlot2Action, ETriggerEvent::Started, this, &ANightmareDevCharacter::SelectSlot2);
	EIC->BindAction(FireAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::TryFireProjectile);
	EIC->BindAction(ToggleViewAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::ToggleCameraView);
	EIC->BindAction(RollAction, ETriggerEvent::Started, this, &ANightmareDevCharacter::StartRoll);
}

void ANightmareDevCharacter::Move(const FInputActionValue& Value)
{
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
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(ComputeLookPitchInput(Axis.Y, bInvertLookY));
}

void ANightmareDevCharacter::TryCollectNearbyPickups()
{
	if (!Inventory || !GetWorld())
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
		Toast += TEXT("（1/2/3 選欄，F 使用）");
		ShowHudToast(Toast, ToastColor);
		RefreshStatusHud();
	}
	else if (RejectedFull > 0 || (NearbyUncollected > 0 && Inventory->IsFull()))
	{
		ShowHudToast(TEXT("物品欄已滿，無法撿取"), FLinearColor(1.0f, 0.55f, 0.15f, 1.0f));
	}
	else if (RejectedTouchOnly > 0)
	{
		ShowHudToast(TEXT("觸碰型物品：直接走過去觸碰"), FLinearColor(1.0f, 0.85f, 0.4f, 1.0f));
	}
}

void ANightmareDevCharacter::TryUseSelectedInventorySlot()
{
	if (!Inventory || !Stamina)
	{
		return;
	}

	ClampSelectedInventorySlot();
	const int32 SlotIndex = SelectedInventorySlot;
	const UNightmareItemInstance* Held = Inventory->GetSlotItem(SlotIndex);
	const FNightmareItemDef HeldDef = Held ? Held->GetDef() : FNightmareItemDef();
	const bool bUsed = Inventory->TryUseSlot(SlotIndex, Stamina, PlayerEffects);
	if (bUsed)
	{
		const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(HeldDef);
		ShowHudToast(
			FString::Printf(TEXT("使用 %s %s"), *Pres.ItemName, *Pres.Label), Pres.Color);
	}
	else
	{
		ShowHudToast(
			FString::Printf(TEXT("欄位 %d 是空的"), SlotIndex + 1),
			FLinearColor(1.0f, 0.55f, 0.15f, 1.0f));
	}
	RefreshStatusHud();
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

void ANightmareDevCharacter::NotifyTouchItemApplied(const FNightmareItemDef& Def)
{
	const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(Def);
	ShowHudToast(
		FString::Printf(TEXT("觸碰 %s %s"), *Pres.ItemName, *Pres.Label), Pres.Color);
	RefreshStatusHud();
}

bool ANightmareDevCharacter::TryStartRoll(const FVector& Direction)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (Direction.IsNearlyZero() || IsRolling() || Now < RollCooldownUntilTime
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
	// Face the roll direction so the procedural somersault reads forward.
	SetActorRotation(FRotator(0.0f, RollDirection.Rotation().Yaw, 0.0f));
	UE_LOG(LogTemp, Display, TEXT("ROLL start dir=%s count=%d"),
		*RollDirection.ToCompactString(), RollsPerformed);
	return true;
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
	// Tucked-ball roll around the capsule centre: pitch in actor
	// space (actor faces roll direction), mesh origin offset counter-
	// rotated so the body centre stays at capsule centre. Limbs play
	// the RollTuck clip (knees to chest, arms hugging shins, chin
	// tucked, rounded back), not straight-limb somersault.
	const FQuat RollQuat = FRotator(-360.0f * Alpha, 0.0f, 0.0f).Quaternion();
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

void ANightmareDevCharacter::ServerFireProjectile_Implementation(FVector_NetQuantizeNormal Direction, FVector_NetQuantize SpawnLocation)
{
	// Host spawns the replicated projectile; client aim is only a request.
	if (!IsGameplaySimulationActive() || !ProjectileClass || !GetWorld())
	{
		return;
	}
	const FVector Dir = FVector(Direction).GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		return;
	}
	// Reject spawn points far from the shooter (basic anti-teleport-shot).
	if (FVector::Dist(FVector(SpawnLocation), GetActorLocation()) > 600.0f)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareProjectileActor* Projectile = GetWorld()->SpawnActor<ANightmareProjectileActor>(
		ProjectileClass, FVector(SpawnLocation), Dir.Rotation(), Params);
	if (Projectile)
	{
		Projectile->ConfigureProjectile(Dir, ProjectileSpeed, ProjectileDamage,
			ProjectileTrajectory, ProjectileHalfExtents);
	}
}
