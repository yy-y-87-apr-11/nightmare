// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NightmareWeaponComponent.generated.h"
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UPointLightComponent;

/** Bolt-action rifle held in hand_r (Poly Haven CC0, see SOURCES.md).
 *  Parts attach to the hand bone; aim pose comes from Aim/AimWalk clips.
 *  Fire FX (muzzle flash light + emissive cone + recoil kick) is local
 *  immediate and NetMulticast so other clients see the shot; the
 *  projectile itself stays host-authoritative. */
UCLASS(ClassGroup=(Nightmare), meta=(BlueprintSpawnableComponent))
class NIGHTMARE_API UNightmareWeaponComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UNightmareWeaponComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;
	/** Attach rifle parts to BodyMesh hand_r. Safe to call once. */
	void AttachToHand(USkeletalMeshComponent* BodyMesh);
	bool IsAttached() const { return bAttached; }
	/** Death fall: the rifle leaves the hands (hidden) so the
	 *  collapse clip does not swing it through the body. */
	void SetPartsVisible(bool bVisible);
	int32 GetPartCount() const { return Parts.Num(); }
	FVector GetMuzzleLocation() const;
	FVector GetAimDirection() const { return AimDirection; }
	void SetAimDirection(const FVector& Direction);
	/** Roll tuck: alpha 0..1 rotates rifle with the tucked body; -1 = normal aim. */
	void SetRollAlpha(float Alpha) { RollAlpha = Alpha; }
	/** Local immediate FX + multicast to other clients. */
	void PlayFireFX(const FVector& Direction);
	UFUNCTION(NetMulticast, Unreliable) void MulticastFireFX(FVector_NetQuantizeNormal Direction);
	int32 GetShotsVisualized() const { return ShotsVisualized; }
	static FVector ComputeRecoilOffset(float SecondsSinceShot);
	/** Barrel pitch follows crosshair aim pitch, clamped so the stock
	 *  stays clear of shoulder/ground. */
	static float ComputeBarrelPitch(float AimPitchDegrees);
private:
	void ApplyFireFX(const FVector& Direction);
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> MuzzleFlash;
	UPROPERTY() TObjectPtr<UPointLightComponent> MuzzleLight;
	UPROPERTY() TObjectPtr<USceneComponent> GripRoot;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> BodyMeshRef;
	bool bAttached = false;
	FVector AimDirection = FVector::ForwardVector;
	float RollAlpha = -1.0f;
	float FlashTimeRemaining = 0.0f;
	float RecoilTime = 10.0f;
	int32 ShotsVisualized = 0;
};
