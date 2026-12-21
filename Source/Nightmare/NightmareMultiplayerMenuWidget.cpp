// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareMultiplayerMenuWidget.h"
#include "NightmareOnlineSessionSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Styling/SlateColor.h"

namespace
{
	UTextBlock* MakeLabel(UWidgetTree* Tree, const FName& Name, const FString& Text, int32 Size)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		T->SetText(FText::FromString(Text));
		T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		FSlateFontInfo Font = T->GetFont(); Font.Size = Size; T->SetFont(Font);
		return T;
	}
	UButton* MakeButton(UWidgetTree* Tree, const FName& Name, const FString& Text)
	{
		UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		B->AddChild(MakeLabel(Tree, *FString::Printf(TEXT("%s_Label"), *Name.ToString()), Text, 24));
		return B;
	}
	void Place(UCanvasPanel* Canvas, UWidget* W, float CenterY, float Width, float Height)
	{
		if (UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(W))
		{
			Slot->SetAnchors(FAnchors(0.5f, CenterY, 0.5f, CenterY));
			Slot->SetAlignment(FVector2D(0.5f, 0.5f));
			Slot->SetSize(FVector2D(Width, Height));
			Slot->SetPosition(FVector2D(0, 0));
		}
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
	UBorder* Bg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Bg->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.02f, 0.96f));
	if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Bg))
	{
		S->SetAnchors(FAnchors(0, 0, 1, 1)); S->SetOffsets(FMargin(0));
	}
	Place(Canvas, MakeLabel(WidgetTree, TEXT("Title"), TEXT("多人連線"), 48), 0.12f, 600, 64);
	Place(Canvas, MakeLabel(WidgetTree, TEXT("RoomNameHint"), TEXT("房間名稱"), 20), 0.20f, 640, 28);
	RoomNameBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("RoomNameBox"));
	RoomNameBox->SetText(FText::FromString(TEXT("Nightmare 房間")));
	Place(Canvas, RoomNameBox, 0.25f, 640, 44);
	Place(Canvas, MakeLabel(WidgetTree, TEXT("KeywordHint"), TEXT("關鍵字（開房標記／搜尋過濾，留空=全部）"), 20), 0.31f, 640, 28);
	KeywordBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("KeywordBox"));
	KeywordBox->SetText(FText::FromString(UNightmareOnlineSessionSubsystem::DefaultKeyword));
	Place(Canvas, KeywordBox, 0.36f, 640, 44);
	UButton* HostBtn = MakeButton(WidgetTree, TEXT("HostButton"), TEXT("開房"));
	HostBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleHostClicked);
	Place(Canvas, HostBtn, 0.44f, 300, 52);
	UButton* FindBtn = MakeButton(WidgetTree, TEXT("FindButton"), TEXT("搜尋房間"));
	FindBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleFindClicked);
	// Offset find button right of host by re-anchoring position.
	Place(Canvas, FindBtn, 0.44f, 300, 52);
	if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(FindBtn->Slot)) { S->SetPosition(FVector2D(320, 0)); }
	if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(HostBtn->Slot)) { S->SetPosition(FVector2D(-320, 0)); }
	RoomList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("RoomList"));
	Place(Canvas, RoomList, 0.62f, 900, 260);
	StatusText = MakeLabel(WidgetTree, TEXT("StatusText"), TEXT(""), 22);
	Place(Canvas, StatusText, 0.80f, 1000, 36);
	UButton* LeaveBtn = MakeButton(WidgetTree, TEXT("LeaveButton"), TEXT("離開房間"));
	LeaveBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleLeaveClicked);
	Place(Canvas, LeaveBtn, 0.88f, 300, 52);
	if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(LeaveBtn->Slot)) { S->SetPosition(FVector2D(-320, 0)); }
	UButton* BackBtn = MakeButton(WidgetTree, TEXT("BackButton"), TEXT("返回"));
	BackBtn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleBackClicked);
	Place(Canvas, BackBtn, 0.88f, 300, 52);
	if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(BackBtn->Slot)) { S->SetPosition(FVector2D(320, 0)); }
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
void UNightmareMultiplayerMenuWidget::RefreshRooms()
{
	if (!RoomList || !WidgetTree) { return; }
	RoomList->ClearChildren();
	RoomSearchIndices.Reset();
	RoomButtonIndex.Reset();
	UNightmareOnlineSessionSubsystem* Net = GetNet(this);
	if (!Net) { return; }
	int32 Row = 0;
	for (const FNightmareRoomInfo& Room : Net->GetRooms())
	{
		const FString Label = FString::Printf(TEXT("%s｜房主 %s｜%d/%d 人｜%d ms｜關鍵字 %s（點此加入）"),
			*Room.RoomName, *Room.HostName, Room.CurrentPlayers, Room.MaxPlayers, Room.PingMs, *Room.Keyword);
		UButton* Btn = MakeButton(WidgetTree, *FString::Printf(TEXT("RoomRow_%d"), Row), Label);
		const int32 SearchIndex = Room.SearchIndex;
		RoomButtonIndex.Add(Btn->GetFName(), SearchIndex);
		Btn->OnClicked.AddDynamic(this, &UNightmareMultiplayerMenuWidget::HandleRoomRowClicked);
		RoomList->AddChild(Btn);
		RoomSearchIndices.Add(SearchIndex);
		++Row;
	}
	if (Row == 0)
	{
		RoomList->AddChild(MakeLabel(WidgetTree, TEXT("NoRooms"), TEXT("（尚無房間，按「搜尋房間」）"), 22));
	}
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
void UNightmareMultiplayerMenuWidget::HandleBackClicked() { OnBackClicked.Broadcast(); }

void UNightmareMultiplayerMenuWidget::HandleRoomRowClicked()
{
	// Dynamic button delegate carries no payload; recover the row from the
	// focused/hovered button name recorded at build time. Fallback: first room.
	int32 SearchIndex = RoomSearchIndices.Num() > 0 ? RoomSearchIndices[0] : -1;
	if (RoomList)
	{
		for (UWidget* Child : RoomList->GetAllChildren())
		{
			if (UButton* Btn = Cast<UButton>(Child))
			{
				if (Btn->IsHovered() || Btn->HasKeyboardFocus())
				{
					if (const int32* Found = RoomButtonIndex.Find(Btn->GetFName()))
					{
						SearchIndex = *Found;
					}
					break;
				}
			}
		}
	}
	if (SearchIndex >= 0)
	{
		if (UNightmareOnlineSessionSubsystem* Net = GetNet(this)) { Net->JoinRoom(SearchIndex); }
	}
}
