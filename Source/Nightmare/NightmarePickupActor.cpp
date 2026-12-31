// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmarePickupActor.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "NightmareGameState.h"
#include "NightmareItemPresentation.h"
#include "GameFramework/Character.h"
#include "NightmareDevCharacter.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemEffectApply.h"
#include "NightmareItemInstance.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareStaminaComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"

ANightmarePickupActor::ANightmarePickupActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// Tick only spins the mesh and billboards the label; 30 Hz is
	// indistinguishable for both and halves the per-pickup transform
	// updates (up to 10 live pickups, each dirtying render state).
	// DeltaSeconds accumulates over the interval, so spin speed is
	// unchanged.
	PrimaryActorTick.TickInterval = 1.0f / 30.0f;
	bReplicates = true;
	SetReplicateMovement(true);

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	GrayboxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxMesh"));
	GrayboxMesh->SetupAttachment(SceneRoot);
	GrayboxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrayboxMesh->SetRelativeScale3D(FVector(0.6f, 0.6f, 0.6f));

	TouchSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TouchSphere"));
	TouchSphere->SetupAttachment(SceneRoot);
	TouchSphere->InitSphereRadius(80.0f);
	TouchSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TouchSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	TouchSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TouchSphere->SetGenerateOverlapEvents(true);

	EffectLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("EffectLabel"));
	EffectLabel->SetupAttachment(SceneRoot);
	EffectLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 56.0f));
	EffectLabel->SetHorizontalAlignment(EHTA_Center);
	EffectLabel->SetVerticalAlignment(EVRTA_TextCenter);
	EffectLabel->SetWorldSize(15.0f);
	EffectLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EffectLabel->SetGenerateOverlapEvents(false);

	EffectGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("EffectGlow"));
	EffectGlow->SetupAttachment(SceneRoot);
	EffectGlow->SetRelativeLocation(FVector(0.0f, 0.0f, 45.0f));
	EffectGlow->SetIntensity(800.0f);
	EffectGlow->SetAttenuationRadius(210.0f);
	EffectGlow->SetCastShadows(false);
	// Perf 2026-12-26 fullscreen phases: early Frame 11/GPU 10ms,
	// mid/late fog Frame 36-38/GPU 35-37ms. Pickup count grows
	// 12 -> 40 across the round and every point light injects into
	// the volumetric fog froxel grid by default. The ground ring +
	// label already mark the item; surface glow stays, fog
	// injection goes. Distance-cull the light itself too (fog
	// hides pickups well before 35m).
	EffectGlow->VolumetricScatteringIntensity = 0.0f;
	EffectGlow->MaxDrawDistance = 3500.0f;

	GroundRing = CreateDefaultSubobject<UDecalComponent>(TEXT("GroundRing"));
	GroundRing->SetupAttachment(SceneRoot);
	GroundRing->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	GroundRing->DecalSize = FVector(170.0f, 115.0f, 115.0f);
	GroundRing->SortOrder = 4;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		GrayboxMesh->SetStaticMesh(CubeMesh.Object);
	}

	bCollected = false;
	bGameplayFrozen = false;
	YawRotateSpeedDegrees = 45.0f;
	KnockbackHorizontalSpeed = 600.0f;
	KnockbackUpSpeed = 400.0f;
	ItemDef.ItemId = TEXT("Pickup");
	ItemDef.DisplayName = TEXT("Pickup");
	ItemDef.MaxUses = 1;
	ItemDef.EffectType = ENightmareItemEffectType::Stamina;
	ItemDef.InteractMode = ENightmareItemInteractMode::HoldToUse;
	ItemDef.StaminaDeltaOnUse = 10.0f;
}

void ANightmarePickupActor::BeginPlay()
{
	Super::BeginPlay();
	// Level-placed pickups never get SetItemDef(), so without this they
	// keep the constructor cube. Spawner pickups call SetItemDef() after
	// SpawnActor and refresh again with the rolled def.
	RefreshVisual();
	if (TouchSphere)
	{
		TouchSphere->OnComponentBeginOverlap.AddDynamic(this, &ANightmarePickupActor::OnTouchBeginOverlap);
	}
}

void ANightmarePickupActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANightmarePickupActor, ItemDef);
	DOREPLIFETIME(ANightmarePickupActor, WeaponMode);
	DOREPLIFETIME(ANightmarePickupActor, bCollected);
	DOREPLIFETIME(ANightmarePickupActor, bGameplayFrozen);
	DOREPLIFETIME(ANightmarePickupActor, ObserverPunchHits);
}

