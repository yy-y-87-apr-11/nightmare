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
#include "NightmarePauseMenuWidget.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "NightmareSpectatorHudWidget.h"
#include "NightmareSpectatorPawn.h"
#include "NightmareHudWidget.h"
#include "NightmareHudLayout.h"
#include "NightmareInventoryComponent.h"
#include "NightmareCompanionActor.h"
#include "EngineUtils.h"
#include "NightmareGameState.h"
#include "NightmareOnlineSessionSubsystem.h"
#include "NightmarePerfSubsystem.h"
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

	// ESC menu: available while playing and while spectating (dead
	// players were trapped with no exit, friend feedback 2026-12-28).
	// Poll only while closed; while open the widget owns ESC so one
	// press cannot both open and close.
	if (IsLocalController() && !bPauseMenuVisible && !bMainMenuVisible
		&& !bFailPopupVisible && LastSyncedPhase == ENightmareFlowPhase::Playing
		&& WasInputKeyJustPressed(EKeys::Escape))
	{
		OpenPauseMenu();
	}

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
		if (LobbyText.IsEmpty())
		{
			if (UNightmareGameInstance* GI = GetGameInstance<UNightmareGameInstance>())
			{
				LobbyText = GI->PendingMenuNotice;
			}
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
	if (IsLocalController() && LastSyncedPhase == ENightmareFlowPhase::Playing)
	{
		ReconcileSpectatorHudState();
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
	// PERFCAP settlement sample must outlive the 10s auto-return
	// or the second sample phase measures the main menu instead.
	if (FPlatformMisc::GetEnvironmentVariable(
			TEXT("NIGHTMARE_CAPTURE_PERF_SETTLEMENT")) == TEXT("1"))
	{
		FailPopupState->SetCountdownDurationSeconds(3600.0f);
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

	// Settlement downscale (local client only): the dimmed
	// late-phase world behind the panel no longer renders at full
	// rate. HideFailPopup restores exact values on every exit path
	// (continue / return to menu / phase sync).
	if (IsLocalController())
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UNightmarePerfSubsystem* Perf =
				GI->GetSubsystem<UNightmarePerfSubsystem>())
			{
				Perf->SetSettlementDownscale(true, GetWorld());
			}
		}
	}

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
	// Idempotent: restores settlement-downscale values/components
	// on every exit path, no-op when settlement was never shown.
	if (IsLocalController())
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UNightmarePerfSubsystem* Perf =
				GI->GetSubsystem<UNightmarePerfSubsystem>())
			{
				Perf->SetSettlementDownscale(false, GetWorld());
			}
		}
	}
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
	// Death fall locked move/look input on this client; the
	// observer must get both back (server clears its own PC).
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	HideFailPopup();
	if (MainMenuWidget) { MainMenuWidget->SetVisibility(ESlateVisibility::Collapsed); }
	bMainMenuVisible = false;
	SetUiInputMode(false);
	EnsureSpectatorHudWidget();
	if (SpectatorHudWidget)
	{
		// Every entry into observer (first death, possessed enemy
		// death, possessed companion body death) starts from the
		// plain grab/possess/break menu: no stale 控制中 title,
		// possessed detail, channel or sign feedback (PIE
		// 2026-12-30 HUD state bug).
		SpectatorHudWidget->ResetObserverState();
		if (!SpectatorHudWidget->IsInViewport())
		{
			SpectatorHudWidget->AddToViewport(90);
		}
		SpectatorHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	EnsureSpectatorStatusHudWidget();
	if (SpectatorStatusHudWidget)
	{
		SpectatorStatusHudWidget->SetPossessionVeinsVisible(false);
	}
	RefreshSpectatorHud();
	RefreshSpectatorStatusHud();
	UE_LOG(LogTemp, Display, TEXT("SPECTATOR hud shown title=%s signs=%d"),
		SpectatorHudWidget ? *SpectatorHudWidget->GetTitleTextForHud() : TEXT("-"),
		(SpectatorHudWidget && SpectatorHudWidget->AreSignsVisibleForHud()) ? 1 : 0);
}

