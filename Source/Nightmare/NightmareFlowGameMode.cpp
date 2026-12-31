// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareFlowGameMode.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "NightmareCompanionActor.h"
#include "NightmareDevCharacter.h"
#include "NightmareEnemySpawner.h"
#include "NightmareFlowPlayerController.h"
#include "NightmareItemSpawner.h"
#include "NightmareProjectileActor.h"
#include "NightmareGameState.h"
#include "NightmarePlayerState.h"
#include "NightmareMatchComponent.h"
#include "NightmareSpectatorPawn.h"
#include "NightmareOnlineSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/DirectionalLight.h"
#include "Components/LightComponent.h"
#include "NightmareSfxSubsystem.h"
#include "NightmareStaminaComponent.h"
#include "NightmareInventoryComponent.h"

ANightmareFlowGameMode::ANightmareFlowGameMode()
{
	PlayerControllerClass = ANightmareFlowPlayerController::StaticClass();
	GameStateClass = ANightmareGameState::StaticClass();
	PlayerStateClass = ANightmarePlayerState::StaticClass();
	FlowPhase = ENightmareFlowPhase::MainMenu;
	// Round clock lives in Tick(); bCanEverTick must be set before spawn
	// or the tick function is never registered (survived=0 settlement bug).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void ANightmareFlowGameMode::BeginPlay()
{
	Super::BeginPlay();
	SetSpawnersActive(false);
	ResetSpawnerSessions();
	FlowPhase = ENightmareFlowPhase::MainMenu;
	SetActorTickEnabled(true);
}

void ANightmareFlowGameMode::SetFlowPhase(ENightmareFlowPhase NewPhase)
{
	FlowPhase = NewPhase;
	if (ANightmareGameState* GS = GetGameState<ANightmareGameState>())
	{
		GS->FlowPhase = NewPhase;
	}
	// Push UI sync immediately; replicated GameState is the backup path.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(It->Get()))
		{
			if (FlowPC->IsLocalController())
			{
				FlowPC->ClientSyncFlowPhase_Implementation(NewPhase);
			}
			else
			{
				FlowPC->ClientSyncFlowPhase(NewPhase);
			}
		}
	}
}
int32 ANightmareFlowGameMode::GetHumanPlayerCount() const
{
	int32 Count = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { ++Count; }
	return Count;
}
void ANightmareFlowGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	// Human takes a survivor slot: despawn that slot's AI companion.
	const int32 Slot = GetHumanPlayerCount() - 1;
	if (Slot >= 1) { OnHumanTookSlot(Slot); }
	if (ANightmareGameState* GS = GetGameState<ANightmareGameState>())
	{
		GS->HumanPlayerCount = GetHumanPlayerCount();
	}
	UE_LOG(LogTemp, Display, TEXT("NET postlogin slot=%d humans=%d phase=%d local=%d"),
		Slot, GetHumanPlayerCount(), static_cast<int32>(FlowPhase),
		NewPlayer && NewPlayer->IsLocalController() ? 1 : 0);
	if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(NewPlayer))
	{
		if (FlowPC->IsLocalController()) { FlowPC->ClientSyncFlowPhase_Implementation(FlowPhase); }
		else { FlowPC->ClientSyncFlowPhase(FlowPhase); }
	}
}
void ANightmareFlowGameMode::Logout(AController* Exiting)
{
	const int32 HumansAfter = FMath::Max(0, GetHumanPlayerCount() - 1);
	// Read elimination before Super::Logout tears the controller down.
	bool bExitingEliminated = false;
	if (APlayerController* ExitingPC = Cast<APlayerController>(Exiting))
	{
		if (const ANightmarePlayerState* PS = ExitingPC->GetPlayerState<ANightmarePlayerState>())
		{
			bExitingEliminated = PS->bEliminated;
		}
		if (Cast<ANightmareSpectatorPawn>(ExitingPC->GetPawn()))
		{
			bExitingEliminated = true;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("NET logout humansAfter=%d phase=%d companions=%d eliminated=%d"),
		HumansAfter, static_cast<int32>(FlowPhase), Companions.Num(),
		bExitingEliminated ? 1 : 0);
	Super::Logout(Exiting);
	if (ANightmareGameState* GS = GetGameState<ANightmareGameState>())
	{
		GS->HumanPlayerCount = FMath::Max(1, HumansAfter);
	}
	// Mid-round departure refill (user 2026-12-28): alive leave /
	// disconnect gets an NPC replacement; a dead spectator leaving
	// does not. Existing companions keep position/stamina; only the
	// new one spawns at the leader formation point.
	Companions.RemoveAll([](const ANightmareCompanionActor* C) { return !C || !IsValid(C); });
	if (!ShouldRefillCompanionOnLogout(FlowPhase == ENightmareFlowPhase::Playing,
		bExitingEliminated, HumansAfter, Companions.Num()))
	{
		if (bExitingEliminated)
		{
			UE_LOG(LogTemp, Display, TEXT("NET logout no refill (dead spectator left)"));
		}
		return;
	}
	APawn* LeaderPawn = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (It->Get() && It->Get() != Exiting && It->Get()->GetPawn())
		{
			LeaderPawn = It->Get()->GetPawn();
			break;
		}
	}
	if (!LeaderPawn)
	{
		return;
	}
	const int32 Slot = FMath::Clamp(HumansAfter + Companions.Num(), 1, 3);
	const FRotator LeaderYaw(0.0f, LeaderPawn->GetActorRotation().Yaw, 0.0f);
	const FVector Loc = LeaderPawn->GetActorLocation()
		+ LeaderYaw.RotateVector(ANightmareCompanionActor::FormationOffsetForSlot(Slot))
		+ FVector(0.0f, 0.0f, 120.0f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ANightmareCompanionActor* Companion = GetWorld()->SpawnActor<ANightmareCompanionActor>(
		ANightmareCompanionActor::StaticClass(), Loc, LeaderYaw, Params))
	{
		Companion->SetSlotIndex(Slot);
		Companion->SetLeader(LeaderPawn);
		Companions.Add(Companion);
		UE_LOG(LogTemp, Display, TEXT("NET logout companion refill slot=%d team=%d/4"),
			Slot, HumansAfter + Companions.Num());
	}
}

void ANightmareFlowGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlowPhase == ENightmareFlowPhase::Playing)
	{
		TickRound(DeltaSeconds);
		TickPossessedBodies();
		TickDyingPlayers(DeltaSeconds);
		CheckEliminationAndWin();
	}
}
void ANightmareFlowGameMode::EliminatePlayer(APlayerController* PlayerController)
{
	if (!PlayerController) { return; }
	// Borrowed companion body death is NOT player death: it
	// returns straight to observer in TickPossessedBodies and
	// must never play the death fall / camera pull-back. The
	// possessed player's PlayerState is already bEliminated, so
	// CheckEliminationAndWin also skips it; this guard keeps the
	// distinction explicit if that ever changes.
	if (IsPossessingCompanionBody(PlayerController))
	{
		return;
	}
	ANightmareDevCharacter* Body =
		Cast<ANightmareDevCharacter>(PlayerController->GetPawn());
	if (Body && Body->IsPossessedBody())
	{
		return;
	}
	if (ANightmarePlayerState* PS = PlayerController->GetPlayerState<ANightmarePlayerState>())
	{
		if (PS->bEliminated) { return; }
		PS->bEliminated = true;
	}
	if (!Body)
	{
		// No survivor body to fall (already spectating / mid
		// respawn): settle straight into the spectator.
		FinishEliminationToSpectator(PlayerController, nullptr);
		return;
	}
	// Death fall first: collapse clip + locked pull-back camera
	// on the still-possessed body; TickDyingPlayers swaps to
	// the observer when the fall completes.
	if (!Body->BeginDeathFall())
	{
		FinishEliminationToSpectator(PlayerController, Body);
		return;
	}
	FDyingPlayer Entry;
	Entry.PC = PlayerController;
	Entry.Body = Body;
	DyingPlayers.Add(Entry);
	UE_LOG(LogTemp, Display, TEXT("NET player dying -> death fall %.2fs then spectator"),
		ANightmareDevCharacter::DeathFallDuration);
}

bool ANightmareFlowGameMode::IsPlayerDying(const APlayerController* PC) const
{
	for (const FDyingPlayer& Entry : DyingPlayers)
	{
		if (Entry.PC.Get() == PC) { return true; }
	}
	return false;
}

void ANightmareFlowGameMode::TickDyingPlayers(float DeltaSeconds)
{
	for (int32 i = DyingPlayers.Num() - 1; i >= 0; --i)
	{
		FDyingPlayer& Entry = DyingPlayers[i];
		APlayerController* PC = Entry.PC.Get();
		ANightmareDevCharacter* Body = Entry.Body.Get();
		if (!PC)
		{
			// Player left mid-fall: body stays as a corpse, no
			// observer swap and no companion refill (eliminated).
			if (Body) { Body->FinishDeathFallToCorpse(); }
			DyingPlayers.RemoveAt(i);
			continue;
		}
		Entry.Elapsed += DeltaSeconds;
		if (Entry.Elapsed < ANightmareDevCharacter::DeathFallDuration)
		{
			continue;
		}
		DyingPlayers.RemoveAt(i);
		FinishEliminationToSpectator(PC, Body);
	}
}

void ANightmareFlowGameMode::DestroyDeathCorpses()
{
	DyingPlayers.Reset();
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ANightmareDevCharacter> It(World); It; ++It)
		{
			if (It->IsDeathCorpse() || It->IsDying())
			{
				It->Destroy();
			}
		}
	}
}

void ANightmareFlowGameMode::FinishEliminationToSpectator(
	APlayerController* PlayerController, ANightmareDevCharacter* Body)
{
	if (!PlayerController) { return; }
	APawn* OldPawn = PlayerController->GetPawn();
	FVector DeathLoc = OldPawn ? OldPawn->GetActorLocation() : FVector(0, -600, 220);
	FRotator DeathRot = PlayerController->GetControlRotation();
	// Start the observer above the nearest living companion, looking
	// down at them, so death cuts straight to watching the team
	// instead of staring at the corpse spot. Free flight from there.
	{
		ANightmareCompanionActor* Nearest = nullptr;
		float BestDistSq = TNumericLimits<float>::Max();
		for (ANightmareCompanionActor* Companion : Companions)
		{
			if (!Companion || !IsValid(Companion) || Companion->IsHumanControlled()
				|| (Companion->GetStamina() && Companion->GetStamina()->IsDepleted()))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared2D(DeathLoc, Companion->GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Nearest = Companion;
			}
		}
		if (Nearest)
		{
			const FVector CompanionLoc = Nearest->GetActorLocation();
			DeathLoc = CompanionLoc + FVector(-350.0f, 0.0f, 0.0f);
			DeathRot = (CompanionLoc - (DeathLoc + FVector(0, 0, 250.0f))).Rotation();
		}
	}
	PlayerController->SetIgnoreMoveInput(false);
	PlayerController->SetIgnoreLookInput(false);
	PlayerController->UnPossess();
	if (Body)
	{
		// The fallen body stays in the world as a corpse
		// (cleaned up on round start/restart/menu).
		Body->FinishDeathFallToCorpse();
	}
	else if (OldPawn)
	{
		OldPawn->Destroy();
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareSpectatorPawn* Spectator = GetWorld()->SpawnActor<ANightmareSpectatorPawn>(
		ANightmareSpectatorPawn::StaticClass(),
		DeathLoc + FVector(0, 0, 250.0f), DeathRot, Params);
	if (Spectator)
	{
		PlayerController->Possess(Spectator);
		// Camera follows control rotation, not the spawn rotation:
		// without this the observer keeps the dead player's facing
		// and the companion-centred framing above never shows.
		PlayerController->SetControlRotation(DeathRot);
	}
	if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(PlayerController))
	{
		if (FlowPC->IsLocalController()) { FlowPC->ClientEnterSpectator_Implementation(); }
		else { FlowPC->ClientEnterSpectator(); }
	}
	UE_LOG(LogTemp, Display, TEXT("NET player eliminated -> spectator"));
}
bool ANightmareFlowGameMode::IsPossessingCompanionBody(const APlayerController* PC) const
{
	for (const FPossessedBody& Entry : PossessedBodies)
	{
		if (Entry.PC.Get() == PC && Entry.Body.IsValid()) { return true; }
	}
	return false;
}

