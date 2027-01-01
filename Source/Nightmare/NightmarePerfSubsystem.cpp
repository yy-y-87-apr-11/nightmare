// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmarePerfSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"
#include "ContentStreaming.h"

#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"

#include "NightmareEnemyActor.h"
#include "NightmareGrenadeActor.h"
#include "NightmareLoadingGateWidget.h"
#include "NightmarePickupActor.h"
#include "NightmareProjectileActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogNightmarePerf, Log, All);

namespace
{
	// Gate timing: long enough to read as intentional, capped so a
	// pathological stream/compile backlog can never trap the player.
	constexpr float GateMinSeconds = 2.0f;
	constexpr float GateMaxSeconds = 20.0f;
	// Per-tick texture-streaming budget while the veil is up. Blocking
	// briefly behind a loading screen is the point of the gate.
	constexpr float GateStreamBudgetSeconds = 0.03f;
	constexpr int32 GateViewportZOrder = 500; // above menu (100) / popup (200)

	const TCHAR* PerfConfigSection = TEXT("NightmarePerf");
	const TCHAR* PerfConfigKey = TEXT("Preset");
}

const TCHAR* UNightmarePerfSubsystem::PresetName(ENightmarePerfPreset Preset)
{
	switch (Preset)
	{
	case ENightmarePerfPreset::Low: return TEXT("low");
	case ENightmarePerfPreset::High: return TEXT("high");
	default: return TEXT("auto");
	}
}

bool UNightmarePerfSubsystem::ParsePresetName(const FString& Text,
	ENightmarePerfPreset& Out)
{
	const FString Lower = Text.TrimStartAndEnd().ToLower();
	if (Lower == TEXT("low")) { Out = ENightmarePerfPreset::Low; return true; }
	if (Lower == TEXT("high")) { Out = ENightmarePerfPreset::High; return true; }
	if (Lower == TEXT("auto")) { Out = ENightmarePerfPreset::Auto; return true; }
	return false;
}

ENightmarePerfPreset UNightmarePerfSubsystem::DecideAutoPreset(
	const FString& AdapterName)
{
	// Heuristic only; the player can always override with the console
	// command (persisted) or -NightmarePerf=. Targets the class of
	// machine this project is known to struggle on (RTX 3060 Laptop
	// 6GB measured ~19ms/frame at 720p before this preset) and weaker,
	// while leaving stronger desktops on the full look.
	const FString Name = AdapterName.ToLower();
	static const TCHAR* LowMarkers[] = {
		TEXT("intel"),            // integrated UHD / Iris / Arc iGPU class
		TEXT("radeon(tm) graphics"), // AMD APU integrated
		TEXT("radeon graphics"),
		TEXT("vega"),
		TEXT("gtx 16"),           // GTX 1650 / 1660 family
		TEXT("gtx 10"),           // GTX 1050 / 1060 / 1070 / 1080 era
		TEXT("rtx 3050"),
		TEXT("rtx 3060"),         // incl. Laptop 6GB (dev machine class)
		TEXT("rx 5500"),
		TEXT("rx 5600"),
		TEXT("rx 6400"),
		TEXT("rx 6500"),
	};
	for (const TCHAR* Marker : LowMarkers)
	{
		if (Name.Contains(Marker))
		{
			return ENightmarePerfPreset::Low;
		}
	}
	return ENightmarePerfPreset::High;
}

