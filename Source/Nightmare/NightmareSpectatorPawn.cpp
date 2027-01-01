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
#include "NightmareSceneLayout.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NightmareCompanionActor.h"
#include "NightmareDevCharacter.h"
#include "NightmareEnemyActor.h"
#include "NightmarePickupActor.h"
#include "NightmarePlayerState.h"
#include "NightmareStaminaComponent.h"
#include "NightmareEnemyHealthComponent.h"
#include "NightmareFlowGameMode.h"
#include "Net/UnrealNetwork.h"
#include "NightmareSfxSubsystem.h"

ANightmareSpectatorPawn::ANightmareSpectatorPawn()
{
	bReplicates = true;
	SetReplicateMovement(true);
	PrimaryActorTick.bCanEverTick = true; // bounds clamp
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
void ANightmareSpectatorPawn::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmareSpectatorPawn, bPossessingRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, PossessedKindRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, PossessedHealthRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, PossessedMaxHealthRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, PossessedStacksRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, bPossessedHoverRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, bPossessedSpecialRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, LeapChargeRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, LeapCooldownRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, LeapPreviewCmRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, bGrabbingRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, PossessChannel01Rep);
	DOREPLIFETIME(ANightmareSpectatorPawn, HoldRemaining01Rep);
	DOREPLIFETIME(ANightmareSpectatorPawn, bCanPossessHeldRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, bGrabAvailableRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, bPunchAvailableRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, PunchHitsRep);
	DOREPLIFETIME(ANightmareSpectatorPawn, PunchSeqRep);
}
FVector ANightmareSpectatorPawn::ClampToSpectatorBounds(const FVector& Location)
{
	namespace Layout = NightmareSceneLayout;
	return FVector(
		FMath::Clamp(Location.X, -Layout::PlayHalfExtentX, Layout::PlayHalfExtentX),
		FMath::Clamp(Location.Y, Layout::PlayMinY, Layout::PlayMaxY),
		FMath::Clamp(Location.Z, MinZ, MaxZ));
}
void ANightmareSpectatorPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority()) { TickIntervention(DeltaSeconds); }
	const FVector Loc = GetActorLocation();
	const FVector Clamped = ClampToSpectatorBounds(Loc);
	if (Clamped != Loc)
	{
		SetActorLocation(Clamped, false, nullptr, ETeleportType::TeleportPhysics);
		// Kill only the outward velocity component per clamped axis so
		// sliding along a wall/floor/ceiling stays smooth, no jitter
		// or sticking; tangential flight is untouched.
		if (Movement)
		{
			FVector V = Movement->Velocity;
			if (Clamped.X != Loc.X && FMath::Sign(V.X) == FMath::Sign(Loc.X)) { V.X = 0.0f; }
			if (Clamped.Y != Loc.Y && ((Loc.Y > Clamped.Y && V.Y > 0.0f) || (Loc.Y < Clamped.Y && V.Y < 0.0f))) { V.Y = 0.0f; }
			if (Clamped.Z != Loc.Z && ((Loc.Z > Clamped.Z && V.Z > 0.0f) || (Loc.Z < Clamped.Z && V.Z < 0.0f))) { V.Z = 0.0f; }
			Movement->Velocity = V;
		}
	}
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
	GrabAction = NewObject<UInputAction>(this, TEXT("IA_SpectatorGrab"), RF_Transient);
	GrabAction->ValueType = EInputActionValueType::Boolean;
	PossessAction = NewObject<UInputAction>(this, TEXT("IA_SpectatorPossess"), RF_Transient);
	PossessAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(GrabAction, EKeys::LeftMouseButton);
	MappingContext->MapKey(PossessAction, EKeys::RightMouseButton);
	ChargeAction = NewObject<UInputAction>(this, TEXT("IA_SpectatorCharge"), RF_Transient);
	ChargeAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(ChargeAction, EKeys::SpaceBar);
	// No ascend/descend keys anywhere (PIE 2026-12-30): observer
	// flight and a possessed Hover body both fly toward the
	// mouse, pitch included.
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
void ANightmareSpectatorPawn::RemoveMappingContext(APlayerController* PC)
{
	if (!PC || !MappingContext) { return; }
	if (UEnhancedInputLocalPlayerSubsystem* Sub =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		Sub->RemoveMappingContext(MappingContext);
	}
}

bool ANightmareSpectatorPawn::IsInputMappingActive(const APlayerController* InPC) const
{
	const APlayerController* PC = InPC ? InPC : Cast<APlayerController>(GetController());
	if (!PC || !MappingContext) { return false; }
	const UEnhancedInputLocalPlayerSubsystem* Sub =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	return Sub && Sub->HasMappingContext(MappingContext);
}