bool ANightmareFlowGameMode::PossessCompanionAsPlayer(APlayerController* PC,
	ANightmareCompanionActor* Companion, ANightmareSpectatorPawn* Spectator)
{
	if (!PC || !Companion || !Spectator || FlowPhase != ENightmareFlowPhase::Playing)
	{
		return false;
	}
	const FVector Loc = Companion->GetActorLocation();
	const FRotator Rot = Companion->GetActorRotation();
	const float StaminaNow = Companion->GetStamina()
		? Companion->GetStamina()->GetCurrentStamina() : 0.0f;
	const TArray<FNightmareInventorySlotState> Slots = Companion->GetInventory()
		? Companion->GetInventory()->GetSlotStates()
		: TArray<FNightmareInventorySlotState>();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareDevCharacter* Body = GetWorld()->SpawnActor<ANightmareDevCharacter>(
		ANightmareDevCharacter::StaticClass(), Loc, Rot, Params);
	if (!Body) { return false; }
	// Round-start setup, then inherit the NPC's current state:
	// stamina is the cost of the borrowed body, never refilled.
	Body->ResetForNewRound();
	if (UNightmareStaminaComponent* St = Body->GetNightmareStamina())
	{
		St->ApplyDelta(StaminaNow - St->GetCurrentStamina());
	}
	if (UNightmareInventoryComponent* Inv = Body->GetInventory())
	{
		Inv->AdoptSlotStates(Slots);
	}
	Body->SetPossessedBody(true);
	// Consume the NPC: one body, one survivor slot.
	Companions.Remove(Companion);
	Companion->Destroy();
	// Park the spectator pawn where the body stands; it resumes
	// on body death. Hidden so it never renders or blocks.
	Spectator->SetActorHiddenInGame(true);
	Spectator->SetActorLocation(Loc + FVector(0.0f, 0.0f, 250.0f));
	PC->UnPossess(); // spectator removes its priority-1 mapping context
	PC->Possess(Body);
	PC->SetControlRotation(Rot);
	PC->SetViewTargetWithBlend(Body, 0.0f);
	Body->EnableInput(PC);
	if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(PC))
	{
		FlowPC->SetUiInputMode(false); // GameOnly, cursor hidden
		if (FlowPC->IsLocalController()) { FlowPC->ClientEnterPossessedBody_Implementation(); }
		else { FlowPC->ClientEnterPossessedBody(); }
	}
	UE_LOG(LogTemp, Display,
		TEXT("OBSERVER_POSSESS_BODY_INPUT bodyMapping=%d spectatorMapping=%d"),
		Body->IsInputMappingActive() ? 1 : 0,
		Spectator->IsInputMappingActive(PC) ? 1 : 0);
	FPossessedBody Entry;
	Entry.PC = PC;
	Entry.Body = Body;
	Entry.Spectator = Spectator;
	PossessedBodies.Add(Entry);
	UE_LOG(LogTemp, Display,
		TEXT("OBSERVER_POSSESS_BODY stamina=%.1f items=%d fullPlayer=1"),
		StaminaNow, Slots.Num());
	return true;
}

void ANightmareFlowGameMode::TickPossessedBodies()
{
	for (int32 i = PossessedBodies.Num() - 1; i >= 0; --i)
	{
		FPossessedBody Entry = PossessedBodies[i];
		APlayerController* PC = Entry.PC.Get();
		ANightmareDevCharacter* Body = Entry.Body.Get();
		if (!PC || !Body)
		{
			PossessedBodies.RemoveAt(i);
			continue;
		}
		UNightmareStaminaComponent* St = Body->GetNightmareStamina();
		if (St && !St->IsDepleted() && St->GetCurrentStamina() > 0.0f)
		{
			continue;
		}
		// Borrowed body died: back to observer above the corpse.
		const FVector Loc = Body->GetActorLocation();
		const FRotator Rot = PC->GetControlRotation();
		PossessedBodies.RemoveAt(i);
		PC->UnPossess();
		Body->Destroy();
		if (ANightmareSpectatorPawn* Spectator = Entry.Spectator.Get())
		{
			Spectator->SetActorHiddenInGame(false);
			Spectator->SetActorLocation(Loc + FVector(0.0f, 0.0f, 250.0f));
			PC->Possess(Spectator);
			PC->SetControlRotation(Rot);
			PC->SetViewTargetWithBlend(Spectator, 0.0f);
			Spectator->EnableInput(PC);
			if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(PC))
			{
				FlowPC->SetUiInputMode(false);
				// Explicit HUD reset on return to observer; relying
				// on the next tick refresh left the stale banner /
				// hidden signs in PIE (2026-12-30).
				if (FlowPC->IsLocalController()) { FlowPC->ClientEnterSpectator_Implementation(); }
				else { FlowPC->ClientEnterSpectator(); }
			}
		}
		UE_LOG(LogTemp, Display, TEXT("OBSERVER_POSSESS_BODY_DEATH backToObserver=1"));
	}
}

void ANightmareFlowGameMode::CheckEliminationAndWin()
{
	// Host authority only (GameMode exists only on authority).
	// Death and win are decided here, every tick, from the two
	// authoritative facts — each human pawn's stamina and the round
	// clock — not from per-pawn MatchComponent state. Previously a
	// pawn whose MatchComponent had not ticked (or whose stamina was
	// healed back above 0 in the same frame) could sit at 0 stamina
	// with the round never ending, and the win depended on a second,
	// per-pawn clock drifting against the round clock.
	if (FlowPhase != ENightmareFlowPhase::Playing)
	{
		return;
	}
	TArray<APlayerController*> DepletedPlayers;
	int32 HumanCount = 0;
	int32 AliveHumans = 0;
	int32 EliminatedHumans = 0;
	int32 SpawningHumans = 0; // pawn without stamina yet
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}
		++HumanCount;
		ANightmarePlayerState* PS = PC->GetPlayerState<ANightmarePlayerState>();
		if (PS && PS->bEliminated)
		{
			++EliminatedHumans;
			continue;
		}
		ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(PC->GetPawn());
		UNightmareStaminaComponent* Stamina = DevChar ? DevChar->GetNightmareStamina() : nullptr;
		if (!Stamina)
		{
			// Pawn mid-respawn / not a survivor yet: neither alive nor
			// depleted, so it cannot settle the round either way.
			++SpawningHumans;
			continue;
		}
		if (Stamina->IsDepleted() || Stamina->GetCurrentStamina() <= 0.0f)
		{
			DepletedPlayers.Add(PC);
		}
		else
		{
			++AliveHumans;
		}
	}
	// Teammates = humans + AI companions (2026-12-27): a dead human
	// spectates while any teammate lives, so companions keep the
	// round going after the local player dies. The round fails only
	// when nobody is left alive, and time-up wins if anyone is.
	const int32 AliveCompanions = GetAliveCompanionCount();
	const bool bAnyTeammateAlive = AliveHumans > 0 || AliveCompanions > 0;
	// A pawn still spawning blocks a wipe verdict; already-eliminated
	// spectators do not. At least one death must have happened, so a
	// login frame with no survivor pawns yet never settles.
	const bool bAllTeammatesDepleted = HumanCount > 0 && !bAnyTeammateAlive
		&& SpawningHumans == 0
		&& (DepletedPlayers.Num() + EliminatedHumans > 0);
	const ENightmareRoundOutcome Outcome = NightmareRound::EvaluateOutcome(
		bAllTeammatesDepleted, bAnyTeammateAlive, RoundElapsedSeconds);
	if (Outcome == ENightmareRoundOutcome::Failed)
	{
		UE_LOG(LogTemp, Display, TEXT("ROUND failed: all teammates depleted t=%.1f humans=%d companionsAlive=%d"),
			RoundElapsedSeconds, HumanCount, AliveCompanions);
		EnterFailedPopupPhase(GetWorld()->GetFirstPlayerController());
		return;
	}
	if (Outcome == ENightmareRoundOutcome::Won)
	{
		UE_LOG(LogTemp, Display, TEXT("ROUND won: time up t=%.1f aliveHumans=%d companionsAlive=%d"),
			RoundElapsedSeconds, AliveHumans, AliveCompanions);
		EnterWonPopupPhase(GetWorld()->GetFirstPlayerController());
		return;
	}
	// Ongoing: depleted humans become spectators while teammates
	// (human or AI) play on. With nobody left alive the Failed
	// branch above already returned, so this never spectates a
	// solo wipe.
	for (APlayerController* PC : DepletedPlayers)
	{
		EliminatePlayer(PC);
	}
}

