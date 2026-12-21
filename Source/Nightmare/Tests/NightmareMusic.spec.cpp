#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareMusicSubsystem.h"

BEGIN_DEFINE_SPEC(FNightmareMusicSpec,
	"Nightmare.Music",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareMusicSpec)

void FNightmareMusicSpec::Define()
{
	Describe("music track per flow phase", [this]()
	{
		It("maps menu/playing/countdown popups", [this]()
		{
			TestTrue(TEXT("menu"), UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase::MainMenu) == ENightmareMusicTrack::Menu);
			TestTrue(TEXT("gameplay"), UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase::Playing) == ENightmareMusicTrack::Gameplay);
			TestTrue(TEXT("failed countdown"), UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase::FailedPopup) == ENightmareMusicTrack::Countdown);
			TestTrue(TEXT("won countdown"), UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase::WonPopup) == ENightmareMusicTrack::Countdown);
		});

		It("keeps volumes balanced and audible", [this]()
		{
			for (ENightmareMusicTrack Track : {ENightmareMusicTrack::Menu, ENightmareMusicTrack::Gameplay, ENightmareMusicTrack::Countdown})
			{
				const float Volume = UNightmareMusicSubsystem::VolumeForTrack(Track);
				TestTrue(TEXT("volume in range"), Volume > 0.5f && Volume <= 1.0f);
			}
			TestTrue(TEXT("gameplay under menu"), UNightmareMusicSubsystem::VolumeForTrack(ENightmareMusicTrack::Gameplay) < UNightmareMusicSubsystem::VolumeForTrack(ENightmareMusicTrack::Menu));
		});
	});
}

#endif