void ANightmareSpectatorPawn::UnPossessed()
{
	// Priority-1 spectator context must not survive into the
	// possessed player body: it maps the same WASD/mouse/LMB/RMB
	// and Enhanced Input lets it consume them first, leaving the
	// body with dead mouse+keyboard (PIE 2026-12-29).
	RemoveMappingContext(Cast<APlayerController>(GetController()));
	Super::UnPossessed();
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
		EIC->BindAction(MoveAction, ETriggerEvent::Completed, this, &ANightmareSpectatorPawn::MoveCompleted);
		EIC->BindAction(MoveAction, ETriggerEvent::Canceled, this, &ANightmareSpectatorPawn::MoveCompleted);
		EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ANightmareSpectatorPawn::Look);
		EIC->BindAction(GrabAction, ETriggerEvent::Started, this, &ANightmareSpectatorPawn::GrabStarted);
		EIC->BindAction(GrabAction, ETriggerEvent::Completed, this, &ANightmareSpectatorPawn::GrabCompleted);
		EIC->BindAction(PossessAction, ETriggerEvent::Started, this, &ANightmareSpectatorPawn::PossessStarted);
		EIC->BindAction(PossessAction, ETriggerEvent::Completed, this, &ANightmareSpectatorPawn::PossessCompleted);
		EIC->BindAction(ChargeAction, ETriggerEvent::Started, this, &ANightmareSpectatorPawn::ChargeStarted);
		EIC->BindAction(ChargeAction, ETriggerEvent::Completed, this, &ANightmareSpectatorPawn::ChargeCompleted);
	}
}
void ANightmareSpectatorPawn::Move(const FInputActionValue& Value)
{
	if (!Controller) { return; }
	const FVector2D Axis = Value.Get<FVector2D>();
	LastMoveAxis = Axis;
	if (!HasAuthority()) { ServerSetMoveAxis(Axis); }
	if (HeldTarget.IsValid()) { return; } // both frozen while grabbing
	// CS-style spectator flight (user PIE 2026-12-27): W flies along
	// the full view direction including pitch (look up = climb, look
	// down = descend), S reverses, A/D strafe horizontally. No
	// ascend/descend keys; the mouse aims the flight.
	const FRotationMatrix ViewMatrix(Controller->GetControlRotation());
	AddMovementInput(ViewMatrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(ViewMatrix.GetUnitAxis(EAxis::Y), Axis.X);
}
void ANightmareSpectatorPawn::MoveCompleted(const FInputActionValue& /*Value*/)
{
	// Axis2D only fires Triggered while a key is held; without this
	// reset, releasing W during grab/possession left LastMoveAxis
	// stuck forward and the possessed body drove itself (PIE
	// 2026-12-29: possessed NPC kept advancing on its own).
	LastMoveAxis = FVector2D::ZeroVector;
	if (!HasAuthority()) { ServerSetMoveAxis(FVector2D::ZeroVector); }
}
void ANightmareSpectatorPawn::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}

void ANightmareSpectatorPawn::GrabStarted() { ServerSetGrabHeld(true); }
void ANightmareSpectatorPawn::GrabCompleted() { ServerSetGrabHeld(false); }
void ANightmareSpectatorPawn::PossessStarted() { ServerSetPossessHeld(true); }
void ANightmareSpectatorPawn::PossessCompleted() { ServerSetPossessHeld(false); }
void ANightmareSpectatorPawn::ServerSetGrabHeld_Implementation(bool bHeld) { bGrabHeld = bHeld; }
void ANightmareSpectatorPawn::ServerSetPossessHeld_Implementation(bool bHeld) { bPossessHeld = bHeld; }
void ANightmareSpectatorPawn::ChargeStarted()
{
	ServerSetChargeHeld(true, Controller ? (float)Controller->GetControlRotation().Yaw : 0.0f);
}
void ANightmareSpectatorPawn::ChargeCompleted()
{
	ServerSetChargeHeld(false, Controller ? (float)Controller->GetControlRotation().Yaw : 0.0f);
}
void ANightmareSpectatorPawn::ServerSetChargeHeld_Implementation(bool bHeld, float ViewYawDegrees)
{
	// Only a possessed special charges; Space does nothing for the
	// observer or other bodies (no ascend key anywhere).
	ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(PossessedTarget.Get());
	if (!E || !E->IsSpecial()) { return; }
	if (bHeld) { E->BeginPossessedLeapCharge(ViewYawDegrees); }
	else { E->ReleasePossessedLeapCharge(ViewYawDegrees); }
}
void ANightmareSpectatorPawn::ServerStruggleInput_Implementation() { StruggleInputs += 1.0f; }
void ANightmareSpectatorPawn::ServerSetMoveAxis_Implementation(FVector2D Axis) { LastMoveAxis = Axis; }

void ANightmareSpectatorPawn::AddScore(float Points)
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ANightmarePlayerState* PS = PC->GetPlayerState<ANightmarePlayerState>())
		{
			PS->AddObserverScore(Points);
		}
	}
}

