// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmarePickupActor.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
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
	EffectLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 68.0f));
	EffectLabel->SetHorizontalAlignment(EHTA_Center);
	EffectLabel->SetVerticalAlignment(EVRTA_TextCenter);
	EffectLabel->SetWorldSize(26.0f);
	EffectLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EffectLabel->SetGenerateOverlapEvents(false);

	EffectGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("EffectGlow"));
	EffectGlow->SetupAttachment(SceneRoot);
	EffectGlow->SetRelativeLocation(FVector(0.0f, 0.0f, 45.0f));
	EffectGlow->SetIntensity(2500.0f);
	EffectGlow->SetAttenuationRadius(320.0f);
	EffectGlow->SetCastShadows(false);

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

void ANightmarePickupActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bCollected && !bGameplayFrozen && YawRotateSpeedDegrees > 0.0f && GrayboxMesh)
	{
		GrayboxMesh->AddLocalRotation(FRotator(0.0f, YawRotateSpeedDegrees * DeltaSeconds, 0.0f));
	}

	if (!bCollected && EffectLabel && EffectLabel->IsVisible())
	{
		if (const UWorld* World = GetWorld())
		{
			if (const APlayerController* PC = World->GetFirstPlayerController())
			{
				if (const APlayerCameraManager* Cam = PC->PlayerCameraManager)
				{
					FVector ToCamera = Cam->GetCameraLocation() - EffectLabel->GetComponentLocation();
					// Beyond ~35m the label is unreadable (fog closes
					// in around 10m); skip the rotation write so far
					// pickups stop dirtying their transform.
					if (ToCamera.SizeSquared() > 3500.0f * 3500.0f)
					{
						return;
					}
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
	// Tick stays enabled while frozen so the effect label keeps
	// billboarding; spin and touch are gated on bGameplayFrozen.
	if (TouchSphere && !bCollected)
	{
		TouchSphere->SetCollisionEnabled(bFrozen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	}
}

void ANightmarePickupActor::SetItemDef(const FNightmareItemDef& InDef)
{
	ItemDef = InDef;
	RefreshVisual();
}

void ANightmarePickupActor::RefreshVisual()
{
	const FNightmareItemPresentation Pres = NightmareItemPresentation::Describe(ItemDef);
	if (EffectLabel)
	{
		EffectLabel->SetText(FText::FromString(
			FString::Printf(TEXT("%s\n%s"),
				*NightmareItemPresentation::WorldItemNameFor(ItemDef.EffectType), *Pres.Label)));
		// Saturated FColor: linear->sRGB conversion washed out under
		// capture exposure.
		EffectLabel->SetTextRenderColor(Pres.bBeneficial ? FColor(0, 255, 64)
			: Pres.bHarmful ? FColor(255, 32, 24) : FColor(200, 200, 200));
		EffectLabel->SetVisibility(!bCollected);
		EffectLabel->SetHiddenInGame(bCollected);
	}
	if (EffectGlow)
	{
		EffectGlow->SetLightColor(Pres.Color);
		EffectGlow->SetVisibility(!bCollected);
	}
	if (!GrayboxMesh) { return; }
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

void ANightmarePickupActor::MarkCollectedAndHide()
{
	if (bCollected)
	{
		return;
	}
	bCollected = true;
	// Nothing left to spin or billboard; stop ticking entirely
	// instead of early-outing every interval until respawn cleanup.
	SetActorTickEnabled(false);
	if (UWorld* World = GetWorld())
	{
		if (ANightmareGameState* GS = World->GetGameState<ANightmareGameState>())
		{
			GS->RecordRoundPickup();
		}
	}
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
	if (TouchSphere)
	{
		TouchSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

bool ANightmarePickupActor::TryCollectInto(UNightmareInventoryComponent* Inventory)
{
	if (bCollected || bGameplayFrozen || !Inventory)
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
	if (bCollected || bGameplayFrozen)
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
		NightmareItemEffectApply::ApplyHitKnockback(
			KnockbackCharacter,
			GetActorLocation(),
			KnockbackHorizontalSpeed,
			KnockbackUpSpeed);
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
