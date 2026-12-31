// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareHudLayout.h"

#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "NightmareItemPresentation.h"

FLinearColor UNightmareHudLayout::HeadFillColor()
{
	return FLinearColor(0.85f, 0.12f, 0.10f, 1.0f); // gothic blood
}

FLinearColor UNightmareHudLayout::TailFillColor()
{
	return FLinearColor(0.45f, 0.04f, 0.05f, 1.0f); // dried blood
}

FLinearColor UNightmareHudLayout::ReservedBlockColor()
{
	return FLinearColor(0.10f, 0.09f, 0.09f, 0.35f);
}

FLinearColor UNightmareHudLayout::DimBlockColor(const FLinearColor& FillColor)
{
	return FLinearColor(0.05f, 0.03f, 0.03f, 0.55f); // spent segment, near-black
}

FLinearColor UNightmareHudLayout::EmptyInventoryFillColor()
{
	return FLinearColor(0.03f, 0.025f, 0.03f, 0.72f);
}

FLinearColor UNightmareHudLayout::OccupiedInventoryFillColor(ENightmareItemEffectType EffectType)
{
	switch (EffectType)
	{
	case ENightmareItemEffectType::Speed:
		return FLinearColor(0.07f, 0.17f, 0.19f, 0.92f); // muted teal
	case ENightmareItemEffectType::Jump:
		return FLinearColor(0.24f, 0.13f, 0.05f, 0.92f); // ember
	default:
		return FLinearColor(0.09f, 0.19f, 0.09f, 0.92f); // grave moss
	}
}

FLinearColor UNightmareHudLayout::InventoryFrameColor(bool bOccupied, bool bSelected)
{
	if (bSelected)
	{
		return FLinearColor(0.72f, 0.54f, 0.24f, 1.0f); // aged brass, selected
	}
	if (bOccupied)
	{
		return FLinearColor(0.38f, 0.32f, 0.22f, 0.95f); // tarnished brass
	}
	return FLinearColor(0.20f, 0.17f, 0.14f, 0.80f);
}

TArray<FNightmareHudStaminaBlock> UNightmareHudLayout::BuildStaminaBlocks(
	float Current,
	float Max,
	int32 ActiveCount,
	int32 ReservedCount)
{
	ActiveCount = FMath::Max(1, ActiveCount);
	ReservedCount = FMath::Max(0, ReservedCount);

	const float SafeMax = FMath::Max(0.0f, Max);
	const float SafeCurrent = FMath::Clamp(Current, 0.0f, SafeMax);
	const float Ratio = (SafeMax > 0.0f) ? (SafeCurrent / SafeMax) : 0.0f;

	int32 FilledCount = 0;
	if (SafeCurrent > 0.0f)
	{
		FilledCount = FMath::Clamp(
			FMath::RoundToInt(Ratio * static_cast<float>(ActiveCount)),
			1,
			ActiveCount);
	}

	TArray<FNightmareHudStaminaBlock> Blocks;
	Blocks.Reserve(ActiveCount + ReservedCount);

	const FLinearColor HeadFill = HeadFillColor();
	const FLinearColor TailFill = TailFillColor();

	for (int32 Index = 0; Index < ActiveCount; ++Index)
	{
		FNightmareHudStaminaBlock Block;
		Block.bReserved = false;
		Block.bIsHead = (Index == 0);
		Block.bIsTail = (Index == ActiveCount - 1);
		Block.bFilled = Index < FilledCount;

		const float T = (ActiveCount <= 1)
			? 0.0f
			: (static_cast<float>(Index) / static_cast<float>(ActiveCount - 1));
		const FLinearColor PositionFill = FLinearColor::LerpUsingHSV(HeadFill, TailFill, T);
		Block.Color = Block.bFilled ? PositionFill : DimBlockColor(PositionFill);
		Blocks.Add(Block);
	}

	const FLinearColor Reserved = ReservedBlockColor();
	for (int32 Index = 0; Index < ReservedCount; ++Index)
	{
		FNightmareHudStaminaBlock Block;
		Block.bReserved = true;
		Block.bIsHead = false;
		Block.bIsTail = false;
		Block.bFilled = false;
		Block.Color = Reserved;
		Blocks.Add(Block);
	}

	return Blocks;
}

