// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareSpectatorHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicStyle.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "NightmareCompanionActor.h"
#include "NightmareDevCharacter.h"

namespace NightmareSpectatorHudPrivate
{
	static UTextBlock* MakeLabel(UWidgetTree* Tree, const FName& Name, int32 FontSize,
		const FLinearColor& Color, int32 LetterSpacing = 0)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = NightmareGothicFonts::ChineseFont(FontSize);
		Font.LetterSpacing = LetterSpacing;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetJustification(ETextJustify::Center);
		Text->SetShadowOffset(FVector2D(2.0f, 2.0f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Text;
	}

	// Top-centre stack below the survivor HUD clock, which stays
	// visible while spectating (teammate bars / toasts / timer all
	// remain; only the dead player's own ledger is hidden).
	static void AnchorTopCenter(UCanvasPanelSlot* CanvasSlot, const FVector2D& Size, float TopOffset)
	{
		CanvasSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		CanvasSlot->SetSize(Size);
		CanvasSlot->SetPosition(FVector2D(0.0f, TopOffset));
	}
}

void UNightmareSpectatorHudWidget::SetStatusText(const FString& InStatus)
{
	PendingStatus = InStatus;
	if (StatusTextBlock && !bPossessionShown)
	{
		StatusTextBlock->SetText(FText::FromString(InStatus));
	}
}

void UNightmareSpectatorHudWidget::SetPossessionState(
	bool bPossessing, const FString& Detail, bool bShowPlayerMarkers)
{
	bPossessionShown = bPossessing;
	bPlayerMarkersShown = bPossessing && bShowPlayerMarkers;
	PendingPossessionDetail = Detail;
	if (TitleTextBlock)
	{
		TitleTextBlock->SetText(FText::FromString(
			bPossessing ? TEXT("控制中") : TEXT("觀察者模式")));
	}
	if (StatusTextBlock)
	{
		StatusTextBlock->SetText(FText::FromString(
			bPossessing ? Detail : PendingStatus));
	}
	RefreshSigns();
	if (bPossessing && !bPlayerMarkersShown)
	{
		for (UTextBlock* Marker : MarkerLabels)
		{
			if (Marker) { Marker->SetVisibility(ESlateVisibility::Collapsed); }
		}
		VisibleMarkerCount = 0;
	}
}

void UNightmareSpectatorHudWidget::ResetObserverState()
{
	bPossessionShown = false;
	bPlayerMarkersShown = false;
	PendingPossessionDetail.Reset();
	bGrabFeedbackShown = false;
	Channel01Shown = 0.0f;
	Hold01Shown = 0.0f;
	bCanPossessShown = false;
	bGrabAvailableShown = false;
	bPunchAvailableShown = false;
	bPunchActiveShown = false;
	PunchHitsShown = 0;
	if (TitleTextBlock)
	{
		TitleTextBlock->SetText(FText::FromString(TEXT("觀察者模式")));
	}
	if (StatusTextBlock)
	{
		StatusTextBlock->SetText(FText::FromString(PendingStatus));
	}
	RefreshSigns();
}

FString UNightmareSpectatorHudWidget::GetTitleTextForHud() const
{
	return TitleTextBlock ? TitleTextBlock->GetText().ToString()
		: (bPossessionShown ? TEXT("控制中") : TEXT("觀察者模式"));
}

FString UNightmareSpectatorHudWidget::GetStatusTextForHud() const
{
	return StatusTextBlock ? StatusTextBlock->GetText().ToString()
		: (bPossessionShown ? PendingPossessionDetail : PendingStatus);
}

bool UNightmareSpectatorHudWidget::AreSignsVisibleForHud() const
{
	if (bPossessionShown || SignPanels.Num() < 3) { return false; }
	for (const TObjectPtr<UCanvasPanel>& Panel : SignPanels)
	{
		if (!Panel || Panel->GetVisibility() == ESlateVisibility::Collapsed)
		{
			return false;
		}
	}
	return true;
}

TSharedRef<SWidget> UNightmareSpectatorHudWidget::RebuildWidget()
{
	using namespace NightmareSpectatorHudPrivate;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	UTextBlock* Title = MakeLabel(WidgetTree, TEXT("SpectatorTitle"), 40,
		FLinearColor(0.88f, 0.80f, 0.64f, 1.0f), 160);
	TitleTextBlock = Title;
	Title->SetText(FText::FromString(
		bPossessionShown ? TEXT("控制中") : TEXT("觀察者模式")));
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Title))
	{
		AnchorTopCenter(CanvasSlot, FVector2D(640.0f, 56.0f), 104.0f);
	}

	UBorder* Divider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SpectatorDivider"));
	Divider->SetBrushColor(NightmareGothicStyle::Hairline());
	Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Divider))
	{
		AnchorTopCenter(CanvasSlot, FVector2D(360.0f, 1.0f), 166.0f);
	}

	StatusTextBlock = MakeLabel(WidgetTree, TEXT("SpectatorStatus"), 26,
		FLinearColor(0.82f, 0.86f, 0.90f, 1.0f), 40);
	StatusTextBlock->SetText(FText::FromString(
		bPossessionShown ? PendingPossessionDetail : PendingStatus));
	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(StatusTextBlock))
	{
		AnchorTopCenter(CanvasSlot, FVector2D(640.0f, 38.0f), 176.0f);
	}

	// Ally marker pool (observer phase): through-wall labels with
	// distance, clamped to the screen edge with an arrow when the
	// ally is off-screen/behind, so a dead player can always find
	// teammates to possess (PIE 2026-12-29: whole-map search failed).
	MarkerLabels.Reset();
	for (int32 i = 0; i < 8; ++i)
	{
		UTextBlock* Marker = MakeLabel(WidgetTree,
			*FString::Printf(TEXT("AllyMarker%d"), i), 36,
			FLinearColor(0.45f, 1.0f, 0.55f, 1.0f));
		Marker->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(Marker))
		{
			CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
			CanvasSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			CanvasSlot->SetSize(FVector2D(220.0f, 34.0f));
			CanvasSlot->SetPosition(FVector2D(-500.0f, -500.0f));
		}
		MarkerLabels.Add(Marker);
	}

	// Three-sign observer HUD (user 2026-12-30): GRAB left,
	// POSSESS right, BREAK bottom-centre -- Soul Sacrifice
	// save/sacrifice layout. Big pictogram + word + key teaches the
	// verb by itself, so the bottom-right tutorial list is gone.
	// Dim = cannot interact now, lit = in range, glow+shake = using.
	// Side signs sit at 15%/85% width rather than hugging the
	// viewport edges, reserving the outer margins for later art.
	SignPanels.Reset(); SignBacks.Reset(); SignIcons.Reset();
	SignWords.Reset(); SignKeys.Reset();
	struct FSignDef { const TCHAR* Icon; const TCHAR* Word; const TCHAR* Key;
		FAnchors Anchor; FVector2D Align; FVector2D Pos; FVector2D Size; };
	const FSignDef Defs[3] = {
		{ TEXT("><"), TEXT("GRAB"), TEXT("HOLD LMB"),
			FAnchors(0.15f, 0.5f, 0.15f, 0.5f), FVector2D(0.5f, 0.5f),
			FVector2D(0.0f, 118.0f), FVector2D(200.0f, 172.0f) },
		{ TEXT("<>"), TEXT("POSSESS"), TEXT("HOLD RMB"),
			FAnchors(0.85f, 0.5f, 0.85f, 0.5f), FVector2D(0.5f, 0.5f),
			FVector2D(0.0f, 118.0f), FVector2D(230.0f, 172.0f) },
		{ TEXT("X"), TEXT("BREAK"), TEXT("LMB ITEM"),
			FAnchors(0.5f, 1.0f, 0.5f, 1.0f), FVector2D(0.5f, 1.0f),
			FVector2D(0.0f, -14.0f), FVector2D(210.0f, 156.0f) },
	};
	for (int32 i = 0; i < 3; ++i)
	{
		UCanvasPanel* Panel = WidgetTree->ConstructWidget<UCanvasPanel>(
			UCanvasPanel::StaticClass(), *FString::Printf(TEXT("ObserverSign%d"), i));
		Panel->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Panel))
		{
			PanelSlot->SetAnchors(Defs[i].Anchor);
			PanelSlot->SetAlignment(Defs[i].Align);
			PanelSlot->SetPosition(Defs[i].Pos);
			PanelSlot->SetSize(Defs[i].Size);
		}
		UBorder* Back = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), *FString::Printf(TEXT("ObserverSignBack%d"), i));
		Back->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.45f));
		Back->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* BackSlot = Panel->AddChildToCanvas(Back))
		{
			BackSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			BackSlot->SetOffsets(FMargin(0.0f));
		}
		UTextBlock* Icon = MakeLabel(WidgetTree,
			*FString::Printf(TEXT("ObserverSignIcon%d"), i), 64,
			FLinearColor(0.55f, 0.50f, 0.40f, 0.6f));
		Icon->SetFont(NightmareGothicFonts::TitleFont(64));
		Icon->SetText(FText::FromString(Defs[i].Icon));
		if (UCanvasPanelSlot* IconSlot = Panel->AddChildToCanvas(Icon))
		{
			IconSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
			IconSlot->SetAlignment(FVector2D(0.5f, 0.0f));
			IconSlot->SetPosition(FVector2D(0.0f, 6.0f));
			IconSlot->SetSize(FVector2D(220.0f, 76.0f));
		}
		UTextBlock* Word = MakeLabel(WidgetTree,
			*FString::Printf(TEXT("ObserverSignWord%d"), i), 38,
			FLinearColor(0.55f, 0.50f, 0.40f, 0.6f), 120);
		Word->SetFont(NightmareGothicFonts::SerifFont(38));
		Word->SetText(FText::FromString(Defs[i].Word));
		if (UCanvasPanelSlot* WordSlot = Panel->AddChildToCanvas(Word))
		{
			WordSlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
			WordSlot->SetAlignment(FVector2D(0.5f, 0.0f));
			WordSlot->SetPosition(FVector2D(0.0f, 88.0f));
			WordSlot->SetSize(FVector2D(230.0f, 48.0f));
		}
		UTextBlock* Key = MakeLabel(WidgetTree,
			*FString::Printf(TEXT("ObserverSignKey%d"), i), 19,
			FLinearColor(0.55f, 0.50f, 0.40f, 0.6f), 100);
		Key->SetFont(NightmareGothicFonts::SerifFont(19));
		Key->SetText(FText::FromString(Defs[i].Key));
		if (UCanvasPanelSlot* KeySlot = Panel->AddChildToCanvas(Key))
		{
			KeySlot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
			KeySlot->SetAlignment(FVector2D(0.5f, 0.0f));
			KeySlot->SetPosition(FVector2D(0.0f, 140.0f));
			KeySlot->SetSize(FVector2D(230.0f, 28.0f));
		}
		SignPanels.Add(Panel); SignBacks.Add(Back); SignIcons.Add(Icon);
		SignWords.Add(Word); SignKeys.Add(Key);
	}
	RefreshSigns();
	return Super::RebuildWidget();
}

