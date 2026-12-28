// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NightmareArtSubsystem.generated.h"

/**
 * Western-town scene pass. At world start it retires the legacy
 * modern station graybox (hidden, collision stripped) and builds the
 * playable space from NightmareSceneLayout: two enterable timber
 * buildings at native scale (Fab blueprints from the local-only
 * Content/WesterTown/ folder, procedural fallback when absent), a
 * dirt street and boardwalk, a fenced backyard strip behind the
 * buildings (water tower, well, woodpile, laundry, vegetable garden,
 * stable shed), dense rocks / cactus / scrub, and a split-rail fence
 * with an invisible boundary wall. Dusk lighting, fog and grade
 * included.
 * Applied at runtime so PIE, standalone and SceneCapture all see the
 * same scene without editing level assets.
 */
UCLASS()
class NIGHTMARE_API UNightmareArtSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	// Always tickable (cheap world check): this is a GameInstance
	// subsystem, so it survives ServerTravel/ClientTravel into a new
	// world; the art pass must re-run per world or the post-travel
	// menu shows the raw graybox (host-room PIE 2026-12-28).
	virtual bool IsTickable() const override { return true; }

private:
	void ApplyArtPass();
	bool bApplied = false;
	float Elapsed = 0.0f;
	TWeakObjectPtr<UWorld> AppliedWorld;
};
