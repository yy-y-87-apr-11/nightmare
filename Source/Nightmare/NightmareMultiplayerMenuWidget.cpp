// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareMultiplayerMenuWidget.h"
#include "NightmareOnlineSessionSubsystem.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Styling/SlateColor.h"

// Multiplayer page art pass (user 2026-12-27): leaderboard-style room
// table in the main menu's moon-fog western gothic language -- dark
// veil over the scene, brass/parchment text, hairline dividers,
// alternating row fills, clear hover. Function unchanged.
namespace
{
	using namespace NightmareGothicStyle;
	// Table column widths (room/host/players/ping/keyword/join).
	const float ColW[] = { 285.0f, 200.0f, 90.0f, 95.0f, 160.0f, 130.0f };
	const float TableW = 1000.0f;

	UTextBlock* MakeLabel(UWidgetTree* Tree, const FName& Name, const FString& Text,
		int32 Size, const FLinearColor& Color = Parchment(), bool bSerif = false, bool bDynamic = false)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		T->SetText(FText::FromString(Text));
		T->SetColorAndOpacity(FSlateColor(Color));
		// Dynamic text (room/host names, status) uses the engine
		// default font: the gothic subset cannot cover arbitrary
		// player-chosen names and would render tofu.
		FSlateFontInfo Font = bDynamic ? T->GetFont()
			: bSerif ? NightmareGothicFonts::SerifFont(Size)
			: NightmareGothicFonts::ChineseFont(Size);
		if (bDynamic) { Font.Size = Size; }
		Font.LetterSpacing = 40;
		T->SetFont(Font);
		T->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
		T->SetShadowOffset(FVector2D(1.0f, 1.0f));
		return T;
	}
	UButton* MakeButton(UWidgetTree* Tree, const FName& Name, const FString& Text, int32 Size = 24, bool bDynamic = false)
	{
		UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		UTextBlock* L = MakeLabel(Tree, *FString::Printf(TEXT("%s_Label"), *Name.ToString()),
			Text, Size, BrassBright(), false, bDynamic);
		L->SetJustification(ETextJustify::Center);
		B->AddChild(L);
		ApplyButtonStyle(B);
		return B;
	}
	void Place(UCanvasPanel* Canvas, UWidget* W, float CenterY, float Width, float Height, float XOff = 0.0f)
	{
		if (UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(W))
		{
			Slot->SetAnchors(FAnchors(0.5f, CenterY, 0.5f, CenterY));
			Slot->SetAlignment(FVector2D(0.5f, 0.5f));
			Slot->SetSize(FVector2D(Width, Height));
			Slot->SetPosition(FVector2D(XOff, 0));
		}
	}
	UBorder* MakeHairline(UWidgetTree* Tree, const FName& Name)
	{
		UBorder* B = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		B->SetBrushColor(Hairline());
		return B;
	}
	UEditableTextBox* MakeInput(UWidgetTree* Tree, const FName& Name, const FString& Text)
	{
		UEditableTextBox* Box = Tree->ConstructWidget<UEditableTextBox>(
			UEditableTextBox::StaticClass(), Name);
		Box->SetText(FText::FromString(Text));
		FEditableTextBoxStyle Style = Box->GetWidgetStyle();
		FSlateFontInfo InputFont = Style.TextStyle.Font; InputFont.Size = 22; Style.SetFont(InputFont); // dynamic: engine fallback coverage
		Style.SetForegroundColor(FSlateColor(Parchment()));
		Style.BackgroundImageNormal = MakeBrush(
			FLinearColor(0.0f, 0.0f, 0.0f, 0.45f), BrassDim(), 1.0f);
		Style.BackgroundImageHovered = MakeBrush(
			FLinearColor(0.0f, 0.0f, 0.0f, 0.45f), Brass(), 1.0f);
		Style.BackgroundImageFocused = MakeBrush(
			FLinearColor(0.05f, 0.04f, 0.02f, 0.55f), BrassBright(), 1.0f);
		Box->SetWidgetStyle(Style);
		return Box;
	}
	// One table row of fixed-width cells; header and room rows share it
	// so columns line up like a leaderboard.
	UHorizontalBox* MakeCells(UWidgetTree* Tree, const FName& Name,
		const TArray<FString>& Cells, int32 Size, const FLinearColor& Color, bool bDynamic = true)
	{
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), Name);
		for (int32 i = 0; i < Cells.Num() && i < 6; ++i)
		{
			USizeBox* Cell = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),
				*FString::Printf(TEXT("%s_Cell%d"), *Name.ToString(), i));
			Cell->SetWidthOverride(ColW[i]);
			UTextBlock* T = MakeLabel(Tree,
				*FString::Printf(TEXT("%s_Text%d"), *Name.ToString(), i), Cells[i], Size, Color, false, bDynamic);
			T->SetJustification(i == 0 || i == 1 ? ETextJustify::Left : ETextJustify::Center);
			Cell->AddChild(T);
			if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Cell))
			{
				S->SetVerticalAlignment(VAlign_Center);
				S->SetPadding(FMargin(i == 0 ? 14.0f : 4.0f, 0.0f, 4.0f, 0.0f));
			}
		}
		return Row;
	}
	UNightmareOnlineSessionSubsystem* GetNet(UObject* Ctx)
	{
		if (UGameInstance* GI = Ctx ? Ctx->GetWorld() ? Ctx->GetWorld()->GetGameInstance() : nullptr : nullptr)
		{
			return GI->GetSubsystem<UNightmareOnlineSessionSubsystem>();
		}
		return nullptr;
	}
}