TArray<TPair<FString, FString>> UNightmarePerfSubsystem::GetPresetValues(
	ENightmarePerfPreset Resolved)
{
	// Renderer console variables only -- no asset deletion/trimming,
	// fog density/extinction and art direction untouched. Low keeps
	// Lumen GI + volumetric fog (the mood) but makes each cheaper:
	//  - ScreenPercentage 85: renders 1632x918 upscaled to 1080p.
	//  - Volumetric fog froxel grid 16px/64z instead of 8px/128z:
	//    ~1/8 the froxels, same fog look at survival-game distances.
	//  - Lumen reflections off (GI stays): reflection probe gather is
	//    a large slice of Lumen cost at 1080p; sky/specular fallback.
	//  - VSM physical page pool halved + shadow map cap 1024.
	//  - Bloom / motion blur / DOF quality down (postprocess already
	//    carries grain+vignette; these are the expensive extras).
	// High restores engine defaults for the same variables so toggling
	// back is exact, not "whatever was set before".
	const bool bLow = (Resolved == ENightmarePerfPreset::Low);
	auto V = [](const TCHAR* Name, const TCHAR* Low, const TCHAR* High,
		bool bUseLow)
	{
		return TPair<FString, FString>(Name, bUseLow ? Low : High);
	};
	return {
		// 2026-12-26 fullscreen-equivalent profile: 116% on the
		// 888x500 offscreen cap renders 1031x580 (the user's
		// fullscreen Low pixel count) and late phase still read
		// Frame 13-15/GPU ~9.4ms, pan camera included, fog/
		// shadow/post all-off no gain -- scene passes are not
		// the user's 30.8ms. Remaining gap is live-session
		// present/post-at-output-res + vsync quantization
		// (Input 107ms). Low buys headroom under the vsync
		// interval instead: render scale 67->60, bloom off
		// (post runs at output res), vsync off + 60fps cap
		// so a frame over 16.7ms cannot lock to 33.3ms.
		V(TEXT("r.ScreenPercentage"), TEXT("60"), TEXT("100"), bLow),
		// 2026-12-26 denser-fog standalone: GPU 53/Frame 54ms,
		// VRAM 3.19/3.93GB, 1797 draws. Froxel grid 24px/48z ->
		// 32px/32z is ~0.375x the froxels; extinction/density
		// (art direction) untouched, fog just gets coarser.
		V(TEXT("r.VolumetricFog.GridPixelSize"), TEXT("64"), TEXT("8"), bLow),
		V(TEXT("r.VolumetricFog.GridSizeZ"), TEXT("16"), TEXT("128"), bLow),
		V(TEXT("r.VolumetricFog.HistoryWeight"), TEXT("0.95"), TEXT("0.9"), bLow),
		V(TEXT("r.Lumen.Reflections.Allow"), TEXT("0"), TEXT("1"), bLow),
		// 2026-12-26 second standalone launch (Editor still open):
		// Frame 42-45/GPU 41-44ms at only 960x540-1152x648 render
		// res, VRAM budget shrunk to 3.91GB by the Editor. Fog state
		// does not persist across processes (extinction restarts at
		// 4) and shader/PSO cache would make launch 2 faster, not
		// slower; sustained GPU time is Editor contention + Lumen
		// GI/VSM/fog cost. Low now drops Lumen diffuse indirect
		// (SkyLight/moon/lanterns remain) and fog history
		// supersampling, the two passes fog-heavy frames pay most.
		V(TEXT("r.Lumen.DiffuseIndirect.Allow"), TEXT("0"), TEXT("1"), bLow),
		V(TEXT("r.VolumetricFog.HistoryMissSupersampleCount"),
			TEXT("1"), TEXT("4"), bLow),
		V(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"),
			TEXT("32"), TEXT("8"), bLow),
		V(TEXT("r.Shadow.Virtual.MaxPhysicalPages"),
			TEXT("1024"), TEXT("4096"), bLow),
		V(TEXT("r.Shadow.MaxResolution"), TEXT("512"), TEXT("2048"), bLow),
		V(TEXT("r.BloomQuality"), TEXT("0"), TEXT("5"), bLow),
		V(TEXT("r.MotionBlurQuality"), TEXT("0"), TEXT("4"), bLow),
		V(TEXT("r.DepthOfFieldQuality"), TEXT("0"), TEXT("2"), bLow),
		// 2026-12-26 stat unit (RTX 3060 Laptop, Low already active):
		// Frame 16.67 / GPU 14.59 / VRAM 4.64 of 5.10GB budget /
		// 1038 draws at 946x687 render res (85% of the PIE viewport,
		// not true 1080p). Three safe Low-only trims, art untouched:
		// 1) VRAM headroom: texture pool 2000->1600MB (config value
		//    is the High restore). Streaming may soften far textures
		//    under pressure instead of spiking VRAM past budget.
		V(TEXT("r.Streaming.PoolSize"), TEXT("900"), TEXT("2000"), bLow),
		// 2) Draw/LOD: fog already hides the far field, so pull view
		//    distance in 15% and bias skeletal LOD one step (small
		//    on-screen characters) against the 1038-draw frame.
		V(TEXT("r.ViewDistanceScale"), TEXT("0.55"), TEXT("1"), bLow),
		V(TEXT("r.SkeletalMeshLODBias"), TEXT("1"), TEXT("0"), bLow),
		// 3) Post/translucency: Lumen reflections are already off on
		//    Low, so SSR fallback gather is pure cost; halve the
		//    translucency lighting volume (fog/particles are coarse).
		V(TEXT("r.SSR.Quality"), TEXT("0"), TEXT("3"), bLow),
		V(TEXT("r.TranslucencyLightingVolume.Dim"),
			TEXT("32"), TEXT("64"), bLow),
		// 2026-12-26 standalone 1080p: VRAM exhausted 3.03/3.03GB
		// budget (Editor sharing VRAM), Frame 56.69/GPU 55.45ms.
		// Cap pool to actual VRAM budget and bias streaming mips
		// one step so textures soften instead of exhausting VRAM.
		V(TEXT("r.Streaming.LimitPoolSizeToVRAM"),
			TEXT("1"), TEXT("0"), bLow),
		V(TEXT("r.Streaming.MipBias"), TEXT("2"), TEXT("0"), bLow),
		// 2026-12-26 late phase still GPU 26-36 / Frame 27-37ms at
		// 1030x579 render, draws 910-1656, while early PERFCAP at
		// the same Low preset reads 12.8/13.8ms and volumetric fog
		// off measured no faster (13.6/14.6, noise): the froxel
		// grid is already 64px/16z, so fog is not the late cost
		// and stays on (mood). Two fullscreen passes remain:
		// 1) TSR upscaling 67%->100% every frame; FXAA is far
		//    cheaper and fog hides the aliasing it leaves.
		V(TEXT("r.AntiAliasingMethod"), TEXT("1"), TEXT("4"), bLow),
		// 2) Lumen scene/surface-cache updates still run although
		//    diffuse indirect and reflections are already off on
		//    Low, i.e. Lumen contributes nothing visually there.
		//    Method 0 is a visual no-op on Low and stops the
		//    upkeep. Applies at startup; toggling Low->High in
		//    console may need a restart to rebuild Lumen.
		V(TEXT("r.DynamicGlobalIlluminationMethod"),
			TEXT("0"), TEXT("1"), bLow),
		V(TEXT("r.ReflectionMethod"), TEXT("0"), TEXT("1"), bLow),
		V(TEXT("r.VSync"), TEXT("0"), TEXT("1"), bLow),
		V(TEXT("t.MaxFPS"), TEXT("60"), TEXT("0"), bLow),
	};
}

void UNightmarePerfSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	PresetCommand = IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("NightmarePerfPreset"),
		TEXT("NightmarePerfPreset low|high|auto -- apply + persist the "
			"quality preset (no argument prints the current preset)."),
		FConsoleCommandWithArgsDelegate::CreateUObject(
			this, &UNightmarePerfSubsystem::HandlePresetCommand),
		ECVF_Default);

	// 1) Command line (not persisted; PERFCAP A/B, support override).
	FString CmdPreset;
	if (FParse::Value(FCommandLine::Get(), TEXT("NightmarePerf="), CmdPreset))
	{
		ENightmarePerfPreset Parsed;
		if (ParsePresetName(CmdPreset, Parsed))
		{
			ApplyPreset(Parsed, TEXT("commandline"));
			StartGateIfNeeded();
			return;
		}
		UE_LOG(LogNightmarePerf, Warning,
			TEXT("PERFPRESET ignoring invalid -NightmarePerf=%s"), *CmdPreset);
	}

	// 2) Saved player choice.
	FString SavedPreset;
	if (GConfig && GConfig->GetString(PerfConfigSection, PerfConfigKey,
		SavedPreset, GGameUserSettingsIni))
	{
		ENightmarePerfPreset Parsed;
		if (ParsePresetName(SavedPreset, Parsed))
		{
			ApplyPreset(Parsed, TEXT("saved"));
			StartGateIfNeeded();
			return;
		}
	}

	// 3) Auto heuristic.
	ApplyPreset(ENightmarePerfPreset::Auto, TEXT("auto"));
	StartGateIfNeeded();
}

