// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareOnlineSessionSubsystem.h"
#include "OnlineSubsystem.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

const FName UNightmareOnlineSessionSubsystem::RoomNameKey(TEXT("NIGHTMARE_ROOMNAME"));
const FName UNightmareOnlineSessionSubsystem::KeywordKey(TEXT("NIGHTMARE_KEYWORD"));
const FName UNightmareOnlineSessionSubsystem::CodeKey(TEXT("NIGHTMARE_CODE"));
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
FString UNightmareOnlineSessionSubsystem::ServerKeywordFilterValue(const FString& Filter)
{
	const FString F = Filter.TrimStartAndEnd();
	return F.IsEmpty() ? DefaultKeyword : F;
}
FString UNightmareOnlineSessionSubsystem::GenerateRoomCode()
{
	static const TCHAR Alphabet[] = TEXT("ABCDEFGHJKMNPQRSTUVWXYZ23456789");
	FString Code;
	for (int32 i = 0; i < 6; ++i)
	{
		Code.AppendChar(Alphabet[FMath::RandRange(0, 30)]);
	}
	return Code;
}
FString UNightmareOnlineSessionSubsystem::NormalizeRoomCode(const FString& Code)
{
	FString Out;
	for (const TCHAR C : Code.TrimStartAndEnd().ToUpper())
	{
		if (FChar::IsAlnum(C)) { Out.AppendChar(C); }
	}
	return Out;
}
bool UNightmareOnlineSessionSubsystem::IsValidRoomCode(const FString& Code)
{
	const FString N = NormalizeRoomCode(Code);
	if (N.Len() != 6) { return false; }
	for (const TCHAR C : N)
	{
		if (!FString(TEXT("ABCDEFGHJKMNPQRSTUVWXYZ23456789")).Contains(FString(1, &C)))
		{
			return false;
		}
	}
	return true;
}
bool UNightmareOnlineSessionSubsystem::RoomCodeMatches(const FString& AdvertisedCode, const FString& WantedCode)
{
	return !WantedCode.IsEmpty()
		&& NormalizeRoomCode(AdvertisedCode) == NormalizeRoomCode(WantedCode);
}
void UNightmareOnlineSessionSubsystem::StartJoinTimeout()
{
	ClearJoinTimeout();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(JoinTimeoutHandle, this,
			&UNightmareOnlineSessionSubsystem::OnJoinTimeout, 20.0f, false);
	}
}
void UNightmareOnlineSessionSubsystem::ClearJoinTimeout()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(JoinTimeoutHandle);
		World->GetTimerManager().ClearTimer(TravelTimeoutHandle);
	}
}
void UNightmareOnlineSessionSubsystem::OnJoinTimeout()
{
	if (!bBusy) { return; }
	bBusy = false;
	PendingJoinCode.Reset();
	bCodeSearchFallback = false;
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	}
	SetStatus(TEXT("加入失敗：逾時（20 秒無回應）。請確認房主在線、代碼正確後再試"), true);
	OnRoomsUpdated.Broadcast();
}
void UNightmareOnlineSessionSubsystem::OnTravelTimeout()
{
	// Timer lives in the pre-travel world; a successful travel destroys
	// that world, so firing here means we never left the menu world.
	bBusy = false;
	SetStatus(TEXT("加入失敗：連線到房主逾時（NAT/Relay 問題）。已恢復，可重新搜尋或用代碼加入"), true);
	if (IOnlineSessionPtr Sessions = GetSessionInterface(); Sessions.IsValid() && IsInSession())
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	OnRoomsUpdated.Broadcast();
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
	PendingCode = GenerateRoomCode();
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
	// ServerTravel below starts the match immediately; with join-in-
	// progress off the lobby can stop being listed/joinable while the
	// host sits in the menu lobby. Mid-join is a supported flow.
	Settings.bAllowJoinInProgress = true;
	Settings.bIsLANMatch = false;
	Settings.bUsesPresence = true;
	Settings.bAllowInvites = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.bAllowJoinViaPresenceFriendsOnly = false;
	Settings.bUseLobbiesIfAvailable = true;
	Settings.Set(RoomNameKey, PendingRoomName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(KeywordKey, PendingKeyword, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(CodeKey, PendingCode, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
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
		PendingCode.Reset();
		SetStatus(TEXT("開房失敗：建立 Steam 房間失敗（請確認 Steam 已登入、網路正常）"), true);
		return;
	}
	SetStatus(FString::Printf(TEXT("已開房「%s」，房間代碼 %s，等待玩家加入後按開始遊戲"), *PendingRoomName, *PendingCode));
	UE_LOG(LogTemp, Display, TEXT("NETDIAG host advertised room=%s keyword=%s code=%s joinInProgress=1"), *PendingRoomName, *PendingKeyword, *PendingCode);
	OnRoomsUpdated.Broadcast();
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
	SearchSettings->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	// Server-side keyword filter (exact match on the advertised
	// NIGHTMARE_KEYWORD setting; UE 5.8 Steam lobby search turns custom
	// string query keys into AddRequestLobbyListStringFilter). The
	// 100-result cap then holds Nightmare rooms only instead of shared
	// AppId-480 noise. Local marker filter below stays as backstop.
	// Note exact match: searching a partial keyword finds nothing --
	// the UI defaults to the full "Nightmare" keyword.
	SearchSettings->QuerySettings.Set(KeywordKey,
		ServerKeywordFilterValue(KeywordFilter), EOnlineComparisonOp::Equals);
	// No region/language narrowing: UE 5.8 OSS exposes no lobby
	// distance-filter query key, so Steam's default distance applies.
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
		PendingJoinCode.Reset();
		ClearJoinTimeout();
		SetStatus(TEXT("搜尋失敗：無法取得房間列表（請確認 Steam 已登入、網路正常）"), true);
		OnRoomsUpdated.Broadcast();
		return;
	}
	for (int32 i = 0; i < SearchSettings->SearchResults.Num(); ++i)
	{
		const FOnlineSessionSearchResult& Result = SearchSettings->SearchResults[i];
		FString RoomName, Keyword, Code;
		const bool bHasRoomName = Result.Session.SessionSettings.Get(RoomNameKey, RoomName);
		const bool bHasKeyword = Result.Session.SessionSettings.Get(KeywordKey, Keyword);
		Result.Session.SessionSettings.Get(CodeKey, Code);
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
		Info.Code = Code;
		Info.MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
		Info.CurrentPlayers = FMath::Max(0, Info.MaxPlayers - Result.Session.NumOpenPublicConnections);
		Info.PingMs = Result.PingInMs;
		Info.SearchIndex = i;
		Rooms.Add(Info);
	}
	UE_LOG(LogTemp, Display, TEXT("NETDIAG search raw=%d rooms=%d pendingCode=%s fallback=%d"),
		SearchSettings->SearchResults.Num(), Rooms.Num(), *PendingJoinCode, bCodeSearchFallback ? 1 : 0);
	for (const FNightmareRoomInfo& Room : Rooms)
	{
		UE_LOG(LogTemp, Display, TEXT("NETDIAG room name=%s host=%s code=%s players=%d/%d"),
			*Room.RoomName, *Room.HostName, *Room.Code, Room.CurrentPlayers, Room.MaxPlayers);
	}
	if (!PendingJoinCode.IsEmpty())
	{
		const FString Wanted = PendingJoinCode;
		PendingJoinCode.Reset();
		for (const FNightmareRoomInfo& Room : Rooms)
		{
			if (RoomCodeMatches(Room.Code, Wanted))
			{
				bCodeSearchFallback = false;
				SetStatus(FString::Printf(TEXT("代碼 %s 找到房間，加入中…"), *Wanted));
				OnRoomsUpdated.Broadcast();
				JoinRoom(Room.SearchIndex);
				return;
			}
		}
		if (!bCodeSearchFallback)
		{
			// Stage 2: server-side code filter found nothing. Retry with
			// the keyword filter and match the code locally, so a lobby
			// data key/type mismatch on NIGHTMARE_CODE cannot hide rooms.
			bCodeSearchFallback = true;
			PendingJoinCode = Wanted;
			UE_LOG(LogTemp, Display, TEXT("NETDIAG code search stage2 keyword fallback code=%s"), *Wanted);
			StartCodeSearch(false);
			return;
		}
		bCodeSearchFallback = false;
		ClearJoinTimeout();
		SetStatus(FString::Printf(TEXT("加入失敗：代碼 %s 找不到房間（房主可能未開房、代碼錯誤，或雙方 Steam 區域不同）"), *Wanted), true);
		OnRoomsUpdated.Broadcast();
		return;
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
	StartJoinTimeout();
	JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UNightmareOnlineSessionSubsystem::OnJoinSessionComplete));
	SearchSettings->SearchResults[SearchIndex].Session.SessionSettings.bUsesPresence = true;
	SearchSettings->SearchResults[SearchIndex].Session.SessionSettings.bUseLobbiesIfAvailable = true;
	if (!Sessions->JoinSession(0, NAME_GameSession, SearchSettings->SearchResults[SearchIndex]))
	{
		bBusy = false;
		ClearJoinTimeout();
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		SetStatus(TEXT("加入失敗：Steam 拒絕加入（房間可能已滿或已關閉）"), true);
	}
}
void UNightmareOnlineSessionSubsystem::OnJoinSessionComplete(FName, EOnJoinSessionCompleteResult::Type Result)
{
	bBusy = false;
	ClearJoinTimeout();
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
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimer(TravelTimeoutHandle, this,
			&UNightmareOnlineSessionSubsystem::OnTravelTimeout, 20.0f, false);
	}
	PC->ClientTravel(ConnectString, ETravelType::TRAVEL_Absolute);
}
void UNightmareOnlineSessionSubsystem::JoinByCode(const FString& Code)
{
	if (!IsValidRoomCode(Code))
	{
		SetStatus(TEXT("加入失敗：房間代碼格式錯誤（6 碼英數，請向房主確認）"), true);
		return;
	}
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		SetStatus(TEXT("加入失敗：Steam 線上子系統不可用（請確認 Steam 已啟動並登入）"), true);
		return;
	}
	if (bBusy) { SetStatus(TEXT("處理中，請稍候")); return; }
	PendingJoinCode = NormalizeRoomCode(Code);
	if (IsInSession() && RoomCodeMatches(PendingCode, PendingJoinCode))
	{
		PendingJoinCode.Reset();
		SetStatus(TEXT("這是你自己開的房間代碼，請把代碼給朋友輸入加入"), true);
		return;
	}
	bCodeSearchFallback = false;
	StartJoinTimeout();
	StartCodeSearch(true);
}
void UNightmareOnlineSessionSubsystem::StartCodeSearch(bool bServerCodeFilter)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		bBusy = false;
		PendingJoinCode.Reset();
		bCodeSearchFallback = false;
		ClearJoinTimeout();
		SetStatus(TEXT("加入失敗：Steam 線上子系統不可用（請確認 Steam 已啟動並登入）"), true);
		return;
	}
	PendingKeywordFilter.Reset();
	SearchSettings = MakeShared<FOnlineSessionSearch>();
	SearchSettings->bIsLanQuery = false;
	SearchSettings->MaxSearchResults = 100;
	SearchSettings->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	if (bServerCodeFilter)
	{
		// Exact server-side code match: one hit, auto-joined on completion.
		SearchSettings->QuerySettings.Set(CodeKey, PendingJoinCode, EOnlineComparisonOp::Equals);
	}
	else
	{
		SearchSettings->QuerySettings.Set(KeywordKey, DefaultKeyword, EOnlineComparisonOp::Equals);
	}
	bBusy = true;
	SetStatus(FString::Printf(TEXT("以代碼 %s 尋找房間中…"), *PendingJoinCode));
	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UNightmareOnlineSessionSubsystem::OnFindSessionsComplete));
	if (!Sessions->FindSessions(0, SearchSettings.ToSharedRef()))
	{
		bBusy = false;
		PendingJoinCode.Reset();
		bCodeSearchFallback = false;
		ClearJoinTimeout();
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		SetStatus(TEXT("加入失敗：Steam 拒絕搜尋（請確認 Steam 已登入）"), true);
	}
}
void UNightmareOnlineSessionSubsystem::HostLanRoom()
{
	if (bBusy) { SetStatus(TEXT("處理中，請稍候")); return; }
	if (UWorld* World = GetWorld())
	{
		SetStatus(TEXT("IP 開房中（listen server，等待玩家以 IP 加入）"));
		World->ServerTravel(TEXT("/Game/Map/L_Dev?listen"));
	}
}

void UNightmareOnlineSessionSubsystem::JoinAddress(const FString& Address)
{
	const FString Addr = Address.TrimStartAndEnd();
	if (Addr.IsEmpty())
	{
		SetStatus(TEXT("加入失敗：IP 位址空白"), true);
		return;
	}
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		SetStatus(TEXT("加入失敗：找不到玩家控制器"), true);
		return;
	}
	SetStatus(FString::Printf(TEXT("IP 直連 %s 中…（需 Steam 未運行或 -nosteam 啟動）"), *Addr));
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimer(TravelTimeoutHandle, this,
			&UNightmareOnlineSessionSubsystem::OnTravelTimeout, 20.0f, false);
	}
	PC->ClientTravel(Addr, ETravelType::TRAVEL_Absolute);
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
	if (bSuccess) { PendingCode.Reset(); OnRoomsUpdated.Broadcast(); }
	SetStatus(bSuccess ? TEXT("已離開房間") : TEXT("離開房間失敗（Steam 未回應）"), !bSuccess);
}