TArray<FNightmareHudInventorySlot> UNightmareHudLayout::BuildInventorySlots(
	const TArray<bool>& Occupied,
	const TArray<ENightmareItemEffectType>& Effects,
	int32 SelectedIndex)
{
	TArray<FNightmareItemDef> Defs;
	Defs.SetNum(Occupied.Num());
	for (int32 Index = 0; Index < Occupied.Num(); ++Index)
	{
		Defs[Index].EffectType = Effects.IsValidIndex(Index)
			? Effects[Index] : ENightmareItemEffectType::Stamina;
	}
	return BuildInventorySlots(Occupied, Defs, SelectedIndex);
}

TArray<FNightmareHudInventorySlot> UNightmareHudLayout::BuildInventorySlots(
	const TArray<bool>& Occupied,
	const TArray<FNightmareItemDef>& Defs,
	int32 SelectedIndex)
{
	TArray<FNightmareHudInventorySlot> Slots;
	const int32 Count = Occupied.Num();
	Slots.Reserve(Count);

	for (int32 Index = 0; Index < Count; ++Index)
	{
		FNightmareHudInventorySlot Slot;
		Slot.bOccupied = Occupied[Index];
		Slot.bSelected = (Index == SelectedIndex);
		const FNightmareItemDef Def = Defs.IsValidIndex(Index) ? Defs[Index] : FNightmareItemDef();
		Slot.EffectType = Def.EffectType;
		if (Slot.bOccupied)
		{
			const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(Def);
			Slot.ItemName = Pres.ItemName;
			Slot.IconGlyph = Pres.IconGlyph;
			Slot.Label = Pres.Label;
			Slot.ShortLabel = Pres.ShortLabel;
			Slot.LabelColor = Pres.Color;
			Slot.bBeneficial = Pres.bBeneficial;
			Slot.bHarmful = Pres.bHarmful;
			// Harmful items read red at a glance, whatever their type;
			// beneficial keep the per-type hue.
			Slot.FillColor = Pres.bHarmful
				? FLinearColor(0.38f, 0.04f, 0.05f, 0.95f)
				: OccupiedInventoryFillColor(Slot.EffectType);
		}
		else
		{
			Slot.FillColor = EmptyInventoryFillColor();
		}
		Slot.FrameColor = InventoryFrameColor(Slot.bOccupied, Slot.bSelected);
		Slots.Add(Slot);
	}

	return Slots;
}

void UNightmareHudLayout::ApplyInventoryToInput(
	FNightmareHudBuildInput& Input,
	const UNightmareInventoryComponent* Inventory,
	int32 SelectedIndex)
{
	Input.InventoryOccupied.Reset();
	Input.InventoryEffects.Reset();
	Input.InventoryDefs.Reset();
	Input.InventoryTestLabels.Reset();
	Input.SelectedInventorySlot = SelectedIndex;

	if (!Inventory)
	{
		return;
	}

	for (int32 Index = 0; Index < Inventory->GetSlotCount(); ++Index)
	{
		const UNightmareItemInstance* Item = Inventory->GetSlotItem(Index);
		Input.InventoryOccupied.Add(Item != nullptr);
		Input.InventoryEffects.Add(Item ? Item->GetEffectType() : ENightmareItemEffectType::Stamina);
		Input.InventoryDefs.Add(Item ? Item->GetDef() : FNightmareItemDef());

		if (Item)
		{
			Input.InventoryTestLabels.Add(FString::Printf(
				TEXT("%s %s x%d"),
				*Item->GetItemId().ToString(),
				*NightmareItemPresentation::Describe(Item->GetDef()).Label,
				Item->GetRemainingUses()));
		}
		else
		{
			Input.InventoryTestLabels.Add(TEXT("-"));
		}
	}
}

