// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareWeaponComponent.h"
#include "NightmareDevCharacter.h"
#include "GameFramework/Pawn.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Modules/ModuleManager.h"

namespace
{
// Procedural two-hand rifle grip (PIE 2026-12-25). Reference hold for
// a bolt-action rifle: buttstock seated in the right shoulder pocket,
// right (trigger) hand wrapped around the wrist of the stock behind
// the trigger guard, left (support) hand palm-up under the forestock
// with fingers curling around it, both hands on the rifle axis.
// The baked Aim upper body had the hands laterally offset from each
// other and fingers open, so the rifle could never read as held.
// Here the rifle axis is defined first (right shoulder line), wrist
// targets sit on that axis, arms are two-bone IK'd to them, palms
// are oriented, and finger joints curl around the stock. Edited
// bone transforms are reset + re-evaluated each tick first so the
// base pose read is the animation, never last tick's edit (which
// would accumulate finger curl).
FString FingerBone(const TCHAR* Finger, int32 Joint, const TCHAR* Side)
{
	return FString::Printf(TEXT("%s_0%d_%s"), Finger, Joint, Side);
}
void SetBoneWorld(USkeletalMeshComponent* Mesh, const FName& Bone,
	const FVector& Loc, const FQuat& Rot, const FVector& Scale)
{
	// SkeletalMeshComponent has no runtime SetBoneTransformByName
	// (PoseableMesh only), so write the component-space transform
	// directly after RefreshBoneTransforms evaluated the clip.
	// Both buffers are written so render + GetBoneLocation agree
	// regardless of double-buffering state.
	const int32 Index = Mesh->GetBoneIndex(Bone);
	if (Index == INDEX_NONE)
	{
		return;
	}
	const FTransform World(Rot, Loc, Scale);
	const FTransform Comp = World * Mesh->GetComponentTransform().Inverse();
	TArray<FTransform>& Editable = Mesh->GetEditableComponentSpaceTransforms();
	if (Editable.IsValidIndex(Index))
	{
		Editable[Index] = Comp;
	}
	TArray<FTransform>& Read = const_cast<TArray<FTransform>&>(
		Mesh->GetComponentSpaceTransforms());
	if (Read.IsValidIndex(Index))
	{
		Read[Index] = Comp;
	}
}
// Two-bone IK: rotate upper/forearm so the wrist lands on Target
// with the elbow toward Pole. Returns the solved elbow position.
FVector SolveArm(USkeletalMeshComponent* Mesh, const TCHAR* UpperName,
	const TCHAR* LowerName, const FVector& Target, const FVector& Pole)
{
	const FTransform UpperT = Mesh->GetBoneTransform(FName(UpperName));
	const FTransform LowerT = Mesh->GetBoneTransform(FName(LowerName));
	const FName HandName = FString(UpperName).EndsWith(TEXT("_r"))
		? FName(TEXT("hand_r")) : FName(TEXT("hand_l"));
	const FVector Shoulder = UpperT.GetLocation();
	const FVector ElbowCur = LowerT.GetLocation();
	const FVector WristCur = Mesh->GetBoneLocation(HandName);
	const float L1 = FVector::Dist(Shoulder, ElbowCur);
	const float L2 = FVector::Dist(ElbowCur, WristCur);
	FVector ToTarget = Target - Shoulder;
	float Dist = ToTarget.Size();
	const float MaxDist = (L1 + L2) * 0.985f;
	if (Dist > MaxDist)
	{
		ToTarget *= MaxDist / Dist;
		Dist = MaxDist;
	}
	const FVector Dir = ToTarget.GetSafeNormal();
	const FVector Wrist = Shoulder + ToTarget;
	const float A = (L1 * L1 - L2 * L2 + Dist * Dist) / (2.0f * Dist);
	const float H = FMath::Sqrt(FMath::Max(0.0f, L1 * L1 - A * A));
	FVector PoleDir = Pole - (Shoulder + Dir * A);
	PoleDir -= Dir * FVector::DotProduct(PoleDir, Dir);
	PoleDir = PoleDir.GetSafeNormal();
	if (PoleDir.IsNearlyZero())
	{
		PoleDir = FVector::DownVector;
	}
	const FVector Elbow = Shoulder + Dir * A + PoleDir * H;
	const FQuat DeltaUpper = FQuat::FindBetweenNormals(
		(ElbowCur - Shoulder).GetSafeNormal(), (Elbow - Shoulder).GetSafeNormal());
	SetBoneWorld(Mesh, FName(UpperName), Shoulder,
		DeltaUpper * UpperT.GetRotation(), UpperT.GetScale3D());
	const FVector ForeDirCur = DeltaUpper.RotateVector(
		(WristCur - ElbowCur).GetSafeNormal());
	const FQuat DeltaLower = FQuat::FindBetweenNormals(
		ForeDirCur, (Wrist - Elbow).GetSafeNormal());
	SetBoneWorld(Mesh, FName(LowerName), Elbow,
		DeltaLower * DeltaUpper * LowerT.GetRotation(), LowerT.GetScale3D());
	return Elbow;
}
// Orient the palm and curl the fingers around the stock. FingerDir
// is where the proximal fingers point, PalmNormal out of the palm;
// fingers flex toward -PalmNormal. CurlDeg = per-joint flexion.
void PoseHand(USkeletalMeshComponent* Mesh, const TCHAR* Side,
	const FVector& Wrist, const FVector& FingerDir,
	const FVector& PalmNormal, const float CurlDeg[3],
	const float ThumbCurlDeg[3], const FVector& ThumbBase,
	const FVector& ThumbDir)
{
	const FName HandName = FName(*FString::Printf(TEXT("hand_%s"), Side));
	const FTransform HandT = Mesh->GetBoneTransform(HandName);
	const FVector HandOld = HandT.GetLocation();
	const FVector IndexOld = Mesh->GetBoneLocation(
		FName(*FingerBone(TEXT("index"), 1, Side)));
	const FVector MiddleOld = Mesh->GetBoneLocation(
		FName(*FingerBone(TEXT("middle"), 1, Side)));
	const FVector ThumbOld = Mesh->GetBoneLocation(
		FName(*FingerBone(TEXT("thumb"), 1, Side)));
	// Hand bone local frame (probed in UE + GLB): Z = finger
	// direction, Y = palm normal (fingers curl toward +Y),
	// X = lateral. Build the desired basis directly instead of
	// aligning from the animation pose, whose open-hand twist
	// made the palm sign ambiguous.
	(void)IndexOld; (void)MiddleOld; (void)ThumbOld;
	const FVector ZAxis = FingerDir.GetSafeNormal();
	const FVector XAxis = FVector::CrossProduct(PalmNormal, ZAxis).GetSafeNormal();
	const FVector YAxis = FVector::CrossProduct(ZAxis, XAxis);
	const FQuat DesiredQuat = FRotationMatrix::MakeFromXZ(XAxis, ZAxis).ToQuat();
	const FQuat HandDelta = DesiredQuat * HandT.GetRotation().Inverse();
	SetBoneWorld(Mesh, HandName, Wrist, DesiredQuat, HandT.GetScale3D());
	// Flexion rotates the finger direction (Z) toward the palm
	// normal (Y): negative rotation about the lateral X axis.
	const FVector CurlAxis = -XAxis;
	for (const TCHAR* Finger : {TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
	{
		const bool bThumb = FCString::Strcmp(Finger, TEXT("thumb")) == 0;
		const float* Curls = bThumb ? ThumbCurlDeg : CurlDeg;
		// FK chain: joint positions follow hand rotation, then each
		// joint's curl rotation carries the rest of the finger.
		FQuat Chain = HandDelta;
		FVector PrevOld = HandOld;
		FVector PrevNew = Wrist;
		for (int32 Joint = 1; Joint <= 3; ++Joint)
		{
			const FName Bone = FName(*FingerBone(Finger, Joint, Side));
			const FTransform BoneT = Mesh->GetBoneTransform(Bone);
			const FVector JointOld = BoneT.GetLocation();
			const FVector JointNew = PrevNew + Chain.RotateVector(JointOld - PrevOld);
			const FQuat Curl(CurlAxis, FMath::DegreesToRadians(Curls[Joint - 1]));
			Chain = Curl * Chain;
			SetBoneWorld(Mesh, Bone, JointNew,
				Chain * BoneT.GetRotation(), BoneT.GetScale3D());
			PrevOld = JointOld;
			PrevNew = JointNew;
		}
	}
	// Thumb lies along the stock pointing forward, not curled
	// with the fingers (a curled thumb read as thumbs-up in
	// capture). Place its chain explicitly.
	{
		const FVector TZ = ThumbDir.GetSafeNormal();
		const FVector TX = FVector::CrossProduct(PalmNormal, TZ).GetSafeNormal();
		const FVector TY = FVector::CrossProduct(TZ, TX);
		const FQuat ThumbQuat = FRotationMatrix::MakeFromXZ(TX, TZ).ToQuat();
		FVector Pos = ThumbBase;
		for (int32 Joint = 1; Joint <= 3; ++Joint)
		{
			const FName Bone = FName(*FingerBone(TEXT("thumb"), Joint, Side));
			const FTransform BoneT = Mesh->GetBoneTransform(Bone);
			SetBoneWorld(Mesh, Bone, Pos, ThumbQuat, BoneT.GetScale3D());
			Pos += TZ * 3.6f + PalmNormal.GetSafeNormal() * 0.5f;
		}
	}
}
} // namespace


UNightmareWeaponComponent::UNightmareWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Arm IK edits component-space bones after the mesh evaluated
	// its clip; default tick group would let the mesh overwrite it.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetIsReplicatedByDefault(true);
}

void UNightmareWeaponComponent::SetPartsVisible(bool bVisible)
{
	for (UStaticMeshComponent* Part : Parts)
	{
		if (Part) { Part->SetVisibility(bVisible); }
	}
	if (!bVisible)
	{
		if (MuzzleFlash) { MuzzleFlash->SetVisibility(false); }
		if (MuzzleLight) { MuzzleLight->SetIntensity(0.0f); }
	}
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
	// PIE 2026-12-25: model is a 123cm bolt-action rifle, but the stock
	// hides in the shoulder and the thin barrel vanishes in fog, so the
	// visible length reads as a short gun against the long-gun hold pose.
	// Uniform 1.18x (145cm long-rifle read); grip offset scaled in Tick.
	GripRoot->SetRelativeScale3D(FVector(1.0f));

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
		// Imported rifle materials lack Nanite usage flags (same issue
		// pickups already guard): without this parts can vanish/default.
		Part->SetForceDisableNanite(true);
		Part->SetCastShadow(false);
		Part->SetHiddenInGame(false);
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
	MuzzleFlash->SetRelativeLocation(FVector(64.0f, 0.0f, 4.0f));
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
	MuzzleLight->SetRelativeLocation(FVector(67.0f, 0.0f, 6.0f));
	MuzzleLight->SetLightColor(FLinearColor(1.0f, 0.72f, 0.35f));
	MuzzleLight->SetIntensity(0.0f);
	MuzzleLight->SetAttenuationRadius(900.0f);
	MuzzleLight->SetCastShadows(false);

	bAttached = Parts.Num() > 0;
	UE_LOG(LogTemp, Display, TEXT("WEAPON attached=%d parts=%d scale=1.0 lengthCm=123 owner=%s gripLoc=%s gripFwd=%s muzzle=%s"),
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

float UNightmareWeaponComponent::ComputeBarrelPitch(float AimPitchDegrees)
{
	return FMath::Clamp(FRotator::NormalizeAxis(AimPitchDegrees), -38.0f, 38.0f);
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
	// Host already played it locally in PlayFireFX; a client shooter
	// also played it locally before ServerFireProjectile, so only
	// simulated proxies (other players / companions) apply it here.
	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (GetOwner() && !GetOwner()->HasAuthority()
		&& !(OwnerPawn && OwnerPawn->IsLocallyControlled()))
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
		// Clean hold (rollback reimplementation 2026-12-25):
		// GASP locomotion owns the body (in-place loops, capsule
		// owns travel, camera follows capsule). Only the two arms
		// are IK'd to grip points on a rifle axis fixed in actor
		// space; spine/head/clavicles are never edited (the mocap
		// + root-lock + blend-snapshot stack caused head vibration
		// and camera lag in PIE). Targets are constant relative to
		// the capsule, so loop seams cannot move the hands.
		// Barrel pitch follows the crosshair aim (clamped): forcing
		// pitch 0 kept the rifle level while the converged projectile
		// flew at camera pitch, so at any up/down angle the visible
		// barrel route and the shot route disagreed with the centre
		// crosshair. Clamp keeps the stock out of the shoulder/ground.
		if (RollAlpha < 0.0f)
		{
			AimRot.Pitch = ComputeBarrelPitch(AimRot.Pitch);
		}
		const FVector Fwd = AimRot.Vector();
		const FVector Right = FRotationMatrix(AimRot).GetUnitAxis(EAxis::Y);
		// Pitched up-axis so grip/support IK points ride the barrel
		// axis; shoulder height (AxisBase) stays world-up anchored.
		const FVector Up = FRotationMatrix(AimRot).GetUnitAxis(EAxis::Z);
		const FVector ActorLoc = GetOwner()->GetActorLocation();
		const FVector AxisBase = ActorLoc + Right * 16.0f + FVector::UpVector * 58.0f;
		const FVector Recoil = ComputeRecoilOffset(RecoilTime);
		FVector Loc;
		// Death fall: the rifle is hidden, but this tick used to keep
		// IK-ing both arms to the standing grip points (AxisBase is
		// capsule-anchored at standing height) while the collapse
		// clip sank the body to the floor -- hands ended up folded
		// overhead/behind the back instead of clutching the belly.
		// During dying/corpse, IK both wrists to the belly instead,
		// tracking the pelvis/spine bones as the body collapses.
		const ANightmareDevCharacter* DeathOwner =
			Cast<ANightmareDevCharacter>(GetOwner());
		const bool bDeathClutch = BodyMeshRef && DeathOwner
			&& DeathOwner->IsDeathFallActive();
		if (bDeathClutch)
		{
			BodyMeshRef->RefreshBoneTransforms();
			const FVector PelvisLoc =
				BodyMeshRef->GetBoneLocation(TEXT("pelvis"));
			const FVector SpineLoc =
				BodyMeshRef->GetBoneLocation(TEXT("spine_02"));
			const FVector Belly = FMath::Lerp(PelvisLoc, SpineLoc, 0.4f)
				+ Fwd * 16.0f;
			const FVector LeftWrist = Belly - Right * 7.0f + Up * 2.0f;
			const FVector RightWrist = Belly + Right * 7.0f - Up * 2.0f;
			SolveArm(BodyMeshRef, TEXT("upperarm_l"), TEXT("lowerarm_l"),
				LeftWrist, Belly - Fwd * 20.0f - Right * 55.0f - Up * 15.0f);
			SolveArm(BodyMeshRef, TEXT("upperarm_r"), TEXT("lowerarm_r"),
				RightWrist, Belly - Fwd * 20.0f + Right * 55.0f - Up * 15.0f);
			const float CurlClutch[3] = {35.0f, 45.0f, 30.0f};
			const float ThumbClutch[3] = {15.0f, 20.0f, 10.0f};
			// Palms pressed to the belly, fingers across it.
			PoseHand(BodyMeshRef, TEXT("l"), LeftWrist,
				Right * 0.8f - Up * 0.4f, -Fwd, CurlClutch, ThumbClutch,
				LeftWrist + Up * 3.0f, Up * 0.8f + Right * 0.3f);
			PoseHand(BodyMeshRef, TEXT("r"), RightWrist,
				-Right * 0.8f - Up * 0.4f, -Fwd, CurlClutch, ThumbClutch,
				RightWrist + Up * 3.0f, Up * 0.8f - Right * 0.3f);
			BodyMeshRef->MarkRenderTransformDirty();
			BodyMeshRef->MarkRenderDynamicDataDirty();
			// Sleeves follow leader pose; copy edited arm bones.
			TArray<USkeletalMeshComponent*> Meshes;
			GetOwner()->GetComponents<USkeletalMeshComponent>(Meshes);
			for (USkeletalMeshComponent* Follower : Meshes)
			{
				if (!Follower || Follower == BodyMeshRef
					|| Follower->LeaderPoseComponent != BodyMeshRef) { continue; }
				auto CopyBone = [&](const FName& Bone)
				{
					const FTransform T = BodyMeshRef->GetBoneTransform(Bone);
					SetBoneWorld(Follower, Bone, T.GetLocation(),
						T.GetRotation(), T.GetScale3D());
				};
				for (const TCHAR* Bone : {TEXT("upperarm_r"), TEXT("lowerarm_r"),
					TEXT("hand_r"), TEXT("upperarm_l"), TEXT("lowerarm_l"),
					TEXT("hand_l")})
				{
					CopyBone(FName(Bone));
				}
				for (const TCHAR* Side : {TEXT("r"), TEXT("l")})
				{
					for (const TCHAR* Finger : {TEXT("thumb"), TEXT("index"),
						TEXT("middle"), TEXT("ring"), TEXT("pinky")})
					{
						for (int32 Joint = 1; Joint <= 3; ++Joint)
						{
							CopyBone(FName(*FingerBone(Finger, Joint, Side)));
						}
					}
				}
				Follower->MarkRenderTransformDirty();
				Follower->MarkRenderDynamicDataDirty();
			}
			Loc = Belly;
		}
		else if (BodyMeshRef && RollAlpha < 0.0f)
		{
			const FVector GripWrist = AxisBase + Fwd * 21.0f + Right * 5.0f - Up * 7.0f;
			const FVector SupportWrist = AxisBase + Fwd * 45.0f - Right * 2.0f - Up * 14.0f;
			BodyMeshRef->RefreshBoneTransforms();
			SolveArm(BodyMeshRef, TEXT("upperarm_r"), TEXT("lowerarm_r"), GripWrist,
				ActorLoc - Fwd * 12.0f + Right * 44.0f + Up * 16.0f);
			SolveArm(BodyMeshRef, TEXT("upperarm_l"), TEXT("lowerarm_l"), SupportWrist,
				ActorLoc + Fwd * 30.0f - Right * 4.0f - Up * 10.0f);
			const float CurlR[3] = {65.0f, 80.0f, 55.0f};
			const float ThumbR[3] = {25.0f, 35.0f, 20.0f};
			const float CurlL[3] = {50.0f, 65.0f, 45.0f};
			const float ThumbL[3] = {20.0f, 30.0f, 15.0f};
			PoseHand(BodyMeshRef, TEXT("r"), GripWrist,
				-Right * 0.85f - Up * 0.3f + Fwd * 0.15f,
				-Up * 0.7f - Right * 0.55f + Fwd * 0.2f, CurlR, ThumbR,
				GripWrist - Right * 2.0f + Up * 4.0f + Fwd * 2.0f,
				Fwd - Right * 0.3f);
			PoseHand(BodyMeshRef, TEXT("l"), SupportWrist,
				Right * 0.75f + Up * 0.45f + Fwd * 0.1f,
				Up * 0.9f - Right * 0.2f, CurlL, ThumbL,
				SupportWrist + Right * 2.0f + Up * 3.0f + Fwd * 2.0f,
				Fwd + Right * 0.2f);
			BodyMeshRef->MarkRenderTransformDirty();
			BodyMeshRef->MarkRenderDynamicDataDirty();
			// Sleeves follow leader pose; copy edited arm bones.
			TArray<USkeletalMeshComponent*> Meshes;
			GetOwner()->GetComponents<USkeletalMeshComponent>(Meshes);
			for (USkeletalMeshComponent* Follower : Meshes)
			{
				if (!Follower || Follower == BodyMeshRef
					|| Follower->LeaderPoseComponent != BodyMeshRef) { continue; }
				auto CopyBone = [&](const FName& Bone)
				{
					const FTransform T = BodyMeshRef->GetBoneTransform(Bone);
					SetBoneWorld(Follower, Bone, T.GetLocation(), T.GetRotation(), T.GetScale3D());
				};
				for (const TCHAR* Bone : {TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"),
					TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l")})
				{
					CopyBone(FName(Bone));
				}
				for (const TCHAR* Side : {TEXT("r"), TEXT("l")})
				{
					for (const TCHAR* Finger : {TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
					{
						for (int32 Joint = 1; Joint <= 3; ++Joint)
						{
							CopyBone(FName(*FingerBone(Finger, Joint, Side)));
						}
					}
				}
				Follower->MarkRenderTransformDirty();
				Follower->MarkRenderDynamicDataDirty();
			}
			static float GripLogCooldown = 0.0f;
			GripLogCooldown -= DeltaTime;
			if (GripLogCooldown <= 0.0f)
			{
				GripLogCooldown = 2.0f;
				UE_LOG(LogTemp, Display,
					TEXT("GRIP clean handR=%s handL=%s actor=%s"),
					*BodyMeshRef->GetBoneLocation(TEXT("hand_r")).ToCompactString(),
					*BodyMeshRef->GetBoneLocation(TEXT("hand_l")).ToCompactString(),
					*ActorLoc.ToCompactString());
			}
			// Rifle local grip (stock wrist behind trigger) is X=-34cm;
			// place that point exactly on the IK grip wrist. Support
			// wrist then sits under the forestock (local X~-10cm).
			Loc = GripWrist + Fwd * (34.0f + Recoil.X) + Up * Recoil.Z;
		}
		else
		{
			FVector HandLoc = ActorLoc + Fwd * 30.0f + Right * 16.0f + Up * 38.0f;
			if (BodyMeshRef)
			{
				const FVector BoneLoc = BodyMeshRef->GetBoneLocation(TEXT("hand_r"));
				if (!BoneLoc.IsNearlyZero()) { HandLoc = BoneLoc; }
			}
			Loc = HandLoc + Fwd * (9.0f + Recoil.X) + Up * Recoil.Z;
		}
		// GripRoot was socket-attached to hand_r for spawn; once the
		// world transform is driven here, socket following would add
		// the hand's per-frame delta on top and drift the rifle off
		// the IK targets. Detach once and drive world transform only.
		if (GripRoot->GetAttachParent() == BodyMeshRef)
		{
			GripRoot->DetachFromComponent(
				FDetachmentTransformRules::KeepWorldTransform);
		}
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
