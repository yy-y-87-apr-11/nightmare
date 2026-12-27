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
	/** Round phase / horde surge announcement: large HUD announcement
	 *  (title + phase/remaining subtitle + edge flash) + round cue. */
	UFUNCTION(Client, Reliable) void ClientShowRoundAnnouncement(
		const FString& Text, const FString& Subtitle, FLinearColor Color,
		ENightmareRoundCue Cue, bool bPlayCue);
	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow") bool IsSpectating() const { return bSpectating; }
	/** Observer banner actually on screen (acceptance evidence). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow") bool IsSpectatorHudVisible() const;
	/** Spectator status HUD (teammate bars/clock/toast) on screen. */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow") bool IsSpectatorStatusHudVisible() const;
	/** Toast/announcement routing while spectating (companion item
	 *  actions and phase announcements keep reaching the dead player). */
	void ShowSpectatorToast(const FString& Text, const FLinearColor& Color);
	void ShowSpectatorAnnouncement(const FString& Title, const FString& Subtitle, const FLinearColor& Color);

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
	UFUNCTION() void HandleMultiplayerClicked();
	UFUNCTION() void HandleMultiplayerBackClicked();
	UFUNCTION() void HandleCompanionCountChanged(int32 Count);
	void EnsureMultiplayerWidget();
	void EnsureSpectatorHudWidget();
	void EnsureSpectatorStatusHudWidget();
	void HideSpectatorHud();
	void RefreshSpectatorHud();
	void RefreshSpectatorStatusHud();
	void SyncUiToPhase(ENightmareFlowPhase Phase);

	void SetUiInputMode(bool bUiOnly);

	UPROPERTY()
	TObjectPtr<UNightmareMainMenuWidget> MainMenuWidget;

	UPROPERTY()
	TObjectPtr<UNightmareFailPopupWidget> FailPopupWidget;
	UPROPERTY() TObjectPtr<UNightmareMultiplayerMenuWidget> MultiplayerWidget;
	UPROPERTY() TObjectPtr<UNightmareSpectatorHudWidget> SpectatorHudWidget;
	UPROPERTY() TObjectPtr<UNightmareHudWidget> SpectatorStatusHudWidget;
	UPROPERTY() TObjectPtr<ACameraActor> MenuCamera;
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
