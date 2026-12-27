// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareMainMenuWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNightmareMainMenuStartSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNightmareMainMenuQuitSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNightmareMainMenuMultiplayerSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNightmareCompanionCountSignature, int32, Count);

/** U1–U4: full-screen black main menu built in C++ (no .uasset). */
UCLASS()
class NIGHTMARE_API UNightmareMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmareMainMenuStartSignature OnStartGameClicked;

	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmareMainMenuQuitSignature OnQuitGameClicked;

	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmareMainMenuMultiplayerSignature OnMultiplayerClicked;
	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmareCompanionCountSignature OnCompanionCountChanged;
	UFUNCTION(BlueprintPure, Category = "Nightmare|Flow") int32 GetCompanionCount() const { return CompanionCount; }
	/** Lobby roster line (empty in single player). */
	void SetLobbyStatusText(const FString& Text);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleQuitClicked();

	UFUNCTION()
	void HandleMultiplayerClicked();
	UFUNCTION() void HandleCompanionMinusClicked();
	UFUNCTION() void HandleCompanionPlusClicked();
	void RefreshCompanionLabel();
	int32 CompanionCount = 1;
	UPROPERTY() TObjectPtr<UTextBlock> CompanionLabel;
	UPROPERTY() TObjectPtr<UTextBlock> LobbyLabel;
	FString LobbyStatusText;

	UPROPERTY()
	TObjectPtr<UButton> StartButton;

	UPROPERTY()
	TObjectPtr<UButton> MultiplayerButton;

	UPROPERTY()
	TObjectPtr<UButton> QuitButton;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;
};
