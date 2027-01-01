// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "NightmareObserverTypes.h"
#include "NightmareSpectatorPawn.generated.h"
class UCameraComponent;
class UFloatingPawnMovement;
class UInputMappingContext;
class UInputAction;
class ANightmarePickupActor;
struct FInputActionValue;
/**
 * Eliminated-player observer (user design 2026-12-27): the only change
 * from being alive is gravity off. Mouse look and WASD behave exactly as
 * in life -- mouse turns the view (yaw+pitch), WASD moves yaw-relative
 * exactly as in life, at whatever height death left you. No extra ascend/descend keys. No collision, no
 * abilities (no fire/collect/use/stamina). Movement replicates via pawn
 * movement replication so the host sees where observers are.
 */
UCLASS()
class NIGHTMARE_API ANightmareSpectatorPawn : public APawn
{
	GENERATED_BODY()
public:
	ANightmareSpectatorPawn();
	virtual void Tick(float DeltaSeconds) override;
	/** Spectator volume (user 2026-12-27): play rectangle X+/-2700,
	 * Y[-1900,2500] (NightmareSceneLayout), floor GroundZ+50 so the
	 * camera never goes under the ground, ceiling GroundZ+2000
	 * (20m up, ~7m above the Hotel roof ridge ~1303cm) so the whole
	 * town fits in one high view. Pure, unit-tested. */
	static FVector ClampToSpectatorBounds(const FVector& Location);
	static constexpr float MinZ = 150.0f;  // GroundZ(100) + 50
	static constexpr float MaxZ = 2100.0f; // GroundZ(100) + 2000
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void UnPossessed() override;
	bool IsInputMappingActive(const APlayerController* InPC = nullptr) const;
	// Public so the acceptance harness drives the real input handlers.
	void Move(const FInputActionValue& Value);
	void MoveCompleted(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	// Observer intervention (2026-12-28): hold LMB near a target to
	// grab-freeze both; tap LMB near a pickup to punch it (3 hits
	// destroy); hold RMB while grabbing to possess (phase 2).
	void GrabStarted();
	void GrabCompleted();
	void PossessStarted();
	void PossessCompleted();
	// Possessed special: hold Space charges leap, release launches.
	void ChargeStarted();
	void ChargeCompleted();
	UFUNCTION(Server, Reliable) void ServerSetChargeHeld(bool bHeld, float ViewYawDegrees);
	UFUNCTION(Server, Reliable) void ServerSetGrabHeld(bool bHeld);
	UFUNCTION(Server, Reliable) void ServerSetPossessHeld(bool bHeld);
	UFUNCTION(Server, Reliable) void ServerStruggleInput();
	UFUNCTION(Server, Unreliable) void ServerSetMoveAxis(FVector2D Axis);
	bool IsGrabbing() const { return HeldTarget.IsValid(); }
	bool IsPossessing() const { return PossessedTarget.IsValid() || bPossessingRep; }
	/** HUD state (replicated so a client observer sees it too). */
	bool IsPossessingForHud() const { return bPossessingRep; }
	NightmareObserver::ETargetKind GetPossessedKindForHud() const
	{ return static_cast<NightmareObserver::ETargetKind>(PossessedKindRep); }
	float GetPossessedHealthForHud() const { return PossessedHealthRep; }
	float GetPossessedMaxHealthForHud() const { return PossessedMaxHealthRep; }
	int32 GetPossessedStacksForHud() const { return PossessedStacksRep; }
	bool IsPossessedHoverForHud() const { return bPossessedHoverRep; }
	bool IsPossessedSpecialForHud() const { return bPossessedSpecialRep; }
	float GetLeapChargeForHud() const { return LeapChargeRep; }
	float GetLeapCooldownForHud() const { return LeapCooldownRep; }
	float GetLeapPreviewCmForHud() const { return LeapPreviewCmRep; }
	bool IsGrabbingForHud() const { return bGrabbingRep; }
	float GetPossessChannel01ForHud() const { return PossessChannel01Rep; }
	float GetHoldRemaining01ForHud() const { return HoldRemaining01Rep; }
	bool CanPossessHeldForHud() const { return bCanPossessHeldRep; }
	int32 GetPunchHitsForHud() const { return PunchHitsRep; }
	bool IsPunchFeedbackActiveForHud() const;
	/** Sign availability (2026-12-30): mirrors what LMB/RMB will
	 * actually do right now, resolved by the same
	 * NightmareObserver::ResolveLmbAction the input path uses:
	 * the looked-at target wins (distance + view-angle score,
	 * item bias), grab cooldown does not lock punch out. */
	bool IsGrabAvailableForHud() const { return bGrabAvailableRep; }
	bool IsPunchAvailableForHud() const { return bPunchAvailableRep; }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	void TickIntervention(float DeltaSeconds);
	void BeginPossession();
	void EndPossession();
	void TickPossession(float DeltaSeconds);
	void PossessedAttack();
	/** Possessed enemy one-shot attack on nearest survivor (human or
	 * NPC companion) within RangeCm; unfreezes the body first because
	 * TryAttackPlayer refuses while gameplay-frozen. On a hit the
	 * enemy despawns and possession ends (back to observer). */
	bool TryPossessedEnemyAttack(float RangeCm);
	AActor* FindGrabTarget(NightmareObserver::ETargetKind& OutKind, float& OutDistCm, float& OutScore) const;
	ANightmarePickupActor* FindPunchTarget(float& OutDistCm, float& OutScore) const;
	float ViewAngleToDegrees(const FVector& TargetLocation) const;
	void UpdateAvailabilityRep();
	void BeginHold(AActor* Target, NightmareObserver::ETargetKind Kind);
	void EndHold(bool bEscaped);
	void SetTargetFrozen(AActor* Target, bool bFrozen);
	void AddScore(float Points);
	// Intervention state (host-authoritative).
	bool bGrabHeld = false;
	bool bPossessHeld = false;
	TWeakObjectPtr<AActor> HeldTarget;
	NightmareObserver::ETargetKind HeldKind = NightmareObserver::ETargetKind::Enemy;
	float HoldElapsed = 0.0f;
	float StruggleInputs = 0.0f;
	float PossessChannelElapsed = 0.0f;
	float CooldownRemaining = 0.0f;
	TWeakObjectPtr<AActor> PossessedTarget;
	NightmareObserver::ETargetKind PossessedKind = NightmareObserver::ETargetKind::Enemy;
	UPROPERTY(Replicated) bool bPossessingRep = false;
	UPROPERTY(Replicated) int32 PossessedKindRep = 0;
	UPROPERTY(Replicated) float PossessedHealthRep = 0.0f;
	UPROPERTY(Replicated) float PossessedMaxHealthRep = 0.0f;
	UPROPERTY(Replicated) int32 PossessedStacksRep = 0;
	UPROPERTY(Replicated) bool bPossessedHoverRep = false;
	UPROPERTY(Replicated) bool bPossessedSpecialRep = false;
	UPROPERTY(Replicated) float LeapChargeRep = 0.0f;
	UPROPERTY(Replicated) float LeapCooldownRep = 0.0f;
	UPROPERTY(Replicated) float LeapPreviewCmRep = 0.0f;
	UPROPERTY(ReplicatedUsing=OnRep_Grabbing) bool bGrabbingRep = false;
	UPROPERTY(Replicated) float PossessChannel01Rep = 0.0f;
	UPROPERTY(Replicated) float HoldRemaining01Rep = 0.0f;
	UPROPERTY(Replicated) bool bCanPossessHeldRep = false;
	UFUNCTION() void OnRep_Grabbing();
	UPROPERTY(Replicated) bool bGrabAvailableRep = false;
	UPROPERTY(Replicated) bool bPunchAvailableRep = false;
	UPROPERTY(Replicated) int32 PunchHitsRep = 0;
	UPROPERTY(ReplicatedUsing=OnRep_PunchSeq) int32 PunchSeqRep = 0;
	UFUNCTION() void OnRep_PunchSeq();
	float PunchFeedbackUntilLocal = -1.0f;
	void SyncGrabFeedbackRep();
	void PlayGrabSuccessSound();
	FVector HeldBaseLocation = FVector::ZeroVector;
	FRotator HeldBaseRotation = FRotator::ZeroRotator;
	FVector2D LastMoveAxis = FVector2D::ZeroVector;
	void EnsureInputAssets();
	void AddMappingContext();
	void RemoveMappingContext(APlayerController* PC);
	UPROPERTY(VisibleAnywhere, Category="Nightmare|Spectator") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, Category="Nightmare|Spectator") TObjectPtr<UFloatingPawnMovement> Movement;
	UPROPERTY() TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TObjectPtr<UInputAction> GrabAction;
	UPROPERTY() TObjectPtr<UInputAction> PossessAction;
	UPROPERTY() TObjectPtr<UInputAction> ChargeAction;
};
