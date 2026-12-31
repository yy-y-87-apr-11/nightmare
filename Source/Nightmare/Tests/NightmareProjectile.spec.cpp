// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareProjectileActor.h"
#include "NightmareProjectileTypes.h"
#include "NightmareWeaponComponent.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FNightmareProjectileSpec,
	"Nightmare.Projectile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareProjectileSpec)

void FNightmareProjectileSpec::Define()
{
	Describe("ANightmareProjectileActor defaults", [this]()
	{
		It("ComputeDefaultSpeed equals WalkSpeed times 10", [this]()
		{
			TestEqual(TEXT("600 walk"), ANightmareProjectileActor::ComputeDefaultSpeed(600.0f), 6000.0f);
			TestEqual(TEXT("0 walk"), ANightmareProjectileActor::ComputeDefaultSpeed(0.0f), 0.0f);
		});

		It("ComputeDefaultDamage equals PlayerMaxStamina divided by 20", [this]()
		{
			TestEqual(TEXT("100 stamina"), ANightmareProjectileActor::ComputeDefaultDamage(100.0f), 5.0f);
			TestEqual(TEXT("1000 stamina"), ANightmareProjectileActor::ComputeDefaultDamage(1000.0f), 50.0f);
			TestEqual(TEXT("0 stamina"), ANightmareProjectileActor::ComputeDefaultDamage(0.0f), 0.0f);
		});

		It("ConfigureProjectile stores speed damage trajectory and half extents", [this]()
		{
			ANightmareProjectileActor* Projectile = NewObject<ANightmareProjectileActor>(GetTransientPackage());
			const FVector Extents(50.0f, 6.0f, 6.0f);
			Projectile->ConfigureProjectile(
				FVector(0.0f, 1.0f, 0.0f),
				4200.0f,
				12.0f,
				ENightmareProjectileTrajectory::StraightLine,
				Extents);

			TestEqual(TEXT("speed"), Projectile->GetSpeed(), 4200.0f);
			TestEqual(TEXT("damage"), Projectile->GetDamage(), 12.0f);
			TestEqual(
				TEXT("trajectory"),
				static_cast<uint8>(Projectile->GetTrajectory()),
				static_cast<uint8>(ENightmareProjectileTrajectory::StraightLine));
			TestEqual(TEXT("extents"), Projectile->GetHalfExtents(), Extents);
			TestEqual(TEXT("dir y"), static_cast<float>(Projectile->GetFlightDirection().Y), 1.0f);
		});
	});

	Describe("crosshair convergence", [this]()
	{
		It("converges the muzzle ray onto the crosshair aim point", [this]()
		{
			// Third-person geometry: muzzle ~16cm right of the pawn,
			// crosshair ray ~70cm right. A parallel shot stays 54cm
			// left of the aim point — outside capsule r=40 + half-width
			// 8 — so centred shots used to miss Hover enemies.
			const FVector Spawn(0.0f, 16.0f, 42.0f);
			const FVector AimPoint(900.0f, 70.0f, 55.0f);
			const FVector Dir = ANightmareProjectileActor::ComputeConvergedAimDirection(
				Spawn, FVector(1.0f, 0.0f, 0.0f), AimPoint, true);
			TestTrue(TEXT("bends toward crosshair side"), Dir.Y > 0.0f);
			const float T = static_cast<float>((AimPoint.X - Spawn.X) / Dir.X);
			const FVector AtAimPlane = Spawn + Dir * T;
			TestTrue(TEXT("passes through aim point Y"),
				FMath::IsNearlyEqual(static_cast<float>(AtAimPlane.Y), 70.0f, 0.5f));
			TestTrue(TEXT("passes through aim point Z"),
				FMath::IsNearlyEqual(static_cast<float>(AtAimPlane.Z), 55.0f, 0.5f));
		});

		It("converges at up/down angles onto the crosshair point", [this]()
		{
			// Angled shots: camera pitched +-30deg, muzzle offset
			// right/down from the camera ray. The converged ray must
			// still pass through the aim point on the crosshair ray.
			for (const float PitchDeg : {30.0f, -30.0f})
			{
				const FVector CamDir = FRotator(PitchDeg, 0.0f, 0.0f).Vector();
				const FVector CameraLoc(0.0f, 70.0f, 55.0f);
				const FVector Spawn(60.0f, 16.0f, 42.0f);
				const FVector AimPoint = CameraLoc + CamDir * 1500.0f;
				const FVector Dir = ANightmareProjectileActor::ComputeConvergedAimDirection(
					Spawn, CamDir, AimPoint, true);
				const FVector ToAim = (AimPoint - Spawn).GetSafeNormal();
				TestTrue(TEXT("angled dir equals spawn->aimpoint"),
					FVector::DotProduct(Dir, ToAim) > 0.9999f);
			}
		});

		It("barrel pitch follows aim pitch, clamped", [this]()
		{
			TestEqual(TEXT("level"), UNightmareWeaponComponent::ComputeBarrelPitch(0.0f), 0.0f);
			TestEqual(TEXT("up 30"), UNightmareWeaponComponent::ComputeBarrelPitch(30.0f), 30.0f);
			TestEqual(TEXT("down 30"), UNightmareWeaponComponent::ComputeBarrelPitch(-30.0f), -30.0f);
			TestEqual(TEXT("clamp up"), UNightmareWeaponComponent::ComputeBarrelPitch(80.0f), 38.0f);
			TestEqual(TEXT("clamp down"), UNightmareWeaponComponent::ComputeBarrelPitch(-80.0f), -38.0f);
		});

		It("falls back to camera direction without a usable aim point", [this]()
		{
			const FVector Spawn(0.0f, 16.0f, 42.0f);
			const FVector CamDir(1.0f, 0.0f, 0.0f);
			TestEqual(TEXT("no aim point"),
				ANightmareProjectileActor::ComputeConvergedAimDirection(
					Spawn, CamDir, FVector(900.0f, 70.0f, 55.0f), false),
				CamDir);
			TestEqual(TEXT("point blank"),
				ANightmareProjectileActor::ComputeConvergedAimDirection(
					Spawn, CamDir, Spawn + FVector(30.0f, 20.0f, 0.0f), true),
				CamDir);
			TestEqual(TEXT("aim point behind muzzle plane"),
				ANightmareProjectileActor::ComputeConvergedAimDirection(
					Spawn, CamDir, Spawn + FVector(-100.0f, 300.0f, 0.0f), true),
				CamDir);
		});

		It("sweep radius is twice the half-width, clamped", [this]()
		{
			TestEqual(TEXT("default extents"),
				ANightmareProjectileActor::ComputeSweepRadius(FVector(40.0f, 8.0f, 8.0f)), 16.0f);
			TestEqual(TEXT("thin projectile floor"),
				ANightmareProjectileActor::ComputeSweepRadius(FVector(40.0f, 4.0f, 4.0f)), 14.0f);
			TestEqual(TEXT("fat projectile ceiling"),
				ANightmareProjectileActor::ComputeSweepRadius(FVector(40.0f, 30.0f, 30.0f)), 24.0f);
		});
	});

	Describe("ANightmareProjectileActor flight", [this]()
	{
		It("TickFlight StraightLine moves along direction by Speed times DeltaSeconds", [this]()
		{
			ANightmareProjectileActor* Projectile = NewObject<ANightmareProjectileActor>(GetTransientPackage());
			Projectile->ConfigureProjectile(
				FVector(1.0f, 0.0f, 0.0f),
				1000.0f,
				5.0f,
				ENightmareProjectileTrajectory::StraightLine,
				FVector(40.0f, 4.0f, 4.0f));
			Projectile->SetActorLocation(FVector::ZeroVector);

			const FVector Delta = Projectile->TickFlight(0.25f);
			TestEqual(TEXT("dx"), static_cast<float>(Delta.X), 250.0f);
			TestEqual(TEXT("dy"), static_cast<float>(Delta.Y), 0.0f);
			TestEqual(TEXT("dz"), static_cast<float>(Delta.Z), 0.0f);
		});

		It("TickFlight StraightLine keeps Z when direction is horizontal", [this]()
		{
			ANightmareProjectileActor* Projectile = NewObject<ANightmareProjectileActor>(GetTransientPackage());
			Projectile->ConfigureProjectile(
				FVector(0.707f, 0.707f, 0.0f),
				200.0f,
				5.0f,
				ENightmareProjectileTrajectory::StraightLine,
				FVector(40.0f, 4.0f, 4.0f));
			Projectile->SetActorLocation(FVector(0.0f, 0.0f, 180.0f));

			Projectile->TickFlight(1.0f);
			TestEqual(TEXT("z unchanged"), static_cast<float>(Projectile->GetActorLocation().Z), 180.0f);
		});

		It("tracer visual is a slim core inside a faint halo", [this]()
		{
			// Player half extents 40,8,8: hit box 80x16x16cm.
			const FVector Core =
				ANightmareProjectileActor::ComputeTracerCoreScale(FVector(40.0f, 8.0f, 8.0f));
			const FVector Halo =
				ANightmareProjectileActor::ComputeTracerHaloScale(FVector(40.0f, 8.0f, 8.0f));
			// 100cm cube scale -> cm cross-sections 3.5 core / 8 halo.
			TestTrue(TEXT("core length 80cm"),
				FMath::IsNearlyEqual(static_cast<float>(Core.X) * 100.0f, 80.0f, 0.01f));
			TestTrue(TEXT("core slimmer than hit box"),
				Core.Y * 100.0f < 16.0f && Core.Y > 0.0f);
			TestTrue(TEXT("halo wider than core"), Halo.Y > Core.Y);
			TestTrue(TEXT("halo inside hit box width"), Halo.Y * 100.0f <= 16.0f);
			TestTrue(TEXT("halo shorter than core"), Halo.X < Core.X);
		});

		It("TickFlight returns zero when already consumed", [this]()
		{
			ANightmareProjectileActor* Projectile = NewObject<ANightmareProjectileActor>(GetTransientPackage());
			Projectile->ConfigureProjectile(
				FVector(1.0f, 0.0f, 0.0f),
				500.0f,
				5.0f,
				ENightmareProjectileTrajectory::StraightLine,
				FVector(40.0f, 4.0f, 4.0f));
			Projectile->Consume();
			TestTrue(TEXT("consumed"), Projectile->IsConsumed());
			TestTrue(TEXT("no move"), Projectile->TickFlight(0.5f).IsNearlyZero());
		});
	});
}

#endif
