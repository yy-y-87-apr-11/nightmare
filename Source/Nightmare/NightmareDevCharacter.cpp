// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareDevCharacter.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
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
#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "NightmareMatchComponent.h"
#include "NightmarePickupActor.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareProjectileActor.h"
#include "NightmareSpawnScheduler.h"
#include "NightmareStaminaComponent.h"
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

	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/Characters/Characters_Lis/Characters_Lis/SkeletalMeshes/Lis.Lis")))
	{
		GetMesh()->SetSkeletalMesh(SK);
		GetMesh()->SetRelativeLocation(FVector(0, 0, -88));
		GetMesh()->SetRelativeRotation(FRotator(0, -90, 0));
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GrayboxBody->SetVisibility(false);
		GrayboxHead->SetVisibility(false);
		if (UAnimSequence* Anim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Art/Characters/Characters_Lis/Characters_Lis/SkeletalMeshes/Characters_LisIdle.Characters_LisIdle")))
		{
			GetMesh()->PlayAnimation(Anim, true);
		}
	}

	Stamina = CreateDefaultSubobject<UNightmareStaminaComponent>(TEXT("NightmareStamina"));
	Inventory = CreateDefaultSubobject<UNightmareInventoryComponent>(TEXT("NightmareInventory"));
	Match = CreateDefaultSubobject<UNightmareMatchComponent>(TEXT("NightmareMatch"));
	PlayerEffects = CreateDefaultSubobject<UNightmarePlayerEffectComponent>(TEXT("NightmarePlayerEffects"));

	ApplyCameraView();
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
	return GrayboxBody && GrayboxBody->bOwnerNoSee;
}

void ANightmareDevCharacter::SetTestModeHud(bool bEnabled)
{
	bTestModeHud = bEnabled;
}

void ANightmareDevCharacter::EnsureInputAssets()
{
	if (MoveAction && LookAction && JumpAction && CollectAction && UseSelectedSlotAction && SelectSlot0Action
		&& SelectSlot1Action && SelectSlot2Action && FireAction && ToggleViewAction && MappingContext)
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

	if (IsGameplaySimulationActive())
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
	if (!IsGameplaySimulationActive())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !FollowCamera || !ProjectileClass)
	{
		return;
	}

	const FRotator AimRot = FollowCamera->GetComponentRotation();
	const FVector Direction = AimRot.Vector();
	const FVector SpawnLoc = FollowCamera->GetComponentLocation() + Direction * ProjectileSpawnForwardOffset;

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
		if (Pickup->TryCollectInto(Inventory))
		{
			++CollectedCount;
		}
		else if (Inventory->IsFull())
		{
			++RejectedFull;
		}
	}

	if (bTestModeHud && GEngine)
	{
		if (CollectedCount > 0)
		{
			GEngine->AddOnScreenDebugMessage(
				200,
				2.0f,
				FColor::Green,
				FString::Printf(TEXT("Collected %d item(s)"), CollectedCount));
		}
		else if (RejectedFull > 0 || (NearbyUncollected > 0 && Inventory->IsFull()))
		{
			GEngine->AddOnScreenDebugMessage(200, 1.5f, FColor::Orange, TEXT("Inventory full — cannot collect"));
		}
		else if (RejectedTouchOnly > 0 && CollectedCount == 0)
		{
			GEngine->AddOnScreenDebugMessage(200, 1.5f, FColor::Orange, TEXT("Nearby item is TouchInstant — walk into it"));
		}
		else
		{
			GEngine->AddOnScreenDebugMessage(200, 1.5f, FColor::Orange, TEXT("Nothing to collect"));
		}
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
	const float StaminaBefore = Stamina->GetCurrentStamina();
	const bool bUsed = Inventory->TryUseSlot(SlotIndex, Stamina, PlayerEffects);
	if (bTestModeHud && GEngine)
	{
		if (bUsed)
		{
			const float Delta = Stamina->GetCurrentStamina() - StaminaBefore;
			GEngine->AddOnScreenDebugMessage(
				201,
				2.0f,
				FColor::Green,
				FString::Printf(
					TEXT("Used slot%d  stamina %+0.1f -> %.1f"),
					SlotIndex,
					Delta,
					Stamina->GetCurrentStamina()));
		}
		else
		{
			GEngine->AddOnScreenDebugMessage(
				201,
				1.5f,
				FColor::Orange,
				FString::Printf(TEXT("Use slot%d failed (empty?)"), SlotIndex));
		}
	}
}
