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
		It("maps menu/playing/ending popups", [this]()
		{
			TestTrue(TEXT("menu"), UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase::MainMenu) == ENightmareMusicTrack::Menu);
			TestTrue(TEXT("gameplay"), UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase::Playing) == ENightmareMusicTrack::Gameplay);
			TestTrue(TEXT("failed ending"), UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase::FailedPopup) == ENightmareMusicTrack::Ending);
			TestTrue(TEXT("won ending"), UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase::WonPopup) == ENightmareMusicTrack::Ending);
		});

		It("keeps volumes balanced and audible", [this]()
		{
			for (ENightmareMusicTrack Track : {ENightmareMusicTrack::Menu, ENightmareMusicTrack::Gameplay, ENightmareMusicTrack::Ending})
			{
				const float Volume = UNightmareMusicSubsystem::VolumeForTrack(Track);
				TestTrue(TEXT("volume in range"), Volume > 0.5f && Volume <= 1.0f);
			}
			TestTrue(TEXT("ending offset at beat"), UNightmareMusicSubsystem::StartTimeForTrack(ENightmareMusicTrack::Ending) >= 13.5f && UNightmareMusicSubsystem::StartTimeForTrack(ENightmareMusicTrack::Ending) <= 14.0f);
			TestTrue(TEXT("settlement silence audible"), UNightmareMusicSubsystem::SettlementSilenceSeconds() >= 0.8f);
			TestTrue(TEXT("ending enters fast"), UNightmareMusicSubsystem::EndingFadeInSeconds() <= 0.2f);
			TestTrue(TEXT("settlement dip fast"), UNightmareMusicSubsystem::SettlementDipSeconds() < UNightmareMusicSubsystem::CrossfadeSeconds());
			TestTrue(TEXT("failure ending low"), UNightmareMusicSubsystem::VolumeForPhase(ENightmareFlowPhase::FailedPopup) <= 0.30f && UNightmareMusicSubsystem::VolumeForPhase(ENightmareFlowPhase::FailedPopup) < UNightmareMusicSubsystem::VolumeForPhase(ENightmareFlowPhase::WonPopup) * 0.5f);
			TestTrue(TEXT("crossfade approved"), UNightmareMusicSubsystem::CrossfadeSeconds() >= 0.6f && UNightmareMusicSubsystem::CrossfadeSeconds() <= 0.8f);
			TestTrue(TEXT("gameplay under menu"), UNightmareMusicSubsystem::VolumeForTrack(ENightmareMusicTrack::Gameplay) < UNightmareMusicSubsystem::VolumeForTrack(ENightmareMusicTrack::Menu));
		});
	});
}

#endif
