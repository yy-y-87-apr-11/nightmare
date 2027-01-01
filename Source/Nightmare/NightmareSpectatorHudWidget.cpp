// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareSpectatorHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "NightmareGothicFonts.h"
#include "NightmareGothicStyle.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "NightmareCompanionActor.h"
#include "NightmareDevCharacter.h"
#include "NightmareStaminaComponent.h"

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
	bLeapHudShown = false;
	LeapChargeShown = 0.0f;
	LeapCooldownShown = 0.0f;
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

	// Observer HUD (2026-12-31 user revision): two WHOLE hands,
	// palms facing the screen centre, at least half the viewport
	// tall, on a layer BELOW the rest of the HUD (ZOrder -10).
	// GRAB left hand, POSSESS right hand; BREAK has NO centre
	// hands -- both side hands fist to show punching an item,
	// only the BREAK word/count remains bottom-centre.
	SignPanels.Reset(); SignBacks.Reset(); SignIcons.Reset();
	SignWords.Reset(); SignKeys.Reset();
	// Hand-bone sprites (CC0 Mint Human Hand Bones, rendered by
	// Scripts/make_observer_hand_sprites.py): palms face the SCREEN
	// CENTRE (left palm right, right palm left), not the player's
	// face -- side silhouettes framing the centre, Soul Sacrifice
	// save/sacrifice layout (2026-12-31 user correction).
	HandTextures.Reset();
	for (const TCHAR* Side : { TEXT("L"), TEXT("R") })
	{
		for (const TCHAR* Pose : { TEXT("Open"), TEXT("Curl"), TEXT("Fist") })
		{
			HandTextures.Add(LoadObject<UTexture2D>(nullptr,
				*FString::Printf(TEXT("/Game/UI/ObserverHands/T_Hand%s_%s.T_Hand%s_%s"),
					Pose, Side, Pose, Side)));
		}
	}
	HandImages.Reset(); HandGlowImages.Reset();
	struct FSignDef { const TCHAR* Icon; const TCHAR* Word; const TCHAR* Key;
		FAnchors Anchor; FVector2D Align; FVector2D Pos; FVector2D Size; };
	const FSignDef Defs[3] = {
		{ TEXT("><"), TEXT("GRAB"), TEXT("HOLD LMB"),
			FAnchors(0.0f, 1.0f, 0.0f, 1.0f), FVector2D(0.0f, 1.0f),
			FVector2D(-30.0f, 0.0f), FVector2D(640.0f, 1080.0f) },
		{ TEXT("<>"), TEXT("POSSESS"), TEXT("HOLD RMB"),
			FAnchors(1.0f, 1.0f, 1.0f, 1.0f), FVector2D(1.0f, 1.0f),
			FVector2D(30.0f, 0.0f), FVector2D(640.0f, 1080.0f) },
		{ TEXT("X"), TEXT("BREAK"), TEXT("LMB ITEM"),
			FAnchors(0.5f, 1.0f, 0.5f, 1.0f), FVector2D(0.5f, 1.0f),
			FVector2D(0.0f, -30.0f), FVector2D(360.0f, 112.0f) },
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
			// Hands below HUD text/markers; BREAK word above hands.
			PanelSlot->SetZOrder(i < 2 ? -10 : 0);
		}
		UBorder* Back = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), *FString::Printf(TEXT("ObserverSignBack%d"), i));
		Back->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
		Back->SetVisibility(ESlateVisibility::Collapsed); // no box frame: hands ARE the sign
		if (UCanvasPanelSlot* BackSlot = Panel->AddChildToCanvas(Back))
		{
			BackSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			BackSlot->SetOffsets(FMargin(0.0f));
		}
		if (i < 2)
		{
			UImage* Glow = WidgetTree->ConstructWidget<UImage>(
				UImage::StaticClass(), *FString::Printf(TEXT("ObserverHandGlow%d"), i));
			Glow->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UTexture2D* Tex = HandTextures.IsValidIndex(i * 3) ? HandTextures[i * 3].Get() : nullptr)
			{ Glow->SetBrushFromTexture(Tex, false); }
			if (UCanvasPanelSlot* GlowSlot = Panel->AddChildToCanvas(Glow))
			{
				GlowSlot->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
				GlowSlot->SetAlignment(FVector2D(0.5f, 1.0f));
				// Hands hug the outer sides and the bottom edge
				// (2026-12-31): little side margin, wrist cut hidden
				// by the bottom edge so no forearm needs drawing.
				GlowSlot->SetPosition(FVector2D(i == 0 ? -130.0f : 130.0f, 55.0f));
				GlowSlot->SetSize(FVector2D(760.0f, 1040.0f));
			}
			HandGlowImages.Add(Glow);
			UImage* Hand = WidgetTree->ConstructWidget<UImage>(
				UImage::StaticClass(), *FString::Printf(TEXT("ObserverHand%d"), i));
			Hand->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UTexture2D* Tex = HandTextures.IsValidIndex(i * 3) ? HandTextures[i * 3].Get() : nullptr)
			{
				Hand->SetBrushFromTexture(Tex, false);
			}
			if (UCanvasPanelSlot* HandSlot = Panel->AddChildToCanvas(Hand))
			{
				HandSlot->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
				HandSlot->SetAlignment(FVector2D(0.5f, 1.0f));
				HandSlot->SetPosition(FVector2D(i == 0 ? -130.0f : 130.0f, 55.0f)); // outer side + bottom edge, see glow slot
				HandSlot->SetSize(FVector2D(710.0f, 980.0f));
			}
			HandImages.Add(Hand);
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
			WordSlot->SetAnchors(FAnchors(0.5f, i < 2 ? 1.0f : 0.0f, 0.5f, i < 2 ? 1.0f : 0.0f));
			WordSlot->SetAlignment(FVector2D(0.5f, i < 2 ? 1.0f : 0.0f));
			WordSlot->SetPosition(FVector2D(0.0f, i < 2 ? -96.0f : 0.0f));
			WordSlot->SetSize(FVector2D(230.0f, 48.0f));
		}
		UTextBlock* Key = MakeLabel(WidgetTree,
			*FString::Printf(TEXT("ObserverSignKey%d"), i), 19,
			FLinearColor(0.55f, 0.50f, 0.40f, 0.6f), 100);
		Key->SetFont(NightmareGothicFonts::SerifFont(19));
		Key->SetText(FText::FromString(Defs[i].Key));
		if (UCanvasPanelSlot* KeySlot = Panel->AddChildToCanvas(Key))
		{
			KeySlot->SetAnchors(FAnchors(0.5f, i < 2 ? 1.0f : 0.0f, 0.5f, i < 2 ? 1.0f : 0.0f));
			KeySlot->SetAlignment(FVector2D(0.5f, i < 2 ? 1.0f : 0.0f));
			KeySlot->SetPosition(FVector2D(0.0f, i < 2 ? -52.0f : 54.0f));
			KeySlot->SetSize(FVector2D(230.0f, 28.0f));
		}
		Icon->SetVisibility(ESlateVisibility::Collapsed);
		SignPanels.Add(Panel); SignBacks.Add(Back); SignIcons.Add(Icon);
		SignWords.Add(Word); SignKeys.Add(Key);
	}
	// Leap charge/cooldown bar, bottom-centre above BREAK word.
	LeapLabel = MakeLabel(WidgetTree, TEXT("LeapLabel"), 24,
		FLinearColor(1.0f, 0.72f, 0.30f, 1.0f), 60);
	LeapLabel->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(LeapLabel))
	{
		S->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
		S->SetAlignment(FVector2D(0.5f, 1.0f));
		S->SetPosition(FVector2D(0.0f, -196.0f));
		S->SetSize(FVector2D(560.0f, 34.0f));
		S->SetZOrder(5);
	}
	LeapBarBack = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LeapBarBack"));
	LeapBarBack->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.65f));
	LeapBarBack->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(LeapBarBack))
	{
		S->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
		S->SetAlignment(FVector2D(0.5f, 1.0f));
		S->SetPosition(FVector2D(0.0f, -158.0f));
		S->SetSize(FVector2D(520.0f, 18.0f));
		S->SetZOrder(5);
	}
	LeapBarFill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LeapBarFill"));
	LeapBarFill->SetBrushColor(FLinearColor(1.0f, 0.72f, 0.30f, 0.95f));
	LeapBarFill->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(LeapBarFill))
	{
		S->SetAnchors(FAnchors(0.5f, 1.0f, 0.5f, 1.0f));
		S->SetAlignment(FVector2D(0.0f, 1.0f));
		S->SetPosition(FVector2D(-260.0f, -158.0f));
		S->SetSize(FVector2D(0.0f, 18.0f));
		S->SetZOrder(6);
	}
	RefreshSigns();
	RefreshLeapHud();
	return Super::RebuildWidget();
}