void ANightmareFlowPlayerController::ClientEnterPossessedBody_Implementation()
{
	if (!IsLocalController()) { return; }
	// Still eliminated/spectating underneath, but the borrowed
	// body owns the full player HUD. Only the top 控制中 banner
	// (same as possessed enemy) stays over it; signs/markers hide
	// via possession state (PIE 2026-12-30).
	bSpectating = true;
	EnsureSpectatorHudWidget();
	if (SpectatorHudWidget)
	{
		SpectatorHudWidget->ResetObserverState();
		SpectatorHudWidget->SetPossessionState(true, TEXT("隊友"));
		if (!SpectatorHudWidget->IsInViewport())
		{
			SpectatorHudWidget->AddToViewport(90);
		}
		SpectatorHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (SpectatorStatusHudWidget)
	{
		SpectatorStatusHudWidget->SetPossessionVeinsVisible(false);
		SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetUiInputMode(false);
	UE_LOG(LogTemp, Display, TEXT("SPECTATOR possessed body hud (title only, body HUD owns screen)"));
}

void ANightmareFlowPlayerController::ReconcileSpectatorHudState()
{
	if (!IsLocalController()) { return; }
	APawn* CurrentPawn = GetPawn();
	const bool bInSpectatorPawn = Cast<ANightmareSpectatorPawn>(CurrentPawn) != nullptr;
	const ANightmareDevCharacter* Body = Cast<ANightmareDevCharacter>(CurrentPawn);
	const bool bInPossessedBody = Body && Body->IsPossessedBody();
	if (bInSpectatorPawn || bInPossessedBody)
	{
		if (!bSpectating)
		{
			// Pawn truth wins over a lost/stale flag (e.g. phase
			// sync cleared it): re-enter observer HUD cleanly.
			ClientEnterSpectator_Implementation();
			return;
		}
		RefreshSpectatorHud();
		RefreshSpectatorStatusHud();
		return;
	}
	if (bSpectating && Body)
	{
		// Living survivor again (round restart / respawn): observer
		// HUD must not linger over the player HUD.
		bSpectating = false;
		if (SpectatorHudWidget) { SpectatorHudWidget->ResetObserverState(); }
		HideSpectatorHud();
	}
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

bool ANightmareFlowPlayerController::IsPossessionHudShown() const
{
	return SpectatorHudWidget && SpectatorHudWidget->IsPossessionHudShown();
}

FString ANightmareFlowPlayerController::GetSpectatorTitleForHud() const
{
	return SpectatorHudWidget ? SpectatorHudWidget->GetTitleTextForHud() : FString();
}

FString ANightmareFlowPlayerController::GetSpectatorStatusForHud() const
{
	return SpectatorHudWidget ? SpectatorHudWidget->GetStatusTextForHud() : FString();
}

bool ANightmareFlowPlayerController::AreObserverSignsVisible() const
{
	return IsSpectatorHudVisible() && SpectatorHudWidget
		&& SpectatorHudWidget->AreSignsVisibleForHud();
}

bool ANightmareFlowPlayerController::IsPossessionVeinsVisible() const
{
	if (const ANightmareDevCharacter* Body = Cast<ANightmareDevCharacter>(GetPawn()))
	{
		if (Body->IsPossessedBody()) { return Body->IsPossessionVeinsVisible(); }
	}
	return SpectatorStatusHudWidget
		&& SpectatorStatusHudWidget->IsInViewport()
		&& SpectatorStatusHudWidget->GetVisibility() != ESlateVisibility::Collapsed
		&& SpectatorStatusHudWidget->IsPossessionVeinsVisible();
}

int32 ANightmareFlowPlayerController::GetSpectatorMarkerCount() const
{
	return SpectatorHudWidget ? SpectatorHudWidget->GetVisibleMarkerCount() : 0;
}

bool ANightmareFlowPlayerController::TestObserverSignStates()
{
	if (!SpectatorHudWidget) { return false; }
	// Dim: nothing in range.
	SpectatorHudWidget->SetSignAvailability(false, false);
	SpectatorHudWidget->SetGrabFeedback(false, 0.0f, 0.0f, false);
	SpectatorHudWidget->SetPunchFeedback(0, false);
	const bool bDim = SpectatorHudWidget->GetGrabSignState() == 0
		&& SpectatorHudWidget->GetPossessSignState() == 0
		&& SpectatorHudWidget->GetBreakSignState() == 0
		&& SpectatorHudWidget->GetHandPoseForHud(false) == 0
		&& SpectatorHudWidget->GetHandPoseForHud(true) == 0;
	// Lit: grab + break targets in range.
	SpectatorHudWidget->SetSignAvailability(true, true);
	const bool bLit = SpectatorHudWidget->GetGrabSignState() == 1
		&& SpectatorHudWidget->GetBreakSignState() == 1;
	// Active: grabbing + channeling possess + punch landed.
	SpectatorHudWidget->SetGrabFeedback(true, 0.5f, 0.8f, true);
	SpectatorHudWidget->SetPunchFeedback(0, false);
	const bool bCurl = SpectatorHudWidget->GetHandPoseForHud(false) == 1
		&& SpectatorHudWidget->GetHandPoseForHud(true) == 1;
	SpectatorHudWidget->SetPunchFeedback(2, true);
	const bool bActive = SpectatorHudWidget->GetGrabSignState() == 2
		&& SpectatorHudWidget->GetPossessSignState() == 2
		&& SpectatorHudWidget->GetBreakSignState() == 2
		&& bCurl
		&& SpectatorHudWidget->GetHandPoseForHud(false) == 2
		&& SpectatorHudWidget->GetHandPoseForHud(true) == 2;
	UE_LOG(LogTemp, Display,
		TEXT("OBSERVER_ACCEPT sign_states dim=%d lit=%d active=%d hand_curl=%d hand_fist=%d"),
		bDim ? 1 : 0, bLit ? 1 : 0, bActive ? 1 : 0, bCurl ? 1 : 0,
		SpectatorHudWidget->GetHandPoseForHud(false) == 2 ? 1 : 0);
	// Restore live state next RefreshSpectatorHud tick.
	SpectatorHudWidget->SetGrabFeedback(false, 0.0f, 0.0f, false);
	SpectatorHudWidget->SetPunchFeedback(0, false);
	SpectatorHudWidget->SetSignAvailability(false, false);
	return bDim && bLit && bActive;
}

void ANightmareFlowPlayerController::ApplyObserverSignCaptureState(const FString& State)
{
	if (!SpectatorHudWidget) { return; }
	if (State == TEXT("lit"))
	{
		SpectatorHudWidget->SetSignAvailability(true, true);
		SpectatorHudWidget->SetGrabFeedback(false, 0.0f, 0.0f, false);
		SpectatorHudWidget->SetPunchFeedback(0, false);
	}
	else if (State == TEXT("grab"))
	{
		SpectatorHudWidget->SetSignAvailability(false, false);
		SpectatorHudWidget->SetGrabFeedback(true, 0.0f, 0.8f, true);
		SpectatorHudWidget->SetPunchFeedback(0, false);
	}
	else if (State == TEXT("possess"))
	{
		SpectatorHudWidget->SetSignAvailability(false, false);
		SpectatorHudWidget->SetGrabFeedback(true, 0.52f, 0.8f, true);
		SpectatorHudWidget->SetPunchFeedback(0, false);
	}
	else if (State == TEXT("punch"))
	{
		SpectatorHudWidget->SetSignAvailability(false, true);
		SpectatorHudWidget->SetGrabFeedback(false, 0.0f, 0.0f, false);
		SpectatorHudWidget->SetPunchFeedback(2, true);
	}
	else if (State == TEXT("leap"))
	{
		SpectatorHudWidget->SetPossessionState(true,
			TEXT("敵人 | 體力 350/350 | x0"), true);
		SpectatorHudWidget->SetLeapFeedback(true, 0.65f, 0.0f, 1275.0f);
		SpectatorHudWidget->SetGrabFeedback(false, 0.0f, 0.0f, false);
		SpectatorHudWidget->SetPunchFeedback(0, false);
	}
	else if (State == TEXT("active"))
	{
		SpectatorHudWidget->SetSignAvailability(false, false);
		SpectatorHudWidget->SetGrabFeedback(true, 0.52f, 0.8f, true);
		SpectatorHudWidget->SetPunchFeedback(2, true);
	}
	else
	{
		SpectatorHudWidget->SetSignAvailability(false, false);
		SpectatorHudWidget->SetGrabFeedback(false, 0.0f, 0.0f, false);
		SpectatorHudWidget->SetPunchFeedback(0, false);
	}
	UE_LOG(LogTemp, Display, TEXT("OBSERVER_SIGN_CAPTURE state=%s grab=%d possess=%d break=%d"),
		*State, SpectatorHudWidget->GetGrabSignState(),
		SpectatorHudWidget->GetPossessSignState(),
		SpectatorHudWidget->GetBreakSignState());
}

void ANightmareFlowPlayerController::RefreshSpectatorHud()
{
	if (!SpectatorHudWidget || !IsLocalController() || !GetWorld())
	{
		return;
	}
	// Possessing an NPC companion = full player body with its own
	// complete HUD (+ red veins); only the top 控制中 banner stays
	// (same as possessed enemy), signs/markers hide until the
	// borrowed body dies (PIE 2026-12-30).
	if (const ANightmareDevCharacter* Body = Cast<ANightmareDevCharacter>(GetPawn()))
	{
		if (Body->IsPossessedBody())
		{
			// Title only: the body HUD already shows stamina etc.,
			// no duplicate detail line (PIE 2026-12-30).
			SpectatorHudWidget->SetPossessionState(true, FString());
			if (!SpectatorHudWidget->IsInViewport())
			{
				SpectatorHudWidget->AddToViewport(90);
			}
			SpectatorHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (SpectatorStatusHudWidget)
			{
				SpectatorStatusHudWidget->SetPossessionVeinsVisible(false);
				SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::Collapsed);
			}
			return;
		}
	}
	// PIE 2026-12-30: after enemy possession ended back in observer
	// mode the HUD stayed gone. Never trust a stale viewport state:
	// re-add both observer widgets whenever spectating refreshes.
	if (!SpectatorHudWidget->IsInViewport())
	{
		SpectatorHudWidget->AddToViewport(90);
	}
	SpectatorHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	const FString SignCaptureState =
		FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_SIGN_STATE"));
	if (!SignCaptureState.IsEmpty())
	{
		ApplyObserverSignCaptureState(SignCaptureState);
	}
	// Observer title only; teammate count / countdown detail line
	// removed as redundant with clock + teammate list (PIE 2026-12-31).
	SpectatorHudWidget->SetStatusText(FString());
	// Possession HUD swap (PIE 2026-12-29).
	if (SignCaptureState == TEXT("leap"))
	{
		// Capture staging owns the possession banner + leap bar.
	}
	else if (const ANightmareSpectatorPawn* Spec = Cast<ANightmareSpectatorPawn>(GetPawn()))
	{
		if (Spec->IsPossessingForHud())
		{
			const bool bEnemy = Spec->GetPossessedKindForHud()
				== NightmareObserver::ETargetKind::Enemy;
			// Detail line carries state only; controls are taught
			// by the HUD itself, no WASD/觸碰物品 text (2026-12-30).
			SpectatorHudWidget->SetPossessionState(true, bEnemy
				? FString::Printf(
					TEXT("敵人 | 體力 %.0f/%.0f | x%d"),
					Spec->GetPossessedHealthForHud(),
					Spec->GetPossessedMaxHealthForHud(),
					Spec->GetPossessedStacksForHud())
				: FString(), // ally: title only, body HUD shows state
				// Possessed enemy keeps survivor markers up so the
				// players can be found at all (PIE 2026-12-30).
				bEnemy);
		}
		else
		{
			SpectatorHudWidget->SetPossessionState(false, FString());
		}
		if (SignCaptureState.IsEmpty())
		{
			SpectatorHudWidget->SetGrabFeedback(
				Spec->IsGrabbingForHud(), Spec->GetPossessChannel01ForHud(),
				Spec->GetHoldRemaining01ForHud(), Spec->CanPossessHeldForHud());
			SpectatorHudWidget->SetPunchFeedback(
				Spec->GetPunchHitsForHud(), Spec->IsPunchFeedbackActiveForHud());
			SpectatorHudWidget->SetSignAvailability(
				Spec->IsGrabAvailableForHud(), Spec->IsPunchAvailableForHud());
			SpectatorHudWidget->SetLeapFeedback(
				Spec->IsPossessedSpecialForHud(), Spec->GetLeapChargeForHud(),
				Spec->GetLeapCooldownForHud(), Spec->GetLeapPreviewCmForHud());
		}
	}
	else if (SpectatorHudWidget->IsPossessionHudShown())
	{
		// Pawn is neither spectator nor possessed body (transition
		// frame): never leave the 控制中 banner behind.
		SpectatorHudWidget->ResetObserverState();
	}
	SpectatorHudWidget->UpdateAllyMarkers(SpectatorHudWidget->GetCachedGeometry().GetLocalSize());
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
	// Possessed companion body has its own full HUD; the spectator
	// status HUD must stay collapsed instead of re-showing itself
	// every tick after RefreshSpectatorHud hid it (duplicate
	// clock/teammate rows, stale state on body death).
	if (const ANightmareDevCharacter* Body = Cast<ANightmareDevCharacter>(GetPawn()))
	{
		if (Body->IsPossessedBody())
		{
			if (SpectatorStatusHudWidget)
			{
				SpectatorStatusHudWidget->SetPossessionVeinsVisible(false);
				SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::Collapsed);
			}
			return;
		}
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
	if (!SpectatorStatusHudWidget->IsInViewport())
	{
		SpectatorStatusHudWidget->AddToViewport(50);
	}
	SpectatorStatusHudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	// Blood veins while controlling an enemy too (PIE 2026-12-30:
	// companion body had them, enemy drive did not). Same remix
	// patches on the spectator status HUD; off again in observer.
	const ANightmareSpectatorPawn* Spec = Cast<ANightmareSpectatorPawn>(GetPawn());
	const bool bEnemyPossessed = Spec && Spec->IsPossessingForHud()
		&& Spec->GetPossessedKindForHud() == NightmareObserver::ETargetKind::Enemy;
	SpectatorStatusHudWidget->SetPossessionVeinsVisible(bEnemyPossessed);
	SpectatorStatusHudWidget->ApplySnapshot(UNightmareHudLayout::BuildSnapshot(Input));
}

void ANightmareFlowPlayerController::SyncUiToPhase(ENightmareFlowPhase Phase)
{
	LastSyncedPhase = Phase;
	bHasSyncedPhase = true;
	if (!IsLocalController()) { return; }
	if (Phase != ENightmareFlowPhase::Playing)
	{
		ClosePauseMenu();
	}
	switch (Phase)
	{
	case ENightmareFlowPhase::MainMenu:
		bSpectating = false;
		HideSpectatorHud();
		HideFailPopup();
		EnterMainMenuState();
		break;
	case ENightmareFlowPhase::Playing:
	{
		// A phase re-sync mid-round must not clear spectating while
		// the pawn is still the observer / a possessed body: that
		// froze the HUD in whatever state it last showed.
		const bool bObserverPawn = Cast<ANightmareSpectatorPawn>(GetPawn()) != nullptr
			|| (Cast<ANightmareDevCharacter>(GetPawn())
				&& Cast<ANightmareDevCharacter>(GetPawn())->IsPossessedBody());
		if (!bObserverPawn)
		{
			bSpectating = false;
			if (SpectatorHudWidget) { SpectatorHudWidget->ResetObserverState(); }
			HideSpectatorHud();
		}
		HideFailPopup();
		ExitMainMenuState();
	}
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

// --- ESC menu + proper leave (user 2026-12-28) ---
void ANightmareFlowPlayerController::EnsurePauseMenuWidget()
{
	if (PauseMenuWidget || !IsLocalController()) { return; }
	PauseMenuWidget = CreateWidget<UNightmarePauseMenuWidget>(
		this, UNightmarePauseMenuWidget::StaticClass());
	if (PauseMenuWidget)
	{
		PauseMenuWidget->OnContinueClicked.AddDynamic(
			this, &ANightmareFlowPlayerController::HandlePauseContinueClicked);
		PauseMenuWidget->OnLeaveConfirmed.AddDynamic(
			this, &ANightmareFlowPlayerController::HandlePauseLeaveConfirmed);
		PauseMenuWidget->OnQuitClicked.AddDynamic(
			this, &ANightmareFlowPlayerController::HandlePauseQuitClicked);
	}
}

void ANightmareFlowPlayerController::TogglePauseMenu()
{
	if (bPauseMenuVisible) { ClosePauseMenu(); } else { OpenPauseMenu(); }
}

void ANightmareFlowPlayerController::OpenPauseMenu()
{
	if (!IsLocalController() || bPauseMenuVisible) { return; }
	EnsurePauseMenuWidget();
	if (!PauseMenuWidget) { return; }
	PauseMenuWidget->ResetToActions();
	if (!PauseMenuWidget->IsInViewport()) { PauseMenuWidget->AddToViewport(300); }
	PauseMenuWidget->SetVisibility(ESlateVisibility::Visible);
	PauseMenuWidget->SetKeyboardFocus();
	bPauseMenuVisible = true;
	SetUiInputMode(true);
	if (APawn* ControlledPawn = GetPawn()) { ControlledPawn->DisableInput(this); }
	// Standalone truly pauses; a listen-server host must not freeze
	// the party, so multiplayer keeps simulating behind the menu.
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Standalone)
	{
		SetPause(true);
	}
	UE_LOG(LogTemp, Display, TEXT("PAUSEMENU open spectating=%d"), bSpectating ? 1 : 0);
}

void ANightmareFlowPlayerController::ClosePauseMenu()
{
	if (PauseMenuWidget)
	{
		PauseMenuWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	const bool bWasVisible = bPauseMenuVisible;
	bPauseMenuVisible = false;
	if (!bWasVisible) { return; }
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Standalone)
	{
		SetPause(false);
	}
	if (!bMainMenuVisible && !bFailPopupVisible)
	{
		SetUiInputMode(false);
		if (APawn* ControlledPawn = GetPawn()) { ControlledPawn->EnableInput(this); }
	}
	UE_LOG(LogTemp, Display, TEXT("PAUSEMENU close"));
}

void ANightmareFlowPlayerController::HandlePauseContinueClicked()
{
	ClosePauseMenu();
}

void ANightmareFlowPlayerController::DestroySessionIfAny()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UNightmareOnlineSessionSubsystem* Net =
			GI->GetSubsystem<UNightmareOnlineSessionSubsystem>())
		{
			if (Net->IsInSession()) { Net->LeaveRoom(); }
		}
	}
}