void UNightmarePerfSubsystem::Deinitialize()
{
	// Never leave settlement caps behind for the next session.
	SetSettlementDownscale(false, nullptr);
	if (PresetCommand)
	{
		IConsoleManager::Get().UnregisterConsoleObject(PresetCommand);
		PresetCommand = nullptr;
	}
	Super::Deinitialize();
}

void UNightmarePerfSubsystem::ApplyPreset(ENightmarePerfPreset Preset,
	const TCHAR* Source)
{
	// Toggling preset mid-settlement: restore first so the saved
	// pre-settlement values cannot overwrite the new preset on
	// exit, then re-apply the caps over the new preset.
	const bool bWasSettlement = bSettlementDownscaleActive;
	if (bWasSettlement)
	{
		SetSettlementDownscale(false, nullptr);
	}
	ResolvedPreset = (Preset == ENightmarePerfPreset::Auto)
		? DecideAutoPreset(GRHIAdapterName)
		: Preset;

	UE_LOG(LogNightmarePerf, Display,
		TEXT("PERFPRESET apply requested=%s resolved=%s source=%s adapter=%s"),
		PresetName(Preset), PresetName(ResolvedPreset), Source,
		*GRHIAdapterName);

	for (const TPair<FString, FString>& Pair : GetPresetValues(ResolvedPreset))
	{
		if (IConsoleVariable* CVar =
			IConsoleManager::Get().FindConsoleVariable(*Pair.Key))
		{
			CVar->Set(*Pair.Value, ECVF_SetByConsole);
			UE_LOG(LogNightmarePerf, Display, TEXT("PERFPRESET %s=%s"),
				*Pair.Key, *Pair.Value);
		}
		else
		{
			// Never silently pretend a knob exists on this engine build.
			UE_LOG(LogNightmarePerf, Warning,
				TEXT("PERFPRESET missing cvar %s (skipped)"), *Pair.Key);
		}
	}
	if (bWasSettlement)
	{
		SetSettlementDownscale(true, GetWorld());
	}
}

TArray<TPair<FString, FString>>
UNightmarePerfSubsystem::GetSettlementValues()
{
	// The settlement panel is UMG at output resolution, so the
	// world behind it can render far cheaper without the panel
	// itself softening. Caps only: ClampSettlementValue keeps any
	// player value that is already cheaper.
	return {
		{ TEXT("t.MaxFPS"), TEXT("30") },
		{ TEXT("r.ScreenPercentage"), TEXT("30") },
		{ TEXT("r.VolumetricFog.GridPixelSize"), TEXT("128") },
		{ TEXT("r.VolumetricFog.GridSizeZ"), TEXT("8") },
		{ TEXT("r.ViewDistanceScale"), TEXT("0.35") },
		{ TEXT("r.Shadow.MaxResolution"), TEXT("256") },
	};
}

float UNightmarePerfSubsystem::ClampSettlementValue(const FString& Name,
	float Current, float Cap)
{
	if (Name == TEXT("t.MaxFPS"))
	{
		// 0 = uncapped (High preset); a lower player cap stays.
		return (Current <= 0.0f || Current > Cap) ? Cap : Current;
	}
	if (Name == TEXT("r.VolumetricFog.GridPixelSize"))
	{
		// Larger pixels = coarser/cheaper froxel grid.
		return FMath::Max(Current, Cap);
	}
	return FMath::Min(Current, Cap);
}

