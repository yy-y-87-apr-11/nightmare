// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareAcceptanceSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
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
#include "NightmareDestructibleCrate.h"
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
#include "GameFramework/SpringArmComponent.h"
#include "NightmareInventoryComponent.h"
#include "NightmareWeaponComponent.h"
#include "NightmareProjectileActor.h"
#include "NightmareGrenadeActor.h"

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
		// Possessed companion bodies are living teammates too:
		// draining one returns its observer and lets the wipe settle.
		for (TActorIterator<ANightmareDevCharacter> It(World); It; ++It)
		{
			if (It->IsPossessedBody() && It->GetNightmareStamina())
			{
				It->GetNightmareStamina()->ApplyDelta(-10000.0f);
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
			Advance(EStep::GrenadeBlast);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("U2 start game enters Playing (timeout)"));
			Finish();
		}
		break;


	case EStep::GrenadeBlast:
	{
		// Per-player stock + timed fuse + friendly fire: throw one
		// (stock 2 -> 1), then a grenade detonates over an enemy and
		// the companion; both must take blast damage.
		ANightmareDevCharacter* DevChar = FlowPC
			? Cast<ANightmareDevCharacter>(FlowPC->GetPawn()) : nullptr;
		UWorld* World = GetWorld();
		if (!DevChar || !World)
		{
			Report(false, TEXT("grenade blast (no player/world)"));
			Advance(EStep::EnemyDebuff);
			break;
		}
		GrenadePhaseTime += DeltaTime;
		if (GrenadePhase == 0)
		{
			DevChar->SetActorLocation(FVector(-2400.0f, 2200.0f, 220.0f));
			if (FlowPC) { FlowPC->SetControlRotation(FRotator(-35.0f, 0.0f, 0.0f)); }
			const int32 Before = DevChar->GetAmmo()
				? DevChar->GetAmmo()->GetGrenadesRemaining() : -1;
			DevChar->TryThrowGrenade();
			const int32 After = DevChar->GetAmmo()
				? DevChar->GetAmmo()->GetGrenadesRemaining() : -1;
			Report(Before == 2 && After == 1,
				TEXT("grenade stock per player 2 -> 1 on G throw"));
			const FVector Base(600.0f, -1200.0f, 190.0f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmareEnemyActor* Enemy = World->SpawnActor<ANightmareEnemyActor>(
				ANightmareEnemyActor::StaticClass(), Base, FRotator::ZeroRotator, Params);
			if (Enemy)
			{
				FNightmareEnemyStats Stats;
				Stats.MoveSpeed = 0.0f;
				Enemy->ApplyStats(Stats);
				// Not frozen: frozen enemies reject projectile hits.
				GrenadeEnemy = Enemy;
				GrenadeEnemyHealthBaseline = Enemy->GetEnemyHealth()
					? Enemy->GetEnemyHealth()->GetCurrentHealth() : 0.0f;
			}
			for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
			{
				It->SetActorLocation(Base + FVector(150.0f, 0.0f, 0.0f));
				It->SetGameplayFrozen(true);
				if (UNightmareStaminaComponent* Stamina = It->GetStamina())
				{
					Stamina->SetStaminaDrainPerSecond(0.0f);
					Stamina->ResetStamina();
					GrenadeCompanionStaminaBaseline = Stamina->GetCurrentStamina();
				}
			}
			if (ANightmareGrenadeActor* Grenade = World->SpawnActor<ANightmareGrenadeActor>(
					ANightmareGrenadeActor::StaticClass(),
					Base + FVector(0.0f, 0.0f, 120.0f), FRotator::ZeroRotator, Params))
			{
				Grenade->LaunchWithVelocity(FVector(0.0f, 0.0f, 60.0f));
			}
			GrenadePhase = 1;
			GrenadePhaseTime = 0.0f;
		}
		else if (GrenadePhaseTime >= ANightmareGrenadeActor::FuseSeconds + 0.8f)
		{
			const bool bEnemyHurt = !GrenadeEnemy.IsValid()
				|| GrenadeEnemy->IsDespawned()
				|| (GrenadeEnemy->GetEnemyHealth()
					&& GrenadeEnemy->GetEnemyHealth()->GetCurrentHealth()
						< GrenadeEnemyHealthBaseline - 50.0f);
			Report(bEnemyHurt, TEXT("grenade blast damages enemy hard"));
			float CompanionNow = GrenadeCompanionStaminaBaseline;
			for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
			{
				if (UNightmareStaminaComponent* Stamina = It->GetStamina())
				{
					CompanionNow = Stamina->GetCurrentStamina();
				}
				It->SetGameplayFrozen(false);
			}
			Report(CompanionNow < GrenadeCompanionStaminaBaseline - 5.0f,
				TEXT("grenade blast friendly fire hurts companion"));
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("GRENADECAP enemy_baseline=%.0f companion %.0f -> %.0f"),
				GrenadeEnemyHealthBaseline, GrenadeCompanionStaminaBaseline, CompanionNow);
			// Special infected: grab/drag, struggle escape, shot interrupt, leap decision.
			{
				FActorSpawnParameters SParams;
				SParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				ANightmareDevCharacter* Victim = FlowPC ? Cast<ANightmareDevCharacter>(FlowPC->GetPawn()) : nullptr;
				ANightmareEnemyActor* Special = World->SpawnActor<ANightmareEnemyActor>(
					ANightmareEnemyActor::StaticClass(),
					Victim ? Victim->GetActorLocation() + FVector(400,0,0) : FVector::ZeroVector,
					FRotator::ZeroRotator, SParams);
				bool bGrab=false,bStruggle=false,bInterrupt=false;
				if (Special && Victim)
				{
					Special->SetArchetype(ENightmareEnemyArchetype::Special);
					Special->ForceSpecialGrabForTest(Victim);
					bGrab = Special->IsSpecialDragging();
					for (int32 I=0;I<12;++I) { Special->RegisterStruggle(Victim); }
					Special->Tick(0.1f);
					bStruggle = !Special->IsSpecialDragging();
					Special->ForceSpecialGrabForTest(Victim);
					Special->TryTakeProjectileHit(10.0f);
					bInterrupt = !Special->IsSpecialDragging();
					// Possessed special: charge 0.6s (half) release
					// launches ~1050cm; full 1.2s auto-launches;
					// LMB-path grab drags.
					Special->SetPossessedDrive(true);
					for (int32 I=0;I<10;++I) { Special->Tick(0.1f); } // stagger clears
					const FVector ChargeStart = Special->GetActorLocation();
					bool bCharge = Special->BeginPossessedLeapCharge(0.0f);
					Special->Tick(0.6f);
					bCharge = bCharge && Special->GetPossessedLeapCharge01() > 0.4f
						&& Special->ReleasePossessedLeapCharge(0.0f)
						&& Special->IsSpecialLeaping();
					for (int32 I=0;I<20;++I) { Special->Tick(0.1f); }
					const float LeapDist = FVector::Dist2D(ChargeStart, Special->GetActorLocation());
					bCharge = bCharge && LeapDist > 800.0f && LeapDist < 1300.0f;
					// Move back near victim, grab via possessed path.
					Special->SetActorLocation(Victim->GetActorLocation() + FVector(400,0,0));
					for (int32 I=0;I<60;++I) { Special->Tick(0.1f); } // cooldowns
					const bool bPossessedGrab = Special->TryPossessedSpecialGrab()
						&& Special->IsSpecialDragging();
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("SPECIAL_POSSESSED charge=%d leapDist=%.0f grab=%d"),
						bCharge?1:0, LeapDist, bPossessedGrab?1:0);
					Report(bCharge && bPossessedGrab,
						TEXT("possessed special charge leap + tentacle grab"));
					// Drag separation (2027-01-01 anchored-collision
					// rework): tentacle correction is swept movement
					// only, never a teleport refresh -- closing to
					// 60cm is pushed back toward the 320cm tentacle
					// length but a prop/fence may stop it short, and
					// that is fine (enemy retreat opens the gap).
					// Mutual movement-ignore while dragging keeps
					// either body from stepping onto the other's
					// head; ignore is undone on release. The old
					// teleport-overhead staging is gone: with Pawn
					// blocking, that position is unreachable by
					// movement, only by jumping on top like a prop.
					const FVector VictimHome = Victim->GetActorLocation();
					Victim->SetActorLocation(Special->GetActorLocation() + FVector(-60,0,0),
						false, nullptr, ETeleportType::TeleportPhysics);
					Special->Tick(0.1f);
					const float NearDist = FVector::Dist2D(
						Special->GetActorLocation(), Victim->GetActorLocation());
					const bool bIgnoreWhileDragging = Victim->GetCapsuleComponent()
						&& Victim->GetCapsuleComponent()->MoveIgnoreActors.Contains(Special);
					Victim->SetActorLocation(VictimHome,
						false, nullptr, ETeleportType::TeleportPhysics);
					for (int32 I=0;I<12;++I) { Special->RegisterStruggle(Victim); }
					Special->Tick(0.1f);
					const bool bIgnoreUndone = !Special->IsSpecialDragging()
						&& Victim->GetCapsuleComponent()
						&& !Victim->GetCapsuleComponent()->MoveIgnoreActors.Contains(Special);
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("SPECIAL_DRAGSEP near=%.0f ignore=%d undone=%d"),
						NearDist, bIgnoreWhileDragging?1:0, bIgnoreUndone?1:0);
					Report(NearDist >= 200.0f
						&& bIgnoreWhileDragging && bIgnoreUndone,
						TEXT("special drag swept separation toward 320, no teleport refresh"));
					// Anchored contact (PIE 2027-01-01: the old 320cm
					// min-distance refresh pushed the special out
					// through the fence when walked at; user: treat
					// it like the anchored outhouse, collision only).
					// After a drag release the special chases back and
					// must stop at capsule contact (~74cm, not 320),
					// never stack on the head, not be pushed when the
					// victim walks into it, and re-grab from contact
					// once the cooldown expires.
					Special->SetPossessedDrive(false);
					Special->SetActorLocation(Victim->GetActorLocation() + FVector(300,0,0),
						false, nullptr, ETeleportType::TeleportPhysics);
					for (int32 I=0;I<30;++I) { Special->Tick(0.1f); }
					const float ContactDist = FVector::Dist2D(
						Special->GetActorLocation(), Victim->GetActorLocation());
					const float ContactDz = FMath::Abs(
						Special->GetActorLocation().Z - Victim->GetActorLocation().Z);
					const FVector SpecialHome = Special->GetActorLocation();
					// Victim walks straight into the special: swept
					// capsule movement must block, enemy must not move.
					FVector ToSpecial = SpecialHome - Victim->GetActorLocation();
					ToSpecial.Z = 0.0f; ToSpecial = ToSpecial.GetSafeNormal();
					Victim->AddActorWorldOffset(ToSpecial * 300.0f, true);
					const float PushDist = FVector::Dist2D(
						SpecialHome, Special->GetActorLocation());
					const float AfterPushDist = FVector::Dist2D(
						Special->GetActorLocation(), Victim->GetActorLocation());
					float RegrabDist = -1.0f;
					for (int32 I=0;I<80 && !Special->IsSpecialDragging();++I)
					{
						Special->Tick(0.1f);
					}
					if (Special->IsSpecialDragging())
					{
						RegrabDist = FVector::Dist2D(
							Special->GetActorLocation(), Victim->GetActorLocation());
						for (int32 I=0;I<12;++I) { Special->RegisterStruggle(Victim); }
						Special->Tick(0.1f);
					}
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("SPECIAL_CONTACT contact=%.0f dz=%.0f pushed=%.0f afterPush=%.0f regrab=%.0f leapDmgMult=%.1f"),
						ContactDist, ContactDz, PushDist, AfterPushDist, RegrabDist,
						ANightmareEnemyActor::SpecialLeapDamageMultiplier);
					Report(ContactDist >= 60.0f && ContactDist <= 140.0f
						&& ContactDz <= 40.0f
						&& PushDist <= 1.0f && AfterPushDist >= 60.0f
						&& RegrabDist >= 60.0f && RegrabDist <= 200.0f
						&& ANightmareEnemyActor::ComputeSpecialLeapDamage(20.0f) == 30.0f,
						TEXT("special anchored contact, no 320 refresh, regrab from contact, leap 1.5x"));
					// Tanky/fast + landing sanitize + stuck recovery.
					const bool bTanky = Special->GetEnemyHealth()
						&& Special->GetEnemyHealth()->GetMaxHealth() >= 350.0f
						&& Special->GetStats().MoveSpeed >= 480.0f;
					const FVector Preview = Special->GetLeapLandingPreview(0.0f);
					const bool bLandingInside = Preview.X <= 2380.0f
						&& Preview.Y <= 2180.0f && Preview.Y >= -1580.0f;
					Special->SetActorLocation(FVector(2900.0f, 2900.0f, 220.0f));
					Special->SetPossessedDrive(false);
					Special->TickMovement(0.1f);
					const FVector After = Special->GetActorLocation();
					const bool bRecovered = After.X <= 2700.0f && After.Y <= 2500.0f
						&& Special->GetStuckRecoveries() >= 1;
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("SPECIAL_FIX tanky=%d hp=%.0f speed=%.0f landing=(%.0f,%.0f) recovered=%d to=(%.0f,%.0f)"),
						bTanky?1:0,
						Special->GetEnemyHealth() ? Special->GetEnemyHealth()->GetMaxHealth() : 0.0f,
						Special->GetStats().MoveSpeed,
						Preview.X, Preview.Y, bRecovered?1:0, After.X, After.Y);
					Report(bTanky && bLandingInside && bRecovered,
						TEXT("special tanky/fast, landing inside, stuck recovery"));
					Special->Destroy();
				}
				using SA = ANightmareEnemyActor::ESpecialAction;
				const bool bLeap = ANightmareEnemyActor::ChooseSpecialAction(1200.f,true,true)==SA::Leap;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("SPECIAL_ACCEPT grab=%d struggle=%d interrupt=%d leap=%d"),
					bGrab?1:0,bStruggle?1:0,bInterrupt?1:0,bLeap?1:0);
				Report(bGrab && bStruggle && bInterrupt && bLeap,
					TEXT("special infected grab/struggle/interrupt/leap"));
			}
			Advance(EStep::EnemyDebuff);
		}
		break;
	}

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
					const FVector RayPoint = CamLoc + CamDir * 700.0f;
					if (ANightmareEnemyActor* Target = World->SpawnActor<ANightmareEnemyActor>(
							ANightmareEnemyActor::StaticClass(),
							RayPoint, FRotator::ZeroRotator, TargetParams))
					{
						// Pin the hover altitude to the ray: without
						// this, SetLocomotionType -> ApplyLocomotionHeight
						// snaps Z to ground+160, moving the target off
						// the crosshair ray before the shot -- the
						// intermittent hover-hit flake (depends on
						// camera pitch/height that run).
						Target->SetInjectedGroundZ(
							static_cast<float>(RayPoint.Z) - Target->GetHoverHeight());
						Target->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
						Target->SetActorLocation(RayPoint);
						Report(Target->IsHoverHitCapsuleEnabled(),
							TEXT("hover prone-body hit capsule enabled"));
						Report(!ANightmareEnemyActor::IsPickupEatHeightCompatible(
								static_cast<float>(RayPoint.Z) + 600.0f,
								static_cast<float>(RayPoint.Z))
							&& ANightmareEnemyActor::IsPickupEatHeightCompatible(
								210.0f, 190.0f),
							TEXT("pickup eat height gate rejects high altitude"));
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
				// Weapon modes: shotgun 1 round -> 8 pellets mag 4,
				// burst mag 24, auto mag 16, swap drops old weapon.
				{
					Pawn->SetWeaponModeForTest(ENightmareWeaponMode::Shotgun);
					const int32 PelletsBefore = CountActorsOfClass(
						ANightmareProjectileActor::StaticClass());
					Pawn->TryFireProjectile();
					Pawn->StopFireProjectile();
					const int32 Pellets = CountActorsOfClass(
						ANightmareProjectileActor::StaticClass()) - PelletsBefore;
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("WEAPON_ACCEPT shotgun pellets=%d ammo=%d/%d"),
						Pellets, Ammo ? Ammo->GetAmmoInMagazine() : -1,
						Ammo ? Ammo->MagazineCapacity : -1);
					Report(Pellets == 8 && Ammo
						&& Ammo->MagazineCapacity == 4
						&& Ammo->GetAmmoInMagazine() == 3,
						TEXT("shotgun: 1 round, 8 pellets, magazine 4"));
					Pawn->SetWeaponModeForTest(ENightmareWeaponMode::Burst);
					Report(Ammo && Ammo->MagazineCapacity == 24
						&& Ammo->GetAmmoInMagazine() == 24,
						TEXT("burst magazine 24 (most)"));
					Pawn->SetWeaponModeForTest(ENightmareWeaponMode::Auto);
					Report(Ammo && Ammo->MagazineCapacity == 16
						&& Ammo->GetAmmoInMagazine() == 16,
						TEXT("auto magazine 16 (middle)"));
					// Swap via pickup: old auto drops, single equipped.
					FActorSpawnParameters WParams;
					WParams.SpawnCollisionHandlingOverride =
						ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (ANightmarePickupActor* WP = GetWorld()->SpawnActor<ANightmarePickupActor>(
						ANightmarePickupActor::StaticClass(),
						Pawn->GetActorLocation(), FRotator::ZeroRotator, WParams))
					{
						WP->SetWeaponMode(ENightmareWeaponMode::Single);
					}
					Pawn->TryCollectNearbyPickups();
					bool bOldDropped = false;
					for (TActorIterator<ANightmarePickupActor> It(GetWorld()); It; ++It)
					{
						if (It->IsWeaponPickup() && !It->IsCollected()
							&& It->GetWeaponMode() == ENightmareWeaponMode::Auto)
						{
							bOldDropped = true;
						}
					}
					Report(Pawn->GetWeaponMode() == ENightmareWeaponMode::Single
						&& bOldDropped,
						TEXT("weapon pickup swap drops old weapon"));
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
		// Death fall precedes the observer swap: record the
		// dying body + locked pull-back camera while it plays.
		if (FlowPC)
		{
			if (ANightmareDevCharacter* Dying =
				Cast<ANightmareDevCharacter>(FlowPC->GetPawn()))
			{
				if (Dying->IsDying())
				{
					if (!bDeathFallSeen)
					{
						bDeathFallSeen = true;
						DeathFallClipName = Dying->GetDeathClipName();
						if (Dying->GetCameraBoom())
						{
							DeathFallArmStart = Dying->GetCameraBoom()->TargetArmLength;
						}
					}
					if (Dying->GetCameraBoom())
					{
						DeathFallArmMax = FMath::Max(DeathFallArmMax,
							Dying->GetCameraBoom()->TargetArmLength);
					}
				}
			}
		}
		if (FlowGM && FlowPC && FlowPC->IsSpectating()
			&& FlowGM->GetFlowPhase() == ENightmareFlowPhase::Playing
			&& Cast<ANightmareSpectatorPawn>(FlowPC->GetPawn())
			&& FlowGM->GetAliveCompanionCount() >= 1)
		{
			Report(true, TEXT("player death spectates while companion alive (no settlement)"));
			Report(bDeathFallSeen, TEXT("death fall played before observer swap"));
			Report(DeathFallArmMax > DeathFallArmStart + 100.0f,
				TEXT("death camera locked and pulled back"));
			{
				bool bCorpseLeft = false;
				if (GetWorld())
				{
					for (TActorIterator<ANightmareDevCharacter> It(GetWorld()); It; ++It)
					{
						if (It->IsDeathCorpse()) { bCorpseLeft = true; }
					}
				}
				Report(bCorpseLeft, TEXT("fallen body remains as corpse"));
			}
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("DEATHFALL_ACCEPT seen=%d clip=%s arm %.0f->%.0f"),
				bDeathFallSeen ? 1 : 0, *DeathFallClipName,
				DeathFallArmStart, DeathFallArmMax);
			Report(FlowPC->IsSpectatorHudVisible(),
				TEXT("spectator HUD banner visible"));
			Report(FlowPC->IsSpectatorStatusHudVisible(),
				TEXT("spectator status HUD visible (teammate bars/clock/toast)"));
			Report(FlowPC->TestObserverSignStates(),
				TEXT("observer three signs dim/lit/active (GRAB/POSSESS/BREAK)"));
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("HUD_STATE death_to_observer title=%s status=%s signs=%d possession=%d"),
				*FlowPC->GetSpectatorTitleForHud(), *FlowPC->GetSpectatorStatusForHud(),
				FlowPC->AreObserverSignsVisible() ? 1 : 0,
				FlowPC->IsPossessionHudShown() ? 1 : 0);
			Report(FlowPC->AreObserverSignsVisible()
				&& FlowPC->GetSpectatorTitleForHud() == TEXT("觀察者模式")
				&& !FlowPC->IsPossessionHudShown(),
				TEXT("death -> observer signs + title (no stale possession)"));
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
			Report(FlowPC->GetSpectatorMarkerCount() > 0,
				TEXT("spectator ally markers visible (through-wall + distance)"));
			// Dead players keep no marker (PIE 2026-12-31): the
			// local player just died, so every marker must belong
			// to a living companion and nothing else.
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("ALLY_MARKER_COUNT markers=%d alive_companions=%d"),
				FlowPC->GetSpectatorMarkerCount(),
				FlowGM ? FlowGM->GetAliveCompanionCount() : -1);
			Report(FlowGM
				&& FlowPC->GetSpectatorMarkerCount()
					== FlowGM->GetAliveCompanionCount(),
				TEXT("dead player has no ally marker (living only)"));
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
			Advance(EStep::SpectatorPauseMenu);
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
			Advance(EStep::SpectatorPauseMenu);
		}
		break;
	}

	case EStep::SpectatorPauseMenu:
	{
		// ESC menu while spectating (2026-12-28): dead players can
		// open continue/leave/quit. Open+close in one tick because
		// standalone pause would freeze this harness; the visual is
		// verified by the pause-menu capture instead.
		TopUpCompanions();
		if (FlowPC)
		{
			FlowPC->OpenPauseMenu();
			Report(FlowPC->IsPauseMenuVisible(),
				TEXT("ESC pause menu opens while spectating"));
			FlowPC->ClosePauseMenu();
			Report(!FlowPC->IsPauseMenuVisible(),
				TEXT("ESC pause menu closes (continue)"));
		}
		else
		{
			Report(false, TEXT("ESC pause menu opens while spectating (no PC)"));
		}
		Advance(EStep::SpectatorObserver);
		break;
	}

	case EStep::SpectatorObserver:
	{
		// Observer intervention (PIE 2026-12-29 fixes): possess an
		// enemy and ram an NPC companion (damage + enemy despawns +
		// back to observer), then possess the NPC companion itself
		// (struggle no longer breaks the 3s channel). Deterministic:
		// bystanders frozen/teleported away, targets pinned.
		ANightmareSpectatorPawn* Spectator = FlowPC
			? Cast<ANightmareSpectatorPawn>(FlowPC->GetPawn()) : nullptr;
		// Phase 3+: NPC possession swapped the pawn to a full player
		// body; the spectator pawn is parked, not possessed.
		const bool bInPossessedBody = FlowPC
			&& Cast<ANightmareDevCharacter>(FlowPC->GetPawn())
			&& Cast<ANightmareDevCharacter>(FlowPC->GetPawn())->IsPossessedBody();
		if ((!Spectator && !bInPossessedBody) || !GetWorld())
		{
			Report(false, TEXT("observer possession (no spectator pawn)"));
			Advance(EStep::KillCompanionWipe);
			break;
		}
		if (ObserverPhase == 0)
		{
			TopUpCompanions();
			for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
			{
				if (!ObserverCompanion.IsValid()) { ObserverCompanion = *It; }
				else
				{
					It->SetGameplayFrozen(true);
					FVector L = It->GetActorLocation();
					It->SetActorLocation(FVector(2500.0f, -1700.0f, L.Z));
				}
			}
			for (TActorIterator<ANightmareEnemyActor> It(GetWorld()); It; ++It)
			{
				if (It->IsDespawned()) { continue; }
				if (!ObserverEnemy.IsValid()) { ObserverEnemy = *It; }
				else
				{
					It->SetGameplayFrozen(true);
					FVector L = It->GetActorLocation();
					It->SetActorLocation(FVector(-2500.0f, -1700.0f, L.Z));
				}
			}
			if (!ObserverCompanion.IsValid() || !ObserverEnemy.IsValid())
			{
				Report(false, TEXT("observer possession (missing companion/enemy)"));
				Advance(EStep::KillCompanionWipe);
				break;
			}
			// Pin companion beside the enemy; freeze it so it cannot
			// shoot the possessed body or wander off mid-channel.
			ANightmareCompanionActor* Companion = ObserverCompanion.Get();
			ANightmareEnemyActor* Enemy = ObserverEnemy.Get();
			Companion->SetGameplayFrozen(true);
			FVector CL = Companion->GetActorLocation();
			Companion->SetActorLocation(FVector(-480.0f, -1000.0f, CL.Z));
			// Hover body so vertical drive is exercised (PIE
			// 2026-12-30: flying enemy could not change height).
			Enemy->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
			FVector EL = Enemy->GetActorLocation();
			Enemy->SetActorLocation(FVector(120.0f, -1000.0f, EL.Z + 250.0f));
			EL = Enemy->GetActorLocation();
			// Coffin impulse (UE warning 2026-12-29): static-until-
			// shove prop must enable Simulate Physics before
			// AddImpulse, no warning, velocity actually changes.
			for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("CoffinProp"))) { continue; }
				ObserverCoffin = *It;
				ObserverCoffinStartLoc = It->GetActorLocation();
				It->SetStartStaticUntilShove();
				It->ApplyCrateDamage(1.0f, FVector(120.0f, 0.0f, 30.0f));
				UStaticMeshComponent* CM = It->GetMeshComponent();
				const float Vel = CM ? CM->GetPhysicsLinearVelocity().Size() : 0.0f;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("CRATE_ACCEPT coffin simulating=%d vel=%.1f"),
					(CM && CM->IsSimulatingPhysics()) ? 1 : 0, Vel);
				// Velocity reads 0 same-tick (impulse integrates
				// next physics step); displacement checked later.
				Report(CM && CM->IsSimulatingPhysics(),
					TEXT("static coffin enables physics on impulse (no AddImpulse warning)"));
				break;
			}
			// Debris impulse: break a pilot crate, debris planks
			// simulate + toss (CRATEDEBRIS log velocities).
			for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("PilotCrate"))) { continue; }
				const bool bBroke = It->ApplyCrateDamage(999.0f, FVector(420.0f, 0.0f, 80.0f));
				Report(bBroke, TEXT("pilot crate breaks into debris"));
				break;
			}
			// Coffin destructible (2026-12-30 sleep batch): a
			// second, untouched coffin is 100hp/80kg, breaks on
			// the second default projectile hit (50dmg), spawns
			// ~7 debris planks and does not respawn (count
			// re-checked in ObserverPhase 2, >6.5s later).
			{
				auto CountTagged = [this](const FName& Tag) {
					int32 N = 0;
					for (TActorIterator<AActor> It(GetWorld()); It; ++It)
					{
						if (It->ActorHasTag(Tag)) { ++N; }
					}
					return N;
				};
				CoffinCountBeforeBreak = CountTagged(TEXT("CoffinProp"));
				const int32 DebrisBefore = CountTagged(TEXT("CrateDebris"));
				ANightmareDestructibleCrate* Coffin = nullptr;
				for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
				{
					if (!It->ActorHasTag(TEXT("CoffinProp"))) { continue; }
					if (ObserverCoffin.IsValid() && *It == ObserverCoffin.Get()) { continue; }
					Coffin = *It;
					break;
				}
				if (!Coffin)
				{
					Report(false, TEXT("coffin destructible (no second coffin found)"));
				}
				else
				{
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("COFFIN_ACCEPT before count=%d hp=%.0f/%.0f mass=%.0f at %s"),
						CoffinCountBeforeBreak, Coffin->GetHealth(),
						Coffin->GetMaxHealth(), Coffin->GetMassKg(),
						*Coffin->GetActorLocation().ToCompactString());
					Report(FMath::IsNearlyEqual(Coffin->GetMaxHealth(), 100.0f)
						&& FMath::IsNearlyEqual(Coffin->GetMassKg(), 80.0f),
						TEXT("coffin is 100hp / 80kg medium prop"));
					const bool bFirstBroke = Coffin->ApplyCrateDamage(
						50.0f, FVector(420.0f, 0.0f, 60.0f));
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("COFFIN_ACCEPT hit1 broke=%d hp=%.0f"),
						bFirstBroke ? 1 : 0, Coffin->GetHealth());
					Report(!bFirstBroke
						&& FMath::IsNearlyEqual(Coffin->GetHealth(), 50.0f),
						TEXT("coffin survives first projectile hit at 50hp"));
					const bool bSecondBroke = Coffin->ApplyCrateDamage(
						50.0f, FVector(420.0f, 0.0f, 60.0f));
					const int32 DebrisAfter = CountTagged(TEXT("CrateDebris"));
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("COFFIN_ACCEPT hit2 broke=%d debris %d->%d coffins %d->%d"),
						bSecondBroke ? 1 : 0, DebrisBefore, DebrisAfter,
						CoffinCountBeforeBreak, CountTagged(TEXT("CoffinProp")));
					Report(bSecondBroke,
						TEXT("coffin breaks on second projectile hit"));
					Report(DebrisAfter - DebrisBefore >= 5
						&& DebrisAfter - DebrisBefore <= 9,
						TEXT("coffin spawns about 7 debris planks"));
				}
			}
			// Destructible furniture (2026-12-30 branch):
			// chest 150hp breaks on 3rd hit and drops loot,
			// chair 50hp breaks on 1st, tiers for the rest.
			{
				auto FindTagged = [this](const FName& Tag) -> ANightmareDestructibleCrate* {
					for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
					{
						if (It->ActorHasTag(Tag)) { return *It; }
					}
					return nullptr;
				};
				auto CountPickups = [this]() {
					int32 N = 0;
					for (TActorIterator<ANightmarePickupActor> It(GetWorld()); It; ++It) { ++N; }
					return N;
				};
				struct FTier { const TCHAR* Tag; float Hp; float Mass; };
				for (const FTier& T : { FTier{TEXT("ChestProp"),150.f,30.f},
					FTier{TEXT("ChairProp"),50.f,12.f}, FTier{TEXT("ArmchairProp"),100.f,35.f},
					FTier{TEXT("PokerTableProp"),150.f,60.f}, FTier{TEXT("TableProp"),100.f,40.f},
					FTier{TEXT("BenchProp"),100.f,25.f},
					FTier{TEXT("OuthouseProp"),600.f,1200.f} })
				{
					ANightmareDestructibleCrate* Prop = FindTagged(FName(T.Tag));
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("FURNITURE_ACCEPT %s found=%d hp=%.0f mass=%.0f at %s"), T.Tag,
						Prop?1:0, Prop?Prop->GetMaxHealth():0.f, Prop?Prop->GetMassKg():0.f,
						Prop?*Prop->GetActorLocation().ToCompactString():TEXT("-"));
					Report(Prop && FMath::IsNearlyEqual(Prop->GetMaxHealth(), T.Hp)
						&& FMath::IsNearlyEqual(Prop->GetMassKg(), T.Mass),
						*FString::Printf(TEXT("destructible tier %s"), T.Tag));
				}
				{
					// Weapon chests: Hotel 2F / stable / water tower.
					const FVector Spots[] = { FVector(-1100.f,1100.f,620.f),
						FVector(1900.f,2280.f,100.f), FVector(-2150.f,1900.f,100.f) };
					int32 Found = 0;
					for (const FVector& S : Spots)
					{
						for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
						{
							if (It->ActorHasTag(TEXT("ChestProp"))
								&& FVector::Dist2D(It->GetActorLocation(), S) < 250.f) { ++Found; break; }
						}
					}
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("WEAPONCHEST_ACCEPT found=%d/3"), Found);
					Report(Found == 3, TEXT("weapon chests hotel2f stable tower"));
				}
				if (ANightmareDestructibleCrate* Chest = FindTagged(TEXT("ChestProp")))
				{
					const int32 PickupsBefore = CountPickups();
					const bool b1 = Chest->ApplyCrateDamage(50.f, FVector(300.f,0.f,60.f));
					const bool b2 = Chest->ApplyCrateDamage(50.f, FVector(300.f,0.f,60.f));
					const bool b3 = Chest->ApplyCrateDamage(50.f, FVector(300.f,0.f,60.f));
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("FURNITURE_ACCEPT chest broke %d/%d/%d pickups %d->%d"),
						b1?1:0,b2?1:0,b3?1:0,PickupsBefore,CountPickups());
					Report(!b1 && !b2 && b3, TEXT("chest breaks on third hit"));
					Report(CountPickups() == PickupsBefore + 1, TEXT("chest drops one loot pickup"));
				}
				if (ANightmareDestructibleCrate* Chair = FindTagged(TEXT("ChairProp")))
				{
					Report(Chair->ApplyCrateDamage(50.f, FVector(300.f,0.f,60.f)),
						TEXT("chair breaks on first hit"));
				}
				if (ANightmareDestructibleCrate* Outhouse = FindTagged(TEXT("OuthouseProp")))
				{
					// Anchored sturdy (2026-12-31): shove does
					// nothing, position holds through 11 rifle
					// hits, breaks on the 12th (600hp / 50dmg).
					const FVector Before = Outhouse->GetActorLocation();
					const float ShoveV = Outhouse->ApplyPlayerShove(FVector(1.f,0.f,0.f));
					bool bEarlyBreak = false;
					for (int32 I = 0; I < 11; ++I)
					{
						bEarlyBreak |= Outhouse->ApplyCrateDamage(50.f, FVector(420.f,0.f,60.f));
					}
					const FVector After11 = Outhouse->GetActorLocation();
					const bool b12 = Outhouse->ApplyCrateDamage(50.f, FVector(420.f,0.f,60.f));
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("OUTHOUSE_ACCEPT anchored=%d shoveV=%.0f earlyBreak=%d break12=%d moved=%.1f debris=%d"),
						Outhouse->IsAnchored()?1:0, ShoveV, bEarlyBreak?1:0, b12?1:0,
						FVector::Dist(Before, After11), Outhouse->GetLastDebrisCount());
					Report(Outhouse->IsAnchored() && ShoveV == 0.0f
						&& FVector::Dist(Before, After11) < 1.0f,
						TEXT("outhouse anchored: cannot be pushed or shot loose"));
					Report(!bEarlyBreak && b12,
						TEXT("outhouse breaks on twelfth rifle hit (600hp)"));
				}
			}
			ObserverCompanionStaminaBaseline = Companion->GetStamina()
				? Companion->GetStamina()->GetCurrentStamina() : 0.0f;
			// Grab from 450cm out: beyond the old 300cm range.
			Spectator->SetActorLocation(FVector(570.0f, -1000.0f, EL.Z + 200.0f));
			FlowPC->SetControlRotation(FRotator(0.0f, 180.0f, 0.0f));
			Spectator->ServerSetGrabHeld(true);
			Spectator->ServerSetPossessHeld(true);
			ObserverPhase = 1;
			ObserverPhaseTime = StepTime;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("OBSERVER_ACCEPT grab enemy from 450cm, companion stamina=%.1f"),
				ObserverCompanionStaminaBaseline);
			break;
		}
		if (ObserverPhase == 1)
		{
			// No-input drift (PIE 2026-12-29): possessed body must
			// not advance on its own. Record at possession start,
			// wait 1.2s with zero move axis, then bring companion
			// into contact range for the ram check below.
			if (Spectator->IsPossessing() && ObserverEnemy.IsValid())
			{
				if (!bObserverDriftRecorded)
				{
					bObserverDriftRecorded = true;
					ObserverPossessedStartLoc = ObserverEnemy->GetActorLocation();
					ObserverPhaseTime = StepTime;
					// Possessed pickup + HUD + anim-drive proof
					// (PIE 2026-12-29): red item 150cm from the
					// possessed enemy must be eaten by touch.
					FActorSpawnParameters Params;
					Params.SpawnCollisionHandlingOverride =
						ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					FVector PL = ObserverEnemy->GetActorLocation();
					if (ANightmarePickupActor* Pickup = GetWorld()->SpawnActor<ANightmarePickupActor>(
						ANightmarePickupActor::StaticClass(),
						FVector(PL.X + 150.0f, PL.Y, PL.Z), FRotator::ZeroRotator, Params))
					{
						FNightmareItemDef Def;
						Def.ItemId = TEXT("AcceptancePossessDebuff");
						Def.DisplayName = TEXT("Debuff");
						Def.MaxUses = 1;
						Def.EffectType = ENightmareItemEffectType::Stamina;
						Def.InteractMode = ENightmareItemInteractMode::HoldToUse;
						Def.StaminaDeltaOnUse = -20.0f;
						Pickup->SetItemDef(Def);
					}
				}
				else if (StepTime - ObserverPhaseTime < 1.2f)
				{
					// HUD refresh runs on the PC tick; checking on the
					// possession-start frame races it (possess_hud=0
					// false fail 2026-12-29). Check after 0.5s.
					if (!bObserverHudReported
						&& StepTime - ObserverPhaseTime >= 0.5f)
					{
						bObserverHudReported = true;
						UE_LOG(LogNightmareAcceptance, Display,
							TEXT("OBSERVER_ACCEPT possess_hud=%d anim_drive=%d"),
							(FlowPC && FlowPC->IsPossessionHudShown()) ? 1 : 0,
							ObserverEnemy->IsPossessedDrive() ? 1 : 0);
						Report(FlowPC && FlowPC->IsPossessionHudShown(),
							TEXT("possession HUD replaces observer HUD"));
						UE_LOG(LogNightmareAcceptance, Display,
							TEXT("HUD_STATE possess_enemy title=%s status=%s signs=%d markers=%d"),
							FlowPC ? *FlowPC->GetSpectatorTitleForHud() : TEXT("-"),
							FlowPC ? *FlowPC->GetSpectatorStatusForHud() : TEXT("-"),
							(FlowPC && FlowPC->AreObserverSignsVisible()) ? 1 : 0,
							FlowPC ? FlowPC->GetSpectatorMarkerCount() : 0);
						Report(FlowPC && FlowPC->GetSpectatorMarkerCount() > 0,
							TEXT("possessed enemy shows survivor markers (find the players)"));
						Report(FlowPC && FlowPC->GetSpectatorTitleForHud() == TEXT("控制中")
							&& FlowPC->GetSpectatorStatusForHud().Contains(TEXT("敵人"))
							&& !FlowPC->GetSpectatorStatusForHud().Contains(TEXT("WASD"))
							&& !FlowPC->GetSpectatorStatusForHud().Contains(TEXT("觸碰物品"))
							&& !FlowPC->AreObserverSignsVisible(),
							TEXT("possess enemy: title/detail shown, signs hidden"));
						TakeShot(TEXT("acceptance_02f_possess_enemy"));
						UE_LOG(LogNightmareAcceptance, Display,
							TEXT("OBSERVER_ACCEPT possessed_enemy_veins=%d"),
							(FlowPC && FlowPC->IsPossessionVeinsVisible()) ? 1 : 0);
						Report(FlowPC && FlowPC->IsPossessionVeinsVisible(),
							TEXT("possessed enemy shows blood veins"));
						// Mouse-direction flight: look straight up
						// + W must climb (pitch in the drive), with
						// ~zero horizontal drift.
						if (FlowPC) { FlowPC->SetControlRotation(FRotator(90.0f, 180.0f, 0.0f)); }
						Spectator->ServerSetMoveAxis(FVector2D(0.0f, 1.0f));
						bObserverFlightStarted = true;
						Report(ObserverEnemy->IsPossessedDrive(),
							TEXT("possessed enemy animation drive on (AI frozen)"));
						// NPC must attack possessed enemy: no invincibility.
						if (ObserverCompanion.IsValid())
						{
							ANightmareEnemyActor* Target = ObserverCompanion->FindNearestEnemy(3000.0f);
							const int32 ShotsBefore = ObserverCompanion->GetShotsFired();
							if (Target == ObserverEnemy.Get()) { ObserverCompanion->TryShootAt(Target); }
							UE_LOG(LogNightmareAcceptance, Display,
								TEXT("OBSERVER_ACCEPT npc_vs_possessed targetIsPossessed=%d shots %d->%d"),
								(Target == ObserverEnemy.Get()) ? 1 : 0, ShotsBefore, ObserverCompanion->GetShotsFired());
							Report(Target == ObserverEnemy.Get() && ObserverCompanion->GetShotsFired() > ShotsBefore,
								TEXT("NPC companion targets and fires at possessed enemy"));
						}
					}
					break;
				}
				else if (ObserverCompanion.IsValid()
					&& FVector::Dist(ObserverCompanion->GetActorLocation(),
						ObserverEnemy->GetActorLocation()) > 250.0f)
				{
					const float Drift = FVector::Dist2D(
						ObserverEnemy->GetActorLocation(), ObserverPossessedStartLoc);
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("OBSERVER_ACCEPT possessed_enemy_no_input_drift=%.1fcm"), Drift);
					Report(Drift < 5.0f,
						TEXT("possessed enemy does not move without input"));
					const float Rise = ObserverEnemy->GetActorLocation().Z
						- ObserverPossessedStartLoc.Z;
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("OBSERVER_ACCEPT possessed_hover_rise=%.1fcm flight=%d"),
						Rise, bObserverFlightStarted ? 1 : 0);
					Report(bObserverFlightStarted && Rise > 50.0f,
						TEXT("possessed hover enemy climbs toward mouse (pitch+W)"));
					Spectator->ServerSetMoveAxis(FVector2D::ZeroVector);
					if (FlowPC) { FlowPC->SetControlRotation(FRotator(0.0f, 180.0f, 0.0f)); }
					ObserverEnemy->SetActorLocation(ObserverPossessedStartLoc);
					UE_LOG(LogNightmareAcceptance, Display,
						TEXT("OBSERVER_ACCEPT possessed_eat_stacks=%d"),
						ObserverEnemy->GetDebuffStacks());
					Report(ObserverEnemy->GetDebuffStacks() >= 1,
						TEXT("possessed enemy eats red pickup by touch"));
					if (ObserverCoffin.IsValid())
					{
						const float CoffinMoved = FVector::Dist(
							ObserverCoffin->GetActorLocation(), ObserverCoffinStartLoc);
						UE_LOG(LogNightmareAcceptance, Display,
							TEXT("CRATE_ACCEPT coffin moved=%.1fcm after impulse"), CoffinMoved);
						Report(CoffinMoved > 5.0f,
							TEXT("coffin impulse actually moves the prop"));
					}
					// Same height as the Hover body so contact range
					// (200cm 3D) can actually land the ram.
					ObserverCompanion->SetActorLocation(FVector(0.0f, -1000.0f,
						ObserverEnemy->GetActorLocation().Z));
					ObserverPhaseTime = StepTime;
				}
			}
			// Possession begins after the 3s channel; contact with the
			// pinned companion (120cm) must then damage her, despawn
			// the enemy and return the player to observer.
			ANightmareCompanionActor* Companion = ObserverCompanion.Get();
			ANightmareEnemyActor* Enemy = ObserverEnemy.Get();
			const float StaminaNow = (Companion && Companion->GetStamina())
				? Companion->GetStamina()->GetCurrentStamina() : -1.0f;
			// Despawn() destroys the actor, so a dead weak pointer is
			// itself the despawn evidence (with the stamina drop).
			const bool bDone = (!Enemy || Enemy->IsDespawned())
				&& !Spectator->IsPossessing()
				&& StaminaNow >= 0.0f
				&& StaminaNow < ObserverCompanionStaminaBaseline - 1.0f;
			if (bDone || StepTime - ObserverPhaseTime > 10.0f)
			{
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("OBSERVER_ACCEPT contact stamina %.1f->%.1f enemyDespawned=%d possessing=%d"),
					ObserverCompanionStaminaBaseline, StaminaNow,
					(!Enemy || Enemy->IsDespawned()) ? 1 : 0,
					Spectator->IsPossessing() ? 1 : 0);
				Report(bDone,
					TEXT("possessed enemy contact damages companion, despawns, back to observer"));
				Spectator->ServerSetGrabHeld(false);
				Spectator->ServerSetPossessHeld(false);
				ObserverPhase = 2;
				ObserverPhaseTime = StepTime;
			}
			break;
		}
		if (ObserverPhase == 2)
		{
			if (!bObserverHudRestoreReported)
			{
				bObserverHudRestoreReported = true;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("OBSERVER_ACCEPT hud_restored spectator=%d possession=%d veins=%d"),
					(FlowPC && FlowPC->IsSpectatorHudVisible()) ? 1 : 0,
					(FlowPC && FlowPC->IsPossessionHudShown()) ? 1 : 0,
					(FlowPC && FlowPC->IsPossessionVeinsVisible()) ? 1 : 0);
				Report(FlowPC && FlowPC->IsSpectatorHudVisible()
					&& !FlowPC->IsPossessionHudShown()
					&& !FlowPC->IsPossessionVeinsVisible(),
					TEXT("observer HUD restored after enemy possession"));
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("HUD_STATE enemy_death_to_observer title=%s status=%s signs=%d"),
					FlowPC ? *FlowPC->GetSpectatorTitleForHud() : TEXT("-"),
					FlowPC ? *FlowPC->GetSpectatorStatusForHud() : TEXT("-"),
					(FlowPC && FlowPC->AreObserverSignsVisible()) ? 1 : 0);
				Report(FlowPC && FlowPC->AreObserverSignsVisible()
					&& FlowPC->GetSpectatorTitleForHud() == TEXT("觀察者模式")
					&& !FlowPC->GetSpectatorStatusForHud().Contains(TEXT("敵人")),
					TEXT("enemy possession death -> signs + title restored"));
				TakeShot(TEXT("acceptance_02g_observer_after_enemy"));
			}
			// Enemy-grab cooldown is 6s; wait it out topped up, then
			// grab the NPC companion from 450cm and channel possess.
			TopUpCompanions();
			if (StepTime - ObserverPhaseTime < 6.5f) { break; }
			if (!bCoffinNoRespawnChecked && CoffinCountBeforeBreak >= 0)
			{
				bCoffinNoRespawnChecked = true;
				int32 CoffinsNow = 0;
				for (TActorIterator<AActor> It(GetWorld()); It; ++It)
				{
					if (It->ActorHasTag(TEXT("CoffinProp"))) { ++CoffinsNow; }
				}
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("COFFIN_ACCEPT no-respawn coffins %d->%d after >6.5s"),
					CoffinCountBeforeBreak, CoffinsNow);
				Report(CoffinsNow == CoffinCountBeforeBreak - 1,
					TEXT("broken coffin does not respawn"));
			}
			// Possessed enemy shot dead by someone else (PIE
			// 2026-12-30): Despawn() destroys the actor, the weak
			// target goes invalid and possession must still end --
			// title/detail cleared, three signs back. The ram path
			// above masked this by ending possession explicitly.
			// Park the companion far away so the grab finds the
			// enemy, not her.
			if (ANightmareCompanionActor* Companion = ObserverCompanion.Get())
			{
				Companion->SetGameplayFrozen(true);
				FVector CL = Companion->GetActorLocation();
				Companion->SetActorLocation(FVector(2500.0f, -1700.0f, CL.Z));
			}
			ObserverKillEnemy.Reset();
			for (TActorIterator<ANightmareEnemyActor> It(GetWorld()); It; ++It)
			{
				if (It->IsDespawned()) { continue; }
				ObserverKillEnemy = *It;
				break;
			}
			if (!ObserverKillEnemy.IsValid())
			{
				Report(false, TEXT("possessed enemy shot dead (no second enemy)"));
				Advance(EStep::KillCompanionWipe);
				break;
			}
			ANightmareEnemyActor* KillEnemy = ObserverKillEnemy.Get();
			KillEnemy->SetGameplayFrozen(true);
			KillEnemy->SetDebuffStacks(2); // stale x2 must clear too
			FVector KL = KillEnemy->GetActorLocation();
			KillEnemy->SetActorLocation(FVector(120.0f, -1000.0f, KL.Z));
			KL = KillEnemy->GetActorLocation();
			Spectator->SetActorLocation(FVector(570.0f, -1000.0f, KL.Z + 200.0f));
			FlowPC->SetControlRotation(FRotator(0.0f, 180.0f, 0.0f));
			Spectator->ServerSetGrabHeld(true);
			Spectator->ServerSetPossessHeld(true);
			bObserverKillShot = false;
			ObserverPhase = 21;
			ObserverPhaseTime = StepTime;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("OBSERVER_ACCEPT grab second enemy to shoot while possessed"));
			break;
		}
		if (ObserverPhase == 21)
		{
			if (!bObserverKillShot && Spectator->IsPossessing()
				&& ObserverKillEnemy.IsValid()
				&& Spectator->GetPossessedStacksForHud() == 2
				&& Spectator->GetPossessedHealthForHud() > 0.0f)
			{
				bObserverKillShot = true;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("HUD_STATE kill_path_before title=%s status=%s stacks=%d health=%.0f"),
					FlowPC ? *FlowPC->GetSpectatorTitleForHud() : TEXT("-"),
					FlowPC ? *FlowPC->GetSpectatorStatusForHud() : TEXT("-"),
					Spectator->GetPossessedStacksForHud(),
					Spectator->GetPossessedHealthForHud());
				// External kill: same TryTakeProjectileHit a
				// teammate's bullet lands. Despawn destroys it.
				ObserverKillEnemy->TryTakeProjectileHit(99999.0f);
				Spectator->ServerSetGrabHeld(false);
				Spectator->ServerSetPossessHeld(false);
				ObserverPhase = 22;
				ObserverPhaseTime = StepTime;
			}
			else if (StepTime - ObserverPhaseTime > 12.0f)
			{
				Report(false, TEXT("possessed enemy shot dead (possession never began)"));
				Advance(EStep::KillCompanionWipe);
			}
			break;
		}
		if (ObserverPhase == 22)
		{
			TopUpCompanions();
			if (StepTime - ObserverPhaseTime < 0.5f) { break; }
			if (!bObserverKillShot) { break; }
			bObserverKillShot = false;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("HUD_STATE enemy_shot_dead title=%s status=%s signs=%d possessing=%d health=%.0f/%.0f stacks=%d veins=%d"),
				FlowPC ? *FlowPC->GetSpectatorTitleForHud() : TEXT("-"),
				FlowPC ? *FlowPC->GetSpectatorStatusForHud() : TEXT("-"),
				(FlowPC && FlowPC->AreObserverSignsVisible()) ? 1 : 0,
				Spectator->IsPossessing() ? 1 : 0,
				Spectator->GetPossessedHealthForHud(),
				Spectator->GetPossessedMaxHealthForHud(),
				Spectator->GetPossessedStacksForHud(),
				(FlowPC && FlowPC->IsPossessionVeinsVisible()) ? 1 : 0);
			Report(!Spectator->IsPossessing()
				&& Spectator->GetPossessedHealthForHud() == 0.0f
				&& Spectator->GetPossessedMaxHealthForHud() == 0.0f
				&& Spectator->GetPossessedStacksForHud() == 0,
				TEXT("possessed enemy shot dead: possession + health/stacks cleared"));
			Report(FlowPC && FlowPC->AreObserverSignsVisible()
				&& FlowPC->GetSpectatorTitleForHud() == TEXT("觀察者模式")
				&& !FlowPC->GetSpectatorStatusForHud().Contains(TEXT("敵人"))
				&& !FlowPC->IsPossessionHudShown()
				&& !FlowPC->IsPossessionVeinsVisible(),
				TEXT("possessed enemy shot dead: signs + title restored, detail cleared"));
			TakeShot(TEXT("acceptance_02h_observer_after_enemy_shot"));
			ObserverPhase = 23;
			ObserverPhaseTime = StepTime;
			break;
		}
		if (ObserverPhase == 23)
		{
			// Enemy-grab cooldown again, then the NPC companion.
			TopUpCompanions();
			if (StepTime - ObserverPhaseTime < 6.5f) { break; }
			ANightmareCompanionActor* Companion = ObserverCompanion.Get();
			if (!Companion)
			{
				Report(false, TEXT("observer possesses NPC companion (companion gone)"));
				Advance(EStep::KillCompanionWipe);
				break;
			}
			Companion->SetGameplayFrozen(true);
			FVector CL = Companion->GetActorLocation();
			Companion->SetActorLocation(FVector(0.0f, -1000.0f, CL.Z));
			Spectator->SetActorLocation(FVector(450.0f, -1000.0f, CL.Z + 200.0f));
			FlowPC->SetControlRotation(FRotator(0.0f, 180.0f, 0.0f));
			Spectator->ServerSetGrabHeld(true);
			Spectator->ServerSetPossessHeld(true);
			ObserverPhase = 3;
			ObserverPhaseTime = StepTime;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("OBSERVER_ACCEPT grab NPC companion from 450cm"));
			break;
		}
		// Phase 3: NPC possession swaps in a full player body
		// (user 2026-12-29): complete HUD, jump, collect -- stamina
		// inherited from the NPC, red veins on the HUD.
		if (ObserverPhase == 3)
		{
			ANightmareDevCharacter* Body = FlowPC
				? Cast<ANightmareDevCharacter>(FlowPC->GetPawn()) : nullptr;
			if (Body && Body->IsPossessedBody())
			{
				ObserverPhase = 4;
				ObserverPhaseTime = StepTime;
				ObserverPossessedStartLoc = Body->GetActorLocation();
				ObserverCompanionCollectedBaseline = Body->GetInventory()
					? Body->GetInventory()->CountOccupied() : 0;
				const float BodyStamina = Body->GetNightmareStamina()
					? Body->GetNightmareStamina()->GetCurrentStamina() : -1.0f;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("OBSERVER_ACCEPT possess_body stamina=%.1f items=%d"),
					BodyStamina, ObserverCompanionCollectedBaseline);
				Report(BodyStamina > 0.0f && BodyStamina <= 200.0f,
					TEXT("possessed NPC body inherits NPC stamina (not reset)"));
				// Inherited inventory may be full (3/3): free a slot
				// so collect proof is not blocked by capacity.
				if (Body->GetInventory() && Body->GetInventory()->CountOccupied() >= 3)
				{
					Body->GetInventory()->ClearSlot(0);
					ObserverCompanionCollectedBaseline = Body->GetInventory()->CountOccupied();
				}
				// Beneficial item at the body's feet: full-player
				// collect path must pick it up.
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride =
					ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (ANightmarePickupActor* Pickup = GetWorld()->SpawnActor<ANightmarePickupActor>(
					ANightmarePickupActor::StaticClass(),
					Body->GetActorLocation(), FRotator::ZeroRotator, Params))
				{
					FNightmareItemDef Def;
					Def.ItemId = TEXT("AcceptancePossessStamina");
					Def.DisplayName = TEXT("Stamina");
					Def.MaxUses = 1;
					Def.EffectType = ENightmareItemEffectType::Stamina;
					Def.InteractMode = ENightmareItemInteractMode::HoldToUse;
					Def.StaminaDeltaOnUse = 60.0f;
					Pickup->SetItemDef(Def);
				}
				Body->TryCollectNearbyPickups();
				Body->Jump();
				// Input regression (PIE 2026-12-29): spectator
				// priority-1 mapping context survived possession
				// and ate WASD/mouse/LMB/RMB. Body context must
				// be active, spectator context gone, and the
				// real Move/Fire handlers must work.
				const bool bBodyMapping = Body->IsInputMappingActive();
				const bool bSpectatorMapping = Spectator
					&& Spectator->IsInputMappingActive(FlowPC);
				const int32 AmmoBefore = Body->GetAmmo()
					? Body->GetAmmo()->GetAmmoInMagazine() : -1;
				Body->Move(FInputActionValue(FVector2D(0.0f, 1.0f)));
				Body->Look(FInputActionValue(FVector2D(5.0f, 0.0f)));
				Body->TryFireProjectile();
				const int32 AmmoAfter = Body->GetAmmo()
					? Body->GetAmmo()->GetAmmoInMagazine() : -1;
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("OBSERVER_ACCEPT possess_body_input bodyMapping=%d spectatorMapping=%d ammo %d->%d"),
					bBodyMapping ? 1 : 0, bSpectatorMapping ? 1 : 0,
					AmmoBefore, AmmoAfter);
				Report(bBodyMapping && !bSpectatorMapping,
					TEXT("possessed body input mapping active, spectator mapping removed"));
				Report(AmmoBefore > 0 && AmmoAfter == AmmoBefore - 1,
					TEXT("possessed body fires (attack input works)"));
			}
			else if (StepTime - ObserverPhaseTime > 8.0f)
			{
				Report(false, TEXT("observer possesses NPC companion as full player (timeout)"));
				if (Spectator) { Spectator->ServerSetGrabHeld(false); Spectator->ServerSetPossessHeld(false); }
				Advance(EStep::KillCompanionWipe);
			}
			break;
		}
		if (ObserverPhase == 4 && StepTime - ObserverPhaseTime < 1.2f)
		{
			break; // let jump/collect/HUD settle
		}
		if (ObserverPhase == 4)
		{
			ANightmareDevCharacter* Body = FlowPC
				? Cast<ANightmareDevCharacter>(FlowPC->GetPawn()) : nullptr;
			const int32 ItemsNow = (Body && Body->GetInventory())
				? Body->GetInventory()->CountOccupied() : -1;
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("OBSERVER_ACCEPT possess_body items %d->%d veins=%d airborne=%d"),
				ObserverCompanionCollectedBaseline, ItemsNow,
				(Body && Body->IsPossessionVeinsVisible()) ? 1 : 0,
				(Body && Body->GetCharacterMovement()
					&& Body->GetCharacterMovement()->IsFalling()) ? 1 : 0);
			Report(Body && Body->IsPossessedBody(),
				TEXT("observer possesses NPC companion as full player body"));
			Report(ItemsNow > ObserverCompanionCollectedBaseline,
				TEXT("possessed body collects pickup (full player)"));
			Report(Body && Body->IsPossessionVeinsVisible(),
				TEXT("possession red-vein HUD edge visible"));
			UE_LOG(LogNightmareAcceptance, Display,
				TEXT("HUD_STATE possess_body observerHud=%d statusHud=%d title=%s signs=%d"),
				(FlowPC && FlowPC->IsSpectatorHudVisible()) ? 1 : 0,
				(FlowPC && FlowPC->IsSpectatorStatusHudVisible()) ? 1 : 0,
				FlowPC ? *FlowPC->GetSpectatorTitleForHud() : TEXT("-"),
				(FlowPC && FlowPC->AreObserverSignsVisible()) ? 1 : 0);
			Report(FlowPC && FlowPC->IsSpectatorHudVisible()
				&& !FlowPC->IsSpectatorStatusHudVisible()
				&& !FlowPC->AreObserverSignsVisible()
				&& FlowPC->GetSpectatorTitleForHud() == TEXT("控制中")
				&& FlowPC->GetSpectatorStatusForHud().IsEmpty(),
				TEXT("possess companion: 控制中 banner over full body HUD, signs hidden"));
			TakeShot(TEXT("acceptance_02h_possess_body"));
			// Borrowed body dies -> observer menu must come back
			// (PIE 2026-12-30: signs/title stayed stale). Default
			// team has one companion (the consumed one), so add a
			// living teammate first or the death correctly settles
			// as a wipe and hides the observer HUD.
			if (FlowGM && Body) { FlowGM->DebugSpawnExtraCompanion(Body); }
			TopUpCompanions();
			if (Body && Body->GetNightmareStamina())
			{
				Body->GetNightmareStamina()->ApplyDelta(-9999.0f);
			}
			ObserverPhase = 5;
			ObserverPhaseTime = StepTime;
		}
		if (ObserverPhase == 5)
		{
			TopUpCompanions();
			ANightmareSpectatorPawn* Back = FlowPC
				? Cast<ANightmareSpectatorPawn>(FlowPC->GetPawn()) : nullptr;
			if (Back && StepTime - ObserverPhaseTime >= 0.5f)
			{
				UE_LOG(LogNightmareAcceptance, Display,
					TEXT("HUD_STATE body_death_to_observer title=%s status=%s signs=%d spectator=%d statusHud=%d veins=%d possession=%d"),
					FlowPC ? *FlowPC->GetSpectatorTitleForHud() : TEXT("-"),
					FlowPC ? *FlowPC->GetSpectatorStatusForHud() : TEXT("-"),
					(FlowPC && FlowPC->AreObserverSignsVisible()) ? 1 : 0,
					(FlowPC && FlowPC->IsSpectatorHudVisible()) ? 1 : 0,
					(FlowPC && FlowPC->IsSpectatorStatusHudVisible()) ? 1 : 0,
					(FlowPC && FlowPC->IsPossessionVeinsVisible()) ? 1 : 0,
					(FlowPC && FlowPC->IsPossessionHudShown()) ? 1 : 0);
				Report(FlowPC && FlowPC->IsSpectatorHudVisible()
					&& FlowPC->IsSpectatorStatusHudVisible()
					&& FlowPC->AreObserverSignsVisible()
					&& FlowPC->GetSpectatorTitleForHud() == TEXT("觀察者模式")
					&& !FlowPC->GetSpectatorStatusForHud().Contains(TEXT("敵人"))
					&& !FlowPC->IsPossessionHudShown()
					&& !FlowPC->IsPossessionVeinsVisible(),
					TEXT("possessed body death -> observer signs/title/status restored"));
				TakeShot(TEXT("acceptance_02i_observer_after_body"));
				for (TActorIterator<ANightmareEnemyActor> It(GetWorld()); It; ++It)
				{
					if (!It->IsDespawned()) { It->SetGameplayFrozen(false); }
				}
				for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
				{
					It->SetGameplayFrozen(false);
				}
				Advance(EStep::KillCompanionWipe);
			}
			else if (StepTime - ObserverPhaseTime > 8.0f)
			{
				Report(false, TEXT("possessed body death -> observer (timeout)"));
				Advance(EStep::KillCompanionWipe);
			}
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
