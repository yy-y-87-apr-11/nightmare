// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NightmareCaptureSubsystem.generated.h"

/**
 * Art-pipeline scene capture: renders the level from a given camera via
 * SceneCapture2D + render target, writes a PNG, and quits. Inert unless
 * launched with -NightmareCapture. Bypasses the editor viewport, which
 * renders white under -RenderOffScreen in a background session
 * (verified 2026-12-20).
 *
 * Args: -CapturePath=<png> -CaptureLoc=X,Y,Z -CaptureRot=Pitch,Yaw,Roll
 */
UCLASS()
class NIGHTMARE_API UNightmareCaptureSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bActive; }

private:
	// NIGHTMARE_CAPTURE_PICKUPS=1: spawn one pickup of each EffectType at a
	// known lot position (hover height, rotation frozen) plus a 180cm
	// reference column, and log mesh paths/bounds incl. candidate
	// multi-part meshes (medical_box lid/handle/latch, spray pipe/tape).
	void SpawnPickupVerificationRow(UWorld* World);

	// NIGHTMARE_CAPTURE_ANIM=1: spawn walk/run players + shamble/attack
	// enemies in a row, sample limb bone world positions twice ~3s apart
	// and log ANIMCAP lines (clip name + bone delta) proving skeletal
	// limb motion, then capture the row.
	void SpawnAnimVerificationRow(UWorld* World);
	void SpawnCompanionVerificationRow(UWorld* World);
	// NIGHTMARE_CAPTURE_CRATES=1: 3-shot pilot crate sequence
	// (before / impulse-pushed / broken) to CapturePath suffixes.
	void CaptureSceneToFile(const FString& Path);
	void SampleAnimBones(const TCHAR* Phase);

	bool bActive = false;
	bool bPickupRow = false;
	bool bAnimRow = false;
	bool bDebuffRow = false;
	bool bCompanionRow = false;
	bool bCompanionRowSpawned = false;
	// NIGHTMARE_CAPTURE_COMPANION_RECOVERY=1: start gameplay, place
	// companion 1 frozen outside the east fence, shot _1_outside;
	// unfreeze so bounds recovery teleports it to the leader, shot
	// _2_recovered. Log COMPANION_RECOVERY + RECOVERYCAP positions.
	bool bRecoveryShot = false;
	// NIGHTMARE_CAPTURE_PLAYER_RECOVERY=1: player stands at a safe
	// grounded spot near the east fence (recorded), is placed
	// outside with recovery paused (shot _1_outside), then
	// unpaused so bounds recovery returns it to the safe spot
	// (shot _2_recovered). Log PLAYER_RECOVERY + PLAYERRECOVERYCAP.
	bool bPlayerRecoveryShot = false;
	int32 RecoveryStage = 0;
	float RecoveryStageAt = 0.0f;
	bool bWeaponRow = false;
	// NIGHTMARE_CAPTURE_GASP=1: 8-direction GASP run row;
	// =2: GASP idle/crouch/fall/land/walk state row (batch 3).
	int32 GaspCaptureMode = 0;
	bool bWeaponFired = false;
	bool bWeaponRolled = false;
	bool bJumpStarted = false;
	// NIGHTMARE_CAPTURE_NOFOG=1: verification shots (e.g. fence top-down)
	// where the gameplay fog density would hide the subject.
	bool bNoFog = false;
	bool bWorkLightsSpawned = false;
	bool bCaptureSunSpawned = false;
	// NIGHTMARE_CAPTURE_HUD=1: start gameplay, fill inventory
	// (beneficial/harmful/neutral), show pickup toast, viewport
	// screenshot (SceneCapture cannot see UMG HUD).
	bool bHudShot = false;
	bool bSpectatorShot = false;
	bool bPossessShot = false;
	bool bGrabFeedbackShot = false;
	bool bPossessEnemyShot = false;
	bool bPunchFeedbackShot = false;
	// NIGHTMARE_CAPTURE_DEATHFALL=1: player death sequence
	// viewport shots _1_before/_2_falling/_3_pullback/_4_observer
	// (collapse clip + locked pull-back camera + observer swap).
	bool bDeathFallShot = false;
	int32 DeathFallStage = 0;
	float DeathFallStageAt = 0.0f;
	// NIGHTMARE_CAPTURE_GRENADE=1: _1_hud (stock 2) then throw at an
	// enemy cluster, _2_blast at fuse detonation (stock 1).
	bool bGrenadeShot = false;
	bool bSpecialShot = false;
	int32 SpecialStage = 0;
	float SpecialStageAt = 0.0f;
	int32 GrenadeStage = 0;
	float GrenadeStageAt = 0.0f;
	int32 PunchCaptureStage = 0;
	bool bPossessGrabStarted = false;
	bool bHudSetup = false;
	bool bHudShotRequested = false;
	bool bSpectatorToastShown = false;
	bool bMenuShot = false;
	bool bMenuShotRequested = false;
	// NIGHTMARE_CAPTURE_SETTLEMENT=1: settlement modal viewport shot
	// with sample stats (layout proof for the gothic panel).
	bool bSettlementShot = false;
	bool bSettlementSetup = false;
	// NIGHTMARE_CAPTURE_FOGVIEW=1 / LABELVIEW=1: start gameplay and
	// take a viewport screenshot from the player camera itself
	// (spawn facing the facades for fog; south of the pickup row
	// facing north for labels). Label billboards aim at the player
	// camera, so a SceneCapture from another side cannot judge
	// mirroring (2026-12-23); the viewport shot is the proof.
	bool bFogView = false;
	// NIGHTMARE_CAPTURE_PLAYERVIEW=1: like FOGVIEW but pawn loc/rot
	// come from NIGHTMARE_CAPTURE_LOC/ROT (fixed player-view matrix).
	bool bPlayerView = false;
	// NIGHTMARE_CAPTURE_FIRSTPERSON=1: with PLAYERVIEW, switch the
	// possessed pawn to its supported first-person camera. Interior
	// proof frames otherwise collapse the 400cm spring arm into the
	// pawn/furniture and cannot judge room lighting.
	bool bFirstPersonView = false;
	bool bLabelView = false;
	bool bViewSetup = false;
	bool bViewShotRequested = false;
	float ViewQuitAt = 0.0f;
	// NIGHTMARE_CAPTURE_DISPERSED=1: start gameplay, fill the item
	// spawner to its alive cap, log every alive pickup location +
	// pairwise minimum + indoor count (DISPERSEDCAP), freeze the
	// world actors, then SceneCapture (pair with NOFOG overview).
	bool bDispersed = false;
	bool bDispersedSetup = false;
	// NIGHTMARE_CAPTURE_STRAFE=1: start gameplay, hold control yaw
	// north (90) while feeding east movement input; log FACECAP
	// (actor yaw vs velocity direction vs displacement) and take a
	// viewport screenshot. Proves body faces mouse/aim, not WASD.
	bool bStrafeShot = false;
	bool bStrafeSetup = false;
	bool bStrafeShotRequested = false;
	float StrafeQuitAt = 0.0f;
	FVector StrafeStartLoc = FVector::ZeroVector;
	// NIGHTMARE_CAPTURE_PERF=1: start gameplay and sample frame
	// DeltaTime for two 6s phases (spawn facing facades, backyard
	// facing south) after warmup; log PERFCAP avg/p50/p95/max ms.
	// Pair with -ResX/-ResY to profile at a known resolution.
	bool bCrateShot = false;
	bool bCoffinBreakShot = false;
	bool bFurnitureBreakShot = false;
	bool bPropShot = false;
	int32 PropStage = 0;
	float PropStageAt = 0.0f;
	FVector PropStartLoc = FVector::ZeroVector;
	FVector WalkStartLoc = FVector::ZeroVector;
	FVector WalkDir = FVector(1, 0, 0);
	bool bWalkActive = false;
	bool bPropLightReady = false;
	bool bWalkStarted = false;
	int32 CrateStage = 0;
	float CrateStageAt = 0.0f;
	FVector CratePushStart = FVector::ZeroVector;
	bool bPerfShot = false;
	bool bPerfSetup = false;
	int32 PerfPhase = 0;
	float PerfPhaseStart = 0.0f;
	float PerfPinElapsed = 0.0f; // >0: hold round clock (late sim)
	bool bPerfPan = false; // NIGHTMARE_CAPTURE_PERF_PAN: moving camera
	// NIGHTMARE_CAPTURE_PERF_SETTLEMENT: show the real settlement
	// popup over the late-phase world before sampling, so PERFCAP
	// measures settlement load (downscale on, or off via
	// NIGHTMARE_DISABLE_SETTLEMENT_DOWNSCALE=1 baseline;
	// NIGHTMARE_CAPTURE_PERF_SETTLEMENT_UNCAP=1 re-uncaps MaxFPS
	// after the downscale to read raw frame cost under the 30 cap).
	bool bPerfSettlement = false;
	TArray<float> PerfSamplesMs;
	float HudShotAt = 0.0f;
	bool bAnimRowSpawned = false;
	bool bPickupRowSpawned = false;
	// NIGHTMARE_CAPTURE_BULLET=1: frozen tracer row on the lot for
	// bullet-glow verification (side profile, gameplay lighting with
	// -NoLight; SceneCapture fog follows the generic capture path).
	bool bBulletShot = false;
	bool bBulletRowSpawned = false;
	bool bHoverHitShot = false;
	bool bHoverHitSpawned = false;
	bool bWeaponModesShot = false;
	bool bWeaponModesSpawned = false;
	bool bAnimSampled = false;
	bool bCaptured = false;
	float Elapsed = 0.0f;
	// NIGHTMARE_CAPTURE_DELAY: seconds before capture (default 5);
	// varying it samples different locomotion-cycle phases.
	float CaptureDelay = 5.0f;
	float RollCaptureOffset = 0.33f; // seconds before capture to start roll
	FString CapturePath;
	FVector CaptureLocation = FVector(-2500.0f, -2500.0f, 1500.0f);
	FRotator CaptureRotation = FRotator(-30.0f, 45.0f, 0.0f);
};
