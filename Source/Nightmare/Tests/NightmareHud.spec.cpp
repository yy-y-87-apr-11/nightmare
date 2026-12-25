#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareHudLayout.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "NightmareItemPresentation.h"
#include "NightmareStaminaComponent.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareHudSpec,
	"Nightmare.Hud",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareHudSpec)

static UNightmareItemInstance* MakeHudStaminaItem(UObject* Outer, int32 Uses, float Delta)
{
	UNightmareItemInstance* Item = NewObject<UNightmareItemInstance>(Outer);
	FNightmareItemDef Def;
	Def.ItemId = TEXT("HudItem");
	Def.MaxUses = Uses;
	Def.EffectType = ENightmareItemEffectType::Stamina;
	Def.InteractMode = ENightmareItemInteractMode::HoldToUse;
	Def.StaminaDeltaOnUse = Delta;
	Item->InitializeFromDef(Def);
	return Item;
}

void FNightmareHudSpec::Define()
{
	Describe("UNightmareHudLayout stamina blocks", [this]()
	{
		It("allocates active pips plus reserved future pips", [this]()
		{
			const TArray<FNightmareHudStaminaBlock> Blocks = UNightmareHudLayout::BuildStaminaBlocks(
				1000.0f,
				1000.0f,
				10,
				4);
			TestEqual(TEXT("count"), Blocks.Num(), 14);
			TestTrue(TEXT("head"), Blocks[0].bIsHead);
			TestTrue(TEXT("tail"), Blocks[9].bIsTail);
			TestFalse(TEXT("head not reserved"), Blocks[0].bReserved);
			TestTrue(TEXT("first reserved"), Blocks[10].bReserved);
			TestTrue(TEXT("last reserved"), Blocks[13].bReserved);
			TestFalse(TEXT("reserved unfilled"), Blocks[13].bFilled);
		});

		It("fills all active pips at full stamina and none at zero", [this]()
		{
			const TArray<FNightmareHudStaminaBlock> Full = UNightmareHudLayout::BuildStaminaBlocks(1000.0f, 1000.0f, 10, 4);
			const TArray<FNightmareHudStaminaBlock> Empty = UNightmareHudLayout::BuildStaminaBlocks(0.0f, 1000.0f, 10, 4);
			TestEqual(TEXT("full filled"), UNightmareHudLayout::CountFilledStaminaBlocks(Full), 10);
			TestEqual(TEXT("empty filled"), UNightmareHudLayout::CountFilledStaminaBlocks(Empty), 0);
		});

		It("fills half of ten pips at 500/1000", [this]()
		{
			const TArray<FNightmareHudStaminaBlock> Blocks = UNightmareHudLayout::BuildStaminaBlocks(500.0f, 1000.0f, 10, 4);
			TestEqual(TEXT("half"), UNightmareHudLayout::CountFilledStaminaBlocks(Blocks), 5);
			TestTrue(TEXT("first filled"), Blocks[0].bFilled);
			TestFalse(TEXT("sixth empty"), Blocks[5].bFilled);
		});

		It("keeps at least one filled pip while any stamina remains", [this]()
		{
			const TArray<FNightmareHudStaminaBlock> Blocks = UNightmareHudLayout::BuildStaminaBlocks(1.0f, 1000.0f, 10, 4);
			TestEqual(TEXT("critical"), UNightmareHudLayout::CountFilledStaminaBlocks(Blocks), 1);
		});

		It("uses distinguishable head and tail colors", [this]()
		{
			const FLinearColor Head = UNightmareHudLayout::HeadFillColor();
			const FLinearColor Tail = UNightmareHudLayout::TailFillColor();
			TestFalse(TEXT("head != tail"), Head.Equals(Tail, 0.05f));

			const TArray<FNightmareHudStaminaBlock> Blocks = UNightmareHudLayout::BuildStaminaBlocks(1000.0f, 1000.0f, 10, 4);
			TestFalse(TEXT("pip colors differ"), Blocks[0].Color.Equals(Blocks[9].Color, 0.05f));
		});
	});

	Describe("gothic HUD palette", [this]()
	{
		It("stamina reads blood-red, selected frame aged brass", [this]()
		{
			const FLinearColor Head = UNightmareHudLayout::HeadFillColor();
			TestTrue(TEXT("blood red dominant"), Head.R > Head.G * 3.0f && Head.R > Head.B * 3.0f);
			const FLinearColor Frame = UNightmareHudLayout::InventoryFrameColor(true, true);
			TestTrue(TEXT("brass warm"), Frame.R > Frame.G && Frame.G > Frame.B);
			const FLinearColor Fill = UNightmareHudLayout::OccupiedInventoryFillColor(ENightmareItemEffectType::Stamina);
			TestTrue(TEXT("fill muted dark"), Fill.R < 0.35f && Fill.G < 0.35f && Fill.B < 0.35f);
		});
	});

	Describe("continuous stamina bar and round clock snapshot", [this]()
	{
		It("maps stamina to a continuous ratio and numeric label", [this]()
		{
			TestEqual(TEXT("full"), UNightmareHudLayout::StaminaRatio(1000.0f, 1000.0f), 1.0f);
			TestEqual(TEXT("half"), UNightmareHudLayout::StaminaRatio(500.0f, 1000.0f), 0.5f);
			TestEqual(TEXT("zero"), UNightmareHudLayout::StaminaRatio(0.0f, 1000.0f), 0.0f);
			TestEqual(TEXT("over max clamps"), UNightmareHudLayout::StaminaRatio(1200.0f, 1000.0f), 1.0f);
			TestEqual(TEXT("no max is empty"), UNightmareHudLayout::StaminaRatio(10.0f, 0.0f), 0.0f);
			// A 37-stamina drain must move the bar (invisible with 10 pips).
			TestTrue(TEXT("small drain moves ratio"),
				UNightmareHudLayout::StaminaRatio(963.0f, 1000.0f) < 1.0f);

			FNightmareHudBuildInput Input;
			Input.StaminaCurrent = 823.2f;
			Input.StaminaMax = 1000.0f;
			const FNightmareHudSnapshot Snap = UNightmareHudLayout::BuildSnapshot(Input);
			TestTrue(TEXT("ratio in snapshot"), FMath::IsNearlyEqual(Snap.StaminaRatio, 0.8232f, 0.001f));
			TestTrue(TEXT("numeric label"), Snap.StaminaText == TEXT("體力 824 / 1000"));
			TestTrue(TEXT("bar stays red-dominant"), Snap.StaminaBarColor.R > Snap.StaminaBarColor.G * 2.0f);
		});

		It("shows countdown and phase only while the round clock is active", [this]()
		{
			FNightmareHudBuildInput Input;
			Input.RoundElapsedSeconds = 150.0f;
			Input.RoundDurationSeconds = 300.0f;
			Input.RoundPhase = ENightmareRoundPhase::Frenzy;
			Input.bRoundClockActive = true;
			const FNightmareHudSnapshot Snap = UNightmareHudLayout::BuildSnapshot(Input);
			TestTrue(TEXT("clock shown"), Snap.bShowRoundClock);
			TestTrue(TEXT("countdown 2:30"), Snap.CountdownText == TEXT("2:30"));
			TestTrue(TEXT("phase frenzy"), Snap.PhaseText == TEXT("狂潮"));

			Input.bRoundClockActive = false;
			TestFalse(TEXT("clock hidden in menu"),
				UNightmareHudLayout::BuildSnapshot(Input).bShowRoundClock);
		});

		It("warns by colour in the final minute", [this]()
		{
			const FLinearColor Calm = UNightmareHudLayout::CountdownColorForRemaining(120.0f);
			const FLinearColor Warn = UNightmareHudLayout::CountdownColorForRemaining(45.0f);
			const FLinearColor Final = UNightmareHudLayout::CountdownColorForRemaining(10.0f);
			TestFalse(TEXT("warn differs"), Calm.Equals(Warn, 0.05f));
			TestTrue(TEXT("final is blood red"), Final.R > Final.G * 2.0f);
		});
	});

	Describe("UNightmareHudLayout inventory slots", [this]()
	{
		It("marks empty slots unoccupied and occupied after pickup", [this]()
		{
			UNightmareInventoryComponent* Inv = NewObject<UNightmareInventoryComponent>(GetTransientPackage());
			FNightmareHudBuildInput Input;
			UNightmareHudLayout::ApplyInventoryToInput(Input, Inv, 0);
			TArray<FNightmareHudInventorySlot> EmptySlots = UNightmareHudLayout::BuildInventorySlots(
				Input.InventoryOccupied,
				Input.InventoryEffects,
				Input.SelectedInventorySlot);
			TestEqual(TEXT("three slots"), EmptySlots.Num(), 3);
			TestFalse(TEXT("slot0 empty"), EmptySlots[0].bOccupied);
			TestFalse(TEXT("slot1 empty"), EmptySlots[1].bOccupied);
			TestFalse(TEXT("slot2 empty"), EmptySlots[2].bOccupied);

			Inv->TryAddItem(MakeHudStaminaItem(Inv, 1, 5.0f));
			UNightmareHudLayout::ApplyInventoryToInput(Input, Inv, 0);
			TArray<FNightmareHudInventorySlot> HeldSlots = UNightmareHudLayout::BuildInventorySlots(
				Input.InventoryOccupied,
				Input.InventoryEffects,
				Input.SelectedInventorySlot);
			TestTrue(TEXT("slot0 held"), HeldSlots[0].bOccupied);
			TestFalse(TEXT("slot1 still empty"), HeldSlots[1].bOccupied);
			TestTrue(TEXT("selected 0"), HeldSlots[0].bSelected);
			TestFalse(TEXT("1 not selected"), HeldSlots[1].bSelected);
		});

		It("returns a spent slot to empty after use", [this]()
		{
			UNightmareInventoryComponent* Inv = NewObject<UNightmareInventoryComponent>(GetTransientPackage());
			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>(GetTransientPackage());
			Stamina->SetMaxStamina(100.0f);
			Stamina->ResetStamina();
			Inv->TryAddItem(MakeHudStaminaItem(Inv, 1, -10.0f));

			FNightmareHudBuildInput Input;
			UNightmareHudLayout::ApplyInventoryToInput(Input, Inv, 0);
			TestTrue(TEXT("held before"), Input.InventoryOccupied[0]);

			TestTrue(TEXT("used"), Inv->TryUseSlot(0, Stamina, nullptr));
			UNightmareHudLayout::ApplyInventoryToInput(Input, Inv, 0);
			TArray<FNightmareHudInventorySlot> After = UNightmareHudLayout::BuildInventorySlots(
				Input.InventoryOccupied,
				Input.InventoryEffects,
				0);
			TestFalse(TEXT("empty after use"), After[0].bOccupied);
		});
	});

	Describe("UNightmareHudLayout test mode text", [this]()
	{
		It("omits text lines when test mode is off", [this]()
		{
			FNightmareHudBuildInput Input;
			Input.bTestMode = false;
			Input.StaminaCurrent = 1000.0f;
			Input.StaminaMax = 1000.0f;
			const FNightmareHudSnapshot Snapshot = UNightmareHudLayout::BuildSnapshot(Input);
			TestEqual(TEXT("no lines"), Snapshot.TestLines.Num(), 0);
			TestFalse(TEXT("flag"), Snapshot.bTestMode);
		});

		It("emits numeric and control lines only in test mode", [this]()
		{
			FNightmareHudBuildInput Input;
			Input.bTestMode = true;
			Input.StaminaCurrent = 1000.0f;
			Input.StaminaMax = 1000.0f;
			Input.MatchState = ENightmareMatchState::Playing;
			Input.MatchElapsedSeconds = 12.5f;
			const TArray<FString> Lines = UNightmareHudLayout::BuildTestLines(Input);
			TestTrue(TEXT("has lines"), Lines.Num() > 0);
			TestTrue(TEXT("stamina text"), Lines[0].Contains(TEXT("1000.0")));
			bool bFoundControls = false;
			for (const FString& Line : Lines)
			{
				if (Line.Contains(TEXT("WASD")))
				{
					bFoundControls = true;
					break;
				}
			}
			TestTrue(TEXT("controls"), bFoundControls);
		});
	});

	Describe("item buff/debuff presentation", [this]()
	{
		It("labels stamina sign and color", [this]()
		{
			FNightmareItemDef Def;
			Def.EffectType = ENightmareItemEffectType::Stamina;
			Def.StaminaDeltaOnUse = 25.0f;
			FNightmareItemPresentation P = NightmareItemPresentation::Describe(Def);
			TestTrue(TEXT("beneficial"), P.bBeneficial);
			TestTrue(TEXT("label"), P.Label.Contains(TEXT("+STA +25")));
			TestTrue(TEXT("green"), P.Color.G > P.Color.R);
			Def.StaminaDeltaOnUse = -18.0f;
			P = NightmareItemPresentation::Describe(Def);
			TestTrue(TEXT("harmful"), P.bHarmful);
			TestTrue(TEXT("label"), P.Label.Contains(TEXT("-STA -18")));
			TestTrue(TEXT("red"), P.Color.R > P.Color.G);
		});
		It("labels speed multiplier and duration", [this]()
		{
			FNightmareItemDef Def;
			Def.EffectType = ENightmareItemEffectType::Speed;
			Def.SpeedMultiplier = 0.40f;
			Def.EffectDuration = 6.0f;
			const FNightmareItemPresentation P = NightmareItemPresentation::Describe(Def);
			TestTrue(TEXT("harmful"), P.bHarmful);
			TestTrue(TEXT("label"), P.Label.Contains(TEXT("-SPD x0.40 (6s)")));
		});
		It("judges jump on effective height including gravity", [this]()
		{
			FNightmareItemDef Def;
			Def.EffectType = ENightmareItemEffectType::Jump;
			Def.JumpHeightMultiplier = 1.20f;
			Def.GravityScale = 2.00f;
			Def.EffectDuration = 8.0f;
			TestTrue(TEXT("harmful"), NightmareItemPresentation::Describe(Def).bHarmful);
			Def.GravityScale = 0.50f;
			TestTrue(TEXT("beneficial"), NightmareItemPresentation::Describe(Def).bBeneficial);
		});
		It("carries labels into HUD slots and selected line", [this]()
		{
			UNightmareInventoryComponent* Inv = NewObject<UNightmareInventoryComponent>(GetTransientPackage());
			Inv->TryAddItem(MakeHudStaminaItem(Inv, 1, -10.0f));
			FNightmareHudBuildInput Input;
			UNightmareHudLayout::ApplyInventoryToInput(Input, Inv, 0);
			const FNightmareHudSnapshot Snap = UNightmareHudLayout::BuildSnapshot(Input);
			TestTrue(TEXT("slot harmful"), Snap.InventorySlots[0].bHarmful);
			TestTrue(TEXT("slot label"), Snap.InventorySlots[0].Label.Contains(TEXT("-STA -10")));
			TestTrue(TEXT("selected line"), Snap.SelectedItemLabel.Contains(TEXT("-STA -10")));
			TestTrue(TEXT("selected red"), Snap.SelectedItemColor.R > Snap.SelectedItemColor.G);
			TestTrue(TEXT("slot named"), Snap.InventorySlots[0].ItemName == TEXT("醫療箱"));
			TestTrue(TEXT("slot glyph"), Snap.InventorySlots[0].IconGlyph == TEXT("+"));
			TestTrue(TEXT("selected named"), Snap.SelectedItemLabel.Contains(TEXT("醫療箱")));
		});
		It("names each item after its world model", [this]()
		{
			TestTrue(TEXT("medkit"), NightmareItemPresentation::ItemNameFor(ENightmareItemEffectType::Stamina) == TEXT("醫療箱"));
			TestTrue(TEXT("can"), NightmareItemPresentation::ItemNameFor(ENightmareItemEffectType::Speed) == TEXT("鏽罐"));
			TestTrue(TEXT("spray"), NightmareItemPresentation::ItemNameFor(ENightmareItemEffectType::Jump) == TEXT("噴霧罐"));
		});
	});

	Describe("UNightmareHudLayout batch2 ledger", [this]()
	{
		It("clamps teammate rows to three and sanitizes values", [this]()
		{
			FNightmareHudBuildInput Input;
			Input.StaminaCurrent = 1000.0f;
			Input.StaminaMax = 1000.0f;
			for (int32 i = 0; i < 5; ++i)
			{
				FNightmareHudTeammate Mate;
				Mate.Name = FString::Printf(TEXT("Mate %d"), i);
				Mate.StaminaRatio = 1.4f;
				Mate.ItemCount = 9;
				Input.Teammates.Add(Mate);
			}
			Input.Teammates[1].StaminaRatio = 0.0f;
			const FNightmareHudSnapshot Snap = UNightmareHudLayout::BuildSnapshot(Input);
			TestEqual(TEXT("rows capped"), Snap.Teammates.Num(), 3);
			TestTrue(TEXT("ratio clamped"), Snap.Teammates[0].StaminaRatio <= 1.0f);
			TestEqual(TEXT("items clamped"), Snap.Teammates[0].ItemCount, 3);
			TestFalse(TEXT("zero stamina not alive"), Snap.Teammates[1].bAlive);
		});
		It("fades calm HUD and pins urgent HUD opaque", [this]()
		{
			FNightmareHudBuildInput Calm;
			Calm.StaminaCurrent = 900.0f;
			Calm.StaminaMax = 1000.0f;
			Calm.AmmoInMagazine = 8;
			Calm.MagazineCapacity = 8;
			const FNightmareHudSnapshot CalmSnap = UNightmareHudLayout::BuildSnapshot(Calm);
			TestFalse(TEXT("calm not urgent"), CalmSnap.bUrgent);
			TestTrue(TEXT("calm faded but legible"),
				CalmSnap.TargetHudOpacity < 1.0f && CalmSnap.TargetHudOpacity >= 0.75f);

			FNightmareHudBuildInput Hurt = Calm;
			Hurt.StaminaCurrent = 200.0f;
			TestTrue(TEXT("low stamina urgent"),
				UNightmareHudLayout::BuildSnapshot(Hurt).bUrgent);
			FNightmareHudBuildInput Reloading = Calm;
			Reloading.bReloading = true;
			TestTrue(TEXT("reloading urgent"),
				UNightmareHudLayout::BuildSnapshot(Reloading).bUrgent);
			FNightmareHudBuildInput MateDown = Calm;
			FNightmareHudTeammate Mate;
			Mate.bAlive = false;
			Mate.StaminaRatio = 0.0f;
			MateDown.Teammates.Add(Mate);
			const FNightmareHudSnapshot DownSnap =
				UNightmareHudLayout::BuildSnapshot(MateDown);
			TestTrue(TEXT("teammate down urgent"), DownSnap.bUrgent);
			TestTrue(TEXT("urgent opaque"), DownSnap.TargetHudOpacity >= 0.99f);
		});
		It("mirrors magazine and round progress for pips and moon", [this]()
		{
			FNightmareHudBuildInput Input;
			Input.StaminaCurrent = 500.0f;
			Input.StaminaMax = 1000.0f;
			Input.AmmoInMagazine = 3;
			Input.MagazineCapacity = 8;
			Input.RoundElapsedSeconds = 150.0f;
			Input.RoundDurationSeconds = 300.0f;
			const FNightmareHudSnapshot Snap = UNightmareHudLayout::BuildSnapshot(Input);
			TestEqual(TEXT("ammo"), Snap.AmmoInMagazine, 3);
			TestEqual(TEXT("capacity"), Snap.MagazineCapacity, 8);
			TestTrue(TEXT("half round"), FMath::IsNearlyEqual(Snap.RoundProgress, 0.5f, 0.01f));
		});
	});

	Describe("UNightmareHudLayout status icons", [this]()
	{
		It("lights speed and jump icons only while effects are active", [this]()
		{
			FNightmareHudBuildInput Input;
			TArray<FNightmareHudStatusIcon> Off = UNightmareHudLayout::BuildStatusIcons(Input);
			TestEqual(TEXT("icon count"), Off.Num(), 5);
			TestFalse(TEXT("speed off"), Off[0].bActive);
			TestFalse(TEXT("jump off"), Off[1].bActive);

			Input.bSpeedEffectActive = true;
			Input.bJumpEffectActive = true;
			TArray<FNightmareHudStatusIcon> On = UNightmareHudLayout::BuildStatusIcons(Input);
			TestTrue(TEXT("speed on"), On[0].bActive);
			TestTrue(TEXT("jump on"), On[1].bActive);
			TestFalse(TEXT("speed color changes"), Off[0].Color.Equals(On[0].Color, 0.05f));
			TestTrue(TEXT("status glyphs"), !On[0].Glyph.IsEmpty() && !On[3].Glyph.IsEmpty());
			TestTrue(TEXT("status captions"), On[0].Caption == TEXT("加速") && On[2].Caption == TEXT("生存"));
		});
	});
}

#endif
