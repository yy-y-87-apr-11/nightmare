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
/** Find-room UI: host / search list / join / status (incl. join failure reason). */
UCLASS()
class NIGHTMARE_API UNightmareMultiplayerMenuWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintAssignable, Category="Nightmare|Net") FNightmareMultiplayerBackSignature OnBackClicked;
	void RefreshRooms();
	void SetStatusText(const FString& Text);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	UFUNCTION() void HandleHostClicked();
	UFUNCTION() void HandleFindClicked();
	UFUNCTION() void HandleBackClicked();
	UFUNCTION() void HandleLeaveClicked();
	UFUNCTION() void HandleStatusChanged(const FString& Text);
	UFUNCTION() void HandleRoomsUpdated();
	UFUNCTION() void HandleRoomRowClicked();
	UPROPERTY() TObjectPtr<UEditableTextBox> RoomNameBox;
	UPROPERTY() TObjectPtr<UEditableTextBox> KeywordBox;
	UPROPERTY() TObjectPtr<UScrollBox> RoomList;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	TArray<int32> RoomSearchIndices;
	TMap<FName, int32> RoomButtonIndex;
};