void ANightmareSpectatorPawn::SetTargetFrozen(AActor* Target, bool bFrozen)
{
	if (ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(Target)) { E->SetGameplayFrozen(bFrozen); }
	else if (ANightmareCompanionActor* C = Cast<ANightmareCompanionActor>(Target)) { C->SetGameplayFrozen(bFrozen); }
	else if (ACharacter* Ch = Cast<ACharacter>(Target))
	{
		if (UCharacterMovementComponent* M = Ch->GetCharacterMovement())
		{
			if (bFrozen) { M->DisableMovement(); } else { M->SetMovementMode(MOVE_Walking); }
		}
	}
}

float ANightmareSpectatorPawn::ViewAngleToDegrees(const FVector& TargetLocation) const
{
	const FVector ViewDir = Controller
		? Controller->GetControlRotation().Vector() : GetActorForwardVector();
	FVector ToTarget = TargetLocation - GetActorLocation();
	if (ToTarget.IsNearlyZero() || ViewDir.IsNearlyZero()) { return 0.0f; }
	ToTarget.Normalize();
	const float Dot = FMath::Clamp(
		static_cast<float>(FVector::DotProduct(ViewDir, ToTarget)), -1.0f, 1.0f);
	return FMath::RadiansToDegrees(FMath::Acos(Dot));
}

AActor* ANightmareSpectatorPawn::FindGrabTarget(NightmareObserver::ETargetKind& OutKind, float& OutDistCm, float& OutScore) const
{
	// Best = lowest distance+view-angle score among in-range
	// candidates: the character being looked at, not merely the
	// nearest body (items/characters behind must not steal LMB).
	AActor* Best = nullptr;
	float BestDist = MAX_FLT;
	float BestScore = MAX_FLT;
	OutDistCm = MAX_FLT;
	OutScore = MAX_FLT;
	auto Consider = [&](AActor* Candidate, NightmareObserver::ETargetKind Kind)
	{
		const float D = NightmareObserver::InteractionEffectiveDistance(
			GetActorLocation(), Candidate->GetActorLocation());
		if (D >= NightmareObserver::GrabRangeCm) { return; }
		const float Score = NightmareObserver::LmbTargetScore(
			D, ViewAngleToDegrees(Candidate->GetActorLocation()));
		if (Score < BestScore)
		{
			BestScore = Score; BestDist = D; Best = Candidate; OutKind = Kind;
		}
	};
	for (TActorIterator<ANightmareEnemyActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsDespawned()) { Consider(*It, NightmareObserver::ETargetKind::Enemy); }
	}
	for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
	{
		Consider(*It, NightmareObserver::ETargetKind::NpcCompanion);
	}
	for (TActorIterator<ANightmareDevCharacter> It(GetWorld()); It; ++It)
	{
		// A dying/corpse body is not a living human to grab.
		if (It->IsDeathFallActive()) { continue; }
		Consider(*It, NightmareObserver::ETargetKind::LivingHuman);
	}
	if (Best) { OutDistCm = BestDist; OutScore = BestScore; }
	return Best;
}

