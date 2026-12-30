// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmarePauseMenuWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNightmarePauseMenuSignature);

/**
 * ESC menu during play / spectating (user 2026-12-28): exactly three
 * actions -- continue, leave to main menu (with confirm), quit game.
 * Controls-help and settings pages do not exist yet and are not
 * shown; they join this menu when built.
 */
UCLASS()
class NIGHTMARE_API UNightmarePauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmarePauseMenuSignature OnContinueClicked;
	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmarePauseMenuSignature OnLeaveConfirmed;
	UPROPERTY(BlueprintAssignable, Category = "Nightmare|Flow")
	FNightmarePauseMenuSignature OnQuitClicked;

	/** Reset to the three-action state (not confirm) each open. */
	void ResetToActions();
	bool IsConfirmingLeave() const { return bConfirmingLeave; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION() void HandleContinueClicked();
	UFUNCTION() void HandleLeaveClicked();
	UFUNCTION() void HandleConfirmLeaveClicked();
	UFUNCTION() void HandleCancelLeaveClicked();
	UFUNCTION() void HandleQuitClicked();

private:
	void SetConfirmingLeave(bool bConfirming);

	bool bConfirmingLeave = false;

	UPROPERTY() TObjectPtr<UTextBlock> TitleText;
	UPROPERTY() TObjectPtr<UTextBlock> ConfirmText;
	UPROPERTY() TObjectPtr<UButton> ContinueButton;
	UPROPERTY() TObjectPtr<UButton> LeaveButton;
	UPROPERTY() TObjectPtr<UButton> QuitButton;
	UPROPERTY() TObjectPtr<UButton> ConfirmLeaveButton;
	UPROPERTY() TObjectPtr<UButton> CancelLeaveButton;
};