void ANightmarePickupActor::OnRep_ItemDef() { RefreshVisual(); }
void ANightmarePickupActor::OnRep_WeaponMode() { RefreshVisual(); }
void ANightmarePickupActor::SetWeaponMode(ENightmareWeaponMode InMode)
{
	WeaponMode = InMode;
	RefreshVisual();
}
void ANightmarePickupActor::OnRep_Collected() { if (bCollected) { ApplyCollectedVisual(); } }
void ANightmarePickupActor::OnRep_GameplayFrozen() { ApplyFrozenVisual(); }
void ANightmarePickupActor::OnRep_ObserverPunchHits() { ApplyPunchFeedback(); }

void ANightmarePickupActor::ApplyPunchFeedback()
{
	if (ObserverPunchHits <= 0 || !GetWorld()) { return; }
	PunchFeedbackUntil = GetWorld()->GetTimeSeconds() + 0.45f;
	if (GrayboxMesh) { BaseMeshScale = GrayboxMesh->GetRelativeScale3D(); }
	if (EffectLabel && !bCollected)
	{
		EffectLabel->SetText(FText::FromString(FString::Printf(
			TEXT("%s\nPUNCH %d/3"), *BaseLabelText, ObserverPunchHits)));
		EffectLabel->SetTextRenderColor(FColor(255, 220, 120));
		EffectLabel->SetVisibility(true);
	}
	if (EffectGlow)
	{
		EffectGlow->SetLightColor(FLinearColor(1.0f, 0.85f, 0.45f));
		EffectGlow->SetIntensity(4200.0f);
	}
	UE_LOG(LogTemp, Log, TEXT("OBSERVER_PUNCH_FEEDBACK hits=%d/3 shake=1 flash=1"),
		ObserverPunchHits);
}

void ANightmarePickupActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Punch shake/flash: decaying jitter + scale pulse + glow flash,
	// restored when the window ends (label keeps the hit count).
	if (PunchFeedbackUntil > 0.0f && GetWorld())
	{
		const float Now = GetWorld()->GetTimeSeconds();
		const float Remain = PunchFeedbackUntil - Now;
		if (Remain <= 0.0f)
		{
			PunchFeedbackUntil = -1.0f;
			if (GrayboxMesh)
			{
				GrayboxMesh->SetRelativeLocation(FVector::ZeroVector);
				GrayboxMesh->SetRelativeScale3D(BaseMeshScale);
			}
			if (EffectGlow && !bCollected)
			{
				EffectGlow->SetLightColor(SignalColor);
				EffectGlow->SetIntensity(800.0f);
			}
			if (RingMid) { RingMid->SetScalarParameterValue(TEXT("OpacityScale"), 0.44f); }
		}
		else if (!bCollected)
		{
			const float K = Remain / 0.45f;
			if (GrayboxMesh)
			{
				GrayboxMesh->SetRelativeLocation(FVector(
					FMath::Sin(Now * 71.0f) * 7.0f * K,
					FMath::Cos(Now * 83.0f) * 7.0f * K,
					FMath::Abs(FMath::Sin(Now * 59.0f)) * 6.0f * K));
				GrayboxMesh->SetRelativeScale3D(BaseMeshScale * (1.0f + 0.22f * K));
			}
			if (EffectGlow) { EffectGlow->SetIntensity(800.0f + 3400.0f * K); }
			if (RingMid) { RingMid->SetScalarParameterValue(TEXT("OpacityScale"), 0.44f + 0.8f * K); }
		}
	}

	if (!bCollected && !bGameplayFrozen && YawRotateSpeedDegrees > 0.0f && GrayboxMesh)
	{
		GrayboxMesh->AddLocalRotation(FRotator(0.0f, YawRotateSpeedDegrees * DeltaSeconds, 0.0f));
	}

	if (!bCollected && RingMid)
	{
		// Gentle breathing pulse, phase-offset per pickup so a row of
		// items does not blink in unison.
		const float Phase = GetActorLocation().X * 0.01f + GetActorLocation().Y * 0.013f;
		RingMid->SetScalarParameterValue(TEXT("OpacityScale"),
			0.44f + 0.13f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.2f + Phase));
	}
	if (!bCollected && EffectLabel)
	{
		if (const UWorld* World = GetWorld())
		{
			if (const APlayerController* PC = World->GetFirstPlayerController())
			{
				if (const APlayerCameraManager* Cam = PC->PlayerCameraManager)
				{
					FVector ToCamera = Cam->GetCameraLocation() - EffectLabel->GetComponentLocation();
					const float LabelDist = ToCamera.Size();
					// Batch 4: labels fade out by distance instead of
					// floating readable through fog; world size grows
					// slightly with distance so mid-range labels stay
					// legible without dominating close-ups.
					const bool bLabelNear = LabelDist < 1700.0f;
					if (EffectLabel->IsVisible() != bLabelNear)
					{
						EffectLabel->SetVisibility(bLabelNear);
					}
					if (!bLabelNear)
					{
						return;
					}
					EffectLabel->SetWorldSize(FMath::Clamp(
						12.0f + LabelDist * 0.004f, 13.0f, 16.0f));
					ToCamera.Z = 0.0f; // yaw-only billboard, no forward tilt
					if (!ToCamera.IsNearlyZero())
					{
						// TextRender front faces +X of the component
						// (same convention as the readable facade signs
						// in NightmareArtSubsystem::SpawnSignText). The
						// old -ToCamera mirrored the text for the player;
						// its "capture-verified" check used the capture
						// camera, not the player camera (2026-12-23).
						EffectLabel->SetWorldRotation(FRotationMatrix::MakeFromX(ToCamera).Rotator());
					}
				}
			}
		}
	}
}

