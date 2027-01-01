// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareCompanionActor.h"
#include "Net/UnrealNetwork.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NightmareDevCharacter.h"
#include "NightmareFlowPlayerController.h"
#include "NightmareEnemyActor.h"
#include "NightmareItemPresentation.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "NightmarePickupActor.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareProjectileActor.h"
#include "NightmareSceneLayout.h"
#include "NightmareStaminaComponent.h"
#include "NightmareSkeletalAnim.h"
#include "NightmareWeaponComponent.h"

ANightmareCompanionActor::ANightmareCompanionActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	GetCapsuleComponent()->InitCapsuleSize(34.0f, 88.0f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = 600.0f;
		Move->JumpZVelocity = 700.0f;
		// Snappy starts/stops: with default acceleration the companion
		// read as barely moving on short seek/flee legs (issues 5-6).
		Move->MaxAcceleration = 2600.0f;
		Move->BrakingDecelerationWalking = 2600.0f;
		Move->bOrientRotationToMovement = true;
		Move->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
		// No AIController possesses this pawn. Without this flag
		// CharacterMovement does not simulate at all: no gravity, no
		// displacement — the companion floated at spawn Z playing the
		// walk clip in place (PIE 2026-12-20).
		Move->bRunPhysicsWithNoController = true;
	}
	bUseControllerRotationYaw = false;

	// Overhead action label: collect/use/jump must be visible to the
	// player, not only in COMPANION logs (PIE 2026-12-21: "看不到撿
	// 東西用東西"). English text: TextRender default font has no CJK
	// (world pickup labels learned this); the leader HUD toast carries
	// the Chinese version.
	ActionLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CompanionActionLabel"));
	ActionLabel->SetupAttachment(GetCapsuleComponent());
	ActionLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 118.0f));
	ActionLabel->SetHorizontalAlignment(EHTA_Center);
	ActionLabel->SetVerticalAlignment(EVRTA_TextCenter);
	ActionLabel->SetWorldSize(24.0f);
	ActionLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ActionLabel->SetGenerateOverlapEvents(false);
	ActionLabel->SetVisibility(false);
	ActionLabel->SetHiddenInGame(true);

	// Same survival rules as the player: stamina drains, pickups restore.
	Stamina = CreateDefaultSubobject<UNightmareStaminaComponent>(TEXT("NightmareStamina"));
	PlayerEffects = CreateDefaultSubobject<UNightmarePlayerEffectComponent>(TEXT("NightmarePlayerEffects"));
	Inventory = CreateDefaultSubobject<UNightmareInventoryComponent>(TEXT("NightmareInventory"));

	// Same realistic MakeHuman survivor assets as the player (CC0).
	ClothingMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CompanionClothingMesh"));
	ClothingMesh->SetupAttachment(GetCapsuleComponent());
	ClothingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ClothingMesh->SetVisibility(false);
	ShoesMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CompanionShoesMesh"));
	ShoesMesh->SetupAttachment(GetCapsuleComponent());
	ShoesMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShoesMesh->SetVisibility(false);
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
		if (BodyAsset && ClothingAsset && ShoesAsset && AnimIdle && AnimWalk)
		{
			bSkeletalVisual = true;
			USkeletalMeshComponent* BodyMesh = GetMesh();
			BodyMesh->SetSkeletalMesh(BodyAsset);
			BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			BodyMesh->SetVisibility(true);
			BodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			BodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
			BodyMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
			BodyMesh->SetRelativeScale3D(FVector(0.93f));
			// Generous bounds: single-node anim bounds can lag the
			// capsule and frustum-cull a logically alive companion
			// (PIE 2026-12-29: picking/using items but invisible).
			BodyMesh->BoundsScale = 3.0f;
			for (auto [Follower, Asset] : {TPair<USkeletalMeshComponent*, USkeletalMesh*>{ClothingMesh, ClothingAsset},
										   TPair<USkeletalMeshComponent*, USkeletalMesh*>{ShoesMesh, ShoesAsset}})
			{
				Follower->SetSkeletalMesh(Asset);
				Follower->SetRelativeLocation(BodyMesh->GetRelativeLocation());
				Follower->SetRelativeRotation(BodyMesh->GetRelativeRotation());
				Follower->SetRelativeScale3D(BodyMesh->GetRelativeScale3D());
				Follower->SetLeaderPoseComponent(BodyMesh);
				Follower->BoundsScale = 3.0f;
				Follower->SetVisibility(true);
			}
			ApplySlotTint();
			Weapon = CreateDefaultSubobject<UNightmareWeaponComponent>(TEXT("NightmareWeapon"));
		}
		else
		{
			GetMesh()->SetVisibility(false);
		}
	}
}

void ANightmareCompanionActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmareCompanionActor, SlotIndex);
	DOREPLIFETIME(ANightmareCompanionActor, bHumanControlled);
	DOREPLIFETIME(ANightmareCompanionActor, bGameplayFrozen);
}

void ANightmareCompanionActor::OnRep_SlotIndex() { ApplySlotTint(); }

void ANightmareCompanionActor::BeginPlay()
{
	Super::BeginPlay();
	if (bSkeletalVisual && Weapon)
	{
		Weapon->AttachToHand(GetMesh());
	}
	// Spawn Z comes from the leader (safe spawn Z=220, feet ~32cm over
	// the lot pad). Snap the capsule onto the ground below so the
	// companion starts grounded instead of hovering/falling in.
	if (UWorld* World = GetWorld(); World && HasAuthority())
	{
		const FVector Loc = GetActorLocation();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareCompanionGround), false, this);
		if (World->LineTraceSingleByChannel(Hit, Loc + FVector(0, 0, 200.0f),
				Loc - FVector(0, 0, 1200.0f), ECC_WorldStatic, Params))
		{
			const float HalfHeight = GetCapsuleComponent()
				? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
			SetActorLocation(FVector(Loc.X, Loc.Y, Hit.ImpactPoint.Z + HalfHeight + 2.0f),
				false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	StuckCheckLocation = GetActorLocation();
	WatchdogAnchor = GetActorLocation();
	WatchdogTime = 0.0f;
	WatchdogIntendedTime = 0.0f;
	UE_LOG(LogTemp, Display,
		TEXT("COMPANION_AI slot=%d beginPlay loc=%s authority=%d stamina=%.0f/%.0f"),
		SlotIndex, *GetActorLocation().ToCompactString(), HasAuthority() ? 1 : 0,
		Stamina ? Stamina->GetCurrentStamina() : 0.0f,
		Stamina ? Stamina->GetMaxStamina() : 0.0f);
}

void ANightmareCompanionActor::SetGameplayFrozen(bool bFrozen)
{
	bGameplayFrozen = bFrozen;
	if (bFrozen)
	{
		// Flag alone left CharacterMovement coasting on its last
		// AI velocity/input: a grabbed/possessed NPC kept advancing
		// (PIE 2026-12-29). Kill horizontal velocity + pending
		// input; keep Z so gravity still settles the capsule.
		ConsumeMovementInputVector();
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			FVector V = Move->Velocity; V.X = 0.0f; V.Y = 0.0f;
			Move->Velocity = V;
		}
	}
}

void ANightmareCompanionActor::SetSlotIndex(int32 InSlot)
{
	SlotIndex = FMath::Clamp(InSlot, 1, 3);
	ApplySlotTint();
}

void ANightmareCompanionActor::ApplySlotTint()
{
	if (!bSkeletalVisual)
	{
		return;
	}
	// Warm survivor tints, one per slot, readable under the L4D2 grade.
	static const FLinearColor SlotTints[3] = {
		FLinearColor(0.95f, 0.85f, 0.70f), // slot 1: warm tan
		FLinearColor(0.80f, 0.90f, 0.75f), // slot 2: faded green
		FLinearColor(0.85f, 0.80f, 0.95f), // slot 3: faded blue
	};
	const FLinearColor Tint = SlotTints[FMath::Clamp(SlotIndex - 1, 0, 2)];
	NightmareSkeletalAnim::ApplyTint(GetMesh(), Tint);
	NightmareSkeletalAnim::ApplyTint(ClothingMesh, Tint);
	NightmareSkeletalAnim::ApplyTint(ShoesMesh, Tint);
}

void ANightmareCompanionActor::AnnounceItemAction(
	const TCHAR* VerbEn, const TCHAR* VerbZh, const FNightmareItemDef& Def)
{
	AnnounceItemActionLocal(VerbEn, VerbZh, Def);
	if (GetWorld() && GetWorld()->GetNetMode() != NM_Standalone && HasAuthority())
	{
		MulticastAnnounceItemAction(FString(VerbEn), FString(VerbZh), Def);
	}
}

