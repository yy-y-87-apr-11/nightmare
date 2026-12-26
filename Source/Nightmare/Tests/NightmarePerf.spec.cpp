// Copyright Epic Games, Inc. All Rights Reserved.
#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmarePerfSubsystem.h"

BEGIN_DEFINE_SPEC(FNightmarePerfSpec, "Nightmare.Perf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmarePerfSpec)

namespace
{
	FString FindValue(const TArray<TPair<FString, FString>>& Values,
		const TCHAR* Name)
	{
		for (const TPair<FString, FString>& Pair : Values)
		{
			if (Pair.Key == Name)
			{
				return Pair.Value;
			}
		}
		return FString();
	}
}

void FNightmarePerfSpec::Define()
{
	Describe("UNightmarePerfSubsystem preset tables", [this]()
	{
		It("low preset cuts render scale and fog froxels, keeps the mood knobs", [this]()
		{
			const auto Low = UNightmarePerfSubsystem::GetPresetValues(
				ENightmarePerfPreset::Low);
			TestEqual(TEXT("low screen percentage"),
				FindValue(Low, TEXT("r.ScreenPercentage")), FString(TEXT("60")));
			TestEqual(TEXT("low fog grid pixel size"),
				FindValue(Low, TEXT("r.VolumetricFog.GridPixelSize")),
				FString(TEXT("64")));
			TestEqual(TEXT("low fog grid z"),
				FindValue(Low, TEXT("r.VolumetricFog.GridSizeZ")),
				FString(TEXT("16")));
			TestEqual(TEXT("low lumen reflections off"),
				FindValue(Low, TEXT("r.Lumen.Reflections.Allow")),
				FString(TEXT("0")));
			TestEqual(TEXT("low lumen diffuse indirect off"),
				FindValue(Low, TEXT("r.Lumen.DiffuseIndirect.Allow")),
				FString(TEXT("0")));
			TestEqual(TEXT("low fog history supersample"),
				FindValue(Low, TEXT("r.VolumetricFog.HistoryMissSupersampleCount")),
				FString(TEXT("1")));
			TestEqual(TEXT("low streaming pool"),
				FindValue(Low, TEXT("r.Streaming.PoolSize")),
				FString(TEXT("900")));
			TestEqual(TEXT("low view distance scale"),
				FindValue(Low, TEXT("r.ViewDistanceScale")),
				FString(TEXT("0.55")));
			TestEqual(TEXT("low ssr off"),
				FindValue(Low, TEXT("r.SSR.Quality")), FString(TEXT("0")));
			// UE 5.7+ renamed r.TranslucencyLightingVolumeDim; the old
			// name fires an ensure in ConsoleManager on every apply.
			TestEqual(TEXT("low translucency volume dim (new cvar name)"),
				FindValue(Low, TEXT("r.TranslucencyLightingVolume.Dim")),
				FString(TEXT("32")));
			TestTrue(TEXT("deprecated cvar name not used"),
				FindValue(Low, TEXT("r.TranslucencyLightingVolumeDim")).IsEmpty());
			// Fog density/extinction are art direction: the preset
			// must never touch them (fog off A/B measured no gain).
			TestTrue(TEXT("preset never touches fog density"),
				FindValue(Low, TEXT("r.VolumetricFog")).IsEmpty());
			// GI/reflection method 0 on Low is a visual no-op
			// (diffuse indirect + reflections already off) that
			// stops Lumen scene upkeep in the late phase.
			TestEqual(TEXT("low GI method off"),
				FindValue(Low, TEXT("r.DynamicGlobalIlluminationMethod")),
				FString(TEXT("0")));
			TestEqual(TEXT("low reflection method off"),
				FindValue(Low, TEXT("r.ReflectionMethod")),
				FString(TEXT("0")));
			TestEqual(TEXT("low vsync off (no 33ms quantization)"),
				FindValue(Low, TEXT("r.VSync")), FString(TEXT("0")));
			TestEqual(TEXT("low fps cap"),
				FindValue(Low, TEXT("t.MaxFPS")), FString(TEXT("60")));
			TestEqual(TEXT("low bloom off (post at output res)"),
				FindValue(Low, TEXT("r.BloomQuality")), FString(TEXT("0")));
			TestEqual(TEXT("low FXAA instead of TSR"),
				FindValue(Low, TEXT("r.AntiAliasingMethod")),
				FString(TEXT("1")));
		});

		It("high preset restores engine defaults for the same variables", [this]()
		{
			const auto Low = UNightmarePerfSubsystem::GetPresetValues(
				ENightmarePerfPreset::Low);
			const auto High = UNightmarePerfSubsystem::GetPresetValues(
				ENightmarePerfPreset::High);
			TestEqual(TEXT("same variable count"), High.Num(), Low.Num());
			TestEqual(TEXT("high screen percentage"),
				FindValue(High, TEXT("r.ScreenPercentage")), FString(TEXT("100")));
			TestEqual(TEXT("high fog grid pixel size"),
				FindValue(High, TEXT("r.VolumetricFog.GridPixelSize")),
				FString(TEXT("8")));
			TestEqual(TEXT("high fog grid z"),
				FindValue(High, TEXT("r.VolumetricFog.GridSizeZ")),
				FString(TEXT("128")));
			TestEqual(TEXT("high lumen reflections on"),
				FindValue(High, TEXT("r.Lumen.Reflections.Allow")),
				FString(TEXT("1")));
			for (int32 i = 0; i < Low.Num(); ++i)
			{
				TestEqual(TEXT("same variable order"), High[i].Key, Low[i].Key);
				TestTrue(TEXT("low differs from high"),
					High[i].Value != Low[i].Value);
			}
		});
	});

	Describe("UNightmarePerfSubsystem auto heuristic", [this]()
	{
		It("sends low-end class GPUs to Low", [this]()
		{
			TestTrue(TEXT("3060 laptop"),
				UNightmarePerfSubsystem::DecideAutoPreset(
					TEXT("NVIDIA GeForce RTX 3060 Laptop GPU"))
					== ENightmarePerfPreset::Low);
			TestTrue(TEXT("gtx 1650"),
				UNightmarePerfSubsystem::DecideAutoPreset(
					TEXT("NVIDIA GeForce GTX 1650"))
					== ENightmarePerfPreset::Low);
			TestTrue(TEXT("intel integrated"),
				UNightmarePerfSubsystem::DecideAutoPreset(
					TEXT("Intel(R) UHD Graphics 770"))
					== ENightmarePerfPreset::Low);
			TestTrue(TEXT("amd apu"),
				UNightmarePerfSubsystem::DecideAutoPreset(
					TEXT("AMD Radeon(TM) Graphics"))
					== ENightmarePerfPreset::Low);
		});

		It("keeps stronger desktops on High", [this]()
		{
			TestTrue(TEXT("4070"),
				UNightmarePerfSubsystem::DecideAutoPreset(
					TEXT("NVIDIA GeForce RTX 4070"))
					== ENightmarePerfPreset::High);
			TestTrue(TEXT("rx 7800"),
				UNightmarePerfSubsystem::DecideAutoPreset(
					TEXT("AMD Radeon RX 7800 XT"))
					== ENightmarePerfPreset::High);
			TestTrue(TEXT("unknown adapter defaults High"),
				UNightmarePerfSubsystem::DecideAutoPreset(TEXT(""))
					== ENightmarePerfPreset::High);
		});
	});

	Describe("UNightmarePerfSubsystem preset names", [this]()
	{
		It("parses low/high/auto case-insensitively and rejects junk", [this]()
		{
			ENightmarePerfPreset Out = ENightmarePerfPreset::Auto;
			TestTrue(TEXT("low"), UNightmarePerfSubsystem::ParsePresetName(
				TEXT("LOW"), Out) && Out == ENightmarePerfPreset::Low);
			TestTrue(TEXT("high"), UNightmarePerfSubsystem::ParsePresetName(
				TEXT(" high "), Out) && Out == ENightmarePerfPreset::High);
			TestTrue(TEXT("auto"), UNightmarePerfSubsystem::ParsePresetName(
				TEXT("auto"), Out) && Out == ENightmarePerfPreset::Auto);
			TestFalse(TEXT("junk rejected"),
				UNightmarePerfSubsystem::ParsePresetName(TEXT("ultra"), Out));
		});
	});
}
#endif