ANightmarePickupActor* ANightmareSpectatorPawn::FindPunchTarget(float& OutDistCm, float& OutScore) const
{
	ANightmarePickupActor* Best = nullptr;
	float BestDist = MAX_FLT;
	float BestScore = MAX_FLT;
	OutDistCm = MAX_FLT;
	OutScore = MAX_FLT;
	for (TActorIterator<ANightmarePickupActor> It(GetWorld()); It; ++It)
	{
		if (It->IsCollected()) { continue; }
		// Same height-tolerant rule as grab (PIE 2026-12-30):
		// raw 3D distance meant an observer hovering above an
		// item was "out of range" and BREAK never lit.
		const float D = NightmareObserver::InteractionEffectiveDistance(
			GetActorLocation(), It->GetActorLocation());
		if (D >= NightmareObserver::GrabRangeCm) { continue; }
		const float Score = NightmareObserver::LmbTargetScore(
			D, ViewAngleToDegrees(It->GetActorLocation()));
		if (Score < BestScore) { BestScore = Score; BestDist = D; Best = *It; }
	}
	if (Best) { OutDistCm = BestDist; OutScore = BestScore; }
	return Best;
}
void ANightmareSpectatorPawn::UpdateAvailabilityRep()
{
	// Availability mirrors the real input through the one shared
	// ResolveLmbAction rule (PIE 2026-12-30: BREAK never lit near
	// items -- punch used raw 3D distance from a flying observer,
	// any character in 550cm stole the click, and grab cooldown
	// locked punch out entirely).
	bool bGrab = false;
	bool bPunch = false;
	float GrabDist = MAX_FLT;
	float PunchDist = MAX_FLT;
	float GrabScore = MAX_FLT;
	float PunchScore = MAX_FLT;
	if (!PossessedTarget.IsValid() && !HeldTarget.IsValid())
	{
		NightmareObserver::ETargetKind Kind;
		FindGrabTarget(Kind, GrabDist, GrabScore);
		FindPunchTarget(PunchDist, PunchScore);
		const NightmareObserver::ELmbAction Action =
			NightmareObserver::ResolveLmbAction(
				GrabDist, GrabScore, PunchDist, PunchScore, CooldownRemaining);
		bGrab = Action == NightmareObserver::ELmbAction::Grab;
		bPunch = Action == NightmareObserver::ELmbAction::Punch;
	}
	if (bPunch != bPunchAvailableRep)
	{
		UE_LOG(LogTemp, Log,
			TEXT("OBSERVER_BREAK available=%d punchDist=%.0f punchScore=%.0f grabDist=%.0f grabScore=%.0f cooldown=%.1f"),
			bPunch ? 1 : 0,
			PunchDist >= MAX_FLT ? -1.0f : PunchDist,
			PunchScore >= MAX_FLT ? -1.0f : PunchScore,
			GrabDist >= MAX_FLT ? -1.0f : GrabDist,
			GrabScore >= MAX_FLT ? -1.0f : GrabScore,
			CooldownRemaining);
	}
	bGrabAvailableRep = bGrab;
	bPunchAvailableRep = bPunch;
}
void ANightmareSpectatorPawn::PlayGrabSuccessSound()
{
	if (IsLocallyControlled())
	{
		// Existing confirm cue reused: no new asset, grab success
		// reads as a short pickup-style confirmation.
		UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::Pickup);
		UE_LOG(LogTemp, Log, TEXT("OBSERVER_GRAB_FEEDBACK sound=pickup"));
	}
}
void ANightmareSpectatorPawn::OnRep_Grabbing()
{
	if (bGrabbingRep) { PlayGrabSuccessSound(); }
}
void ANightmareSpectatorPawn::OnRep_PunchSeq()
{
	if (GetWorld()) { PunchFeedbackUntilLocal = GetWorld()->GetTimeSeconds() + 1.2f; }
	if (IsLocallyControlled())
	{
		UNightmareSfxSubsystem::PlaySfx2D(this, ENightmareSfx::EnemyHit);
	}
}
bool ANightmareSpectatorPawn::IsPunchFeedbackActiveForHud() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < PunchFeedbackUntilLocal;
}
void ANightmareSpectatorPawn::SyncGrabFeedbackRep()
{
	bGrabbingRep = HeldTarget.IsValid();
	bCanPossessHeldRep = bGrabbingRep && NightmareObserver::CanPossess(HeldKind);
	PossessChannel01Rep = bGrabbingRep
		? FMath::Clamp(PossessChannelElapsed / NightmareObserver::PossessChannelSeconds, 0.0f, 1.0f)
		: 0.0f;
	const float MaxHold = NightmareObserver::MaxHoldFor(HeldKind);
	HoldRemaining01Rep = bGrabbingRep && MaxHold > 0.0f
		? FMath::Clamp(NightmareObserver::RemainingHoldSeconds(HeldKind, HoldElapsed, StruggleInputs) / MaxHold, 0.0f, 1.0f)
		: 0.0f;
}
void ANightmareSpectatorPawn::BeginHold(AActor* Target, NightmareObserver::ETargetKind Kind)
{
	HeldTarget = Target;
	HeldKind = Kind;
	HoldElapsed = 0.0f;
	StruggleInputs = 0.0f;
	PossessChannelElapsed = 0.0f;
	SetTargetFrozen(Target, true);
	LastMoveAxis = FVector2D::ZeroVector;
	if (Movement) { Movement->Velocity = FVector::ZeroVector; }
	// Snap-in assist: catching a runner at extended range pulls the
	// observer in beside the target instead of hovering at arm's end.
	const FVector TargetLoc = Target->GetActorLocation();
	FVector Offset = GetActorLocation() - TargetLoc;
	Offset.Z = 0.0f;
	if (Offset.Size2D() > 200.0f)
	{
		Offset = Offset.GetSafeNormal2D() * 200.0f;
		SetActorLocation(TargetLoc + Offset + FVector(0.0f, 0.0f, 150.0f));
	}
	HeldBaseLocation = Target->GetActorLocation();
	HeldBaseRotation = Target->GetActorRotation();
	SyncGrabFeedbackRep();
	PlayGrabSuccessSound(); // host/local; clients via OnRep
	UE_LOG(LogTemp, Log, TEXT("OBSERVER_GRAB kind=%d maxHold=%.1f range=%.0f"), (int32)Kind,
		NightmareObserver::MaxHoldFor(Kind), NightmareObserver::GrabRangeCm);
}