void ANightmareFlowPlayerController::NotifyClientsHostLeaving(const FString& Reason)
{
	if (!GetWorld()) { return; }
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANightmareFlowPlayerController* Other =
			Cast<ANightmareFlowPlayerController>(It->Get()))
		{
			if (!Other->IsLocalController())
			{
				Other->ClientReturnToMenuWithReason(Reason);
			}
		}
	}
}

void ANightmareFlowPlayerController::ClientReturnToMenuWithReason_Implementation(
	const FString& Reason)
{
	if (!IsLocalController()) { return; }
	if (UNightmareGameInstance* GI = GetGameInstance<UNightmareGameInstance>())
	{
		GI->PendingMenuNotice = Reason;
	}
	UE_LOG(LogTemp, Display, TEXT("NET host leaving, return to menu: %s"), *Reason);
	DestroySessionIfAny();
	ClientTravel(TEXT("/Game/Map/L_Dev"), ETravelType::TRAVEL_Absolute);
}

void ANightmareFlowPlayerController::LeaveToMainMenuProperly()
{
	ClosePauseMenu();
	const ENetMode NetMode = GetWorld() ? GetWorld()->GetNetMode() : NM_Standalone;
	if (NetMode == NM_Client)
	{
		// Host sees Logout: NPC refill iff this player leaves alive.
		UE_LOG(LogTemp, Display, TEXT("NET client proper leave spectating=%d"),
			bSpectating ? 1 : 0);
		DestroySessionIfAny();
		ClientTravel(TEXT("/Game/Map/L_Dev"), ETravelType::TRAVEL_Absolute);
		return;
	}
	if (NetMode == NM_ListenServer)
	{
		// Host leaving ends the room for everyone, with the reason.
		NotifyClientsHostLeaving(TEXT("房主已離開房間"));
		DestroySessionIfAny();
	}
	ServerRequestReturnToMenu();
}

void ANightmareFlowPlayerController::HandlePauseLeaveConfirmed()
{
	LeaveToMainMenuProperly();
}

void ANightmareFlowPlayerController::HandlePauseQuitClicked()
{
	ClosePauseMenu();
	if (GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer)
	{
		NotifyClientsHostLeaving(TEXT("房主已結束遊戲"));
	}
	DestroySessionIfAny();
	// Short delay so the host-leaving RPC flushes before quit.
	if (GetWorld())
	{
		FTimerHandle QuitTimer;
		GetWorld()->GetTimerManager().SetTimer(QuitTimer, [this]()
		{
			HandleQuitGameClicked();
		}, 0.5f, false);
	}
	else
	{
		HandleQuitGameClicked();
	}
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