void ANightmareFlowGameMode::DebugSetRoundElapsedSeconds(float NewElapsedSeconds)
{
	if (FlowPhase != ENightmareFlowPhase::Playing)
	{
		return;
	}
	RoundElapsedSeconds = FMath::Max(0.0f, NewElapsedSeconds);
	RoundPhase = NightmareRound::PhaseForElapsed(RoundElapsedSeconds);
	while (NextSurgeIndex < NightmareRound::SurgeEventCount()
		&& NightmareRound::SurgeEventAt(NextSurgeIndex).TimeSeconds <= RoundElapsedSeconds)
	{
		++NextSurgeIndex; // skipped waves do not burst retroactively
	}
	if (RoundElapsedSeconds >= NightmareRound::EventTimeSeconds)
	{
		bRoundEventFired = true;
	}
	if (ANightmareGameState* GS = GetGameState<ANightmareGameState>())
	{
		GS->ElapsedSeconds = RoundElapsedSeconds;
		GS->RoundPhase = RoundPhase;
	}
	UE_LOG(LogTemp, Display, TEXT("ROUND debug clock set t=%.1f phase=%s"),
		RoundElapsedSeconds, NightmareRound::PhaseName(RoundPhase));
}

void ANightmareFlowGameMode::DebugSetRoundElapsedAndApplyVisuals(float NewElapsedSeconds)
{
	DebugSetRoundElapsedSeconds(NewElapsedSeconds);
	// Full tuning, not visuals only: the late PERFCAP sim read the
	// spawner cap right after this call and got the early cap (4)
	// because ApplyRoundVisuals never pushes MaxAliveEnemies
	// (2026-12-26: spawnedEnemies=1 at elapsed=240).
	ApplyRoundTuning(NightmareRound::TuningForElapsed(RoundElapsedSeconds), true);
}

bool ANightmareFlowGameMode::DebugSpawnExtraCompanion(APawn* LeaderPawn)
{
	if (!LeaderPawn || FlowPhase != ENightmareFlowPhase::Playing) { return false; }
	Companions.RemoveAll([](const ANightmareCompanionActor* C) { return !C || !IsValid(C); });
	const int32 Slot = FMath::Clamp(Companions.Num() + 1, 1, 3);
	const FRotator LeaderYaw(0.0f, LeaderPawn->GetActorRotation().Yaw, 0.0f);
	const FVector Loc = LeaderPawn->GetActorLocation()
		+ LeaderYaw.RotateVector(ANightmareCompanionActor::FormationOffsetForSlot(Slot))
		+ FVector(0.0f, 0.0f, 120.0f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareCompanionActor* Companion = GetWorld()->SpawnActor<ANightmareCompanionActor>(
		ANightmareCompanionActor::StaticClass(), Loc, LeaderYaw, Params);
	if (!Companion) { return false; }
	Companion->SetSlotIndex(Slot);
	Companion->SetLeader(LeaderPawn);
	Companion->SetGameplayFrozen(true);
	Companions.Add(Companion);
	UE_LOG(LogTemp, Display, TEXT("OBSERVER_ACCEPT extra companion slot=%d alive=%d"),
		Slot, GetAliveCompanionCount());
	return true;
}

void ANightmareFlowGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (FlowPhase != ENightmareFlowPhase::Playing)
	{
		// Menu / settlement lobby: no survivor pawn yet. The phase
		// sync in PostLogin drives each local UI; spawning here put
		// mid-settlement joiners into the frozen world as survivors
		// and created menu widgets on remote PCs (host-side error).
		if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(NewPlayer);
			FlowPC && FlowPC->IsLocalController())
		{
			FlowPC->EnterMainMenuState();
		}
		return;
	}

	// Mid-round join: spawn a survivor at this human's slot offset
	// through the same safe-spawn ground/capsule check as round
	// start (previously the raw PlayerStart, stacked on the host).
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	const int32 Slot = FMath::Max(0, GetHumanPlayerCount() - 1);
	if (ANightmarePlayerState* PS = NewPlayer ? NewPlayer->GetPlayerState<ANightmarePlayerState>() : nullptr)
	{
		PS->bEliminated = false;
	}
	if (NewPlayer && NewPlayer->GetPawn())
	{
		EnsurePawnSafeSpawn(NewPlayer->GetPawn(), FVector(Slot * 220.0f, 0.0f, 0.0f));
		UE_LOG(LogTemp, Display, TEXT("NET midjoin spawn slot=%d loc=%s"),
			Slot, *NewPlayer->GetPawn()->GetActorLocation().ToCompactString());
	}
}

void ANightmareFlowGameMode::SetSpawnersActive(bool bActive)
{
	if (ItemSpawner)
	{
		ItemSpawner->SetSpawningEnabled(bActive);
		ItemSpawner->SetActorTickEnabled(bActive);
	}
	if (EnemySpawner)
	{
		EnemySpawner->SetSpawningEnabled(bActive);
		EnemySpawner->SetActorTickEnabled(bActive);
	}
}

void ANightmareFlowGameMode::ResetSpawnerSessions()
{
	if (ItemSpawner)
	{
		ItemSpawner->ResetSpawnerSession();
	}
	if (EnemySpawner)
	{
		EnemySpawner->ResetSpawnerSession();
	}
}

void ANightmareFlowGameMode::SpawnInitialSessionActors()
{
	if (ItemSpawner)
	{
		ItemSpawner->SpawnInitialPickups();
	}
	if (EnemySpawner)
	{
		EnemySpawner->SpawnInitialEnemies();
	}
}

void ANightmareFlowGameMode::SetWorldActorsFrozen(bool bFrozen)
{
	if (ItemSpawner)
	{
		ItemSpawner->SetAlivePickupsFrozen(bFrozen);
	}
	if (EnemySpawner)
	{
		EnemySpawner->SetAliveEnemiesFrozen(bFrozen);
	}
	for (ANightmareCompanionActor* Companion : Companions)
	{
		if (Companion)
		{
			Companion->SetGameplayFrozen(bFrozen);
		}
	}
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ANightmareProjectileActor> It(World); It; ++It)
		{
			It->SetActorTickEnabled(!bFrozen);
		}
	}
}

int32 ANightmareFlowGameMode::GetAliveCompanionCount() const
{
	int32 Count = 0;
	// A possessed companion body is a living teammate: consuming
	// the last NPC must not read as a team wipe.
	for (const FPossessedBody& Entry : PossessedBodies)
	{
		ANightmareDevCharacter* Body = Entry.Body.Get();
		if (Body && !(Body->GetNightmareStamina()
			&& Body->GetNightmareStamina()->IsDepleted()))
		{
			++Count;
		}
	}
	for (const ANightmareCompanionActor* Companion : Companions)
	{
		if (Companion && IsValid(Companion) && !Companion->IsHumanControlled()
			&& !(Companion->GetStamina() && Companion->GetStamina()->IsDepleted()))
		{
			++Count;
		}
	}
	return Count;
}

