// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NightmarePerfSubsystem.generated.h"

class IConsoleObject;
class UNightmareLoadingGateWidget;
class UPrimitiveComponent;

/** Scalable quality preset. Auto resolves once at startup. */
enum class ENightmarePerfPreset : uint8
{
	Auto,
	Low,
	High,
};

/**
 * Performance preset + menu loading gate (2026-12-25 general batch).
 *
 * Self-contained on purpose: a GameInstanceSubsystem needs no hooks in
 * the art subsystem / HUD / main menu, so this batch cannot collide
 * with concurrent art work in those files. No assets are deleted or
 * trimmed; the preset only moves renderer console variables.
 *
 * Preset selection, first match wins:
 *   1. Command line  -NightmarePerf=low|high|auto  (not persisted;
 *      used by PERFCAP A/B runs)
 *   2. Saved choice  (console command NightmarePerfPreset low|high|auto,
 *      persisted to GameUserSettings.ini [NightmarePerf] Preset)
 *   3. Auto heuristic on the GPU adapter name: integrated GPUs,
 *      GTX 16xx, RTX 3050/3060 (incl. Laptop) -> Low; anything else
 *      -> High, so a strong desktop keeps the full look by default.
 *
 * Loading gate: on the first menu of the session a gothic veil with a
 * progress bar covers the screen (blocking menu clicks) until shader
 * compile jobs, PSO precache and texture streaming settle, with a
 * minimum display time and a hard cap so it can never trap the player.
 * Skipped for capture/acceptance/headless runs.
 */
UCLASS()
class NIGHTMARE_API UNightmarePerfSubsystem
	: public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bGatePending || bGateActive; }

	/** Apply a preset's console variables now. Logs PERFPRESET lines. */
	void ApplyPreset(ENightmarePerfPreset Preset, const TCHAR* Source);

	ENightmarePerfPreset GetResolvedPreset() const { return ResolvedPreset; }
	bool IsLoadingGateDone() const { return bGateDone; }

	/**
	 * Settlement downscale (2027-01-01): behind the settlement panel
	 * the late-phase world (dense fog, full enemy/pickup draws) kept
	 * rendering at full rate -- 28-32ms frames on the RTX 3060 Laptop
	 * baseline for a dimmed backdrop. While the panel is up, this
	 * client only: caps t.MaxFPS at 30, drops render scale / fog
	 * froxel grid / view distance / shadow resolution (never raising
	 * a value the player already set lower), and hides enemy /
	 * pickup / projectile / grenade primitive components locally
	 * (component visibility is not replicated) and freezes those
	 * actors' + components' tick (round is over; on a listen-server
	 * host this also stops enemy movement replication, which is the
	 * frozen backdrop every client should see, and restore on exit
	 * re-enables exactly what was ticking).
	 * Leaving settlement restores the exact saved console values and
	 * component visibility. Idempotent both ways.
	 * NIGHTMARE_DISABLE_SETTLEMENT_DOWNSCALE=1 skips applying (PERFCAP
	 * A/B baseline only).
	 */
	void SetSettlementDownscale(bool bEnable, UWorld* World);
	bool IsSettlementDownscaleActive() const
	{
		return bSettlementDownscaleActive;
	}

	// --- Pure helpers (unit-tested in NightmarePerf.spec.cpp) ---

	/** Auto heuristic: Low for integrated / GTX16 / RTX3050/3060 class. */
	static ENightmarePerfPreset DecideAutoPreset(const FString& AdapterName);

	/** Console-variable table for a resolved preset (Low or High). */
	static TArray<TPair<FString, FString>> GetPresetValues(
		ENightmarePerfPreset Resolved);

	/** Settlement caps (see SetSettlementDownscale). */
	static TArray<TPair<FString, FString>> GetSettlementValues();

	/**
	 * Clamp a current console value toward the settlement cap:
	 * cheaper-only, so a player value already below the cap (or, for
	 * the fog grid pixel size, already coarser) is kept as-is.
	 * t.MaxFPS 0 means uncapped and becomes the 30 cap.
	 */
	static float ClampSettlementValue(const FString& Name, float Current,
		float Cap);

	static const TCHAR* PresetName(ENightmarePerfPreset Preset);
	static bool ParsePresetName(const FString& Text, ENightmarePerfPreset& Out);

private:
	void HandlePresetCommand(const TArray<FString>& Args);
	void StartGateIfNeeded();
	void FinishGate(const TCHAR* Reason);

	ENightmarePerfPreset ResolvedPreset = ENightmarePerfPreset::High;
	IConsoleObject* PresetCommand = nullptr;

	// Loading-gate state.
	bool bGatePending = false;  // waiting for a world + local player
	bool bGateActive = false;   // veil is on screen
	bool bGateDone = false;     // finished (or skipped) this session
	float GateElapsed = 0.0f;
	int32 ShaderPeakJobs = 0;
	int32 PsoPeakRemaining = 0;
	bool bTexturesSettled = false;

	UPROPERTY()
	TObjectPtr<UNightmareLoadingGateWidget> GateWidget;

	// Settlement downscale state: exact pre-settlement console
	// values (restored verbatim) + locally hidden components.
	bool bSettlementDownscaleActive = false;
	TArray<TPair<FString, FString>> SavedSettlementValues;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> HiddenSettlementComponents;
	// Actors/components whose tick we froze (only those that were
	// ticking), restored on exit.
	TArray<TWeakObjectPtr<AActor>> FrozenSettlementActors;
	TArray<TWeakObjectPtr<UPrimitiveComponent>>
		FrozenSettlementComponents;
};
