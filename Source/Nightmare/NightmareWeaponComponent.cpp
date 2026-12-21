// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareWeaponComponent.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Modules/ModuleManager.h"

UNightmareWeaponComponent::UNightmareWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UNightmareWeaponComponent::AttachToHand(USkeletalMeshComponent* BodyMesh)
{
	if (bAttached || !BodyMesh || !GetOwner())
	{
		return;
	}
	BodyMeshRef = BodyMesh;
	GripRoot = NewObject<USceneComponent>(GetOwner(), TEXT("WeaponGripRoot"));
	GripRoot->RegisterComponent();
	// Grip is at rifle local X=-30cm (trigger/receiver); offset so the
	// hand bone sits on the grip, barrel (+X) along aim. Hand bone
	// orientation in the Aim pose points fingers forward/down; the
	// rotation below was chosen against the capture row and is the
	// single place to tune if PIE shows the rifle canted.
	GripRoot->AttachToComponent(BodyMesh,
		FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
	GripRoot->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
	GripRoot->SetRelativeRotation(FRotator(50.0f, 180.0f, 0.0f)); // round-2 capture: +90 pointed muzzle backward

	FAssetRegistryModule& RegistryModule =
		FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	TArray<FAssetData> Assets;
	RegistryModule.Get().GetAssetsByPath(
		TEXT("/Game/Art/Weapons/bolt_action_rifle_7_62"), Assets, true);
	for (const FAssetData& Asset : Assets)
	{
		if (Asset.AssetClassPath.GetAssetName() != TEXT("StaticMesh"))
		{
			continue;
		}
		UStaticMesh* Mesh = Cast<UStaticMesh>(Asset.GetAsset());
		if (!Mesh)
		{
			continue;
		}
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(
			GetOwner(), *FString::Printf(TEXT("WeaponPart_%s"), *Asset.AssetName.ToString()));
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetMobility(EComponentMobility::Movable);
		Part->RegisterComponent();
		Part->AttachToComponent(GripRoot, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Part->SetVisibility(true);
		Parts.Add(Part);
	}
	// Muzzle flash: emissive cone + point light at barrel tip (X=+60).
	MuzzleFlash = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("MuzzleFlash"));
	if (UStaticMesh* ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")))
	{
		MuzzleFlash->SetStaticMesh(ConeMesh);
	}
	MuzzleFlash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MuzzleFlash->SetCastShadow(false);
	MuzzleFlash->RegisterComponent();
	MuzzleFlash->AttachToComponent(GripRoot, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	MuzzleFlash->SetRelativeLocation(FVector(72.0f, 0.0f, 4.0f));
	MuzzleFlash->SetRelativeRotation(FRotator(0.0f, 0.0f, -90.0f));
	MuzzleFlash->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.38f));
	if (UMaterialInterface* Base = MuzzleFlash->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, MuzzleFlash);
		Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(4.0f, 2.2f, 0.6f));
		MuzzleFlash->SetMaterial(0, Mid);
	}
	MuzzleFlash->SetVisibility(false);

	MuzzleLight = NewObject<UPointLightComponent>(GetOwner(), TEXT("MuzzleLight"));
	MuzzleLight->RegisterComponent();
	MuzzleLight->AttachToComponent(GripRoot, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	MuzzleLight->SetRelativeLocation(FVector(75.0f, 0.0f, 6.0f));
	MuzzleLight->SetLightColor(FLinearColor(1.0f, 0.72f, 0.35f));
	MuzzleLight->SetIntensity(0.0f);
	MuzzleLight->SetAttenuationRadius(900.0f);
	MuzzleLight->SetCastShadows(false);

	bAttached = Parts.Num() > 0;
	UE_LOG(LogTemp, Display, TEXT("WEAPON attached=%d parts=%d owner=%s gripLoc=%s gripFwd=%s muzzle=%s"),
		bAttached ? 1 : 0, Parts.Num(), *GetNameSafe(GetOwner()),
		*GripRoot->GetComponentLocation().ToCompactString(),
		*GripRoot->GetForwardVector().ToCompactString(),
		*GetMuzzleLocation().ToCompactString());
	for (UStaticMeshComponent* Part : Parts)
	{
		if (Part && Part->GetStaticMesh())
		{
			const FBoxSphereBounds B = Part->GetStaticMesh()->GetBounds();
			UE_LOG(LogTemp, Display, TEXT("WEAPON part=%s boundsOrigin=%s extent=%s worldLoc=%s"),
				*Part->GetName(), *B.Origin.ToCompactString(), *B.BoxExtent.ToCompactString(),
				*Part->GetComponentLocation().ToCompactString());
		}
	}
}

FVector UNightmareWeaponComponent::GetMuzzleLocation() const
{
	if (MuzzleFlash)
	{
		return MuzzleFlash->GetComponentLocation();
	}
	return GetOwner() ? GetOwner()->GetActorLocation() + FVector(0, 0, 60) : FVector::ZeroVector;
}

