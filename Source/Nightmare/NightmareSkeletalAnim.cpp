// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareSkeletalAnim.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace NightmareSkeletalAnim
{

UAnimSequence* LoadAnim(const TCHAR* Path)
{
	return LoadObject<UAnimSequence>(nullptr, Path);
}

bool PlayLoopIfChanged(USkeletalMeshComponent* Comp, UAnimSequence* Anim,
	float PlayRate, UAnimSequence*& Current)
{
	if (!Comp || !Anim)
	{
		return false;
	}
	if (Current != Anim || !Comp->IsPlaying())
	{
		Comp->PlayAnimation(Anim, true);
		Current = Anim;
	}
	Comp->SetPlayRate(FMath::Max(0.05f, PlayRate));
	return true;
}

bool PlayOnce(USkeletalMeshComponent* Comp, UAnimSequence* Anim,
	float PlayRate, UAnimSequence*& Current)
{
	if (!Comp || !Anim)
	{
		return false;
	}
	Comp->PlayAnimation(Anim, false);
	Comp->SetPlayRate(FMath::Max(0.05f, PlayRate));
	Current = Anim;
	return true;
}

bool ScrubClip(USkeletalMeshComponent* Comp, UAnimSequence* Anim,
	float Position, UAnimSequence*& Current)
{
	if (!Comp || !Anim)
	{
		return false;
	}
	if (Current != Anim)
	{
		Comp->PlayAnimation(Anim, false);
		Current = Anim;
	}
	if (UAnimSingleNodeInstance* SingleNode = Comp->GetSingleNodeInstance())
	{
		SingleNode->SetPlaying(false);
		SingleNode->SetPosition(FMath::Max(0.0f, Position));
	}
	return true;
}

void ApplyTint(USkeletalMeshComponent* Comp, const FLinearColor& Tint)
{
	if (!Comp)
	{
		return;
	}
	const int32 NumMaterials = Comp->GetNumMaterials();
	for (int32 Index = 0; Index < NumMaterials; ++Index)
	{
		UMaterialInterface* Base = Comp->GetMaterial(Index);
		if (!Base)
		{
			continue;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, Comp);
		if (!Mid)
		{
			continue;
		}
		// Interchange/glTF PBR parent and BasicShapeMaterial parameter names.
		Mid->SetVectorParameterValue(TEXT("BaseColorFactor"), Tint);
		Mid->SetVectorParameterValue(TEXT("BaseColorTint"), Tint);
		Mid->SetVectorParameterValue(TEXT("Color"), Tint);
		Mid->SetVectorParameterValue(TEXT("Tint"), Tint);
		// Matte finish: kill the flat-shaded cartoon sheen.
		Mid->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.92f);
		Mid->SetScalarParameterValue(TEXT("MetallicFactor"), 0.0f);
		Comp->SetMaterial(Index, Mid);
	}
}

} // namespace NightmareSkeletalAnim
