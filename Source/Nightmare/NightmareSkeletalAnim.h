// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UAnimSequence;
class USkeletalMeshComponent;

/**
 * Shared helpers for the skeletal-animation visuals (2026-12-20).
 *
 * Player: realistic MakeHuman survivor (CC0, 53-bone rig, Idle/Walk/Run).
 * Enemies: Polyy.AI zombies (CC0, PBR, 52-bone Mixamo-named rig).
 * The Mint realistic models are static (0 skins / 0 animations in the
 * GLB) and remain only as a fallback if the skeletal assets are absent.
 * Collision/gameplay components are untouched; these helpers only drive
 * the visual skeletal mesh components (NoCollision).
 */
namespace NightmareSkeletalAnim
{
	/** Load an AnimSequence by full object path; nullptr if absent. */
	UAnimSequence* LoadAnim(const TCHAR* Path);

	/**
	 * Play Anim looping on Comp unless it is already the current clip.
	 * PlayRate is applied every call so speed changes track locomotion.
	 * Current is updated to Anim. Returns true if a clip is playing.
	 */
	bool PlayLoopIfChanged(USkeletalMeshComponent* Comp, UAnimSequence* Anim,
		float PlayRate, UAnimSequence*& Current);

	/** Play Anim once (attack swipe); updates Current. */
	bool PlayOnce(USkeletalMeshComponent* Comp, UAnimSequence* Anim,
		float PlayRate, UAnimSequence*& Current);

	/**
	 * Pose Comp at an exact clip position (paused single-node scrub),
	 * starting Anim first if it is not already Current. Used for the
	 * jump clip, whose phase is driven by vertical velocity / landing
	 * time rather than free-running playback, so a long fall holds
	 * the touchdown-reach pose instead of looping back to takeoff.
	 */
	bool ScrubClip(USkeletalMeshComponent* Comp, UAnimSequence* Anim,
		float Position, UAnimSequence*& Current);

	/**
	 * Multiply-tint every material slot via a dynamic instance. Tries the
	 * parameter names used by the glTF/Interchange material and by
	 * BasicShapeMaterial; unknown names are ignored by the MID.
	 */
	void ApplyTint(USkeletalMeshComponent* Comp, const FLinearColor& Tint);
}
