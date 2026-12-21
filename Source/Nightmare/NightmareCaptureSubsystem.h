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
	void SampleAnimBones(const TCHAR* Phase);

	bool bActive = false;
	bool bPickupRow = false;
	bool bAnimRow = false;
	bool bCompanionRow = false;
	bool bCompanionRowSpawned = false;
	bool bWeaponRow = false;
	bool bWeaponFired = false;
	bool bWeaponRolled = false;
	// NIGHTMARE_CAPTURE_NOFOG=1: verification shots (e.g. fence top-down)
	// where the gameplay fog density would hide the subject.
	bool bNoFog = false;
	// NIGHTMARE_CAPTURE_HUD=1: start gameplay, fill inventory
	// (beneficial/harmful/neutral), show pickup toast, viewport
	// screenshot (SceneCapture cannot see UMG HUD).
	bool bHudShot = false;
	bool bHudSetup = false;
	bool bHudShotRequested = false;
	bool bMenuShot = false;
	bool bMenuShotRequested = false;
	float HudShotAt = 0.0f;
	bool bAnimRowSpawned = false;
	bool bPickupRowSpawned = false;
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