void ANightmareFlowGameMode::OnHumanTookSlot(int32 Slot)
{
	for (ANightmareCompanionActor* Companion : Companions)
	{
		if (Companion && Companion->GetSlotIndex() == Slot)
		{
			Companion->SetHumanControlled(true);
			Companion->Destroy();
		}
	}
	Companions.RemoveAll([](const ANightmareCompanionActor* C) { return !C || C->IsHumanControlled(); });
}

void ANightmareFlowGameMode::SpawnCompanions(APawn* LeaderPawn)
{
	UWorld* World = GetWorld();
	if (!World || !LeaderPawn)
	{
		return;
	}
	DespawnCompanions();
	const FRotator LeaderYaw(0.0f, LeaderPawn->GetActorRotation().Yaw, 0.0f);
	for (int32 Slot = 1; Slot <= EffectiveCompanionCount(CompanionCount, GetHumanPlayerCount()); ++Slot)
	{
		const FVector Loc = LeaderPawn->GetActorLocation()
			+ LeaderYaw.RotateVector(ANightmareCompanionActor::FormationOffsetForSlot(Slot))
			+ FVector(0.0f, 0.0f, 120.0f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmareCompanionActor* Companion = World->SpawnActor<ANightmareCompanionActor>(
			ANightmareCompanionActor::StaticClass(), Loc, LeaderYaw, Params);
		if (Companion)
		{
			Companion->SetSlotIndex(Slot);
			Companion->SetLeader(LeaderPawn);
			Companions.Add(Companion);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("COMPANION spawned=%d humans=%d team=%d/4"), Companions.Num(), GetHumanPlayerCount(), Companions.Num() + GetHumanPlayerCount());
}

void ANightmareFlowGameMode::DespawnCompanions()
{
	for (ANightmareCompanionActor* Companion : Companions)
	{
		if (Companion)
		{
			Companion->Destroy();
		}
	}
	Companions.Reset();
}

void ANightmareFlowGameMode::ResetCompanionsToFormation(APawn* LeaderPawn)
{
	if (!LeaderPawn)
	{
		return;
	}
	const int32 Allowed = EffectiveCompanionCount(CompanionCount, GetHumanPlayerCount());
	while (Companions.Num() > Allowed)
	{
		if (ANightmareCompanionActor* Extra = Companions.Pop())
		{
			Extra->Destroy();
		}
	}
	if (Companions.Num() < Allowed)
	{
		SpawnCompanions(LeaderPawn);
		return;
	}
	if (Companions.Num() == 0)
	{
		SpawnCompanions(LeaderPawn);
		return;
	}
	const FRotator LeaderYaw(0.0f, LeaderPawn->GetActorRotation().Yaw, 0.0f);
	for (ANightmareCompanionActor* Companion : Companions)
	{
		if (!Companion)
		{
			continue;
		}
		const FVector Loc = LeaderPawn->GetActorLocation()
			+ LeaderYaw.RotateVector(ANightmareCompanionActor::FormationOffsetForSlot(Companion->GetSlotIndex()))
			+ FVector(0.0f, 0.0f, 120.0f);
		Companion->SetActorLocation(Loc, false, nullptr, ETeleportType::TeleportPhysics);
		Companion->SetLeader(LeaderPawn);
		Companion->SetGameplayFrozen(false);
		// New round revives companions too: depletion latches at 0
		// until ResetStamina, so carrying a dead companion's stamina
		// into the next round would leave it permanently depleted.
		if (Companion->GetStamina())
		{
			Companion->GetStamina()->ResetStamina();
		}
	}
}

void ANightmareFlowGameMode::DestroyLiveProjectiles()
{
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ANightmareProjectileActor> It(World); It; ++It)
		{
			It->Destroy();
		}
	}
}

void ANightmareFlowGameMode::StartGameplay(APlayerController* PlayerController)
{
	if (!PlayerController || FlowPhase != ENightmareFlowPhase::MainMenu)
	{
		return;
	}

	DestroyDeathCorpses();
	SetSpawnersActive(true);
	int32 Index = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It, ++Index)
	{
		APlayerController* PC = It->Get();
		if (ANightmarePlayerState* PS = PC->GetPlayerState<ANightmarePlayerState>()) { PS->bEliminated = false; }
		if (APawn* Old = PC->GetPawn()) { PC->UnPossess(); Old->Destroy(); }
		RestartPlayer(PC);
		if (APawn* Pawn = PC->GetPawn())
		{
			// Per-human slot offset goes through the same ground +
			// capsule-free check as the base spawn (a bare +X teleport
			// could land inside a blocking prop).
			EnsurePawnSafeSpawn(Pawn, FVector(Index * 220.0f, 0.0f, 0.0f));
		}
	}
	SetFlowPhase(ENightmareFlowPhase::Playing);
	SpawnCompanions(PlayerController->GetPawn());
	ResetRoundState();
	SpawnInitialSessionActors();
}

void ANightmareFlowGameMode::EnterFailedPopupPhase(APlayerController* PlayerController)
{
	if (!PlayerController || FlowPhase != ENightmareFlowPhase::Playing)
	{
		return;
	}

	FinalizeSettlement(false);
	SetSpawnersActive(false);
	SetWorldActorsFrozen(true);
	SetFlowPhase(ENightmareFlowPhase::FailedPopup);
}

void ANightmareFlowGameMode::EnterWonPopupPhase(APlayerController* PlayerController)
{
	if (!PlayerController || FlowPhase != ENightmareFlowPhase::Playing)
	{
		return;
	}

	FinalizeSettlement(true);
	SetSpawnersActive(false);
	SetWorldActorsFrozen(true);
	SetFlowPhase(ENightmareFlowPhase::WonPopup);
}

void ANightmareFlowGameMode::RestartRound(APlayerController* PlayerController)
{
	if (!PlayerController || (FlowPhase != ENightmareFlowPhase::FailedPopup && FlowPhase != ENightmareFlowPhase::WonPopup))
	{
		return;
	}

	DestroyLiveProjectiles();
	DestroyDeathCorpses();
	ResetSpawnerSessions();
	SetSpawnersActive(true);
	int32 Index = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It, ++Index)
	{
		APlayerController* PC = It->Get();
		if (ANightmarePlayerState* PS = PC->GetPlayerState<ANightmarePlayerState>()) { PS->bEliminated = false; }
		if (ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(PC->GetPawn()))
		{
			DevChar->ResetForNewRound();
			EnsurePawnSafeSpawn(DevChar, FVector(Index * 220.0f, 0.0f, 0.0f));
		}
		else
		{
			// Spectator (or no pawn) respawns as a survivor.
			if (APawn* Old = PC->GetPawn()) { PC->UnPossess(); Old->Destroy(); }
			RestartPlayer(PC);
			if (APawn* Pawn = PC->GetPawn())
			{
				EnsurePawnSafeSpawn(Pawn, FVector(Index * 220.0f, 0.0f, 0.0f));
			}
		}
	}
	ResetCompanionsToFormation(PlayerController->GetPawn());
	ResetRoundState();
	SpawnInitialSessionActors();
	SetFlowPhase(ENightmareFlowPhase::Playing);
}

