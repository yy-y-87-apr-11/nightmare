// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NightmareMultiplayerMenuWidget.generated.h"
class UButton;
class UEditableTextBox;
class UScrollBox;
class UTextBlock;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNightmareMultiplayerBackSignature);
class UNightmareMultiplayerMenuWidget;
/** Per-row click handler: UButton's dynamic delegate carries no
 * payload, so each room row gets its own handler object with the
 * exact SearchIndex bound at build time (no hover/focus guessing). */
UCLASS()
class NIGHTMARE_API UNightmareRoomRowHandler : public UObject
{
	GENERATED_BODY()
public:
	int32 SearchIndex = -1;
	TWeakObjectPtr<UNightmareMultiplayerMenuWidget> Owner;
	UFUNCTION() void Clicked();
};
/** Find-room UI: host / search list / join / status (incl. join failure reason). */
UCLASS()
class NIGHTMARE_API UNightmareMultiplayerMenuWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintAssignable, Category="Nightmare|Net") FNightmareMultiplayerBackSignature OnBackClicked;
	void RefreshRooms();
	void SetStatusText(const FString& Text);
	void JoinSearchIndex(int32 SearchIndex);
	/** Capture-only: fill the list with labelled fake rows so row
	 * styling can be judged without a live Steam search. */
	void InjectFakeRoomsForCapture();
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleHostClicked();
	UFUNCTION() void HandleFindClicked();
	UFUNCTION() void HandleBackClicked();
	UFUNCTION() void HandleLeaveClicked();
	UFUNCTION() void HandleStatusChanged(const FString& Text);
	UFUNCTION() void HandleRoomsUpdated();
	UFUNCTION() void HandleJoinByCodeClicked();
	UFUNCTION() void HandleCopyCodeClicked();
	UFUNCTION() void HandleDevToggleClicked();
	UFUNCTION() void HandleHostLanClicked();
	UFUNCTION() void HandleJoinAddressClicked();
	UPROPERTY() TObjectPtr<UEditableTextBox> RoomNameBox;
	UPROPERTY() TObjectPtr<UEditableTextBox> KeywordBox;
	UPROPERTY() TObjectPtr<UEditableTextBox> AddressBox;
	UPROPERTY() TObjectPtr<UEditableTextBox> CodeBox;
	UPROPERTY() TObjectPtr<UTextBlock> CodeDisplay;
	UPROPERTY() TObjectPtr<UButton> CopyCodeBtn;
	UPROPERTY() TObjectPtr<UScrollBox> RoomList;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TArray<TObjectPtr<UWidget>> DevRowWidgets;
	UPROPERTY() TArray<TObjectPtr<UNightmareRoomRowHandler>> RowHandlers;
	bool bDevRowShown = false;
};