void ANightmareSpectatorPawn::EndHold(bool bEscaped)
{
	if (HeldTarget.IsValid()) { SetTargetFrozen(HeldTarget.Get(), false); }
	AddScore(HoldElapsed * NightmareObserver::ScorePerHoldSecond);
	CooldownRemaining = NightmareObserver::CooldownFor(HeldKind);
	UE_LOG(LogTemp, Log, TEXT("OBSERVER_RELEASE escaped=%d held=%.2fs cooldown=%.0fs"),
		bEscaped ? 1 : 0, HoldElapsed, CooldownRemaining);
	if (HeldTarget.IsValid())
	{
		HeldTarget->SetActorLocation(HeldBaseLocation);
		HeldTarget->SetActorRotation(HeldBaseRotation);
	}
	HeldTarget.Reset();
	HoldElapsed = 0.0f;
	PossessChannelElapsed = 0.0f;
	// Consume the press: still holding LMB after an escape must
	// not immediately punch an item or re-grab (fresh click only).
	bGrabHeld = false;
	SyncGrabFeedbackRep();
}

void ANightmareSpectatorPawn::TickIntervention(float DeltaSeconds)
{
	CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - DeltaSeconds);
	// Possessed enemy killed by someone else: Despawn() destroys
	// the actor outright, so PossessedTarget goes invalid without
	// TickPossession ever seeing IsDespawned(). Without this the
	// possession never ends: bPossessingRep/health/stacks stay
	// replicated stale, HUD keeps 控制中 + 體力/xN and the three
	// signs never return (PIE 2026-12-30, enemy shot dead while
	// possessed; the ram path masked it by calling EndPossession
	// explicitly before the destroy landed).
	if (bPossessingRep && !PossessedTarget.IsValid())
	{
		EndPossession();
		UpdateAvailabilityRep();
		return;
	}
	UpdateAvailabilityRep();
	if (PossessedTarget.IsValid()) { TickPossession(DeltaSeconds); return; }
	if (HeldTarget.IsValid())
	{
		if (!bGrabHeld) { EndHold(false); return; }
		HoldElapsed += DeltaSeconds;
		StruggleInputs += NightmareObserver::AutoStrugglePerSecond(HeldKind) * DeltaSeconds;
		if (bPossessHeld && NightmareObserver::CanPossess(HeldKind))
		{
			PossessChannelElapsed += DeltaSeconds;
			if (PossessChannelElapsed >= NightmareObserver::PossessChannelSeconds)
			{
				BeginPossession();
				return;
			}
		}
		else { PossessChannelElapsed = 0.0f; }
		// Struggle shake: small perpendicular jitter + yaw tremor
		// around the grab base transform, restored on release.
		// Amplitude grows as remaining hold drains.
		if (AActor* Held = HeldTarget.Get())
		{
			const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : HoldElapsed;
			const float Drain = 1.0f - HoldRemaining01Rep;
			const float Amp = 3.0f + 7.0f * Drain;
			const FVector Right = FRotationMatrix(HeldBaseRotation).GetScaledAxis(EAxis::Y);
			Held->SetActorLocation(HeldBaseLocation
				+ Right * (FMath::Sin(T * 31.0f) * Amp)
				+ FVector(0.0f, 0.0f, FMath::Abs(FMath::Sin(T * 23.0f)) * Amp * 0.35f));
			Held->SetActorRotation(HeldBaseRotation
				+ FRotator(0.0f, FMath::Sin(T * 27.0f) * (1.5f + 2.5f * Drain), 0.0f));
		}
		SyncGrabFeedbackRep();
		if (NightmareObserver::RemainingHoldSeconds(HeldKind, HoldElapsed, StruggleInputs) <= 0.0f)
		{
			EndHold(true);
		}
		return;
	}
	if (!bGrabHeld) { return; }
	// One shared priority rule with the sign availability above:
	// the looked-at target wins, grab cooldown does not lock
	// punch out.
	NightmareObserver::ETargetKind Kind;
	float GrabDist = MAX_FLT;
	float PunchDist = MAX_FLT;
	float GrabScore = MAX_FLT;
	float PunchScore = MAX_FLT;
	AActor* GrabTarget = FindGrabTarget(Kind, GrabDist, GrabScore);
	ANightmarePickupActor* PunchTarget = FindPunchTarget(PunchDist, PunchScore);
	const NightmareObserver::ELmbAction Action =
		NightmareObserver::ResolveLmbAction(
			GrabDist, GrabScore, PunchDist, PunchScore, CooldownRemaining);
	if (Action == NightmareObserver::ELmbAction::Grab && GrabTarget)
	{
		BeginHold(GrabTarget, Kind);
		return;
	}
	if (Action == NightmareObserver::ELmbAction::Punch && PunchTarget)
	{
		const bool bDestroyed = PunchTarget->TryDestroyByObserverPunch();
		PunchHitsRep = PunchTarget->GetObserverPunchHits();
		++PunchSeqRep;
		if (GetWorld()) { PunchFeedbackUntilLocal = GetWorld()->GetTimeSeconds() + 1.2f; }
		// Impact thwack at the item (existing EnemyHit cue) so the
		// punch is heard, not just seen; host/local here, client
		// observers via OnRep_PunchSeq.
		UNightmareSfxSubsystem::PlaySfxAtLocation(
			this, ENightmareSfx::EnemyHit, PunchTarget->GetActorLocation());
		UE_LOG(LogTemp, Log, TEXT("OBSERVER_PUNCH_FEEDBACK hud=%d/3 sound=enemyhit destroyed=%d punchDist=%.0f punchScore=%.0f grabDist=%.0f grabScore=%.0f"),
			PunchHitsRep, bDestroyed ? 1 : 0, PunchDist, PunchScore,
			GrabDist >= MAX_FLT ? -1.0f : GrabDist,
			GrabScore >= MAX_FLT ? -1.0f : GrabScore);
		if (bDestroyed)
		{
			AddScore(NightmareObserver::ScorePerPickupDestroyed);
		}
	}
	// Punch is one per click; a click with no action is consumed
	// too, except holding through grab cooldown toward a grab
	// target (no punch in range) still grabs when it expires.
	if (!(Action == NightmareObserver::ELmbAction::None
		&& CooldownRemaining > 0.0f && GrabTarget))
	{
		bGrabHeld = false;
	}
}