void ANightmareFlowGameMode::ReturnToMainMenu(APlayerController* PlayerController)
{
	if (!PlayerController)
	{
		return;
	}

	SetSpawnersActive(false);
	RestoreRoundVisuals();
	DestroyLiveProjectiles();
	DestroyDeathCorpses();
	DespawnCompanions();
	ResetSpawnerSessions();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (ANightmarePlayerState* PS = PC->GetPlayerState<ANightmarePlayerState>()) { PS->bEliminated = false; }
		if (APawn* Pawn = PC->GetPawn()) { PC->UnPossess(); Pawn->Destroy(); }
	}
	SetFlowPhase(ENightmareFlowPhase::MainMenu);
	// Keep the Steam session + connected clients as the lobby: the
	// party returns to the menu together and the host can start the
	// next round with everyone still joined. Destroying the session
	// here (previous behaviour) silently stranded clients in a
	// room that no longer accepted joins. Leaving is explicit via
	// the multiplayer menu / quit.
	UE_LOG(LogTemp, Display, TEXT("NET return to menu lobby humans=%d"), GetHumanPlayerCount());
}

// ---------------------------------------------------------------------------
// 300-second round: phases, difficulty curve, t=150 supply-drop event,
// settlement grade. Authority only (GameMode); GameState replicates state.
// ---------------------------------------------------------------------------

void ANightmareFlowGameMode::BroadcastRoundAnnouncement(
	const FString& Text, const FLinearColor& Color,
	ENightmareRoundCue Cue, bool bPlayCue)
{
	// Subtitle pins the announcement to the phase the player is
	// entering and the time left, e.g. "狂潮 | 剩餘 2:30" — the
	// boundary itself was previously only a small bottom toast.
	const FString Subtitle = Text.IsEmpty()
		? FString()
		: NightmareRound::AnnouncementSubtitle(RoundPhase, RoundElapsedSeconds);
	bool bDelivered = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(It->Get()))
		{
			bDelivered = true;
			if (FlowPC->IsLocalController())
			{
				FlowPC->ClientShowRoundAnnouncement_Implementation(Text, Subtitle, Color, Cue, bPlayCue);
			}
			else
			{
				FlowPC->ClientShowRoundAnnouncement(Text, Subtitle, Color, Cue, bPlayCue);
			}
		}
	}
	if (!bDelivered && bPlayCue)
	{
		// No player controller yet (programmatic start): at least the
		// host hears the cue, as before.
		UNightmareSfxSubsystem::PlayRoundCue(this, Cue);
	}
}

void ANightmareFlowGameMode::FireRoundCue(ENightmareRoundPhase Phase)
{
	if (Phase == ENightmareRoundPhase::Finished)
	{
		if (bFinishedCueFired)
		{
			return; // Phase clock and settlement both reach Finished; cue once.
		}
		bFinishedCueFired = true;
	}
	UE_LOG(LogTemp, Display, TEXT("ROUND cue phase=%s t=%.1f"),
		NightmareRound::PhaseName(Phase), RoundElapsedSeconds);
	// Every phase transition gets the large announcement (title +
	// phase/remaining subtitle + edge flash) plus the existing SFX
	// cue, to all players. Frenzy (t=150) announces the horde; the
	// same-tick supply-drop Event no longer double-fires it.
	// Finished stays text-less here: win/loss wording belongs to the
	// settlement popup, which knows the actual outcome.
	const FLinearColor Brass(0.84f, 0.78f, 0.62f, 1.0f);
	const FLinearColor Blood(0.85f, 0.20f, 0.16f, 1.0f);
	switch (Phase)
	{
	case ENightmareRoundPhase::Exploration:
		BroadcastRoundAnnouncement(
			TEXT("活下去：300 秒"), Brass, ENightmareRoundCue::Escalation, false);
		break;
	case ENightmareRoundPhase::Escalation:
		BroadcastRoundAnnouncement(
			TEXT("敵潮逼近！"), Brass, ENightmareRoundCue::Escalation, true);
		break;
	case ENightmareRoundPhase::Event:
	case ENightmareRoundPhase::Frenzy:
		BroadcastRoundAnnouncement(
			TEXT("狂潮來襲！"), Blood, ENightmareRoundCue::Horde, true);
		break;
	case ENightmareRoundPhase::LastStand:
		BroadcastRoundAnnouncement(
			TEXT("最後防線：撐住！"), Blood, ENightmareRoundCue::LastStand, true);
		break;
	case ENightmareRoundPhase::Finished:
		BroadcastRoundAnnouncement(
			FString(), Brass, ENightmareRoundCue::Settlement, true);
		break;
	}
}

void ANightmareFlowGameMode::TriggerSurgeEvent(int32 SurgeIndex)
{
	const FNightmareSurgeEvent& Surge = NightmareRound::SurgeEventAt(SurgeIndex);
	int32 Spawned = 0;
	if (EnemySpawner)
	{
		Spawned = EnemySpawner->SpawnSurgeBurst(Surge.BurstCount);
	}
	UE_LOG(LogTemp, Display,
		TEXT("ROUND surge index=%d t=%.1f burst=%d spawned=%d alive=%d cap=%d phaseAligned=%d"),
		SurgeIndex, RoundElapsedSeconds, Surge.BurstCount, Spawned,
		EnemySpawner ? EnemySpawner->GetAliveEnemyCount() : 0,
		EnemySpawner ? EnemySpawner->GetMaxAliveEnemies() : 0,
		Surge.bPhaseAligned ? 1 : 0);

	// The t=150 surge also drops supplies ahead of the frenzy.
	if (!bRoundEventFired
		&& FMath::IsNearlyEqual(Surge.TimeSeconds, NightmareRound::EventTimeSeconds))
	{
		bRoundEventFired = true;
		TriggerRoundEvent();
	}

	if (Surge.bPhaseAligned)
	{
		return; // Phase announcement this same tick covers title/cue.
	}
	// Mid-phase wave: announce with the existing cue for its phase.
	const ENightmareRoundCue Cue = Surge.TimeSeconds < NightmareRound::FrenzyStartSeconds
		? ENightmareRoundCue::Escalation
		: (Surge.TimeSeconds < NightmareRound::LastStandStartSeconds
			? ENightmareRoundCue::Horde
			: ENightmareRoundCue::LastStand);
	BroadcastRoundAnnouncement(
		NightmareRound::SurgeLabel(SurgeIndex),
		FLinearColor(0.85f, 0.20f, 0.16f, 1.0f), Cue, true);
}