void ANightmareCompanionActor::MulticastAnnounceItemAction_Implementation(
	const FString& VerbEn, const FString& VerbZh, FNightmareItemDef Def)
{
	if (!HasAuthority())
	{
		AnnounceItemActionLocal(*VerbEn, *VerbZh, Def);
	}
}

void ANightmareCompanionActor::AnnounceItemActionLocal(
	const TCHAR* VerbEn, const TCHAR* VerbZh, const FNightmareItemDef& Def)
{
	const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(Def);
	LastActionLabelText = FString::Printf(TEXT("ALLY %s %s\n%s"),
		VerbEn, *NightmareItemPresentation::WorldItemNameFor(Def.EffectType), *Pres.Label);
	if (ActionLabel)
	{
		ActionLabel->SetText(FText::FromString(LastActionLabelText));
		ActionLabel->SetTextRenderColor(Pres.bBeneficial
			? FColor(0, 255, 64) : FColor(255, 200, 64));
		ActionLabel->SetVisibility(true);
		ActionLabel->SetHiddenInGame(false);
		ActionLabelTimeRemaining = 3.0f;
	}
	// Chinese toast on the local player's HUD (same channel as the
	// player's own pickup/use toasts).
	// Toast goes to this machine's local player (host leader on the
	// server, the joining player on a client).
	ANightmareDevCharacter* ToastTarget = Cast<ANightmareDevCharacter>(ResolveLeader());
	if (!ToastTarget || !ToastTarget->IsLocallyControlled())
	{
		ToastTarget = nullptr;
		if (GetWorld())
		{
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				if (ANightmareDevCharacter* Pawn = Cast<ANightmareDevCharacter>(It->Get() ? It->Get()->GetPawn() : nullptr);
					Pawn && Pawn->IsLocallyControlled())
				{
					ToastTarget = Pawn;
					break;
				}
			}
		}
	}
	const FString ToastText = FString::Printf(TEXT("隊友%s %s %s"),
		VerbZh, *Pres.ItemName, *Pres.Label);
	if (ToastTarget)
	{
		ToastTarget->ShowHudToast(ToastText, Pres.Color);
	}
	else if (GetWorld())
	{
		// Local player is dead/spectating: companion toasts keep
		// reaching them on the spectator status HUD.
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (ANightmareFlowPlayerController* FlowPC =
				Cast<ANightmareFlowPlayerController>(It->Get());
				FlowPC && FlowPC->IsLocalController() && FlowPC->IsSpectating())
			{
				FlowPC->ShowSpectatorToast(ToastText, Pres.Color);
				break;
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("COMPANION_ANNOUNCE slot=%d %s"),
		SlotIndex, *LastActionLabelText.Replace(TEXT("\n"), TEXT(" | ")));
}

void ANightmareCompanionActor::UpdateActionLabel(float DeltaSeconds)
{
	if (!ActionLabel || ActionLabelTimeRemaining <= 0.0f)
	{
		return;
	}
	ActionLabelTimeRemaining -= DeltaSeconds;
	if (ActionLabelTimeRemaining <= 0.0f)
	{
		ActionLabel->SetVisibility(false);
		ActionLabel->SetHiddenInGame(true);
		return;
	}
	if (const UWorld* World = GetWorld())
	{
		if (const APlayerController* PC = World->GetFirstPlayerController())
		{
			if (const APlayerCameraManager* Cam = PC->PlayerCameraManager)
			{
				FVector ToCamera = Cam->GetCameraLocation()
					- ActionLabel->GetComponentLocation();
				ToCamera.Z = 0.0f; // yaw-only billboard
				if (!ToCamera.IsNearlyZero())
				{
					// TextRender front faces +X (see pickup label fix,
					// 2026-12-23; -ToCamera mirrored the text).
					ActionLabel->SetWorldRotation(
						FRotationMatrix::MakeFromX(ToCamera).Rotator());
				}
			}
		}
	}
}

bool ANightmareCompanionActor::RequestJump(float ZVelocity)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || JumpCooldown > 0.0f || !Move->IsMovingOnGround())
	{
		return false;
	}
	const FVector Vel = GetVelocity();
	LaunchCharacter(FVector(Vel.X, Vel.Y, ZVelocity), false, true);
	++JumpsPerformed;
	JumpCooldown = 1.0f;
	if (ActionLabelTimeRemaining <= 0.0f)
	{
		LastActionLabelText = TEXT("ALLY JUMP ^");
		if (ActionLabel)
		{
			ActionLabel->SetText(FText::FromString(LastActionLabelText));
			ActionLabel->SetTextRenderColor(FColor(180, 255, 200));
			ActionLabel->SetVisibility(true);
			ActionLabel->SetHiddenInGame(false);
			ActionLabelTimeRemaining = 1.2f;
		}
	}
	UE_LOG(LogTemp, Display,
		TEXT("COMPANION_JUMP slot=%d zVel=%.0f loc=%s vel=%s total=%d"),
		SlotIndex, ZVelocity, *GetActorLocation().ToCompactString(),
		*GetVelocity().ToCompactString(), JumpsPerformed);
	return true;
}

bool ANightmareCompanionActor::TryObstacleJump(
	const FVector& MoveDirection, float DistToTarget)
{
	// Plain jump (no item needed) over low obstacles / floor edges on
	// the way to the target: barrels, pump islands, crates, and the
	// lot-pad / store-floor lip (top ~100cm over the landscape, taller
	// than the 45cm step height). Tall walls/fences fail the
	// head-clearance trace and keep the detour behaviour.
	// PIE 2026-12-21 "卡在地板邊緣一直撞": the old trace started
	// 45cm ahead of the capsule centre, i.e. already INSIDE the pad
	// side face when pinned against it (capsule radius 34), and a line
	// trace starting inside geometry reports no hit -- so the one
	// situation that needed the jump was the one it could not see.
	// Traces now start behind the centre and probe several heights.
	UWorld* World = GetWorld();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!World || !Move || JumpCooldown > 0.0f || !Move->IsMovingOnGround()
		|| DistToTarget < 80.0f || MoveDirection.IsNearlyZero())
	{
		return false;
	}
	const FVector Dir = MoveDirection.GetSafeNormal2D();
	const FVector Loc = GetActorLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareCompanionObstacle), false, this);
	// Low band: shin to waist. Any hit = something to jump onto/over.
	float ObstacleDist = TNumericLimits<float>::Max();
	for (float ZOff : {-70.0f, -45.0f, -20.0f, 10.0f})
	{
		FHitResult Hit;
		const FVector Start = Loc - Dir * 20.0f + FVector(0, 0, ZOff);
		if (World->LineTraceSingleByChannel(Hit, Start,
				Start + Dir * 190.0f, ECC_WorldStatic, Params))
		{
			ObstacleDist = FMath::Min(ObstacleDist, Hit.Distance);
		}
	}
	if (ObstacleDist == TNumericLimits<float>::Max())
	{
		return false;
	}
	// Head band: a wall/fence tall enough to block the jump arc.
	for (float ZOff : {55.0f, 85.0f})
	{
		FHitResult Hit;
		const FVector Start = Loc - Dir * 20.0f + FVector(0, 0, ZOff);
		if (World->LineTraceSingleByChannel(Hit, Start,
				Start + Dir * 190.0f, ECC_WorldStatic, Params))
		{
			return false; // wall/fence: detour, do not jump into it
		}
	}
	UE_LOG(LogTemp, Display,
		TEXT("COMPANION_JUMP slot=%d obstacle/edge ahead dist=%.0f targetDist=%.0f loc=%s"),
		SlotIndex, ObstacleDist, DistToTarget, *Loc.ToCompactString());
	return RequestJump(760.0f);
}

FVector ANightmareCompanionActor::FormationOffsetForSlot(int32 Slot)
{
	// Leader space: X forward, Y right. Fan out behind the leader.
	switch (Slot)
	{
	case 1: return FVector(-180.0f, -160.0f, 0.0f); // back-left
	case 2: return FVector(-180.0f, 160.0f, 0.0f);  // back-right
	case 3: return FVector(-320.0f, 0.0f, 0.0f);    // rear
	default: return FVector(-220.0f, 0.0f, 0.0f);
	}
}

float ANightmareCompanionActor::FollowSpeedForDistance(float Distance)
{
	if (Distance < 60.0f)
	{
		return 0.0f; // dead zone: hold formation, no jitter
	}
	if (Distance < 350.0f)
	{
		return 300.0f; // walk to formation point
	}
	return 600.0f; // run to catch up
}

