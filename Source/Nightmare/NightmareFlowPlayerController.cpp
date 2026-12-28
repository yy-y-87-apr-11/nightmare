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
#include "NightmareSpectatorHudWidget.h"
#include "NightmareHudWidget.h"
#include "NightmareHudLayout.h"
#include "NightmareInventoryComponent.h"
#include "NightmareCompanionActor.h"
#include "EngineUtils.h"
#include "NightmareGameState.h"
#include "NightmareOnlineSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "NightmareMatchComponent.h"
#include "NightmareStaminaComponent.h"
#include "NightmareRoundTypes.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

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
	if (IsLocalController() && bMainMenuVisible && MainMenuWidget && GetWorld()
		// Capture harness injects a fake host-lobby state; do not
		// overwrite it with the standalone (no-session) values.
		&& FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_LOBBY_CODE")) != TEXT("1"))
	{
		const ANightmareGameState* GS = GetWorld()->GetGameState<ANightmareGameState>();
		const int32 Humans = GS ? GS->HumanPlayerCount : 1;
		FString LobbyText;
		if (GetWorld()->GetNetMode() == NM_Client)
		{
			LobbyText = FString::Printf(TEXT("已加入房間，等待房主開始（真人 %d/4）"), Humans);
		}
		else if (GetWorld()->GetNetMode() == NM_ListenServer)
		{
			LobbyText = FString::Printf(TEXT("房間真人 %d/4 — 按「開始遊戲」全員進入"), Humans);
		}
		MainMenuWidget->SetLobbyStatusText(LobbyText);
		// Host waits on this menu after hosting; surface the room
		// code + copy button here so copying needs no page switch.
		FString LobbyCode;
		if (GetWorld()->GetNetMode() == NM_ListenServer)
		{
			if (UGameInstance* GI = GetWorld()->GetGameInstance())
			{
				if (UNightmareOnlineSessionSubsystem* Net =
					GI->GetSubsystem<UNightmareOnlineSessionSubsystem>())
				{
					if (Net->IsInSession())
					{
						LobbyCode = Net->GetRoomCode();
					}
				}
			}
		}
		MainMenuWidget->SetLobbyRoomCode(LobbyCode);
	}
	if (!bFailPopupVisible)
	{
		TryDetectMatchFailed();
	}
	if (bSpectating)
	{
		RefreshSpectatorHud();
		RefreshSpectatorStatusHud();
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
	if (!IsLocalController())
	{
		return; // remote PCs on the host have no local UI to build
	}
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
	// Menu backdrop camera (PIE 2026-12-25: menu showed spawn floor).
	// Scenic street view toward Hotel facade, not pawn spawn camera.
	if (GetWorld())
	{
		if (!MenuCamera)
		{
			FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			MenuCamera = GetWorld()->SpawnActor<ACameraActor>(FVector(900.0f,-1750.0f,420.0f), FRotator(-8.0f,118.0f,0.0f), P);
			if (MenuCamera && MenuCamera->GetCameraComponent()) MenuCamera->GetCameraComponent()->SetFieldOfView(55.0f);
		}
		if (MenuCamera) SetViewTargetWithBlend(MenuCamera, 0.0f);
	}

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
		SetViewTargetWithBlend(ControlledPawn, 0.0f);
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
		// Outcome must be unmistakable: time-up win vs stamina-zero loss.
		// Structured settlement lines: headline / subtitle / stats.
		FString Title = Phase == ENightmareFlowPhase::WonPopup
			? TEXT("生存成功！\n時間到 — 你撐滿了 300 秒")
			: TEXT("生存失敗\n體力歸零");
		// Settlement grade/stats snapshot (replicated; set by the GameMode
		// before the popup phase sync on the host).
		if (const ANightmareGameState* GS = GetWorld() ? GetWorld()->GetGameState<ANightmareGameState>() : nullptr)
		{
			if (GS->bSettlementFinal)
			{
				Title += FString::Printf(
					TEXT("\n評級 %s（%.0f 分）\n擊殺 %d　撿物 %d　存活隊友 %d/%d"),
					NightmareRound::GradeName(GS->SettlementGrade), GS->SettlementScore,
					GS->RoundKills, GS->RoundPickupsCollected,
					GS->SettlementAliveTeammates, GS->SettlementTotalTeammates);
			}
		}
		FailPopupWidget->SetTitleText(FText::FromString(Title));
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
		FailPopupWidget->SetTitleText(FText::FromString(TEXT("生存成功！\n時間到 — 你撐滿了 300 秒")));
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
	const UNightmareStaminaComponent* Stamina = DevChar ? DevChar->GetNightmareStamina() : nullptr;
	if (!FlowGM || !DevChar)
	{
		return;
	}
	// Depleted stamina no longer fails the round from here
	// (2026-12-27): a dead player spectates while any teammate
	// (human or AI companion) lives, and only the GameMode tick
	// knows the whole team. It eliminates this player or settles
	// the wipe on its next tick. This stays only as the alive-at-
	// time-up win fast path; the GameMode check covers spectators.
	(void)Stamina;
	const ENightmareMatchState MatchState = Match ? Match->GetMatchState() : ENightmareMatchState::Playing;

	if (ANightmareFlowGameMode* MutableGM = GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>())
	{
		if (ShouldEnterWonPopup(FlowGM->GetFlowPhase(), MatchState)
			&& MutableGM->GetRoundElapsedSeconds() >= NightmareRound::SurviveDurationSeconds)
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
void ANightmareFlowPlayerController::ClientShowRoundAnnouncement_Implementation(
	const FString& Text, const FString& Subtitle, FLinearColor Color,
	ENightmareRoundCue Cue, bool bPlayCue)
{
	if (!IsLocalController())
	{
		return;
	}
	if (!Text.IsEmpty())
	{
		if (bSpectating)
		{
			ShowSpectatorAnnouncement(Text, Subtitle, Color);
		}
		else if (ANightmareDevCharacter* DevChar = Cast<ANightmareDevCharacter>(GetPawn()))
		{
			DevChar->ShowHudAnnouncement(Text, Subtitle, Color);
		}
		else if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(9102, 4.5f, Color.ToFColor(true),
				Subtitle.IsEmpty() ? Text : FString::Printf(TEXT("%s\n%s"), *Text, *Subtitle));
		}
	}
	if (bPlayCue)
	{
		UNightmareSfxSubsystem::PlayRoundCue(this, Cue);
	}
	UE_LOG(LogTemp, Display, TEXT("ROUND announcement title=%s subtitle=%s cue=%d"), *Text, *Subtitle, bPlayCue ? 1 : 0);
}
void ANightmareFlowPlayerController::ClientEnterSpectator_Implementation()
{
	bSpectating = true;
	HideFailPopup();
	if (MainMenuWidget) { MainMenuWidget->SetVisibility(ESlateVisibility::Collapsed); }
	bMainMenuVisible = false;
	SetUiInputMode(false);
	EnsureSpectatorHudWidget();
	if (SpectatorHudWidget)
	{
		if (!SpectatorHudWidget->IsInViewport())
		{
			SpectatorHudWidget->AddToViewport(90);
		}
		SpectatorHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	EnsureSpectatorStatusHudWidget();
	RefreshSpectatorHud();
	RefreshSpectatorStatusHud();
	UE_LOG(LogTemp, Display, TEXT("SPECTATOR hud shown"));
}

void ANightmareFlowPlayerController::EnsureSpectatorHudWidget()
{
	if (!SpectatorHudWidget && IsLocalController())
	{
		SpectatorHudWidget = CreateWidget<UNightmareSpectatorHudWidget>(
			this, UNightmareSpectatorHudWidget::StaticClass());
	}
}

void ANightmareFlowPlayerController::HideSpectatorHud()
{
	if (SpectatorHudWidget)
	{
		SpectatorHudWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (SpectatorStatusHudWidget)
	{
		SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

bool ANightmareFlowPlayerController::IsSpectatorHudVisible() const
{
	return SpectatorHudWidget && SpectatorHudWidget->IsInViewport()
		&& SpectatorHudWidget->GetVisibility() != ESlateVisibility::Collapsed;
}

void ANightmareFlowPlayerController::RefreshSpectatorHud()
{
	if (!SpectatorHudWidget || !IsLocalController() || !GetWorld())
	{
		return;
	}
	// Living teammates from this client's view: AI companions plus
	// other humans still in a survivor pawn.
	int32 AliveTeammates = 0;
	for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsHumanControlled()
			&& !(It->GetStamina() && It->GetStamina()->IsDepleted()))
		{
			++AliveTeammates;
		}
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Other = It->Get();
		if (Other && Other != this && Cast<ANightmareDevCharacter>(Other->GetPawn()))
		{
			++AliveTeammates;
		}
	}
	float Elapsed = 0.0f;
	if (const ANightmareGameState* GS = GetWorld()->GetGameState<ANightmareGameState>())
	{
		Elapsed = GS->ElapsedSeconds;
	}
	else if (const ANightmareFlowGameMode* GM = GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>())
	{
		Elapsed = GM->GetRoundElapsedSeconds();
	}
	SpectatorHudWidget->SetStatusText(FString::Printf(
		TEXT("隊友存活 %d | 剩餘 %s"), AliveTeammates,
		*NightmareRound::FormatCountdown(Elapsed)));
}
void ANightmareFlowPlayerController::EnsureSpectatorStatusHudWidget()
{
	if (!SpectatorStatusHudWidget && IsLocalController())
	{
		SpectatorStatusHudWidget = CreateWidget<UNightmareHudWidget>(
			this, UNightmareHudWidget::StaticClass());
		if (SpectatorStatusHudWidget)
		{
			SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			SpectatorStatusHudWidget->AddToViewport(50);
		}
	}
}

bool ANightmareFlowPlayerController::IsSpectatorStatusHudVisible() const
{
	return SpectatorStatusHudWidget && SpectatorStatusHudWidget->IsInViewport()
		&& SpectatorStatusHudWidget->GetVisibility() != ESlateVisibility::Collapsed;
}

void ANightmareFlowPlayerController::ShowSpectatorToast(const FString& Text, const FLinearColor& Color)
{
	if (!IsLocalController())
	{
		return;
	}
	EnsureSpectatorStatusHudWidget();
	if (SpectatorStatusHudWidget)
	{
		SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		SpectatorStatusHudWidget->ShowToast(Text, Color);
	}
	UE_LOG(LogTemp, Display, TEXT("SPECTATORTOAST %s"), *Text);
}

void ANightmareFlowPlayerController::ShowSpectatorAnnouncement(
	const FString& Title, const FString& Subtitle, const FLinearColor& Color)
{
	if (!IsLocalController())
	{
		return;
	}
	EnsureSpectatorStatusHudWidget();
	if (SpectatorStatusHudWidget)
	{
		SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		SpectatorStatusHudWidget->ShowAnnouncement(Title, Subtitle, Color);
	}
	UE_LOG(LogTemp, Display, TEXT("SPECTATORANNOUNCE %s | %s"), *Title, *Subtitle);
}

void ANightmareFlowPlayerController::RefreshSpectatorStatusHud()
{
	if (!bSpectating || !IsLocalController() || !GetWorld())
	{
		return;
	}
	EnsureSpectatorStatusHudWidget();
	if (!SpectatorStatusHudWidget)
	{
		return;
	}
	// Same HUD the survivor sees, minus the dead player's own ledger:
	// teammate bars, round clock/phase, toasts and announcements stay
	// live so spectating keeps participating (user PIE 2026-12-27).
	FNightmareHudBuildInput Input;
	Input.bSpectatorMode = true;
	Input.StaminaCurrent = 0.0f;
	Input.StaminaMax = 200.0f;
	Input.RoundDurationSeconds = NightmareRound::SurviveDurationSeconds;
	if (const ANightmareFlowGameMode* FlowGM = GetWorld()->GetAuthGameMode<ANightmareFlowGameMode>())
	{
		Input.RoundElapsedSeconds = FlowGM->GetRoundElapsedSeconds();
		Input.RoundPhase = FlowGM->GetRoundPhase();
		Input.bRoundClockActive = FlowGM->IsGameplayActive();
	}
	else if (const ANightmareGameState* GS = GetWorld()->GetGameState<ANightmareGameState>())
	{
		Input.RoundElapsedSeconds = GS->ElapsedSeconds;
		if (GS->SurviveDurationSeconds > 0.0f)
		{
			Input.RoundDurationSeconds = GS->SurviveDurationSeconds;
		}
		Input.RoundPhase = GS->RoundPhase;
		Input.bRoundClockActive = GS->FlowPhase == ENightmareFlowPhase::Playing;
	}
	auto AddRow = [&Input](const FString& Name, const UNightmareStaminaComponent* MateStamina,
		const UNightmareInventoryComponent* MateInv)
	{
		FNightmareHudTeammate Row;
		Row.Name = Name;
		Row.StaminaRatio = (MateStamina && MateStamina->GetMaxStamina() > 0.0f)
			? MateStamina->GetCurrentStamina() / MateStamina->GetMaxStamina() : 0.0f;
		Row.bAlive = Row.StaminaRatio > 0.0f;
		if (MateInv)
		{
			for (int32 Slot = 0; Slot < MateInv->GetSlotCount(); ++Slot)
			{
				if (MateInv->GetSlotItem(Slot))
				{
					++Row.ItemCount;
				}
			}
		}
		Input.Teammates.Add(Row);
	};
	TArray<ANightmareCompanionActor*> Companions;
	for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsHumanControlled())
		{
			Companions.Add(*It);
		}
	}
	Companions.Sort([](const ANightmareCompanionActor& A, const ANightmareCompanionActor& B)
	{
		return A.GetSlotIndex() < B.GetSlotIndex();
	});
	for (ANightmareCompanionActor* Companion : Companions)
	{
		AddRow(FString::Printf(TEXT("隊友 %d"), Companion->GetSlotIndex()),
			Companion->GetStamina(), Companion->GetInventory());
	}
	// Human teammates still in a survivor pawn get rows too.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Other = It->Get();
		if (Other && Other != this)
		{
			if (ANightmareDevCharacter* Mate = Cast<ANightmareDevCharacter>(Other->GetPawn()))
			{
				AddRow(TEXT("隊友"), Mate->GetNightmareStamina(), Mate->GetInventory());
			}
		}
	}
	SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	SpectatorStatusHudWidget->ApplySnapshot(UNightmareHudLayout::BuildSnapshot(Input));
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
		HideSpectatorHud();
		HideFailPopup();
		EnterMainMenuState();
		break;
	case ENightmareFlowPhase::Playing:
		bSpectating = false;
		HideSpectatorHud();
		HideFailPopup();
		ExitMainMenuState();
		if (MultiplayerWidget) { MultiplayerWidget->SetVisibility(ESlateVisibility::Collapsed); }
		break;
	case ENightmareFlowPhase::FailedPopup:
	case ENightmareFlowPhase::WonPopup:
		HideSpectatorHud();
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
