// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareAcceptanceSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NightmareAmmoComponent.h"
#include "NightmareDevCharacter.h"
#include "NightmareCompanionActor.h"
#include "NightmareEnemyActor.h"
#include "NightmareEnemyHealthComponent.h"
#include "NightmareEnemyTypes.h"
#include "NightmareFlowGameMode.h"
#include "NightmareGameState.h"
#include "NightmareHudLayout.h"
#include "NightmareFlowPlayerController.h"
#include "NightmarePickupActor.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareItemTypes.h"
#include "NightmareStaminaComponent.h"
#include "NightmareSpectatorPawn.h"
#include "NightmareWeaponComponent.h"
#include "NightmareProjectileActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogNightmareAcceptance, Log, All);

namespace
{
	constexpr float StepTimeoutSeconds = 30.0f;
	constexpr float FastDrainPerSecond = 200.0f;
}

void UNightmareAcceptanceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bActive = FParse::Param(FCommandLine::Get(), TEXT("NightmareAcceptance"));
	if (bActive)
	{
		UE_LOG(LogNightmareAcceptance, Display, TEXT("ACCEPTANCE BEGIN"));
	}
}

TStatId UNightmareAcceptanceSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNightmareAcceptanceSubsystem, STATGROUP_Tickables);
}

void UNightmareAcceptanceSubsystem::Report(bool bPass, const FString& StepName)
{
	if (bPass)
	{
		++PassCount;
		UE_LOG(LogNightmareAcceptance, Display, TEXT("ACCEPTANCE PASS: %s"), *StepName);
	}
	else
	{
		++FailCount;
		UE_LOG(LogNightmareAcceptance, Error, TEXT("ACCEPTANCE FAIL: %s"), *StepName);
	}
}

void UNightmareAcceptanceSubsystem::Advance(EStep Next)
{
	Step = Next;
	StepTime = 0.0f;
}

void UNightmareAcceptanceSubsystem::Finish()
{
	UE_LOG(LogNightmareAcceptance, Display, TEXT("ACCEPTANCE DONE pass=%d fail=%d"), PassCount, FailCount);
	bActive = false;
	if (UWorld* World = GetWorld())
	{
		UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
	}
}

ANightmareFlowGameMode* UNightmareAcceptanceSubsystem::GetFlowGM() const
{
	UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr;
}

ANightmareFlowPlayerController* UNightmareAcceptanceSubsystem::GetFlowPC() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(It->Get()))
		{
			return FlowPC;
		}
	}
	return nullptr;
}

void UNightmareAcceptanceSubsystem::SetPawnDrain(float DrainPerSecond)
{
	ANightmareFlowPlayerController* FlowPC = GetFlowPC();
	ANightmareDevCharacter* DevChar = FlowPC ? Cast<ANightmareDevCharacter>(FlowPC->GetPawn()) : nullptr;
	if (DevChar)
	{
		if (UNightmareStaminaComponent* Stamina = DevChar->FindComponentByClass<UNightmareStaminaComponent>())
		{
			Stamina->SetStaminaDrainPerSecond(DrainPerSecond);
		}
	}
}

void UNightmareAcceptanceSubsystem::SetCompanionDrain(float DrainPerSecond)
{
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
		{
			if (UNightmareStaminaComponent* Stamina = It->GetStamina())
			{
				Stamina->SetStaminaDrainPerSecond(DrainPerSecond);
			}
		}
	}
}

void UNightmareAcceptanceSubsystem::TopUpCompanions()
{
	// Deterministic spectator setup: an enemy overlap must not kill
	// the companion mid-check and settle the round early.
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
		{
			if (UNightmareStaminaComponent* Stamina = It->GetStamina())
			{
				Stamina->ResetStamina();
			}
		}
	}
}

void UNightmareAcceptanceSubsystem::KillAllCompanions()
{
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
		{
			if (UNightmareStaminaComponent* Stamina = It->GetStamina())
			{
				Stamina->ApplyDelta(-10000.0f);
			}
		}
	}
}

int32 UNightmareAcceptanceSubsystem::CountActorsOfClass(UClass* Class) const
{
	UWorld* World = GetWorld();
	if (!World || !Class)
	{
		return 0;
	}
	int32 Count = 0;
	for (TActorIterator<AActor> It(World, Class); It; ++It)
	{
		++Count;
	}
	return Count;
}

void UNightmareAcceptanceSubsystem::TakeShot(const FString& Name)
{
	if (ANightmareFlowPlayerController* FlowPC = GetFlowPC())
	{
		FlowPC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1280x720 filename=%s"), *Name));
	}
}