void UNightmareSpectatorHudWidget::SetGrabFeedback(bool bGrabbing, float Channel01, float HoldRemaining01, bool bCanPossess)
{
	bGrabFeedbackShown = bGrabbing;
	Channel01Shown = FMath::Clamp(Channel01, 0.0f, 1.0f);
	Hold01Shown = FMath::Clamp(HoldRemaining01, 0.0f, 1.0f);
	bCanPossessShown = bCanPossess;
	RefreshSigns();
}

void UNightmareSpectatorHudWidget::SetPunchFeedback(int32 Hits, bool bActive)
{
	PunchHitsShown = Hits;
	bPunchActiveShown = bActive;
	RefreshSigns();
}

void UNightmareSpectatorHudWidget::SetSignAvailability(bool bGrabAvailable, bool bPunchAvailable)
{
	bGrabAvailableShown = bGrabAvailable;
	bPunchAvailableShown = bPunchAvailable;
	RefreshSigns();
}

void UNightmareSpectatorHudWidget::RefreshSigns()
{
	// State per sign: 0 dim (cannot interact), 1 lit (in range),
	// 2 active (being used: glow pulse + shake in NativeTick).
	GrabSignState = bGrabFeedbackShown ? 2 : (bGrabAvailableShown ? 1 : 0);
	const bool bChanneling = bGrabFeedbackShown && Channel01Shown > 0.01f;
	PossessSignState = bChanneling ? 2
		: (bGrabFeedbackShown && bCanPossessShown ? 1 : 0);
	BreakSignState = bPunchActiveShown ? 2 : (bPunchAvailableShown ? 1 : 0);
	const int32 States[3] = { GrabSignState, PossessSignState, BreakSignState };
	const FLinearColor LitColors[3] = {
		FLinearColor(0.45f, 1.0f, 0.55f, 1.0f),   // GRAB green
		FLinearColor(1.0f, 0.45f, 0.35f, 1.0f),   // POSSESS blood red
		FLinearColor(1.0f, 0.72f, 0.30f, 1.0f),   // BREAK amber
	};
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	const float Pulse = 0.78f + 0.22f * FMath::Sin(T * 11.0f);
	for (int32 i = 0; i < 3 && i < SignPanels.Num(); ++i)
	{
		const int32 State = States[i];
		const FLinearColor Dim(0.55f, 0.50f, 0.40f, 0.45f);
		FLinearColor Col = Dim;
		if (State == 1) { Col = LitColors[i]; }
		if (State == 2)
		{
			Col = LitColors[i] * Pulse;
			Col.A = 1.0f;
		}
		if (SignIcons.IsValidIndex(i) && SignIcons[i])
		{ SignIcons[i]->SetColorAndOpacity(FSlateColor(Col)); }
		if (SignWords.IsValidIndex(i) && SignWords[i])
		{ SignWords[i]->SetColorAndOpacity(FSlateColor(Col)); }
		if (SignKeys.IsValidIndex(i) && SignKeys[i])
		{ SignKeys[i]->SetColorAndOpacity(FSlateColor(Col)); }
		if (SignBacks.IsValidIndex(i) && SignBacks[i])
		{
			SignBacks[i]->SetBrushColor(State == 0
				? FLinearColor(0.02f, 0.02f, 0.02f, 0.32f)
				: FLinearColor(LitColors[i].R * 0.16f, LitColors[i].G * 0.16f,
					LitColors[i].B * 0.16f, State == 2 ? 0.55f : 0.38f));
		}
		if (SignPanels.IsValidIndex(i) && SignPanels[i])
		{
			// Active sign shakes; others sit still. Possession hides
			// the signs entirely (full player HUD takes over).
			const FVector2D Shake = State == 2
				? FVector2D(FMath::Sin(T * 67.0f + i * 2.1f) * 3.5f,
					FMath::Cos(T * 83.0f + i * 1.3f) * 2.5f)
				: FVector2D::ZeroVector;
			SignPanels[i]->SetRenderTranslation(Shake);
			SignPanels[i]->SetVisibility(bPossessionShown
				? ESlateVisibility::Collapsed
				: ESlateVisibility::HitTestInvisible);
		}
	}
	if (SignKeys.Num() >= 3)
	{
		if (SignKeys[1])
		{
			SignKeys[1]->SetText(FText::FromString(bChanneling
				? FString::Printf(TEXT("POSSESSING %.0f%%"), Channel01Shown * 100.0f)
				: (bGrabFeedbackShown && !bCanPossessShown)
					? TEXT("HOLD RMB [--]")
					: TEXT("HOLD RMB")));
		}
		if (SignKeys[2])
		{
			SignKeys[2]->SetText(FText::FromString(bPunchActiveShown
				? FString::Printf(TEXT("LMB ITEM [%d/3]"), PunchHitsShown)
				: TEXT("LMB ITEM")));
		}
		if (SignKeys[0])
		{
			SignKeys[0]->SetText(FText::FromString(bGrabFeedbackShown
				? TEXT("HOLD LMB [OK]") : TEXT("HOLD LMB")));
		}
	}
}

