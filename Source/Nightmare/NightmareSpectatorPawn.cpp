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
	// The view must turn with the mouse exactly as in life. Without this
	// the camera keeps the death facing while control rotation moves
	// invisibly, so WASD feels stuck on the death direction (PIE
	// 2026-12-27). Pawn tick is off, so FaceRotation never runs; the
	// camera component following control rotation is the mechanism.
	Camera->bUsePawnControlRotation = true;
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
	// No ascend/descend keys: gravity off only, controls unchanged.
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
	}
}
void ANightmareSpectatorPawn::Move(const FInputActionValue& Value)
{
	if (!Controller) { return; }
	const FVector2D Axis = Value.Get<FVector2D>();
	// CS-style spectator flight (user PIE 2026-12-27): W flies along
	// the full view direction including pitch (look up = climb, look
	// down = descend), S reverses, A/D strafe horizontally. No
	// ascend/descend keys; the mouse aims the flight.
	const FRotationMatrix ViewMatrix(Controller->GetControlRotation());
	AddMovementInput(ViewMatrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(ViewMatrix.GetUnitAxis(EAxis::Y), Axis.X);
}
void ANightmareSpectatorPawn::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}