void UNightmarePerfSubsystem::SetSettlementDownscale(bool bEnable,
	UWorld* World)
{
	if (bEnable == bSettlementDownscaleActive)
	{
		return;
	}
	if (!bEnable)
	{
		for (const TPair<FString, FString>& Pair : SavedSettlementValues)
		{
			if (IConsoleVariable* CVar =
				IConsoleManager::Get().FindConsoleVariable(*Pair.Key))
			{
				CVar->Set(*Pair.Value, ECVF_SetByConsole);
			}
		}
		int32 Restored = 0;
		for (const TWeakObjectPtr<UPrimitiveComponent>& Weak :
			HiddenSettlementComponents)
		{
			if (UPrimitiveComponent* Comp = Weak.Get())
			{
				Comp->SetVisibility(true);
				++Restored;
			}
		}
		int32 Unfrozen = 0;
		for (const TWeakObjectPtr<AActor>& Weak : FrozenSettlementActors)
		{
			if (AActor* Actor = Weak.Get())
			{
				Actor->SetActorTickEnabled(true);
				++Unfrozen;
			}
		}
		for (const TWeakObjectPtr<UPrimitiveComponent>& Weak :
			FrozenSettlementComponents)
		{
			if (UPrimitiveComponent* Comp = Weak.Get())
			{
				Comp->SetComponentTickEnabled(true);
			}
		}
		UE_LOG(LogNightmarePerf, Display,
			TEXT("SETTLEMENTPERF restore cvars=%d components=%d "
				"unfrozenActors=%d"),
			SavedSettlementValues.Num(), Restored, Unfrozen);
		SavedSettlementValues.Reset();
		HiddenSettlementComponents.Reset();
		FrozenSettlementActors.Reset();
		FrozenSettlementComponents.Reset();
		bSettlementDownscaleActive = false;
		return;
	}

	if (FPlatformMisc::GetEnvironmentVariable(
			TEXT("NIGHTMARE_DISABLE_SETTLEMENT_DOWNSCALE")) == TEXT("1"))
	{
		// PERFCAP A/B baseline: same settlement panel, no downscale.
		UE_LOG(LogNightmarePerf, Display,
			TEXT("SETTLEMENTPERF skipped (env disable, A/B baseline)"));
		return;
	}

	SavedSettlementValues.Reset();
	for (const TPair<FString, FString>& Pair : GetSettlementValues())
	{
		IConsoleVariable* CVar =
			IConsoleManager::Get().FindConsoleVariable(*Pair.Key);
		if (!CVar)
		{
			UE_LOG(LogNightmarePerf, Warning,
				TEXT("SETTLEMENTPERF missing cvar %s (skipped)"), *Pair.Key);
			continue;
		}
		const FString Current = CVar->GetString();
		SavedSettlementValues.Emplace(Pair.Key, Current);
		const float Applied = ClampSettlementValue(Pair.Key,
			FCString::Atof(*Current), FCString::Atof(*Pair.Value));
		CVar->Set(*FString::SanitizeFloat(Applied), ECVF_SetByConsole);
		UE_LOG(LogNightmarePerf, Display,
			TEXT("SETTLEMENTPERF %s %s -> %s"), *Pair.Key, *Current,
			*FString::SanitizeFloat(Applied));
	}

	// Hide late-phase draws locally: enemies, pickups (incl. their
	// label widget components), projectiles and grenades, and
	// freeze their tick. First PERFCAP A/B (2027-01-01, proxy):
	// hiding alone left raw frame cost unchanged (13.2/14.4ms
	// baseline vs 13.5/14.0ms hidden, noise) -- actor/component
	// tick (AI, pickup bob/labels, anim pose) is the remaining
	// cost, not the draws. The round is over, so freezing is
	// safe; restore re-enables exactly what was ticking. On a
	// listen-server host enemy positions simply stop replicating
	// movement, the frozen backdrop all clients should see.
	HiddenSettlementComponents.Reset();
	FrozenSettlementActors.Reset();
	FrozenSettlementComponents.Reset();
	int32 HiddenActors = 0;
	if (World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* Actor = *It;
			if (!Actor->IsA<ANightmareEnemyActor>()
				&& !Actor->IsA<ANightmarePickupActor>()
				&& !Actor->IsA<ANightmareProjectileActor>()
				&& !Actor->IsA<ANightmareGrenadeActor>())
			{
				continue;
			}
			TArray<UPrimitiveComponent*> Comps;
			Actor->GetComponents<UPrimitiveComponent>(Comps);
			bool bHidAny = false;
			for (UPrimitiveComponent* Comp : Comps)
			{
				if (!Comp)
				{
					continue;
				}
				if (Comp->IsVisible())
				{
					Comp->SetVisibility(false);
					HiddenSettlementComponents.Add(Comp);
					bHidAny = true;
				}
				if (Comp->IsComponentTickEnabled())
				{
					Comp->SetComponentTickEnabled(false);
					FrozenSettlementComponents.Add(Comp);
				}
			}
			if (Actor->IsActorTickEnabled())
			{
				Actor->SetActorTickEnabled(false);
				FrozenSettlementActors.Add(Actor);
			}
			if (bHidAny)
			{
				++HiddenActors;
			}
		}
	}
	bSettlementDownscaleActive = true;
	UE_LOG(LogNightmarePerf, Display,
		TEXT("SETTLEMENTPERF apply hiddenActors=%d hiddenComponents=%d "
			"frozenActors=%d frozenComponents=%d"),
		HiddenActors, HiddenSettlementComponents.Num(),
		FrozenSettlementActors.Num(), FrozenSettlementComponents.Num());
}