void UNightmareAcceptanceSubsystem::Tick(float DeltaTime)
{
	if (!bActive)
	{
		return;
	}
	StepTime += DeltaTime;
	ANightmareFlowGameMode* FlowGM = GetFlowGM();
	ANightmareFlowPlayerController* FlowPC = GetFlowPC();
	const bool bTimedOut = StepTime > StepTimeoutSeconds;

	switch (Step)
	{
	case EStep::WaitMainMenu:
		if (FlowGM && FlowPC && FlowGM->GetFlowPhase() == ENightmareFlowPhase::MainMenu)
		{
			Report(true, TEXT("U1 main menu phase"));
			TakeShot(TEXT("acceptance_01_main_menu"));
			Advance(EStep::StartGame);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("U1 main menu phase (timeout)"));
			Finish();
		}
		break;

	case EStep::StartGame:
		FlowGM->StartGameplay(FlowPC);
		Advance(EStep::WaitPlaying);
		break;

	case EStep::WaitPlaying:
		if (FlowGM && FlowGM->GetFlowPhase() == ENightmareFlowPhase::Playing)
		{
			Report(true, TEXT("U2 start game enters Playing"));
			Report(CountActorsOfClass(ANightmareEnemyActor::StaticClass()) >= 1, TEXT("opening enemies spawned"));
			Report(CountActorsOfClass(ANightmarePickupActor::StaticClass()) >= 1, TEXT("opening pickups spawned"));
			Report(CountActorsOfClass(ANightmareCompanionActor::StaticClass()) == 1, TEXT("one AI companion spawned (default)"));
			if (ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(FlowPC->GetPawn()))
			{
				const FNightmareHudSnapshot Snap =
					UNightmareHudLayout::BuildSnapshot(DevChar->BuildHudInput());
				Report(Snap.StaminaRatio > 0.9f && Snap.StaminaText.Contains(TEXT("/ 200")),
					TEXT("HUD stamina bar near full with numeric label at round start"));
				Report(Snap.bShowRoundClock && Snap.PhaseText == TEXT("探索")
					&& (Snap.CountdownText == TEXT("5:00") || Snap.CountdownText.StartsWith(TEXT("4:5"))),
					TEXT("HUD countdown starts at 5:00 in exploration phase"));
			}
			TakeShot(TEXT("acceptance_02_playing"));
			Advance(EStep::EnemyDebuff);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("U2 start game enters Playing (timeout)"));
			Finish();
		}
		break;


	case EStep::EnemyDebuff:
	{
		// Debuff-eating prototype: Walk enemy detours to a harmful
		// pickup, stacks; at cap 5 it stops; stacked hit slows player.
		ANightmareDevCharacter* DevChar = FlowPC
			? Cast<ANightmareDevCharacter>(FlowPC->GetPawn()) : nullptr;
		UWorld* World = GetWorld();
		if (!DevChar || !World)
		{
			Report(false, TEXT("enemy eats debuff (no player/world)"));
			Advance(EStep::WaitCompanionItem);
			break;
		}
		EnemyDebuffPhaseTime += DeltaTime;
		auto SpawnDebuffPickup = [&](const FVector& Loc) -> ANightmarePickupActor*
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmarePickupActor* Pickup = World->SpawnActor<ANightmarePickupActor>(
				ANightmarePickupActor::StaticClass(), Loc, FRotator::ZeroRotator, Params);
			if (Pickup)
			{
				FNightmareItemDef Def;
				Def.ItemId = TEXT("AcceptanceDebuff");
				Def.DisplayName = TEXT("Debuff");
				Def.MaxUses = 1;
				Def.EffectType = ENightmareItemEffectType::Stamina;
				Def.InteractMode = ENightmareItemInteractMode::HoldToUse;
				Def.StaminaDeltaOnUse = -20.0f;
				Pickup->SetItemDef(Def);
			}
			return Pickup;
		};
		if (EnemyDebuffPhase == 0)
		{
			// Aggro priority would (correctly) cancel detours with the
			// player nearby; park the player far away for eat/cap
			// scenarios, restored in the aggro phase below.
			if (DevChar)
			{
				DevChar->SetActorLocation(FVector(-2400.0f, 2200.0f, 220.0f));
			}
			// Outdoor lot south of spawn, clear of building footprints.
			const FVector Base(600.0f, -1200.0f, 190.0f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmareEnemyActor* Enemy = World->SpawnActor<ANightmareEnemyActor>(
				ANightmareEnemyActor::StaticClass(), Base, FRotator::ZeroRotator, Params);
			if (!Enemy)
			{
				Report(false, TEXT("enemy eats debuff (spawn failed)"));
				Advance(EStep::WaitCompanionItem);
				break;
			}
			FNightmareEnemyStats Stats;
			Stats.MoveSpeed = 520.0f;
			Stats.AttackPower = 10.0f;
			Enemy->ApplyStats(Stats);
			Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
			Enemy->SetMoveMode(ENightmareEnemyMoveMode::Chase);
			Enemy->ForceDebuffSeekDecision();
			DebuffEnemy = Enemy;
			SpawnDebuffPickup(Base + FVector(500.0f, 0.0f, 0.0f));
			EnemyDebuffPhase = 1;
			EnemyDebuffPhaseTime = 0.0f;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("ENEMY_DEBUFF_ACCEPT setup enemy=(%.0f,%.0f) pickup 500cm east"),
				Base.X, Base.Y);
		}
		else if (EnemyDebuffPhase == 1)
		{
			ANightmareEnemyActor* Enemy = DebuffEnemy.Get();
			if (Enemy && Enemy->GetDebuffStacks() >= 1)
			{
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_DEBUFF_ACCEPT ate stacks=%d attack=%.1f speed=%.1f scale=%.3f"),
					Enemy->GetDebuffStacks(), Enemy->GetEffectiveAttackPower(),
					Enemy->GetEffectiveMoveSpeedPublic(),
					ANightmareEnemyActor::DebuffScaleMultiplier(Enemy->GetDebuffStacks()));
				Report(true, TEXT("walk enemy detours and eats debuff pickup"));
				Enemy->SetDebuffStacks(ANightmareEnemyActor::MaxDebuffStacks);
				// Keep it from reaching the player (touch despawn)
				// during the cap wait: slow wander away from pickup2.
				FNightmareEnemyStats SlowStats;
				SlowStats.MoveSpeed = 60.0f;
				SlowStats.AttackPower = 10.0f;
				Enemy->ApplyStats(SlowStats);
				Enemy->SetMoveMode(ENightmareEnemyMoveMode::Wander);
				Enemy->SetWanderDirection(FVector(-1.0f, 0.0f, 0.0f));
				Enemy->SetTimeUntilRetarget(60.0f);
				Enemy->ForceDebuffSeekDecision();
				DebuffPickup2 = SpawnDebuffPickup(
					Enemy->GetActorLocation() + FVector(400.0f, 0.0f, 0.0f));
				EnemyDebuffPhase = 2;
				EnemyDebuffPhaseTime = 0.0f;
			}
			else if (EnemyDebuffPhaseTime > 12.0f)
			{
				Report(false, TEXT("walk enemy detours and eats debuff pickup (timeout)"));
				Advance(EStep::WaitCompanionItem);
			}
		}
		else if (EnemyDebuffPhase == 2)
		{
			ANightmareEnemyActor* Enemy = DebuffEnemy.Get();
			ANightmarePickupActor* Pickup2 = DebuffPickup2.Get();
			if (EnemyDebuffPhaseTime > 3.0f)
			{
				const bool bCapped = Enemy
					&& Enemy->GetDebuffStacks() == ANightmareEnemyActor::MaxDebuffStacks
					&& Pickup2 && !Pickup2->IsCollected();
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_DEBUFF_ACCEPT cap stacks=%d pickup2Collected=%d"),
					Enemy ? Enemy->GetDebuffStacks() : -1,
					(Pickup2 && Pickup2->IsCollected()) ? 1 : 0);
				Report(bCapped, TEXT("full-stack enemy stops eating debuffs"));
				// Chain slow: stacked hit on the player.
				bool bSlowed = false;
				if (Enemy && DevChar->GetNightmareStamina())
				{
					Enemy->SetActorLocation(DevChar->GetActorLocation());
					Enemy->TryAttackPlayer(DevChar->GetNightmareStamina(), DevChar);
					if (UNightmarePlayerEffectComponent* Effects = DevChar->GetPlayerEffects())
					{
						bSlowed = Effects->HasActiveSpeedEffect();
					}
				}
				Report(bSlowed, TEXT("stacked enemy hit slows player (chain)"));
				if (Pickup2) { Pickup2->Destroy(); }
				// Unstuck scenario: Walk enemy wanders head-on into a
				// spawned wall; tangent sidestep must displace it
				// sideways (ENEMY_UNSTUCK trigger in log).
				FActorSpawnParameters WallParams;
				WallParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				const FTransform WallTransform(FRotator::ZeroRotator,
					FVector(900.0f, -1200.0f, 200.0f), FVector(0.5f, 6.0f, 3.0f));
				AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(
					AStaticMeshActor::StaticClass(), WallTransform, WallParams);
				if (Wall)
				{
					UStaticMeshComponent* WallComp = Wall->GetStaticMeshComponent();
					WallComp->SetMobility(EComponentMobility::Movable);
					if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
					{
						WallComp->SetStaticMesh(Cube);
					}
					WallComp->SetCollisionProfileName(TEXT("BlockAll"));
					WallComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
					UnstuckWall = Wall;
				}
				ANightmareEnemyActor* Wedged = World->SpawnActor<ANightmareEnemyActor>(
					ANightmareEnemyActor::StaticClass(), FVector(700.0f, -1200.0f, 190.0f),
					FRotator::ZeroRotator, WallParams);
				if (!Wedged || !Wall)
				{
					Report(false, TEXT("walk enemy unstucks from wall (spawn failed)"));
					if (Wall) { Wall->Destroy(); }
					Advance(EStep::WaitCompanionItem);
					break;
				}
				FNightmareEnemyStats WedgeStats;
				WedgeStats.MoveSpeed = 300.0f;
				WedgeStats.AttackPower = 10.0f;
				Wedged->ApplyStats(WedgeStats);
				// Full stacks: no debuff detour may steer it diagonally
				// along the wall; it must wedge head-on and unstuck.
				Wedged->SetDebuffStacks(ANightmareEnemyActor::MaxDebuffStacks);
				Wedged->SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
				Wedged->SetMoveMode(ENightmareEnemyMoveMode::Wander);
				Wedged->SetWanderDirection(FVector(1.0f, 0.0f, 0.0f));
				Wedged->SetTimeUntilRetarget(60.0f);
				UnstuckEnemy = Wedged;
				UnstuckStartLocation = Wedged->GetActorLocation();
				EnemyDebuffPhase = 3;
				EnemyDebuffPhaseTime = 0.0f;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_UNSTUCK_ACCEPT setup enemy=(%.0f,%.0f) wall x=900"),
					UnstuckStartLocation.X, UnstuckStartLocation.Y);
			}
		}
		else if (EnemyDebuffPhase == 3)
		{
			ANightmareEnemyActor* Wedged = UnstuckEnemy.Get();
			const float Lateral = Wedged
				? FMath::Abs(Wedged->GetActorLocation().Y - UnstuckStartLocation.Y) : 0.0f;
			if (Wedged && Lateral > 150.0f)
			{
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_UNSTUCK_ACCEPT escaped start=(%.0f,%.0f) end=(%.0f,%.0f) lateral=%.0f"),
					UnstuckStartLocation.X, UnstuckStartLocation.Y,
					Wedged->GetActorLocation().X, Wedged->GetActorLocation().Y, Lateral);
				Report(true, TEXT("walk enemy unstucks from wall (tangent sidestep)"));
				Wedged->Destroy();
				if (AActor* Wall = UnstuckWall.Get()) { Wall->Destroy(); }
				EnemyDebuffPhase = 4;
				EnemyDebuffPhaseTime = 0.0f;
			}
			else if (EnemyDebuffPhaseTime > 10.0f)
			{
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_UNSTUCK_ACCEPT timeout end=(%.0f,%.0f) lateral=%.0f"),
					Wedged ? Wedged->GetActorLocation().X : 0.0f,
					Wedged ? Wedged->GetActorLocation().Y : 0.0f, Lateral);
				Report(false, TEXT("walk enemy unstucks from wall (timeout)"));
				if (Wedged) { Wedged->Destroy(); }
				if (AActor* Wall = UnstuckWall.Get()) { Wall->Destroy(); }
				EnemyDebuffPhase = 4;
				EnemyDebuffPhaseTime = 0.0f;
			}
		}
		else if (EnemyDebuffPhase == 4)
		{
			// Hover debuff: descends to a ground pickup, eats, cap 4.
			const FVector Base(600.0f, -1200.0f, 350.0f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmareEnemyActor* Hover = World->SpawnActor<ANightmareEnemyActor>(
				ANightmareEnemyActor::StaticClass(), Base, FRotator::ZeroRotator, Params);
			if (!Hover)
			{
				Report(false, TEXT("hover enemy eats debuff (spawn failed)"));
				Advance(EStep::WaitCompanionItem);
				break;
			}
			FNightmareEnemyStats Stats;
			Stats.MoveSpeed = 520.0f;
			Stats.AttackPower = 10.0f;
			Hover->ApplyStats(Stats);
			Hover->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
			Hover->SetMoveMode(ENightmareEnemyMoveMode::Chase);
			Hover->ForceDebuffSeekDecision();
			DebuffEnemy = Hover;
			SpawnDebuffPickup(FVector(1100.0f, -1200.0f, 190.0f));
			EnemyDebuffPhase = 5;
			EnemyDebuffPhaseTime = 0.0f;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("ENEMY_DEBUFF_ACCEPT hover setup enemy=(%.0f,%.0f,%.0f) pickup 500cm east ground"),
				Base.X, Base.Y, Base.Z);
		}
		else if (EnemyDebuffPhase == 5)
		{
			ANightmareEnemyActor* Hover = DebuffEnemy.Get();
			if (Hover && Hover->GetDebuffStacks() >= 1)
			{
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_DEBUFF_ACCEPT hover ate stacks=%d/%d z=%.0f attack=%.1f scale=%.3f"),
					Hover->GetDebuffStacks(), Hover->GetMaxDebuffStacks(),
					Hover->GetActorLocation().Z, Hover->GetEffectiveAttackPower(),
					ANightmareEnemyActor::DebuffScaleMultiplier(Hover->GetDebuffStacks()));
				Report(true, TEXT("hover enemy descends and eats debuff pickup"));
				Hover->SetDebuffStacks(ANightmareEnemyActor::MaxHoverDebuffStacks);
				FNightmareEnemyStats SlowStats;
				SlowStats.MoveSpeed = 60.0f;
				SlowStats.AttackPower = 10.0f;
				Hover->ApplyStats(SlowStats);
				Hover->SetMoveMode(ENightmareEnemyMoveMode::Wander);
				Hover->SetWanderDirection(FVector(-1.0f, 0.0f, 0.0f));
				Hover->SetTimeUntilRetarget(60.0f);
				Hover->ForceDebuffSeekDecision();
				DebuffPickup2 = SpawnDebuffPickup(
					Hover->GetActorLocation() + FVector(400.0f, 0.0f, -100.0f));
				EnemyDebuffPhase = 6;
				EnemyDebuffPhaseTime = 0.0f;
			}
			else if (EnemyDebuffPhaseTime > 12.0f)
			{
				Report(false, TEXT("hover enemy descends and eats debuff pickup (timeout)"));
				Advance(EStep::WaitCompanionItem);
			}
		}
		else if (EnemyDebuffPhase == 6)
		{
			ANightmareEnemyActor* Hover = DebuffEnemy.Get();
			ANightmarePickupActor* Pickup2 = DebuffPickup2.Get();
			if (EnemyDebuffPhaseTime > 3.0f)
			{
				const bool bCapped = Hover
					&& Hover->GetDebuffStacks() == ANightmareEnemyActor::MaxHoverDebuffStacks
					&& Pickup2 && !Pickup2->IsCollected();
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_DEBUFF_ACCEPT hover cap stacks=%d pickup2Collected=%d z=%.0f"),
					Hover ? Hover->GetDebuffStacks() : -1,
					(Pickup2 && Pickup2->IsCollected()) ? 1 : 0,
					Hover ? Hover->GetActorLocation().Z : 0.0f);
				Report(bCapped, TEXT("hover full-stack (4) stops eating debuffs"));
				if (Pickup2) { Pickup2->Destroy(); }
				if (Hover) { Hover->Destroy(); }
				EnemyDebuffPhase = 7;
				EnemyDebuffPhaseTime = 0.0f;
			}
		}
		else if (EnemyDebuffPhase == 7)
		{
			// Aggro priority: enemy detouring to a debuff east, then
			// the player appears west within point-blank range; it
			// must abandon the pickup and chase the player.
			const FVector Base(600.0f, -1200.0f, 190.0f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmareEnemyActor* Enemy = World->SpawnActor<ANightmareEnemyActor>(
				ANightmareEnemyActor::StaticClass(), Base, FRotator::ZeroRotator, Params);
			if (!Enemy || !DevChar)
			{
				Report(false, TEXT("aggro overrides debuff detour (spawn failed)"));
				Advance(EStep::WaitCompanionItem);
				break;
			}
			FNightmareEnemyStats Stats;
			Stats.MoveSpeed = 300.0f;
			Stats.AttackPower = 10.0f;
			Enemy->ApplyStats(Stats);
			Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
			Enemy->SetMoveMode(ENightmareEnemyMoveMode::Wander);
			Enemy->SetWanderDirection(FVector(1.0f, 0.0f, 0.0f));
			Enemy->ForceDebuffSeekDecision();
			DebuffEnemy = Enemy;
			DebuffPickup2 = SpawnDebuffPickup(Base + FVector(600.0f, 0.0f, 0.0f));
			EnemyDebuffPhase = 8;
			EnemyDebuffPhaseTime = 0.0f;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("ENEMY_AGGRO_ACCEPT setup enemy=(%.0f,%.0f) pickup east, player far"),
				Base.X, Base.Y);
		}
		else if (EnemyDebuffPhase == 8)
		{
			ANightmareEnemyActor* Enemy = DebuffEnemy.Get();
			if (EnemyDebuffPhaseTime > 1.0f && EnemyDebuffPhaseTime < 1.5f && DevChar)
			{
				// Player appears 700cm west (point-blank aggro).
				DevChar->SetActorLocation(FVector(-100.0f, -1200.0f, 220.0f));
			}
			if (EnemyDebuffPhaseTime > 3.0f)
			{
				ANightmarePickupActor* Pickup2 = DebuffPickup2.Get();
				const bool bAbandoned = Enemy && Enemy->IsAggroLocked()
					&& Pickup2 && !Pickup2->IsCollected()
					&& Enemy->GetDebuffStacks() == 0;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_AGGRO_ACCEPT locked=%d pickupCollected=%d stacks=%d enemy=(%.0f,%.0f)"),
					(Enemy && Enemy->IsAggroLocked()) ? 1 : 0,
					(Pickup2 && Pickup2->IsCollected()) ? 1 : 0,
					Enemy ? Enemy->GetDebuffStacks() : -1,
					Enemy ? Enemy->GetActorLocation().X : 0.0f,
					Enemy ? Enemy->GetActorLocation().Y : 0.0f);
				Report(bAbandoned, TEXT("aggro overrides debuff detour"));
				if (Pickup2) { Pickup2->Destroy(); }
				if (Enemy) { Enemy->Destroy(); }
				if (DevChar)
				{
					DevChar->SetActorLocation(FVector(-2400.0f, 2200.0f, 220.0f));
				}
				EnemyDebuffPhase = 9;
				EnemyDebuffPhaseTime = 0.0f;
			}
		}
		else if (EnemyDebuffPhase == 9)
		{
			// Separation: 5 walk enemies clustered tight, same wander
			// heading; spread (max pair distance) must grow.
			ClusterEnemies.Reset();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			for (int32 i = 0; i < 5; ++i)
			{
				ANightmareEnemyActor* Enemy = World->SpawnActor<ANightmareEnemyActor>(
					ANightmareEnemyActor::StaticClass(),
					FVector(600.0f + (i % 3) * 70.0f, -1200.0f + (i / 3) * 70.0f, 190.0f),
					FRotator::ZeroRotator, Params);
				if (!Enemy) { continue; }
				FNightmareEnemyStats Stats;
				Stats.MoveSpeed = 250.0f;
				Stats.AttackPower = 10.0f;
				Enemy->ApplyStats(Stats);
				Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Walk);
				Enemy->SetDebuffStacks(ANightmareEnemyActor::MaxDebuffStacks);
				Enemy->SetMoveMode(ENightmareEnemyMoveMode::Wander);
				Enemy->SetWanderDirection(FVector(1.0f, 0.0f, 0.0f));
				Enemy->SetTimeUntilRetarget(60.0f);
				ClusterEnemies.Add(Enemy);
			}
			ClusterStartSpread = 0.0f;
			for (int32 i = 0; i < ClusterEnemies.Num(); ++i)
			{
				for (int32 j = i + 1; j < ClusterEnemies.Num(); ++j)
				{
					if (ClusterEnemies[i].IsValid() && ClusterEnemies[j].IsValid())
					{
						ClusterStartSpread = FMath::Max(ClusterStartSpread,
							static_cast<float>(FVector::Dist2D(
								ClusterEnemies[i]->GetActorLocation(),
								ClusterEnemies[j]->GetActorLocation())));
					}
				}
			}
			EnemyDebuffPhase = 10;
			EnemyDebuffPhaseTime = 0.0f;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("ENEMY_SEPARATION_ACCEPT setup count=%d startSpread=%.0f"),
				ClusterEnemies.Num(), ClusterStartSpread);
		}
		else if (EnemyDebuffPhase == 10)
		{
			if (EnemyDebuffPhaseTime > 4.0f)
			{
				float Spread = 0.0f;
				float MinPair = TNumericLimits<float>::Max();
				for (int32 i = 0; i < ClusterEnemies.Num(); ++i)
				{
					for (int32 j = i + 1; j < ClusterEnemies.Num(); ++j)
					{
						if (ClusterEnemies[i].IsValid() && ClusterEnemies[j].IsValid())
						{
							const float D = FVector::Dist2D(
								ClusterEnemies[i]->GetActorLocation(),
								ClusterEnemies[j]->GetActorLocation());
							Spread = FMath::Max(Spread, D);
							MinPair = FMath::Min(MinPair, D);
						}
					}
				}
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("ENEMY_SEPARATION_ACCEPT startSpread=%.0f endSpread=%.0f minPair=%.0f"),
					ClusterStartSpread, Spread, MinPair);
				Report(Spread > ClusterStartSpread + 150.0f,
					TEXT("clustered enemies separate"));
				for (auto& Weak : ClusterEnemies)
				{
					if (Weak.IsValid()) { Weak->Destroy(); }
				}
				ClusterEnemies.Reset();
				if (DevChar)
				{
					DevChar->SetActorLocation(FVector(0.0f, -950.0f, 220.0f));
				}
				Advance(EStep::WaitCompanionItem);
			}
		}
		break;
	}

	case EStep::WaitCompanionItem:
	{
		// Deterministic NPC item check: drop a HoldToUse stamina item at
		// the companion's feet with its stamina low; it must collect it
		// into inventory and then use it by condition (log COMPANION).
		ANightmareCompanionActor* Companion = nullptr;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
			{
				Companion = *It;
				break;
			}
		}
		if (!Companion)
		{
			Report(false, TEXT("companion collects and uses item (no companion)"));
			Advance(EStep::DrainToFail1);
			break;
		}
		if (!bCompanionItemSetup)
		{
			bCompanionItemSetup = true;
			CompanionCollectedBaseline = Companion->GetItemsCollected();
			CompanionUsedBaseline = Companion->GetItemsUsed();
			if (UNightmareStaminaComponent* Stamina = Companion->GetStamina())
			{
				Stamina->ApplyDelta(-120.0f); // ~40% of 200 -> heal condition
			}
			if (UWorld* World = GetWorld())
			{
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (ANightmarePickupActor* Pickup = World->SpawnActor<ANightmarePickupActor>(
						ANightmarePickupActor::StaticClass(),
						Companion->GetActorLocation(), FRotator::ZeroRotator, Params))
				{
					FNightmareItemDef Def;
					Def.ItemId = TEXT("AcceptanceStamina");
					Def.DisplayName = TEXT("Stamina");
					Def.MaxUses = 1;
					Def.EffectType = ENightmareItemEffectType::Stamina;
					Def.InteractMode = ENightmareItemInteractMode::HoldToUse;
					Def.StaminaDeltaOnUse = 60.0f;
					Pickup->SetItemDef(Def);
				}
			}
		}
		if (Companion->GetItemsCollected() > CompanionCollectedBaseline
			&& Companion->GetItemsUsed() > CompanionUsedBaseline)
		{
			Report(true, TEXT("companion collects and uses item"));
			Report(!Companion->GetLastActionLabelText().IsEmpty(),
				TEXT("companion collect/use announced (overhead label)"));
			Advance(EStep::WaitCompanionJump);
		}
		else if (StepTime > 15.0f)
		{
			Report(false, TEXT("companion collects and uses item (timeout)"));
			Advance(EStep::WaitCompanionJump);
		}
		break;
	}

	case EStep::WaitCompanionJump:
	{
		// Deterministic jump check: request a jump once grounded and
		// require airborne upward velocity (the PIE "不會跳" defect).
		ANightmareCompanionActor* Companion = nullptr;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
			{
				Companion = *It;
				break;
			}
		}
		if (!Companion)
		{
			Report(false, TEXT("companion jumps (no companion)"));
			Advance(EStep::DrainToFail1);
			break;
		}
		if (!bCompanionJumpSetup)
		{
			bCompanionJumpSetup = true;
			CompanionJumpBaseline = Companion->GetJumpsPerformed();
		}
		if (Companion->GetJumpsPerformed() == CompanionJumpBaseline)
		{
			Companion->RequestJump(700.0f); // retries until grounded
		}
		if (Companion->GetVelocity().Z > 250.0f)
		{
			Report(true, TEXT("companion jumps (airborne)"));
			Advance(EStep::WaitWeaponRoll);
		}
		else if (StepTime > 10.0f)
		{
			Report(false, TEXT("companion jumps (timeout)"));
			Advance(EStep::WaitWeaponRoll);
		}
		break;
	}

	case EStep::WaitWeaponRoll:
	{
		ANightmareDevCharacter* Pawn = FlowPC ? Cast<ANightmareDevCharacter>(FlowPC->GetPawn()) : nullptr;
		if (!Pawn)
		{
			Report(false, TEXT("weapon held + fire fx + roll (no pawn)"));
			Advance(EStep::DrainToFail1);
			break;
		}
		if (!bWeaponRollSetup)
		{
			bWeaponRollSetup = true;
			UNightmareWeaponComponent* Weapon = Pawn->GetWeapon();
			Report(Weapon && Weapon->IsAttached() && Weapon->GetPartCount() >= 5,
				TEXT("rifle held in hand (parts attached)"));
			// Deterministic Hover-hit check: place a Hover enemy square
			// on the crosshair ray (camera centre) and fire once; its
			// health must drop. This is the 2026-12-22 "centred shots
			// miss Hover enemies" defect (muzzle ray parallel to the
			// offset camera ray). Freeze companions so only the
			// player's shot can damage the target during the window.
			if (UWorld* World = GetWorld())
			{
				for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
				{
					It->SetGameplayFrozen(true);
				}
				if (FlowPC && FlowPC->PlayerCameraManager)
				{
					const FVector CamLoc = FlowPC->PlayerCameraManager->GetCameraLocation();
					const FVector CamDir = FlowPC->PlayerCameraManager->GetCameraRotation().Vector();
					FActorSpawnParameters TargetParams;
					TargetParams.SpawnCollisionHandlingOverride =
						ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (ANightmareEnemyActor* Target = World->SpawnActor<ANightmareEnemyActor>(
							ANightmareEnemyActor::StaticClass(),
							CamLoc + CamDir * 700.0f, FRotator::ZeroRotator, TargetParams))
					{
						Target->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
						// Drift slowly away along the ray so it cannot
						// touch-despawn on the player before the check.
						Target->SetMoveMode(ENightmareEnemyMoveMode::Wander);
						Target->SetWanderDirection(CamDir);
						Target->SetWanderSpeedScale(0.1f);
						Target->SetTimeUntilRetarget(10.0f);
						HoverTarget = Target;
					HoverTargetLocation = Target->GetActorLocation();
						HoverTargetHealthBaseline = Target->GetEnemyHealth()
							? Target->GetEnemyHealth()->GetCurrentHealth() : 0.0f;
					}
				}
			}
			const int32 ProjectilesBefore = CountActorsOfClass(ANightmareProjectileActor::StaticClass());
			Pawn->TryFireProjectile();
			Report(Weapon && Weapon->GetShotsVisualized() >= 1,
				TEXT("fire shows muzzle fx + recoil"));
			Report(CountActorsOfClass(ANightmareProjectileActor::StaticClass()) > ProjectilesBefore,
				TEXT("fire spawns projectile from muzzle"));
			// Magazine module: the shot consumed one round; draining
			// the rest blocks firing until a right-click reload.
			{
				UNightmareAmmoComponent* Ammo = Pawn->GetAmmo();
				Report(Ammo && Ammo->GetAmmoInMagazine() == Ammo->MagazineCapacity - 1,
					TEXT("fire consumes one magazine round"));
				if (Ammo)
				{
					while (Ammo->TryConsumeRound()) {}
					const int32 EmptyProjectiles = CountActorsOfClass(ANightmareProjectileActor::StaticClass());
					Pawn->TryFireProjectile();
					Report(Ammo->IsEmpty()
						&& CountActorsOfClass(ANightmareProjectileActor::StaticClass()) == EmptyProjectiles,
						TEXT("empty magazine cannot fire"));
					Pawn->TryReload();
					Report(Ammo->IsReloading(), TEXT("right-click reload starts"));
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("AMMOCAP capacity=%d reloading=%d"),
						Ammo->MagazineCapacity, Ammo->IsReloading() ? 1 : 0);
				}
			}
			// Roll starts after the hover-hit check below so the roll
			// cannot carry the player into the target first.
		}
		// Wait for the hit (or a generous deadline): a loading stall
		// can jump StepTime past 0.5 before the projectile has flown.
		// Pin the target on the crosshair ray: hover height-snapping
		// and wander drift otherwise move it off the ray between
		// placement and projectile arrival at low frame rates.
		if (ANightmareEnemyActor* PinTarget = HoverTarget.Get())
		{
			PinTarget->SetActorLocation(HoverTargetLocation);
		}
		ANightmareEnemyActor* HoverCheckTarget = HoverTarget.Get();
		const float HoverHealthNow = (HoverCheckTarget && HoverCheckTarget->GetEnemyHealth())
			? HoverCheckTarget->GetEnemyHealth()->GetCurrentHealth() : HoverTargetHealthBaseline;
		if (!bHoverHitChecked && StepTime >= 0.5f
			&& (HoverHealthNow < HoverTargetHealthBaseline || StepTime >= 2.5f))
		{
			bHoverHitChecked = true;
			ANightmareEnemyActor* Target = HoverCheckTarget;
			const float HealthNow = HoverHealthNow;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("HOVERHIT baseline=%.0f now=%.0f target=%d"),
				HoverTargetHealthBaseline, HealthNow, Target ? 1 : 0);
			Report(Target && HealthNow < HoverTargetHealthBaseline,
				TEXT("crosshair shot hits hover enemy"));
			if (UWorld* World = GetWorld())
			{
				for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
				{
					It->SetGameplayFrozen(false);
				}
			}
			RollStartLocation = Pawn->GetActorLocation();
			RollStartStepTime = StepTime;
			Report(Pawn->TryStartRoll(FVector(1, 0, 0)) && Pawn->IsRolling(),
				TEXT("roll starts (input state)"));
		}
		// Relative to roll start, not step start: a loading stall can
		// jump StepTime past both thresholds in one tick, checking the
		// clip before the character tick has switched animation.
		if (!bRollTuckChecked && RollStartStepTime >= 0.0f
			&& StepTime >= RollStartStepTime + 0.25f && Pawn->IsRolling())
		{
			bRollTuckChecked = true;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("ROLLANIM anim=%s"), *Pawn->GetCurrentAnimName());
			Report(Pawn->GetCurrentAnimName().Contains(TEXT("RollTuck")),
				TEXT("roll plays tucked-ball clip"));
		}
		else if (RollStartStepTime >= 0.0f
			&& StepTime >= RollStartStepTime + 0.9f && !Pawn->IsRolling())
		{
			const float Rolled = FVector::Dist2D(Pawn->GetActorLocation(), RollStartLocation);
			UE_LOG(LogNightmareAcceptance, Display, TEXT("ROLLCAP rolled=%.0fcm rolls=%d cooldown=%.2f"),
				Rolled, Pawn->GetRollsPerformed(), Pawn->GetRollCooldownRemaining());
			Report(Rolled > 250.0f, TEXT("roll displaces player"));
			Report(!Pawn->TryStartRoll(FVector(1, 0, 0)), TEXT("roll cooldown blocks immediate re-roll"));
			Advance(EStep::WaitPlayerJump);
		}
		break;
	}

	case EStep::WaitPlayerJump:
	{
		// Deterministic player-jump check: airborne must play the
		// procedural Jump clip scrubbed by vertical velocity (the PIE
		// stiff/T-pose defect), then the landing-absorption tail.
		ANightmareDevCharacter* Pawn = FlowPC ? Cast<ANightmareDevCharacter>(FlowPC->GetPawn()) : nullptr;
		if (!Pawn)
		{
			Report(false, TEXT("airborne plays jump clip (no pawn)"));
			Advance(EStep::DrainToFail1);
			break;
		}
		const bool bAirborne = Pawn->GetCharacterMovement()
			&& Pawn->GetCharacterMovement()->IsFalling();
		if (!bPlayerJumpWasAirborne)
		{
			Pawn->Jump(); // retries until grounded takeoff
		}
		if (bAirborne)
		{
			bPlayerJumpWasAirborne = true;
			// Check once past the extension phase so the scrubbed
			// position must have advanced off the crouch-push key.
			// Subsystem tick can precede the character anim tick on
			// the first airborne frame; keep sampling until the clip
			// switches or the fall is well advanced.
			if (!bJumpAirborneChecked && Pawn->GetVelocity().Z < 250.0f
				&& (Pawn->GetCurrentAnimName().Contains(TEXT("Jump"))
					|| Pawn->GetVelocity().Z < -200.0f))
			{
				bJumpAirborneChecked = true;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("JUMPCAP anim=%s pos=%.2f vz=%.0f"),
					*Pawn->GetCurrentAnimName(), Pawn->GetJumpClipPosition(),
					Pawn->GetVelocity().Z);
				Report(Pawn->GetCurrentAnimName().Contains(TEXT("Jump")),
					TEXT("airborne plays jump clip (not idle/T)"));
				Report(Pawn->GetJumpClipPosition() > 0.03f
					&& Pawn->GetJumpClipPosition() <= ANightmareDevCharacter::JumpClipTouchdownTime,
					TEXT("jump clip phase follows vertical velocity"));
				TakeShot(TEXT("acceptance_02b_player_jump"));
			}
		}
		else if (bPlayerJumpWasAirborne && !bJumpLandingChecked && Pawn->IsLanding())
		{
			bJumpLandingChecked = true;
			Report(Pawn->GetCurrentAnimName().Contains(TEXT("Jump")),
				TEXT("landing plays absorption tail"));
		}
		if (bJumpAirborneChecked && bJumpLandingChecked && !Pawn->IsLanding())
		{
			Advance(EStep::KillPlayerSpectator);
		}
		else if (StepTime > 8.0f)
		{
			if (!bJumpAirborneChecked)
			{
				Report(false, TEXT("airborne plays jump clip (timeout)"));
			}
			if (!bJumpLandingChecked)
			{
				Report(false, TEXT("landing plays absorption tail (timeout)"));
			}
			Advance(EStep::KillPlayerSpectator);
		}
		break;
	}

	case EStep::KillPlayerSpectator:
		// Path 1: player dies, companion lives -> spectator, no settle.
		SetCompanionDrain(0.0f);
		TopUpCompanions();
		SetPawnDrain(FastDrainPerSecond);
		Advance(EStep::WaitSpectator);
		break;

	case EStep::WaitSpectator:
		TopUpCompanions();
		if (FlowGM && FlowPC && FlowPC->IsSpectating()
			&& FlowGM->GetFlowPhase() == ENightmareFlowPhase::Playing
			&& Cast<ANightmareSpectatorPawn>(FlowPC->GetPawn())
			&& FlowGM->GetAliveCompanionCount() >= 1)
		{
			Report(true, TEXT("player death spectates while companion alive (no settlement)"));
			Report(FlowPC->IsSpectatorHudVisible(),
				TEXT("spectator HUD banner visible"));
			Report(FlowPC->IsSpectatorStatusHudVisible(),
				TEXT("spectator status HUD visible (teammate bars/clock/toast)"));
			TakeShot(TEXT("acceptance_02c_spectator"));
			Advance(EStep::SpectatorTurnMove);
		}
		else if (StepTime > 15.0f)
		{
			Report(false, TEXT("player death spectates while companion alive (timeout)"));
			Advance(EStep::KillCompanionWipe);
		}
		break;

	case EStep::SpectatorTurnMove:
	{
		// CS-style spectator flight (user PIE 2026-12-27): drive the
		// real Look handler ~90 degrees yaw + look up, then hold W
		// through the real Move handler; displacement must follow the
		// NEW view direction including climbing in Z, not stay locked
		// at death height/facing.
		TopUpCompanions();
		ANightmareSpectatorPawn* Spectator = FlowPC
			? Cast<ANightmareSpectatorPawn>(FlowPC->GetPawn()) : nullptr;
		if (!Spectator)
		{
			Report(false, TEXT("spectator turn+W follows new facing (no pawn)"));
			Advance(EStep::KillCompanionWipe);
			break;
		}
		if (!bSpectatorTurnSetup)
		{
			// AddControllerYawInput accumulates and applies on the
			// controller tick, so look once (36 * InputYawScale 2.5 = 90)
			// and measure on a later frame; looping here would spin.
			bSpectatorTurnSetup = true;
			SpectatorTurnStartLocation = Spectator->GetActorLocation();
			SpectatorDeathYaw = FlowPC->GetControlRotation().Yaw;
			SpectatorOldForward = FRotator(0.0f, SpectatorDeathYaw, 0.0f).Vector();
			Spectator->Look(FInputActionValue(FVector2D(36.0f, 18.0f))); // yaw 90 + look up
			break;
		}
		if (!bSpectatorTurnMeasured)
		{
			if (StepTime < 0.3f) { break; }
			bSpectatorTurnMeasured = true;
			SpectatorTurnedYaw = FlowPC->GetControlRotation().Yaw;
			SpectatorNewForward = FlowPC->GetControlRotation().Vector();
			SpectatorTurnStartLocation = Spectator->GetActorLocation();
			SpectatorMoveStartStepTime = StepTime;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("SPECTATOR_TURN deathYaw=%.1f turnedYaw=%.1f pitch=%.1f start=(%.0f,%.0f,%.0f)"),
				SpectatorDeathYaw, SpectatorTurnedYaw, FlowPC->GetControlRotation().Pitch,
				SpectatorTurnStartLocation.X, SpectatorTurnStartLocation.Y,
				SpectatorTurnStartLocation.Z);
			break;
		}
		Spectator->Move(FInputActionValue(FVector2D(0.0f, 1.0f))); // W
		if (StepTime - SpectatorMoveStartStepTime >= 1.5f)
		{
			const FVector End = Spectator->GetActorLocation();
			const FVector Disp = End - SpectatorTurnStartLocation;
			const float Dist = Disp.Size();
			const FVector Dir = Dist > 1.0f ? Disp / Dist : FVector::ZeroVector;
			const float DotNew = FVector::DotProduct(Dir, SpectatorNewForward);
			const float DotOld = FVector::DotProduct(Dir, SpectatorOldForward);
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("SPECTATOR_TURN end=(%.0f,%.0f,%.0f) dist=%.0f dz=%.0f dotNew=%.2f dotOld=%.2f"),
				End.X, End.Y, End.Z, Dist, Disp.Z, DotNew, DotOld);
			Report(Dist > 150.0f && Disp.Z > 100.0f && DotNew > 0.85f
				&& FMath::Abs(DotOld) < 0.45f,
				TEXT("spectator turn+look up then W flies view direction (climbs)"));
			TakeShot(TEXT("acceptance_02d_spectator_turn"));
			Advance(EStep::SpectatorBounds);
		}
		else if (StepTime > 8.0f)
		{
			Report(false, TEXT("spectator turn+W follows new facing (timeout)"));
			Advance(EStep::KillCompanionWipe);
		}
		break;
	}

	case EStep::SpectatorBounds:
	{
		// Spectator volume (user 2026-12-27): drive the real Move
		// handler out of bounds, into the ceiling and under the
		// floor; the pawn tick must clamp every axis.
		TopUpCompanions();
		ANightmareSpectatorPawn* Spectator = FlowPC
			? Cast<ANightmareSpectatorPawn>(FlowPC->GetPawn()) : nullptr;
		if (!Spectator)
		{
			Report(false, TEXT("spectator bounds clamp (no pawn)"));
			Advance(EStep::KillCompanionWipe);
			break;
		}
		if (SpectatorBoundsPhase == 0)
		{
			// Near NE corner + high, look up-east: W pushes X/Y/Z out.
			Spectator->SetActorLocation(FVector(2550.0f, 2350.0f, 1950.0f));
			FlowPC->SetControlRotation(FRotator(55.0f, 45.0f, 0.0f));
			SpectatorBoundsPhase = 1;
			SpectatorBoundsPhaseTime = StepTime;
			break;
		}
		if (SpectatorBoundsPhase == 1)
		{
			Spectator->Move(FInputActionValue(FVector2D(0.0f, 1.0f)));
			if (StepTime - SpectatorBoundsPhaseTime >= 1.5f)
			{
				const FVector End = Spectator->GetActorLocation();
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("SPECTATOR_BOUNDS out/ceiling end=(%.0f,%.0f,%.0f)"), End.X, End.Y, End.Z);
				Report(End.X <= 2700.0f && End.Y <= 2500.0f && End.Z <= 2100.0f
					&& End.X > 2600.0f && End.Z > 2000.0f,
					TEXT("spectator clamped inside bounds and under ceiling"));
				// High overview shot before descending.
				Spectator->SetActorLocation(FVector(0.0f, -1500.0f, 2050.0f));
				FlowPC->SetControlRotation(FRotator(-38.0f, 90.0f, 0.0f));
				TakeShot(TEXT("acceptance_02e_spectator_high"));
				SpectatorBoundsPhase = 2;
				SpectatorBoundsPhaseTime = StepTime;
			}
			break;
		}
		if (SpectatorBoundsPhase == 2)
		{
			if (StepTime - SpectatorBoundsPhaseTime < 0.4f) { break; }
			// Low near south fence, look down-south: W dives under floor/out.
			Spectator->SetActorLocation(FVector(0.0f, -1750.0f, 320.0f));
			FlowPC->SetControlRotation(FRotator(-75.0f, -90.0f, 0.0f));
			SpectatorBoundsPhase = 3;
			SpectatorBoundsPhaseTime = StepTime;
			break;
		}
		Spectator->Move(FInputActionValue(FVector2D(0.0f, 1.0f)));
		if (StepTime - SpectatorBoundsPhaseTime >= 1.5f || StepTime > 10.0f)
		{
			const FVector End = Spectator->GetActorLocation();
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("SPECTATOR_BOUNDS floor end=(%.0f,%.0f,%.0f)"), End.X, End.Y, End.Z);
			Report(End.Z >= 150.0f && End.Z < 200.0f && End.Y >= -1900.0f,
				TEXT("spectator clamped above floor and inside south bound"));
			Advance(EStep::KillCompanionWipe);
		}
		break;
	}

	case EStep::KillCompanionWipe:
		// Path 2: last teammate dies -> failed settlement. Brief hold
		// first so the spectator screenshot renders before the popup.
		TopUpCompanions();
		if (StepTime >= 1.5f)
		{
			KillAllCompanions();
			Advance(EStep::WaitPopup1);
		}
		break;

	case EStep::DrainToFail1:
	case EStep::DrainToFail2:
	case EStep::DrainToFail3:
		SetPawnDrain(FastDrainPerSecond);
		SetCompanionDrain(FastDrainPerSecond);
		Advance(Step == EStep::DrainToFail1 ? EStep::WaitPopup1
			: Step == EStep::DrainToFail2 ? EStep::WaitPopup2
			: EStep::WaitPopup3);
		break;

	case EStep::WaitPopup1:
	case EStep::WaitPopup2:
	case EStep::WaitPopup3:
		if (FlowGM && FlowPC && FlowGM->GetFlowPhase() == ENightmareFlowPhase::FailedPopup && FlowPC->IsFailPopupVisible())
		{
			Report(true, TEXT("U5 fail popup shows on stamina zero"));
			if (Step == EStep::WaitPopup1)
			{
				Report(true, TEXT("all teammates dead settles failed (spectator wipe)"));
			}
			if (ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(FlowPC->GetPawn()))
			{
				UNightmareStaminaComponent* Stamina = DevChar->GetNightmareStamina();
				Report(Stamina && Stamina->IsDepleted() && Stamina->GetCurrentStamina() <= 0.0f
					&& Stamina->ApplyDelta(500.0f) <= 0.0f,
					TEXT("stamina zero latches (heal cannot revive after death)"));
			}
			TakeShot(TEXT("acceptance_03_fail_popup"));
			if (Step == EStep::WaitPopup1)
			{
				// Record an enemy location to verify the modal freeze.
				bHasFrozenEnemy = false;
				if (UWorld* World = GetWorld())
				{
					for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
					{
						FrozenEnemyLocation = It->GetActorLocation();
						bHasFrozenEnemy = true;
						break;
					}
				}
				Advance(EStep::CheckFrozen);
			}
			else if (Step == EStep::WaitPopup2)
			{
				Advance(EStep::ReturnToMenu);
			}
			else
			{
				Advance(EStep::WaitCountdownExpiry);
			}
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("U5 fail popup shows on stamina zero (timeout)"));
			Finish();
		}
		break;

	case EStep::CheckFrozen:
		if (StepTime >= 1.0f)
		{
			bool bFrozen = true;
			if (bHasFrozenEnemy)
			{
				if (UWorld* World = GetWorld())
				{
					for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
					{
						bFrozen = FVector::Dist(It->GetActorLocation(), FrozenEnemyLocation) < 1.0f;
						break;
					}
				}
			}
			Report(bFrozen, TEXT("fail popup freezes world actors"));
			Advance(EStep::ContinueRound);
		}
		break;

	case EStep::ContinueRound:
		FlowGM->RestartRound(FlowPC);
		Advance(EStep::WaitPlaying2);
		break;

	case EStep::WaitPlaying2:
		if (FlowGM && FlowGM->GetFlowPhase() == ENightmareFlowPhase::Playing)
		{
			Report(true, TEXT("U6 continue restarts round"));
			Report(CountActorsOfClass(ANightmareEnemyActor::StaticClass()) >= 1, TEXT("restart opening enemies spawned"));
			Advance(EStep::DrainToFail2);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("U6 continue restarts round (timeout)"));
			Finish();
		}
		break;

	case EStep::ReturnToMenu:
		FlowGM->ReturnToMainMenu(FlowPC);
		Advance(EStep::WaitMainMenu2);
		break;

	case EStep::WaitMainMenu2:
		if (FlowGM && FlowGM->GetFlowPhase() == ENightmareFlowPhase::MainMenu)
		{
			Report(true, TEXT("U7 return to main menu"));
			Advance(EStep::StartGame2);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("U7 return to main menu (timeout)"));
			Finish();
		}
		break;

	case EStep::StartGame2:
		FlowGM->StartGameplay(FlowPC);
		Advance(EStep::WaitPlaying3);
		break;

	case EStep::WaitPlaying3:
		if (FlowGM && FlowGM->GetFlowPhase() == ENightmareFlowPhase::Playing)
		{
			Advance(EStep::DrainToFail3);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("restart from menu enters Playing (timeout)"));
			Finish();
		}
		break;

	case EStep::WaitCountdownExpiry:
		if (FlowGM && FlowGM->GetFlowPhase() == ENightmareFlowPhase::MainMenu)
		{
			Report(true, TEXT("U8 countdown expiry returns to menu"));
			TakeShot(TEXT("acceptance_04_back_to_menu"));
			Advance(EStep::StartGame3);
		}
		else if (StepTime > 20.0f)
		{
			Report(false, TEXT("U8 countdown expiry returns to menu (timeout)"));
			Finish();
		}
		break;

	case EStep::StartGame3:
		FlowGM->StartGameplay(FlowPC);
		Advance(EStep::WaitPlaying4);
		break;

	case EStep::WaitPlaying4:
		if (FlowGM && FlowPC && FlowGM->GetFlowPhase() == ENightmareFlowPhase::Playing)
		{
			// Win is settled by the authoritative round clock reaching
			// 300s, not the per-pawn match clock: jump to 298.5s and
			// let the normal tick cross the line (~1.5s).
			FlowGM->DebugSetRoundElapsedSeconds(298.5f);
			if (ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(FlowPC->GetPawn()))
			{
				const FNightmareHudSnapshot Snap =
					UNightmareHudLayout::BuildSnapshot(DevChar->BuildHudInput());
				Report(Snap.CountdownText == TEXT("0:02") && Snap.PhaseText == TEXT("最後防線"),
					TEXT("HUD countdown 0:02 in last-stand phase before time-up win"));
			}
			// Path 3: kill the player first; the companion alone must
			// carry the round to the 300s win while we spectate.
			SetCompanionDrain(0.0f);
			TopUpCompanions();
			FlowGM->DebugSetRoundElapsedSeconds(292.0f);
			SetPawnDrain(FastDrainPerSecond);
			Advance(EStep::WaitSpectatorWin);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("win round enters Playing (timeout)"));
			Finish();
		}
		break;

	case EStep::WaitSpectatorWin:
		TopUpCompanions();
		if (FlowGM && FlowPC && FlowPC->IsSpectating()
			&& FlowGM->GetFlowPhase() == ENightmareFlowPhase::Playing)
		{
			Report(true, TEXT("spectating before time-up with companion alive"));
			FlowGM->DebugSetRoundElapsedSeconds(298.5f);
			TakeShot(TEXT("acceptance_04b_spectator_timeup"));
			Advance(EStep::WaitWonPopup);
		}
		else if (StepTime > 15.0f)
		{
			Report(false, TEXT("spectating before time-up (timeout)"));
			Advance(EStep::WaitWonPopup);
		}
		break;

	case EStep::WaitWonPopup:
		TopUpCompanions();
		if (FlowGM && FlowPC && FlowGM->GetFlowPhase() == ENightmareFlowPhase::WonPopup && FlowPC->IsFailPopupVisible())
		{
			Report(true, TEXT("won popup at 300s while spectating, companion alive"));
			if (const ANightmareGameState* GS = GetWorld()->GetGameState<ANightmareGameState>())
			{
				Report(GS->bSettlementFinal && GS->ElapsedSeconds >= 300.0f - 0.01f,
					TEXT("settlement final with replicated clock frozen at 300s"));
			}
			TakeShot(TEXT("acceptance_05_won_popup"));
			Advance(EStep::Done);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("won popup at 300s while spectating (timeout)"));
			Finish();
		}
		break;

	case EStep::Done:
		Finish();
		break;
	}
}