FVector2D UNightmareSpectatorHudWidget::ClampMarkerToEdge(
	FVector2D Pos, FVector2D Size, float Margin, bool& bOutClamped)
{
	const FVector2D Clamped(
		FMath::Clamp(Pos.X, Margin, FMath::Max(Margin, Size.X - Margin)),
		FMath::Clamp(Pos.Y, Margin, FMath::Max(Margin, Size.Y - Margin)));
	bOutClamped = !Clamped.Equals(Pos, 0.5f);
	return Clamped;
}

void UNightmareSpectatorHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshSigns(); // active-sign glow pulse + shake
	UpdateAllyMarkers(MyGeometry.GetLocalSize());
}

void UNightmareSpectatorHudWidget::UpdateAllyMarkers(FVector2D InGeomSize)
{
	if (bPossessionShown && !bPlayerMarkersShown)
	{
		VisibleMarkerCount = 0;
		for (UTextBlock* Marker : MarkerLabels)
		{
			if (Marker) { Marker->SetVisibility(ESlateVisibility::Collapsed); }
		}
		return;
	}
	VisibleMarkerCount = 0;
	APlayerController* PC = GetOwningPlayer();
	UWorld* World = GetWorld();
	if (!PC || !World || MarkerLabels.IsEmpty())
	{
		static float LastMarkerDiag = -10.0f;
		const float DiagNow = World ? World->GetTimeSeconds() : 0.0f;
		if (DiagNow - LastMarkerDiag > 2.0f)
		{
			LastMarkerDiag = DiagNow;
			UE_LOG(LogTemp, Warning, TEXT("ALLY_MARKER diag pc=%d world=%d labels=%d"),
				PC ? 1 : 0, World ? 1 : 0, MarkerLabels.Num());
		}
		return;
	}
	int32 ViewX = 0, ViewY = 0;
	PC->GetViewportSize(ViewX, ViewY);
	FVector2D GeomSize = InGeomSize;
	// Headless/NullRHI acceptance reports a 0 viewport; markers must
	// still compute (and count) against the design resolution.
	if (ViewX <= 0 || ViewY <= 0) { ViewX = 1280; ViewY = 720; }
	if (GeomSize.X <= 0.0f || GeomSize.Y <= 0.0f) { GeomSize = FVector2D(1280.0f, 720.0f); }
	const FVector CamLoc = PC->PlayerCameraManager
		? PC->PlayerCameraManager->GetCameraLocation() : PC->GetPawn()->GetActorLocation();
	const FRotator CamRot = PC->PlayerCameraManager
		? PC->PlayerCameraManager->GetCameraRotation() : PC->GetControlRotation();
	const FVector CamFwd = CamRot.Vector();
	const FVector CamRight = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Y);
	const FVector CamUp = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Z);

	struct FAlly { FVector Loc; FString Label; };
	TArray<FAlly> Allies;
	for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
	{
		// Frozen or not: the marker exists so the observer can find
		// the ally; capture harness freezes actors and PIE pauses
		// must not blank it.
		Allies.Add({It->GetActorLocation(),
			FString::Printf(TEXT("NPC %d"), It->GetSlotIndex())});
	}
	for (TActorIterator<ANightmareDevCharacter> It(World); It; ++It)
	{
		if (*It != PC->GetPawn())
		{
			// Hunting as a possessed enemy they are prey, not
			// teammates: label them 玩家 (PIE 2026-12-30).
			Allies.Add({It->GetActorLocation(),
				bPlayerMarkersShown ? TEXT("玩家") : TEXT("隊友")});
		}
	}

	for (int32 i = 0; i < MarkerLabels.Num(); ++i)
	{
		UTextBlock* Marker = MarkerLabels[i];
		if (!Marker || i >= Allies.Num())
		{
			if (Marker) { Marker->SetVisibility(ESlateVisibility::Collapsed); }
			continue;
		}
		const FVector Target = Allies[i].Loc + FVector(0.0f, 0.0f, 130.0f);
		const FVector ToTarget = Target - CamLoc;
		const float DistM = ToTarget.Size() / 100.0f;
		FVector2D Screen;
		const bool bProjected = PC->ProjectWorldLocationToScreen(Target, Screen, false);
		const bool bBehind = FVector::DotProduct(CamFwd, ToTarget) <= 0.0f;
		FVector2D Pos;
		if (bProjected && !bBehind)
		{
			Pos = FVector2D(Screen.X / ViewX * GeomSize.X, Screen.Y / ViewY * GeomSize.Y);
		}
		else
		{
			// Behind camera: direction from camera-space signs.
			const float Right = FVector::DotProduct(CamRight, ToTarget);
			const float Up = FVector::DotProduct(CamUp, ToTarget);
			Pos = FVector2D(GeomSize.X * 0.5f + FMath::Sign(Right) * GeomSize.X,
				GeomSize.Y * 0.5f - FMath::Sign(Up) * GeomSize.Y * 0.5f);
			if (FMath::Abs(Right) < 1.0f) { Pos.X = GeomSize.X * 0.5f; }
		}
		bool bClamped = false;
		const FVector2D ClampedPos = ClampMarkerToEdge(Pos, GeomSize, 110.0f, bClamped);
		FString Arrow;
		if (bClamped || bBehind)
		{
			const FVector2D FromCentre = ClampedPos - GeomSize * 0.5f;
			if (FMath::Abs(FromCentre.X) >= FMath::Abs(FromCentre.Y))
			{
				Arrow = FromCentre.X >= 0.0f ? TEXT("> ") : TEXT("< ");
			}
			else
			{
				Arrow = FromCentre.Y >= 0.0f ? TEXT("v ") : TEXT("^ ");
			}
		}
		Marker->SetText(FText::FromString(FString::Printf(
			TEXT("%s%s %.0fm"), *Arrow, *Allies[i].Label, DistM)));
		// Observer markers read ally-green; while hunting in a
		// possessed enemy they turn blood red (prey, not friends).
		Marker->SetColorAndOpacity(FSlateColor(bPlayerMarkersShown
			? FLinearColor(1.0f, 0.45f, 0.35f, 1.0f)
			: FLinearColor(0.45f, 1.0f, 0.55f, 1.0f)));
		if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Marker->Slot))
		{
			CanvasSlot->SetPosition(ClampedPos);
		}
		Marker->SetVisibility(ESlateVisibility::HitTestInvisible);
		++VisibleMarkerCount;
		static float LastMarkerLog = -10.0f;
		const float NowSec = World->GetTimeSeconds();
		if (i == 0 && NowSec - LastMarkerLog > 0.5f)
		{
			LastMarkerLog = NowSec;
			UE_LOG(LogTemp, Display,
				TEXT("ALLY_MARKER label=%s dist=%.0fm pos=(%.0f,%.0f) geom=(%.0f,%.0f) view=%dx%d behind=%d clamped=%d"),
				*Allies[i].Label, DistM, ClampedPos.X, ClampedPos.Y,
				GeomSize.X, GeomSize.Y, ViewX, ViewY,
				bBehind ? 1 : 0, bClamped ? 1 : 0);
		}
	}
}