void UNightmareSpectatorHudWidget::SetLeapFeedback(bool bSpecial,
	float Charge01, float Cooldown01, float PreviewDistanceCm)
{
	bLeapHudShown = bSpecial && bPossessionShown;
	LeapChargeShown = FMath::Clamp(Charge01, 0.0f, 1.0f);
	LeapCooldownShown = FMath::Clamp(Cooldown01, 0.0f, 1.0f);
	LeapPreviewCmShown = FMath::Max(0.0f, PreviewDistanceCm);
	RefreshLeapHud();
}
void UNightmareSpectatorHudWidget::RefreshLeapHud()
{
	const ESlateVisibility Vis = bLeapHudShown
		? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (LeapLabel)
	{
		LeapLabel->SetVisibility(Vis);
		if (bLeapHudShown)
		{
			LeapLabel->SetText(FText::FromString(LeapChargeShown > 0.01f
				? FString::Printf(TEXT("LEAP %.1fm"), LeapPreviewCmShown / 100.0f)
				: (LeapCooldownShown > 0.01f
					? FString::Printf(TEXT("LEAP CD %.1fs"), LeapCooldownShown * 5.0f)
					: TEXT("LEAP READY [SPACE]"))));
		}
	}
	if (LeapBarBack) { LeapBarBack->SetVisibility(Vis); }
	if (LeapBarFill)
	{
		LeapBarFill->SetVisibility(Vis);
		// Charging fills amber; cooldown drains as a dim sweep.
		const float Fill01 = LeapChargeShown > 0.01f
			? LeapChargeShown : (1.0f - LeapCooldownShown);
		LeapBarFill->SetBrushColor(LeapChargeShown > 0.01f
			? FLinearColor(1.0f, 0.72f, 0.30f, 0.95f)
			: FLinearColor(0.55f, 0.50f, 0.40f, 0.80f));
		if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(LeapBarFill->Slot))
		{
			S->SetSize(FVector2D(520.0f * Fill01, 18.0f));
		}
	}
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
	if (!bPossessionShown) { bLeapHudShown = false; }
	RefreshLeapHud();
	// State per sign: 0 dim (cannot interact), 1 lit (in range),
	// 2 active (being used: glow pulse + shake in NativeTick).
	GrabSignState = bGrabFeedbackShown ? 2 : (bGrabAvailableShown ? 1 : 0);
	const bool bChanneling = bGrabFeedbackShown && Channel01Shown > 0.01f;
	PossessSignState = bChanneling ? 2
		: (bGrabFeedbackShown && bCanPossessShown ? 1 : 0);
	BreakSignState = bPunchActiveShown ? 2 : (bPunchAvailableShown ? 1 : 0);
	const int32 States[3] = { GrabSignState, PossessSignState, BreakSignState };
	// Hand poses: grabbing curls the left fingers, channeling
	// possess curls the right, punching an item fists BOTH hands
	// forward (scale up + thrust toward centre in the panel loop).
	const bool bPunchPose = bPunchActiveShown
		|| (bPunchAvailableShown && !bGrabAvailableShown && !bGrabFeedbackShown);
	LeftHandPose = bPunchPose ? 2 : (bGrabFeedbackShown ? 1 : 0);
	RightHandPose = bPunchPose ? 2 : (bChanneling ? 1 : 0);
	const int32 HandPoses[2] = { LeftHandPose, RightHandPose };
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
		if (i < 2 && HandImages.IsValidIndex(i) && HandImages[i])
		{
			// Highlight lives on the hand: dim bone when the verb is
			// unavailable, lit tint in range, glowing pulse in use.
			const int32 TexIdx = i * 3 + HandPoses[i];
			if (HandTextures.IsValidIndex(TexIdx) && HandTextures[TexIdx])
			{
				HandImages[i]->SetBrushFromTexture(HandTextures[TexIdx], false);
			}
			FLinearColor HandCol(0.42f, 0.40f, 0.38f, 0.55f);
			if (bPunchPose)
			{
				// Both side fists glow amber with the BREAK sign.
				HandCol = FLinearColor::White * (0.35f * Pulse)
					+ LitColors[2] * (0.75f * Pulse);
				HandCol.A = 1.0f;
			}
			if (State == 1)
			{
				HandCol = FLinearColor::White * 0.55f + LitColors[i] * 0.45f;
				HandCol.A = 0.95f;
			}
			if (State == 2)
			{
				HandCol = FLinearColor::White * (0.35f * Pulse)
					+ LitColors[i] * (0.75f * Pulse);
				HandCol.A = 1.0f;
			}
			HandImages[i]->SetColorAndOpacity(HandCol);
			// Size from viewport geometry (slate units): open/curl
			// hands 70% of screen height, fist 56% -- always at
			// least half the screen tall on screen, any DPI scale.
			// Restored to the fe9eb41 design the user approved
			// (2027-01-01): the 4ee17dc capture calibration
			// (1.17x / 0.85x) filled the whole PIE screen.
			const float ViewH = LastGeomSize.Y > 10.0f ? LastGeomSize.Y : 1440.0f;
			const float HandH = ViewH * (HandPoses[i] == 2 ? 0.40f : 0.70f);
			// Sprite aspects (side-profile palms-to-centre render):
			// fist 236x184, curl 271x279, open 219x350.
			const float Aspect = HandPoses[i] == 2 ? 1.28f
				: HandPoses[i] == 1 ? 0.97f : 0.63f;
			// UImage draws at brush image size, not slot size, when
			// the brush is re-set from texture every refresh -- set
			// brush size + desired size explicitly (capture-proven:
			// slot-only sizing rendered at native texture size).
			const FVector2D HandSize(HandH * Aspect, HandH);
			if (UCanvasPanelSlot* HS = Cast<UCanvasPanelSlot>(HandImages[i]->Slot))
			{ HS->SetSize(HandSize); }
			{
				FSlateBrush Brush = HandImages[i]->GetBrush();
				Brush.SetImageSize(HandSize);
				HandImages[i]->SetBrush(Brush);
				HandImages[i]->SetDesiredSizeOverride(HandSize);
			}
			if (HandGlowImages.IsValidIndex(i) && HandGlowImages[i])
			{
				if (UCanvasPanelSlot* GS = Cast<UCanvasPanelSlot>(HandGlowImages[i]->Slot))
				{ GS->SetSize(HandSize * 1.07f); }
			}
			if (HandGlowImages.IsValidIndex(i) && HandGlowImages[i])
			{
				// Halo: same pose, lit colour, behind the bone.
				if (HandTextures.IsValidIndex(TexIdx) && HandTextures[TexIdx])
				{
					HandGlowImages[i]->SetBrushFromTexture(HandTextures[TexIdx], false);
					FSlateBrush GlowBrush = HandGlowImages[i]->GetBrush();
					GlowBrush.SetImageSize(HandSize * 1.07f);
					HandGlowImages[i]->SetBrush(GlowBrush);
					HandGlowImages[i]->SetDesiredSizeOverride(HandSize * 1.07f);
				}
				FLinearColor GlowCol = (bPunchPose ? LitColors[2] : LitColors[i]);
				GlowCol.A = State == 2 ? 0.55f * Pulse : (State == 1 ? 0.30f : 0.0f);
				if (bPunchPose) { GlowCol.A = (bPunchActiveShown ? 0.55f * Pulse : 0.34f); }
				HandGlowImages[i]->SetColorAndOpacity(GlowCol);
				const float GlowScale = (HandPoses[i] == 2 ? 1.10f : 1.05f);
				HandGlowImages[i]->SetRenderTransformPivot(FVector2D(0.5f, 0.95f));
				HandGlowImages[i]->SetRenderScale(FVector2D(GlowScale, GlowScale));
			}
			// Fist thrusts forward: scale up around the wrist.
			// Capture-proven: slot/brush sizing renders at ~half the
			// requested height in this HUD, so scale around the wrist
			// to land the visible hand at >=half the screen height.
			const float HandScale = HandPoses[i] == 2 ? 1.10f : 1.05f;
			HandImages[i]->SetRenderTransformPivot(FVector2D(0.5f, 0.95f));
			HandImages[i]->SetRenderScale(FVector2D(HandScale, HandScale));
			// Fingertips lean toward the screen centre; the sprite
			// already bakes in 8deg (fist 45deg thrust), so only a
			// small extra lean here.
			const float Lean = HandPoses[i] == 2 ? 0.0f : 3.0f;
			HandImages[i]->SetRenderTransformAngle(i == 0 ? Lean : -Lean);
			if (HandGlowImages.IsValidIndex(i) && HandGlowImages[i])
			{
				HandGlowImages[i]->SetRenderTransformPivot(FVector2D(0.5f, 0.95f));
				HandGlowImages[i]->SetRenderTransformAngle(i == 0 ? Lean : -Lean);
			}
		}
		if (SignPanels.IsValidIndex(i) && SignPanels[i])
		{
			// Active sign shakes; others sit still. Possession hides
			// the signs entirely (full player HUD takes over).
			FVector2D Shake = State == 2
				? FVector2D(FMath::Sin(T * 67.0f + i * 2.1f) * 3.5f,
					FMath::Cos(T * 83.0f + i * 1.3f) * 2.5f)
				: FVector2D::ZeroVector;
			if (bPunchActiveShown && i < 2)
			{
				// Both fists punch toward the screen centre.
				Shake += FVector2D(i == 0 ? 34.0f : -34.0f, -16.0f);
			}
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
			SignKeys[2]->SetText(FText::FromString(
				(bPunchActiveShown || PunchHitsShown > 0)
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
	if (MyGeometry.GetLocalSize().Y > 10.0f
		&& !MyGeometry.GetLocalSize().Equals(LastGeomSize, 1.0f))
	{
		LastGeomSize = MyGeometry.GetLocalSize();
	}
	RefreshSigns(); // active-sign glow pulse + shake
	UpdateAllyMarkers(MyGeometry.GetLocalSize());
}

void UNightmareSpectatorHudWidget::UpdateAllyMarkers(FVector2D InGeomSize)
{
	if (InGeomSize.Y > 10.0f && !InGeomSize.Equals(LastGeomSize, 1.0f))
	{
		LastGeomSize = InGeomSize;
		RefreshSigns();
	}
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
		// Living allies only: a depleted companion is dead (its
		// actor may linger), and a human-controlled slot is the
		// player character below, not an NPC. Frozen or not, a
		// living ally keeps its marker (capture harness freezes
		// actors and PIE pauses must not blank it).
		const UNightmareStaminaComponent* Stamina = It->GetStamina();
		if (It->IsHumanControlled()
			|| (Stamina && (Stamina->IsDepleted()
				|| Stamina->GetCurrentStamina() <= 0.0f)))
		{
			continue;
		}
		Allies.Add({It->GetActorLocation(),
			FString::Printf(TEXT("NPC %d"), It->GetSlotIndex())});
	}
	for (TActorIterator<ANightmareDevCharacter> It(World); It; ++It)
	{
		if (*It == PC->GetPawn() || It->IsDeathFallActive())
		{
			continue;
		}
		// Living players only (PIE 2026-12-31: the dead player
		// stayed marked 玩家 while hunting in a possessed enemy).
		// Death leaves the body in the world (dying fall / corpse)
		// with depleted stamina; it may not keep a marker. Note
		// the controller's PlayerState is NOT the test: a living
		// possessed-companion body is driven by an eliminated
		// observer and must stay marked for everyone else.
		const UNightmareStaminaComponent* Stamina =
			It->GetNightmareStamina();
		if (Stamina && (Stamina->IsDepleted()
			|| Stamina->GetCurrentStamina() <= 0.0f))
		{
			continue;
		}
		// Hunting as a possessed enemy they are prey, not
		// teammates: label them 玩家 (PIE 2026-12-30).
		Allies.Add({It->GetActorLocation(),
			bPlayerMarkersShown ? TEXT("玩家") : TEXT("隊友")});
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
