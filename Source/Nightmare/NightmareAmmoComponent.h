// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NightmareAmmoComponent.generated.h"

/**
 * Magazine / reload module (2026-12-23): one magazine holds a limited
 * number of rounds; firing consumes one; when empty the player must
 * reload (right mouse button) before firing again. Reserve magazines
 * are unlimited for now (no total-ammo tracking, per design).
 * Pure state machine + tick so Specs can drive it without a world.
 */
UCLASS(ClassGroup = (Nightmare), meta = (BlueprintSpawnableComponent))
class NIGHTMARE_API UNightmareAmmoComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UNightmareAmmoComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Replicated: weapon-mode swap changes capacity per player.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Nightmare|Weapon", meta = (ClampMin = "1"))
	int32 MagazineCapacity = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Nightmare|Weapon", meta = (ClampMin = "0.1"))
	float ReloadDurationSeconds = 1.6f;

	/** Weapon swap: new magazine profile, refilled (reserve
	 *  unlimited; magazine still needs reload when emptied). */
	void SetMagazineProfile(int32 InCapacity, float InReloadSeconds);

	/** Consume one round. False when empty or reloading (no shot). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Weapon")
	bool TryConsumeRound();

	/** Start reload. False when already reloading or magazine full. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Weapon")
	bool TryStartReload();

	/** Advance reload timer; call from owner Tick. */
	void TickAmmo(float DeltaSeconds);

	/** Full magazine, not reloading (round start / respawn). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Weapon")
	void ResetAmmo();

	UFUNCTION(BlueprintPure, Category = "Nightmare|Weapon")
	int32 GetAmmoInMagazine() const { return AmmoInMagazine; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Weapon")
	bool IsReloading() const { return bReloading; }

	UFUNCTION(BlueprintPure, Category = "Nightmare|Weapon")
	bool IsEmpty() const { return AmmoInMagazine <= 0; }

	/** Grenades: per-player stock (not global), refilled each round. */
	static constexpr int32 GrenadeCapacity = 2;
	bool TryConsumeGrenade();
	int32 GetGrenadesRemaining() const { return GrenadesRemaining; }

	/** 0..1 reload completion (1 when not reloading). */
	UFUNCTION(BlueprintPure, Category = "Nightmare|Weapon")
	float GetReloadProgress() const;

private:
	// Replicated (host-simulated): client consume/reload is prediction,
	// these correct it. ReloadTimeRemaining drives HUD progress.
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Nightmare|Weapon")
	int32 AmmoInMagazine = 8;
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Nightmare|Weapon")
	bool bReloading = false;
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Nightmare|Weapon")
	float ReloadTimeRemaining = 0.0f;
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Nightmare|Weapon")
	int32 GrenadesRemaining = GrenadeCapacity;
};
