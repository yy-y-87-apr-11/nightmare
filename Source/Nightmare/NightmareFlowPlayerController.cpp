// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareFlowPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Kismet/KismetSystemLibrary.h"
#include "NightmareDevCharacter.h"
#include "NightmareFailPopupState.h"
#include "NightmareFailPopupWidget.h"
#include "NightmareFlowGameMode.h"
#include "NightmareGameInstance.h"
#include "NightmareMainMenuWidget.h"
#include "NightmareMultiplayerMenuWidget.h"
#include "NightmareGameState.h"
#include "NightmareOnlineSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "NightmareMatchComponent.h"

ANightmareFlowPlayerController::ANightmareFlowPlayerController()
{
	// UE 5.8 APlayerController does not enable tick; U5–U8 detection and countdown need it.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	bShowMouseCursor = true;
	bMainMenuVisible = false;
	bFailPopupVisible = false;
}

bool ANightmareFlowPlayerController::ShouldEnterFailPopup(ENightmareFlowPhase Phase, ENightmareMatchState MatchState)
{
	return Phase == ENightmareFlowPhase::Playing && MatchState == ENightmareMatchState::Failed;
}

bool ANightmareFlowPlayerController::ShouldEnterWonPopup(ENightmareFlowPhase Phase, ENightmareMatchState MatchState)
{
	return Phase == ENightmareFlowPhase::Playing && MatchState == ENightmareMatchState::Won;
}

void ANightmareFlowPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FailPopupState = NewObject<UNightmareFailPopupState>(this, TEXT("FailPopupState"));

	if (IsLocalController())
	{
		ENightmareFlowPhase Phase = ENightmareFlowPhase::MainMenu;
		if (ANightmareFlowGameMode* FlowGM = GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr)
		{
			Phase = FlowGM->GetFlowPhase();
		}
		else if (const ANightmareGameState* GS = GetWorld() ? GetWorld()->GetGameState<ANightmareGameState>() : nullptr)
		{
			Phase = GS->FlowPhase;
		}
		SyncUiToPhase(Phase);
	}
}

void ANightmareFlowPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsLocalController() && !HasAuthority())
	{
		if (const ANightmareGameState* GS = GetWorld() ? GetWorld()->GetGameState<ANightmareGameState>() : nullptr)
		{
			if (!bHasSyncedPhase || GS->FlowPhase != LastSyncedPhase)
			{
				SyncUiToPhase(GS->FlowPhase);
			}
		}
	}
	if (!bFailPopupVisible)
	{
		TryDetectMatchFailed();
	}

	if (bFailPopupVisible && FailPopupState && FailPopupState->IsOpen())
	{
		if (FailPopupState->TickCountdown(DeltaSeconds))
		{
			HandleReturnToMenuClicked();
			return;
		}

		if (FailPopupWidget)
		{
			FailPopupWidget->RefreshCountdown(FailPopupState->GetDisplayCountdownSeconds());
		}
	}
}

void ANightmareFlowPlayerController::EnsureMainMenuWidget()
{
	if (MainMenuWidget)
	{
		return;
	}

	MainMenuWidget = CreateWidget<UNightmareMainMenuWidget>(this, UNightmareMainMenuWidget::StaticClass());
	if (!MainMenuWidget)
	{
		return;
	}

	MainMenuWidget->OnStartGameClicked.AddDynamic(this, &ANightmareFlowPlayerController::HandleStartGameClicked);
	MainMenuWidget->OnQuitGameClicked.AddDynamic(this, &ANightmareFlowPlayerController::HandleQuitGameClicked);
	MainMenuWidget->OnMultiplayerClicked.AddDynamic(this, &ANightmareFlowPlayerController::HandleMultiplayerClicked);
	MainMenuWidget->OnCompanionCountChanged.AddDynamic(this, &ANightmareFlowPlayerController::HandleCompanionCountChanged);
}

void ANightmareFlowPlayerController::EnsureFailPopupWidget()
{
	if (FailPopupWidget)
	{
		return;
	}

	FailPopupWidget = CreateWidget<UNightmareFailPopupWidget>(this, UNightmareFailPopupWidget::StaticClass());
	if (!FailPopupWidget)
	{
		return;
	}

	FailPopupWidget->OnContinueClicked.AddDynamic(this, &ANightmareFlowPlayerController::HandleContinueClicked);
	FailPopupWidget->OnReturnToMenuClicked.AddDynamic(this, &ANightmareFlowPlayerController::HandleReturnToMenuClicked);
}

