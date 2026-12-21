// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "NightmareOnlineSessionSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FNightmareRoomInfo
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category="Nightmare|Net") FString RoomName;
	UPROPERTY(BlueprintReadOnly, Category="Nightmare|Net") FString HostName;
	UPROPERTY(BlueprintReadOnly, Category="Nightmare|Net") FString Keyword;
	UPROPERTY(BlueprintReadOnly, Category="Nightmare|Net") int32 CurrentPlayers = 0;
	UPROPERTY(BlueprintReadOnly, Category="Nightmare|Net") int32 MaxPlayers = 4;
	UPROPERTY(BlueprintReadOnly, Category="Nightmare|Net") int32 PingMs = 0;
	UPROPERTY(BlueprintReadOnly, Category="Nightmare|Net") int32 SearchIndex = -1;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNightmareNetStatusSignature, const FString&, StatusText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNightmareRoomsUpdatedSignature);

/**
 * Steam Session layer (OSS v1, OnlineSubsystemSteam + SteamSockets relay).
 * Dev uses SteamDevAppId=480 (see DefaultEngine.ini); shipping must replace it.
 * Search is deliberately widened: no region/distance query narrowing, high
 * result cap, and keyword filtering done locally so the Steam-side query
 * stays broad (friends' MVP often found no rooms due to narrow filters).
 * Rooms are tagged with a Nightmare keyword setting so other AppId-480
 * games' rooms are filtered out locally.
 */
UCLASS()
class NIGHTMARE_API UNightmareOnlineSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category="Nightmare|Net")
	void HostRoom(const FString& RoomName, const FString& Keyword, int32 MaxPlayers = 4);
	UFUNCTION(BlueprintCallable, Category="Nightmare|Net")
	void FindRooms(const FString& KeywordFilter);
	UFUNCTION(BlueprintCallable, Category="Nightmare|Net")
	void JoinRoom(int32 SearchIndex);
	UFUNCTION(BlueprintCallable, Category="Nightmare|Net")
	void LeaveRoom();

	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	const TArray<FNightmareRoomInfo>& GetRooms() const { return Rooms; }
	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	FString GetLastStatus() const { return LastStatus; }
	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	bool IsBusy() const { return bBusy; }
	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	bool IsInSession() const;

	/** Pure helpers (unit-tested): keyword match + join-failure text. */
	static bool RoomMatchesKeyword(const FString& RoomName, const FString& Keyword, const FString& Filter);
	static FString JoinFailureText(int32 ResultCode);
	static const FName RoomNameKey;
	static const FName KeywordKey;
	static const FString DefaultKeyword;

	UPROPERTY(BlueprintAssignable, Category="Nightmare|Net") FNightmareNetStatusSignature OnStatusChanged;
	UPROPERTY(BlueprintAssignable, Category="Nightmare|Net") FNightmareRoomsUpdatedSignature OnRoomsUpdated;

private:
	IOnlineSessionPtr GetSessionInterface() const;
	void SetStatus(const FString& Text, bool bIsError = false);
	void OnCreateSessionComplete(FName SessionName, bool bSuccess);
	void OnFindSessionsComplete(bool bSuccess);
	void OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void OnDestroySessionComplete(FName SessionName, bool bSuccess);

	TArray<FNightmareRoomInfo> Rooms;
	TSharedPtr<class FOnlineSessionSearch> SearchSettings;
	FString PendingKeywordFilter;
	FString LastStatus;
	bool bBusy = false;
	bool bDestroyThenHost = false;
	FString PendingRoomName;
	FString PendingKeyword;
	int32 PendingMaxPlayers = 4;
	FDelegateHandle CreateHandle, FindHandle, JoinHandle, DestroyHandle;
};