void ANightmarePickupActor::SetGameplayFrozen(bool bFrozen)
{
	bGameplayFrozen = bFrozen;
	ApplyFrozenVisual();
}

void ANightmarePickupActor::ApplyFrozenVisual()
{
	// Tick stays enabled while frozen so the effect label keeps
	// billboarding; spin and touch are gated on bGameplayFrozen.
	if (TouchSphere && !bCollected)
	{
		TouchSphere->SetCollisionEnabled(bGameplayFrozen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	}
}

void ANightmarePickupActor::SetItemDef(const FNightmareItemDef& InDef)
{
	ItemDef = InDef;
	RefreshVisual();
	// A touch item spawned already overlapping a pawn never gets
	// a BeginOverlap (delegate binds in BeginPlay, pawn may be
	// stationary). Apply immediately on the authority.
	if (HasAuthority() && ItemDef.InteractMode == ENightmareItemInteractMode::TouchInstant)
	{
		TArray<AActor*> Overlapping;
		GetOverlappingActors(Overlapping, ACharacter::StaticClass());
		for (AActor* Actor : Overlapping)
		{
			OnTouchBeginOverlap(nullptr, Actor, nullptr, 0, false, FHitResult());
			if (bCollected) { break; }
		}
	}
}

void ANightmarePickupActor::RefreshVisual()
{
	const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(ItemDef);
	BaseLabelText = IsWeaponPickup()
		? FString::Printf(TEXT("%s\nWEAPON"), *NightmareWeapon::WorldLabel(WeaponMode))
		: FString::Printf(TEXT("%s\n%s"),
			*NightmareItemPresentation::WorldItemNameFor(ItemDef.EffectType), *Pres.Label);
	if (EffectLabel)
	{
		EffectLabel->SetText(FText::FromString(ObserverPunchHits > 0
			? FString::Printf(TEXT("%s\nPUNCH %d/3"), *BaseLabelText, ObserverPunchHits)
			: BaseLabelText));
		// Saturated FColor: linear->sRGB conversion washed out under
		// capture exposure.
		// Batch 1: muted parchment-signal colours, not neon debug
		// text; green/red semantics unchanged.
		EffectLabel->SetTextRenderColor(IsWeaponPickup() ? FColor(255, 190, 90)
			: Pres.bBeneficial ? FColor(150, 235, 160)
			: Pres.bHarmful ? FColor(255, 120, 95) : FColor(225, 215, 190));
		EffectLabel->SetVisibility(!bCollected);
		EffectLabel->SetHiddenInGame(bCollected);
	}
	// Batch 4: muted signal colours shared by glow + ground ring
	// (presentation colours are saturated neon; label text already
	// muted in batch 1). Semantics unchanged: green/red/parchment.
	const FLinearColor Signal = IsWeaponPickup()
		? FLinearColor(1.0f, 0.62f, 0.18f)
		: Pres.bBeneficial
		? FLinearColor(0.32f, 0.82f, 0.40f)
		: Pres.bHarmful ? FLinearColor(1.0f, 0.36f, 0.26f)
		: FLinearColor(0.85f, 0.77f, 0.60f);
	SignalColor = Signal;
	if (EffectGlow)
	{
		EffectGlow->SetLightColor(Signal);
		EffectGlow->SetVisibility(!bCollected);
	}
	if (GroundRing)
	{
		if (UMaterialInterface* RingMat = LoadObject<UMaterialInterface>(
				nullptr, TEXT("/Game/Art/Decals/M_DecalItemRing.M_DecalItemRing")))
		{
			RingMid = UMaterialInstanceDynamic::Create(RingMat, this);
			RingMid->SetVectorParameterValue(TEXT("Tint"), Signal);
			RingMid->SetScalarParameterValue(TEXT("OpacityScale"), 0.44f);
			GroundRing->SetDecalMaterial(RingMid);
		}
		GroundRing->SetVisibility(!bCollected);
	}
	if (!GrayboxMesh) { return; }
	if (IsWeaponPickup())
	{
		// Weapon model unchanged for now; pickup reads as a long
		// amber weapon crate (no fake gun model).
		for (UStaticMeshComponent* Part : VisualPartComponents)
		{
			if (Part) { Part->DestroyComponent(); }
		}
		VisualPartComponents.Empty();
		if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			GrayboxMesh->SetForceDisableNanite(true);
			GrayboxMesh->SetStaticMesh(Cube);
			GrayboxMesh->SetMobility(EComponentMobility::Movable);
			GrayboxMesh->SetRelativeScale3D(FVector(0.9f, 0.28f, 0.22f));
			BaseMeshScale = FVector(0.9f, 0.28f, 0.22f);
			GrayboxMesh->MarkRenderStateDirty();
		}
		GrayboxMesh->SetVisibility(!bCollected);
		GrayboxMesh->SetHiddenInGame(bCollected);
		return;
	}
	// Multi-part CC0 props: every part shares the glTF origin (bounds
	// origins carry the offsets), so parts attach at identity under
	// GrayboxMesh. Loading only the first part left a flat tray
	// (medical_box body is 7.8cm tall without its lid) / bare tin.
	TArray<const TCHAR*> PartPaths;
	const TCHAR* DiffusePath = nullptr;
	const TCHAR* MetalRoughPath = nullptr;
	const TCHAR* NormalPath = nullptr;
	float Scale = 1.0f;
	switch (ItemDef.EffectType)
	{
	case ENightmareItemEffectType::Stamina:
		PartPaths = {
			TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box.medical_box"),
			TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_lid.medical_box_lid"),
			TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_handle.medical_box_handle"),
			TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_latch.medical_box_latch"),
			TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_latch_rings.medical_box_latch_rings"),
		};
		DiffusePath = TEXT("/Game/Art/Props/medical_box/medical_box_1k/Textures/medical_box_diff.medical_box_diff");
		MetalRoughPath = TEXT("/Game/Art/Props/medical_box/medical_box_1k/Textures/medical_box_metal-medical_box_rough.medical_box_metal-medical_box_rough");
		NormalPath = TEXT("/Game/Art/Props/medical_box/medical_box_1k/Textures/medical_box_nor_gl.medical_box_nor_gl");
		Scale = 1.0f;
		break;
	case ENightmareItemEffectType::Speed:
		PartPaths = {
			TEXT("/Game/Art/Props/can_rusted/can_rusted_1k/StaticMeshes/can_rusted_1k.can_rusted_1k"),
		};
		DiffusePath = TEXT("/Game/Art/Props/can_rusted/can_rusted_1k/Textures/can_rusted_diff.can_rusted_diff");
		MetalRoughPath = TEXT("/Game/Art/Props/can_rusted/can_rusted_1k/Textures/can_rusted_metal-can_rusted_rough.can_rusted_metal-can_rusted_rough");
		NormalPath = TEXT("/Game/Art/Props/can_rusted/can_rusted_1k/Textures/can_rusted_nor_gl.can_rusted_nor_gl");
		Scale = 2.0f;
		break;
	case ENightmareItemEffectType::Jump:
		PartPaths = {
			TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_tin.lubricant_spray_tin"),
			TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_pipe.lubricant_spray_pipe"),
			TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_tape.lubricant_spray_tape"),
		};
		DiffusePath = TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/Textures/lubricant_spray_diff.lubricant_spray_diff");
		MetalRoughPath = TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/Textures/lubricant_spray_metal-lubricant_spray_rough.lubricant_spray_metal-lubricant_spray_rough");
		NormalPath = TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/Textures/lubricant_spray_nor_gl.lubricant_spray_nor_gl");
		Scale = 1.6f;
		break;
	}
	if (PartPaths.IsEmpty()) { return; }

	for (UStaticMeshComponent* Part : VisualPartComponents)
	{
		if (Part) { Part->DestroyComponent(); }
	}
	VisualPartComponents.Empty();

	int32 Loaded = 0;
	for (int32 Index = 0; Index < PartPaths.Num(); ++Index)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, PartPaths[Index]);
		if (!Mesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("PICKUP visual MISSING %s"), PartPaths[Index]);
			continue;
		}
		UStaticMeshComponent* Comp = GrayboxMesh;
		if (Index > 0)
		{
			Comp = NewObject<UStaticMeshComponent>(this);
			Comp->SetupAttachment(GrayboxMesh);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			if (GetWorld()) { Comp->RegisterComponent(); }
			VisualPartComponents.Add(Comp);
		}
		// Imported materials lack the Nanite usage flag; without this
		// the renderer falls back to the default gray material. Set it
		// before the mesh and dirty the render state: GrayboxMesh is
		// already registered when SetItemDef/BeginPlay refresh runs.
		Comp->SetForceDisableNanite(true);
		Comp->SetStaticMesh(Mesh);
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->MarkRenderStateDirty();
		Comp->SetVisibility(!bCollected);
		Comp->SetHiddenInGame(bCollected);
		// The glTF import left these three MICs with BaseColorTexture =
		// T_White_srgb (verified by Scripts/probe_pickup_materials.py),
		// so the props rendered plain white. Bind the imported PBR
		// textures explicitly through a dynamic instance.
		// Explicit parent: without it CreateDynamicMaterialInstance
		// reuses the previous RefreshVisual override (BeginPlay's
		// medical MID stayed on the can/spray main component).
		Comp->SetMaterial(0, Mesh->GetMaterial(0));
		if (UMaterialInstanceDynamic* Mid = GetWorld()
			? Comp->CreateDynamicMaterialInstance(0, Mesh->GetMaterial(0)) : nullptr)
		{
			if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, DiffusePath))
			{
				Mid->SetTextureParameterValue(TEXT("BaseColorTexture"), Tex);
				// First-spawn pickups otherwise render white until the
				// diffuse mip streams in.
				Tex->SetForceMipLevelsToBeResident(10.0f);
			}
			if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, MetalRoughPath))
			{
				Mid->SetTextureParameterValue(TEXT("MetallicRoughnessTexture"), Tex);
			}
			if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, NormalPath))
			{
				Mid->SetTextureParameterValue(TEXT("NormalTexture"), Tex);
			}
			// glTF metallic factor renders near-black under the night
			// lighting; these are painted/rusted props, not bare metal.
			Mid->SetScalarParameterValue(TEXT("MetallicFactor"), 0.1f);
			Mid->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.85f);
		}
		++Loaded;
	}
	if (Loaded > 0)
	{
		GrayboxMesh->SetRelativeScale3D(FVector(Scale));
		UE_LOG(LogTemp, Warning, TEXT("PICKUP visual loaded %s parts=%d/%d"),
			PartPaths[0], Loaded, PartPaths.Num());
	}
}