void ANightmareFlowPlayerController::SetUiInputMode(bool bUiOnly)
{
	if (bUiOnly)
	{
		FInputModeUIOnly InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;
	}
	else
	{
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		bShowMouseCursor = false;
	}
}

void ANightmareFlowPlayerController::EnterMainMenuState()
{
	EnsureMainMenuWidget();
	if (!MainMenuWidget)
	{
		return;
	}

	if (!MainMenuWidget->IsInViewport())
	{
		MainMenuWidget->AddToViewport(100);
	}
	MainMenuWidget->SetVisibility(ESlateVisibility::Visible);
	bMainMenuVisible = true;
	SetUiInputMode(true);

	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->DisableInput(this);
	}
}

void ANightmareFlowPlayerController::ExitMainMenuState()
{
	if (MainMenuWidget)
	{
		MainMenuWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	bMainMenuVisible = false;
	SetUiInputMode(false);

	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->EnableInput(this);
	}
}

void ANightmareFlowPlayerController::ShowFailPopup()
{
	if (bFailPopupVisible)
	{
		return;
	}

	EnsureFailPopupWidget();
	if (!FailPopupWidget || !FailPopupState)
	{
		return;
	}

	{
		ENightmareFlowPhase Phase = LastSyncedPhase;
		if (const ANightmareFlowGameMode* FlowGM = GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr)
		{
			Phase = FlowGM->GetFlowPhase();
		}
		FailPopupWidget->SetTitleText(FText::FromString(
			Phase == ENightmareFlowPhase::WonPopup ? TEXT("生存成功") : TEXT("體力歸零")));
	}
	FailPopupState->Open();
	FailPopupWidget->RefreshCountdown(FailPopupState->GetDisplayCountdownSeconds());

	if (!FailPopupWidget->IsInViewport())
	{
		FailPopupWidget->AddToViewport(200);
	}
	FailPopupWidget->SetVisibility(ESlateVisibility::Visible);
	bFailPopupVisible = true;
	SetUiInputMode(true);

	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->DisableInput(this);
	}
}

void ANightmareFlowPlayerController::ShowWonPopup()
{
	EnsureFailPopupWidget();
	if (FailPopupWidget)
	{
		FailPopupWidget->SetTitleText(FText::FromString(TEXT("生存成功")));
	}
	ShowFailPopup();
}

void ANightmareFlowPlayerController::HideFailPopup()
{
	if (FailPopupWidget)
	{
		FailPopupWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (FailPopupState)
	{
		FailPopupState->Close();
	}
	bFailPopupVisible = false;
}

void ANightmareFlowPlayerController::ExitFailPopupState()
{
	HideFailPopup();
	if (!bMainMenuVisible)
	{
		SetUiInputMode(false);
		if (APawn* ControlledPawn = GetPawn())
		{
			ControlledPawn->EnableInput(this);
		}
	}
}

bool ANightmareFlowPlayerController::IsFailPopupVisible() const
{
	return bFailPopupVisible;
}

void ANightmareFlowPlayerController::TryDetectMatchFailed()
{
	if (!HasAuthority())
	{
		return; // Host authority: clients never decide fail/win locally.
	}
	const ANightmareFlowGameMode* FlowGM = GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr;
	const ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(GetPawn());
	const UNightmareMatchComponent* Match = DevChar ? DevChar->GetNightmareMatch() : nullptr;
	if (!FlowGM || !Match)
	{
		return;
	}

	if (ANightmareFlowGameMode* MutableGM = GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>())
	{
		if (ShouldEnterFailPopup(FlowGM->GetFlowPhase(), Match->GetMatchState()))
		{
			MutableGM->EnterFailedPopupPhase(this);
		}
		else if (ShouldEnterWonPopup(FlowGM->GetFlowPhase(), Match->GetMatchState()))
		{
			MutableGM->EnterWonPopupPhase(this);
		}
	}
}

void ANightmareFlowPlayerController::HandleStartGameClicked() { ServerRequestStartGameplay(); }

void ANightmareFlowPlayerController::HandleQuitGameClicked()
{
	if (UNightmareGameInstance* GI = GetGameInstance<UNightmareGameInstance>())
	{
		GI->QuitNightmare();
	}
	else
	{
		UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
	}
}

void ANightmareFlowPlayerController::HandleContinueClicked() { ServerRequestRestartRound(); }

void ANightmareFlowPlayerController::HandleReturnToMenuClicked()
{
	if (!HasAuthority())
	{
		// Client leaves the room and returns to its own menu.
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UNightmareOnlineSessionSubsystem* Net = GI->GetSubsystem<UNightmareOnlineSessionSubsystem>())
			{
				Net->LeaveRoom();
			}
		}
		ClientTravel(TEXT("/Game/Map/L_Dev"), ETravelType::TRAVEL_Absolute);
		return;
	}
	ServerRequestReturnToMenu();
}

