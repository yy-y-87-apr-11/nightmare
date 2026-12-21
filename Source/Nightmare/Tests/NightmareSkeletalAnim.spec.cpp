// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareDevCharacter.h"
#include "NightmareEnemyActor.h"
#include "NightmareWeaponComponent.h"

BEGIN_DEFINE_SPEC(FNightmareSkeletalAnimSpec,
	"Nightmare.SkeletalAnim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareSkeletalAnimSpec)

void FNightmareSkeletalAnimSpec::Define()
{
	Describe("player locomotion clip selection", [this]()
	{
		It("idle when still, walk at stroll speed, run at full speed", [this]()
		{
			using EAnim = ANightmareDevCharacter::ELocomotionAnim;
			TestEqual(TEXT("idle"), static_cast<uint8>(ANightmareDevCharacter::SelectLocomotionAnim(0.0f, false)),
				static_cast<uint8>(EAnim::Idle));
			TestEqual(TEXT("walk"), static_cast<uint8>(ANightmareDevCharacter::SelectLocomotionAnim(220.0f, false)),
				static_cast<uint8>(EAnim::Walk));
			TestEqual(TEXT("run"), static_cast<uint8>(ANightmareDevCharacter::SelectLocomotionAnim(600.0f, false)),
				static_cast<uint8>(EAnim::Run));
		});

		It("airborne overrides ground speed", [this]()
		{
			using EAnim = ANightmareDevCharacter::ELocomotionAnim;
			TestEqual(TEXT("airborne"), static_cast<uint8>(ANightmareDevCharacter::SelectLocomotionAnim(600.0f, true)),
				static_cast<uint8>(EAnim::Airborne));
		});
	});

	Describe("weapon recoil + roll", [this]()
	{
		It("recoil kicks back then recovers to zero", [this]()
		{
			TestTrue(TEXT("mid kick back"), UNightmareWeaponComponent::ComputeRecoilOffset(0.11f).X < -5.0f);
			TestTrue(TEXT("recovered"), UNightmareWeaponComponent::ComputeRecoilOffset(0.3f).IsNearlyZero());
			TestTrue(TEXT("before shot"), UNightmareWeaponComponent::ComputeRecoilOffset(-1.0f).IsNearlyZero());
		});
	});

	Describe("enemy clip selection", [this]()
	{
		It("shambles while moving far away, reaches when close, attacks on swipe", [this]()
		{
			using EAnim = ANightmareEnemyActor::EEnemyAnim;
			TestEqual(TEXT("shamble"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(900.0f, 200.0f, false)),
				static_cast<uint8>(EAnim::Shamble));
			TestEqual(TEXT("reach"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(200.0f, 200.0f, false)),
				static_cast<uint8>(EAnim::Reach));
			TestEqual(TEXT("attack"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(120.0f, 200.0f, true)),
				static_cast<uint8>(EAnim::Attack));
			TestEqual(TEXT("idle"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(900.0f, 0.0f, false)),
				static_cast<uint8>(EAnim::Idle));
		});

		It("hover drags prone instead of shambling upright, walk unchanged", [this]()
		{
			using EAnim = ANightmareEnemyActor::EEnemyAnim;
			TestEqual(TEXT("hover moving drag"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(900.0f, 200.0f, false, true)),
				static_cast<uint8>(EAnim::Drag));
			TestEqual(TEXT("hover rest drag"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(900.0f, 0.0f, false, true)),
				static_cast<uint8>(EAnim::Drag));
			// No Reach swap inside Walk's reach range: Hover keeps the
			// prone Drag swim where the fog clears (2026-12-21 PIE).
			TestEqual(TEXT("hover close drag"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(200.0f, 200.0f, false, true)),
				static_cast<uint8>(EAnim::Drag));
			TestEqual(TEXT("walk close reach"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(200.0f, 200.0f, false, false)),
				static_cast<uint8>(EAnim::Reach));
			TestEqual(TEXT("hover attack"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(120.0f, 200.0f, true, true)),
				static_cast<uint8>(EAnim::Attack));
			TestEqual(TEXT("walk moving shamble"), static_cast<uint8>(ANightmareEnemyActor::SelectEnemyAnim(900.0f, 200.0f, false, false)),
				static_cast<uint8>(EAnim::Shamble));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