bool ANightmareCompanionActor::IsOutsidePlayBounds(const FVector& Location)
{
	namespace Layout = NightmareSceneLayout;
	// Centre past the fence line is outside: the invisible wall is
	// centred on the line (60 thick), so a capsule centre beyond it
	// has crossed the wall, not merely pressed against it. Z below
	// the ground sheet means it fell through / off the world.
	return FMath::Abs(Location.X) > Layout::PlayHalfExtentX
		|| Location.Y < Layout::PlayMinY
		|| Location.Y > Layout::PlayMaxY
		|| Location.Z < Layout::GroundZ - 300.0f;
}

FVector ANightmareCompanionActor::ClampToPlayBounds(const FVector& Location, float Margin)
{
	namespace Layout = NightmareSceneLayout;
	FVector Clamped = Location;
	Clamped.X = FMath::Clamp(Clamped.X,
		-Layout::PlayHalfExtentX + Margin, Layout::PlayHalfExtentX - Margin);
	Clamped.Y = FMath::Clamp(Clamped.Y,
		Layout::PlayMinY + Margin, Layout::PlayMaxY - Margin);
	return Clamped;
}

bool ANightmareCompanionActor::TryBoundsRecovery()
{
	if (BoundsRecoveryCooldown > 0.0f || !IsOutsidePlayBounds(GetActorLocation()))
	{
		return false;
	}
	namespace Layout = NightmareSceneLayout;
	const FVector From = GetActorLocation();
	// Destination: leader formation point, clamped inside the fence;
	// fall back to player spawn when the leader is missing/outside.
	FVector Destination = Layout::PlayerSpawn;
	if (APawn* LeaderPawn = ResolveLeader())
	{
		if (!IsOutsidePlayBounds(LeaderPawn->GetActorLocation()))
		{
			Destination = LeaderPawn->GetActorLocation()
				+ FRotator(0.0f, LeaderPawn->GetActorRotation().Yaw, 0.0f)
					.RotateVector(FormationOffsetForSlot(SlotIndex));
		}
	}
	Destination = ClampToPlayBounds(Destination, 180.0f);
	// Ground-snap so recovery never drops the companion from the
	// leader's jump height or buries it in a floor slab.
	if (UWorld* World = GetWorld())
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NightmareCompanionRecovery), false, this);
		if (World->LineTraceSingleByChannel(Hit,
				Destination + FVector(0, 0, 600.0f),
				Destination - FVector(0, 0, 1200.0f), ECC_WorldStatic, Params))
		{
			const float HalfHeight = GetCapsuleComponent()
				? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
			Destination.Z = Hit.ImpactPoint.Z + HalfHeight + 2.0f;
		}
		else
		{
			Destination.Z = Layout::GroundZ + 90.0f;
		}
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Walking);
	}
	SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
	// Reset steering state so the detour/stuck logic does not aim
	// back at the outside target it was chasing.
	DetourTimeRemaining = 0.0f;
	StuckCheckLocation = Destination;
	StuckCheckTime = 0.0f;
	TraversalJumpTime = 0.0f;
	bHasWanderTarget = false;
	BoundsRecoveryCooldown = 2.0f;
	++BoundsRecoveries;
	UE_LOG(LogTemp, Warning,
		TEXT("COMPANION_RECOVERY slot=%d outside bounds from=%s to=%s total=%d"),
		SlotIndex, *From.ToCompactString(), *Destination.ToCompactString(),
		BoundsRecoveries);
	return true;
}

FString ANightmareCompanionActor::GetCurrentAnimName() const
{
	return CurrentAnim ? CurrentAnim->GetName() : FString(TEXT("<none>"));
}

APawn* ANightmareCompanionActor::ResolveLeader()
{
	// Only a living survivor pawn leads (2026-12-27): when the player
	// dies they fall, then spectate, and following either would let
	// the observer steer the companion (or chase a corpse location).
	// With no survivor leader the companion holds its own ground:
	// LeaderDist reads 0, flee biases to centre.
	if (Leader && IsValid(Leader) && Leader->IsA<ANightmareDevCharacter>()
		&& !Cast<ANightmareDevCharacter>(Leader)->IsDeathFallActive())
	{
		return Leader;
	}
	Leader = nullptr;
	if (UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (Pawn && Pawn->IsA<ANightmareDevCharacter>()
				&& !Cast<ANightmareDevCharacter>(Pawn)->IsDeathFallActive())
			{
				Leader = Pawn;
				break;
			}
		}
	}
	return Leader;
}

ANightmareEnemyActor* ANightmareCompanionActor::FindNearestEnemy(float MaxRange) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	ANightmareEnemyActor* Best = nullptr;
	float BestDistSq = MaxRange * MaxRange;
	for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
	{
		// Possessed enemy stays a valid target: observer
		// possession must not grant invincibility (2026-12-29).
		if (It->IsDespawned()
			|| (It->IsGameplayFrozen() && !It->IsPossessedDrive()))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(GetActorLocation(), It->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = *It;
		}
	}
	return Best;
}

void ANightmareCompanionActor::TryShootAt(ANightmareEnemyActor* Enemy)
{
	UWorld* World = GetWorld();
	if (!World || !Enemy)
	{
		return;
	}
	const FVector Muzzle = (Weapon && Weapon->IsAttached())
		? Weapon->GetMuzzleLocation()
		: GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	const FVector Direction = (Enemy->GetActorLocation() - Muzzle).GetSafeNormal();
	// Face the target so the aim pose + rifle point at the enemy.
	SetActorRotation(FRotator(0.0f, Direction.Rotation().Yaw, 0.0f));
	if (Weapon)
	{
		Weapon->PlayFireFX(Direction);
	}
	if (Direction.IsNearlyZero())
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareProjectileActor* Projectile = World->SpawnActor<ANightmareProjectileActor>(
		ANightmareProjectileActor::StaticClass(),
		Muzzle + Direction * 20.0f,
		Direction.Rotation(),
		Params);
	if (!Projectile)
	{
		return;
	}
	Projectile->ConfigureProjectile(
		Direction,
		ANightmareProjectileActor::ComputeDefaultSpeed(600.0f),
		ProjectileDamage,
		ENightmareProjectileTrajectory::StraightLine,
		FVector(30.0f, 8.0f, 8.0f));
	++ShotsFired;
}

void ANightmareCompanionActor::UpdateSkeletalAnimation()
{
	if (!bSkeletalVisual)
	{
		return;
	}
	const float Speed = FMath::Max(GetVelocity().Size2D(), PossessedDriveSpeed);
	UAnimSequence* Clip = AnimAim ? AnimAim : AnimIdle;
	float PlayRate = 1.0f;
	if (Speed >= 20.0f)
	{
		// CMU mocap Walk clip at higher rate for run (same as player).
		Clip = AnimAimWalk ? AnimAimWalk : AnimWalk;
		PlayRate = FMath::Clamp(Speed / 220.0f, 0.6f, 2.2f);
	}
	UAnimSequence* Current = CurrentAnim;
	NightmareSkeletalAnim::PlayLoopIfChanged(GetMesh(), Clip, PlayRate, Current);
	CurrentAnim = Current;
}


namespace
{
// Behaviour distances (cm, 2D). Enemy attack range is ~170 and the
// fastest rolled enemy moves 520, so 320 is "about to be hit" and 750
// gives the 620 flee speed time to open a gap.
constexpr float ContactEnemyDist = 320.0f;
constexpr float FleeEnemyDist = 750.0f;
constexpr float SeekPickupMaxDist = 4500.0f; // whole small map
constexpr float LeaderLeashDist = 1800.0f;
} // namespace

bool ANightmareCompanionActor::IsBeneficialItemDef(const FNightmareItemDef& Def)
{
	switch (Def.EffectType)
	{
	case ENightmareItemEffectType::Stamina:
		return Def.StaminaDeltaOnUse > 0.0f;
	case ENightmareItemEffectType::Speed:
		return Def.SpeedMultiplier > 1.05f;
	case ENightmareItemEffectType::Jump:
		// A big gravity roll cancels the jump boost; not worth a slot.
		return Def.JumpHeightMultiplier > 1.05f && Def.GravityScale <= 1.5f;
	}
	return false;
}

