// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NightmareFlowTypes.h"
#include "NightmareItemTypes.h"
#include "NightmareSfxSubsystem.h"
#include "NightmareFlowPlayerController.generated.h"

class UNightmareMainMenuWidget;
class UNightmareFailPopupWidget;
class UNightmareFailPopupState;
class UNightmareMultiplayerMenuWidget;
class UNightmareSpectatorHudWidget;
class UNightmareHudWidget;
class UNightmarePauseMenuWidget;
class ACameraActor;

/** Owns main-menu and fail-popup widgets; bridges UI to ANightmareFlowGameMode. */
UCLASS()
class NIGHTMARE_API ANightmareFlowPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ANightmareFlowPlayerController();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void EnterMainMenuState();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void ExitMainMenuState();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void ShowFailPopup();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void ShowWonPopup();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void HideFailPopup();

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void ExitFailPopupState();

	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow")
	bool IsFailPopupVisible() const;

	/** True when flow is Playing and match has already gone Failed. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow")
	static bool ShouldEnterFailPopup(ENightmareFlowPhase Phase, ENightmareMatchState MatchState);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow")
	static bool ShouldEnterWonPopup(ENightmareFlowPhase Phase, ENightmareMatchState MatchState);

	/** Shows the U5 popup if match is Failed while Playing. Safe to call from Character Tick. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Flow")
	void TryDetectMatchFailed();

	// Host-authority flow requests: clients ask, host (listen server) decides.
	UFUNCTION(Server, Reliable) void ServerRequestStartGameplay();
	UFUNCTION(Server, Reliable) void ServerRequestRestartRound();
	UFUNCTION(Server, Reliable) void ServerRequestReturnToMenu();
	UFUNCTION(Client, Reliable) void ClientSyncFlowPhase(ENightmareFlowPhase Phase);
	UFUNCTION(Client, Reliable) void ClientEnterSpectator();
	/** Observer took a companion body (full player HUD): clear the
	 * observer banner/signs so no stale possession state survives
	 * the swap or the body's later death. */
	UFUNCTION(Client, Reliable) void ClientEnterPossessedBody();
	/** Host is leaving/ending: return to own main menu with reason. */
	UFUNCTION(Client, Reliable) void ClientReturnToMenuWithReason(const FString& Reason);
	/** ESC menu (play + spectating): continue / leave / quit. */
	void TogglePauseMenu();
	void OpenPauseMenu();
	void ClosePauseMenu();
	bool IsPauseMenuVisible() const { return bPauseMenuVisible; }
	/** Round phase / horde surge announcement: large HUD announcement
	 *  (title + phase/remaining subtitle + edge flash) + round cue. */
	UFUNCTION(Client, Reliable) void ClientShowRoundAnnouncement(
		const FString& Text, const FString& Subtitle, FLinearColor Color,
		ENightmareRoundCue Cue, bool bPlayCue);
	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow") bool IsSpectating() const { return bSpectating; }
	/** Observer banner actually on screen (acceptance evidence). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow") bool IsSpectatorHudVisible() const;
	bool IsPossessionHudShown() const;
	bool IsPossessionVeinsVisible() const;
	/** Acceptance evidence for HUD state transitions. */
	FString GetSpectatorTitleForHud() const;
	FString GetSpectatorStatusForHud() const;
	bool AreObserverSignsVisible() const;
	/** Spectator status HUD (teammate bars/clock/toast) on screen. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow") bool IsSpectatorStatusHudVisible() const;
	/** Visible ally markers on spectator HUD (acceptance evidence). */
	int32 GetSpectatorMarkerCount() const;
	/** Drive the three observer signs dim->lit->active and back
	 * (acceptance evidence for the 2026-12-30 sign HUD). */
	bool TestObserverSignStates();
	/** Capture-only: force sign states dim/lit/active for shots. */
	void ApplyObserverSignCaptureState(const FString& State);
	/** Toast/announcement routing while spectating (companion item
	 *  actions and phase announcements keep reaching the dead player). */
	void ShowSpectatorToast(const FString& Text, const FLinearColor& Color);
	void ShowSpectatorAnnouncement(const FString& Title, const FString& Subtitle, const FLinearColor& Color);

	// Public: GameMode resets GameOnly input on possession swaps.
	void SetUiInputMode(bool bUiOnly);
protected:
	void EnsureMainMenuWidget();
	void EnsureFailPopupWidget();

	UFUNCTION()
	void HandleStartGameClicked();

	UFUNCTION()
	void HandleQuitGameClicked();

	UFUNCTION()
	void HandleContinueClicked();

	UFUNCTION()
	void HandleReturnToMenuClicked();
	UFUNCTION() void HandlePauseContinueClicked();
	UFUNCTION() void HandlePauseLeaveConfirmed();
	UFUNCTION() void HandlePauseQuitClicked();
	void EnsurePauseMenuWidget();
	/** Proper leave: client destroys session + travels home (host
	 *  refills NPC if alive); host notifies clients, destroys the
	 *  session, returns party to menu; standalone returns to menu. */
	void LeaveToMainMenuProperly();
	void NotifyClientsHostLeaving(const FString& Reason);
	void DestroySessionIfAny();
	UFUNCTION() void HandleMultiplayerClicked();
	UFUNCTION() void HandleMultiplayerBackClicked();
	UFUNCTION() void HandleCompanionCountChanged(int32 Count);
	void EnsureMultiplayerWidget();
	void EnsureSpectatorHudWidget();
	void EnsureSpectatorStatusHudWidget();
	void HideSpectatorHud();
	/** Derive spectating/HUD mode from the actual pawn every tick
	 * (spectator pawn / possessed body / living survivor) instead
	 * of trusting the bSpectating flag set once at first death. */
	void ReconcileSpectatorHudState();
	void RefreshSpectatorHud();
	void RefreshSpectatorStatusHud();
	void SyncUiToPhase(ENightmareFlowPhase Phase);


	UPROPERTY()
	TObjectPtr<UNightmareMainMenuWidget> MainMenuWidget;

	UPROPERTY()
	TObjectPtr<UNightmareFailPopupWidget> FailPopupWidget;
	UPROPERTY() TObjectPtr<UNightmareMultiplayerMenuWidget> MultiplayerWidget;
	UPROPERTY() TObjectPtr<UNightmareSpectatorHudWidget> SpectatorHudWidget;
	UPROPERTY() TObjectPtr<UNightmareHudWidget> SpectatorStatusHudWidget;
	UPROPERTY() TObjectPtr<ACameraActor> MenuCamera;
	UPROPERTY() TObjectPtr<UNightmarePauseMenuWidget> PauseMenuWidget;
	bool bPauseMenuVisible = false;
	bool bSpectating = false;
	ENightmareFlowPhase LastSyncedPhase = ENightmareFlowPhase::MainMenu;
	bool bHasSyncedPhase = false;

	UPROPERTY()
	TObjectPtr<UNightmareFailPopupState> FailPopupState;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Flow")
	bool bMainMenuVisible;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Nightmare|Flow")
	bool bFailPopupVisible;
};