TArray<FNightmareHudStatusIcon> UNightmareHudLayout::BuildStatusIcons(const FNightmareHudBuildInput& Input)
{
	TArray<FNightmareHudStatusIcon> Icons;
	Icons.SetNum(NightmareHudDefaults::StatusIconCount);

	Icons[0].Glyph = TEXT(">>"); Icons[0].Caption = TEXT("加速");
	Icons[1].Glyph = TEXT("^"); Icons[1].Caption = TEXT("跳躍");
	Icons[2].Glyph = TEXT("O"); Icons[2].Caption = TEXT("生存");
	Icons[3].Glyph = TEXT("!"); Icons[3].Caption = TEXT("威脅");
	Icons[4].Glyph = TEXT("V"); Icons[4].Caption = TEXT("視角");
	Icons[0].Kind = ENightmareHudStatusIconKind::Speed;
	Icons[0].bActive = Input.bSpeedEffectActive;
	Icons[0].Color = Input.bSpeedEffectActive
		? FLinearColor(0.10f, 0.32f, 0.36f, 0.95f)
		: FLinearColor(0.05f, 0.07f, 0.08f, 0.55f);

	Icons[1].Kind = ENightmareHudStatusIconKind::Jump;
	Icons[1].bActive = Input.bJumpEffectActive;
	Icons[1].Color = Input.bJumpEffectActive
		? FLinearColor(0.42f, 0.22f, 0.07f, 0.95f)
		: FLinearColor(0.08f, 0.05f, 0.03f, 0.55f);

	Icons[2].Kind = ENightmareHudStatusIconKind::Match;
	Icons[2].bActive = true;
	switch (Input.MatchState)
	{
	case ENightmareMatchState::Won:
		Icons[2].Color = FLinearColor(0.58f, 0.45f, 0.18f, 0.95f);
		break;
	case ENightmareMatchState::Failed:
		Icons[2].Color = FLinearColor(0.50f, 0.05f, 0.06f, 0.95f);
		break;
	default:
		Icons[2].Color = FLinearColor(0.13f, 0.30f, 0.16f, 0.95f);
		break;
	}

	Icons[3].Kind = ENightmareHudStatusIconKind::Threat;
	Icons[3].bActive = Input.bHasEnemySpawner && Input.EnemyAliveCount > 0;
	Icons[3].Color = Icons[3].bActive
		? FLinearColor(0.55f, 0.10f, 0.06f, 0.95f)
		: FLinearColor(0.07f, 0.04f, 0.03f, 0.55f);

	Icons[4].Kind = ENightmareHudStatusIconKind::Camera;
	Icons[4].bActive = true;
	if (Input.CameraViewMode == ENightmareCameraViewMode::FirstPerson)
	{
		Icons[4].Color = FLinearColor(0.55f, 0.52f, 0.44f, 0.95f);
	}
	else if (Input.CameraShoulder == ENightmareCameraShoulder::Left)
	{
		Icons[4].Color = FLinearColor(0.22f, 0.30f, 0.40f, 0.95f);
	}
	else
	{
		Icons[4].Color = FLinearColor(0.38f, 0.33f, 0.22f, 0.95f);
	}

	return Icons;
}

TArray<FString> UNightmareHudLayout::BuildTestLines(const FNightmareHudBuildInput& Input)
{
	TArray<FString> Lines;
	if (!Input.bTestMode)
	{
		return Lines;
	}

	Lines.Add(FString::Printf(TEXT("Stamina: %.1f / %.1f"), Input.StaminaCurrent, Input.StaminaMax));

	FString InvLine = FString::Printf(TEXT("Inventory (sel=%d):"), Input.SelectedInventorySlot);
	const int32 SlotCount = Input.InventoryOccupied.Num();
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		const bool bSelected = (Index == Input.SelectedInventorySlot);
		const FString Label = Input.InventoryTestLabels.IsValidIndex(Index)
			? Input.InventoryTestLabels[Index]
			: (Input.InventoryOccupied[Index] ? FString(TEXT("item")) : FString(TEXT("-")));
		InvLine += FString::Printf(
			TEXT(" %s[%d]%s%s"),
			bSelected ? TEXT(">") : TEXT(" "),
			Index,
			*Label,
			bSelected ? TEXT("<") : TEXT(""));
	}
	Lines.Add(InvLine);

	Lines.Add(FString::Printf(
		TEXT("Effects: speed=%.1fs jump=%.1fs"),
		Input.SpeedTimeRemaining,
		Input.JumpTimeRemaining));

	switch (Input.MatchState)
	{
	case ENightmareMatchState::Won:
		Lines.Add(TEXT("Match: WON"));
		break;
	case ENightmareMatchState::Failed:
		Lines.Add(TEXT("Match: FAILED"));
		break;
	default:
		Lines.Add(FString::Printf(TEXT("Match: Playing  t=%.1fs"), Input.MatchElapsedSeconds));
		break;
	}

	if (Input.bHasEnemySpawner)
	{
		Lines.Add(FString::Printf(
			TEXT("Enemies: alive=%d  next=%.1fs"),
			Input.EnemyAliveCount,
			Input.EnemyNextSpawnSeconds));
	}
	else
	{
		Lines.Add(TEXT("Enemies: (no spawner)"));
	}

	const TCHAR* ViewLabel = (Input.CameraViewMode == ENightmareCameraViewMode::FirstPerson) ? TEXT("1P") : TEXT("3P");
	const TCHAR* ShoulderLabel = (Input.CameraShoulder == ENightmareCameraShoulder::Left) ? TEXT("L") : TEXT("R");
	Lines.Add(FString::Printf(TEXT("View: %s  Shoulder: %s"), ViewLabel, ShoulderLabel));

	Lines.Add(FString::Printf(
		TEXT("WASD Move  Space Jump  Shift/C Roll  LMB Fire(%.0f/%.0f)  E Collect  1/2/3 Use Item  V View"),
		Input.ProjectileSpeed,
		Input.ProjectileDamage));

	return Lines;
}