const TCHAR* ANightmareCompanionActor::BehaviorName(ENightmareCompanionBehavior Behavior)
{
	switch (Behavior)
	{
	case ENightmareCompanionBehavior::SeekPickup: return TEXT("SeekPickup");
	case ENightmareCompanionBehavior::Flee: return TEXT("Flee");
	case ENightmareCompanionBehavior::ReturnToLeader: return TEXT("ReturnToLeader");
	case ENightmareCompanionBehavior::Attack: return TEXT("Attack");
	case ENightmareCompanionBehavior::Wander: return TEXT("Wander");
	}
	return TEXT("Unknown");
}

bool ANightmareCompanionActor::ShouldStuckRecover(int32 ConsecutiveStuck, float HeightAboveGround)
{
	// Detour/jump handles ordinary furniture pins. Escalate when
	// stuck repeats (wall/building interior) or the companion is
	// stuck high above ground (roof), where detours never escape
	// and the observer cannot find it (PIE 2026-12-29, several runs).
	if (HeightAboveGround > 350.0f && ConsecutiveStuck >= 2)
	{
		return true;
	}
	return ConsecutiveStuck >= 3;
}

bool ANightmareCompanionActor::ShouldWatchdogRecover(float NetDisplacement,
	float IntendedTravelSeconds, float WindowSeconds)
{
	// Must have meant to travel for most of the window: a companion
	// legitimately holding a formation point / arrived target has a
	// near target and never accumulates intended time.
	if (IntendedTravelSeconds < 4.0f)
	{
		return false;
	}
	// 6s ending within 200cm of the anchor is wedged/oscillating
	// (travel speed is 500-620cm/s). A slower slide that still ends
	// within 350cm after a full 12s is the same wedge escaping the
	// 6s endpoint check by detouring out and back.
	if (WindowSeconds >= 12.0f)
	{
		return NetDisplacement < 350.0f;
	}
	return WindowSeconds >= 6.0f && NetDisplacement < 200.0f;
}

bool ANightmareCompanionActor::IsPickupHeightReachable(float CompanionZ, float PickupZ)
{
	// Capsule centre sits ~88cm over the floor and pickups rest on
	// it, so same-floor delta is ~90cm; one storey is ~460cm.
	return FMath::Abs(PickupZ - CompanionZ) <= 220.0f;
}

void ANightmareCompanionActor::RecoverToTeam(const TCHAR* Reason)
{
	namespace Layout = NightmareSceneLayout;
	const FVector From = GetActorLocation();
	// Anchor on the team, then try formation + ring candidates and
	// take the first with a free capsule. The old single formation
	// point could itself be inside a House wall/table (leader
	// indoors), so recovery teleported the companion back into the
	// wedge and the watchdog looped on the same spot.
	FVector Anchor = Layout::PlayerSpawn;
	float AnchorYaw = 0.0f;
	AActor* AnchorActor = nullptr;
	if (APawn* LeaderPawn = ResolveLeader();
		LeaderPawn && !IsOutsidePlayBounds(LeaderPawn->GetActorLocation()))
	{
		Anchor = LeaderPawn->GetActorLocation();
		AnchorYaw = LeaderPawn->GetActorRotation().Yaw;
		AnchorActor = LeaderPawn;
	}
	else if (GetWorld())
	{
		// No living leader (observer phase): regroup on another
		// companion so the team stays findable together.
		for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
		{
			if (*It != this && !It->IsGameplayFrozen()
				&& It->GetActorLocation().Z < Layout::GroundZ + 350.0f)
			{
				Anchor = It->GetActorLocation();
				AnchorActor = *It;
				break;
			}
		}
	}
	TArray<FVector> Candidates;
	Candidates.Add(Anchor + FRotator(0.0f, AnchorYaw, 0.0f)
		.RotateVector(FormationOffsetForSlot(SlotIndex)));
	for (float RingRadius : {220.0f, 380.0f})
	{
		for (int32 Step = 0; Step < 8; ++Step)
		{
			const float Angle = Step * PI / 4.0f;
			Candidates.Add(Anchor + FVector(
				FMath::Cos(Angle) * RingRadius,
				FMath::Sin(Angle) * RingRadius, 0.0f));
		}
	}
	Candidates.Add(Anchor);
	Candidates.Add(Layout::PlayerSpawn);

	const float HalfHeight = GetCapsuleComponent()
		? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
	const float Radius = GetCapsuleComponent()
		? GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.0f;
	FVector Destination = Layout::PlayerSpawn;
	bool bFoundFree = false;
	for (FVector Candidate : Candidates)
	{
		Candidate = ClampToPlayBounds(Candidate, 180.0f);
		// Ground-snap from near the anchor's own height, not +600:
		// with the leader indoors the old trace hit the House roof
		// and dropped the companion on top of the building.
		Candidate.Z = Anchor.Z;
		if (UWorld* World = GetWorld())
		{
			FHitResult Hit;
			FCollisionQueryParams Params(
				SCENE_QUERY_STAT(NightmareCompanionStuckRecovery), false, this);
			if (AnchorActor)
			{
				Params.AddIgnoredActor(AnchorActor);
			}
			if (World->LineTraceSingleByChannel(Hit,
				Candidate + FVector(0, 0, 250.0f),
				Candidate - FVector(0, 0, 700.0f), ECC_WorldStatic, Params))
			{
				Candidate.Z = Hit.ImpactPoint.Z + HalfHeight + 2.0f;
			}
			else
			{
				Candidate.Z = Layout::GroundZ + HalfHeight + 2.0f;
			}
			if (World->OverlapBlockingTestByChannel(Candidate,
				FQuat::Identity, ECC_Pawn,
				FCollisionShape::MakeCapsule(Radius, HalfHeight), Params))
			{
				continue; // wall / table / another body in the capsule
			}
		}
		Destination = Candidate;
		bFoundFree = true;
		break;
	}
	if (!bFoundFree)
	{
		Destination = ClampToPlayBounds(Anchor, 180.0f);
		Destination.Z = Anchor.Z;
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Walking);
	}
	SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
	DetourTimeRemaining = 0.0f;
	ConsecutiveStuckCount = 0;
	SeekStuckCount = 0;
	bHasWanderTarget = false;
	StuckCheckLocation = Destination;
	StuckCheckTime = 0.0f;
	WatchdogAnchor = Destination;
	WatchdogTime = 0.0f;
	WatchdogIntendedTime = 0.0f;
	UE_LOG(LogTemp, Warning,
		TEXT("COMPANION_RECOVERY slot=%d stuck-escalation reason=%s from=%s to=%s free=%d"),
		SlotIndex, Reason, *From.ToCompactString(), *Destination.ToCompactString(),
		bFoundFree ? 1 : 0);
}

ENightmareCompanionBehavior ANightmareCompanionActor::DecideBehavior(
	float StaminaFraction,
	float NearestEnemyDist,
	float SeekPickupDist,
	float LeaderDist,
	float ShootRange)
{
	// Survival supreme: contact-range enemy overrides even item seeking.
	if (NearestEnemyDist < ContactEnemyDist)
	{
		return ENightmareCompanionBehavior::Flee;
	}
	// Team leash before seeking (PIE 2026-12-29): seek priority over
	// the leash sent companions across the lot one by one until the
	// observer could not find them. Critical stamina may still dive
	// for a heal; otherwise return first, seek near the team.
	if (LeaderDist > LeaderLeashDist && StaminaFraction >= 0.35f)
	{
		return ENightmareCompanionBehavior::ReturnToLeader;
	}
	// 1) Collect/use items first.
	if (SeekPickupDist < SeekPickupMaxDist)
	{
		return ENightmareCompanionBehavior::SeekPickup;
	}
	// 2) Flee a close enemy.
	if (NearestEnemyDist < FleeEnemyDist)
	{
		return ENightmareCompanionBehavior::Flee;
	}
	// Stay with the team before picking a fight alone.
	if (LeaderDist > LeaderLeashDist)
	{
		return ENightmareCompanionBehavior::ReturnToLeader;
	}
	// 3) Attack last, only in shoot range (1600 default).
	if (NearestEnemyDist <= ShootRange)
	{
		return ENightmareCompanionBehavior::Attack;
	}
	return ENightmareCompanionBehavior::Wander;
}