TSharedRef<SWidget> UNightmareMultiplayerMenuWidget::RebuildWidget()
{
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = Canvas;
	// Same veil as the main menu: scene visible behind, text legible.
	UBorder* Bg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Bg->SetBrushColor(FLinearColor(0.01f, 0.015f, 0.01f, 0.90f)); // table page: near-opaque veil
	if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Bg))
	{
		S->SetAnchors(FAnchors(0, 0, 1, 1)); S->SetOffsets(FMargin(0));
	}
	// Title/subtitle spacing: at 720p the old centres (0.07/0.115)
	// overlapped glyphs (user screenshot 2026-12-28).
	UTextBlock* Title = MakeLabel(WidgetTree, TEXT("Title"), TEXT("多 人 連 線"), 42, BrassBright());
	Title->SetJustification(ETextJustify::Center);
	Place(Canvas, Title, 0.055f, 700, 54);
	UTextBlock* Sub = MakeLabel(WidgetTree, TEXT("Subtitle"), TEXT("MULTIPLAYER"), 16,
		FLinearColor(0.62f, 0.47f, 0.22f, 1.0f), true);
	Sub->SetJustification(ETextJustify::Center);
	Place(Canvas, Sub, 0.115f, 700, 24);
	Place(Canvas, MakeHairline(WidgetTree, TEXT("TitleRule")), 0.145f, TableW, 1.5f);

	// Symmetric two-group layout (user spec 2026-12-28): each group
	// is 500 wide (side margins trimmed), input 340 + button 140 on
	// one row, small label above the input, so host and join mirror
	// each other exactly. Left group spans -525..-25, right 25..525.
	UTextBlock* HostHead = MakeLabel(WidgetTree, TEXT("HostHeading"),
		TEXT("— 開 房 —"), 24, BrassBright());
	HostHead->SetJustification(ETextJustify::Center);
	Place(Canvas, HostHead, 0.175f, 500, 34, -275);
	UTextBlock* JoinHead = MakeLabel(WidgetTree, TEXT("JoinHeading"),
		TEXT("— 加 入 —"), 24, BrassBright());
	JoinHead->SetJustification(ETextJustify::Center);
	Place(Canvas, JoinHead, 0.175f, 500, 34, 275);
	Place(Canvas, MakeHairline(WidgetTree, TEXT("HostHeadRule")), 0.202f, 500, 1.0f, -275);
	Place(Canvas, MakeHairline(WidgetTree, TEXT("JoinHeadRule")), 0.202f, 500, 1.0f, 275);
	Place(Canvas, MakeHairline(WidgetTree, TEXT("GroupDivider")), 0.29f, 1.5f, 170, 0);

	// Label row: 房間名稱 / 房間代碼 above their inputs, same size.
	UTextBlock* RoomNameHint = MakeLabel(WidgetTree, TEXT("RoomNameHint"),
		TEXT("房間名稱"), 18, Brass());
	RoomNameHint->SetJustification(ETextJustify::Center);
	Place(Canvas, RoomNameHint, 0.23f, 340, 26, -355);
	UTextBlock* CodeHint = MakeLabel(WidgetTree, TEXT("CodeHint"),
		TEXT("房間代碼"), 18, Brass());
	CodeHint->SetJustification(ETextJustify::Center);
	Place(Canvas, CodeHint, 0.23f, 340, 26, 195);

	// Input + action row: [房間名稱輸入][開房] / [代碼輸入][加入].
	RoomNameBox = MakeInput(WidgetTree, TEXT("RoomNameBox"), TEXT("Nightmare 房間"));
	Place(Canvas, RoomNameBox, 0.272f, 340, 44, -355);
	UButton* HostBtn = MakeButton(WidgetTree, TEXT("HostButton"), TEXT("開 房"));
	HostBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleHostClicked);
	Place(Canvas, HostBtn, 0.272f, 140, 50, -95);
	CodeBox = MakeInput(WidgetTree, TEXT("CodeBox"), TEXT(""));
	CodeBox->SetHintText(FText::FromString(TEXT("輸入 6 碼房間代碼")));
	Place(Canvas, CodeBox, 0.272f, 340, 44, 195);
	UButton* CodeJoinBtn = MakeButton(WidgetTree, TEXT("CodeJoinButton"), TEXT("加 入"));
	CodeJoinBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleJoinByCodeClicked);
	Place(Canvas, CodeJoinBtn, 0.272f, 140, 50, 455);

	// Code display + copy (left) share the row with search (right).
	CodeDisplay = MakeLabel(WidgetTree, TEXT("CodeDisplay"),
		TEXT("房間代碼：開房後顯示"), 21, Amber(), false, true);
	CodeDisplay->SetJustification(ETextJustify::Center);
	Place(Canvas, CodeDisplay, 0.335f, 330, 32, -360);
	CopyCodeBtn = MakeButton(WidgetTree, TEXT("CopyCodeButton"), TEXT("複製代碼"), 20, true);
	CopyCodeBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleCopyCodeClicked);
	CopyCodeBtn->SetVisibility(ESlateVisibility::Collapsed);
	Place(Canvas, CopyCodeBtn, 0.335f, 150, 42, -100);
	UButton* FindBtn = MakeButton(WidgetTree, TEXT("FindButton"), TEXT("搜尋房間"));
	FindBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleFindClicked);
	Place(Canvas, FindBtn, 0.335f, 500, 50, 275);
	Place(Canvas, MakeHairline(WidgetTree, TEXT("CodeRule")), 0.378f, TableW, 1.0f);

	// Room table: header row + scrollable rows.
	UHorizontalBox* Header = MakeCells(WidgetTree, TEXT("TableHeader"),
		{ TEXT("房間"), TEXT("房主"), TEXT("人數"), TEXT("ping"), TEXT("關鍵字"), TEXT("") },
		19, Brass(), false);
	Place(Canvas, Header, 0.405f, TableW, 30);
	Place(Canvas, MakeHairline(WidgetTree, TEXT("HeaderRule")), 0.43f, TableW, 1.0f);
	RoomList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("RoomList"));
	Place(Canvas, RoomList, 0.572f, TableW, 225);
	Place(Canvas, MakeHairline(WidgetTree, TEXT("TableRule")), 0.72f, TableW, 1.0f);

	StatusText = MakeLabel(WidgetTree, TEXT("StatusText"), TEXT(""), 21, ParchmentDim(), false, true);
	StatusText->SetJustification(ETextJustify::Center);
	Place(Canvas, StatusText, 0.755f, 1100, 34);
	UButton* LeaveBtn = MakeButton(WidgetTree, TEXT("LeaveButton"), TEXT("離開房間"));
	LeaveBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleLeaveClicked);
	Place(Canvas, LeaveBtn, 0.825f, 300, 50, -270);
	UButton* BackBtn = MakeButton(WidgetTree, TEXT("BackButton"), TEXT("返 回"));
	BackBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleBackClicked);
	Place(Canvas, BackBtn, 0.825f, 300, 50, 270);

	// Developer row (collapsed): keyword tag + direct-IP fallback.
	// Keyword default stays Nightmare for background matching; only
	// developers testing a private channel need to change it.
	UTextBlock* KeywordHint = MakeLabel(WidgetTree, TEXT("KeywordHint"),
		TEXT("關鍵字（開房標記／搜尋精確過濾，留空=Nightmare）"), 17, Brass());
	Place(Canvas, KeywordHint, 0.89f, 430, 26, -255);
	KeywordBox = MakeInput(WidgetTree, TEXT("KeywordBox"),
		UNightmareOnlineSessionSubsystem::DefaultKeyword);
	Place(Canvas, KeywordBox, 0.89f, 300, 40, 130);
	AddressBox = MakeInput(WidgetTree, TEXT("AddressBox"), TEXT("127.0.0.1:7777"));
	Place(Canvas, AddressBox, 0.945f, 420, 42, -250);
	UButton* HostLanBtn = MakeButton(WidgetTree, TEXT("HostLanButton"), TEXT("IP開房"), 20);
	HostLanBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleHostLanClicked);
	Place(Canvas, HostLanBtn, 0.945f, 180, 46, 70);
	UButton* JoinAddrBtn = MakeButton(WidgetTree, TEXT("JoinAddressButton"), TEXT("IP加入"), 20);
	JoinAddrBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleJoinAddressClicked);
	Place(Canvas, JoinAddrBtn, 0.945f, 180, 46, 270);
	DevRowWidgets = { KeywordHint, KeywordBox, AddressBox, HostLanBtn, JoinAddrBtn };
	for (UWidget* W : DevRowWidgets) { W->SetVisibility(ESlateVisibility::Collapsed); }
	UButton* DevBtn = MakeButton(WidgetTree, TEXT("DevToggleButton"), TEXT("開發者進階"), 17);
	DevBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleDevToggleClicked);
	Place(Canvas, DevBtn, 0.89f, 220, 40, -560);
	return Super::RebuildWidget();
}
void UNightmareMultiplayerMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UNightmareOnlineSessionSubsystem* Net = GetNet(this))
	{
		Net->OnStatusChanged.RemoveDynamic(this, &UNightmareMultiplayerMenuWidget::HandleStatusChanged);
		Net->OnStatusChanged.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleStatusChanged);
		Net->OnRoomsUpdated.RemoveDynamic(this, &UNightmareMultiplayerMenuWidget::HandleRoomsUpdated);
		Net->OnRoomsUpdated.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleRoomsUpdated);
		SetStatusText(Net->GetLastStatus());
		RefreshRooms();
	}
}
void UNightmareMultiplayerMenuWidget::SetStatusText(const FString& Text)
{
	if (StatusText) { StatusText->SetText(FText::FromString(Text)); }
}
void UNightmareMultiplayerMenuWidget::HandleStatusChanged(const FString& Text) { SetStatusText(Text); }
void UNightmareMultiplayerMenuWidget::HandleRoomsUpdated() { RefreshRooms(); }