void ANightmareSpectatorPawn::BeginPossession()
{
	// NPC companion: fully equivalent to another player (user
	// 2026-12-29). The GameMode swaps in a complete player body
	// inheriting the NPC's stamina/inventory; this spectator pawn
	// parks until that body dies. Enemy possession stays the
	// simplified observer-driven path below.
	if (HeldKind == NightmareObserver::ETargetKind::NpcCompanion)
	{
		ANightmareCompanionActor* Companion =
			Cast<ANightmareCompanionActor>(HeldTarget.Get());
		APlayerController* PC = Cast<APlayerController>(GetController());
		ANightmareFlowGameMode* FlowGM =
			GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr;
		if (Companion && PC && FlowGM
			&& FlowGM->PossessCompanionAsPlayer(PC, Companion, this))
		{
			HeldTarget.Reset();
			PossessChannelElapsed = 0.0f;
			SyncGrabFeedbackRep();
			bGrabHeld = false;
			bPossessHeld = false;
			LastMoveAxis = FVector2D::ZeroVector;
			AddScore(NightmareObserver::ScorePerPossession);
			UE_LOG(LogTemp, Log, TEXT("OBSERVER_POSSESS kind=%d fullPlayer=1"),
				(int32)NightmareObserver::ETargetKind::NpcCompanion);
			return;
		}
	}
	PossessedTarget = HeldTarget;
	PossessedKind = HeldKind;
	// Direct takeover: AI stays frozen for the whole possession
	// and no pre-grab WASD carries over -- no input means no move.
	SetTargetFrozen(PossessedTarget.Get(), true);
	if (ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(PossessedTarget.Get()))
	{
		E->SetPossessedDrive(true); // anim on, AI frozen
	}
	bPossessingRep = true;
	PossessedKindRep = static_cast<int32>(PossessedKind);
	// Detail from frame one, not 0/0 x0 until the first
	// TickPossession writes the reps.
	if (ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(PossessedTarget.Get()))
	{
		PossessedStacksRep = E->GetDebuffStacks();
		if (UNightmareEnemyHealthComponent* H = E->GetEnemyHealth())
		{
			PossessedHealthRep = H->GetCurrentHealth();
			PossessedMaxHealthRep = H->GetMaxHealth();
		}
	}
	bPossessedHoverRep = Cast<ANightmareEnemyActor>(PossessedTarget.Get())
		&& Cast<ANightmareEnemyActor>(PossessedTarget.Get())->GetLocomotionType()
			== ENightmareEnemyLocomotionType::Hover;
	LastMoveAxis = FVector2D::ZeroVector;
	if (HeldTarget.IsValid())
	{
		HeldTarget->SetActorLocation(HeldBaseLocation);
		HeldTarget->SetActorRotation(HeldBaseRotation);
	}
	HeldTarget.Reset();
	PossessChannelElapsed = 0.0f;
	SyncGrabFeedbackRep();
	AddScore(NightmareObserver::ScorePerPossession);
	UE_LOG(LogTemp, Log, TEXT("OBSERVER_POSSESS kind=%d"), (int32)PossessedKind);
}

void ANightmareSpectatorPawn::EndPossession()
{
	if (PossessedTarget.IsValid())
	{
		if (ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(PossessedTarget.Get()))
		{
			E->CancelPossessedLeapCharge();
			E->SetPossessedDrive(false);
		}
		if (ANightmareCompanionActor* C = Cast<ANightmareCompanionActor>(PossessedTarget.Get()))
		{
			C->SetPossessedDriveSpeed(0.0f);
		}
		SetTargetFrozen(PossessedTarget.Get(), false);
	}
	bPossessingRep = false;
	bPossessedHoverRep = false;
	bPossessedSpecialRep = false;
	LeapChargeRep = 0.0f;
	LeapCooldownRep = 0.0f;
	LeapPreviewCmRep = 0.0f;
	PossessedStacksRep = 0;
	PossessedHealthRep = 0.0f;
	PossessedMaxHealthRep = 0.0f;
	CooldownRemaining = NightmareObserver::CooldownFor(PossessedKind);
	LastMoveAxis = FVector2D::ZeroVector;
	UE_LOG(LogTemp, Log, TEXT("OBSERVER_POSSESS_END cooldown=%.0fs"), CooldownRemaining);
	PossessedTarget.Reset();
	SyncGrabFeedbackRep(); // HUD signs back to observer menu state
}