int32 ANightmareCompanionActor::DecideItemUseEffect(
	float StaminaFraction,
	float NearestEnemyDist,
	bool bNeedHighGround,
	bool bGrounded,
	bool bHasStaminaItem,
	bool bHasSpeedItem,
	bool bHasJumpItem,
	bool bSpeedActive,
	bool bJumpActive,
	float SeekPickupDist,
	bool bTraversalJumpDue)
{
	const bool bFleeing = NearestEnemyDist < FleeEnemyDist;
	// Periodic traversal jump while seek/flee moving (PIE 2026-12-21
	// "撿東西看到了，但他不肯跳"): spend the held jump item on the
	// move instead of hoarding it for a contact range that flee speed
	// rarely allows. Caller falls back to a plain jump with no item.
	if (bTraversalJumpDue && bHasJumpItem && !bJumpActive && bGrounded)
	{
		return static_cast<int32>(ENightmareItemEffectType::Jump);
	}
	// Contact escape / high ground / stuck detour: jump immediately,
	// do not wait for a speed item first when about to be hit.
	if (bHasJumpItem && !bJumpActive && bGrounded
		&& (bNeedHighGround || NearestEnemyDist < ContactEnemyDist)
		&& (bSpeedActive || !bHasSpeedItem || bNeedHighGround
			|| NearestEnemyDist < ContactEnemyDist))
	{
		return static_cast<int32>(ENightmareItemEffectType::Jump);
	}
	// Speed to flee, or to reach a far survival item sooner.
	// SeekPickupDist is Max() when not seeking; that sentinel must not
	// count as a far target or speed fires constantly and pre-empts heal.
	const bool bFarSeekTarget = SeekPickupDist > 1200.0f
		&& SeekPickupDist < TNumericLimits<float>::Max() * 0.5f;
	if (bHasSpeedItem && !bSpeedActive
		&& (bFleeing || bFarSeekTarget))
	{
		return static_cast<int32>(ENightmareItemEffectType::Speed);
	}
	// Heal early: drain is constant and a rolled heal (<= +30 of 200)
	// is fully absorbed below 90%, so waiting for 50% only hid the
	// behaviour for ~100s and risked dying with the item unused.
	if (StaminaFraction < 0.90f && bHasStaminaItem)
	{
		return static_cast<int32>(ENightmareItemEffectType::Stamina);
	}
	// Jump as a second escape layer while fleeing: once speed is
	// already helping, or when there is no speed item to spend.
	// Range widened 450 -> 650: at flee speed 620 vs enemy <=520 the
	// gap rarely closed under 450, so the jump item sat unused and
	// the player never saw a jump (PIE 2026-12-21).
	if (bHasJumpItem && !bJumpActive && bGrounded
		&& NearestEnemyDist < 650.0f && (bSpeedActive || !bHasSpeedItem))
	{
		return static_cast<int32>(ENightmareItemEffectType::Jump);
	}
	return INDEX_NONE;
}

void ANightmareCompanionActor::DiscardDebuffItems()
{
	if (!Inventory)
	{
		return;
	}
	// Never keep a debuff: it occupies one of only 3 slots and is never
	// used, which used to fill the inventory and stop all seeking.
	for (int32 Slot = 0; Slot < Inventory->GetSlotCount(); ++Slot)
	{
		UNightmareItemInstance* Item = Inventory->GetSlotItem(Slot);
		if (Item && !IsBeneficialItemDef(Item->GetDef()))
		{
			UE_LOG(LogTemp, Display,
				TEXT("COMPANION slot=%d discarded debuff item type=%d inventorySlot=%d"),
				SlotIndex, static_cast<int32>(Item->GetEffectType()), Slot);
			Inventory->ClearSlot(Slot);
		}
	}
}

void ANightmareCompanionActor::TryCollectNearbyPickups()
{
	if (!GetWorld())
	{
		return;
	}
	// Beneficial items only, both modes: HoldToUse goes to inventory,
	// TouchInstant applies on the spot (explicitly, wider than the
	// 80cm overlap sphere, and logged). 2D distance: pickups sit on
	// the ground ~88cm below the capsule centre, which ate most of
	// the old 200cm 3D collect radius.
	for (TActorIterator<ANightmarePickupActor> It(GetWorld()); It; ++It)
	{
		ANightmarePickupActor* Pickup = *It;
		if (!Pickup || Pickup->IsCollected() || Pickup->IsGameplayFrozen()
			|| !IsBeneficialItemDef(Pickup->GetItemDef()))
		{
			continue;
		}
		if (!IsPickupHeightReachable(GetActorLocation().Z, Pickup->GetActorLocation().Z))
		{
			continue; // through-floor collect from the storey below
		}
		const float Dist2D = FVector::Dist2D(GetActorLocation(), Pickup->GetActorLocation());
		const ENightmareItemEffectType Type = Pickup->GetItemDef().EffectType;
		if (Pickup->GetItemDef().InteractMode == ENightmareItemInteractMode::TouchInstant)
		{
			if (Dist2D <= 170.0f
				&& Pickup->TryTouchApply(Stamina, PlayerEffects, this))
			{
				++ItemsCollected;
				++ItemsUsed;
				AnnounceItemAction(TEXT("USED"), TEXT("使用"), Pickup->GetItemDef());
				UE_LOG(LogTemp, Display,
					TEXT("COMPANION slot=%d touch-used item type=%d dist=%.0f stamina=%.0f collected=%d used=%d"),
					SlotIndex, static_cast<int32>(Type), Dist2D,
					Stamina ? Stamina->GetCurrentStamina() : 0.0f,
					ItemsCollected, ItemsUsed);
			}
			continue;
		}
		if (!Inventory || Inventory->IsFull() || Dist2D > 260.0f)
		{
			continue;
		}
		const FNightmareItemDef DefBefore = Pickup->GetItemDef();
		if (Pickup->TryCollectInto(Inventory))
		{
			++ItemsCollected;
			AnnounceItemAction(TEXT("GOT"), TEXT("撿到"), DefBefore);
			UE_LOG(LogTemp, Display,
				TEXT("COMPANION slot=%d collected item type=%d dist=%.0f inventory=%d/%d total=%d"),
				SlotIndex, static_cast<int32>(Type), Dist2D,
				Inventory->CountOccupied(), Inventory->GetSlotCount(), ItemsCollected);
		}
	}
}

ANightmarePickupActor* ANightmareCompanionActor::FindSeekPickup(
	const ANightmareEnemyActor* Enemy, const APawn* LeaderPawn) const
{
	if (!GetWorld())
	{
		return nullptr;
	}
	const bool bInventoryFull = !Inventory || Inventory->IsFull();
	const float StaminaFraction = (Stamina && Stamina->GetMaxStamina() > 0.0f)
		? Stamina->GetCurrentStamina() / Stamina->GetMaxStamina() : 1.0f;
	const float Now = GetWorld()->GetTimeSeconds();
	ANightmarePickupActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<ANightmarePickupActor> It(GetWorld()); It; ++It)
	{
		ANightmarePickupActor* Pickup = *It;
		// Beneficial rolls only, both modes. The old search took any
		// HoldToUse item within 900cm (debuffs included) and ignored
		// TouchInstant entirely; with only ~3 pickups alive on the map
		// that usually meant no target at all, or a debuff target.
		if (!Pickup || Pickup->IsCollected() || Pickup->IsGameplayFrozen()
			|| !IsBeneficialItemDef(Pickup->GetItemDef()))
		{
			continue;
		}
		const bool bTouch = Pickup->GetItemDef().InteractMode
			== ENightmareItemInteractMode::TouchInstant;
		if (bInventoryFull && !bTouch)
		{
			continue; // nowhere to put it; touch items still apply
		}
		if (BlacklistedPickup.Get() == Pickup && Now < BlacklistUntilTime)
		{
			continue; // proved unreachable (stuck twice); try another
		}
		if (!IsPickupHeightReachable(GetActorLocation().Z, Pickup->GetActorLocation().Z))
		{
			continue; // a floor above/below: no stairs route, wedges indoors
		}
		const float Dist = FVector::Dist2D(GetActorLocation(), Pickup->GetActorLocation());
		// No living leader (observer phase): no leader penalty applied
		// and companions roamed the whole lot seeking, ending stuck
		// on roofs/in buildings, invisible to the observer (PIE
		// 2026-12-29). Cap the trip unless stamina is critical.
		const float SeekCap = (!LeaderPawn && StaminaFraction >= 0.35f)
			? LeaderLeashDist : SeekPickupMaxDist;
		if (Dist > SeekCap)
		{
			continue;
		}
		// Survival: do not dive onto a pickup an enemy is standing on,
		// unless stamina is critical and this is the heal.
		const bool bStaminaItem = Pickup->GetItemDef().EffectType
			== ENightmareItemEffectType::Stamina;
		if (Enemy && !(bStaminaItem && StaminaFraction < 0.30f)
			&& FVector::Dist2D(Enemy->GetActorLocation(), Pickup->GetActorLocation()) < 300.0f)
		{
			continue;
		}
		// Stay roughly with the team: a far pickup is only worth the
		// trip when stamina is low (otherwise the companion vanished
		// across the lot and its item behaviour was never seen).
		float LeaderPenalty = 0.0f;
		if (LeaderPawn)
		{
			const float PickupLeaderDist = FVector::Dist2D(
				LeaderPawn->GetActorLocation(), Pickup->GetActorLocation());
			if (PickupLeaderDist > 2600.0f && StaminaFraction >= 0.35f)
			{
				continue;
			}
			LeaderPenalty = FMath::Max(0.0f, PickupLeaderDist - 1400.0f) * 0.35f;
		}
		// Need-weighted score: heals matter more as stamina drops;
		// touch heals apply immediately, held heals can be timed.
		float Weight = 1.0f;
		if (bStaminaItem)
		{
			Weight = (StaminaFraction < 0.45f) ? 0.30f
				: (StaminaFraction < 0.75f) ? 0.55f : 0.85f;
		}
		float Score = Dist * Weight + LeaderPenalty;
		// Do not race a teammate who is clearly closer to the same item.
		for (TActorIterator<ANightmareCompanionActor> Other(GetWorld()); Other; ++Other)
		{
			if (*Other != this && !Other->IsHumanControlled()
				&& FVector::Dist2D(Other->GetActorLocation(), Pickup->GetActorLocation())
					< Dist - 200.0f)
			{
				Score *= 1.8f;
				break;
			}
		}
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Pickup;
		}
	}
	return Best;
}

