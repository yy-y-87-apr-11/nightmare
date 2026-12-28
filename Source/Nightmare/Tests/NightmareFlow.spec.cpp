#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareFailPopupState.h"
#include "NightmareFlowPlayerController.h"
#include "NightmareSpectatorPawn.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareFlowSpec,
	"Nightmare.Flow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareFlowSpec)

void FNightmareFlowSpec::Define()
{
	Describe("ANightmareSpectatorPawn bounds", [this]()
	{
		It("clamps XY to play rectangle and Z to floor/ceiling", [this]()
		{
			const FVector Out = ANightmareSpectatorPawn::ClampToSpectatorBounds(
				FVector(4000.0f, -3000.0f, -500.0f));
			TestTrue(TEXT("x"), Out.X == 2700.0);
			TestTrue(TEXT("y"), Out.Y == -1900.0);
			TestTrue(TEXT("floor"), Out.Z == ANightmareSpectatorPawn::MinZ);
			const FVector High = ANightmareSpectatorPawn::ClampToSpectatorBounds(
				FVector(0.0f, 4000.0f, 9000.0f));
			TestTrue(TEXT("y max"), High.Y == 2500.0);
			TestTrue(TEXT("ceiling"), High.Z == ANightmareSpectatorPawn::MaxZ);
			const FVector In = ANightmareSpectatorPawn::ClampToSpectatorBounds(
				FVector(100.0f, 200.0f, 500.0f));
			TestTrue(TEXT("inside unchanged"), In == FVector(100.0f, 200.0f, 500.0f));
		});
	});
	Describe("UNightmareFailPopupState", [this]()
	{
		It("opens with 10 second display countdown", [this]()
		{
			UNightmareFailPopupState* State = NewObject<UNightmareFailPopupState>(GetTransientPackage());
			State->SetCountdownDurationSeconds(10.0f);
			State->Open();

			TestTrue(TEXT("open"), State->IsOpen());
			TestEqual(TEXT("display"), State->GetDisplayCountdownSeconds(), 10);
			TestEqual(TEXT("remaining"), State->GetRemainingSeconds(), 10.0f);
		});

		It("counts down and expires after duration", [this]()
		{
			UNightmareFailPopupState* State = NewObject<UNightmareFailPopupState>(GetTransientPackage());
			State->SetCountdownDurationSeconds(10.0f);
			State->Open();

			TestFalse(TEXT("not yet"), State->TickCountdown(9.9f));
			TestEqual(TEXT("display 1"), State->GetDisplayCountdownSeconds(), 1);

			TestTrue(TEXT("expired"), State->TickCountdown(0.2f));
			TestFalse(TEXT("closed"), State->IsOpen());
		});

		It("Close hides popup and clears remaining time", [this]()
		{
			UNightmareFailPopupState* State = NewObject<UNightmareFailPopupState>(GetTransientPackage());
			State->Open();
			State->Close();

			TestFalse(TEXT("closed"), State->IsOpen());
			TestEqual(TEXT("remaining zero"), State->GetRemainingSeconds(), 0.0f);
		});
	});

	Describe("ANightmareFlowPlayerController fail popup gate", [this]()
	{
		It("ShouldEnterFailPopup only when Playing and Match Failed", [this]()
		{
			TestTrue(
				TEXT("playing failed"),
				ANightmareFlowPlayerController::ShouldEnterFailPopup(
					ENightmareFlowPhase::Playing,
					ENightmareMatchState::Failed));
			TestFalse(
				TEXT("playing still playing"),
				ANightmareFlowPlayerController::ShouldEnterFailPopup(
					ENightmareFlowPhase::Playing,
					ENightmareMatchState::Playing));
			TestFalse(
				TEXT("main menu failed"),
				ANightmareFlowPlayerController::ShouldEnterFailPopup(
					ENightmareFlowPhase::MainMenu,
					ENightmareMatchState::Failed));
			TestFalse(
				TEXT("already popup"),
				ANightmareFlowPlayerController::ShouldEnterFailPopup(
					ENightmareFlowPhase::FailedPopup,
					ENightmareMatchState::Failed));
		});
	});
}

#endif