void ANightmareSpectatorPawn::TickPossession(float DeltaSeconds)
{
	AActor* Target = PossessedTarget.Get();
	if (!Target) { EndPossession(); return; }
	// Death returns to observer.
	if (ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(Target))
	{
		if (E->IsDespawned()) { EndPossession(); return; }
	}
	if (ANightmareCompanionActor* C = Cast<ANightmareCompanionActor>(Target))
	{
		if (C->GetStamina() && C->GetStamina()->IsDepleted()) { EndPossession(); return; }
	}
	// Drive the possessed body with observer WASD (view-relative);
	// target stays gameplay-frozen so its AI does not fight the input.
	const FRotator ViewRot = Controller ? Controller->GetControlRotation() : FRotator::ZeroRotator;
	const FRotationMatrix ViewMatrix(ViewRot);
	const bool bHoverDrive = Cast<ANightmareEnemyActor>(Target)
		&& Cast<ANightmareEnemyActor>(Target)->GetLocomotionType()
			== ENightmareEnemyLocomotionType::Hover;
	FVector Dir = NightmareObserver::PossessedDriveDirection(
		ViewRot, LastMoveAxis, bHoverDrive);
	// Possessed speed follows the body: a grown enemy moves at its
	// effective (stack-scaled) speed, companions at player speed.
	float DriveSpeed = 600.0f;
	if (ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(Target))
	{
		DriveSpeed = E->GetEffectiveMoveSpeedPublic();
		// Touching a red pickup grows the possessed enemy (PIE
		// 2026-12-29); frozen AI seeking never eats on its own.
		E->TryEatDebuffPickupAtFeet();
	}
	ANightmareEnemyActor* PossessedEnemy = Cast<ANightmareEnemyActor>(Target);
	const bool bSpecialBusy = PossessedEnemy && PossessedEnemy->IsSpecialBusy();
	const bool bMoving = !Dir.IsNearlyZero() && !bSpecialBusy;
	if (bMoving)
	{
		const FVector2D Horizontal(Dir.X, Dir.Y);
		Dir.Normalize();
		Target->AddActorWorldOffset(Dir * DriveSpeed * DeltaSeconds, true);
		if (bHoverDrive)
		{
			// Keep the borrowed Hover body inside the spectator volume.
			FVector L = Target->GetActorLocation();
			L.Z = FMath::Clamp(L.Z, MinZ, MaxZ);
			Target->SetActorLocation(L);
		}
		if (!Horizontal.IsNearlyZero())
		{
			Target->SetActorRotation(FRotator(0.0f,
				FMath::RadiansToDegrees(FMath::Atan2(Horizontal.Y, Horizontal.X)), 0.0f));
		}
	}
	// Animation drive speed + pickup/use + HUD health (PIE
	// 2026-12-29: body read as frozen, could not pick anything up,
	// HUD never changed).
	const float AnimSpeed = bMoving ? DriveSpeed : 0.0f;
	if (ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(Target))
	{
		E->SetPossessedDriveSpeed(AnimSpeed);
		PossessedStacksRep = E->GetDebuffStacks();
		if (UNightmareEnemyHealthComponent* H = E->GetEnemyHealth())
		{
			PossessedHealthRep = H->GetCurrentHealth();
			PossessedMaxHealthRep = H->GetMaxHealth();
		}
		bPossessedSpecialRep = E->IsSpecial();
		LeapChargeRep = E->GetPossessedLeapCharge01();
		LeapCooldownRep = E->GetLeapCooldown01();
		LeapPreviewCmRep = E->IsLeapCharging()
			? E->GetLeapPreviewDistanceCm(ViewRot.Yaw) : 0.0f;
	}
	if (ANightmareCompanionActor* C = Cast<ANightmareCompanionActor>(Target))
	{
		C->SetPossessedDriveSpeed(AnimSpeed);
		C->TickPossessedPickup(DeltaSeconds);
		if (UNightmareStaminaComponent* St = C->GetStamina())
		{
			PossessedHealthRep = St->GetCurrentStamina();
			PossessedMaxHealthRep = St->GetMaxStamina();
		}
	}
	// Camera (PIE 2026-12-29: eye-height arm 400 was too low and
	// too far behind to operate). Raised + closer, pitch-aware
	// like the player boom: looking down lifts the camera over
	// the shoulder. Hover bodies sit high already: longer arm,
	// less lift.
	const bool bHoverBody = Cast<ANightmareEnemyActor>(Target)
		&& Cast<ANightmareEnemyActor>(Target)->GetLocomotionType()
			== ENightmareEnemyLocomotionType::Hover;
	// Lowered to the player boom (PIE 2026-12-29: raised camera
	// read too high): focus at socket height Z55, arm 300.
	const float ArmLength = bHoverBody ? 320.0f : 300.0f;
	const float LiftCm = bHoverBody ? 30.0f : 55.0f;
	const FVector Focus = Target->GetActorLocation() + FVector(0.0f, 0.0f, LiftCm);
	const FVector Forward3D = ViewMatrix.GetUnitAxis(EAxis::X);
	const FVector Right2D = ViewMatrix.GetUnitAxis(EAxis::Y).GetSafeNormal2D();
	SetActorLocation(Focus - Forward3D * ArmLength + Right2D * 70.0f);
	// Body contact (PIE 2026-12-29): ramming a survivor with the
	// possessed enemy lands its normal one-shot attack -- damage,
	// enemy despawns, observer returns. No click needed.
	if (Cast<ANightmareEnemyActor>(Target)
		&& !Cast<ANightmareEnemyActor>(Target)->IsSpecialDragging()
		&& TryPossessedEnemyAttack(NightmareObserver::PossessedContactRangeCm))
	{
		return;
	}
	if (bGrabHeld)
	{
		bGrabHeld = false; // one attack per click
		PossessedAttack();
	}
}