namespace
{
	// Shared row builder for real and capture-fake rooms.
	UButton* MakeRoomRow(UWidgetTree* Tree, int32 Row, const FNightmareRoomInfo& Room)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(),
			*FString::Printf(TEXT("RoomRow_%d"), Row));
		Btn->AddChild(MakeCells(Tree, *FString::Printf(TEXT("RoomCells_%d"), Row),
			{ Room.RoomName, Room.HostName,
			  FString::Printf(TEXT("%d/%d"), Room.CurrentPlayers, Room.MaxPlayers),
			  FString::Printf(TEXT("%d ms"), Room.PingMs), Room.Keyword, TEXT("加入 ›") },
			22, Parchment()));
		// Alternating veil fills; hover = brass glow + outline,
		// pressed = blood tint (main-menu button language).
		FButtonStyle Style = Btn->GetStyle();
		Style.Normal = MakeBrush(
			FLinearColor(0.0f, 0.0f, 0.0f, Row % 2 == 0 ? 0.34f : 0.16f),
			FLinearColor::Transparent, 0.0f);
		Style.Hovered = MakeBrush(FLinearColor(0.85f, 0.66f, 0.34f, 0.20f), Brass(), 1.0f);
		Style.Pressed = MakeBrush(FLinearColor(0.55f, 0.07f, 0.07f, 0.28f), BloodBright(), 1.0f);
		Style.NormalPadding = FMargin(0.0f, 7.0f);
		Style.PressedPadding = FMargin(0.0f, 7.0f);
		Btn->SetStyle(Style);
		return Btn;
	}
}

