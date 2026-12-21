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

ANightmareFlowGameMode::ANightmareFlowGameMode()
{
	PlayerControllerClass = ANightmareFlowPlayerController::StaticClass();
	GameStateClass = ANightmareGameState::StaticClass();
	PlayerStateClass = ANightmarePlayerState::StaticClass();
	FlowPhase = ENightmareFlowPhase::MainMenu;
}

void ANightmareFlowGameMode::BeginPlay()
{
	Super::BeginPlay();
	SetSpawnersActive(false);
	ResetSpawnerSessions();
	FlowPhase = ENightmareFlowPhase::MainMenu;
	PrimaryActorTick.bCanEverTick = true;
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
	if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(NewPlayer))
	{
		if (FlowPC->IsLocalController()) { FlowPC->ClientSyncFlowPhase_Implementation(FlowPhase); }
		else { FlowPC->ClientSyncFlowPhase(FlowPhase); }
	}
}
void ANightmareFlowGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlowPhase == ENightmareFlowPhase::Playing)
	{
		CheckEliminationAndWin();
	}
}
void ANightmareFlowGameMode::EliminatePlayer(APlayerController* PlayerController)
{
	if (!PlayerController) { return; }
	if (ANightmarePlayerState* PS = PlayerController->GetPlayerState<ANightmarePlayerState>())
	{
		if (PS->bEliminated) { return; }
		PS->bEliminated = true;
	}
	APawn* OldPawn = PlayerController->GetPawn();
	const FVector DeathLoc = OldPawn ? OldPawn->GetActorLocation() : FVector(0, -600, 220);
	const FRotator DeathRot = PlayerController->GetControlRotation();
	PlayerController->UnPossess();
	if (OldPawn) { OldPawn->Destroy(); }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareSpectatorPawn* Spectator = GetWorld()->SpawnActor<ANightmareSpectatorPawn>(
		ANightmareSpectatorPawn::StaticClass(),
		DeathLoc + FVector(0, 0, 250.0f), DeathRot, Params);
	if (Spectator)
	{
		PlayerController->Possess(Spectator);
	}
	if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(PlayerController))
	{
		if (FlowPC->IsLocalController()) { FlowPC->ClientEnterSpectator_Implementation(); }
		else { FlowPC->ClientEnterSpectator(); }
	}
	UE_LOG(LogTemp, Display, TEXT("NET player eliminated -> spectator"));
}
void ANightmareFlowGameMode::CheckEliminationAndWin()
{
	// Host authority only (GameMode exists only on authority).
	bool bAnyWon = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ANightmarePlayerState* PS = PC ? PC->GetPlayerState<ANightmarePlayerState>() : nullptr;
		if (!PC || (PS && PS->bEliminated)) { continue; }
		ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(PC->GetPawn());
		UNightmareMatchComponent* Match = DevChar ? DevChar->GetNightmareMatch() : nullptr;
		if (!Match) { continue; }
		if (Match->GetMatchState() == ENightmareMatchState::Won) { bAnyWon = true; }
		if (Match->GetMatchState() == ENightmareMatchState::Failed)
		{
			if (GetHumanPlayerCount() <= 1)
			{
				EnterFailedPopupPhase(PC); // M3 single-player compatibility.
				return;
			}
			EliminatePlayer(PC); // M1: first out -> floating observer.
		}
	}
	if (ANightmareGameState* GS = GetGameState<ANightmareGameState>())
	{
		if (GS->AreAllPlayersEliminated())
		{
			EnterFailedPopupPhase(GetWorld()->GetFirstPlayerController()); // M2 all out.
			return;
		}
	}
	if (bAnyWon)
	{
		EnterWonPopupPhase(GetWorld()->GetFirstPlayerController());
	}
}

void ANightmareFlowGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (FlowPhase == ENightmareFlowPhase::MainMenu)
	{
		if (ANightmareFlowPlayerController* FlowPC = Cast<ANightmareFlowPlayerController>(NewPlayer))
		{
			FlowPC->EnterMainMenuState();
		}
		return;
	}

	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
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
	for (const ANightmareCompanionActor* Companion : Companions)
	{
		if (Companion && !Companion->IsHumanControlled())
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
	SpawnInitialSessionActors();
}

void ANightmareFlowGameMode::EnterFailedPopupPhase(APlayerController* PlayerController)
{
	if (!PlayerController || FlowPhase != ENightmareFlowPhase::Playing)
	{
		return;
	}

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
	DestroyLiveProjectiles();
	DespawnCompanions();
	ResetSpawnerSessions();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (ANightmarePlayerState* PS = PC->GetPlayerState<ANightmarePlayerState>()) { PS->bEliminated = false; }
		if (APawn* Pawn = PC->GetPawn()) { PC->UnPossess(); Pawn->Destroy(); }
	}
	SetFlowPhase(ENightmareFlowPhase::MainMenu);
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UNightmareOnlineSessionSubsystem* Net = GI->GetSubsystem<UNightmareOnlineSessionSubsystem>())
		{
			Net->LeaveRoom(); // Host destroys the Steam room on return to menu.
		}
	}
}