void UNightmarePerfSubsystem::HandlePresetCommand(
	const TArray<FString>& Args)
{
	if (Args.Num() == 0)
	{
		UE_LOG(LogNightmarePerf, Display,
			TEXT("PERFPRESET current resolved=%s adapter=%s"),
			PresetName(ResolvedPreset), *GRHIAdapterName);
		return;
	}
	ENightmarePerfPreset Parsed;
	if (!ParsePresetName(Args[0], Parsed))
	{
		UE_LOG(LogNightmarePerf, Warning,
			TEXT("PERFPRESET usage: NightmarePerfPreset low|high|auto"));
		return;
	}
	ApplyPreset(Parsed, TEXT("console"));
	if (GConfig)
	{
		GConfig->SetString(PerfConfigSection, PerfConfigKey,
			PresetName(Parsed), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void UNightmarePerfSubsystem::StartGateIfNeeded()
{
	// Headless / automation runs must never sit behind a veil: capture
	// and acceptance drive the menu programmatically, NullRHI has no
	// shaders to warm, and a dedicated server has no menu at all.
	const FString CmdLine = FCommandLine::Get();
	const bool bSkip =
		!FApp::CanEverRender()
		|| IsRunningDedicatedServer()
		|| FParse::Param(*CmdLine, TEXT("NightmareCapture"))
		|| FParse::Param(*CmdLine, TEXT("NightmareAcceptance"))
		|| FParse::Param(*CmdLine, TEXT("NightmareNoLoadingGate"));
	if (bSkip)
	{
		bGateDone = true;
		UE_LOG(LogNightmarePerf, Display,
			TEXT("LOADINGGATE skipped (capture/acceptance/headless)"));
		return;
	}
	bGatePending = true;
}

void UNightmarePerfSubsystem::Tick(float DeltaTime)
{
	if (bGatePending && !bGateActive)
	{
		UWorld* World = GetWorld();
		APlayerController* PC = World ? World->GetFirstPlayerController()
			: nullptr;
		if (!World || !PC || !PC->IsLocalController())
		{
			return; // world/menu not up yet; keep waiting
		}
		GateWidget = CreateWidget<UNightmareLoadingGateWidget>(
			PC, UNightmareLoadingGateWidget::StaticClass());
		if (!GateWidget)
		{
			FinishGate(TEXT("widget-create-failed"));
			return;
		}
		GateWidget->AddToViewport(GateViewportZOrder);
		GateWidget->SetGateProgress(0.0f, TEXT("正在喚醒小鎮…"));
		bGatePending = false;
		bGateActive = true;
		GateElapsed = 0.0f;
		UE_LOG(LogNightmarePerf, Display, TEXT("LOADINGGATE shown"));
		return;
	}

	if (!bGateActive)
	{
		return;
	}

	GateElapsed += DeltaTime;

	// Stage 1: shader compile jobs (Editor/PIE first run; cooked
	// builds ship precompiled shaders so this is usually already 0).
	const int32 ShaderJobs = GShaderCompilingManager
		? GShaderCompilingManager->GetNumRemainingJobs() : 0;
	ShaderPeakJobs = FMath::Max(ShaderPeakJobs, ShaderJobs);
	const float ShaderFrac = ShaderPeakJobs > 0
		? 1.0f - float(ShaderJobs) / float(ShaderPeakJobs) : 1.0f;

	// Stage 2: PSO precache, when enabled for the build.
	const int32 PsoRemaining = FShaderPipelineCache::NumPrecompilesRemaining();
	PsoPeakRemaining = FMath::Max(PsoPeakRemaining, PsoRemaining);
	const float PsoFrac = PsoPeakRemaining > 0
		? 1.0f - float(PsoRemaining) / float(PsoPeakRemaining) : 1.0f;

	// Stage 3: texture streaming. Only burn the blocking budget once
	// shaders are (nearly) done, so stages read in order on screen.
	if (!bTexturesSettled && ShaderJobs == 0)
	{
		// Returns streaming requests still in flight; 0 == settled.
		bTexturesSettled = IStreamingManager::Get().StreamAllResources(
			GateStreamBudgetSeconds) == 0;
	}

	const float TimeFrac = FMath::Clamp(GateElapsed / GateMinSeconds, 0.0f, 1.0f);
	float Progress = 0.45f * ShaderFrac + 0.15f * PsoFrac
		+ 0.30f * (bTexturesSettled ? 1.0f : 0.0f) + 0.10f * TimeFrac;

	FString Status;
	if (ShaderJobs > 0)
	{
		Status = FString::Printf(TEXT("編譯著色器…（剩 %d）"), ShaderJobs);
	}
	else if (PsoRemaining > 0)
	{
		Status = FString::Printf(TEXT("預備管線…（剩 %d）"), PsoRemaining);
	}
	else if (!bTexturesSettled)
	{
		Status = TEXT("載入貼圖…");
	}
	else
	{
		Status = TEXT("月亮升起來了。");
	}

	const bool bWarm = ShaderJobs == 0 && PsoRemaining == 0 && bTexturesSettled;
	if (bWarm && GateElapsed >= GateMinSeconds)
	{
		if (GateWidget)
		{
			GateWidget->SetGateProgress(1.0f, Status);
		}
		FinishGate(TEXT("warm"));
		return;
	}
	if (GateElapsed >= GateMaxSeconds)
	{
		UE_LOG(LogNightmarePerf, Warning,
			TEXT("LOADINGGATE cap hit shaderJobs=%d pso=%d texturesSettled=%d"),
			ShaderJobs, PsoRemaining, bTexturesSettled ? 1 : 0);
		FinishGate(TEXT("cap"));
		return;
	}

	Progress = FMath::Min(Progress, 0.97f);
	if (GateWidget)
	{
		GateWidget->SetGateProgress(Progress, Status);
	}
}

void UNightmarePerfSubsystem::FinishGate(const TCHAR* Reason)
{
	if (GateWidget)
	{
		GateWidget->RemoveFromParent();
		GateWidget = nullptr;
	}
	bGatePending = false;
	bGateActive = false;
	bGateDone = true;
	UE_LOG(LogNightmarePerf, Display,
		TEXT("LOADINGGATE done reason=%s elapsed=%.2fs"), Reason, GateElapsed);
}

TStatId UNightmarePerfSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNightmarePerfSubsystem, STATGROUP_Tickables);
}
