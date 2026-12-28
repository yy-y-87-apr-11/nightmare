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
	UPROPERTY(BlueprintReadOnly, Category="Nightmare|Net") FString Code;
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
 * Search: server-side keyword string filter (QuerySettings KeywordKey,
 * verified in UE 5.8 OnlineSubsystemSteam lobby search: custom string
 * keys become AddRequestLobbyListStringFilter "KEY_s", matching the
 * advertised setting) so the 100-result cap returns Nightmare rooms
 * only, plus the local marker filter as a second line of defence.
 * Room code: host advertises a unique 6-char NIGHTMARE_CODE setting;
 * join-by-code runs an exact server-side code search and auto-joins
 * the single hit (no list browsing). UE OSS exposes no raw
 * JoinLobby(lobbyId), so this still rides Steam's lobby-list search
 * (default distance filter) -- exact-match, but not a true bypass of
 * Steam region scoping; that needs Steamworks direct or formal AppId
 * testing to judge. Join/travel have timeouts so the UI never sticks
 * on "joining".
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
	/** Join by the host's 6-char room code (exact server-side search). */
	UFUNCTION(BlueprintCallable, Category="Nightmare|Net")
	void JoinByCode(const FString& Code);
	UFUNCTION(BlueprintCallable, Category="Nightmare|Net")
	void LeaveRoom();
	/**
	 * Direct-IP fallback (LAN / dev dual-instance): listen server or
	 * client travel to an address, bypassing Steam sessions. The
	 * GameNetDriver is SteamSockets with IpNetDriver fallback, so IP
	 * connect only works when SteamSockets is unavailable (Steam not
	 * running, or launched with -nosteam); Steam rooms stay primary.
	 */
	UFUNCTION(BlueprintCallable, Category="Nightmare|Net")
	void HostLanRoom();
	UFUNCTION(BlueprintCallable, Category="Nightmare|Net")
	void JoinAddress(const FString& Address);

	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	const TArray<FNightmareRoomInfo>& GetRooms() const { return Rooms; }
	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	FString GetLastStatus() const { return LastStatus; }
	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	bool IsBusy() const { return bBusy; }
	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	bool IsInSession() const;
	/** This host's room code (empty until hosting). Share to invite. */
	UFUNCTION(BlueprintPure, Category="Nightmare|Net")
	FString GetRoomCode() const { return PendingCode; }

	/** Pure helpers (unit-tested): keyword match + join-failure text. */
	static bool RoomMatchesKeyword(const FString& RoomName, const FString& Keyword, const FString& Filter);
	static FString JoinFailureText(int32 ResultCode);
	/** Server-side keyword filter value: trimmed filter, else default. */
	static FString ServerKeywordFilterValue(const FString& Filter);
	/** Room code helpers: 6 chars, unambiguous alphabet (no 0/O/1/I/L). */
	static FString GenerateRoomCode();
	static FString NormalizeRoomCode(const FString& Code);
	static bool IsValidRoomCode(const FString& Code);
	/** Local code match used by the fallback search stage. */
	static bool RoomCodeMatches(const FString& AdvertisedCode, const FString& WantedCode);
	static const FName RoomNameKey;
	static const FName KeywordKey;
	static const FName CodeKey;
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
	void StartJoinTimeout();
	void ClearJoinTimeout();
	void OnJoinTimeout();
	void OnTravelTimeout();
	void StartCodeSearch(bool bServerCodeFilter);

	TArray<FNightmareRoomInfo> Rooms;
	TSharedPtr<class FOnlineSessionSearch> SearchSettings;
	FString PendingKeywordFilter;
	FString LastStatus;
	bool bBusy = false;
	bool bDestroyThenHost = false;
	FString PendingRoomName;
	FString PendingKeyword;
	FString PendingCode;
	FString PendingJoinCode;
	bool bCodeSearchFallback = false;
	FTimerHandle JoinTimeoutHandle;
	FTimerHandle TravelTimeoutHandle;
	int32 PendingMaxPlayers = 4;
	FDelegateHandle CreateHandle, FindHandle, JoinHandle, DestroyHandle;
};
