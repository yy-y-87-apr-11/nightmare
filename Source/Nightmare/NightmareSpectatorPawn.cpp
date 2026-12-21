// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareSpectatorPawn.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "Components/InputComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

ANightmareSpectatorPawn::ANightmareSpectatorPawn()
{
	bReplicates = true;
	SetReplicateMovement(true);
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Movement = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("Movement"));
	Movement->MaxSpeed = 1200.0f;
	Movement->Acceleration = 4000.0f;
	Movement->Deceleration = 4000.0f;
	// No collision at all: observers float through the world, cannot block
	// or be blocked, and enemies/pickups never interact with them.
	SetActorEnableCollision(false);
}
void ANightmareSpectatorPawn::EnsureInputAssets()
{
	if (MoveAction) { return; }
	MoveAction = NewObject<UInputAction>(this, TEXT("IA_SpectatorMove"), RF_Transient);
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	LookAction = NewObject<UInputAction>(this, TEXT("IA_SpectatorLook"), RF_Transient);
	LookAction->ValueType = EInputActionValueType::Axis2D;
	UpAction = NewObject<UInputAction>(this, TEXT("IA_SpectatorUp"), RF_Transient);
	UpAction->ValueType = EInputActionValueType::Axis1D;
	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Spectator"), RF_Transient);
	auto AddAxis2D = [this](UInputAction* Action, const FKey& Key, bool bNegate, bool bSwizzle)
	{
		FEnhancedActionKeyMapping& M = MappingContext->MapKey(Action, Key);
		if (bSwizzle)
		{
			UInputModifierSwizzleAxis* S = NewObject<UInputModifierSwizzleAxis>(MappingContext);
			S->Order = EInputAxisSwizzle::YXZ;
			M.Modifiers.Add(S);
		}
		if (bNegate)
		{
			M.Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
		}
	};
	AddAxis2D(MoveAction, EKeys::W, false, true);
	AddAxis2D(MoveAction, EKeys::S, true, true);
	AddAxis2D(MoveAction, EKeys::D, false, false);
	AddAxis2D(MoveAction, EKeys::A, true, false);
	MappingContext->MapKey(LookAction, EKeys::Mouse2D);
	MappingContext->MapKey(UpAction, EKeys::SpaceBar);
	FEnhancedActionKeyMapping& Down = MappingContext->MapKey(UpAction, EKeys::LeftControl);
	Down.Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
}
void ANightmareSpectatorPawn::AddMappingContext()
{
	EnsureInputAssets();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Sub->AddMappingContext(MappingContext, 1);
		}
	}
}
void ANightmareSpectatorPawn::PawnClientRestart()
{
	Super::PawnClientRestart();
	AddMappingContext();
}
void ANightmareSpectatorPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	EnsureInputAssets();
	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ANightmareSpectatorPawn::Move);
		EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ANightmareSpectatorPawn::Look);
		EIC->BindAction(UpAction, ETriggerEvent::Triggered, this, &ANightmareSpectatorPawn::MoveUp);
	}
}
void ANightmareSpectatorPawn::Move(const FInputActionValue& Value)
{
	if (!Controller) { return; }
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator Rot = Controller->GetControlRotation();
	AddMovementInput(Rot.Vector(), Axis.Y);
	AddMovementInput(FRotationMatrix(FRotator(0, Rot.Yaw, 0)).GetUnitAxis(EAxis::Y), Axis.X);
}
void ANightmareSpectatorPawn::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}
void ANightmareSpectatorPawn::MoveUp(const FInputActionValue& Value)
{
	AddMovementInput(FVector::UpVector, Value.Get<float>());
}