void ANightmareFlowGameMode::ResetRoundState()
{
	RoundElapsedSeconds = 0.0f;
	RoundPhase = ENightmareRoundPhase::Exploration;
	bRoundEventFired = false;
	bFinishedCueFired = false;
	NextSurgeIndex = 0;
	RoundVisualSyncTimer = 0.0f;
	RoundTotalTeammates = CountTotalTeammates();
	if (ANightmareGameState* GS = GetGameState<ANightmareGameState>())
	{
		GS->ResetRoundStats();
	}
	ApplyRoundTuning(NightmareRound::TuningForElapsed(0.0f), true);
	UE_LOG(LogTemp, Display, TEXT("ROUND start duration=%.0f teammates=%d phase=Exploration"),
		NightmareRound::SurviveDurationSeconds, RoundTotalTeammates);
	FireRoundCue(ENightmareRoundPhase::Exploration);
}

void ANightmareFlowGameMode::TickRound(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f)
	{
		return;
	}
	RoundElapsedSeconds += DeltaSeconds;
	RoundTotalTeammates = FMath::Max(RoundTotalTeammates, CountTotalTeammates());

	// Apply the curve first so a surge burst this tick uses the new
	// phase's alive cap, not last tick's.
	const FNightmareRoundTuning Tuning = NightmareRound::TuningForElapsed(RoundElapsedSeconds);
	ApplyRoundTuning(Tuning, false);

	// Horde surges: fire every scheduled wave the clock has crossed
	// (a large step can cross several; each logs and bursts in order,
	// still bounded by the alive cap).
	while (NextSurgeIndex < NightmareRound::SurgeEventCount()
		&& RoundElapsedSeconds >= NightmareRound::SurgeEventAt(NextSurgeIndex).TimeSeconds)
	{
		TriggerSurgeEvent(NextSurgeIndex);
		++NextSurgeIndex;
	}

	const ENightmareRoundPhase NewPhase = NightmareRound::PhaseForElapsed(RoundElapsedSeconds);
	if (NewPhase != RoundPhase)
	{
		UE_LOG(LogTemp, Display, TEXT("ROUND phase %s -> %s t=%.1f"),
			NightmareRound::PhaseName(RoundPhase), NightmareRound::PhaseName(NewPhase), RoundElapsedSeconds);
		RoundPhase = NewPhase;
		if (ANightmareGameState* GS = GetGameState<ANightmareGameState>())
		{
			GS->RoundPhase = RoundPhase;
			GS->ElapsedSeconds = RoundElapsedSeconds;
		}
		FireRoundCue(RoundPhase);
	}

	// Fog/post-process writes and replicated elapsed sync at 4 Hz; the
	// gameplay knobs above are cheap assignments and track every tick.
	RoundVisualSyncTimer += DeltaSeconds;
	if (RoundVisualSyncTimer >= 0.25f)
	{
		RoundVisualSyncTimer = 0.0f;
		ApplyRoundVisuals(Tuning);
		if (ANightmareGameState* GS = GetGameState<ANightmareGameState>())
		{
			GS->ElapsedSeconds = RoundElapsedSeconds;
		}
	}
}

void ANightmareFlowGameMode::TriggerRoundEvent()
{
	// t=150 supply-drop surge: burst of pickups ahead of the Frenzy ramp.
	// Chosen over a blackout because it needs no light-actor inventory and
	// the item spawner already enforces the alive cap.
	int32 Spawned = 0;
	if (ItemSpawner)
	{
		Spawned = ItemSpawner->SpawnRolledPickups(NightmareRound::EventDropPickupCount);
	}
	UE_LOG(LogTemp, Display, TEXT("ROUND event supply-drop t=%.1f spawned=%d alivePickups=%d"),
		RoundElapsedSeconds, Spawned, ItemSpawner ? ItemSpawner->GetAlivePickupCount() : 0);
}

void ANightmareFlowGameMode::ApplyRoundTuning(const FNightmareRoundTuning& Tuning, bool bForceVisuals)
{
	if (EnemySpawner)
	{
		EnemySpawner->ApplyRoundTuning(
			Tuning.EnemySpawnIntervalMin, Tuning.EnemySpawnIntervalMax, Tuning.MaxAliveEnemies);
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(It->Get()->GetPawn()))
		{
			if (UNightmareStaminaComponent* Stamina = DevChar->GetNightmareStamina())
			{
				Stamina->SetDrainMultiplier(Tuning.StaminaDrainMultiplier);
			}
		}
	}
	for (ANightmareCompanionActor* Companion : Companions)
	{
		if (Companion && IsValid(Companion) && Companion->GetStamina())
		{
			Companion->GetStamina()->SetDrainMultiplier(Tuning.StaminaDrainMultiplier);
		}
	}
	if (bForceVisuals)
	{
		ApplyRoundVisuals(Tuning);
	}
}

