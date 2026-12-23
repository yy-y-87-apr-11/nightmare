#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareSfxSubsystem.h"

BEGIN_DEFINE_SPEC(FNightmareSfxSpec,
	"Nightmare.Sfx",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareSfxSpec)

void FNightmareSfxSpec::Define()
{
	const TArray<ENightmareSfx> AllSounds = {
		ENightmareSfx::RifleFire, ENightmareSfx::RollCloth,
		ENightmareSfx::Pickup, ENightmareSfx::UseItem,
		ENightmareSfx::PlayerHurt, ENightmareSfx::EnemyGrowl,
		ENightmareSfx::EnemyHit, ENightmareSfx::RoundEscalation,
		ENightmareSfx::RoundHorde, ENightmareSfx::RoundLastStand,
		ENightmareSfx::RoundSettlement,
	};

	Describe("sfx asset table", [this, AllSounds]()
	{
		It("gives every sound a unique /Game/Audio/Sfx path and a name", [this, AllSounds]()
		{
			TSet<FString> Seen;
			for (ENightmareSfx Sfx : AllSounds)
			{
				const TCHAR* Path = UNightmareSfxSubsystem::AssetPathFor(Sfx);
				TestNotNull(TEXT("asset path"), Path);
				if (Path)
				{
					TestTrue(TEXT("under /Game/Audio/Sfx"),
						FString(Path).StartsWith(TEXT("/Game/Audio/Sfx/sfx_")));
					TestFalse(TEXT("path unique"), Seen.Contains(Path));
					Seen.Add(Path);
				}
				TestTrue(TEXT("name non-empty"),
					FCString::Strlen(UNightmareSfxSubsystem::NameFor(Sfx)) > 0);
			}
			TestNull(TEXT("none has no path"),
				UNightmareSfxSubsystem::AssetPathFor(ENightmareSfx::None));
			TestEqual(TEXT("eleven sounds"), Seen.Num(), 11);
		});

		It("keeps volumes audible but not clipping-hot", [this, AllSounds]()
		{
			for (ENightmareSfx Sfx : AllSounds)
			{
				const float Volume = UNightmareSfxSubsystem::VolumeFor(Sfx);
				TestTrue(TEXT("volume in range"), Volume > 0.4f && Volume <= 1.0f);
			}
			TestEqual(TEXT("none is silent"),
				UNightmareSfxSubsystem::VolumeFor(ENightmareSfx::None), 0.0f);
			// Growl WAV RMS is the hottest; its trim must stay the lowest.
			TestTrue(TEXT("growl trimmed under rifle"),
				UNightmareSfxSubsystem::VolumeFor(ENightmareSfx::EnemyGrowl)
					< UNightmareSfxSubsystem::VolumeFor(ENightmareSfx::RifleFire));
		});

		It("positional sounds are exactly the mono world sounds", [this, AllSounds]()
		{
			for (ENightmareSfx Sfx : AllSounds)
			{
				const bool bPositional = UNightmareSfxSubsystem::IsPositional(Sfx);
				const float MaxDistance = UNightmareSfxSubsystem::MaxDistanceFor(Sfx);
				TestTrue(TEXT("positional iff audible range"),
					bPositional == (MaxDistance > 0.0f));
			}
			TestTrue(TEXT("rifle carries farthest"),
				UNightmareSfxSubsystem::MaxDistanceFor(ENightmareSfx::RifleFire)
					> UNightmareSfxSubsystem::MaxDistanceFor(ENightmareSfx::EnemyGrowl));
			TestTrue(TEXT("roll is close-range only"),
				UNightmareSfxSubsystem::MaxDistanceFor(ENightmareSfx::RollCloth)
					< UNightmareSfxSubsystem::MaxDistanceFor(ENightmareSfx::EnemyHit));
		});

		It("throttles spam and varies pitch within sane bounds", [this, AllSounds]()
		{
			for (ENightmareSfx Sfx : AllSounds)
			{
				TestTrue(TEXT("cooldown positive"),
					UNightmareSfxSubsystem::CooldownFor(Sfx) > 0.0f);
				const FVector2D Pitch = UNightmareSfxSubsystem::PitchRangeFor(Sfx);
				TestTrue(TEXT("pitch range ordered and sane"),
					Pitch.X >= 0.8f && Pitch.X <= Pitch.Y && Pitch.Y <= 1.15f);
			}
			// A pack lunging together must not stack growls.
			TestTrue(TEXT("growl cooldown is the strictest"),
				UNightmareSfxSubsystem::CooldownFor(ENightmareSfx::EnemyGrowl) >= 1.0f);
			// Round cues stay in tune with the music tracks.
			const FVector2D CuePitch =
				UNightmareSfxSubsystem::PitchRangeFor(ENightmareSfx::RoundHorde);
			TestTrue(TEXT("round cue pitch fixed"),
				CuePitch.X == 1.0f && CuePitch.Y == 1.0f);
		});
	});

	Describe("round cue API mapping", [this]()
	{
		It("maps each phase cue to a distinct 2D sound", [this]()
		{
			const TArray<ENightmareRoundCue> Cues = {
				ENightmareRoundCue::Escalation, ENightmareRoundCue::Horde,
				ENightmareRoundCue::LastStand, ENightmareRoundCue::Settlement,
			};
			TSet<ENightmareSfx> Seen;
			for (ENightmareRoundCue Cue : Cues)
			{
				const ENightmareSfx Sfx = UNightmareSfxSubsystem::SfxForRoundCue(Cue);
				TestTrue(TEXT("cue maps to a sound"), Sfx != ENightmareSfx::None);
				TestFalse(TEXT("cue sound distinct"), Seen.Contains(Sfx));
				Seen.Add(Sfx);
				TestFalse(TEXT("cue is 2D"), UNightmareSfxSubsystem::IsPositional(Sfx));
			}
			TestEqual(TEXT("four cues"), Seen.Num(), 4);
		});
	});

	Describe("distance attenuation", [this]()
	{
		It("is full nearby, silent at range, monotonic between", [this]()
		{
			TestEqual(TEXT("2D sounds never attenuate"),
				UNightmareSfxSubsystem::AttenuationForDistance(99999.0f, 0.0f), 1.0f);
			TestEqual(TEXT("point blank full"),
				UNightmareSfxSubsystem::AttenuationForDistance(0.0f, 4500.0f), 1.0f);
			TestEqual(TEXT("inside 2m full"),
				UNightmareSfxSubsystem::AttenuationForDistance(200.0f, 4500.0f), 1.0f);
			TestEqual(TEXT("at max distance silent"),
				UNightmareSfxSubsystem::AttenuationForDistance(4500.0f, 4500.0f), 0.0f);
			TestEqual(TEXT("beyond max silent"),
				UNightmareSfxSubsystem::AttenuationForDistance(9000.0f, 4500.0f), 0.0f);
			float Previous = 1.0f;
			for (float Distance = 200.0f; Distance <= 4500.0f; Distance += 215.0f)
			{
				const float Gain =
					UNightmareSfxSubsystem::AttenuationForDistance(Distance, 4500.0f);
				TestTrue(TEXT("monotonic non-increasing"), Gain <= Previous + KINDA_SMALL_NUMBER);
				TestTrue(TEXT("gain in [0,1]"), Gain >= 0.0f && Gain <= 1.0f);
				Previous = Gain;
			}
		});
	});
}

#endif
