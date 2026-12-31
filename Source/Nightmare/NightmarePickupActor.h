// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightmareItemTypes.h"
#include "NightmareWeaponTypes.h"
#include "NightmarePickupActor.generated.h"

class UNightmareInventoryComponent;
class UNightmareStaminaComponent;
class UNightmarePlayerEffectComponent;
class USceneComponent;
class UStaticMeshComponent;
class USphereComponent;
class UTextRenderComponent;
class UPointLightComponent;
class UDecalComponent;
class UMaterialInstanceDynamic;
class ACharacter;

/**
 * World pickup (G3). HoldToUse → inventory; TouchInstant → apply on overlap / TryTouchApply.
 */
UCLASS(Blueprintable)
class NIGHTMARE_API ANightmarePickupActor : public AActor
{
	GENERATED_BODY()

public:
	ANightmarePickupActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Pickup")
	bool TryCollectInto(UNightmareInventoryComponent* Inventory);

	/** P2-A: apply rolled effect immediately (Spec-friendly; also used by overlap). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Pickup")
	bool TryTouchApply(
		UNightmareStaminaComponent* Stamina,
		UNightmarePlayerEffectComponent* Effects,
		ACharacter* KnockbackCharacter);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Pickup")
	bool IsCollected() const { return bCollected; }

	/** Host only: enemy eats this pickup (frees the spawn slot, does not
	 *  count as a player pickup for round scoring). */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Pickup")
	bool TryConsumeByEnemy();

	/** Host only: observer punch. 3 hits destroy the pickup regardless
	 *  of color (frees the spawn slot, no round pickup credit).
	 *  Returns true only on the destroying hit. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Pickup")
	bool TryDestroyByObserverPunch();
	int32 GetObserverPunchHits() const { return ObserverPunchHits; }

	/** Modal freeze (fail popup): stops rotation and touch overlap until unfrozen. */
	UFUNCTION(BlueprintCallable, Category = "Nightmare|Pickup")
	void SetGameplayFrozen(bool bFrozen);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Pickup")
	bool IsGameplayFrozen() const { return bGameplayFrozen; }

	UFUNCTION(BlueprintCallable, Category = "Nightmare|Pickup")
	void SetItemDef(const FNightmareItemDef& InDef);

	UFUNCTION(BlueprintPure, Category = "Nightmare|Pickup")
	FNightmareItemDef GetItemDef() const { return ItemDef; }

	/** Weapon-mode pickup (chest drop / swapped-out weapon):
	 *  collect-only, never touch/inventory/enemy-eaten. */
	void SetWeaponMode(ENightmareWeaponMode InMode);
	bool IsWeaponPickup() const { return WeaponMode != ENightmareWeaponMode::None; }
	ENightmareWeaponMode GetWeaponMode() const { return WeaponMode; }
	/** Authority: mark collected after a weapon swap. */
	void MarkWeaponCollected() { MarkCollectedAndHide(false); }

protected:
	void MarkCollectedAndHide(bool bRecordRoundPickup = true);
	void ApplyCollectedVisual();
	void ApplyFrozenVisual();
	void RefreshVisual();

	UFUNCTION() void OnRep_ItemDef();
	UFUNCTION() void OnRep_WeaponMode();
	UFUNCTION() void OnRep_Collected();
	UFUNCTION() void OnRep_GameplayFrozen();
	UFUNCTION() void OnRep_ObserverPunchHits();
	void ApplyPunchFeedback();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GrayboxMesh;

	// Extra parts of multi-mesh props (medical_box lid/handle/latch,
	// lubricant_spray pipe/tape), attached under GrayboxMesh so the
	// yaw spin and collect-hide apply to the whole prop.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TArray<TObjectPtr<UStaticMeshComponent>> VisualPartComponents;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> TouchSphere;

	/** Overhead effect label: "+STA +25" green / "-SPD x0.40 (6s)" red,
	 *  readable before touching the item. Billboards to the camera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UTextRenderComponent> EffectLabel;

	/** Green/red halo matching the label so buff vs debuff reads
	 *  through fog before the text is legible. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> EffectGlow;

	/** Ground ring decal under the hovering prop (batch 4): consistent
	 * rim marker in fog, tinted by effect semantics. Projection only,
	 * no collision. Material is the self-made CC0 item_ring decal. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UDecalComponent> GroundRing;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RingMid;

	// Replicated: spawner rolls the def on the host after SpawnActor;
	// without this clients showed the constructor default item.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_ItemDef, Category = "Nightmare|Pickup")
	FNightmareItemDef ItemDef;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_WeaponMode, Category = "Nightmare|Pickup")
	ENightmareWeaponMode WeaponMode = ENightmareWeaponMode::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Collected, Category = "Nightmare|Pickup")
	bool bCollected;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_GameplayFrozen, Category = "Nightmare|Pickup")
	bool bGameplayFrozen;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_ObserverPunchHits, Category = "Nightmare|Pickup")
	int32 ObserverPunchHits = 0;
	// Punch feedback (2026-12-30): shake/flash/count so a hit reads.
	float PunchFeedbackUntil = -1.0f;
	FString BaseLabelText;
	FLinearColor SignalColor = FLinearColor::White;
	FVector BaseMeshScale = FVector(0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Graybox", meta = (ClampMin = "0.0"))
	float YawRotateSpeedDegrees;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Pickup", meta = (ClampMin = "0.0"))
	float KnockbackHorizontalSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Pickup", meta = (ClampMin = "0.0"))
	float KnockbackUpSpeed;

	UFUNCTION()
	void OnTouchBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);
};