bool ANightmarePickupActor::TryConsumeByEnemy()
{
	if (!HasAuthority() || bCollected || bGameplayFrozen || IsWeaponPickup())
	{
		return false;
	}
	MarkCollectedAndHide(false);
	return true;
}

bool ANightmarePickupActor::TryDestroyByObserverPunch()
{
	if (!HasAuthority() || bCollected)
	{
		return false;
	}
	++ObserverPunchHits;
	ApplyPunchFeedback();
	if (ObserverPunchHits < 3)
	{
		UE_LOG(LogTemp, Log, TEXT("OBSERVER_PUNCH pickup hits=%d/3"), ObserverPunchHits);
		return false;
	}
	MarkCollectedAndHide(false);
	UE_LOG(LogTemp, Log, TEXT("OBSERVER_PUNCH pickup destroyed"));
	return true;
}

void ANightmarePickupActor::MarkCollectedAndHide(bool bRecordRoundPickup)
{
	if (bCollected)
	{
		return;
	}
	bCollected = true;
	if (bRecordRoundPickup)
	{
		if (UWorld* World = GetWorld())
		{
			if (ANightmareGameState* GS = World->GetGameState<ANightmareGameState>())
			{
				GS->RecordRoundPickup(); // authority-checked inside
			}
		}
	}
	ApplyCollectedVisual();
}