void ANightmareCompanionActor::TryUseItemByCondition(
	float NearestEnemyDist, bool bNeedHighGround, float SeekPickupDist, bool bTraversalJumpDue)
{
	if (!Inventory || ItemUseCooldown > 0.0f)
	{
		return;
	}
	// Only beneficial rolls count as available: rolled items can be
	// debuffs (stamina -25..30, speed x0.4..1.8, jump x0.05..2.5).
	int32 SlotByType[3] = {INDEX_NONE, INDEX_NONE, INDEX_NONE};
	for (int32 Slot = 0; Slot < Inventory->GetSlotCount(); ++Slot)
	{
		UNightmareItemInstance* Item = Inventory->GetSlotItem(Slot);
		if (!Item || !Item->CanUse())
		{
			continue;
		}
		const FNightmareItemDef Def = Item->GetDef();
		const bool bBeneficial = IsBeneficialItemDef(Def);
		const int32 TypeIndex = static_cast<int32>(Def.EffectType);
		if (bBeneficial && SlotByType[TypeIndex] == INDEX_NONE)
		{
			SlotByType[TypeIndex] = Slot;
		}
	}
	const float StaminaFraction = (Stamina && Stamina->GetMaxStamina() > 0.0f)
		? Stamina->GetCurrentStamina() / Stamina->GetMaxStamina() : 1.0f;
	const bool bGrounded = GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround();
	const int32 Effect = DecideItemUseEffect(
		StaminaFraction, NearestEnemyDist, bNeedHighGround, bGrounded,
		SlotByType[0] != INDEX_NONE, SlotByType[1] != INDEX_NONE, SlotByType[2] != INDEX_NONE,
		PlayerEffects && PlayerEffects->HasActiveSpeedEffect(),
		PlayerEffects && PlayerEffects->HasActiveJumpEffect(),
		SeekPickupDist, bTraversalJumpDue);
	if (Effect == INDEX_NONE)
	{
		return;
	}
	const float StaminaBefore = Stamina ? Stamina->GetCurrentStamina() : 0.0f;
	UNightmareItemInstance* HeldItem = Inventory->GetSlotItem(SlotByType[Effect]);
	const FNightmareItemDef UsedDef = HeldItem ? HeldItem->GetDef() : FNightmareItemDef();
	if (!Inventory->TryUseSlot(SlotByType[Effect], Stamina, PlayerEffects))
	{
		return;
	}
	++ItemsUsed;
	// Short cooldown so a flee sequence (speed, then heal/jump) is not
	// stalled 1.5s between items.
	ItemUseCooldown = 0.6f;
	UE_LOG(LogTemp, Display,
		TEXT("COMPANION slot=%d used item type=%d stamina=%.0f->%.0f staminaFrac=%.2f enemyDist=%.0f seekDist=%.0f highGround=%d total=%d"),
		SlotIndex, Effect, StaminaBefore,
		Stamina ? Stamina->GetCurrentStamina() : 0.0f, StaminaFraction,
		FMath::Min(NearestEnemyDist, 99999.0f),
		FMath::Min(SeekPickupDist, 99999.0f), bNeedHighGround ? 1 : 0, ItemsUsed);
	AnnounceItemAction(TEXT("USED"), TEXT("使用"), UsedDef);
	if (Effect == static_cast<int32>(ENightmareItemEffectType::Jump))
	{
		// Spend the boost immediately with a deterministic launch at
		// the boosted velocity. ACharacter::Jump() only sets
		// bPressedJump; whether CMC consumed it before the same-tick
		// JumpZVelocity reset in Tick was ordering-dependent.
		RequestJump(700.0f * FMath::Max(UsedDef.JumpHeightMultiplier, 1.0f));
	}
}

void ANightmareCompanionActor::TickPossessedPickup(float DeltaSeconds)
{
	if (!HasAuthority()) { return; }
	ItemUseCooldown = FMath::Max(0.0f, ItemUseCooldown - DeltaSeconds);
	const int32 CollectedBefore = ItemsCollected;
	TryCollectNearbyPickups();
	// Same condition-use as the AI (heal when hurt etc.); no
	// enemy/seek context while possessed.
	TryUseItemByCondition(1.0e9f, false, 1.0e9f);
	if (ItemsCollected > CollectedBefore)
	{
		UE_LOG(LogTemp, Display,
			TEXT("OBSERVER_POSSESS_PICKUP slot=%d collected=%d used=%d"),
			SlotIndex, ItemsCollected, ItemsUsed);
	}
}

void ANightmareCompanionActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateSkeletalAnimation();
	UpdateActionLabel(DeltaSeconds);
	JumpCooldown = FMath::Max(0.0f, JumpCooldown - DeltaSeconds);

	if (bGameplayFrozen || bHumanControlled || !HasAuthority())
	{
		if (bGameplayFrozen)
		{
			// Re-assert every tick: possessed drive is by actor
			// offset from the spectator, never CMC velocity.
			ConsumeMovementInputVector();
			if (UCharacterMovementComponent* Move = GetCharacterMovement())
			{
				FVector V = Move->Velocity; V.X = 0.0f; V.Y = 0.0f;
				Move->Velocity = V;
			}
		}
		if (!bLoggedInactive)
		{
			bLoggedInactive = true;
			UE_LOG(LogTemp, Display,
				TEXT("COMPANION_AI slot=%d inactive frozen=%d human=%d authority=%d"),
				SlotIndex, bGameplayFrozen ? 1 : 0, bHumanControlled ? 1 : 0,
				HasAuthority() ? 1 : 0);
		}
		// Frozen/possessed/human time is not AI wedging: keep the
		// watchdog anchor fresh so release does not instantly
		// recover a companion that was held in place on purpose.
		WatchdogAnchor = GetActorLocation();
		WatchdogTime = 0.0f;
		WatchdogIntendedTime = 0.0f;
		return; // Host simulates companion AI; clients replicate movement/anim.
	}
	bLoggedInactive = false;
	BoundsRecoveryCooldown = FMath::Max(0.0f, BoundsRecoveryCooldown - DeltaSeconds);
	// Jumped/fell out of the play area: recover before any steering
	// aims further outward (no navmesh route back through the wall).
	if (TryBoundsRecovery())
	{
		return;
	}

	// Survival rules: stamina drains like the player's.
	if (Stamina)
	{
		Stamina->TickStamina(DeltaSeconds);
	}
	const float StaminaFraction = (Stamina && Stamina->GetMaxStamina() > 0.0f)
		? Stamina->GetCurrentStamina() / Stamina->GetMaxStamina() : 1.0f;

	ShootCooldown = FMath::Max(0.0f, ShootCooldown - DeltaSeconds);
	ItemUseCooldown = FMath::Max(0.0f, ItemUseCooldown - DeltaSeconds);
	DetourTimeRemaining = FMath::Max(0.0f, DetourTimeRemaining - DeltaSeconds);
	WanderRetargetTime -= DeltaSeconds;

	// Items first (priority 1): drop debuffs, collect/touch what is at
	// our feet, then decide use + seek before any flee/attack choice.
	DiscardDebuffItems();
	TryCollectNearbyPickups();

	APawn* LeaderPawn = ResolveLeader();
	const float LeaderDist = LeaderPawn
		? FVector::Dist2D(GetActorLocation(), LeaderPawn->GetActorLocation())
		: 0.0f;
	ANightmareEnemyActor* Enemy = FindNearestEnemy(ShootRange);
	const float EnemyDist = Enemy
		? FVector::Dist2D(GetActorLocation(), Enemy->GetActorLocation())
		: TNumericLimits<float>::Max();

	ANightmarePickupActor* Seek = FindSeekPickup(Enemy, LeaderPawn);
	const float SeekDist = Seek
		? FVector::Dist2D(GetActorLocation(), Seek->GetActorLocation())
		: TNumericLimits<float>::Max();
	if (SeekPickup.Get() != Seek)
	{
		SeekPickup = Seek;
		SeekStuckCount = 0;
		if (Seek)
		{
			UE_LOG(LogTemp, Display,
				TEXT("COMPANION_AI slot=%d seek target type=%d mode=%d dist=%.0f loc=%s staminaFrac=%.2f inventory=%d/%d"),
				SlotIndex, static_cast<int32>(Seek->GetItemDef().EffectType),
				static_cast<int32>(Seek->GetItemDef().InteractMode), SeekDist,
				*Seek->GetActorLocation().ToCompactString(), StaminaFraction,
				Inventory ? Inventory->CountOccupied() : 0,
				Inventory ? Inventory->GetSlotCount() : 0);
		}
	}

	const ENightmareCompanionBehavior Behavior = DecideBehavior(
		StaminaFraction, EnemyDist, SeekDist, LeaderDist, ShootRange);
	const bool bBehaviorChanged = Behavior != CurrentBehavior;
	CurrentBehavior = Behavior;

	FVector MoveTarget = GetActorLocation();
	float DesiredSpeed = 500.0f;
	switch (Behavior)
	{
	case ENightmareCompanionBehavior::SeekPickup:
		MoveTarget = Seek->GetActorLocation();
		DesiredSpeed = 600.0f;
		break;
	case ENightmareCompanionBehavior::Flee:
	{
		// Away from the enemy, biased toward the leader (team safety)
		// or map centre, so it does not corner itself on the lot edge.
		FVector Away = GetActorLocation() - Enemy->GetActorLocation();
		Away.Z = 0.0f;
		Away = Away.GetSafeNormal();
		if (Away.IsNearlyZero())
		{
			Away = FVector(1.0f, 0.0f, 0.0f);
		}
		const FVector Anchor = LeaderPawn
			? LeaderPawn->GetActorLocation() : FVector(0.0f, -100.0f, 0.0f);
		const FVector ToAnchor = (Anchor - GetActorLocation()).GetSafeNormal2D();
		MoveTarget = GetActorLocation()
			+ (Away * 0.80f + ToAnchor * 0.45f).GetSafeNormal2D() * 900.0f;
		DesiredSpeed = 620.0f;
		break;
	}
	case ENightmareCompanionBehavior::ReturnToLeader:
		MoveTarget = LeaderPawn->GetActorLocation()
			+ FRotator(0.0f, LeaderPawn->GetActorRotation().Yaw, 0.0f)
				.RotateVector(FormationOffsetForSlot(SlotIndex));
		DesiredSpeed = 600.0f;
		break;
	case ENightmareCompanionBehavior::Attack:
	{
		// Kite in a 950cm band instead of standing still to shoot:
		// back off when close, close in when far, strafe between.
		const FVector ToEnemy = (Enemy->GetActorLocation() - GetActorLocation())
			.GetSafeNormal2D();
		if (EnemyDist < 900.0f)
		{
			MoveTarget = GetActorLocation() - ToEnemy * 600.0f;
		}
		else if (EnemyDist > 1200.0f)
		{
			MoveTarget = GetActorLocation() + ToEnemy * 600.0f;
		}
		else
		{
			const FVector Strafe(-ToEnemy.Y, ToEnemy.X, 0.0f);
			MoveTarget = GetActorLocation()
				+ Strafe * ((SlotIndex % 2 == 0) ? 500.0f : -500.0f);
		}
		DesiredSpeed = 520.0f;
		break;
	}
	case ENightmareCompanionBehavior::Wander:
	default:
	{
		// Wander near the leader (visible to the player, inside the
		// fog), repicking on arrival or timeout. The old whole-lot
		// wander took the companion off-screen for long stretches.
		const float DistToWander = bHasWanderTarget
			? FVector::Dist2D(GetActorLocation(), WanderTarget) : 0.0f;
		if (!bHasWanderTarget || DistToWander < 140.0f || WanderRetargetTime <= 0.0f)
		{
			const FVector Anchor = LeaderPawn
				? LeaderPawn->GetActorLocation() : FVector(0.0f, -100.0f, 0.0f);
			const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
			const float Radius = FMath::FRandRange(350.0f, 850.0f);
			WanderTarget = Anchor + FVector(
				FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0f);
			WanderTarget.Z = GetActorLocation().Z;
			bHasWanderTarget = true;
			WanderRetargetTime = FMath::FRandRange(3.0f, 6.0f);
		}
		MoveTarget = WanderTarget;
		DesiredSpeed = 500.0f;
		break;
	}
	}

	// Stuck detection (no navmesh steering): if we meant to move but
	// barely displaced, sidestep on a detour; a seek pickup that
	// blocks us twice is blacklisted so another item is chosen.
	const float DistToTarget = FVector::Dist2D(GetActorLocation(), MoveTarget);
	WatchdogTime += DeltaSeconds;
	if (DistToTarget > 150.0f
		|| FMath::Abs(MoveTarget.Z - GetActorLocation().Z) > 180.0f)
	{
		WatchdogIntendedTime += DeltaSeconds;
	}
	StuckCheckTime += DeltaSeconds;
	if (StuckCheckTime >= 0.75f)
	{
		const float Moved = FVector::Dist2D(GetActorLocation(), StuckCheckLocation);
		if (Moved >= 120.0f)
		{
			ConsecutiveStuckCount = 0; // genuinely travelling again
		}
		if (DistToTarget > 70.0f && Moved < 35.0f && DetourTimeRemaining <= 0.0f)
		{
			// Pinned against a floor edge / low obstacle: jump up/over
			// first, detour as backup. Sidestep alone kept re-aiming at
			// a target across the pad lip and撞 the edge repeatedly.
			if (RequestJump(760.0f))
			{
				UE_LOG(LogTemp, Display,
					TEXT("COMPANION_JUMP slot=%d stuck-jump behavior=%s moved=%.0f targetDist=%.0f loc=%s"),
					SlotIndex, BehaviorName(Behavior), Moved, DistToTarget,
					*GetActorLocation().ToCompactString());
			}
			DetourSide = -DetourSide;
			const FVector ToTargetDir = (MoveTarget - GetActorLocation()).GetSafeNormal2D();
			const FVector Side(-ToTargetDir.Y, ToTargetDir.X, 0.0f);
			DetourTarget = GetActorLocation()
				+ (Side * DetourSide + ToTargetDir * 0.35f).GetSafeNormal2D() * 500.0f;
			DetourTimeRemaining = 1.2f;
			UE_LOG(LogTemp, Warning,
				TEXT("COMPANION_AI slot=%d STUCK behavior=%s moved=%.0f targetDist=%.0f detour=%s"),
				SlotIndex, BehaviorName(Behavior), Moved, DistToTarget,
				*DetourTarget.ToCompactString());
			{
				const float NowSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
				ConsecutiveStuckCount = (NowSec - LastStuckTime <= 12.0f)
					? ConsecutiveStuckCount + 1 : 1;
				LastStuckTime = NowSec;
				const float HeightAbove = GetActorLocation().Z
					- NightmareSceneLayout::GroundZ;
				if (ShouldStuckRecover(ConsecutiveStuckCount, HeightAbove))
				{
					RecoverToTeam(HeightAbove > 350.0f ? TEXT("roof") : TEXT("repeated"));
					return;
				}
			}
			if (Behavior == ENightmareCompanionBehavior::SeekPickup && Seek
				&& ++SeekStuckCount >= 2 && GetWorld())
			{
				BlacklistedPickup = Seek;
				BlacklistUntilTime = GetWorld()->GetTimeSeconds() + 20.0f;
				SeekPickup = nullptr;
				UE_LOG(LogTemp, Warning,
					TEXT("COMPANION_AI slot=%d seek pickup unreachable, blacklisted 20s loc=%s"),
					SlotIndex, *Seek->GetActorLocation().ToCompactString());
			}
			if (Behavior == ENightmareCompanionBehavior::Wander)
			{
				bHasWanderTarget = false;
				WanderRetargetTime = 0.0f;
			}
		}
		StuckCheckLocation = GetActorLocation();
		StuckCheckTime = 0.0f;
		// Watchdog: intended travel with ~no net displacement =
		// wedged indoors (oscillating detours defeat the per-window
		// moved check). No leader-distance / Attack gates: those
		// excluded exactly the House case (player indoors nearby,
		// companion in Attack kite, or player dead so LeaderDist=0).
		if (WatchdogTime >= 6.0f)
		{
			const float Net = FVector::Dist2D(GetActorLocation(), WatchdogAnchor);
			if (ShouldWatchdogRecover(Net, WatchdogIntendedTime, WatchdogTime))
			{
				UE_LOG(LogTemp, Warning,
					TEXT("COMPANION_AI slot=%d WATCHDOG behavior=%s net=%.0f intended=%.1fs window=%.1fs targetDist=%.0f leaderDist=%.0f loc=%s"),
					SlotIndex, BehaviorName(Behavior), Net,
					WatchdogIntendedTime, WatchdogTime, DistToTarget,
					LeaderDist, *GetActorLocation().ToCompactString());
				RecoverToTeam(TEXT("watchdog-indoor"));
				return;
			}
			if (WatchdogTime < 12.0f && Net < 350.0f
				&& WatchdogIntendedTime >= 4.0f)
			{
				// Slow slide / out-and-back detour: keep the anchor
				// and let the 12s endpoint check decide.
			}
			else
			{
				WatchdogAnchor = GetActorLocation();
				WatchdogTime = 0.0f;
				WatchdogIntendedTime = 0.0f;
			}
		}
	}
	const bool bOnDetour = DetourTimeRemaining > 0.0f;
	if (bOnDetour)
	{
		MoveTarget = DetourTarget;
		DesiredSpeed = FMath::Max(DesiredSpeed, 580.0f);
	}
	// Never steer at a point outside the fence (flee/wander/detour
	// targets near the edge used to aim through the wall, and a
	// traversal jump there could clear it). Recovery above is the
	// guarantee; this keeps exits rare in the first place.
	MoveTarget = ClampToPlayBounds(MoveTarget, 120.0f);

	// Use items before moving/shooting: heal early, speed to flee or
	// reach a far item, jump for contact escape / high ground / stuck.
	const bool bNeedHighGround = bOnDetour
		|| (MoveTarget.Z - GetActorLocation().Z > 150.0f);
	// Plain obstacle jump on the way to the target (seek/flee/return/
	// wander all move through the lot's barrels and pump islands).
	const int32 JumpsBefore = JumpsPerformed;
	TryObstacleJump(MoveTarget - GetActorLocation(), DistToTarget);
	// Periodic traversal jump: accumulate only while actually moving
	// toward a far target in seek/flee/return/wander. Every ~6s of
	// travel the companion hops (jump item if held, plain otherwise)
	// -- traversal over the lot's clutter and visible proof of jumping
	// in normal play, not only in the acceptance harness.
	const bool bTraversalBehavior =
		Behavior == ENightmareCompanionBehavior::SeekPickup
		|| Behavior == ENightmareCompanionBehavior::Flee
		|| Behavior == ENightmareCompanionBehavior::ReturnToLeader
		|| Behavior == ENightmareCompanionBehavior::Wander;
	if (bTraversalBehavior && DistToTarget > 300.0f
		&& GetVelocity().Size2D() > 180.0f)
	{
		TraversalJumpTime += DeltaSeconds;
	}
	const bool bTraversalJumpDue = TraversalJumpTime >= 6.0f;
	TryUseItemByCondition(EnemyDist, bNeedHighGround,
		Behavior == ENightmareCompanionBehavior::SeekPickup
			? SeekDist : TNumericLimits<float>::Max(),
		bTraversalJumpDue);
	if (bTraversalJumpDue && JumpsPerformed == JumpsBefore)
	{
		if (RequestJump(720.0f))
		{
			UE_LOG(LogTemp, Display,
				TEXT("COMPANION_JUMP slot=%d traversal hop behavior=%s targetDist=%.0f total=%d"),
				SlotIndex, BehaviorName(Behavior), DistToTarget, JumpsPerformed);
		}
	}
	if (JumpsPerformed > JumpsBefore)
	{
		TraversalJumpTime = 0.0f;
	}

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		// Reset to unmodified baselines, then let timed effects apply
		// their multipliers on top (otherwise setting MaxWalkSpeed
		// here would erase the Speed item every tick).
		Move->MaxWalkSpeed = DesiredSpeed;
		Move->JumpZVelocity = 700.0f;
		Move->GravityScale = 1.0f;
		if (PlayerEffects)
		{
			PlayerEffects->CaptureBaselineFromMovement(Move);
			PlayerEffects->TickEffects(DeltaSeconds, Move);
		}
	}
	FVector ToTarget = MoveTarget - GetActorLocation();
	ToTarget.Z = 0.0f;
	if (ToTarget.Size() > 40.0f)
	{
		// Feed CharacterMovement input (consumed with
		// bRunPhysicsWithNoController); writing Velocity directly
		// never displaced the pawn. bOrientRotationToMovement
		// turns the capsule toward travel direction.
		AddMovementInput(ToTarget.GetSafeNormal(), 1.0f);
	}

	// Attack last: shoot only in Attack behaviour, plus contact-range
	// self-defence while fleeing (survival). Seeking/fleeing/returning
	// are never interrupted to trade shots.
	const bool bMayShoot = Enemy && ShootCooldown <= 0.0f
		&& (Behavior == ENightmareCompanionBehavior::Attack
			|| EnemyDist < ContactEnemyDist);
	if (bMayShoot)
	{
		TryShootAt(Enemy);
		ShootCooldown = ShootCooldownSeconds;
		UE_LOG(LogTemp, Display,
			TEXT("COMPANION_AI slot=%d shoot behavior=%s enemyDist=%.0f shots=%d"),
			SlotIndex, BehaviorName(Behavior), EnemyDist, ShotsFired);
	}

	// Behaviour log: on change, plus a 2s heartbeat with the numbers
	// that explain the choice (this is the issues 5-6 diagnostic).
	BehaviorLogTime -= DeltaSeconds;
	if (bBehaviorChanged || BehaviorLogTime <= 0.0f)
	{
		BehaviorLogTime = 2.0f;
		// Visibility guard + position heartbeat (PIE 2026-12-29:
		// alive and using items but not seen/found). Log where it is
		// and whether the meshes claim visible; re-assert visibility
		// so a stray hide cannot persist silently.
		bool bMeshVisible = false;
		if (bSkeletalVisual)
		{
			USkeletalMeshComponent* Meshes[3] = {GetMesh(), ClothingMesh, ShoesMesh};
			for (USkeletalMeshComponent* MeshComp : Meshes)
			{
				if (MeshComp && (!MeshComp->IsVisible() || MeshComp->bHiddenInGame))
				{
					UE_LOG(LogTemp, Warning,
						TEXT("COMPANION_VIS slot=%d mesh %s was hidden, restoring loc=%s"),
						SlotIndex, *MeshComp->GetName(),
						*GetActorLocation().ToCompactString());
					MeshComp->SetVisibility(true);
					MeshComp->SetHiddenInGame(false);
				}
			}
			bMeshVisible = GetMesh() && GetMesh()->IsVisible() && !GetMesh()->bHiddenInGame;
		}
		UE_LOG(LogTemp, Display,
			TEXT("COMPANION_AI slot=%d behavior=%s loc=%s meshVisible=%d actorHidden=%d staminaFrac=%.2f enemyDist=%.0f seekDist=%.0f leaderDist=%.0f targetDist=%.0f desiredSpeed=%.0f vel=%.0f inventory=%d/%d collected=%d used=%d jumps=%d detour=%d"),
			SlotIndex, BehaviorName(Behavior),
			*GetActorLocation().ToCompactString(),
			bMeshVisible ? 1 : 0, IsHidden() ? 1 : 0, StaminaFraction,
			FMath::Min(EnemyDist, 99999.0f), FMath::Min(SeekDist, 99999.0f),
			LeaderDist, DistToTarget, DesiredSpeed,
			GetVelocity().Size2D(),
			Inventory ? Inventory->CountOccupied() : 0,
			Inventory ? Inventory->GetSlotCount() : 0,
			ItemsCollected, ItemsUsed, JumpsPerformed, bOnDetour ? 1 : 0);
	}
}