// --- Host-authority RPCs: only the host's own PC may drive flow. ---
static bool IsHostPlayer(const APlayerController* PC)
{
	// Standalone/listen-server host PC is local on the authority; remote
	// clients' PCs on the server are not local controllers.
	return PC && PC->HasAuthority() && PC->IsLocalController();
}
void ANightmareFlowPlayerController::ServerRequestStartGameplay_Implementation()
{
	if (!IsHostPlayer(this)) { return; }
	if (ANightmareFlowGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr)
	{
		GM->StartGameplay(this);
	}
}
void ANightmareFlowPlayerController::ServerRequestRestartRound_Implementation()
{
	if (!IsHostPlayer(this)) { return; }
	if (ANightmareFlowGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr)
	{
		GM->RestartRound(this);
	}
}
void ANightmareFlowPlayerController::ServerRequestReturnToMenu_Implementation()
{
	if (!IsHostPlayer(this)) { return; }
	if (ANightmareFlowGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr)
	{
		GM->ReturnToMainMenu(this);
	}
}
void ANightmareFlowPlayerController::ClientSyncFlowPhase_Implementation(ENightmareFlowPhase Phase)
{
	SyncUiToPhase(Phase);
}
void ANightmareFlowPlayerController::ClientEnterSpectator_Implementation()
{
	bSpectating = true;
	HideFailPopup();
	if (MainMenuWidget) { MainMenuWidget->SetVisibility(ESlateVisibility::Collapsed); }
	bMainMenuVisible = false;
	SetUiInputMode(false);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(9101, 6.0f, FColor::Cyan,
			TEXT("體力歸零：觀察者模式（WASD 飛行、Space 上升、Ctrl 下降）"));
	}
}
void ANightmareFlowPlayerController::SyncUiToPhase(ENightmareFlowPhase Phase)
{
	LastSyncedPhase = Phase;
	bHasSyncedPhase = true;
	if (!IsLocalController()) { return; }
	switch (Phase)
	{
	case ENightmareFlowPhase::MainMenu:
		bSpectating = false;
		HideFailPopup();
		EnterMainMenuState();
		break;
	case ENightmareFlowPhase::Playing:
		bSpectating = false;
		HideFailPopup();
		ExitMainMenuState();
		if (MultiplayerWidget) { MultiplayerWidget->SetVisibility(ESlateVisibility::Collapsed); }
		break;
	case ENightmareFlowPhase::FailedPopup:
	case ENightmareFlowPhase::WonPopup:
		ShowFailPopup();
		break;
	}
}
void ANightmareFlowPlayerController::EnsureMultiplayerWidget()
{
	if (MultiplayerWidget) { return; }
	MultiplayerWidget = CreateWidget<UNightmareMultiplayerMenuWidget>(this, UNightmareMultiplayerMenuWidget::StaticClass());
	if (MultiplayerWidget)
	{
		MultiplayerWidget->OnBackClicked.AddDynamic(this, &ANightmareFlowPlayerController::HandleMultiplayerBackClicked);
	}
}
void ANightmareFlowPlayerController::HandleMultiplayerClicked()
{
	EnsureMultiplayerWidget();
	if (!MultiplayerWidget) { return; }
	if (MainMenuWidget) { MainMenuWidget->SetVisibility(ESlateVisibility::Collapsed); }
	if (!MultiplayerWidget->IsInViewport()) { MultiplayerWidget->AddToViewport(110); }
	MultiplayerWidget->SetVisibility(ESlateVisibility::Visible);
	MultiplayerWidget->RefreshRooms();
	SetUiInputMode(true);
}
void ANightmareFlowPlayerController::HandleMultiplayerBackClicked()
{
	if (MultiplayerWidget) { MultiplayerWidget->SetVisibility(ESlateVisibility::Collapsed); }
	EnterMainMenuState();
}

void ANightmareFlowPlayerController::HandleCompanionCountChanged(int32 Count)
{
	// Host setting: applies on the authority; team cap enforced at spawn
	// (players + NPC <= 4, humans joining later despawn their slot's NPC).
	if (ANightmareFlowGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>() : nullptr)
	{
		GM->SetCompanionCount(Count);
	}
}