void ANightmarePickupActor::ApplyCollectedVisual()
{
	// Nothing left to spin or billboard; stop ticking entirely
	// instead of early-outing every interval until respawn cleanup.
	SetActorTickEnabled(false);
	if (GrayboxMesh)
	{
		GrayboxMesh->SetVisibility(false);
		GrayboxMesh->SetHiddenInGame(true);
	}
	for (UStaticMeshComponent* Part : VisualPartComponents)
	{
		if (Part)
		{
			Part->SetVisibility(false);
			Part->SetHiddenInGame(true);
		}
	}
	if (EffectLabel)
	{
		EffectLabel->SetVisibility(false);
		EffectLabel->SetHiddenInGame(true);
	}
	if (EffectGlow)
	{
		EffectGlow->SetVisibility(false);
	}
	if (GroundRing)
	{
		GroundRing->SetVisibility(false);
	}
	if (TouchSphere)
	{
		TouchSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

bool ANightmarePickupActor::TryCollectInto(UNightmareInventoryComponent* Inventory)
{
	// Host authority: a client proxy must never collect locally;
	// clients ask via DevCharacter::ServerTryCollectNearbyPickups.
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
	{
		return false;
	}
	if (bCollected || bGameplayFrozen || !Inventory || IsWeaponPickup())
	{
		return false;
	}
	if (ItemDef.InteractMode != ENightmareItemInteractMode::HoldToUse)
	{
		return false;
	}

	UNightmareItemInstance* Instance = NewObject<UNightmareItemInstance>(Inventory);
	Instance->InitializeFromDef(ItemDef);
	const int32 Slot = Inventory->TryAddItem(Instance);
	if (Slot == INDEX_NONE)
	{
		return false;
	}

	MarkCollectedAndHide();
	return true;
}

bool ANightmarePickupActor::TryTouchApply(
	UNightmareStaminaComponent* Stamina,
	UNightmarePlayerEffectComponent* Effects,
	ACharacter* KnockbackCharacter)
{
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
	{
		return false;
	}
	if (bCollected || bGameplayFrozen || IsWeaponPickup())
	{
		return false;
	}
	if (ItemDef.InteractMode != ENightmareItemInteractMode::TouchInstant)
	{
		return false;
	}

	FNightmareItemUseResult Result;
	Result.EffectType = ItemDef.EffectType;
	Result.StaminaDelta = ItemDef.StaminaDeltaOnUse;
	Result.SpeedMultiplier = ItemDef.SpeedMultiplier;
	Result.JumpHeightMultiplier = ItemDef.JumpHeightMultiplier;
	Result.GravityScale = ItemDef.GravityScale;
	Result.EffectDuration = ItemDef.EffectDuration;

	if (!NightmareItemEffectApply::ApplyUseResult(Result, Stamina, Effects))
	{
		return false;
	}

	if (ItemDef.EffectType == ENightmareItemEffectType::Stamina && ItemDef.StaminaDeltaOnUse < 0.0f && KnockbackCharacter)
	{
		if (ANightmareDevCharacter* Player = Cast<ANightmareDevCharacter>(KnockbackCharacter))
		{
			Player->ApplyKnockbackFrom(GetActorLocation(), KnockbackHorizontalSpeed, KnockbackUpSpeed);
		}
		else
		{
			NightmareItemEffectApply::ApplyHitKnockback(
				KnockbackCharacter,
				GetActorLocation(),
				KnockbackHorizontalSpeed,
				KnockbackUpSpeed);
		}
	}

	MarkCollectedAndHide();
	return true;
}

void ANightmarePickupActor::OnTouchBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	(void)OverlappedComponent;
	(void)OtherComp;
	(void)OtherBodyIndex;
	(void)bFromSweep;
	(void)SweepResult;

	// Touch effects are host-simulated; the client proxy overlap
	// would double-apply stamina/effects locally.
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client && !HasAuthority())
	{
		return;
	}
	if (bCollected || !OtherActor || ItemDef.InteractMode != ENightmareItemInteractMode::TouchInstant)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character)
	{
		return;
	}

	UNightmareStaminaComponent* Stamina = Character->FindComponentByClass<UNightmareStaminaComponent>();
	UNightmarePlayerEffectComponent* Effects = Character->FindComponentByClass<UNightmarePlayerEffectComponent>();
	if (TryTouchApply(Stamina, Effects, Character))
	{
		if (ANightmareDevCharacter* Player = Cast<ANightmareDevCharacter>(Character))
		{
			Player->NotifyTouchItemApplied(ItemDef);
		}
	}
}