void ANightmareFlowGameMode::ApplyRoundVisuals(const FNightmareRoundTuning& Tuning)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// Baseline capture waits 1s into the first round: the art pass applies
	// the verified fog/grade 0.5s after world start, and a programmatic
	// round start (acceptance) must not capture pre-art defaults that the
	// curve would then scale for the whole round.
	// World time (not round time): capture/debug may pin the round clock
	// to t=0 after the art pass has already applied at ~0.5s.
	const bool bMayCaptureBaseline = World->GetTimeSeconds() >= 0.75f;
	if (!RoundFogActor.IsValid())
	{
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			RoundFogActor = *It;
			break;
		}
	}
	if (AExponentialHeightFog* FogActor = RoundFogActor.Get())
	{
		if (UExponentialHeightFogComponent* Fog = FogActor->GetComponent())
		{
			if (!bFogBaselineCaptured && bMayCaptureBaseline)
			{
				BaselineFogDensity = Fog->FogDensity;
				BaselineFogExtinctionScale = Fog->VolumetricFogExtinctionScale;
				BaselineFogInscattering = Fog->FogInscatteringLuminance;
				bFogBaselineCaptured = true;
			}
			// Capture-only fog comparisons own fog for that process;
			// gameplay variants (gameplay0/gameplay240) deliberately go
			// through this same code path as proof.
			const FString CaptureFogVariant = FPlatformMisc::GetEnvironmentVariable(
				TEXT("NIGHTMARE_FOG_VARIANT"));
			const bool bCaptureFogVariant = !CaptureFogVariant.IsEmpty()
				&& !CaptureFogVariant.StartsWith(TEXT("gameplay"));
			if (bFogBaselineCaptured && !bCaptureFogVariant)
			{
				// Density frozen at baseline (multiplier is 1.0): 0.50 is
				// saturated, so thickening is extinction 4 -> 6 plus an
				// inscattering lerp to very shallow red, no double ramp.
				Fog->SetFogDensity(BaselineFogDensity * Tuning.FogDensityMultiplier);
				Fog->bEnableVolumetricFog = true;
				Fog->VolumetricFogExtinctionScale = Tuning.FogExtinctionScale;
				// PIE 2026-12-25: previous (0.40,0.34,0.38) was imperceptible
				// against the blue baseline + desaturated grade. Stronger
				// R/G separation at similar luminance: perceptible shallow
				// red, not light pollution.
				// 2026-12-25 user: a bit more red, still no light pollution:
				// R up, G/B down, luminance ~unchanged.
				const FLinearColor ShallowRed(0.62f, 0.28f, 0.30f);
				Fog->SetFogInscatteringColor(FMath::Lerp(
					BaselineFogInscattering, ShallowRed,
					FMath::Clamp(Tuning.FogRedAmount, 0.0f, 1.0f)));
				Fog->MarkRenderStateDirty();
			}
		}
	}
	// Moon (largest light) takes a shallow red mask with the same curve.
	if (!RoundMoonLight.IsValid())
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			RoundMoonLight = *It;
			if (ULightComponent* Light = It->GetLightComponent())
			{
				BaselineMoonColor = Light->GetLightColor();
			}
			break;
		}
	}
	if (ADirectionalLight* Moon = RoundMoonLight.Get())
	{
		if (ULightComponent* Light = Moon->GetLightComponent())
		{
			const FLinearColor RedMoon(0.86f, 0.54f, 0.58f);
			Light->SetLightColor(FMath::Lerp(BaselineMoonColor, RedMoon,
				FMath::Clamp(Tuning.FogRedAmount, 0.0f, 1.0f)));
		}
	}
	if (!RoundPostProcessVolume.IsValid())
	{
		for (TActorIterator<APostProcessVolume> It(World); It; ++It)
		{
			if (It->bUnbound)
			{
				RoundPostProcessVolume = *It;
				break;
			}
		}
	}
	if (APostProcessVolume* PP = RoundPostProcessVolume.Get())
	{
		FPostProcessSettings& S = PP->Settings;
		if (!bPostBaselineCaptured && !bMayCaptureBaseline)
		{
			return;
		}
		if (!bPostBaselineCaptured)
		{
			BaselineVignetteIntensity = S.VignetteIntensity;
			BaselineSceneFringeIntensity = S.SceneFringeIntensity;
			BaselineFilmGrainIntensity = S.FilmGrainIntensity;
			bPostBaselineCaptured = true;
		}
		// VisualBlurAmount maps onto the art pass's existing pressure
		// knobs (fringe/grain/vignette) rather than a DOF setup that
		// would fight the verified grade.
		const float Blur = FMath::Clamp(Tuning.VisualBlurAmount, 0.0f, 1.0f);
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = FMath::Clamp(BaselineVignetteIntensity + 0.25f * Blur, 0.0f, 1.5f);
		S.bOverride_SceneFringeIntensity = true;
		S.SceneFringeIntensity = BaselineSceneFringeIntensity + 1.2f * Blur;
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = BaselineFilmGrainIntensity + 0.6f * Blur;
	}
}

void ANightmareFlowGameMode::RestoreRoundVisuals()
{
	if (bFogBaselineCaptured)
	{
		if (AExponentialHeightFog* FogActor = RoundFogActor.Get())
		{
			if (UExponentialHeightFogComponent* Fog = FogActor->GetComponent())
			{
				Fog->SetFogDensity(BaselineFogDensity);
				Fog->VolumetricFogExtinctionScale = BaselineFogExtinctionScale;
				Fog->SetFogInscatteringColor(BaselineFogInscattering);
				Fog->MarkRenderStateDirty();
			}
		}
	}
	if (ADirectionalLight* Moon = RoundMoonLight.Get())
	{
		if (ULightComponent* Light = Moon->GetLightComponent())
		{
			Light->SetLightColor(BaselineMoonColor);
		}
	}
	if (bPostBaselineCaptured)
	{
		if (APostProcessVolume* PP = RoundPostProcessVolume.Get())
		{
			FPostProcessSettings& S = PP->Settings;
			S.VignetteIntensity = BaselineVignetteIntensity;
			S.SceneFringeIntensity = BaselineSceneFringeIntensity;
			S.FilmGrainIntensity = BaselineFilmGrainIntensity;
		}
	}
}

int32 ANightmareFlowGameMode::CountTotalTeammates() const
{
	int32 Count = GetHumanPlayerCount();
	for (const ANightmareCompanionActor* Companion : Companions)
	{
		if (Companion && IsValid(Companion) && !Companion->IsHumanControlled())
		{
			++Count;
		}
	}
	return Count;
}

int32 ANightmareFlowGameMode::CountAliveTeammates() const
{
	int32 Count = GetAliveCompanionCount();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ANightmarePlayerState* PS = PC ? PC->GetPlayerState<ANightmarePlayerState>() : nullptr;
		if (!PC || (PS && PS->bEliminated))
		{
			continue;
		}
		ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(PC->GetPawn());
		if (DevChar && !(DevChar->GetNightmareStamina() && DevChar->GetNightmareStamina()->IsDepleted()))
		{
			++Count;
		}
	}
	return Count;
}

void ANightmareFlowGameMode::FinalizeSettlement(bool bWon)
{
	ANightmareGameState* GS = GetGameState<ANightmareGameState>();
	if (!GS || GS->bSettlementFinal)
	{
		return;
	}
	FNightmareRoundStats Stats;
	Stats.Kills = GS->RoundKills;
	Stats.PickupsCollected = GS->RoundPickupsCollected;
	Stats.AliveTeammates = CountAliveTeammates();
	Stats.TotalTeammates = FMath::Max(RoundTotalTeammates, Stats.AliveTeammates);
	Stats.SurvivedSeconds = FMath::Clamp(RoundElapsedSeconds, 0.0f, NightmareRound::SurviveDurationSeconds);
	Stats.bWon = bWon;

	// Freeze the replicated clock at the settlement instant so client
	// countdowns stop at the true remaining time (0:00 on a win).
	GS->ElapsedSeconds = FMath::Clamp(RoundElapsedSeconds, 0.0f, NightmareRound::SurviveDurationSeconds);
	GS->RoundPhase = ENightmareRoundPhase::Finished;
	const float Score = NightmareRound::ScoreForStats(Stats);
	const ENightmareRoundGrade Grade = NightmareRound::GradeForStats(Stats);
	GS->SetSettlement(Stats, Score, Grade);
	UE_LOG(LogTemp, Display,
		TEXT("ROUND settlement won=%d grade=%s score=%.1f kills=%d pickups=%d alive=%d/%d survived=%.1f"),
		bWon ? 1 : 0, NightmareRound::GradeName(Grade), Score,
		Stats.Kills, Stats.PickupsCollected, Stats.AliveTeammates, Stats.TotalTeammates,
		Stats.SurvivedSeconds);
	FireRoundCue(ENightmareRoundPhase::Finished);
}
