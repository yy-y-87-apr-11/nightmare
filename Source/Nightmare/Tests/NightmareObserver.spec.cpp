#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareObserverTypes.h"
#include "NightmareRoundTypes.h"
#include "NightmareSpectatorHudWidget.h"

BEGIN_DEFINE_SPEC(FNightmareObserverSpec,
	"Nightmare.Observer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareObserverSpec)

void FNightmareObserverSpec::Define()
{
	using namespace NightmareObserver;
	Describe("observer grab hold", [this]()
	{
		It("caps human hold at 2s, others at 5s", [this]()
		{
			TestEqual(TEXT("human cap"), MaxHoldFor(ETargetKind::LivingHuman), 2.0f);
			TestEqual(TEXT("enemy cap"), MaxHoldFor(ETargetKind::Enemy), 5.0f);
			TestEqual(TEXT("npc cap"), MaxHoldFor(ETargetKind::NpcCompanion), 5.0f);
		});
		It("humans can never be possessed (2s cap < 3s channel)", [this]()
		{
			TestFalse(TEXT("human"), CanPossess(ETargetKind::LivingHuman));
			TestTrue(TEXT("enemy"), CanPossess(ETargetKind::Enemy));
			TestTrue(TEXT("npc"), CanPossess(ETargetKind::NpcCompanion));
		});
		It("differentiates cooldowns human > npc > enemy", [this]()
		{
			TestTrue(TEXT("order"), CooldownFor(ETargetKind::LivingHuman)
				> CooldownFor(ETargetKind::NpcCompanion)
				&& CooldownFor(ETargetKind::NpcCompanion) > CooldownFor(ETargetKind::Enemy));
			TestEqual(TEXT("human cd"), CooldownFor(ETargetKind::LivingHuman), 20.0f);
		});
		It("struggle: 3 inputs cut 1 second", [this]()
		{
			TestEqual(TEXT("no struggle"), RemainingHoldSeconds(ETargetKind::Enemy, 1.0f, 0.0f), 4.0f);
			TestEqual(TEXT("3 inputs"), RemainingHoldSeconds(ETargetKind::Enemy, 1.0f, 3.0f), 3.0f);
			TestEqual(TEXT("escape"), RemainingHoldSeconds(ETargetKind::LivingHuman, 1.0f, 3.0f), 0.0f);
		});
		It("npc auto-struggles faster than enemy", [this]()
		{
			TestTrue(TEXT("npc>enemy"), AutoStrugglePerSecond(ETargetKind::NpcCompanion)
				> AutoStrugglePerSecond(ETargetKind::Enemy));
		});
		It("npc possession channel completes before auto-escape (PIE fix)", [this]()
		{
			// Regression: NPC struggle 3.0/s escaped at ~3.0s, racing
			// the 3s channel, so ally possession never landed.
			const float NpcEscape = AutoEscapeSeconds(ETargetKind::NpcCompanion);
			const float EnemyEscape = AutoEscapeSeconds(ETargetKind::Enemy);
			TestTrue(TEXT("npc escape after channel + margin"),
				NpcEscape > PossessChannelSeconds + 0.5f);
			TestTrue(TEXT("npc still harder than enemy"), NpcEscape < EnemyEscape);
			TestTrue(TEXT("human escape before channel"),
				AutoEscapeSeconds(ETargetKind::LivingHuman) < PossessChannelSeconds);
		});
		It("grab range catches runners, contact range is body-tight", [this]()
		{
			TestTrue(TEXT("grab range expanded past 300"), GrabRangeCm >= 500.0f);
			TestTrue(TEXT("contact range"), PossessedContactRangeCm >= 150.0f
				&& PossessedContactRangeCm < GrabRangeCm);
		});
		It("observer score bonus caps at +15 in settlement", [this]()
		{
			FNightmareRoundStats Stats;
			Stats.ObserverScore = 100.0f;
			const float WithBonus = NightmareRound::ScoreForStats(Stats);
			Stats.ObserverScore = 15.0f;
			TestEqual(TEXT("capped"), WithBonus, NightmareRound::ScoreForStats(Stats));
		});
	});
	Describe("observer punch priority (BREAK sign)", [this]()
	{
		It("punch distance is height-tolerant like grab", [this]()
		{
			// Observer 600cm above, 200cm horizontal from an item:
			// raw 3D is 632cm (old punch rule: out of range, BREAK
			// dark); effective distance discounts the free band.
			const FVector Above(0.0f, 0.0f, 700.0f);
			const FVector Item(200.0f, 0.0f, 100.0f);
			TestTrue(TEXT("raw 3d out of range"),
				FVector::Dist(Above, Item) > GrabRangeCm);
			TestTrue(TEXT("effective in range"),
				InteractionEffectiveDistance(Above, Item) < GrabRangeCm);
			TestEqual(TEXT("level distance unchanged"),
				InteractionEffectiveDistance(FVector::ZeroVector,
					FVector(300.0f, 0.0f, 100.0f)), 300.0f);
		});
		It("looked-at target wins, cooldown never locks punch", [this]()
		{
			using A = ELmbAction;
			auto Score = [](float D, float Angle) { return LmbTargetScore(D, Angle); };
			// Looking at the item, character off-axis: punch.
			TestTrue(TEXT("looked-at item punches"),
				ResolveLmbAction(400.0f, Score(400.0f, 50.0f),
					250.0f, Score(250.0f, 5.0f), 0.0f) == A::Punch);
			// Acceptance regression 2026-12-30: grabbing an enemy
			// 453cm ahead (24deg) must not be stolen by an item
			// 269cm away below (60deg off view).
			TestTrue(TEXT("aimed grab not stolen by item below"),
				ResolveLmbAction(453.0f, Score(453.0f, 24.0f),
					269.0f, Score(269.0f, 60.0f), 0.0f) == A::Grab);
			// Character much nearer and centred: grab.
			TestTrue(TEXT("centred character grabs"),
				ResolveLmbAction(150.0f, Score(150.0f, 5.0f),
					400.0f, Score(400.0f, 5.0f), 0.0f) == A::Grab);
			// Similar score: stationary item wins within the bias.
			TestTrue(TEXT("item bias wins ties"),
				ResolveLmbAction(300.0f, Score(300.0f, 10.0f),
					350.0f, Score(350.0f, 10.0f), 0.0f) == A::Punch);
			// Grab cooldown: punch still works, grab waits.
			TestTrue(TEXT("cooldown punch allowed"),
				ResolveLmbAction(150.0f, Score(150.0f, 0.0f),
					250.0f, Score(250.0f, 40.0f), 6.0f) == A::Punch);
			TestTrue(TEXT("cooldown grab waits"),
				ResolveLmbAction(150.0f, Score(150.0f, 0.0f),
					MAX_FLT, MAX_FLT, 6.0f) == A::None);
			// Nothing in range / item only.
			TestTrue(TEXT("none in range"),
				ResolveLmbAction(MAX_FLT, MAX_FLT, MAX_FLT, MAX_FLT, 0.0f) == A::None);
			TestTrue(TEXT("item only punches"),
				ResolveLmbAction(MAX_FLT, MAX_FLT,
					500.0f, Score(500.0f, 30.0f), 0.0f) == A::Punch);
		});
	});
	Describe("possessed hover mouse-direction flight", [this]()
	{
		It("W flies along view pitch for Hover, Walk stays grounded", [this]()
		{
			// Look up 30deg + W: climbs while advancing.
			const FVector HoverClimb = PossessedDriveDirection(
				FRotator(30.0f, 0.0f, 0.0f), FVector2D(0.0f, 1.0f), true);
			TestTrue(TEXT("hover climbs looking up"), HoverClimb.Z > 0.49f);
			TestTrue(TEXT("hover advances looking up"), HoverClimb.X > 0.86f);
			// Look down 30deg + W: descends; S reverses the climb.
			const FVector HoverDive = PossessedDriveDirection(
				FRotator(-30.0f, 0.0f, 0.0f), FVector2D(0.0f, 1.0f), true);
			TestTrue(TEXT("hover descends looking down"), HoverDive.Z < -0.49f);
			const FVector HoverBack = PossessedDriveDirection(
				FRotator(30.0f, 0.0f, 0.0f), FVector2D(0.0f, -1.0f), true);
			TestTrue(TEXT("hover S reverses climb"), HoverBack.Z < -0.49f);
			// Level view: pure horizontal, strafe stays horizontal.
			const FVector HoverLevel = PossessedDriveDirection(
				FRotator(0.0f, 90.0f, 0.0f), FVector2D(1.0f, 1.0f), true);
			TestEqual(TEXT("hover level no z"), static_cast<float>(HoverLevel.Z), 0.0f);
			// Walk body ignores pitch entirely.
			const FVector WalkUp = PossessedDriveDirection(
				FRotator(60.0f, 0.0f, 0.0f), FVector2D(0.0f, 1.0f), false);
			TestEqual(TEXT("walk stays grounded"), static_cast<float>(WalkUp.Z), 0.0f);
			TestTrue(TEXT("walk forward full"), WalkUp.X > 0.99f);
		});
	});
	Describe("observer ally markers", [this]()
	{
		It("clamps off-screen markers to the edge, keeps on-screen put", [this]()
		{
			bool bClamped = false;
			const FVector2D Inside = UNightmareSpectatorHudWidget::ClampMarkerToEdge(
				FVector2D(640.0f, 360.0f), FVector2D(1280.0f, 720.0f), 110.0f, bClamped);
			TestFalse(TEXT("inside not clamped"), bClamped);
			TestTrue(TEXT("inside unchanged"), Inside.Equals(FVector2D(640.0f, 360.0f)));
			const FVector2D Right = UNightmareSpectatorHudWidget::ClampMarkerToEdge(
				FVector2D(3000.0f, 360.0f), FVector2D(1280.0f, 720.0f), 110.0f, bClamped);
			TestTrue(TEXT("right clamped"), bClamped);
			TestEqual(TEXT("right at edge margin"), static_cast<float>(Right.X), 1170.0f);
			const FVector2D TopLeft = UNightmareSpectatorHudWidget::ClampMarkerToEdge(
				FVector2D(-500.0f, -500.0f), FVector2D(1280.0f, 720.0f), 110.0f, bClamped);
			TestTrue(TEXT("corner clamped"), bClamped);
			TestTrue(TEXT("corner at margins"), TopLeft.Equals(FVector2D(110.0f, 110.0f)));
		});
	});

}
#endif
