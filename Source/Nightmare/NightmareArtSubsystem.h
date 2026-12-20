// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NightmareArtSubsystem.generated.h"

/**
 * L4D2-inspired original art pass, batch 1: runtime palette materials for
 * the GS_* gas-station graybox plus dusk lighting tweaks. Applied at world
 * start so PIE, standalone and SceneCapture all see the same look without
 * editing level assets. See docs/L4D2_STYLE_ART_PLAN.md.
 */
UCLASS()
class NIGHTMARE_API UNightmareArtSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return !bApplied; }

private:
	void ApplyArtPass();
	bool bApplied = false;
	float Elapsed = 0.0f;
};
