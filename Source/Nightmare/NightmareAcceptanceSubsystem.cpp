// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareAcceptanceSubsystem.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NightmareDevCharacter.h"
#include "NightmareCompanionActor.h"
#include "NightmareEnemyActor.h"
#include "NightmareFlowGameMode.h"
#include "NightmareFlowPlayerController.h"
#include "NightmarePickupActor.h"
#include "NightmareMatchComponent.h"
#include "NightmareStaminaComponent.h"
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
			TakeShot(TEXT("acceptance_02_playing"));
			Advance(EStep::WaitCompanionItem);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("U2 start game enters Playing (timeout)"));
			Finish();
		}
		break;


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
				Stamina->ApplyDelta(-600.0f); // ~40% -> heal condition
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
					Def.StaminaDeltaOnUse = 200.0f;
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
			const int32 ProjectilesBefore = CountActorsOfClass(ANightmareProjectileActor::StaticClass());
			Pawn->TryFireProjectile();
			Report(Weapon && Weapon->GetShotsVisualized() >= 1,
				TEXT("fire shows muzzle fx + recoil"));
			Report(CountActorsOfClass(ANightmareProjectileActor::StaticClass()) > ProjectilesBefore,
				TEXT("fire spawns projectile from muzzle"));
			RollStartLocation = Pawn->GetActorLocation();
			Report(Pawn->TryStartRoll(FVector(1, 0, 0)) && Pawn->IsRolling(),
				TEXT("roll starts (input state)"));
		}
		if (!bRollTuckChecked && StepTime >= 0.15f && Pawn->IsRolling())
		{
			bRollTuckChecked = true;
			Report(Pawn->GetCurrentAnimName().Contains(TEXT("RollTuck")),
				TEXT("roll plays tucked-ball clip"));
		}
		else if (StepTime >= 0.8f && !Pawn->IsRolling())
		{
			const float Rolled = FVector::Dist2D(Pawn->GetActorLocation(), RollStartLocation);
			UE_LOG(LogNightmareAcceptance, Display, TEXT("ROLLCAP rolled=%.0fcm rolls=%d cooldown=%.2f"),
				Rolled, Pawn->GetRollsPerformed(), Pawn->GetRollCooldownRemaining());
			Report(Rolled > 250.0f, TEXT("roll displaces player"));
			Report(!Pawn->TryStartRoll(FVector(1, 0, 0)), TEXT("roll cooldown blocks immediate re-roll"));
			Advance(EStep::DrainToFail1);
		}
		break;
	}

	case EStep::DrainToFail1:
	case EStep::DrainToFail2:
	case EStep::DrainToFail3:
		SetPawnDrain(FastDrainPerSecond);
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
			if (ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(FlowPC->GetPawn()))
			{
				if (UNightmareMatchComponent* Match = DevChar->GetNightmareMatch())
				{
					Match->SetSurviveDurationSeconds(2.0f);
				}
			}
			Advance(EStep::WaitWonPopup);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("win round enters Playing (timeout)"));
			Finish();
		}
		break;

	case EStep::WaitWonPopup:
		if (FlowGM && FlowPC && FlowGM->GetFlowPhase() == ENightmareFlowPhase::WonPopup && FlowPC->IsFailPopupVisible())
		{
			Report(true, TEXT("won popup shows on survive duration"));
			Advance(EStep::Done);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("won popup shows on survive duration (timeout)"));
			Finish();
		}
		break;

	case EStep::Done:
		Finish();
		break;
	}
}