float UNightmareHudLayout::StaminaRatio(float Current, float Max)
{
	if (Max <= 0.0f || Current <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(Current / Max, 0.0f, 1.0f);
}

FLinearColor UNightmareHudLayout::StaminaBarColorForRatio(float Ratio)
{
	const float T = FMath::Clamp(Ratio, 0.0f, 1.0f);
	// Low stamina must stay unmistakably red (not fade to black, which
	// read as an empty/broken bar): lerp dried -> bright blood.
	return FLinearColor::LerpUsingHSV(TailFillColor(), HeadFillColor(), T);
}

FLinearColor UNightmareHudLayout::CountdownColorForRemaining(float RemainingSeconds)
{
	if (RemainingSeconds <= 30.0f)
	{
		return FLinearColor(0.92f, 0.22f, 0.16f, 1.0f); // blood: final stretch
	}
	if (RemainingSeconds <= 60.0f)
	{
		return FLinearColor(0.90f, 0.68f, 0.30f, 1.0f); // brass warning
	}
	return FLinearColor(0.84f, 0.78f, 0.62f, 1.0f); // parchment
}

FNightmareHudSnapshot UNightmareHudLayout::BuildSnapshot(const FNightmareHudBuildInput& Input)
{
	FNightmareHudSnapshot Snapshot;
	Snapshot.bTestMode = Input.bTestMode;
	Snapshot.bSpectatorMode = Input.bSpectatorMode;
	Snapshot.StaminaBlocks = BuildStaminaBlocks(
		Input.StaminaCurrent,
		Input.StaminaMax,
		Input.StaminaActiveBlocks,
		Input.StaminaReservedBlocks);
	Snapshot.StaminaRatio = StaminaRatio(Input.StaminaCurrent, Input.StaminaMax);
	Snapshot.StaminaBarColor = StaminaBarColorForRatio(Snapshot.StaminaRatio);
	Snapshot.StaminaText = FString::Printf(TEXT("體力 %d / %d"),
		FMath::CeilToInt(FMath::Clamp(Input.StaminaCurrent, 0.0f, FMath::Max(0.0f, Input.StaminaMax))),
		FMath::RoundToInt(FMath::Max(0.0f, Input.StaminaMax)));
	// Round clock: duration falls back to the 300s round when the caller
	// has no GameState yet, so the label never shows a bogus 0:00 start.
	const float RoundDuration = Input.RoundDurationSeconds > 0.0f
		? Input.RoundDurationSeconds : NightmareRound::SurviveDurationSeconds;
	Snapshot.bShowRoundClock = Input.bRoundClockActive;
	Snapshot.CountdownText = NightmareRound::FormatCountdown(Input.RoundElapsedSeconds, RoundDuration);
	Snapshot.PhaseText = NightmareRound::PhaseDisplayName(Input.RoundPhase);
	Snapshot.CountdownColor = CountdownColorForRemaining(
		NightmareRound::RemainingSeconds(Input.RoundElapsedSeconds, RoundDuration));
	Snapshot.InventorySlots = BuildInventorySlots(
		Input.InventoryOccupied,
		Input.InventoryDefs,
		Input.SelectedInventorySlot);
	if (Snapshot.InventorySlots.IsValidIndex(Input.SelectedInventorySlot)
		&& Snapshot.InventorySlots[Input.SelectedInventorySlot].bOccupied)
	{
		const FNightmareHudInventorySlot& Sel = Snapshot.InventorySlots[Input.SelectedInventorySlot];
		Snapshot.SelectedItemLabel = FString::Printf(
			TEXT("[%d] %s %s 按%d使用"), Input.SelectedInventorySlot + 1, *Sel.ItemName, *Sel.Label, Input.SelectedInventorySlot + 1);
		Snapshot.SelectedItemColor = Sel.LabelColor;
	}
	if (Input.MagazineCapacity > 0)
	{
		if (Input.bReloading)
		{
			Snapshot.AmmoText = TEXT("換彈匣中…");
			Snapshot.AmmoColor = FLinearColor(0.95f, 0.75f, 0.30f, 1.0f);
		}
		else if (Input.AmmoInMagazine <= 0)
		{
			Snapshot.AmmoText = TEXT("彈匣 0 / ") + FString::FromInt(Input.MagazineCapacity)
				+ TEXT("　右鍵換彈匣");
			Snapshot.AmmoColor = FLinearColor(0.95f, 0.30f, 0.22f, 1.0f);
		}
		else
		{
			Snapshot.AmmoText = FString::Printf(TEXT("彈匣 %d / %d"),
				Input.AmmoInMagazine, Input.MagazineCapacity);
			Snapshot.AmmoColor = Input.AmmoInMagazine <= 2
				? FLinearColor(0.95f, 0.75f, 0.30f, 1.0f)
				: FLinearColor(0.84f, 0.78f, 0.62f, 1.0f);
		}
	}
	Snapshot.StatusIcons = BuildStatusIcons(Input);
	Snapshot.TestLines = BuildTestLines(Input);
	// Teammate ledger rows: clamp to the 3 drawn rows, sanitize values
	// so a bad caller can never draw an over-full bar or negative pips.
	for (int32 Index = 0; Index < Input.Teammates.Num() && Index < 3; ++Index)
	{
		FNightmareHudTeammate Row = Input.Teammates[Index];
		Row.StaminaRatio = FMath::Clamp(Row.StaminaRatio, 0.0f, 1.0f);
		Row.bAlive = Row.bAlive && Row.StaminaRatio > 0.0f;
		Row.ItemCount = FMath::Clamp(Row.ItemCount, 0, 3);
		Snapshot.Teammates.Add(Row);
	}
	Snapshot.AmmoInMagazine = FMath::Max(0, Input.AmmoInMagazine);
	Snapshot.MagazineCapacity = FMath::Max(0, Input.MagazineCapacity);
	Snapshot.bReloading = Input.bReloading;
	Snapshot.GrenadesRemaining = FMath::Max(0, Input.GrenadesRemaining);
	Snapshot.GrenadeCapacity = FMath::Max(0, Input.GrenadeCapacity);
	Snapshot.RoundProgress = RoundDuration > 0.0f
		? FMath::Clamp(Input.RoundElapsedSeconds / RoundDuration, 0.0f, 1.0f) : 0.0f;
	Snapshot.bUrgent = IsHudUrgent(Input, Snapshot.StaminaRatio);
	Snapshot.TargetHudOpacity = HudTargetOpacity(Snapshot.bUrgent);
	return Snapshot;
}

int32 UNightmareHudLayout::CountFilledStaminaBlocks(const TArray<FNightmareHudStaminaBlock>& Blocks)
{
	int32 Count = 0;
	for (const FNightmareHudStaminaBlock& Block : Blocks)
	{
		if (Block.bFilled && !Block.bReserved)
		{
			++Count;
		}
	}
	return Count;
}

float UNightmareHudLayout::HudTargetOpacity(bool bUrgent)
{
	// Calm: ledger recedes but stays legible in fog (never below the
	// point where slot glyphs wash out at 720p captures).
	return bUrgent ? 1.0f : 0.80f;
}

bool UNightmareHudLayout::IsHudUrgent(const FNightmareHudBuildInput& Input, float StaminaRatio)
{
	if (StaminaRatio <= 0.35f)
	{
		return true;
	}
	if (Input.MagazineCapacity > 0 && (Input.bReloading || Input.AmmoInMagazine <= 2))
	{
		return true;
	}
	if (Input.bHasEnemySpawner && Input.EnemyAliveCount >= 6)
	{
		return true;
	}
	for (const FNightmareHudTeammate& Mate : Input.Teammates)
	{
		if (!Mate.bAlive || Mate.StaminaRatio <= 0.25f)
		{
			return true;
		}
	}
	return false;
}