void UNightmareWeaponComponent::SetAimDirection(const FVector& Direction)
{
	if (!Direction.IsNearlyZero())
	{
		AimDirection = Direction.GetSafeNormal();
	}
}

FVector UNightmareWeaponComponent::ComputeRecoilOffset(float SecondsSinceShot)
{
	// Kick back/up fast, recover over ~0.22s (bolt-action cadence).
	if (SecondsSinceShot < 0.0f || SecondsSinceShot > 0.22f)
	{
		return FVector::ZeroVector;
	}
	const float Alpha = SecondsSinceShot / 0.22f;
	const float Kick = FMath::Sin(Alpha * PI);
	return FVector(-7.0f * Kick, 0.0f, 2.5f * Kick);
}

void UNightmareWeaponComponent::ApplyFireFX(const FVector& Direction)
{
	SetAimDirection(Direction);
	FlashTimeRemaining = 0.06f;
	RecoilTime = 0.0f;
	++ShotsVisualized;
	if (MuzzleFlash)
	{
		MuzzleFlash->SetVisibility(true);
		MuzzleFlash->SetRelativeRotation(FRotator(0.0f, FMath::FRandRange(-25.0f, 25.0f), -90.0f));
	}
	if (MuzzleLight)
	{
		MuzzleLight->SetIntensity(12000.0f);
	}
	UE_LOG(LogTemp, Display, TEXT("WEAPON fire fx owner=%s muzzle=%s dir=%s shots=%d"),
		*GetNameSafe(GetOwner()), *GetMuzzleLocation().ToCompactString(),
		*AimDirection.ToCompactString(), ShotsVisualized);
}

void UNightmareWeaponComponent::PlayFireFX(const FVector& Direction)
{
	ApplyFireFX(Direction);
	// Server/host replicates the visual to clients; a client's own
	// immediate FX above covers local feedback before the RPC round trip.
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		MulticastFireFX(FVector_NetQuantizeNormal(Direction.GetSafeNormal()));
	}
}

void UNightmareWeaponComponent::MulticastFireFX_Implementation(FVector_NetQuantizeNormal Direction)
{
	// Host already played it locally in PlayFireFX.
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		ApplyFireFX(FVector(Direction));
	}
}

void UNightmareWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	RecoilTime += DeltaTime;
	if (GripRoot && GetOwner())
	{
		// Hand-bone axes put the barrel backwards/down through the neck
		// (gripFwd log 2026-12-21: (-0.47,-0.02,-0.88) facing +X), so
		// orientation is world-aligned to the owner's aim every tick;
		// the hand bone only anchors position. Trigger sits at rifle
		// local X=-29cm, so the mesh origin goes 29cm ahead of the hand:
		// stock back to the shoulder, muzzle ~89cm forward, no body clip.
		const FRotator OwnerRot = GetOwner()->GetActorRotation();
		FRotator AimRot = AimDirection.Rotation();
		const float YawDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(OwnerRot.Yaw, AimRot.Yaw));
		if (YawDelta > 60.0f)
		{
			AimRot = FRotator(0.0f, OwnerRot.Yaw, 0.0f);
		}
		AimRot.Roll = 0.0f;
		if (RollAlpha >= 0.0f)
		{
			// Tucked-ball roll: rifle rotates with the body instead of
			// staying world-aligned horizontal through the shelf.
			AimRot = FRotator(-360.0f * RollAlpha, OwnerRot.Yaw, 0.0f);
		}
		const FVector Fwd = AimRot.Vector();
		const FVector Right = FRotationMatrix(AimRot).GetUnitAxis(EAxis::Y);
		FVector HandLoc = GetOwner()->GetActorLocation() + Fwd * 30.0f + Right * 16.0f + FVector(0, 0, 38.0f);
		if (BodyMeshRef)
		{
			const FVector BoneLoc = BodyMeshRef->GetBoneLocation(TEXT("hand_r"));
			if (!BoneLoc.IsNearlyZero())
			{
				HandLoc = BoneLoc;
			}
		}
		const FVector Recoil = ComputeRecoilOffset(RecoilTime);
		const float GripForward = RollAlpha >= 0.0f ? 8.0f : 29.0f;
		const FVector Loc = HandLoc + Fwd * (GripForward + Recoil.X) + FVector(0, 0, Recoil.Z);
		GripRoot->SetWorldLocationAndRotation(Loc, AimRot);
	}
	if (FlashTimeRemaining > 0.0f)
	{
		FlashTimeRemaining -= DeltaTime;
		if (FlashTimeRemaining <= 0.0f)
		{
			if (MuzzleFlash)
			{
				MuzzleFlash->SetVisibility(false);
			}
			if (MuzzleLight)
			{
				MuzzleLight->SetIntensity(0.0f);
			}
		}
	}
}
