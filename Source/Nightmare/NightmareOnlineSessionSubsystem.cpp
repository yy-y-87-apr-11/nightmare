// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareOnlineSessionSubsystem.h"
#include "OnlineSubsystem.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

const FName UNightmareOnlineSessionSubsystem::RoomNameKey(TEXT("NIGHTMARE_ROOMNAME"));
const FName UNightmareOnlineSessionSubsystem::KeywordKey(TEXT("NIGHTMARE_KEYWORD"));
const FString UNightmareOnlineSessionSubsystem::DefaultKeyword(TEXT("Nightmare"));

void UNightmareOnlineSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LastStatus = TEXT("尚未連線");
}
void UNightmareOnlineSessionSubsystem::Deinitialize()
{
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
	}
	Super::Deinitialize();
}
IOnlineSessionPtr UNightmareOnlineSessionSubsystem::GetSessionInterface() const
{
	if (IOnlineSubsystem* OSS = IOnlineSubsystem::Get())
	{
		return OSS->GetSessionInterface();
	}
	return nullptr;
}
bool UNightmareOnlineSessionSubsystem::IsInSession() const
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	return Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession) != nullptr;
}
void UNightmareOnlineSessionSubsystem::SetStatus(const FString& Text, bool bIsError)
{
	LastStatus = Text;
	UE_LOG(LogTemp, Display, TEXT("NET %s%s"), bIsError ? TEXT("ERROR ") : TEXT(""), *Text);
	OnStatusChanged.Broadcast(Text);
}
bool UNightmareOnlineSessionSubsystem::RoomMatchesKeyword(const FString& RoomName, const FString& Keyword, const FString& Filter)
{
	const FString F = Filter.TrimStartAndEnd();
	if (F.IsEmpty()) { return true; }
	return RoomName.Contains(F, ESearchCase::IgnoreCase) || Keyword.Contains(F, ESearchCase::IgnoreCase);
}
FString UNightmareOnlineSessionSubsystem::JoinFailureText(int32 ResultCode)
{
	switch (static_cast<EOnJoinSessionCompleteResult::Type>(ResultCode))
	{
	case EOnJoinSessionCompleteResult::Success: return TEXT("加入成功");
	case EOnJoinSessionCompleteResult::SessionIsFull: return TEXT("加入失敗：房間已滿");
	case EOnJoinSessionCompleteResult::SessionDoesNotExist: return TEXT("加入失敗：房間不存在（房主可能已離開）");
	case EOnJoinSessionCompleteResult::CouldNotRetrieveAddress: return TEXT("加入失敗：無法取得房主位址（NAT/Relay 連線問題）");
	case EOnJoinSessionCompleteResult::AlreadyInSession: return TEXT("加入失敗：已在其他房間中，請先離開");
	default: return TEXT("加入失敗：未知錯誤（請確認 Steam 已登入、雙方版本一致）");
	}
}
void UNightmareOnlineSessionSubsystem::HostRoom(const FString& RoomName, const FString& Keyword, int32 MaxPlayers)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		SetStatus(TEXT("開房失敗：Steam 線上子系統不可用（請確認 Steam 已啟動並登入）"), true);
		return;
	}
	if (bBusy) { SetStatus(TEXT("處理中，請稍候")); return; }
	PendingRoomName = RoomName.TrimStartAndEnd().IsEmpty() ? TEXT("Nightmare 房間") : RoomName.TrimStartAndEnd();
	PendingKeyword = Keyword.TrimStartAndEnd().IsEmpty() ? DefaultKeyword : Keyword.TrimStartAndEnd();
	PendingMaxPlayers = FMath::Clamp(MaxPlayers, 2, 4);
	if (IsInSession())
	{
		// Stale session is a common cause of "cannot host/join": destroy first.
		bDestroyThenHost = true;
		bBusy = true;
		SetStatus(TEXT("清除舊房間中…"));
		DestroyHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &UNightmareOnlineSessionSubsystem::OnDestroySessionComplete));
		Sessions->DestroySession(NAME_GameSession);
		return;
	}
	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = PendingMaxPlayers;
	Settings.NumPrivateConnections = 0;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = false;
	Settings.bIsLANMatch = false;
	Settings.bUsesPresence = true;
	Settings.bAllowInvites = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.bAllowJoinViaPresenceFriendsOnly = false;
	Settings.bUseLobbiesIfAvailable = true;
	Settings.Set(RoomNameKey, PendingRoomName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(KeywordKey, PendingKeyword, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	bBusy = true;
	SetStatus(TEXT("開房中…"));
	CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &UNightmareOnlineSessionSubsystem::OnCreateSessionComplete));
	if (!Sessions->CreateSession(0, NAME_GameSession, Settings))
	{
		bBusy = false;
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		SetStatus(TEXT("開房失敗：Steam 拒絕建立房間（請確認 Steam 已登入）"), true);
	}
}
void UNightmareOnlineSessionSubsystem::OnCreateSessionComplete(FName, bool bSuccess)
{
	bBusy = false;
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
	}
	if (!bSuccess)
	{
		SetStatus(TEXT("開房失敗：建立 Steam 房間失敗（請確認 Steam 已登入、網路正常）"), true);
		return;
	}
	SetStatus(FString::Printf(TEXT("已開房「%s」，等待玩家加入後按開始遊戲"), *PendingRoomName));
	if (UWorld* World = GetWorld())
	{
		// Host = listen server authority. SteamSockets driver carries the
		// connection through Steam relay (SDR), so no port forwarding/NAT
		// punch dependency on the host's router.
		World->ServerTravel(TEXT("/Game/Map/L_Dev?listen"));
	}
}
void UNightmareOnlineSessionSubsystem::FindRooms(const FString& KeywordFilter)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		SetStatus(TEXT("搜尋失敗：Steam 線上子系統不可用（請確認 Steam 已啟動並登入）"), true);
		return;
	}
	if (bBusy) { SetStatus(TEXT("處理中，請稍候")); return; }
	PendingKeywordFilter = KeywordFilter;
	SearchSettings = MakeShared<FOnlineSessionSearch>();
	SearchSettings->bIsLanQuery = false;
	SearchSettings->MaxSearchResults = 100;
	// Widened search: presence only. No region/distance narrowing (Steam
	// lobby distance defaults already scope results; adding more filters is
	// what made rooms unfindable). Keyword filtering happens locally.
	SearchSettings->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	// No region/language narrowing added here: UE 5.8 OSS exposes no lobby
	// distance-filter query key (verified: macro absent), so Steam's own
	// default distance applies; we widen via MaxSearchResults + local filter.
	bBusy = true;
	SetStatus(TEXT("搜尋房間中…"));
	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UNightmareOnlineSessionSubsystem::OnFindSessionsComplete));
	if (!Sessions->FindSessions(0, SearchSettings.ToSharedRef()))
	{
		bBusy = false;
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		SetStatus(TEXT("搜尋失敗：Steam 拒絕搜尋（請確認 Steam 已登入）"), true);
	}
}
void UNightmareOnlineSessionSubsystem::OnFindSessionsComplete(bool bSuccess)
{
	bBusy = false;
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	}
	Rooms.Reset();
	if (!bSuccess || !SearchSettings.IsValid())
	{
		SetStatus(TEXT("搜尋失敗：無法取得房間列表（請確認 Steam 已登入、網路正常）"), true);
		OnRoomsUpdated.Broadcast();
		return;
	}
	for (int32 i = 0; i < SearchSettings->SearchResults.Num(); ++i)
	{
		const FOnlineSessionSearchResult& Result = SearchSettings->SearchResults[i];
		FString RoomName, Keyword;
		const bool bHasRoomName = Result.Session.SessionSettings.Get(RoomNameKey, RoomName);
		const bool bHasKeyword = Result.Session.SessionSettings.Get(KeywordKey, Keyword);
		if (!bHasRoomName && !bHasKeyword)
		{
			continue; // Not a Nightmare room (shared AppId 480 noise).
		}
		if (!RoomMatchesKeyword(RoomName, Keyword, PendingKeywordFilter))
		{
			continue;
		}
		FNightmareRoomInfo Info;
		Info.RoomName = bHasRoomName ? RoomName : TEXT("Nightmare 房間");
		Info.HostName = Result.Session.OwningUserName;
		Info.Keyword = Keyword;
		Info.MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
		Info.CurrentPlayers = FMath::Max(0, Info.MaxPlayers - Result.Session.NumOpenPublicConnections);
		Info.PingMs = Result.PingInMs;
		Info.SearchIndex = i;
		Rooms.Add(Info);
	}
	SetStatus(FString::Printf(TEXT("找到 %d 個房間"), Rooms.Num()));
	OnRoomsUpdated.Broadcast();
}
void UNightmareOnlineSessionSubsystem::JoinRoom(int32 SearchIndex)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid() || !SearchSettings.IsValid()
		|| !SearchSettings->SearchResults.IsValidIndex(SearchIndex))
	{
		SetStatus(TEXT("加入失敗：房間資料已失效，請重新搜尋"), true);
		return;
	}
	if (bBusy) { SetStatus(TEXT("處理中，請稍候")); return; }
	bBusy = true;
	SetStatus(TEXT("加入房間中…"));
	JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UNightmareOnlineSessionSubsystem::OnJoinSessionComplete));
	SearchSettings->SearchResults[SearchIndex].Session.SessionSettings.bUsesPresence = true;
	SearchSettings->SearchResults[SearchIndex].Session.SessionSettings.bUseLobbiesIfAvailable = true;
	if (!Sessions->JoinSession(0, NAME_GameSession, SearchSettings->SearchResults[SearchIndex]))
	{
		bBusy = false;
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		SetStatus(TEXT("加入失敗：Steam 拒絕加入（房間可能已滿或已關閉）"), true);
	}
}
void UNightmareOnlineSessionSubsystem::OnJoinSessionComplete(FName, EOnJoinSessionCompleteResult::Type Result)
{
	bBusy = false;
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (Sessions.IsValid())
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
	}
	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		SetStatus(JoinFailureText(static_cast<int32>(Result)), true);
		return;
	}
	FString ConnectString;
	if (!Sessions.IsValid() || !Sessions->GetResolvedConnectString(NAME_GameSession, ConnectString)
		|| ConnectString.IsEmpty())
	{
		SetStatus(TEXT("加入失敗：無法取得連線位址（NAT/Relay 連線問題）"), true);
		return;
	}
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		SetStatus(TEXT("加入失敗：找不到玩家控制器"), true);
		return;
	}
	SetStatus(TEXT("已加入，連線到房主中…"));
	PC->ClientTravel(ConnectString, ETravelType::TRAVEL_Absolute);
}
void UNightmareOnlineSessionSubsystem::LeaveRoom()
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid() || !IsInSession())
	{
		SetStatus(TEXT("不在房間中"));
		return;
	}
	bBusy = true;
	bDestroyThenHost = false;
	SetStatus(TEXT("離開房間中…"));
	DestroyHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
		FOnDestroySessionCompleteDelegate::CreateUObject(this, &UNightmareOnlineSessionSubsystem::OnDestroySessionComplete));
	Sessions->DestroySession(NAME_GameSession);
}
void UNightmareOnlineSessionSubsystem::OnDestroySessionComplete(FName, bool bSuccess)
{
	bBusy = false;
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
	}
	if (bDestroyThenHost)
	{
		bDestroyThenHost = false;
		HostRoom(PendingRoomName, PendingKeyword, PendingMaxPlayers);
		return;
	}
	SetStatus(bSuccess ? TEXT("已離開房間") : TEXT("離開房間失敗（Steam 未回應）"), !bSuccess);
}
