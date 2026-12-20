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
	bool bActive = false;
	bool bCaptured = false;
	float Elapsed = 0.0f;
	FString CapturePath;
	FVector CaptureLocation = FVector(-2500.0f, -2500.0f, 1500.0f);
	FRotator CaptureRotation = FRotator(-30.0f, 45.0f, 0.0f);
};