void UNightmareMultiplayerMenuWidget::RefreshRooms()
{
	if (!RoomList || !WidgetTree) { return; }
	RoomList->ClearChildren();
	RowHandlers.Reset();
	if (CodeDisplay)
	{
		UNightmareOnlineSessionSubsystem* Net0 = GetNet(this);
		const FString Code = Net0 ? Net0->GetRoomCode() : FString();
		const bool bHasCode = Net0 && Net0->IsInSession() && !Code.IsEmpty();
		CodeDisplay->SetText(FText::FromString(bHasCode
			? FString::Printf(TEXT("你的房間代碼：%s"), *Code)
			: TEXT("房間代碼：開房後顯示")));
		if (CopyCodeBtn)
		{
			CopyCodeBtn->SetVisibility(bHasCode ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			CopyCodeBtn->SetIsEnabled(bHasCode);
		}
	}
	UNightmareOnlineSessionSubsystem* Net = GetNet(this);
	if (!Net) { return; }
	int32 Row = 0;
	for (const FNightmareRoomInfo& Room : Net->GetRooms())
	{
		UButton* Btn = MakeRoomRow(WidgetTree, Row, Room);
		UNightmareRoomRowHandler* Handler = NewObject<UNightmareRoomRowHandler>(this);
		Handler->SearchIndex = Room.SearchIndex;
		Handler->Owner = this;
		RowHandlers.Add(Handler);
		Btn->OnClicked.AddDynamic(Handler, &UNightmareRoomRowHandler::Clicked);
		RoomList->AddChild(Btn);
		++Row;
	}
	if (Row == 0)
	{
		UTextBlock* Empty = MakeLabel(WidgetTree, TEXT("NoRooms"),
			TEXT("尚無房間 — 按「搜尋房間」，或開一間等朋友加入"), 21, ParchmentDim());
		Empty->SetJustification(ETextJustify::Center);
		RoomList->AddChild(Empty);
	}
}
void UNightmareMultiplayerMenuWidget::InjectFakeRoomsForCapture()
{
	if (!RoomList || !WidgetTree) { return; }
	RoomList->ClearChildren();
	const struct { const TCHAR* Name; const TCHAR* Host; int32 Cur; int32 Ping; } Fake[] = {
		{ TEXT("（假資料）月霧旅店"), TEXT("たくみ"), 2, 18 },
		{ TEXT("（假資料）西部之夜"), TEXT("FriendA"), 3, 42 },
		{ TEXT("（假資料）血月生存"), TEXT("FriendB"), 1, 67 },
		{ TEXT("（假資料）後院巡邏"), TEXT("FriendC"), 4, 95 },
	};
	for (int32 i = 0; i < 4; ++i)
	{
		FNightmareRoomInfo Room;
		Room.RoomName = Fake[i].Name;
		Room.HostName = Fake[i].Host;
		Room.CurrentPlayers = Fake[i].Cur;
		Room.MaxPlayers = 4;
		Room.PingMs = Fake[i].Ping;
		Room.Keyword = TEXT("Nightmare");
		RoomList->AddChild(MakeRoomRow(WidgetTree, i, Room));
	}
	if (CodeDisplay)
	{
		CodeDisplay->SetText(FText::FromString(TEXT("你的房間代碼：K7QX2M")));
		if (CopyCodeBtn) { CopyCodeBtn->SetVisibility(ESlateVisibility::Visible); CopyCodeBtn->SetIsEnabled(true); }
	}
	SetStatusText(TEXT("找到 4 個房間（假資料，僅供版面判讀）"));
}
void UNightmareMultiplayerMenuWidget::HandleHostClicked()
{
	if (UNightmareOnlineSessionSubsystem* Net = GetNet(this))
	{
		Net->HostRoom(RoomNameBox ? RoomNameBox->GetText().ToString() : FString(),
			KeywordBox ? KeywordBox->GetText().ToString() : FString(), 4);
	}
}
void UNightmareMultiplayerMenuWidget::HandleFindClicked()
{
	if (UNightmareOnlineSessionSubsystem* Net = GetNet(this))
	{
		Net->FindRooms(KeywordBox ? KeywordBox->GetText().ToString() : FString());
	}
}
void UNightmareMultiplayerMenuWidget::HandleLeaveClicked()
{
	if (UNightmareOnlineSessionSubsystem* Net = GetNet(this)) { Net->LeaveRoom(); }
}
void UNightmareMultiplayerMenuWidget::HandleHostLanClicked()
{
	if (UNightmareOnlineSessionSubsystem* Net = GetNet(this)) { Net->HostLanRoom(); }
}
void UNightmareMultiplayerMenuWidget::HandleJoinAddressClicked()
{
	if (UNightmareOnlineSessionSubsystem* Net = GetNet(this))
	{
		Net->JoinAddress(AddressBox ? AddressBox->GetText().ToString() : FString());
	}
}
void UNightmareMultiplayerMenuWidget::HandleBackClicked() { OnBackClicked.Broadcast(); }
void UNightmareRoomRowHandler::Clicked()
{
	if (Owner.IsValid()) { Owner->JoinSearchIndex(SearchIndex); }
}
void UNightmareMultiplayerMenuWidget::JoinSearchIndex(int32 SearchIndex)
{
	if (SearchIndex >= 0)
	{
		if (UNightmareOnlineSessionSubsystem* Net = GetNet(this)) { Net->JoinRoom(SearchIndex); }
	}
}
void UNightmareMultiplayerMenuWidget::HandleCopyCodeClicked()
{
	UNightmareOnlineSessionSubsystem* Net = GetNet(this);
	const FString Code = Net ? Net->GetRoomCode() : FString();
	if (Code.IsEmpty() || !Net->IsInSession())
	{
		SetStatusText(TEXT("尚未開房，沒有代碼可複製"));
		return;
	}
	FPlatformApplicationMisc::ClipboardCopy(*Code);
	SetStatusText(FString::Printf(TEXT("已複製代碼 %s"), *Code));
}
void UNightmareMultiplayerMenuWidget::HandleJoinByCodeClicked()
{
	if (UNightmareOnlineSessionSubsystem* Net = GetNet(this))
	{
		Net->JoinByCode(CodeBox ? CodeBox->GetText().ToString() : FString());
	}
}
void UNightmareMultiplayerMenuWidget::HandleDevToggleClicked()
{
	bDevRowShown = !bDevRowShown;
	for (UWidget* W : DevRowWidgets)
	{
		if (W) { W->SetVisibility(bDevRowShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed); }
	}
}
