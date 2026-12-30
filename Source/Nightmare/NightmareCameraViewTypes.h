// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NightmareCameraViewTypes.generated.h"

UENUM(BlueprintType)
enum class ENightmareCameraViewMode : uint8
{
	ThirdPerson UMETA(DisplayName = "Third Person"),
	FirstPerson UMETA(DisplayName = "First Person")
};

UENUM(BlueprintType)
enum class ENightmareCameraShoulder : uint8
{
	Right UMETA(DisplayName = "Right"),
	Left UMETA(DisplayName = "Left")
};

/** Pose applied to the spring-arm camera for a view mode. ThirdPersonSocketOffset is the right-shoulder value; Left negates Y. */
USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareCameraViewPose
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	float TargetArmLength;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	FVector SocketOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	bool bHideOwnerMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	bool bOrientRotationToMovement;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	bool bUseControllerRotationYaw;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nightmare|Camera")
	bool bDoCollisionTest;

	FNightmareCameraViewPose()
		: TargetArmLength(400.0f)
		, SocketOffset(FVector::ZeroVector)
		, bHideOwnerMesh(false)
		// Default pose is ThirdPerson: face aim, not movement.
		, bOrientRotationToMovement(false)
		, bUseControllerRotationYaw(true)
		, bDoCollisionTest(true)
	{
	}

	static FNightmareCameraViewPose Compute(
		ENightmareCameraViewMode Mode,
		ENightmareCameraShoulder Shoulder,
		float ThirdPersonArmLength,
		FVector ThirdPersonSocketOffset,
		FVector FirstPersonEyeOffset);
};
