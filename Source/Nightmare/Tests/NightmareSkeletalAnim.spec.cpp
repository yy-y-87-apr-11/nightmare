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
			TestEqual(TEXT("airborne jump"), static_cast<uint8>(ANightmareDevCharacter::SelectLocomotionAnim(600.0f, true)),
				static_cast<uint8>(EAnim::Jump));
		});

		It("priority is Roll > Jump > Walk/Run/Idle", [this]()
		{
			using EAnim = ANightmareDevCharacter::ELocomotionAnim;
			using FDevChar = ANightmareDevCharacter;
			TestEqual(TEXT("roll beats airborne"), static_cast<uint8>(FDevChar::SelectLocomotionAnim(600.0f, true, true, false)),
				static_cast<uint8>(EAnim::Roll));
			TestEqual(TEXT("roll beats landing"), static_cast<uint8>(FDevChar::SelectLocomotionAnim(0.0f, false, true, true)),
				static_cast<uint8>(EAnim::Roll));
			TestEqual(TEXT("landing tail beats run"), static_cast<uint8>(FDevChar::SelectLocomotionAnim(600.0f, false, false, true)),
				static_cast<uint8>(EAnim::Jump));
			TestEqual(TEXT("landing tail beats idle"), static_cast<uint8>(FDevChar::SelectLocomotionAnim(0.0f, false, false, true)),
				static_cast<uint8>(EAnim::Jump));
			TestEqual(TEXT("ground run after landing"), static_cast<uint8>(FDevChar::SelectLocomotionAnim(600.0f, false, false, false)),
				static_cast<uint8>(EAnim::Run));
		});

		It("jump clip phase follows vertical velocity", [this]()
		{
			using FDevChar = ANightmareDevCharacter;
			const float Touchdown = FDevChar::JumpClipTouchdownTime;
			// Takeoff crouch-push, apex tuck, touchdown reach.
			TestTrue(TEXT("takeoff at clip start"),
				FMath::IsNearlyEqual(FDevChar::ComputeJumpClipTime(700.0f, 700.0f), 0.0f, 0.001f));
			TestTrue(TEXT("extension shortly after takeoff"),
				FDevChar::ComputeJumpClipTime(582.0f, 700.0f) > 0.05f
				&& FDevChar::ComputeJumpClipTime(582.0f, 700.0f) < 0.15f);
			TestTrue(TEXT("apex mid-clip tuck"),
				FMath::IsNearlyEqual(FDevChar::ComputeJumpClipTime(0.0f, 700.0f), Touchdown * 0.5f, 0.001f));
			TestTrue(TEXT("descent past apex"),
				FDevChar::ComputeJumpClipTime(-350.0f, 700.0f) > Touchdown * 0.5f
				&& FDevChar::ComputeJumpClipTime(-350.0f, 700.0f) < Touchdown);
			TestTrue(TEXT("touchdown speed at reach pose"),
				FMath::IsNearlyEqual(FDevChar::ComputeJumpClipTime(-700.0f, 700.0f), Touchdown, 0.001f));
			TestTrue(TEXT("long fall clamps at reach, never loops to takeoff"),
				FMath::IsNearlyEqual(FDevChar::ComputeJumpClipTime(-2000.0f, 700.0f), Touchdown, 0.001f));
			// Jump-effect boost: phase is normalized by JumpZVelocity.
			TestTrue(TEXT("boosted jump apex still mid-clip"),
				FMath::IsNearlyEqual(FDevChar::ComputeJumpClipTime(0.0f, 1400.0f), Touchdown * 0.5f, 0.001f));
			TestTrue(TEXT("boosted takeoff at clip start"),
				FMath::IsNearlyEqual(FDevChar::ComputeJumpClipTime(1400.0f, 1400.0f), 0.0f, 0.001f));
		});

		It("landing tail absorbs then recovers, harder falls take longer", [this]()
		{
			using FDevChar = ANightmareDevCharacter;
			TestTrue(TEXT("land start at touchdown pose"),
				FMath::IsNearlyEqual(FDevChar::ComputeLandClipTime(0.0f, 0.27f),
					FDevChar::JumpClipTouchdownTime, 0.001f));
			TestTrue(TEXT("land mid-tail in absorption"),
				FDevChar::ComputeLandClipTime(0.135f, 0.27f) > FDevChar::JumpClipTouchdownTime
				&& FDevChar::ComputeLandClipTime(0.135f, 0.27f) < FDevChar::JumpClipEndTime);
			TestTrue(TEXT("land end recovered to Aim pose"),
				FMath::IsNearlyEqual(FDevChar::ComputeLandClipTime(0.27f, 0.27f),
					FDevChar::JumpClipEndTime, 0.001f));
			TestTrue(TEXT("land time clamps past the end"),
				FMath::IsNearlyEqual(FDevChar::ComputeLandClipTime(5.0f, 0.27f),
					FDevChar::JumpClipEndTime, 0.001f));
			TestTrue(TEXT("soft hop absorbs quicker than full fall"),
				FDevChar::ComputeLandDuration(200.0f) < FDevChar::ComputeLandDuration(700.0f));
			TestTrue(TEXT("land duration bounded"),
				FDevChar::ComputeLandDuration(0.0f) >= 0.15f
				&& FDevChar::ComputeLandDuration(3000.0f) <= 0.40f);
		});
	});

	Describe("GASP 8-way direction + play rate", [this]()
	{
		It("maps actor-space velocity to direction sectors", [this]()
		{
			using FDevChar = ANightmareDevCharacter;
			using EDir = FDevChar::EGaspDirection;
			auto Dir = [](float F, float R)
			{
				return static_cast<uint8>(
					FDevChar::SelectGaspDirection(F, R, EDir::F));
			};
			TestEqual(TEXT("forward"), Dir(600.0f, 0.0f),
				static_cast<uint8>(EDir::F));
			TestEqual(TEXT("forward-right diagonal"), Dir(424.0f, 424.0f),
				static_cast<uint8>(EDir::FR));
			TestEqual(TEXT("strafe right"), Dir(0.0f, 600.0f),
				static_cast<uint8>(EDir::RR));
			TestEqual(TEXT("back-right diagonal"), Dir(-424.0f, 424.0f),
				static_cast<uint8>(EDir::BR));
			TestEqual(TEXT("backpedal"), Dir(-600.0f, 0.0f),
				static_cast<uint8>(EDir::B));
			TestEqual(TEXT("back-left diagonal"), Dir(-424.0f, -424.0f),
				static_cast<uint8>(EDir::BL));
			TestEqual(TEXT("strafe left"), Dir(0.0f, -600.0f),
				static_cast<uint8>(EDir::LL));
			TestEqual(TEXT("forward-left diagonal"), Dir(424.0f, -424.0f),
				static_cast<uint8>(EDir::FL));
		});

		It("hysteresis holds sector near boundaries", [this]()
		{
			using FDevChar = ANightmareDevCharacter;
			using EDir = FDevChar::EGaspDirection;
			// 25 degrees right of forward: inside FR sector by angle
			// but within hysteresis of F, so F is kept.
			const float F25 = FMath::Cos(FMath::DegreesToRadians(25.0f)) * 600.0f;
			const float R25 = FMath::Sin(FMath::DegreesToRadians(25.0f)) * 600.0f;
			TestEqual(TEXT("boundary keeps previous"),
				static_cast<uint8>(FDevChar::SelectGaspDirection(
					F25, R25, EDir::F)),
				static_cast<uint8>(EDir::F));
			// 40 degrees: clearly FR, switches.
			const float F40 = FMath::Cos(FMath::DegreesToRadians(40.0f)) * 600.0f;
			const float R40 = FMath::Sin(FMath::DegreesToRadians(40.0f)) * 600.0f;
			TestEqual(TEXT("clear angle switches"),
				static_cast<uint8>(FDevChar::SelectGaspDirection(
					F40, R40, EDir::F)),
				static_cast<uint8>(EDir::FR));
		});

		It("play rate matches measured clip speeds and clamps", [this]()
		{
			using FDevChar = ANightmareDevCharacter;
			using EDir = FDevChar::EGaspDirection;
			TestTrue(TEXT("run forward at full speed near authored"),
				FMath::IsNearlyEqual(
					FDevChar::ComputeGaspPlayRate(600.0f, true, EDir::F),
					600.0f / 566.3f, 0.001f));
			TestTrue(TEXT("walk forward at authored speed is 1"),
				FMath::IsNearlyEqual(
					FDevChar::ComputeGaspPlayRate(226.5f, false, EDir::F),
					1.0f, 0.001f));
			TestTrue(TEXT("backpedal run clamps cadence"),
				FDevChar::ComputeGaspPlayRate(600.0f, true, EDir::B) <= 1.8f);
			TestTrue(TEXT("slow walk clamps low"),
				FDevChar::ComputeGaspPlayRate(30.0f, false, EDir::F) >= 0.55f);
			TestTrue(TEXT("forward clips faster than backpedal"),
				FDevChar::GaspClipSpeed(true, EDir::F)
					> FDevChar::GaspClipSpeed(true, EDir::B));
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

		// Actor faces the aim yaw during a roll (never the roll
		// direction), so the mesh somersault axis must come from
		// the travel direction: at quarter roll the body up vector
		// has toppled onto the roll direction in actor space.
		It("roll visual topples toward travel, not aim facing", [this]()
		{
			using FDevChar = ANightmareDevCharacter;
			const FVector Up = FVector::UpVector;
			// Aim +X, roll forward (+X): up -> +X.
			TestTrue(TEXT("forward roll"),
				FDevChar::ComputeRollVisualQuat(0.25f, 0.0f, FVector(1, 0, 0))
					.RotateVector(Up).Equals(FVector(1, 0, 0), 0.01f));
			// Aim +X, strafe roll right (+Y): up -> +Y, body/gun
			// stay on the crosshair.
			TestTrue(TEXT("strafe roll"),
				FDevChar::ComputeRollVisualQuat(0.25f, 0.0f, FVector(0, 1, 0))
					.RotateVector(Up).Equals(FVector(0, 1, 0), 0.01f));
			// Aim +X, back roll (-X): up -> -X.
			TestTrue(TEXT("back roll"),
				FDevChar::ComputeRollVisualQuat(0.25f, 0.0f, FVector(-1, 0, 0))
					.RotateVector(Up).Equals(FVector(-1, 0, 0), 0.01f));
			// Aim yaw 90 (+Y world), roll toward world +X: in actor
			// space that is -Y (left), up -> -Y.
			TestTrue(TEXT("aim turned, roll left"),
				FDevChar::ComputeRollVisualQuat(0.25f, 90.0f, FVector(1, 0, 0))
					.RotateVector(Up).Equals(FVector(0, -1, 0), 0.01f));
			// Half roll is upside down whatever the direction;
			// start/end are identity so the mesh restores cleanly.
			TestTrue(TEXT("half roll upside down"),
				FDevChar::ComputeRollVisualQuat(0.5f, 0.0f, FVector(0, 1, 0))
					.RotateVector(Up).Equals(FVector(0, 0, -1), 0.01f));
			TestTrue(TEXT("roll start identity"),
				FDevChar::ComputeRollVisualQuat(0.0f, 30.0f, FVector(0, 1, 0))
					.RotateVector(Up).Equals(Up, 0.01f));
			TestTrue(TEXT("roll end identity"),
				FDevChar::ComputeRollVisualQuat(1.0f, 30.0f, FVector(0, 1, 0))
					.RotateVector(Up).Equals(Up, 0.01f));
		});
	});

		Describe("player death fall camera", [this]()
	{
		It("pulls the arm back monotonically to the wide framing", [this]()
		{
			using FDevChar = ANightmareDevCharacter;
			TestTrue(TEXT("start arm kept"),
				FMath::IsNearlyEqual(FDevChar::ComputeDeathArmLength(0.0f, 400.0f), 400.0f, 0.01f));
			TestTrue(TEXT("end arm wide"),
				FMath::IsNearlyEqual(FDevChar::ComputeDeathArmLength(1.0f, 400.0f),
					FDevChar::DeathCameraEndArmLength, 0.01f));
			TestTrue(TEXT("first person pulls out"),
				FDevChar::ComputeDeathArmLength(1.0f, 0.0f) >= 700.0f);
			float Previous = -1.0f;
			bool bMonotonic = true;
			for (int32 i = 0; i <= 10; ++i)
			{
				const float Arm = FDevChar::ComputeDeathArmLength(i / 10.0f, 400.0f);
				if (Arm < Previous) { bMonotonic = false; }
				Previous = Arm;
			}
			TestTrue(TEXT("monotonic pull-back"), bMonotonic);
			TestTrue(TEXT("alpha clamps"),
				FMath::IsNearlyEqual(FDevChar::ComputeDeathArmLength(2.0f, 400.0f),
					FDevChar::DeathCameraEndArmLength, 0.01f));
		});

		It("eases pitch to the look-down framing and holds duration order", [this]()
		{
			using FDevChar = ANightmareDevCharacter;
			TestTrue(TEXT("start pitch kept"),
				FMath::IsNearlyEqual(FDevChar::ComputeDeathCameraPitch(0.0f, 10.0f), 10.0f, 0.01f));
			TestTrue(TEXT("end pitch look-down"),
				FMath::IsNearlyEqual(FDevChar::ComputeDeathCameraPitch(1.0f, 10.0f),
					FDevChar::DeathCameraEndPitch, 0.01f));
			TestTrue(TEXT("clip finishes before observer swap (pose hold)"),
				FDevChar::DeathClipDuration < FDevChar::DeathFallDuration);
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