bool ANightmareSpectatorPawn::TryPossessedEnemyAttack(float RangeCm)
{
	ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(PossessedTarget.Get());
	if (!E || E->IsDespawned()) { return false; }
	// Nearest survivor: living humans AND NPC companions (PIE
	// 2026-12-29: ramming a companion did nothing -- companions were
	// never searched, and the frozen flag made TryAttackPlayer
	// refuse every possessed hit).
	UNightmareStaminaComponent* BestStamina = nullptr;
	ACharacter* BestCharacter = nullptr;
	float BestDist = RangeCm;
	for (TActorIterator<ANightmareDevCharacter> It(GetWorld()); It; ++It)
	{
		UNightmareStaminaComponent* St = It->FindComponentByClass<UNightmareStaminaComponent>();
		if (!St || St->IsDepleted()) { continue; }
		const float D = FVector::Dist(E->GetActorLocation(), It->GetActorLocation());
		if (D < BestDist) { BestDist = D; BestStamina = St; BestCharacter = *It; }
	}
	for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
	{
		UNightmareStaminaComponent* St = It->GetStamina();
		if (!St || St->IsDepleted()) { continue; }
		const float D = FVector::Dist(E->GetActorLocation(), It->GetActorLocation());
		if (D < BestDist) { BestDist = D; BestStamina = St; BestCharacter = nullptr; }
	}
	if (!BestStamina) { return false; }
	// The possessed body stays gameplay-frozen so its AI cannot fight
	// the observer input, but TryAttackPlayer refuses while frozen:
	// unfreeze for the hit itself.
	SetTargetFrozen(E, false);
	const float StaminaBefore = BestStamina->GetCurrentStamina();
	if (!E->TryAttackPlayer(BestStamina, BestCharacter))
	{
		SetTargetFrozen(E, true);
		return false;
	}
	AddScore(NightmareObserver::ScorePerPossessedKill);
	UE_LOG(LogTemp, Log,
		TEXT("OBSERVER_POSSESS_CONTACT dist=%.0f stamina %.1f->%.1f enemyDespawned=%d"),
		BestDist, StaminaBefore, BestStamina->GetCurrentStamina(),
		E->IsDespawned() ? 1 : 0);
	EndPossession(); // back to observer
	return true;
}

void ANightmareSpectatorPawn::PossessedAttack()
{
	AActor* Target = PossessedTarget.Get();
	if (!Target) { return; }
	if (ANightmareEnemyActor* E = Cast<ANightmareEnemyActor>(Target))
	{
		// Possessed special LMB = tentacle grab-drag; other enemies
		// keep the one-shot attack. Grab whiff falls back to attack
		// only inside contact range so a missed grab at 400cm does
		// not suicide the body.
		if (!(E->IsSpecial() && E->TryPossessedSpecialGrab()))
		{
			TryPossessedEnemyAttack(E->IsSpecial()
				? NightmareObserver::PossessedContactRangeCm : 300.0f);
		}
	}
	else if (Cast<ANightmareCompanionActor>(Target))
	{
		ANightmareEnemyActor* Best = nullptr; float BestDist = 1500.0f;
		for (TActorIterator<ANightmareEnemyActor> It(GetWorld()); It; ++It)
		{
			if (It->IsDespawned()) { continue; }
			const float D = FVector::Dist(Target->GetActorLocation(), It->GetActorLocation());
			if (D < BestDist) { BestDist = D; Best = *It; }
		}
		if (Best && Best->TryTakeProjectileHit(50.0f))
		{
			AddScore(Best->IsDespawned() ? NightmareObserver::ScorePerPossessedKill
				: NightmareObserver::ScorePerPossessedAssist);
		}
	}
}
