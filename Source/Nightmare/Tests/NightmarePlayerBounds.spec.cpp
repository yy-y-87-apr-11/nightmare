// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareDevCharacter.h"

BEGIN_DEFINE_SPEC(FNightmarePlayerBoundsSpec,
	"Nightmare.PlayerBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmarePlayerBoundsSpec)

void FNightmarePlayerBoundsSpec::Define()
{
	Describe("player play bounds", [this]()
	{
		It("flags super-jump exits and falls, not inside", [this]()
		{
			// Play rect X[-2700,2700] Y[-1900,2500], ground Z=100.
			TestFalse(TEXT("spawn inside"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(0.0f, -950.0f, 190.0f)));
			TestFalse(TEXT("pressed to wall still inside"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(2636.0f, 0.0f, 190.0f)));
			TestTrue(TEXT("east of fence"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(2950.0f, -950.0f, 190.0f)));
			TestTrue(TEXT("west of fence"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(-2800.0f, 0.0f, 190.0f)));
			TestTrue(TEXT("south of fence"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(0.0f, -2100.0f, 190.0f)));
			TestTrue(TEXT("north of fence"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(0.0f, 2700.0f, 190.0f)));
			TestTrue(TEXT("fell below ground"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(0.0f, -950.0f, -400.0f)));
			TestFalse(TEXT("second floor inside"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(1100.0f, 850.0f, 690.0f)));
			TestFalse(TEXT("high jump arc inside"),
				ANightmareDevCharacter::IsOutsidePlayBounds(FVector(2400.0f, -950.0f, 900.0f)));
		});
		It("prefers last safe ground, falls back to spawn", [this]()
		{
			const FVector Safe(2400.0f, -950.0f, 190.0f);
			const FVector Spawn(0.0f, -950.0f, 220.0f);
			TestTrue(TEXT("safe spot wins"),
				ANightmareDevCharacter::ChooseBoundsRecoveryDestination(Safe, true, Spawn)
					.Equals(Safe));
			TestTrue(TEXT("no record uses spawn"),
				ANightmareDevCharacter::ChooseBoundsRecoveryDestination(
					FVector::ZeroVector, false, Spawn).Equals(Spawn));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
