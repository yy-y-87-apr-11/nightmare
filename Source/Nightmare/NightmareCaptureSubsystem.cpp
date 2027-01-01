// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareCaptureSubsystem.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/DirectionalLight.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "NightmarePickupActor.h"
#include "NightmareWeaponTypes.h"
#include "NightmareProjectileActor.h"
#include "NightmareProjectileTypes.h"
#include "NightmareItemPresentation.h"
#include "NightmareCompanionActor.h"
#include "NightmareStaminaComponent.h"
#include "NightmareWeaponComponent.h"
#include "NightmareDevCharacter.h"
#include "NightmareAmmoComponent.h"
#include "NightmareEnemyActor.h"
#include "NightmareSpectatorPawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/FileHelper.h"
#include "NightmareFlowGameMode.h"
#include "NightmareFlowPlayerController.h"
#include "NightmarePerfSubsystem.h"
#include "NightmareFailPopupWidget.h"
#include "NightmareMultiplayerMenuWidget.h"
#include "NightmarePauseMenuWidget.h"
#include "NightmareMainMenuWidget.h"
#include "NightmareDestructibleCrate.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Engine/PointLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "NightmareItemSpawner.h"
#include "NightmareEnemySpawner.h"
#include "NightmareSceneLayout.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "GameFramework/CharacterMovementComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogNightmareCapture, Log, All);

namespace
{
// Capture-only fog decision variants. Reapplied in TG_PostUpdateWork so
// round tuning cannot overwrite the requested density before the shot.
// Gameplay fog: density 0.50 frozen, extinction 4->6, shallow-red lerp.
void ApplyFogVariant(UWorld* World, bool bLog)
{
	const FString FogVariant = FPlatformMisc::GetEnvironmentVariable(
		TEXT("NIGHTMARE_FOG_VARIANT"));
	if (!World || FogVariant.IsEmpty())
	{
		return;
	}
	const bool bDensityVariant = FogVariant.StartsWith(TEXT("dens"));
	const bool bRed = FogVariant.EndsWith(TEXT("red"));
	float Density = 0.50f;
	if (FogVariant == TEXT("dens045red") || FogVariant == TEXT("dens045nored"))
	{
		Density = 0.45f;
	}
	else if (FogVariant == TEXT("dens040red"))
	{
		Density = 0.40f;
	}
	else if (FogVariant == TEXT("dens035red")) { Density = 0.35f; }
	else if (FogVariant == TEXT("dens030red")) { Density = 0.30f; }
	else if (FogVariant == TEXT("dens025red")) { Density = 0.25f; }
	if (FogVariant.StartsWith(TEXT("gameplay")))
	{
		// Proof shots through the real gameplay path: pin round clock,
		// FlowGameMode applies extinction/red/density itself.
		if (ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(World->GetAuthGameMode()))
		{
			FlowGM->DebugSetRoundElapsedAndApplyVisuals(
				FogVariant == TEXT("gameplay240") ? 240.0f : 0.0f);
		}
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		UExponentialHeightFogComponent* Fog = It->GetComponent();
		if (!Fog)
		{
			continue;
		}
		if (bDensityVariant)
		{
			Fog->SetFogDensity(Density);
			Fog->SetStartDistance(250.0f);
			const bool bDarker = Density <= 0.35f;
			Fog->SetFogInscatteringColor(bRed
				? (bDarker ? FLinearColor(0.30f, 0.24f, 0.28f)
					: FLinearColor(0.40f, 0.34f, 0.38f))
				: FLinearColor(0.34f, 0.40f, 0.46f));
			for (TActorIterator<ADirectionalLight> LIt(World); LIt; ++LIt)
			{
				if (ULightComponent* Moon = LIt->GetLightComponent())
				{
					Moon->SetLightColor(bRed
						? FLinearColor(0.72f, 0.62f, 0.78f)
						: FLinearColor(0.62f, 0.72f, 0.95f));
				}
			}
		}
		else if (FogVariant == TEXT("fogA")) { Fog->SetStartDistance(250.0f); }
		else if (FogVariant == TEXT("fogB")) { Fog->SetStartDistance(200.0f); }
		else if (FogVariant == TEXT("fogC") || FogVariant == TEXT("fogD"))
		{
			Fog->SetStartDistance(FogVariant == TEXT("fogC") ? 200.0f : 225.0f);
			Fog->SetFogInscatteringColor(FLinearColor(0.40f, 0.34f, 0.38f));
			for (TActorIterator<ADirectionalLight> LIt(World); LIt; ++LIt)
			{
				if (ULightComponent* Moon = LIt->GetLightComponent())
				{
					Moon->SetLightColor(FLinearColor(0.72f, 0.62f, 0.78f));
				}
			}
		}
		else if (FogVariant.StartsWith(TEXT("dir")))
		{
			// Direction test at fixed density 0.35: isolate inscattering,
			// height falloff, shallow red, and color grading.
			Fog->SetFogDensity(0.35f);
			Fog->SetStartDistance(250.0f);
			Fog->SetFogInscatteringColor(FLinearColor(0.34f, 0.40f, 0.46f));
			Fog->SetFogHeightFalloff(0.0035f);
			FLinearColor MoonColor(0.62f, 0.72f, 0.95f);
			if (FogVariant == TEXT("dirB"))
			{
				Fog->SetFogInscatteringColor(FLinearColor(0.16f, 0.20f, 0.26f));
			}
			else if (FogVariant == TEXT("dirC"))
			{
				Fog->SetFogHeightFalloff(0.015f);
			}
			else if (FogVariant == TEXT("dirD"))
			{
				Fog->SetFogInscatteringColor(FLinearColor(0.24f, 0.16f, 0.20f));
				Fog->SetFogHeightFalloff(0.015f);
				MoonColor = FLinearColor(0.78f, 0.60f, 0.68f);
			}
			for (TActorIterator<ADirectionalLight> LIt(World); LIt; ++LIt)
			{
				if (ULightComponent* Moon = LIt->GetLightComponent())
				{
					Moon->SetLightColor(MoonColor);
				}
			}
			if (FogVariant == TEXT("dirE"))
			{
				for (TActorIterator<APostProcessVolume> PPIt(World); PPIt; ++PPIt)
				{
					FPostProcessSettings& S = PPIt->Settings;
					S.bOverride_ColorContrast = true;
					S.ColorContrast = FVector4(1.28f, 1.24f, 1.18f, 1.0f);
					S.bOverride_ColorSaturation = true;
					S.ColorSaturation = FVector4(0.78f, 0.82f, 0.72f, 1.0f);
					S.bOverride_ColorGamma = true;
					S.ColorGamma = FVector4(0.92f, 0.96f, 0.90f, 1.0f);
				}
			}
		}
		else if (FogVariant.StartsWith(TEXT("ext")))
		{
			// Isolated VolumetricFogExtinctionScale comparison. Every
			// other value is pinned to the current gameplay baseline:
			// density 0.50, StartDistance 250, inscattering
			// (0.34,0.40,0.46), height falloff 0.0035, max opacity 1,
			// cutoff 0, volumetric fog enabled. Only extinction varies.
			float Extinction = 4.0f;
			if (FogVariant == TEXT("ext1")) { Extinction = 1.0f; }
			else if (FogVariant == TEXT("ext4")) { Extinction = 4.0f; }
			else if (FogVariant == TEXT("ext8")) { Extinction = 8.0f; }
			else if (FogVariant == TEXT("ext16")) { Extinction = 16.0f; }
			Fog->SetFogDensity(0.50f);
			Fog->SetStartDistance(250.0f);
			Fog->SetFogInscatteringColor(FLinearColor(0.34f, 0.40f, 0.46f));
			Fog->SetFogHeightFalloff(0.0035f);
			Fog->SetFogMaxOpacity(1.0f);
			Fog->FogCutoffDistance = 0.0f;
			Fog->bEnableVolumetricFog = true;
			Fog->VolumetricFogExtinctionScale = Extinction;
		}
		else if (FogVariant == TEXT("start0")) { Fog->SetStartDistance(0.0f); }
		else if (FogVariant == TEXT("density035")) { Fog->SetFogDensity(0.35f); }
		else if (FogVariant == TEXT("inscat")) { Fog->SetFogInscatteringColor(FLinearColor(0.20f, 0.26f, 0.34f)); }
		else if (FogVariant == TEXT("height")) { Fog->SetFogHeightFalloff(0.008f); }
		else if (FogVariant == TEXT("phase")) { Fog->SetFogDensity(0.38f); Fog->SetStartDistance(100.0f); Fog->VolumetricFogExtinctionScale = 6.0f; }
		Fog->MarkRenderStateDirty();
		if (bLog)
		{
			UE_LOG(LogNightmareCapture, Display,
				TEXT("FOGVARIANT %s density=%.3f start=%.0f falloff=%.4f inscat=(%.2f,%.2f,%.2f) volumetric=%d extinction=%.3f maxOpacity=%.3f cutoff=%.0f"),
				*FogVariant, Fog->FogDensity, Fog->StartDistance, Fog->FogHeightFalloff,
				Fog->FogInscatteringLuminance.R, Fog->FogInscatteringLuminance.G, Fog->FogInscatteringLuminance.B,
				Fog->bEnableVolumetricFog ? 1 : 0, Fog->VolumetricFogExtinctionScale,
				Fog->FogMaxOpacity, Fog->FogCutoffDistance);
		}
	}
}
}

void UNightmareCaptureSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bActive = FParse::Param(FCommandLine::Get(), TEXT("NightmareCapture"));
	bPickupRow = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PICKUPS")) == TEXT("1");
	bBulletShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_BULLET")) == TEXT("1");
	bHoverHitShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_HOVERHIT")) == TEXT("1");
	bWeaponModesShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_WEAPON_MODES")) == TEXT("1");
	bAnimRow = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_ANIM")) == TEXT("1");
	bDebuffRow = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_DEBUFF_ENEMY")) == TEXT("1");
	if (bDebuffRow) { bAnimRow = true; }
	bCompanionRow = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_COMPANIONS")) == TEXT("1");
	bRecoveryShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_COMPANION_RECOVERY")) == TEXT("1");
	bPlayerRecoveryShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PLAYER_RECOVERY")) == TEXT("1");
	bWeaponRow = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_WEAPON")) == TEXT("1");
	if (bWeaponRow) { bAnimRow = true; }
	GaspCaptureMode = FCString::Atoi(*FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_GASP")));
	if (GaspCaptureMode > 0) { bAnimRow = true; }
	bNoFog = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOFOG")) == TEXT("1");
	bHudShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_HUD")) == TEXT("1");
	bSpectatorShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_SPECTATOR")) == TEXT("1");
	bPossessShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_POSSESS")) == TEXT("1");
	bGrabFeedbackShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_GRAB_FEEDBACK")) == TEXT("1");
	if (bGrabFeedbackShot) { bPossessShot = true; }
	bPossessEnemyShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_POSSESS_ENEMY")) == TEXT("1");
	if (bPossessEnemyShot) { bPossessShot = true; }
	bPunchFeedbackShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PUNCH_FEEDBACK")) == TEXT("1");
	bDeathFallShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_DEATHFALL")) == TEXT("1");
	bGrenadeShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_GRENADE")) == TEXT("1");
	bSpecialShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_SPECIAL")) == TEXT("1");
	if (bPunchFeedbackShot) { bSpectatorShot = true; }
	if (bPossessShot) { bSpectatorShot = true; }
	if (bSpectatorShot) { bHudShot = true; }
	bMenuShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_MENU")) == TEXT("1");
	bSettlementShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_SETTLEMENT")) == TEXT("1");
	bFogView = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_FOGVIEW")) == TEXT("1");
	bPlayerView = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PLAYERVIEW")) == TEXT("1");
	bFirstPersonView = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_FIRSTPERSON")) == TEXT("1");
	bLabelView = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_LABELVIEW")) == TEXT("1");
	bDispersed = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_DISPERSED")) == TEXT("1");
	bStrafeShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_STRAFE")) == TEXT("1");
	bPerfShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PERF")) == TEXT("1");
	bPerfSettlement = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PERF_SETTLEMENT")) == TEXT("1");
	bCrateShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_CRATES")) == TEXT("1");
	bCoffinBreakShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_COFFIN_BREAK")) == TEXT("1");
	bFurnitureBreakShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_FURNITURE_BREAK")) == TEXT("1");
	bPropShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PROPS")) == TEXT("1");
	const FString RollOffsetText = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_ROLL_OFFSET"));
	if (!RollOffsetText.IsEmpty())
	{
		RollCaptureOffset = FMath::Clamp(FCString::Atof(*RollOffsetText), 0.05f, 0.64f);
	}
	const FString DelayText = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_DELAY"));
	if (!DelayText.IsEmpty())
	{
		CaptureDelay = FMath::Max(1.0f, FCString::Atof(*DelayText));
	}
	if (!bActive)
	{
		return;
	}

	CapturePath = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PATH"));
	if (CapturePath.IsEmpty())
	{
		CapturePath = FPaths::ProjectSavedDir() / TEXT("LoopEngineering/capture.png");
	}

	const FString LocText = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_LOC"));
	if (!LocText.IsEmpty())
	{
		TArray<FString> Parts;
		LocText.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() == 3)
		{
			CaptureLocation = FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
		}
	}

	const FString RotText = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_ROT"));
	if (!RotText.IsEmpty())
	{
		TArray<FString> Parts;
		RotText.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() == 3)
		{
			CaptureRotation = FRotator(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
		}
	}

	UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE BEGIN path=%s loc=%s rot=%s"),
		*CapturePath, *CaptureLocation.ToString(), *CaptureRotation.ToString());
}

TStatId UNightmareCaptureSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNightmareCaptureSubsystem, STATGROUP_Tickables);
}



// Temporary verification lighting (user suggestion 2026-12-26):
// spawned only inside -NightmareCapture runs, destroyed right
// after the shot, never present in gameplay/PIE. Captures using
// it must be labelled capture-lit, not gameplay lighting.
static APointLight* SpawnCaptureOnlyLight(UWorld* World, const FVector& At)
{
	APointLight* Light = World->SpawnActor<APointLight>(
		At + FVector(0.0f, 0.0f, 260.0f), FRotator::ZeroRotator);
	if (Light)
	{
		Light->Tags.Add(TEXT("CaptureOnlyLight"));
		UPointLightComponent* C = Light->FindComponentByClass<UPointLightComponent>();
		C->SetMobility(EComponentMobility::Movable);
		C->SetIntensity(30000.0f);
		C->SetAttenuationRadius(1800.0f);
		C->SetCastShadows(false);
		UE_LOG(LogNightmareCapture, Display,
			TEXT("CAPTURELIGHT temporary capture-only light at %s (removed after shot, not gameplay)"),
			*At.ToCompactString());
	}
	return Light;
}

void UNightmareCaptureSubsystem::CaptureSceneToFile(const FString& Path)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>(this);
	RenderTarget->RenderTargetFormat = RTF_RGBA8;
	RenderTarget->InitAutoFormat(1280, 720);
	RenderTarget->UpdateResourceImmediate(true);
	ASceneCapture2D* CaptureActor = World->SpawnActor<ASceneCapture2D>(
		ASceneCapture2D::StaticClass(), CaptureLocation, CaptureRotation);
	if (!CaptureActor)
	{
		return;
	}
	USceneCaptureComponent2D* CaptureComp = CaptureActor->GetCaptureComponent2D();
	CaptureComp->TextureTarget = RenderTarget;
	CaptureComp->CaptureSource = SCS_FinalColorLDR;
	CaptureComp->ShowFlags.SetFog(false);
	CaptureComp->bCaptureEveryFrame = false;
	CaptureComp->bCaptureOnMovement = false;
	CaptureComp->PostProcessBlendWeight = 1.0f;
	CaptureComp->PostProcessSettings.bOverride_AutoExposureMethod = true;
	CaptureComp->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	CaptureComp->PostProcessSettings.bOverride_AutoExposureBias = true;
	CaptureComp->PostProcessSettings.AutoExposureBias = 2.8f;
	CaptureComp->PostProcessSettings.bOverride_VignetteIntensity = true;
	CaptureComp->PostProcessSettings.VignetteIntensity = 0.0f;
	CaptureComp->PostProcessSettings.bOverride_FilmGrainIntensity = true;
	CaptureComp->PostProcessSettings.FilmGrainIntensity = 0.0f;
	APointLight* ShotLight = nullptr;
	if (FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOLIGHT")) != TEXT("1"))
	{
		ShotLight = SpawnCaptureOnlyLight(World, CaptureLocation);
	}
	CaptureComp->CaptureScene();
	if (ShotLight) { ShotLight->Destroy(); }
	UKismetRenderingLibrary::ExportRenderTarget(World, RenderTarget,
		FPaths::GetPath(Path), FPaths::GetCleanFilename(Path));
	CaptureActor->Destroy();
	UE_LOG(LogNightmareCapture, Display, TEXT("CRATECAP shot %s"), *Path);
}

void UNightmareCaptureSubsystem::Tick(float DeltaTime)
{
	if (!bActive || (bCaptured && !bHudShotRequested))
	{
		return;
	}
	Elapsed += DeltaTime;
	// Spawn capture-only light early so lighting updates before
	// the shot; destroyed with the capture run, never gameplay.
	// NIGHTMARE_CAPTURE_NOLIGHT=1 skips it for honest gameplay-
	// lighting verification frames (labelled gameplay, not
	// capture-lit).
	static APointLight* EarlyCaptureLight = nullptr;
	static bool bCaptureLightDecided = false;
	if (!bCaptureLightDecided && GetWorld())
	{
		bCaptureLightDecided = true;
		if (FPlatformMisc::GetEnvironmentVariable(
				TEXT("NIGHTMARE_CAPTURE_NOLIGHT")) == TEXT("1"))
		{
			UE_LOG(LogNightmareCapture, Display,
				TEXT("CAPTURELIGHT disabled (gameplay lighting frame)"));
		}
		else
		{
			EarlyCaptureLight = SpawnCaptureOnlyLight(GetWorld(), CaptureLocation);
		}
	}
	if (bBulletShot && !bBulletRowSpawned && Elapsed >= 0.5f && GetWorld())
	{
		bBulletRowSpawned = true;
		// Frozen tracer row over the lot pad (top Z=100): side
		// profile from the south capture camera, plus one diagonal.
		// Tick disabled so lifetime/flight cannot consume them
		// before the shot; glow material applies in BeginPlay.
		int32 Spawned = 0;
		auto SpawnTracer = [&](const FVector& At, const FVector& Dir)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ANightmareProjectileActor* P = GetWorld()->SpawnActor<ANightmareProjectileActor>(
				ANightmareProjectileActor::StaticClass(), At, Dir.Rotation(), Params))
			{
				P->ConfigureProjectile(Dir, 0.0f, 50.0f,
					ENightmareProjectileTrajectory::StraightLine,
					FVector(40.0f, 8.0f, 8.0f));
				P->SetActorTickEnabled(false);
				++Spawned;
			}
		};
		for (int32 I = 0; I < 5; ++I)
		{
			SpawnTracer(FVector(100.0f + I * 150.0f, -880.0f, 230.0f),
				FVector(1.0f, 0.0f, 0.0f));
		}
		SpawnTracer(FVector(400.0f, -880.0f, 330.0f),
			FVector(1.0f, 0.35f, 0.18f).GetSafeNormal());
		UE_LOG(LogNightmareCapture, Display,
			TEXT("BULLETCAP tracers=%d row y=-880 z=230"), Spawned);
	}

	if (bHoverHitShot && !bHoverHitSpawned && Elapsed >= 0.5f && GetWorld())
	{
		bHoverHitSpawned = true;
		// Side profile: prone Hover body over a ground debuff pickup,
		// frozen tracer through the trailing legs (outside the old
		// vertical capsule, inside the new horizontal hit capsule).
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmareEnemyActor* Hover = GetWorld()->SpawnActor<ANightmareEnemyActor>(
			ANightmareEnemyActor::StaticClass(),
			FVector(400.0f, -880.0f, 260.0f), FRotator::ZeroRotator, Params);
		if (Hover)
		{
			Hover->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
			Hover->SetActorLocation(FVector(400.0f, -880.0f, 260.0f));
			Hover->SetGameplayFrozen(true);
		}
		if (ANightmarePickupActor* Pickup = GetWorld()->SpawnActor<ANightmarePickupActor>(
				ANightmarePickupActor::StaticClass(),
				FVector(400.0f, -880.0f, 190.0f), FRotator::ZeroRotator, Params))
		{
			FNightmareItemDef Def;
			Def.ItemId = TEXT("CaptureDebuff");
			Def.DisplayName = TEXT("Debuff");
			Def.MaxUses = 1;
			Def.EffectType = ENightmareItemEffectType::Stamina;
			Def.InteractMode = ENightmareItemInteractMode::HoldToUse;
			Def.StaminaDeltaOnUse = -20.0f;
			Pickup->SetItemDef(Def);
			Pickup->SetGameplayFrozen(true);
		}
		if (ANightmareProjectileActor* P = GetWorld()->SpawnActor<ANightmareProjectileActor>(
				ANightmareProjectileActor::StaticClass(),
				FVector(500.0f, -925.0f, 254.0f), FRotator::ZeroRotator, Params))
		{
			P->ConfigureProjectile(FVector(1.0f, 0.0f, 0.0f), 0.0f, 50.0f,
				ENightmareProjectileTrajectory::StraightLine,
				FVector(40.0f, 8.0f, 8.0f));
			P->SetActorTickEnabled(false);
		}
		UE_LOG(LogNightmareCapture, Display,
			TEXT("HOVERHITCAP capsule=%d eatGateCruise=%d eatGateDescended=%d"),
			Hover && Hover->IsHoverHitCapsuleEnabled() ? 1 : 0,
			ANightmareEnemyActor::IsPickupEatHeightCompatible(260.0f, 190.0f) ? 1 : 0,
			ANightmareEnemyActor::IsPickupEatHeightCompatible(210.0f, 190.0f) ? 1 : 0);
	}

	if (bSpecialShot && GetWorld())
	{
		UWorld* World = GetWorld();
		ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(World->GetAuthGameMode());
		APlayerController* PC = World->GetFirstPlayerController();
		auto ShotPath = [this](const TCHAR* Suffix)
		{
			FString Path = CapturePath;
			if (Path.EndsWith(TEXT(".png"))) { Path.LeftChopInline(4); }
			return Path + Suffix + TEXT(".png");
		};
		if (SpecialStage == 0 && Elapsed >= 1.0f && FlowGM && PC)
		{
			FlowGM->SetCompanionCount(0);
			FlowGM->StartGameplay(PC);
			SpecialStage = 1; SpecialStageAt = Elapsed; return;
		}
		if (SpecialStage == 1 && Elapsed >= SpecialStageAt + 5.2f)
		{
			ANightmareDevCharacter* Player = PC ? Cast<ANightmareDevCharacter>(PC->GetPawn()) : nullptr;
			if (Player) { Player->SetActorLocation(FVector(0.0f, -1500.0f, 220.0f)); }
			for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It) { It->SetGameplayFrozen(true); It->SetActorHiddenInGame(true); }
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmareEnemyActor* Basic = World->SpawnActor<ANightmareEnemyActor>(
				ANightmareEnemyActor::StaticClass(), FVector(-350.0f,-1050.0f,220.0f), FRotator(0,-90,0), Params);
			if (Basic) { Basic->SetArchetype(ENightmareEnemyArchetype::Basic); Basic->SetLocomotionType(ENightmareEnemyLocomotionType::Walk); Basic->SetGameplayFrozen(true); }
			ANightmareEnemyActor* Special = World->SpawnActor<ANightmareEnemyActor>(
				ANightmareEnemyActor::StaticClass(), FVector(300.0f,-1180.0f,220.0f), FRotator(0,-90,0), Params);
			if (Special && Player)
			{
				Special->SetArchetype(ENightmareEnemyArchetype::Special);
				Special->ForceSpecialGrabForTest(Player);
				Special->Tick(0.1f);
			}
			if (PC) { PC->SetControlRotation(FRotator(-8.0f, 90.0f, 0.0f)); }
			UE_LOG(LogNightmareCapture, Display, TEXT("SPECIALCAP drag basic=%d special=%d"),
				Basic?1:0, Special && Special->IsSpecialDragging()?1:0);
			SpecialStage = 2; SpecialStageAt = Elapsed; return;
		}
		if (SpecialStage == 2 && Elapsed >= SpecialStageAt + 1.2f)
		{
			FScreenshotRequest::RequestScreenshot(ShotPath(TEXT("_1_drag")), true, false);
			SpecialStage = 3; SpecialStageAt = Elapsed; return;
		}
		if (SpecialStage == 3 && Elapsed >= SpecialStageAt + 0.8f)
		{
			for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
			{
				if (It->IsSpecial())
				{
					It->SetActorLocation(FVector(200.0f,-750.0f,400.0f));
					It->SetActorRotation(FRotator(-25.0f,-90.0f,0.0f));
				}
			}
			UE_LOG(LogNightmareCapture, Display, TEXT("SPECIALCAP leap pose"));
			SpecialStage = 4; SpecialStageAt = Elapsed; return;
		}
		if (SpecialStage == 4 && Elapsed >= SpecialStageAt + 0.8f)
		{
			FScreenshotRequest::RequestScreenshot(ShotPath(TEXT("_2_leap")), true, false);
			SpecialStage = 5; SpecialStageAt = Elapsed; return;
		}
		if (SpecialStage == 5 && Elapsed >= SpecialStageAt + 0.8f)
		{
			bCaptured = true;
			UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
			return;
		}
	}
	if (bGrenadeShot && GetWorld())
	{
		UWorld* World = GetWorld();
		ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(World->GetAuthGameMode());
		APlayerController* PC = World->GetFirstPlayerController();
		auto ShotPath = [this](const TCHAR* Suffix)
		{
			FString Path = CapturePath;
			if (Path.EndsWith(TEXT(".png"))) { Path.LeftChopInline(4); }
			return Path + Suffix + TEXT(".png");
		};
		if (GrenadeStage == 0 && Elapsed >= 1.0f && FlowGM && PC)
		{
			FlowGM->SetCompanionCount(1);
			FlowGM->StartGameplay(PC);
			GrenadeStage = 1;
			GrenadeStageAt = Elapsed;
			return;
		}
		if (GrenadeStage == 1 && Elapsed >= GrenadeStageAt + 5.2f)
		{
			ANightmareDevCharacter* Player = PC
				? Cast<ANightmareDevCharacter>(PC->GetPawn()) : nullptr;
			if (Player)
			{
				Player->SetActorLocation(FVector(0.0f, -1950.0f, 220.0f));
			}
			for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
			{
				It->SetActorLocation(FVector(-320.0f, -1900.0f, 220.0f));
				It->SetGameplayFrozen(true);
			}
			// Enemy cluster on the lot pad north of the player.
			int32 Cluster = 0;
			for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
			{
				It->SetActorLocation(FVector(-180.0f + Cluster * 180.0f, -1100.0f,
					It->GetActorLocation().Z));
				It->SetGameplayFrozen(true);
				++Cluster;
			}
			if (PC) { PC->SetControlRotation(FRotator(-6.0f, 90.0f, 0.0f)); }
			UE_LOG(LogNightmareCapture, Display,
				TEXT("GRENADECAP hud stock=%d cluster=%d"),
				Player && Player->GetAmmo()
					? Player->GetAmmo()->GetGrenadesRemaining() : -1, Cluster);
			FScreenshotRequest::RequestScreenshot(ShotPath(TEXT("_1_hud")), true, false);
			GrenadeStage = 2;
			GrenadeStageAt = Elapsed;
			return;
		}
		if (GrenadeStage == 2 && Elapsed >= GrenadeStageAt + 0.6f)
		{
			if (ANightmareDevCharacter* Player = PC
					? Cast<ANightmareDevCharacter>(PC->GetPawn()) : nullptr)
			{
				Player->TryThrowGrenade();
			}
			GrenadeStage = 3;
			GrenadeStageAt = Elapsed;
			return;
		}
		if (GrenadeStage == 3 && Elapsed >= GrenadeStageAt + 2.08f)
		{
			UE_LOG(LogNightmareCapture, Display, TEXT("GRENADECAP blast"));
			FScreenshotRequest::RequestScreenshot(ShotPath(TEXT("_2_blast")), true, false);
			GrenadeStage = 4;
			GrenadeStageAt = Elapsed;
			return;
		}
		if (GrenadeStage == 4 && Elapsed >= GrenadeStageAt + 1.2f)
		{
			UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);
			bActive = false;
			UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
		}
		return;
	}
	if (bWeaponModesShot && !bWeaponModesSpawned && Elapsed >= 0.5f && GetWorld())
	{
		bWeaponModesSpawned = true;
		// Three frozen tracer rows (capture-only, tick disabled):
		// shotgun cone of 8, burst 3 spaced, auto stream of 10,
		// plus the three chest weapon pickups with world labels.
		int32 Spawned = 0;
		auto SpawnTracer = [&](const FVector& At, const FVector& Dir)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ANightmareProjectileActor* P = GetWorld()->SpawnActor<ANightmareProjectileActor>(
				ANightmareProjectileActor::StaticClass(), At, Dir.Rotation(), Params))
			{
				P->ConfigureProjectile(Dir, 0.0f, 50.0f,
					ENightmareProjectileTrajectory::StraightLine,
					FVector(40.0f, 8.0f, 8.0f));
				P->SetActorTickEnabled(false);
				++Spawned;
			}
		};
		const FVector Origin(0.0f, -880.0f, 0.0f);
		for (int32 I = 0; I < 8; ++I) // shotgun cone, top row
		{
			const FVector Dir = NightmareWeapon::ApplySpread(
				FVector(1, 0, 0), 4.5f, 42, I);
			SpawnTracer(Origin + FVector(150.0f, 0, 430.0f) + Dir * 420.0f, Dir);
		}
		for (int32 I = 0; I < 3; ++I) // burst, middle row
		{
			SpawnTracer(Origin + FVector(250.0f + I * 220.0f, 0, 320.0f),
				FVector(1, 0, 0));
		}
		for (int32 I = 0; I < 10; ++I) // auto stream, bottom row
		{
			SpawnTracer(Origin + FVector(80.0f + I * 85.0f, 0, 215.0f),
				FVector(1, 0, 0));
		}
		const ENightmareWeaponMode Modes[3] = {
			ENightmareWeaponMode::Shotgun, ENightmareWeaponMode::Burst,
			ENightmareWeaponMode::Auto };
		for (int32 I = 0; I < 3; ++I)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride =
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ANightmarePickupActor* Pickup = GetWorld()->SpawnActor<ANightmarePickupActor>(
				ANightmarePickupActor::StaticClass(),
				Origin + FVector(180.0f + I * 260.0f, 60.0f, 150.0f),
				FRotator::ZeroRotator, Params))
			{
				Pickup->SetWeaponMode(Modes[I]);
			}
		}
		UE_LOG(LogNightmareCapture, Display,
			TEXT("WEAPONMODESCAP tracers=%d pickups=3"), Spawned);
	}
	if (bDeathFallShot && GetWorld())
	{
		UWorld* World = GetWorld();
		ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(World->GetAuthGameMode());
		APlayerController* PC = World->GetFirstPlayerController();
		auto ShotPath = [this](const TCHAR* Suffix)
		{
			FString Path = CapturePath;
			if (Path.EndsWith(TEXT(".png"))) { Path.LeftChopInline(4); }
			return Path + Suffix + TEXT(".png");
		};
		auto LogStage = [this, PC](const TCHAR* Stage)
		{
			ANightmareDevCharacter* Body = PC
				? Cast<ANightmareDevCharacter>(PC->GetPawn()) : nullptr;
			UE_LOG(LogNightmareCapture, Display,
				TEXT("DEATHFALLCAP stage=%s pawn=%s dying=%d clip=%s arm=%.0f pitch=%.1f"),
				Stage, PC && PC->GetPawn() ? *PC->GetPawn()->GetClass()->GetName() : TEXT("<none>"),
				Body && Body->IsDying() ? 1 : 0,
				Body ? *Body->GetCurrentAnimName() : TEXT("<none>"),
				Body && Body->GetCameraBoom() ? Body->GetCameraBoom()->TargetArmLength : -1.0f,
				PC ? PC->GetControlRotation().Pitch : 0.0f);
		};
		if (DeathFallStage == 0 && Elapsed >= 1.0f && FlowGM && PC)
		{
			FlowGM->SetCompanionCount(1);
			FlowGM->StartGameplay(PC);
			DeathFallStage = 1;
			DeathFallStageAt = Elapsed;
			return;
		}
		// Wait out the 4.5s round-start announcement so the
		// sequence frames judge the fall, not the title card.
		if (DeathFallStage == 1 && Elapsed >= DeathFallStageAt + 5.2f)
		{
			// Freeze the world around the subject: companion
			// alive (observer destination), enemies far away.
			ANightmareDevCharacter* Player = PC
				? Cast<ANightmareDevCharacter>(PC->GetPawn()) : nullptr;
			for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It)
			{
				if (UNightmareStaminaComponent* Stamina = It->GetStamina())
				{
					Stamina->SetStaminaDrainPerSecond(0.0f);
					Stamina->ResetStamina();
				}
				if (Player)
				{
					const FVector PL = Player->GetActorLocation();
					It->SetActorLocation(FVector(PL.X + 320.0f, PL.Y + 260.0f, PL.Z));
				}
				It->SetGameplayFrozen(true);
			}
			for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
			{
				It->SetGameplayFrozen(true);
				It->SetActorLocation(FVector(-2500.0f, -1700.0f, It->GetActorLocation().Z));
			}
			if (PC) { PC->SetControlRotation(FRotator(-8.0f, 90.0f, 0.0f)); }
			LogStage(TEXT("before"));
			FScreenshotRequest::RequestScreenshot(ShotPath(TEXT("_1_before")), true, false);
			DeathFallStage = 2;
			DeathFallStageAt = Elapsed;
			return;
		}
		if (DeathFallStage == 2 && Elapsed >= DeathFallStageAt + 0.6f)
		{
			if (ANightmareDevCharacter* Player = PC
				? Cast<ANightmareDevCharacter>(PC->GetPawn()) : nullptr)
			{
				if (UNightmareStaminaComponent* Stamina = Player->GetNightmareStamina())
				{
					Stamina->ApplyDelta(-10000.0f);
				}
			}
			LogStage(TEXT("killed"));
			DeathFallStage = 3;
			DeathFallStageAt = Elapsed;
			return;
		}
		if (DeathFallStage == 3 && Elapsed >= DeathFallStageAt + 1.1f)
		{
			LogStage(TEXT("falling"));
			FScreenshotRequest::RequestScreenshot(ShotPath(TEXT("_2_falling")), true, false);
			DeathFallStage = 4;
			return;
		}
		if (DeathFallStage == 4 && Elapsed >= DeathFallStageAt + 2.55f)
		{
			LogStage(TEXT("pullback"));
			FScreenshotRequest::RequestScreenshot(ShotPath(TEXT("_3_pullback")), true, false);
			DeathFallStage = 5;
			return;
		}
		if (DeathFallStage == 5 && Elapsed >= DeathFallStageAt + 3.7f)
		{
			LogStage(TEXT("observer"));
			FScreenshotRequest::RequestScreenshot(ShotPath(TEXT("_4_observer")), true, false);
			DeathFallStage = 6;
			DeathFallStageAt = Elapsed;
			return;
		}
		if (DeathFallStage == 6 && Elapsed >= DeathFallStageAt + 1.2f)
		{
			UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);
			bActive = false;
			UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
		}
		return;
	}
	if (bPropShot && GetWorld())
	{
		struct FPropTarget { const TCHAR* Name; const TCHAR* Tag; FVector Near; FVector Cam; FRotator Rot; FVector Shove; };
		static const FPropTarget Targets[] = {
			{TEXT("crate"), TEXT("PilotCrate"), FVector(940,-1030,100), FVector(940,-1370,380), FRotator(-22,90,0), FVector(1,0,0)},
			{TEXT("barrel"), TEXT("PilotBarrel"), FVector(1220,-1030,100), FVector(1220,-1370,380), FRotator(-22,90,0), FVector(1,0,0)},
			{TEXT("cart"), TEXT("CartProp"), FVector(700,-550,100), FVector(700,-1080,480), FRotator(-24,90,0), FVector(1,0,0)},
			{TEXT("coffin_lying"), TEXT("CoffinProp"), FVector(-1750,1850,100), FVector(-1320,1850,460), FRotator(-30,180,0), FVector(1,0,0)},
			{TEXT("coffin_upright"), TEXT("CoffinProp"), FVector(-1935,2075,100), FVector(-1520,2075,420), FRotator(-20,180,0), FVector(1,0,0)},
			{TEXT("chest"), TEXT("ChestProp"), FVector(1215,868,600), FVector(1215,470,860), FRotator(-32,90,0), FVector(0,-1,0)},
			{TEXT("piano"), TEXT(""), FVector(-1350,980,220), FVector(-700,980,500), FRotator(-24,180,0), FVector::ZeroVector},
		};
		const int32 NumTargets = UE_ARRAY_COUNT(Targets);
		auto PropPath = [this](const FString& Suffix) {
			FString Path = CapturePath; Path.RemoveFromEnd(TEXT(".png"));
			return Path + Suffix + TEXT(".png");
		};
		auto FindTarget = [this](const FPropTarget& T) -> ANightmareDestructibleCrate* {
			ANightmareDestructibleCrate* Best = nullptr; float BestD = MAX_FLT;
			for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
			{
				if (!It->ActorHasTag(FName(T.Tag))) { continue; }
				const float D = FVector::Dist(It->GetActorLocation(), T.Near);
				if (D < BestD) { BestD = D; Best = *It; }
			}
			return Best;
		};
		if (bWalkActive)
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				if (APawn* Pawn = PC->GetPawn())
				{
					Pawn->AddMovementInput(WalkDir, 1.0f);
				}
			}
		}
		if (Elapsed >= CaptureDelay && Elapsed >= PropStageAt)
		{
			if (!bPropLightReady
				&& FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOLIGHT")) != TEXT("1"))
			{
				// Spawn verification light a beat before the shot
				// so lighting actually updates (same-frame light
				// rendered dark, 2026-12-26).
				if (PropStage < NumTargets * 2)
				{
					CaptureLocation = Targets[PropStage / 2].Cam;
				}
				SpawnCaptureOnlyLight(GetWorld(), CaptureLocation);
				bPropLightReady = true;
				PropStageAt = Elapsed + 0.5f;
				return;
			}
			bPropLightReady = false;
			if (PropStage < NumTargets * 2)
			{
				const FPropTarget& T = Targets[PropStage / 2];
				CaptureLocation = T.Cam; CaptureRotation = T.Rot;
				ANightmareDestructibleCrate* Target =
					FCString::Strlen(T.Tag) ? FindTarget(T) : nullptr;
				if ((PropStage % 2) == 0)
				{
					PropStartLoc = Target ? Target->GetActorLocation() : T.Near;
					UE_LOG(LogNightmareCapture, Display,
						TEXT("PROPCAP %s before at %s mass=%.0f"),
						T.Name, *PropStartLoc.ToCompactString(),
						Target ? Target->GetMassKg() : 0.0f);
					CaptureSceneToFile(PropPath(FString::Printf(TEXT("_%s_1_before"), T.Name)));
					if (Target && !T.Shove.IsNearlyZero())
					{
						Target->ApplyPlayerShove(T.Shove);
					}
					PropStageAt = Elapsed + 1.6f;
				}
				else
				{
					const FVector Now = Target ? Target->GetActorLocation() : T.Near;
					UE_LOG(LogNightmareCapture, Display,
						TEXT("PROPCAP %s after at %s displacement=%.0fcm"),
						T.Name, *Now.ToCompactString(),
						FVector::Dist2D(Now, PropStartLoc));
					CaptureSceneToFile(PropPath(FString::Printf(TEXT("_%s_2_after"), T.Name)));
					PropStageAt = Elapsed + 0.3f;
				}
				++PropStage;
				return;
			}
			if (PropStage == NumTargets * 2 && !bWalkStarted)
			{
				bWalkStarted = true;
				if (ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(GetWorld()->GetAuthGameMode()))
				{
					if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
					{
						FlowGM->StartGameplay(PC);
					}
				}
				PropStageAt = Elapsed + 1.5f;
				return;
			}
			if (PropStage == NumTargets * 2)
			{
				// Walk-through: former invisible chest plate area
				// (x820-1580,y740-960,z~695) must not block.
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
				{
					if (APawn* Pawn = PC->GetPawn())
					{
						Pawn->SetActorLocation(FVector(850,760,700), false, nullptr,
							ETeleportType::TeleportPhysics);
						WalkStartLoc = Pawn->GetActorLocation();
						bWalkActive = true;
						UE_LOG(LogNightmareCapture, Display,
							TEXT("PROPCAP walkthrough start %s"), *WalkStartLoc.ToCompactString());
					}
				}
				++PropStage;
				PropStageAt = Elapsed + 3.0f;
				return;
			}
			bWalkActive = false;
			FVector WalkEnd = WalkStartLoc;
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				if (APawn* Pawn = PC->GetPawn()) { WalkEnd = Pawn->GetActorLocation(); }
			}
			if (PropStage == NumTargets * 2 + 1)
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PROPCAP walkthrough end %s displacement=%.0fcm"),
					*WalkEnd.ToCompactString(), FVector::Dist2D(WalkEnd, WalkStartLoc));
				CaptureLocation = FVector(1215,470,860);
				CaptureRotation = FRotator(-32,90,0);
				CaptureSceneToFile(PropPath(TEXT("_walkthrough")));
				// Rug walk-in: Hotel carpet edge blocked walking in
				// (jump-in / walk-out fine, PIE 2026-12-26). Start
				// west of the rug (-1272 edge) on the interior
				// floor (top 220, capsule centre ~308) at y=450,
				// south of the poker chairs, and walk east across
				// the whole rug (east edge -928).
				// Diagnose the invisible edge: down-traces across
				// the rug west edge and east-traces at capsule
				// heights, logging every hit actor/component.
				for (float TX : {-1450.0f, -1350.0f, -1280.0f, -1200.0f, -1100.0f, -1000.0f})
				{
					TArray<FHitResult> Hits;
					FCollisionQueryParams QP(SCENE_QUERY_STAT(RugDiag), false);
					GetWorld()->LineTraceMultiByChannel(Hits,
						FVector(TX, 450, 700), FVector(TX, 450, 0),
						ECC_WorldStatic, QP);
					for (const FHitResult& H : Hits)
					{
						UE_LOG(LogNightmareCapture, Display,
							TEXT("RUGDIAG down x=%.0f hit z=%.0f actor=%s comp=%s"),
							TX, H.ImpactPoint.Z,
							H.GetActor() ? *H.GetActor()->GetName() : TEXT("?"),
							H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("?"));
					}
				}
				for (float TZ : {240.0f, 280.0f, 320.0f, 380.0f})
				{
					TArray<FHitResult> Hits;
					FCollisionQueryParams QP(SCENE_QUERY_STAT(RugDiag), false);
					GetWorld()->LineTraceMultiByChannel(Hits,
						FVector(-1500, 450, TZ), FVector(-700, 450, TZ),
						ECC_WorldStatic, QP);
					for (const FHitResult& H : Hits)
					{
						UE_LOG(LogNightmareCapture, Display,
							TEXT("RUGDIAG east z=%.0f hit x=%.0f actor=%s comp=%s"),
							TZ, H.ImpactPoint.X,
							H.GetActor() ? *H.GetActor()->GetName() : TEXT("?"),
							H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("?"));
					}
				}
				// Perimeter sweep (PIE 2026-12-26: carpet blocked on
				// all four sides, only a small entry): probe both
				// carpet rectangles (building striped carpet and
				// the SM_Rug_01a prop under the poker set) at
				// capsule-lower height and log every overlapping
				// prim with its mesh name, so frame/border
				// collision can be identified, not guessed.
				{
					TArray<FVector> Probe;
					for (float PX = -1650.0f; PX <= -1000.0f; PX += 130.0f)
					{
						Probe.Add(FVector(PX, 60, 270));
						Probe.Add(FVector(PX, 480, 270));
					}
					for (float PY = 60.0f; PY <= 480.0f; PY += 105.0f)
					{
						Probe.Add(FVector(-1650, PY, 270));
						Probe.Add(FVector(-1030, PY, 270));
					}
					for (float PX = -1300.0f; PX <= -900.0f; PX += 100.0f)
					{
						Probe.Add(FVector(PX, 370, 270));
						Probe.Add(FVector(PX, 930, 270));
					}
					for (float PY = 370.0f; PY <= 930.0f; PY += 112.0f)
					{
						Probe.Add(FVector(-1300, PY, 270));
						Probe.Add(FVector(-900, PY, 270));
					}
					TSet<FString> Seen;
					for (const FVector& C : Probe)
					{
						TArray<FOverlapResult> Overlaps;
						FCollisionQueryParams QP(SCENE_QUERY_STAT(RugDiag), false);
						GetWorld()->OverlapMultiByObjectType(Overlaps, C, FQuat::Identity,
							FCollisionObjectQueryParams::AllObjects,
							FCollisionShape::MakeSphere(45.0f), QP);
						for (const FOverlapResult& O : Overlaps)
						{
							FString MeshName = TEXT("-");
							if (UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(O.GetComponent()))
							{
								if (UStaticMesh* M = SMC->GetStaticMesh()) { MeshName = M->GetName(); }
							}
							const FString Key = FString::Printf(TEXT("%s/%s/%s"),
								O.GetActor() ? *O.GetActor()->GetName() : TEXT("?"),
								O.GetComponent() ? *O.GetComponent()->GetName() : TEXT("?"),
								*MeshName);
							if (Seen.Contains(Key)) { continue; }
							Seen.Add(Key);
							UE_LOG(LogNightmareCapture, Display,
								TEXT("RUGDIAG perimeter at %s actor=%s comp=%s mesh=%s"),
								*C.ToCompactString(),
								O.GetActor() ? *O.GetActor()->GetName() : TEXT("?"),
								O.GetComponent() ? *O.GetComponent()->GetName() : TEXT("?"),
								*MeshName);
						}
					}
				}
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
				{
					if (APawn* Pawn = PC->GetPawn())
					{
						Pawn->SetActorLocation(FVector(-1450,300,320), false, nullptr,
							ETeleportType::TeleportPhysics);
						WalkStartLoc = Pawn->GetActorLocation();
						WalkDir = FVector(1,0,0);
						bWalkActive = true;
						UE_LOG(LogNightmareCapture, Display,
							TEXT("PROPCAP rugwalk start %s"), *WalkStartLoc.ToCompactString());
					}
				}
				CaptureLocation = FVector(-1100,120,520);
				CaptureRotation = FRotator(-32,90,0);
				CaptureSceneToFile(PropPath(TEXT("_rugwalk_1_before")));
				++PropStage;
				PropStageAt = Elapsed + 7.0f;
				return;
			}
			if (PropStage == NumTargets * 2 + 2)
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PROPCAP rugwalk end %s displacement=%.0fcm crossedEastEdge=%s"),
					*WalkEnd.ToCompactString(), FVector::Dist2D(WalkEnd, WalkStartLoc),
					WalkEnd.X > -928.0f ? TEXT("yes") : TEXT("NO"));
				CaptureLocation = FVector(-1100,120,520);
				CaptureRotation = FRotator(-32,90,0);
				CaptureSceneToFile(PropPath(TEXT("_rugwalk_2_after")));
				// South-edge walk-in (the reported direction):
				// start south of the rug (south edge y=395) at
				// x=-1020 and walk north onto it.
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
				{
					if (APawn* Pawn = PC->GetPawn())
					{
						Pawn->SetActorLocation(FVector(-1150,250,320), false, nullptr,
							ETeleportType::TeleportPhysics);
						WalkStartLoc = Pawn->GetActorLocation();
						WalkDir = FVector(0,1,0);
						bWalkActive = true;
						UE_LOG(LogNightmareCapture, Display,
							TEXT("PROPCAP rugwalk-south start %s"), *WalkStartLoc.ToCompactString());
					}
				}
				++PropStage;
				PropStageAt = Elapsed + 7.0f;
				return;
			}
			if (PropStage == NumTargets * 2 + 3)
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PROPCAP rugwalk-south end %s displacement=%.0fcm crossedSouthEdge=%s"),
					*WalkEnd.ToCompactString(), FVector::Dist2D(WalkEnd, WalkStartLoc),
					WalkEnd.Y > 550.0f ? TEXT("yes") : TEXT("NO"));
				CaptureLocation = FVector(-1100,120,520);
				CaptureRotation = FRotator(-32,90,0);
				CaptureSceneToFile(PropPath(TEXT("_rugwalk_3_south")));
			}
			// Four-side walk-in (PIE 2026-12-26: carpet blocked
			// on all four sides, only a small entry). Lanes sit
			// in the gaps between poker chairs; each leg starts
			// outside the rug prop (x -1272..-928, y 395..905)
			// and must cross its edge toward the centre.
			struct FRugLeg { const TCHAR* Name; FVector Start; FVector Dir; };
			static const FRugLeg RugLegs[] = {
				{ TEXT("south"), FVector(-1180,250,320), FVector(0,1,0) },
				{ TEXT("north"), FVector(-1180,1050,320), FVector(0,-1,0) },
				{ TEXT("west"), FVector(-1450,580,320), FVector(1,0,0) },
				{ TEXT("east"), FVector(-750,720,320), FVector(-1,0,0) },
			};
			const int32 LegIndex = PropStage - (NumTargets * 2 + 3);
			if (LegIndex >= 0 && LegIndex < 4)
			{
				if (LegIndex > 0)
				{
					UE_LOG(LogNightmareCapture, Display,
						TEXT("PROPCAP rug4 %s end %s displacement=%.0fcm"),
						RugLegs[LegIndex - 1].Name,
						*WalkEnd.ToCompactString(),
						FVector::Dist2D(WalkEnd, WalkStartLoc));
					CaptureLocation = FVector(-1100,120,520);
					CaptureRotation = FRotator(-32,90,0);
					CaptureSceneToFile(PropPath(*FString::Printf(
						TEXT("_rug4_%s"), RugLegs[LegIndex - 1].Name)));
				}
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
				{
					if (APawn* Pawn = PC->GetPawn())
					{
						Pawn->SetActorLocation(RugLegs[LegIndex].Start, false, nullptr,
							ETeleportType::TeleportPhysics);
						WalkStartLoc = Pawn->GetActorLocation();
						WalkDir = RugLegs[LegIndex].Dir;
						bWalkActive = true;
						UE_LOG(LogNightmareCapture, Display,
							TEXT("PROPCAP rug4 %s start %s"),
							RugLegs[LegIndex].Name, *WalkStartLoc.ToCompactString());
					}
				}
				++PropStage;
				PropStageAt = Elapsed + 5.0f;
				return;
			}
			UE_LOG(LogNightmareCapture, Display,
				TEXT("PROPCAP rug4 east end %s displacement=%.0fcm"),
				*WalkEnd.ToCompactString(), FVector::Dist2D(WalkEnd, WalkStartLoc));
			CaptureLocation = FVector(-1100,120,520);
			CaptureRotation = FRotator(-32,90,0);
			CaptureSceneToFile(PropPath(TEXT("_rug4_east")));
			UE_LOG(LogNightmareCapture, Display, TEXT("PROPCAP sequence done"));
			bActive = false;
			UKismetSystemLibrary::QuitGame(GetWorld(), nullptr,
				EQuitPreference::Quit, false);
			return;
		}
		if (Elapsed < CaptureDelay) { return; }
		return;
	}

	if (bPlayerRecoveryShot && GetWorld())
	{
		auto PlayerRecoveryPath = [this](const TCHAR* Suffix) {
			FString Path = CapturePath;
			Path.RemoveFromEnd(TEXT(".png"));
			return Path + Suffix + TEXT(".png");
		};
		auto FindPlayer = [this]() -> ANightmareDevCharacter* {
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			return PC ? Cast<ANightmareDevCharacter>(PC->GetPawn()) : nullptr;
		};
		if (RecoveryStage == 0 && Elapsed >= 1.0f)
		{
			ANightmareFlowGameMode* FlowGM =
				Cast<ANightmareFlowGameMode>(GetWorld()->GetAuthGameMode());
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			if (FlowGM && PC)
			{
				FlowGM->StartGameplay(PC);
				for (TActorIterator<ANightmareEnemySpawner> It(GetWorld()); It; ++It)
				{
					It->SetSpawningEnabled(false);
				}
				for (TActorIterator<ANightmareItemSpawner> It(GetWorld()); It; ++It)
				{
					It->SetSpawningEnabled(false);
				}
				if (ANightmareDevCharacter* Player = FindPlayer())
				{
					// Safe grounded spot near the east fence; one
					// second of standing records it as last-safe.
					Player->SetActorLocation(FVector(2000.0f, -950.0f, 190.0f),
						false, nullptr, ETeleportType::TeleportPhysics);
					Player->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
				}
				for (const FVector& LightLoc : {FVector(2950.0f, -950.0f, 560.0f),
						FVector(2000.0f, -950.0f, 560.0f)})
				{
					if (APointLight* WorkLight = GetWorld()->SpawnActor<APointLight>(
							APointLight::StaticClass(), LightLoc, FRotator::ZeroRotator))
					{
						WorkLight->Tags.Add(TEXT("CaptureOnlyLight"));
						if (UPointLightComponent* Light =
							Cast<UPointLightComponent>(WorkLight->GetLightComponent()))
						{
							Light->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
							Light->SetIntensity(160000.0f);
							Light->SetAttenuationRadius(2200.0f);
							Light->SetCastShadows(false);
						}
					}
				}
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PLAYERRECOVERYCAP capture-only work lights spawned (not gameplay)"));
				RecoveryStage = 1;
				RecoveryStageAt = Elapsed + 1.0f; // record safe ground
			}
		}
		else if (RecoveryStage == 1 && Elapsed >= RecoveryStageAt)
		{
			if (ANightmareDevCharacter* Player = FindPlayer())
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PLAYERRECOVERYCAP safe loc=%s hasSafe=%d safeLoc=%s"),
					*Player->GetActorLocation().ToCompactString(),
					Player->HasLastSafeGround() ? 1 : 0,
					*Player->GetLastSafeGround().ToCompactString());
				// Pause recovery for the outside frame, then place
				// the player past the east fence (super-jump exit).
				Player->SetBoundsRecoveryPausedForCapture(true);
				if (UCharacterMovementComponent* Move = Player->GetCharacterMovement())
				{
					Move->StopMovementImmediately();
					Move->SetMovementMode(MOVE_None);
				}
				Player->SetActorLocation(FVector(2950.0f, -950.0f, 190.0f),
					false, nullptr, ETeleportType::TeleportPhysics);
				Player->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PLAYERRECOVERYCAP placed outside loc=%s outside=%d recoveries=%d"),
					*Player->GetActorLocation().ToCompactString(),
					ANightmareDevCharacter::IsOutsidePlayBounds(
						Player->GetActorLocation()) ? 1 : 0,
					Player->GetBoundsRecoveries());
			}
			RecoveryStage = 2;
			RecoveryStageAt = Elapsed + 2.5f; // texture streaming settle
		}
		else if (RecoveryStage == 2 && Elapsed >= RecoveryStageAt)
		{
			CaptureLocation = FVector(2380.0f, -950.0f, 380.0f);
			CaptureRotation = FRotator(-14.0f, 0.0f, 0.0f); // look east
			CaptureSceneToFile(PlayerRecoveryPath(TEXT("_1_outside")));
			if (ANightmareDevCharacter* Player = FindPlayer())
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PLAYERRECOVERYCAP shot1 loc=%s recoveries=%d"),
					*Player->GetActorLocation().ToCompactString(),
					Player->GetBoundsRecoveries());
				if (UCharacterMovementComponent* Move = Player->GetCharacterMovement())
				{
					Move->SetMovementMode(MOVE_Walking);
				}
				Player->SetBoundsRecoveryPausedForCapture(false);
			}
			RecoveryStage = 3;
			RecoveryStageAt = Elapsed + 0.5f;
		}
		else if (RecoveryStage == 3 && Elapsed >= RecoveryStageAt)
		{
			CaptureLocation = FVector(1350.0f, -950.0f, 380.0f);
			CaptureRotation = FRotator(-14.0f, 0.0f, 0.0f); // look east at safe spot
			CaptureSceneToFile(PlayerRecoveryPath(TEXT("_2_recovered")));
			if (ANightmareDevCharacter* Player = FindPlayer())
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PLAYERRECOVERYCAP shot2 loc=%s outside=%d recoveries=%d"),
					*Player->GetActorLocation().ToCompactString(),
					ANightmareDevCharacter::IsOutsidePlayBounds(
						Player->GetActorLocation()) ? 1 : 0,
					Player->GetBoundsRecoveries());
			}
			UE_LOG(LogNightmareCapture, Display, TEXT("PLAYERRECOVERYCAP sequence done"));
			bActive = false;
			UKismetSystemLibrary::QuitGame(GetWorld(), nullptr,
				EQuitPreference::Quit, false);
		}
		return;
	}
	if (bRecoveryShot && GetWorld())
	{
		// Bounds-recovery sequence: companion frozen outside the east
		// fence (shot 1), then unfrozen so its own Tick recovery
		// teleports it back to the leader formation (shot 2).
		auto RecoveryPath = [this](const TCHAR* Suffix) {
			FString Path = CapturePath;
			Path.RemoveFromEnd(TEXT(".png"));
			return Path + Suffix + TEXT(".png");
		};
		auto FindCompanion = [this]() -> ANightmareCompanionActor* {
			for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
			{
				if (It->GetSlotIndex() == 1) { return *It; }
			}
			return nullptr;
		};
		if (RecoveryStage == 0 && Elapsed >= 1.0f)
		{
			ANightmareFlowGameMode* FlowGM =
				Cast<ANightmareFlowGameMode>(GetWorld()->GetAuthGameMode());
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			if (FlowGM && PC)
			{
				FlowGM->SetCompanionCount(1);
				FlowGM->StartGameplay(PC);
				for (TActorIterator<ANightmareEnemySpawner> It(GetWorld()); It; ++It)
				{
					It->SetSpawningEnabled(false);
				}
				for (TActorIterator<ANightmareItemSpawner> It(GetWorld()); It; ++It)
				{
					It->SetSpawningEnabled(false);
				}
				if (APawn* Pawn = PC->GetPawn())
				{
					Pawn->SetActorLocation(FVector(0.0f, -950.0f, 190.0f),
						false, nullptr, ETeleportType::TeleportPhysics);
					Pawn->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
				}
				if (ANightmareCompanionActor* Companion = FindCompanion())
				{
					// Frozen + MOVE_None: recovery must not fire
					// before the outside shot, and gravity must not
					// drop it through the missing outside ground.
					Companion->SetGameplayFrozen(true);
					if (UCharacterMovementComponent* Move = Companion->GetCharacterMovement())
					{
						Move->StopMovementImmediately();
						Move->SetMovementMode(MOVE_None);
					}
					Companion->SetActorLocation(FVector(2950.0f, -950.0f, 190.0f),
						false, nullptr, ETeleportType::TeleportPhysics);
					Companion->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
					UE_LOG(LogNightmareCapture, Display,
						TEXT("RECOVERYCAP placed outside loc=%s outside=%d recoveries=%d"),
						*Companion->GetActorLocation().ToCompactString(),
						ANightmareCompanionActor::IsOutsidePlayBounds(
							Companion->GetActorLocation()) ? 1 : 0,
						Companion->GetBoundsRecoveries());
				}
				// Capture-only work lights (this block returns before
				// the generic NoFog work-light setup; without them
				// both frames were near-black, companion invisible).
				for (const FVector& LightLoc : {FVector(2950.0f, -950.0f, 560.0f),
						FVector(80.0f, -1080.0f, 560.0f)})
				{
					if (APointLight* WorkLight = GetWorld()->SpawnActor<APointLight>(
						APointLight::StaticClass(), LightLoc, FRotator::ZeroRotator))
					{
						WorkLight->Tags.Add(TEXT("CaptureOnlyLight"));
						if (UPointLightComponent* Light =
							Cast<UPointLightComponent>(WorkLight->GetLightComponent()))
						{
							Light->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
							Light->SetIntensity(160000.0f);
							Light->SetAttenuationRadius(2200.0f);
							Light->SetCastShadows(false);
						}
					}
				}
				UE_LOG(LogNightmareCapture, Display,
					TEXT("RECOVERYCAP capture-only work lights spawned (not gameplay)"));
				RecoveryStage = 1;
				RecoveryStageAt = Elapsed + 2.5f; // texture streaming settle
			}
		}
		else if (RecoveryStage == 1 && Elapsed >= RecoveryStageAt)
		{
			CaptureLocation = FVector(2380.0f, -950.0f, 380.0f);
			CaptureRotation = FRotator(-14.0f, 0.0f, 0.0f); // look east, fence + companion
			CaptureSceneToFile(RecoveryPath(TEXT("_1_outside")));
			if (ANightmareCompanionActor* Companion = FindCompanion())
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("RECOVERYCAP shot1 loc=%s recoveries=%d"),
					*Companion->GetActorLocation().ToCompactString(),
					Companion->GetBoundsRecoveries());
				if (UCharacterMovementComponent* Move = Companion->GetCharacterMovement())
				{
					Move->SetMovementMode(MOVE_Walking);
				}
				Companion->SetGameplayFrozen(false);
			}
			RecoveryStage = 2;
			// Short delay: at 1.2s the companion had already run
			// 558cm north seeking a pickup, out of the formation frame.
			RecoveryStageAt = Elapsed + 0.35f;
		}
		else if (RecoveryStage == 2 && Elapsed >= RecoveryStageAt)
		{
			CaptureLocation = FVector(60.0f, -1620.0f, 460.0f);
			CaptureRotation = FRotator(-16.0f, 90.0f, 0.0f); // leader + formation
			CaptureSceneToFile(RecoveryPath(TEXT("_2_recovered")));
			if (ANightmareCompanionActor* Companion = FindCompanion())
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("RECOVERYCAP shot2 loc=%s outside=%d recoveries=%d behavior=%s"),
					*Companion->GetActorLocation().ToCompactString(),
					ANightmareCompanionActor::IsOutsidePlayBounds(
						Companion->GetActorLocation()) ? 1 : 0,
					Companion->GetBoundsRecoveries(),
					*Companion->GetCurrentBehaviorName());
			}
			UE_LOG(LogNightmareCapture, Display, TEXT("RECOVERYCAP sequence done"));
			bActive = false;
			UKismetSystemLibrary::QuitGame(GetWorld(), nullptr,
				EQuitPreference::Quit, false);
		}
		return;
	}
	if (bFurnitureBreakShot && GetWorld())
	{
		// Chest destructible sequence (2026-12-30): lying chest
		// before -> two 50dmg projectile hits -> debris after.
		// Capture-only light via CaptureSceneToFile (labelled in
		// log); not gameplay lighting.
		auto FurniturePath = [this](const TCHAR* Suffix) {
			FString Path = CapturePath;
			Path.RemoveFromEnd(TEXT(".png"));
			return Path + Suffix + TEXT(".png");
		};
		CaptureLocation = FVector(1120.0f, 380.0f, 860.0f);
		CaptureRotation = FRotator(-28.0f, 90.0f, 0.0f);
		// Pre-spawn the capture-only light a beat before the
		// first shot: same-frame light renders dark (props
		// sequence, 2026-12-26; first chest run confirmed).
		static bool bChestLightReady = false;
		if (!bChestLightReady && Elapsed >= CaptureDelay - 0.6f
			&& FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOLIGHT")) != TEXT("1"))
		{
			bChestLightReady = true;
			SpawnCaptureOnlyLight(GetWorld(), CaptureLocation);
		}
		if (CrateStage == 0 && Elapsed >= CaptureDelay)
		{
			ANightmareDestructibleCrate* Chest = nullptr;
			float BestD = MAX_FLT;
			for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("ChestProp"))) { continue; }
				const float D = FVector::Dist2D(It->GetActorLocation(),
					FVector(1120.0f, 835.0f, 0.0f));
				if (D < BestD) { BestD = D; Chest = *It; }
			}
			UE_LOG(LogNightmareCapture, Display,
				TEXT("FURNITURECAP before chest=%s hp=%.0f/%.0f mass=%.0f captureLight=%s"),
				Chest ? *Chest->GetActorLocation().ToCompactString() : TEXT("MISSING"),
				Chest ? Chest->GetHealth() : 0.0f,
				Chest ? Chest->GetMaxHealth() : 0.0f,
				Chest ? Chest->GetMassKg() : 0.0f,
				FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOLIGHT")) == TEXT("1")
					? TEXT("off-gameplay") : TEXT("capture-only"));
			// Warmup render first: the first SceneCapture of the
			// run renders near-black (lighting/exposure not yet
			// updated), the second is representative.
			CaptureSceneToFile(FurniturePath(TEXT("_0_warmup")));
			CaptureSceneToFile(FurniturePath(TEXT("_1_before")));
			if (Chest)
			{
				const bool bFirst = Chest->ApplyCrateDamage(50.0f, FVector(0.0f, 420.0f, 60.0f));
				UE_LOG(LogNightmareCapture, Display,
					TEXT("FURNITURECAP hit1 broke=%d hp=%.0f"), bFirst ? 1 : 0, Chest->GetHealth());
				const bool bSecond = Chest->ApplyCrateDamage(50.0f, FVector(0.0f, 420.0f, 60.0f));
				UE_LOG(LogNightmareCapture, Display,
					TEXT("FURNITURECAP hit2 broke=%d hp=%.0f"), bSecond ? 1 : 0, Chest->GetHealth());
				const bool bThird = Chest->ApplyCrateDamage(50.0f, FVector(0.0f, 420.0f, 60.0f));
				UE_LOG(LogNightmareCapture, Display,
					TEXT("FURNITURECAP hit3 broke=%d"), bThird ? 1 : 0);
			}
			CrateStage = 1;
			CrateStageAt = Elapsed + 0.9f;
		}
		else if (CrateStage == 1 && Elapsed >= CrateStageAt)
		{
			int32 Debris = 0;
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				if (It->ActorHasTag(TEXT("CrateDebris"))) { ++Debris; }
			}
			CaptureSceneToFile(FurniturePath(TEXT("_2_broken")));
			UE_LOG(LogNightmareCapture, Display,
				TEXT("FURNITURECAP sequence done debris=%d"), Debris);
			bActive = false;
			UKismetSystemLibrary::QuitGame(GetWorld(), nullptr,
				EQuitPreference::Quit, false);
		}
		return;
	}
	if (bCoffinBreakShot && GetWorld())
	{
		// Coffin destructible sequence (2026-12-30): lying coffin
		// before -> two 50dmg projectile hits -> debris after.
		// Capture-only light via CaptureSceneToFile (labelled in
		// log); not gameplay lighting.
		auto CoffinPath = [this](const TCHAR* Suffix) {
			FString Path = CapturePath;
			Path.RemoveFromEnd(TEXT(".png"));
			return Path + Suffix + TEXT(".png");
		};
		CaptureLocation = FVector(-1320.0f, 1850.0f, 460.0f);
		CaptureRotation = FRotator(-30.0f, 180.0f, 0.0f);
		// Pre-spawn the capture-only light a beat before the
		// first shot: same-frame light renders dark (props
		// sequence, 2026-12-26; first coffin run confirmed).
		static bool bCoffinLightReady = false;
		if (!bCoffinLightReady && Elapsed >= CaptureDelay - 0.6f
			&& FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOLIGHT")) != TEXT("1"))
		{
			bCoffinLightReady = true;
			SpawnCaptureOnlyLight(GetWorld(), CaptureLocation);
		}
		if (CrateStage == 0 && Elapsed >= CaptureDelay)
		{
			ANightmareDestructibleCrate* Coffin = nullptr;
			float BestD = MAX_FLT;
			for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
			{
				if (!It->ActorHasTag(TEXT("CoffinProp"))) { continue; }
				const float D = FVector::Dist2D(It->GetActorLocation(),
					FVector(-1750.0f, 1850.0f, 0.0f));
				if (D < BestD) { BestD = D; Coffin = *It; }
			}
			UE_LOG(LogNightmareCapture, Display,
				TEXT("COFFINCAP before coffin=%s hp=%.0f/%.0f mass=%.0f captureLight=%s"),
				Coffin ? *Coffin->GetActorLocation().ToCompactString() : TEXT("MISSING"),
				Coffin ? Coffin->GetHealth() : 0.0f,
				Coffin ? Coffin->GetMaxHealth() : 0.0f,
				Coffin ? Coffin->GetMassKg() : 0.0f,
				FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOLIGHT")) == TEXT("1")
					? TEXT("off-gameplay") : TEXT("capture-only"));
			// Warmup render first: the first SceneCapture of the
			// run renders near-black (lighting/exposure not yet
			// updated), the second is representative.
			CaptureSceneToFile(CoffinPath(TEXT("_0_warmup")));
			CaptureSceneToFile(CoffinPath(TEXT("_1_before")));
			if (Coffin)
			{
				const bool bFirst = Coffin->ApplyCrateDamage(50.0f, FVector(-420.0f, 0.0f, 60.0f));
				UE_LOG(LogNightmareCapture, Display,
					TEXT("COFFINCAP hit1 broke=%d hp=%.0f"), bFirst ? 1 : 0, Coffin->GetHealth());
				const bool bSecond = Coffin->ApplyCrateDamage(50.0f, FVector(-420.0f, 0.0f, 60.0f));
				UE_LOG(LogNightmareCapture, Display,
					TEXT("COFFINCAP hit2 broke=%d"), bSecond ? 1 : 0);
			}
			CrateStage = 1;
			CrateStageAt = Elapsed + 0.9f;
		}
		else if (CrateStage == 1 && Elapsed >= CrateStageAt)
		{
			int32 Debris = 0;
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				if (It->ActorHasTag(TEXT("CrateDebris"))) { ++Debris; }
			}
			CaptureSceneToFile(CoffinPath(TEXT("_2_broken")));
			UE_LOG(LogNightmareCapture, Display,
				TEXT("COFFINCAP sequence done debris=%d"), Debris);
			bActive = false;
			UKismetSystemLibrary::QuitGame(GetWorld(), nullptr,
				EQuitPreference::Quit, false);
		}
		return;
	}
	if (bCrateShot && GetWorld())
	{
		// Pilot crate sequence: before -> impulse push -> break.
		auto CratePath = [this](const TCHAR* Suffix) {
			FString Path = CapturePath;
			Path.RemoveFromEnd(TEXT(".png"));
			return Path + Suffix + TEXT(".png");
		};
		auto FindCrates = [this]() {
			TArray<ANightmareDestructibleCrate*> Crates;
			for (TActorIterator<ANightmareDestructibleCrate> It(GetWorld()); It; ++It)
			{
				Crates.Add(*It);
			}
			Crates.Sort([](const ANightmareDestructibleCrate& A,
				const ANightmareDestructibleCrate& B) {
				if (!FMath::IsNearlyEqual(A.GetActorLocation().Y, B.GetActorLocation().Y, 10.0f))
				{
					return A.GetActorLocation().Y < B.GetActorLocation().Y;
				}
				return A.GetActorLocation().X < B.GetActorLocation().X;
			});
			return Crates;
		};
		if (CrateStage == 0 && Elapsed >= CaptureDelay)
		{
			TArray<ANightmareDestructibleCrate*> Crates = FindCrates();
			UE_LOG(LogNightmareCapture, Display,
				TEXT("CRATECAP crates=%d"), Crates.Num());
			CaptureSceneToFile(CratePath(TEXT("_1_before")));
			ANightmareDestructibleCrate* Target = nullptr;
			float TargetDist = MAX_FLT;
			for (ANightmareDestructibleCrate* C : Crates)
			{
				if (!C->ActorHasTag(TEXT("PilotCrate"))) { continue; }
				const float D = FVector::Dist2D(C->GetActorLocation(),
					FVector(940.0f, -1030.0f, 0.0f));
				if (D < TargetDist) { TargetDist = D; Target = C; }
			}
			if (Target)
			{
				CratePushStart = Target->GetActorLocation();
				if (UStaticMeshComponent* C = Target->GetMeshComponent())
				{
					UE_LOG(LogNightmareCapture, Display,
						TEXT("CRATECAP push simulating=%d sleeping=%d vel=%s"),
						C->IsSimulatingPhysics() ? 1 : 0,
						C->IsAnyRigidBodyAwake() ? 0 : 1,
						*C->GetPhysicsLinearVelocity().ToCompactString());
					C->WakeRigidBody();
					C->SetPhysicsLinearVelocity(FVector(620.0f, 0.0f, 110.0f));
					UE_LOG(LogNightmareCapture, Display,
						TEXT("CRATECAP push vel after=%s"),
						*C->GetPhysicsLinearVelocity().ToCompactString());
				}
				UE_LOG(LogNightmareCapture, Display,
					TEXT("CRATECAP push impulse on crate at %s"),
					*CratePushStart.ToCompactString());
			}
			CrateStage = 1;
			CrateStageAt = Elapsed + 1.4f;
		}
		else if (CrateStage == 1 && Elapsed >= CrateStageAt)
		{
			TArray<ANightmareDestructibleCrate*> Crates = FindCrates();
			// Log every crate position for the displacement ledger.
			for (ANightmareDestructibleCrate* Crate : Crates)
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("CRATECAP crate now at %s"),
					*Crate->GetActorLocation().ToCompactString());
			}
			UE_LOG(LogNightmareCapture, Display,
				TEXT("CRATECAP push start %s"), *CratePushStart.ToCompactString());
			CaptureSceneToFile(CratePath(TEXT("_2_pushed")));
			ANightmareDestructibleCrate* BreakTarget = nullptr;
			float BreakDist = MAX_FLT;
			for (ANightmareDestructibleCrate* C : Crates)
			{
				if (!C->ActorHasTag(TEXT("PilotBarrel"))) { continue; }
				const float D = FVector::Dist2D(C->GetActorLocation(),
					FVector(1220.0f, -1030.0f, 0.0f));
				if (D < BreakDist) { BreakDist = D; BreakTarget = C; }
			}
			if (BreakTarget)
			{
				UE_LOG(LogNightmareCapture, Display,
					TEXT("CRATECAP break barrel at %s"),
					*BreakTarget->GetActorLocation().ToCompactString());
				BreakTarget->ApplyCrateDamage(999.0f,
					FVector(420.0f, 0.0f, 80.0f));
			}
			CrateStage = 2;
			CrateStageAt = Elapsed + 0.9f;
		}
		else if (CrateStage == 2 && Elapsed >= CrateStageAt)
		{
			CaptureSceneToFile(CratePath(TEXT("_3_broken")));
			UE_LOG(LogNightmareCapture, Display, TEXT("CRATECAP sequence done"));
			bActive = false;
			UKismetSystemLibrary::QuitGame(GetWorld(), nullptr,
				EQuitPreference::Quit, false);
		}
		if (CrateStage > 0 || Elapsed >= CaptureDelay)
		{
			return;
		}
		// Before the first shot, fall through so the NoFog
		// work-light/sun setup below lights the sequence.
	}
	if (bMenuShot || bSettlementShot)
	{
		// Main-menu / settlement layout verification at arbitrary
		// window sizes: viewport screenshot (UMG), no gameplay start.
		if (bSettlementShot && !bSettlementSetup && Elapsed >= 1.0f && GetWorld())
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				bSettlementSetup = true;
				UNightmareFailPopupWidget* Popup = CreateWidget<UNightmareFailPopupWidget>(
					PC, UNightmareFailPopupWidget::StaticClass());
				if (Popup)
				{
					Popup->SetTitleText(FText::FromString(TEXT(
						"生存失敗\n體力歸零\n評級 B（372 分）\n擊殺 7　撿物 13　存活隊友 1/2")));
					Popup->RefreshCountdown(3);
					Popup->AddToViewport(200);
					UE_LOG(LogNightmareCapture, Display, TEXT("SETTLEMENTCAP popup shown"));
				}
			}
		}
		if (bMenuShot && FPlatformMisc::GetEnvironmentVariable(
				TEXT("NIGHTMARE_CAPTURE_MP_MENU")) == TEXT("1")
			&& !bSettlementSetup && Elapsed >= 1.0f && GetWorld())
		{
			bSettlementSetup = true;
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				UNightmareMultiplayerMenuWidget* Mp = CreateWidget<UNightmareMultiplayerMenuWidget>(
					PC, UNightmareMultiplayerMenuWidget::StaticClass());
				if (Mp)
				{
					Mp->AddToViewport(210);
					Mp->InjectFakeRoomsForCapture(); // labelled fake rows, layout only
					UE_LOG(LogNightmareCapture, Display, TEXT("MENUCAP multiplayer menu shown"));
				}
			}
		}
		if (bMenuShot && FPlatformMisc::GetEnvironmentVariable(
				TEXT("NIGHTMARE_CAPTURE_PAUSE_MENU")) == TEXT("1")
			&& !bSettlementSetup && Elapsed >= 1.0f && GetWorld())
		{
			bSettlementSetup = true;
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				UNightmarePauseMenuWidget* Pause = CreateWidget<UNightmarePauseMenuWidget>(
					PC, UNightmarePauseMenuWidget::StaticClass());
				if (Pause)
				{
					Pause->AddToViewport(300);
					UE_LOG(LogNightmareCapture, Display, TEXT("MENUCAP pause menu shown"));
				}
			}
		}
		if (bMenuShot && FPlatformMisc::GetEnvironmentVariable(
				TEXT("NIGHTMARE_CAPTURE_LOBBY_CODE")) == TEXT("1")
			&& Elapsed >= 1.0f)
		{
			// Fake host-lobby state on the real main menu: layout only.
			for (TObjectIterator<UNightmareMainMenuWidget> It; It; ++It)
			{
				It->SetLobbyStatusText(TEXT("房間真人 1/4 — 按「開始遊戲」全員進入"));
				It->SetLobbyRoomCode(TEXT("K7QX2M"));
			}
		}
		if (!bMenuShotRequested && Elapsed >= 2.0f)
		{
			bMenuShotRequested = true;
			// Capture-only: force the Start button's hover brush
			// into its normal state so the highlight bar's wrap
			// around the label is visible without a mouse.
			if ((bMenuShot || bSettlementShot) && FPlatformMisc::GetEnvironmentVariable(
					TEXT("NIGHTMARE_CAPTURE_MENU_HOVER")).Len() > 0)
			{
				for (TObjectIterator<UButton> It; It; ++It)
				{
					const FString HoverName = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_MENU_HOVER"));
					if (It->GetName() == (HoverName == TEXT("1") ? TEXT("StartButton") : *HoverName))
					{
						FButtonStyle Style = It->GetStyle();
						Style.Normal = Style.Hovered;
						It->SetStyle(Style);
						UE_LOG(LogNightmareCapture, Display, TEXT("MENUCAP hover forced on %s"), *It->GetName());
					}
				}
			}
			if (GEngine && GEngine->GameViewport)
			{
				FScreenshotRequest::RequestScreenshot(CapturePath, true, false);
				UE_LOG(LogNightmareCapture, Display, TEXT("MENUCAP screenshot requested %s"), *CapturePath);
			}
			CaptureDelay = Elapsed + 1.5f;
		}
		if (bMenuShotRequested && Elapsed >= CaptureDelay)
		{
			UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);
			bActive = false;
			if (GetWorld())
			{
				UKismetSystemLibrary::QuitGame(GetWorld(), nullptr, EQuitPreference::Quit, false);
			}
		}
		return;
	}
	if (bDispersed && !bDispersedSetup && Elapsed >= 1.0f && GetWorld())
	{
		UWorld* DispWorld = GetWorld();
		ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(DispWorld->GetAuthGameMode());
		APlayerController* PC = DispWorld->GetFirstPlayerController();
		if (FlowGM && PC)
		{
			FlowGM->StartGameplay(PC);
			bDispersedSetup = true;
			for (TActorIterator<ANightmareItemSpawner> It(DispWorld); It; ++It)
			{
				It->SetSpawningEnabled(true);
				const int32 Spawned = It->SpawnRolledPickups(It->GetMaxAlivePickups());
				It->SetAlivePickupsFrozen(true);
				It->SetActorTickEnabled(false);
				UE_LOG(LogNightmareCapture, Display,
					TEXT("DISPERSEDCAP filled spawned=%d alive=%d"),
					Spawned, It->GetAlivePickupCount());
			}
			// Freeze companions/enemies so nobody collects or moves a
			// pickup between the log and the overview shot.
			for (TActorIterator<ANightmareCompanionActor> It(DispWorld); It; ++It)
			{
				It->SetGameplayFrozen(true);
			}
			for (TActorIterator<ANightmareEnemyActor> It(DispWorld); It; ++It)
			{
				It->SetGameplayFrozen(true);
			}
			// Spawner-owned pickups only: level-placed pickups are a
			// separate cluster near the boardwalk centre and must not
			// pollute the dispersed-placement summary.
			TArray<FVector> Locs;
			for (TActorIterator<ANightmareItemSpawner> It(DispWorld); It; ++It)
			{
				Locs.Append(It->GetAlivePickupLocations());
			}
			int32 TotalPickups = 0;
			for (TActorIterator<ANightmarePickupActor> It(DispWorld); It; ++It)
			{
				if (!It->IsCollected()) { ++TotalPickups; }
			}
			UE_LOG(LogNightmareCapture, Display,
				TEXT("DISPERSEDCAP levelPlacedOrOther=%d"),
				TotalPickups - Locs.Num());
			int32 Indoor = 0;
			for (const FVector& Loc : Locs)
			{
				const bool bIndoor = NightmareSceneLayout::IsInsideBuildingFootprint(
					FVector2D(Loc.X, Loc.Y));
				if (bIndoor) { ++Indoor; }
				UE_LOG(LogNightmareCapture, Display,
					TEXT("DISPERSEDCAP pickup loc=%s indoor=%d"),
					*Loc.ToCompactString(), bIndoor ? 1 : 0);
			}
			float MinPair = 1e9f;
			for (int32 i = 0; i < Locs.Num(); ++i)
			{
				for (int32 j = i + 1; j < Locs.Num(); ++j)
				{
					MinPair = FMath::Min(MinPair, static_cast<float>(
						FVector2D::Distance(FVector2D(Locs[i].X, Locs[i].Y),
							FVector2D(Locs[j].X, Locs[j].Y))));
				}
			}
			UE_LOG(LogNightmareCapture, Display,
				TEXT("DISPERSEDCAP summary count=%d indoor=%d minPair=%.0f"),
				Locs.Num(), Indoor, Locs.Num() > 1 ? MinPair : -1.0f);
		}
	}
	if (bStrafeShot || bPerfShot)
	{
		UWorld* ShotWorld = GetWorld();
		if (!ShotWorld) { return; }
		APlayerController* PC = ShotWorld->GetFirstPlayerController();
		ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(ShotWorld->GetAuthGameMode());
		if (bStrafeShot)
		{
			if (!bStrafeSetup && Elapsed >= 1.0f && FlowGM && PC)
			{
				FlowGM->StartGameplay(PC);
				bStrafeSetup = true;
				for (TActorIterator<ANightmareCompanionActor> It(ShotWorld); It; ++It)
				{
					It->SetGameplayFrozen(true);
				}
				for (TActorIterator<ANightmareEnemyActor> It(ShotWorld); It; ++It)
				{
					It->SetGameplayFrozen(true);
				}
				if (APawn* Pawn = PC->GetPawn())
				{
					Pawn->SetActorLocation(FVector(-600.0f, -950.0f, 190.0f),
						false, nullptr, ETeleportType::TeleportPhysics);
					StrafeStartLoc = Pawn->GetActorLocation();
				}
				UE_LOG(LogNightmareCapture, Display,
					TEXT("FACECAP start loc=%s controlYaw=90 moveDir=east"),
					*StrafeStartLoc.ToCompactString());
				return;
			}
			if (bStrafeSetup && !bStrafeShotRequested && PC)
			{
				// Aim north, move east: body must stay on the aim yaw.
				PC->SetControlRotation(FRotator(-4.0f, 90.0f, 0.0f));
				if (APawn* Pawn = PC->GetPawn())
				{
					Pawn->AddMovementInput(FVector(1.0f, 0.0f, 0.0f), 1.0f);
				}
				if (Elapsed >= CaptureDelay)
				{
					bStrafeShotRequested = true;
					StrafeQuitAt = Elapsed + 1.5f;
					if (APawn* Pawn = PC->GetPawn())
					{
						const FVector Vel = Pawn->GetVelocity();
						UE_LOG(LogNightmareCapture, Display,
							TEXT("FACECAP actorYaw=%.1f controlYaw=%.1f vel=%s velYaw=%.1f speed=%.0f start=%s end=%s"),
							Pawn->GetActorRotation().Yaw,
							PC->GetControlRotation().Yaw,
							*Vel.ToCompactString(),
							Vel.Size2D() > 1.0f ? Vel.Rotation().Yaw : -999.0f,
							Vel.Size2D(),
							*StrafeStartLoc.ToCompactString(),
							*Pawn->GetActorLocation().ToCompactString());
					}
					if (GEngine && GEngine->GameViewport)
					{
						FScreenshotRequest::RequestScreenshot(CapturePath, true, false);
					}
				}
				return;
			}
			if (bStrafeShotRequested && Elapsed >= StrafeQuitAt)
			{
				UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);
				bActive = false;
				UKismetSystemLibrary::QuitGame(ShotWorld, nullptr, EQuitPreference::Quit, false);
			}
			return;
		}
		// Perf sampling: warmup until CaptureDelay (shader/streaming
		// hitch excluded), then 6s at spawn, teleport, 6s backyard.
		if (!bPerfSetup && Elapsed >= 1.0f && FlowGM && PC)
		{
			FlowGM->StartGameplay(PC);
			bPerfSetup = true;
			// Late-phase profile (2026-12-26): early PERFCAP read
			// 12.8/13.8ms at 1536x864 Low while the user's late
			// fullscreen frames were 27-37ms, so the early sample
			// cannot split late cost. NIGHTMARE_CAPTURE_PERF_ELAPSED
			// jumps the round clock (fog extinction, caps) and
			// fills enemies/pickups to their late caps first.
			const float PerfElapsed = FCString::Atof(
				*FPlatformMisc::GetEnvironmentVariable(
					TEXT("NIGHTMARE_CAPTURE_PERF_ELAPSED")));
			if (PerfElapsed > 0.0f)
			{
				PerfPinElapsed = PerfElapsed;
				FlowGM->DebugSetRoundElapsedAndApplyVisuals(PerfElapsed);
				int32 Enemies = 0;
				int32 Pickups = 0;
				int32 EnemyCap = 0;
				int32 AliveEnemies = 0;
				int32 AlivePickups = 0;
				for (TActorIterator<ANightmareEnemySpawner> It(ShotWorld); It; ++It)
				{
					EnemyCap += It->GetMaxAliveEnemies();
					Enemies += It->SpawnSurgeBurst(
						FMath::Max(0, It->GetMaxAliveEnemies()
							- It->GetAliveEnemyCount()));
					AliveEnemies += It->GetAliveEnemyCount();
				}
				for (TActorIterator<ANightmareItemSpawner> It(ShotWorld); It; ++It)
				{
					Pickups += It->SpawnRolledPickups(
						FMath::Max(0, It->GetMaxAlivePickups()
							- It->GetAlivePickupCount()));
					AlivePickups += It->GetAlivePickupCount();
				}
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PERFCAP late elapsed=%.0f enemyCap=%d spawnedEnemies=%d aliveEnemies=%d spawnedPickups=%d alivePickups=%d"),
					PerfElapsed, EnemyCap, Enemies, AliveEnemies, Pickups, AlivePickups);
			}
			// Freeze AI so the sample is render/scene load, not a
			// fight; ticking pickups/spawners stay live.
			for (TActorIterator<ANightmareCompanionActor> It(ShotWorld); It; ++It)
			{
				It->SetGameplayFrozen(true);
			}
			for (TActorIterator<ANightmareEnemyActor> It(ShotWorld); It; ++It)
			{
				// Anims keep running: paused anims understate the
				// late skinning load the user actually pays.
				It->SetGameplayFrozen(true, false);
			}
			// Fullscreen-equivalent profile (2026-12-26): the
			// offscreen viewport caps at 888x500 so Low 67%
			// renders 595x335, ~1/3 the user's fullscreen
			// 1030x579 pixels, and -ExecCmds r.ScreenPercentage
			// is overwritten by the perf preset at startup.
			// NIGHTMARE_CAPTURE_SCREEN_PCT applies after the
			// preset (116 => ~1030x580, fullscreen pixel count).
			// Preset render scale before the proxy override, for
			// the settlement proxy ratio below.
			float PresetScreenPct = 100.0f;
			if (IConsoleVariable* SP = IConsoleManager::Get()
					.FindConsoleVariable(TEXT("r.ScreenPercentage")))
			{
				PresetScreenPct = SP->GetFloat();
			}
			const float ScreenPct = FCString::Atof(
				*FPlatformMisc::GetEnvironmentVariable(
					TEXT("NIGHTMARE_CAPTURE_SCREEN_PCT")));
			if (ScreenPct > 0.0f && GEngine)
			{
				GEngine->Exec(ShotWorld, *FString::Printf(
					TEXT("r.ScreenPercentage %f"), ScreenPct));
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PERFCAP screenPct=%.0f"), ScreenPct);
			}
			// Profiling must be uncapped: Low preset t.MaxFPS 60
			// pins PERFCAP at 16.67ms and hides real headroom.
			if (GEngine)
			{
				GEngine->Exec(ShotWorld, TEXT("t.MaxFPS 0"));
			}
			if (bPerfSettlement)
			{
				// Real settlement popup over the late-phase world:
				// ShowFailPopup applies the client downscale (or
				// not, under the A/B baseline env). Countdown is
				// extended by the PC under this env so sampling
				// outlives the 10s auto-return.
				if (ANightmareFlowPlayerController* FlowPC =
						Cast<ANightmareFlowPlayerController>(PC))
				{
					FlowPC->ShowFailPopup();
				}
				const bool bDownscaleDisabled =
					FPlatformMisc::GetEnvironmentVariable(
						TEXT("NIGHTMARE_DISABLE_SETTLEMENT_DOWNSCALE"))
					== TEXT("1");
				// Proxy pixel correction: the downscale clamps
				// r.ScreenPercentage to an absolute cap (30), but
				// on the 888x500-capped viewport that is fewer
				// pixels than real fullscreen 30% and would
				// overstate the gain. Scale the fullscreen-
				// equivalent proxy (116) by the same ratio the
				// downscale applies to the preset (30/60 on Low).
				if (!bDownscaleDisabled && ScreenPct > 0.0f
					&& PresetScreenPct > 0.0f && GEngine)
				{
					float SettlementCap = 30.0f;
					for (const TPair<FString, FString>& Pair :
						UNightmarePerfSubsystem::GetSettlementValues())
					{
						if (Pair.Key == TEXT("r.ScreenPercentage"))
						{
							SettlementCap = FCString::Atof(*Pair.Value);
						}
					}
					const float Ratio = FMath::Min(1.0f,
						SettlementCap / PresetScreenPct);
					GEngine->Exec(ShotWorld, *FString::Printf(
						TEXT("r.ScreenPercentage %f"),
						ScreenPct * Ratio));
					UE_LOG(LogNightmareCapture, Display,
						TEXT("PERFCAP settlementScreenPctProxy=%.1f "
							"(fullscreen-equiv %.0f x ratio %.3f)"),
						ScreenPct * Ratio, ScreenPct, Ratio);
				}
				// Raw-cost read: re-uncap after the downscale set
				// t.MaxFPS 30, so avgMs is frame cost, not the
				// 33.3ms pacing floor. Without this env the sample
				// is the real capped pacing.
				const bool bUncap = FPlatformMisc::GetEnvironmentVariable(
					TEXT("NIGHTMARE_CAPTURE_PERF_SETTLEMENT_UNCAP"))
					== TEXT("1");
				if (bUncap && GEngine)
				{
					GEngine->Exec(ShotWorld, TEXT("t.MaxFPS 0"));
				}
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PERFCAP settlement=1 downscaleDisabled=%d uncap=%d"),
					bDownscaleDisabled ? 1 : 0, bUncap ? 1 : 0);
			}
			bPerfPan = FPlatformMisc::GetEnvironmentVariable(
				TEXT("NIGHTMARE_CAPTURE_PERF_PAN")) == TEXT("1");
			PerfPhaseStart = CaptureDelay;
			if (APawn* Pawn = PC->GetPawn())
			{
				Pawn->SetActorLocation(FVector(0.0f, -950.0f, 190.0f),
					false, nullptr, ETeleportType::TeleportPhysics);
			}
			PC->SetControlRotation(FRotator(-4.0f, 90.0f, 0.0f));
			// stat unit overlay rides along in the final screenshot.
			if (GEngine)
			{
				GEngine->Exec(ShotWorld, TEXT("stat unit"));
			}
			return;
		}
		if (bPerfSetup && PC)
		{
			// Hold the late clock: at elapsed=292 the round would
			// otherwise end (300s) mid-sample and swap in the
			// settlement screen's load instead of late gameplay.
			if (PerfPinElapsed > 0.0f && FlowGM)
			{
				FlowGM->DebugSetRoundElapsedSeconds(PerfPinElapsed);
			}
			// Pin viewpoint each tick (no input in offscreen session).
			if (APawn* Pawn = PC->GetPawn())
			{
				const FVector Pin = PerfPhase == 0
					? FVector(0.0f, -950.0f, 190.0f)
					: FVector(0.0f, 2050.0f, 190.0f);
				Pawn->SetActorLocation(Pin, false, nullptr, ETeleportType::TeleportPhysics);
			}
			// Moving-camera profile (2026-12-26): fullscreen-
			// equivalent pixels (116% = 1031x580) with a static
			// camera still read Frame ~14.9/GPU ~9.4ms vs the
			// user's late fullscreen 30.8/29.6ms, so pixel count
			// is not the gap. A static camera lets VSM shadow
			// pages and volumetric-fog history cache; gameplay
			// camera motion invalidates both every frame.
			// NIGHTMARE_CAPTURE_PERF_PAN=1 sweeps yaw +-70deg.
			const float BaseYaw = PerfPhase == 0 ? 90.0f : -90.0f;
			const float PanYaw = bPerfPan
				? BaseYaw + 70.0f * FMath::Sin(Elapsed * 0.9f)
				: BaseYaw;
			PC->SetControlRotation(FRotator(-4.0f, PanYaw, 0.0f));
			if (Elapsed >= PerfPhaseStart)
			{
				PerfSamplesMs.Add(DeltaTime * 1000.0f);
			}
			if (Elapsed >= PerfPhaseStart + 6.0f)
			{
				TArray<float> Sorted = PerfSamplesMs;
				Sorted.Sort();
				const int32 N = Sorted.Num();
				float Sum = 0.0f;
				for (float V : Sorted) { Sum += V; }
				UE_LOG(LogNightmareCapture, Display,
					TEXT("PERFCAP phase=%s frames=%d avgMs=%.2f p50Ms=%.2f p95Ms=%.2f maxMs=%.2f avgFps=%.1f"),
					PerfPhase == 0 ? TEXT("spawn") : TEXT("backyard"), N,
					N ? Sum / N : 0.0f,
					N ? Sorted[N / 2] : 0.0f,
					N ? Sorted[FMath::Min(N - 1, int32(N * 0.95f))] : 0.0f,
					N ? Sorted[N - 1] : 0.0f,
					N && Sum > 0.0f ? 1000.0f * N / Sum : 0.0f);
				PerfSamplesMs.Reset();
				++PerfPhase;
				PerfPhaseStart = Elapsed + 2.0f; // settle after teleport
				if (PerfPhase >= 2)
				{
					if (GEngine && GEngine->GameViewport)
					{
						FScreenshotRequest::RequestScreenshot(CapturePath, true, false);
					}
					UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);
					bActive = false;
					// Give the screenshot a beat before quitting.
					FTimerHandle QuitTimer;
					ShotWorld->GetTimerManager().SetTimer(QuitTimer, [ShotWorld]()
					{
						UKismetSystemLibrary::QuitGame(ShotWorld, nullptr, EQuitPreference::Quit, false);
					}, 1.5f, false);
				}
			}
			return;
		}
		return;
	}
	if (bFogView || bLabelView || bPlayerView)
	{
		UWorld* ViewWorld = GetWorld();
		if (!ViewWorld) { return; }
		if (!bViewSetup && Elapsed >= 1.0f)
		{
			ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(ViewWorld->GetAuthGameMode());
			APlayerController* PC = ViewWorld->GetFirstPlayerController();
			if (FlowGM && PC)
			{
				FlowGM->StartGameplay(PC);
				bViewSetup = true;
				ApplyFogVariant(ViewWorld, true);
				// Keep the proof frame clean: no companion collect
				// toast, no enemy wandering into the pinned pawn.
				for (TActorIterator<ANightmareCompanionActor> It(ViewWorld); It; ++It)
				{
					It->SetGameplayFrozen(true);
				}
				for (TActorIterator<ANightmareEnemyActor> It(ViewWorld); It; ++It)
				{
					It->SetGameplayFrozen(true);
				}
				if (bLabelView && !bPickupRowSpawned)
				{
					bPickupRowSpawned = true;
					SpawnPickupVerificationRow(ViewWorld);
				}
			}
			return;
		}
		if (bViewSetup && !bViewShotRequested)
		{
			// Log once on the screenshot tick so the recorded fog
			// values are the values in the frame, not just setup.
			ApplyFogVariant(ViewWorld, Elapsed >= CaptureDelay);
			// Pin the possessed pawn + control rotation every tick so
			// the player camera (which label billboards aim at) and
			// the viewport shot share one known south-of-subject,
			// facing-north viewpoint.
			if (APlayerController* PC = ViewWorld->GetFirstPlayerController())
			{
				if (APawn* Pawn = PC->GetPawn())
				{
					const bool bAdsSeq = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_ADSSEQ")) == TEXT("1");
					static bool bAdsSeqPinned = false;
					static float AdsSeqLogAt = 0.0f;
					if (bAdsSeq && bAdsSeqPinned)
					{
						// Sustained movement: real input, no pinning;
						// log pawn/camera/anim to prove ADS + follow.
						// NIGHTMARE_CAPTURE_ADSDIR=F/L/R/B/J (J=jump).
						const FRotator YawRot(0.0f, PC->GetControlRotation().Yaw, 0.0f);
						const FString AdsDir = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_ADSDIR"));
						const FVector Fwd = YawRot.Vector();
						const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
						FVector MoveDir = Fwd;
						if (AdsDir == TEXT("L")) { MoveDir = -Right; }
						else if (AdsDir == TEXT("R")) { MoveDir = Right; }
						else if (AdsDir == TEXT("B")) { MoveDir = -Fwd; }
						Pawn->AddMovementInput(MoveDir, 1.0f);
						static bool bAdsJumped = false;
						if (AdsDir == TEXT("J") && !bAdsJumped && Elapsed >= 6.0f)
						{
							bAdsJumped = true;
							if (ACharacter* Ch = Cast<ACharacter>(Pawn)) { Ch->Jump(); }
						}
						if (Elapsed >= AdsSeqLogAt)
						{
							AdsSeqLogAt = Elapsed + 1.0f;
							ANightmareDevCharacter* Dev = Cast<ANightmareDevCharacter>(Pawn);
							UE_LOG(LogNightmareCapture, Display,
								TEXT("ADSCAP dir=%s t=%.1f pawn=%s cam=%s speed=%.0f vz=%.0f anim=%s"),
								*AdsDir, Elapsed, *Pawn->GetActorLocation().ToCompactString(),
								PC->PlayerCameraManager ? *PC->PlayerCameraManager->GetCameraLocation().ToCompactString() : TEXT("<none>"),
								Pawn->GetVelocity().Size2D(), Pawn->GetVelocity().Z,
								Dev ? *Dev->GetCurrentAnimName() : TEXT("<none>"));
						}
					}
					else
					{
						const FVector PawnLoc = bPlayerView ? CaptureLocation : (bLabelView
							? FVector(400.0f, -950.0f, 190.0f)
							: FVector(0.0f, -700.0f, 190.0f));
						Pawn->SetActorLocation(PawnLoc, false, nullptr,
							ETeleportType::TeleportPhysics);
						bAdsSeqPinned = true;
					}
					if (bPlayerView && bFirstPersonView)
					{
						if (ANightmareDevCharacter* DevPawn = Cast<ANightmareDevCharacter>(Pawn))
						{
							DevPawn->SetCameraViewMode(ENightmareCameraViewMode::FirstPerson);
						}
					}
					PC->SetControlRotation(bPlayerView ? CaptureRotation : FRotator(bLabelView ? -8.0f : -4.0f, 90.0f, 0.0f));
				}
			}
			if (Elapsed >= CaptureDelay)
			{
				bViewShotRequested = true;
				ViewQuitAt = Elapsed + 1.5f;
				if (APlayerController* PC = ViewWorld->GetFirstPlayerController())
				{
					const FVector CamLoc = PC->PlayerCameraManager
						? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
					const FRotator CamRot = PC->PlayerCameraManager
						? PC->PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator;
					UE_LOG(LogNightmareCapture, Display,
						TEXT("%s pawn=%s playerCam=%s camRot=%s"),
						bLabelView ? TEXT("LABELCAP") : TEXT("FOGCAP"),
						PC->GetPawn() ? *PC->GetPawn()->GetActorLocation().ToCompactString() : TEXT("<none>"),
						*CamLoc.ToCompactString(), *CamRot.ToCompactString());
				}
				if (GEngine && GEngine->GameViewport)
				{
					FScreenshotRequest::RequestScreenshot(CapturePath, true, false);
					UE_LOG(LogNightmareCapture, Display,
						TEXT("%s screenshot requested %s"),
						bLabelView ? TEXT("LABELCAP") : TEXT("FOGCAP"), *CapturePath);
				}
			}
			return;
		}
		if (bViewShotRequested && Elapsed >= ViewQuitAt)
		{
			UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);
			bActive = false;
			UKismetSystemLibrary::QuitGame(ViewWorld, nullptr, EQuitPreference::Quit, false);
		}
		return;
	}
	// Spawn the pickup row early so its textures stream in before the
	// capture; spawning at capture time rendered can/spray white.
	if (bPickupRow && !bPickupRowSpawned && Elapsed >= 0.5f && GetWorld())
	{
		bPickupRowSpawned = true;
		SpawnPickupVerificationRow(GetWorld());
	}
	if (bAnimRow && !bAnimRowSpawned && Elapsed >= 0.5f && GetWorld())
	{
		bAnimRowSpawned = true;
		SpawnAnimVerificationRow(GetWorld());
	}
	if (bCompanionRow && !bCompanionRowSpawned && Elapsed >= 0.5f && GetWorld())
	{
		bCompanionRowSpawned = true;
		SpawnCompanionVerificationRow(GetWorld());
	}
	if (bNoFog && GetWorld())
	{
		// Gameplay fog density 0.50 is opaque past ~15m; a layout shot
		// from the road would be a black frame. Capture only.
		for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
		{
			if (UExponentialHeightFogComponent* Fog = It->GetComponent())
			{
				Fog->SetFogDensity(0.0f);
				Fog->bEnableVolumetricFog = false;
			}
		}
	}
	if (bNoFog && !bWorkLightsSpawned && Elapsed >= 0.5f && GetWorld())
	{
		bWorkLightsSpawned = true;
		// Camera work light: overhead points leave porch/interior
		// subjects black (verified 2026-12-26 round 4).
		if (APointLight* CamLight = GetWorld()->SpawnActor<APointLight>(
			APointLight::StaticClass(),
			CaptureLocation + FVector(0.0f, 0.0f, 90.0f), FRotator::ZeroRotator))
		{
			if (UPointLightComponent* Light = Cast<UPointLightComponent>(CamLight->GetLightComponent()))
			{
				Light->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
				Light->SetIntensity(90000.0f);
				Light->SetAttenuationRadius(3600.0f);
				Light->SetCastShadows(false);
			}
		}
		for (float X = -3000.0f; X <= 3000.0f; X += 3000.0f)
		{
			for (float Y = -2500.0f; Y <= 1500.0f; Y += 2000.0f)
			{
				if (APointLight* WorkLight = GetWorld()->SpawnActor<APointLight>(
					APointLight::StaticClass(), FVector(X, Y, 1100.0f), FRotator::ZeroRotator))
				{
					if (UPointLightComponent* Light = Cast<UPointLightComponent>(WorkLight->GetLightComponent()))
					{
						Light->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
						Light->SetIntensity(300000.0f);
						Light->SetAttenuationRadius(4200.0f);
						Light->SetCastShadows(false);
					}
				}
			}
		}
	}
	if (bNoFog && bWorkLightsSpawned && !bCaptureSunSpawned && GetWorld())
	{
		bCaptureSunSpawned = true;
		// Layout proof light only: overhead points alone blew out roofs
		// and left every wall black, so walls could not be judged.
		if (ADirectionalLight* Sun = GetWorld()->SpawnActor<ADirectionalLight>(
			ADirectionalLight::StaticClass(), FVector(0, 0, 3000), FRotator(-45.0f, 35.0f, 0.0f)))
		{
			if (UDirectionalLightComponent* SunComp =
				Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				SunComp->SetIntensity(2.2f);
				SunComp->SetCastShadows(false);
			}
		}
		for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
		{
			if (USkyLightComponent* Sky = It->GetLightComponent())
			{
				Sky->SetIntensity(1.6f);
			}
		}
		if (GEngine)
		{
			GEngine->Exec(GetWorld(), TEXT("r.Streaming.PoolSize 2000"));
		}
	}
	if (bAnimRow && bAnimRowSpawned && !bAnimSampled && Elapsed >= 2.37f)
	{
		bAnimSampled = true;
		SampleAnimBones(TEXT("t0"));
	}
	if (bHudShot)
	{
		UWorld* HudWorld = GetWorld();
		if (!HudWorld) { return; }
		if (!bHudSetup && Elapsed >= 1.0f)
		{
			ANightmareFlowGameMode* FlowGM = Cast<ANightmareFlowGameMode>(HudWorld->GetAuthGameMode());
			APlayerController* PC = HudWorld->GetFirstPlayerController();
			if (FlowGM && PC)
			{
				// Batch 2 HUD proof: full teammate ledger (3 rows).
				// Spectator proof: one companion who outlives the player.
				FlowGM->SetCompanionCount(bSpectatorShot ? 1 : 3);
				FlowGM->StartGameplay(PC);
				bHudSetup = true;
				HudShotAt = Elapsed + (bPossessShot ? 10.0f : (bSpectatorShot ? 4.0f : 2.0f));
			}
			return;
		}
		if (bHudSetup && bSpectatorShot && !bHudShotRequested && Elapsed >= HudShotAt - (bPossessShot ? 7.0f : 1.2f))
		{
			// Kill the player; companion stays topped up so the round
			// must continue in spectator instead of settling.
			for (TActorIterator<ANightmareCompanionActor> It(HudWorld); It; ++It)
			{
				if (UNightmareStaminaComponent* Stamina = It->GetStamina())
				{
					Stamina->SetStaminaDrainPerSecond(0.0f);
					Stamina->ResetStamina();
				}
				// Capture-only freeze so the companion stays in the
				// spectator's opening frame for the screenshot.
				It->SetGameplayFrozen(true);
			}
			if (ANightmareDevCharacter* Player = Cast<ANightmareDevCharacter>(
				HudWorld->GetFirstPlayerController() ? HudWorld->GetFirstPlayerController()->GetPawn() : nullptr))
			{
				if (UNightmareStaminaComponent* Stamina = Player->GetNightmareStamina())
				{
					Stamina->ApplyDelta(-10000.0f);
				}
				UE_LOG(LogNightmareCapture, Display, TEXT("SPECTATORCAP player killed, companion alive"));
			}
			bHudShotRequested = true;
			return;
		}
		if (bHudSetup && !bHudShotRequested && Elapsed >= HudShotAt - 1.0f)
		{
			// Fill inventory + toast one second before the shot.
			if (ANightmareDevCharacter* Player = Cast<ANightmareDevCharacter>(
				HudWorld->GetFirstPlayerController() ? HudWorld->GetFirstPlayerController()->GetPawn() : nullptr))
			{
				if (UNightmareInventoryComponent* Inv = Player->GetInventory())
				{
					Inv->ClearAll();
					auto AddItem = [Inv](ENightmareItemEffectType Type, float V1, float V2)
					{
						FNightmareItemDef Def;
						Def.EffectType = Type;
						Def.InteractMode = ENightmareItemInteractMode::HoldToUse;
						Def.EffectDuration = 6.0f;
						Def.StaminaDeltaOnUse = V1;
						Def.SpeedMultiplier = V1;
						Def.JumpHeightMultiplier = V1;
						Def.GravityScale = V2;
						UNightmareItemInstance* Item = NewObject<UNightmareItemInstance>(Inv);
						Item->InitializeFromDef(Def);
						Inv->TryAddItem(Item);
					};
					AddItem(ENightmareItemEffectType::Stamina, 25.0f, 1.0f);
					AddItem(ENightmareItemEffectType::Speed, 0.40f, 1.0f);
					AddItem(ENightmareItemEffectType::Jump, 1.60f, 0.80f);
				}
				Player->SelectInventorySlot(0);
				Player->ShowHudToast(TEXT("撿到 醫療箱 +STA +25（按 1/2/3 直接使用）"),
					NightmareItemPresentation::BeneficialColor());
				if (FPlatformMisc::GetEnvironmentVariable(
						TEXT("NIGHTMARE_CAPTURE_HUD_ANNOUNCE")) == TEXT("1"))
				{
					Player->ShowHudAnnouncement(TEXT("狂潮"),
						TEXT("剩餘 2:30"), FLinearColor(0.85f, 0.25f, 0.18f, 1.0f));
					UE_LOG(LogNightmareCapture, Display, TEXT("HUDCAP announcement shown"));
				}
				UE_LOG(LogNightmareCapture, Display, TEXT("HUDCAP inventory filled + toast shown"));
			}
			bHudShotRequested = true;
			return;
		}
		if (bPossessShot && bHudShotRequested && !bPossessGrabStarted
			&& Elapsed >= HudShotAt - (bGrabFeedbackShot ? 1.6f : 5.0f))
		{
			// Possession proof: spectator grabs the companion and
			// channels possession (3s), screenshot after HUD swap.
			bPossessGrabStarted = true;
			APlayerController* PC = HudWorld->GetFirstPlayerController();
			ANightmareSpectatorPawn* Spec = PC
				? Cast<ANightmareSpectatorPawn>(PC->GetPawn()) : nullptr;
			AActor* Target = nullptr;
			if (bPossessEnemyShot)
			{
				// Enemy veins proof (PIE 2026-12-30): pin a Hover
				// enemy in front of the spectator, companions frozen
				// far away so nothing shoots the borrowed body.
				for (TActorIterator<ANightmareCompanionActor> It(HudWorld); It; ++It)
				{
					It->SetActorLocation(FVector(2500.0f, -1700.0f, It->GetActorLocation().Z));
				}
				for (TActorIterator<ANightmareEnemyActor> It(HudWorld); It; ++It)
				{
					if (It->IsDespawned()) { continue; }
					if (!Target)
					{
						Target = *It;
						It->SetLocomotionType(ENightmareEnemyLocomotionType::Hover);
						It->SetActorLocation(FVector(120.0f, -1000.0f, 450.0f));
					}
					else
					{
						It->SetGameplayFrozen(true);
						It->SetActorLocation(FVector(-2500.0f, -1700.0f, It->GetActorLocation().Z));
					}
				}
			}
			else
			{
				for (TActorIterator<ANightmareCompanionActor> It(HudWorld); It; ++It)
				{
					Target = *It;
					break;
				}
			}
			if (Spec && Target)
			{
				FVector TL = Target->GetActorLocation();
				Spec->SetActorLocation(FVector(TL.X - 250.0f, TL.Y, TL.Z + 150.0f));
				PC->SetControlRotation(FRotator(-15.0f, 0.0f, 0.0f));
				Spec->ServerSetGrabHeld(true);
				Spec->ServerSetPossessHeld(true);
				UE_LOG(LogNightmareCapture, Display,
					TEXT("POSSESSCAP grab+possess started"));
			}
			else
			{
				UE_LOG(LogNightmareCapture, Warning,
					TEXT("POSSESSCAP no spectator/target spec=%d target=%d"),
					Spec ? 1 : 0, Target ? 1 : 0);
			}
		}
		if (bPunchFeedbackShot && bHudShotRequested && PunchCaptureStage < 3
			&& Elapsed >= HudShotAt - (PunchCaptureStage == 0 ? 1.0f
				: (PunchCaptureStage == 1 ? 0.55f : 0.25f)))
		{
			// Punch sequence proof: stage 0 teleports high above the
			// nearest pickup (raw 3D >550cm, the old punch rule's
			// dead zone), stage 1 logs BREAK availability lit at
			// that height then punches, stage 2 punches again;
			// screenshot during the second hit's shake/flash window
			// with the BREAK [2/3] count lit bottom-centre.
			APlayerController* PC = HudWorld->GetFirstPlayerController();
			ANightmareSpectatorPawn* Spec = PC
				? Cast<ANightmareSpectatorPawn>(PC->GetPawn()) : nullptr;
			ANightmarePickupActor* Pickup = nullptr;
			float BestD = 1.0e9f;
			for (TActorIterator<ANightmarePickupActor> It(HudWorld); It; ++It)
			{
				if (It->IsCollected()) { continue; }
				const float D = Spec
					? FVector::Dist(Spec->GetActorLocation(), It->GetActorLocation()) : 0.0f;
				if (D < BestD) { BestD = D; Pickup = *It; }
			}
			if (Spec && Pickup)
			{
				const FVector PL = Pickup->GetActorLocation();
				if (PunchCaptureStage == 0)
				{
					// Isolate the item: characters far away so the
					// shot proves BREAK lighting, not priority
					// (priority is unit-tested in Observer spec).
					for (TActorIterator<ANightmareCompanionActor> It(HudWorld); It; ++It)
					{
						It->SetActorLocation(FVector(2500.0f, -1700.0f, It->GetActorLocation().Z));
					}
					for (TActorIterator<ANightmareEnemyActor> It(HudWorld); It; ++It)
					{
						It->SetGameplayFrozen(true);
						It->SetActorLocation(FVector(-2500.0f, -1700.0f, It->GetActorLocation().Z));
					}
					// 260cm horizontal + 520cm up: raw 3D 581cm.
					Spec->SetActorLocation(FVector(PL.X - 260.0f, PL.Y, PL.Z + 520.0f));
					PC->SetControlRotation(FRotator(-52.0f, 0.0f, 0.0f));
					UE_LOG(LogNightmareCapture, Display,
						TEXT("PUNCHCAP positioned high above pickup rawDist=%.0f"),
						FVector::Dist(Spec->GetActorLocation(), PL));
				}
				else
				{
					UE_LOG(LogNightmareCapture, Display,
						TEXT("PUNCHCAP punch %d breakAvailable=%d grabAvailable=%d pickupHitsBefore=%d"),
						PunchCaptureStage, Spec->IsPunchAvailableForHud() ? 1 : 0,
						Spec->IsGrabAvailableForHud() ? 1 : 0,
						Pickup->GetObserverPunchHits());
					Spec->ServerSetGrabHeld(true);
				}
			}
			++PunchCaptureStage;
		}
		if (bSpectatorShot && bHudShotRequested && !bSpectatorToastShown
			&& Elapsed >= HudShotAt - 0.6f)
		{
			// Proof companion toasts reach the spectator HUD: fire the
			// real announce path after the player is dead.
			bSpectatorToastShown = true;
			for (TActorIterator<ANightmareCompanionActor> It(HudWorld); It; ++It)
			{
				FNightmareItemDef Def;
				Def.EffectType = ENightmareItemEffectType::Stamina;
				Def.StaminaDeltaOnUse = 25.0f;
				It->AnnounceItemAction(TEXT("GOT"), TEXT("撿到"), Def);
				UE_LOG(LogNightmareCapture, Display,
					TEXT("SPECTATORCAP companion toast fired while spectating"));
				break;
			}
		}
		if (bHudShotRequested && !bCaptured && Elapsed >= HudShotAt)
		{
			bCaptured = true;
			if (GEngine && GEngine->GameViewport)
			{
				// bShowUI=true: HUD verification needs UMG in the shot.
				FScreenshotRequest::RequestScreenshot(CapturePath, true, false);
				UE_LOG(LogNightmareCapture, Display, TEXT("HUDCAP screenshot requested %s"), *CapturePath);
			}
			// Give the screenshot a few frames to flush, then quit via timer-less delay flag.
			HudShotAt = Elapsed + 1.5f;
			CaptureDelay = HudShotAt;
		}
		if (bCaptured && Elapsed >= CaptureDelay)
		{
			UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);
			bActive = false;
			UKismetSystemLibrary::QuitGame(HudWorld, nullptr, EQuitPreference::Quit, false);
		}
		return;
	}
	if (bAnimRow && !bWeaponRow && GaspCaptureMode == 0 && bAnimRowSpawned && !bJumpStarted && GetWorld()
		&& Elapsed >= CaptureDelay - 0.55f)
	{
		// Real Jump() on the leftmost preview player (no AnimPreviewSpeed,
		// so airborne state drives the jump clip) timed so the shot lands
		// near apex in the tuck phase; ANIMCAP t1 logs the clip name.
		for (TActorIterator<ANightmareDevCharacter> It(GetWorld()); It; ++It)
		{
			if (FMath::Abs(It->GetActorLocation().Y + 850.0f) > 60.0f
				|| FMath::Abs(It->GetActorLocation().X + 560.0f) > 60.0f)
			{
				continue;
			}
			// Jump() needs a controller-driven movement tick; the
			// unpossessed preview pawn never leaves the ground
			// (verified in capture log: Z unchanged, Aim clip).
			// LaunchCharacter sets falling velocity directly, which
			// is the same airborne state the jump clip scrubs from.
			It->LaunchCharacter(FVector(0.0f, 0.0f, 700.0f), false, true);
			bJumpStarted = true;
			UE_LOG(LogNightmareCapture, Display,
				TEXT("JUMPCAP jump started loc=%s"), *It->GetActorLocation().ToCompactString());
		}
	}
	if (bWeaponRow && bAnimRowSpawned && GetWorld() && FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_WEAPON_POSE")) != TEXT("1"))
	{
		// Roll the run-preview player mid-roll at capture time and fire
		// the walk-preview player's rifle just before the shot so the
		// muzzle flash is in frame.
		for (TActorIterator<ANightmareDevCharacter> It(GetWorld()); It; ++It)
		{
			if (FMath::Abs(It->GetActorLocation().Y + 850.0f) > 120.0f) { continue; }
			if (!bWeaponRolled && Elapsed >= CaptureDelay - RollCaptureOffset
				&& It->GetActorLocation().X > -300.0f && It->GetActorLocation().X < 0.0f)
			{
				bWeaponRolled = It->TryStartRoll(FVector(1, 0, 0));
				UE_LOG(LogNightmareCapture, Display, TEXT("WEAPONCAP roll started=%d loc=%s"),
					bWeaponRolled ? 1 : 0, *It->GetActorLocation().ToCompactString());
			}
			if (!bWeaponFired && Elapsed >= CaptureDelay - 0.04f
				&& It->GetActorLocation().X < -300.0f)
			{
				if (UNightmareWeaponComponent* Weapon = It->GetWeapon())
				{
					Weapon->PlayFireFX(FVector(1, 0, 0));
					bWeaponFired = true;
					UE_LOG(LogNightmareCapture, Display,
						TEXT("WEAPONCAP fire parts=%d muzzle=%s anim=%s"),
						Weapon->GetPartCount(), *Weapon->GetMuzzleLocation().ToCompactString(),
						*It->GetCurrentAnimName());
				}
			}
		}
	}
	// Let the level, lighting and shader compilation settle first.
	if (Elapsed < CaptureDelay)
	{
		return;
	}
	if (bCompanionRow && bCompanionRowSpawned)
	{
		for (TActorIterator<ANightmareCompanionActor> It(GetWorld()); It; ++It)
		{
			UE_LOG(LogNightmareCapture, Display,
				TEXT("COMPANIONCAP final slot=%d loc=%s vel=%s anim=%s"),
				It->GetSlotIndex(), *It->GetActorLocation().ToString(),
				*It->GetVelocity().ToString(), *It->GetCurrentAnimName());
		}
	}
	if (bAnimRow && bAnimSampled)
	{
		SampleAnimBones(TEXT("t1"));
	}
	bCaptured = true;

	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogNightmareCapture, Error, TEXT("CAPTURE FAIL no world"));
		bActive = false;
		return;
	}


	UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>(this);
	RenderTarget->RenderTargetFormat = RTF_RGBA8;
	RenderTarget->InitAutoFormat(1280, 720);
	RenderTarget->UpdateResourceImmediate(true);

	ASceneCapture2D* CaptureActor = World->SpawnActor<ASceneCapture2D>(
		ASceneCapture2D::StaticClass(), CaptureLocation, CaptureRotation);
	if (!CaptureActor)
	{
		UE_LOG(LogNightmareCapture, Error, TEXT("CAPTURE FAIL spawn"));
		bActive = false;
		return;
	}

	// Art captures need readable light regardless of the level's night setup.

	USceneCaptureComponent2D* CaptureComp = CaptureActor->GetCaptureComponent2D();
	CaptureComp->TextureTarget = RenderTarget;
	CaptureComp->CaptureSource = SCS_FinalColorLDR;
	// Verification rows (pickups/anim) need readable subjects; the L4D2
	// fog density would hide them at capture distance.
	CaptureComp->ShowFlags.SetFog(!(bPickupRow || bAnimRow || bCompanionRow || bNoFog));
	CaptureComp->ShowFlags.SetAtmosphere(true);
	CaptureComp->bCaptureEveryFrame = false;
	CaptureComp->bCaptureOnMovement = false;
	// The level is night-lit; manual exposure keeps art captures readable.
	CaptureComp->PostProcessBlendWeight = 1.0f;
	CaptureComp->PostProcessSettings.bOverride_AutoExposureMethod = true;
	CaptureComp->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	CaptureComp->PostProcessSettings.bOverride_AutoExposureBias = true;
	CaptureComp->PostProcessSettings.AutoExposureBias = bNoFog ? 2.8f : ((bPickupRow || bWeaponRow) ? 1.6f : 6.0f);
	if (bPickupRow || bNoFog)
	{
		// Verification shots: no vignette/grain hiding the subject.
		CaptureComp->PostProcessSettings.bOverride_VignetteIntensity = true;
		CaptureComp->PostProcessSettings.VignetteIntensity = 0.0f;
		CaptureComp->PostProcessSettings.bOverride_FilmGrainIntensity = true;
		CaptureComp->PostProcessSettings.FilmGrainIntensity = 0.0f;
	}
	APointLight* ShotLight = nullptr;
	if (FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOLIGHT")) != TEXT("1"))
	{
		ShotLight = SpawnCaptureOnlyLight(World, CaptureLocation);
	}
	if (bBulletShot)
	{
		int32 Alive = 0;
		for (TActorIterator<ANightmareProjectileActor> It(World); It; ++It)
		{
			++Alive;
			UE_LOG(LogNightmareCapture, Display,
				TEXT("BULLETCAP alive loc=%s hidden=%d consumed=%d"),
				*It->GetActorLocation().ToCompactString(),
				It->IsHidden() ? 1 : 0, It->IsConsumed() ? 1 : 0);
		}
		UE_LOG(LogNightmareCapture, Display, TEXT("BULLETCAP aliveCount=%d"), Alive);
	}
	CaptureComp->CaptureScene();
	if (ShotLight) { ShotLight->Destroy(); }

	UKismetRenderingLibrary::ExportRenderTarget(World, RenderTarget, FPaths::GetPath(CapturePath), FPaths::GetCleanFilename(CapturePath));
	UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);

	bActive = false;
	UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
}


void UNightmareCaptureSubsystem::SpawnPickupVerificationRow(UWorld* World)
{
	// Lot pad top is Z=100 (GS_LotPad). Pickups hover 120cm above it,
	// matching ANightmareItemSpawner::HoverHeight over a ground-level
	// spawner, so the shot judges real hover/size vs the 180cm column.
	const float GroundZ = 100.0f;
	const float HoverZ = GroundZ + 120.0f;
	// Work light so materials read in the night scene.
	if (APointLight* WorkLight = World->SpawnActor<APointLight>(
		APointLight::StaticClass(), FVector(400.0f, -880.0f, 520.0f), FRotator::ZeroRotator))
	{
		if (UPointLightComponent* Light = Cast<UPointLightComponent>(WorkLight->GetLightComponent()))
		{
			Light->SetLightColor(FLinearColor(1.0f, 0.92f, 0.8f));
			Light->SetIntensity(120000.0f);
			Light->SetAttenuationRadius(2000.0f);
		}
	}
	struct FRow { ENightmareItemEffectType Effect; const TCHAR* Name; float X; bool bSetDef; };
	const FRow Rows[] = {
		// Level-placed simulation: no SetItemDef, BeginPlay alone must
		// replace the constructor cube with the default (Stamina) prop.
		{ ENightmareItemEffectType::Stamina, TEXT("LevelPlacedDefault"), 70.0f, false },
		{ ENightmareItemEffectType::Stamina, TEXT("Stamina"), 290.0f, true },
		{ ENightmareItemEffectType::Speed,   TEXT("Speed"),    510.0f, true },
		{ ENightmareItemEffectType::Jump,    TEXT("Jump"),     730.0f, true },
	};
	for (const FRow& Row : Rows)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmarePickupActor* Pickup = World->SpawnActor<ANightmarePickupActor>(
			ANightmarePickupActor::StaticClass(), FVector(Row.X, -650.0f, HoverZ), FRotator(0.0f, 180.0f, 0.0f), Params);
		if (!Pickup)
		{
			UE_LOG(LogNightmareCapture, Error, TEXT("PICKUPCAP %s SPAWN FAIL"), Row.Name);
			continue;
		}
		if (Row.bSetDef)
		{
			// Explicit rolled values so the shot proves buff/debuff
			// labels: harmful stamina, beneficial speed, harmful jump.
			FNightmareItemDef Def;
			Def.EffectType = Row.Effect;
			Def.StaminaDeltaOnUse = -18.0f;
			Def.SpeedMultiplier = 1.60f;
			Def.JumpHeightMultiplier = 0.50f;
			Def.GravityScale = 2.00f;
			Def.EffectDuration = 8.0f;
			Pickup->SetItemDef(Def);
		}
		{
			const FNightmareItemPresentation Pres =
				NightmareItemPresentation::Describe(Pickup->GetItemDef());
			UE_LOG(LogNightmareCapture, Display,
				TEXT("PICKUPCAP %s label=%s beneficial=%d harmful=%d color=%s"),
				Row.Name, *Pres.Label, Pres.bBeneficial ? 1 : 0,
				Pres.bHarmful ? 1 : 0, *Pres.Color.ToString());
		}
		Pickup->SetGameplayFrozen(true); // freeze yaw spin for a readable shot
		TArray<UStaticMeshComponent*> Meshes;
		Pickup->GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* Comp : Meshes)
		{
			UStaticMesh* Mesh = Comp->GetStaticMesh();
			const FBoxSphereBounds B = Comp->Bounds;
			UMaterialInterface* Mat = Comp->GetMaterial(0);
			UE_LOG(LogNightmareCapture, Display,
				TEXT("PICKUPCAP %s mesh=%s mat=%s visible=%d hidden=%d actor=%s scale=%s worldOrigin=%s worldExtent=%s bottomZ=%.1f topZ=%.1f groundZ=%.1f"),
				Row.Name,
				Mesh ? *Mesh->GetPathName() : TEXT("<none>"),
				Mat ? *Mat->GetPathName() : TEXT("<none>"),
				Comp->IsVisible() ? 1 : 0, Comp->bHiddenInGame ? 1 : 0,
				*Pickup->GetActorLocation().ToString(),
				*Comp->GetRelativeScale3D().ToString(),
				*B.Origin.ToString(), *B.BoxExtent.ToString(),
				B.Origin.Z - B.BoxExtent.Z, B.Origin.Z + B.BoxExtent.Z, GroundZ);
		}
	}

	// 180cm-tall reference column (player height) at the row's right end.
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AStaticMeshActor* Ref = World->SpawnActor<AStaticMeshActor>(
			AStaticMeshActor::StaticClass(), FVector(900.0f, -650.0f, GroundZ + 90.0f), FRotator::ZeroRotator, Params))
		{
			Ref->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Ref->GetStaticMeshComponent()->SetStaticMesh(Cube);
			Ref->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ref->SetActorScale3D(FVector(0.35f, 0.35f, 1.8f));
			UE_LOG(LogNightmareCapture, Display, TEXT("PICKUPCAP reference column 180cm at x=900"));
		}
	}

	// Probe candidate multi-part meshes: bounds origin sign resolves the
	// glTF->UE axis mapping needed to assemble lid/handle/latch (and the
	// spray pipe/tape) with correct relative offsets.
	const TCHAR* PartPaths[] = {
		TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box.medical_box"),
		TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_lid.medical_box_lid"),
		TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_handle.medical_box_handle"),
		TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_latch.medical_box_latch"),
		TEXT("/Game/Art/Props/medical_box/medical_box_1k/StaticMeshes/medical_box_latch_rings.medical_box_latch_rings"),
		TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_tin.lubricant_spray_tin"),
		TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_pipe.lubricant_spray_pipe"),
		TEXT("/Game/Art/Props/lubricant_spray/lubricant_spray_1k/StaticMeshes/lubricant_spray_tape.lubricant_spray_tape"),
		TEXT("/Game/Art/Props/can_rusted/can_rusted_1k/StaticMeshes/can_rusted_1k.can_rusted_1k"),
	};
	for (const TCHAR* Path : PartPaths)
	{
		if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path))
		{
			const FBoxSphereBounds B = Mesh->GetBounds();
			UE_LOG(LogNightmareCapture, Display, TEXT("PICKUPCAP part OK %s origin=%s extent=%s"),
				Path, *B.Origin.ToString(), *B.BoxExtent.ToString());
		}
		else
		{
			UE_LOG(LogNightmareCapture, Warning, TEXT("PICKUPCAP part MISSING %s"), Path);
		}
	}
}

void UNightmareCaptureSubsystem::SpawnAnimVerificationRow(UWorld* World)
{
	if (GaspCaptureMode > 0)
	{
		// Batch 3 GASP verification rows on the lot pad (Y=-850,
		// facing +X like the anim row). Preview velocity/crouch/
		// fall/land overrides hold each state; GASPCAP logs the
		// selected clip per pawn so direction semantics are
		// checkable from the log as well as the image.
		const float GaspGroundZ = 100.0f;
		for (const float LightX : {-910.0f, -260.0f, 390.0f, 910.0f})
		{
			if (APointLight* WorkLight = World->SpawnActor<APointLight>(
				APointLight::StaticClass(), FVector(LightX, -1150.0f, 520.0f), FRotator::ZeroRotator))
			{
				if (UPointLightComponent* Light = Cast<UPointLightComponent>(WorkLight->GetLightComponent()))
				{
					Light->SetLightColor(FLinearColor(1.0f, 0.9f, 0.75f));
					Light->SetIntensity(90000.0f);
					Light->SetAttenuationRadius(2200.0f);
				}
			}
		}
		auto SpawnGasp = [&](float X, const TCHAR* Label,
			const FVector& PreviewVelocity, float HeightOffset = 90.0f)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmareDevCharacter* Player = World->SpawnActor<ANightmareDevCharacter>(
				ANightmareDevCharacter::StaticClass(),
				FVector(X, -850.0f, GaspGroundZ + HeightOffset),
				FRotator(0, 0, 0), Params);
			if (Player)
			{
				if (!PreviewVelocity.IsNearlyZero())
				{
					Player->SetAnimPreviewVelocity(PreviewVelocity);
				}
				UE_LOG(LogNightmareCapture, Display,
					TEXT("GASPCAP spawn %s x=%.0f gasp=%d skeletal=%d"),
					Label, X, Player->IsGaspLocomotionAvailable() ? 1 : 0,
					Player->IsSkeletalVisualActive() ? 1 : 0);
			}
			return Player;
		};
		if (GaspCaptureMode == 1)
		{
			// 8 run directions at full CMC speed, actor facing +X:
			// F FL LL BL B BR RR FR left to right.
			const float Diag = 424.3f;
			SpawnGasp(-910.0f, TEXT("run_F"), FVector(600, 0, 0));
			SpawnGasp(-650.0f, TEXT("run_FL"), FVector(Diag, -Diag, 0));
			SpawnGasp(-390.0f, TEXT("run_LL"), FVector(0, -600, 0));
			SpawnGasp(-130.0f, TEXT("run_BL"), FVector(-Diag, -Diag, 0));
			SpawnGasp(130.0f, TEXT("run_B"), FVector(-600, 0, 0));
			SpawnGasp(390.0f, TEXT("run_BR"), FVector(-Diag, Diag, 0));
			SpawnGasp(650.0f, TEXT("run_RR"), FVector(0, 600, 0));
			SpawnGasp(910.0f, TEXT("run_FR"), FVector(Diag, Diag, 0));
		}
		else
		{
			SpawnGasp(-780.0f, TEXT("idle"), FVector::ZeroVector);
			if (ANightmareDevCharacter* Crouch = SpawnGasp(-520.0f,
				TEXT("crouch_idle"), FVector::ZeroVector))
			{
				Crouch->SetAnimPreviewCrouch(true);
			}
			if (ANightmareDevCharacter* Fall = SpawnGasp(-260.0f,
				TEXT("fall"), FVector::ZeroVector, 260.0f))
			{
				Fall->SetAnimPreviewJumpVelocity(-600.0f);
			}
			if (ANightmareDevCharacter* Land = SpawnGasp(0.0f,
				TEXT("land"), FVector::ZeroVector))
			{
				Land->SetAnimPreviewLandAlpha(0.35f);
			}
			SpawnGasp(260.0f, TEXT("walk_F"), FVector(220, 0, 0));
			SpawnGasp(520.0f, TEXT("walk_LL"), FVector(0, -220, 0));
			SpawnGasp(780.0f, TEXT("walk_B"), FVector(-220, 0, 0));
		}
		return;
	}
	// Lot pad top is Z=100. Row along X at Y=-850 on the open lot in
	// front of the pump islands (Y=-550 put the enemies behind the
	// pumps from the capture camera), facing +X (profile to a camera
	// at Y~-1350 looking +Y). Preview drivers hold each clip state
	// without gameplay input; collision/gameplay are untouched.
	const float GroundZ = 100.0f;
	// Work lights so the verification row is readable in the night scene
	// (one over the players, one over the enemy pair).
	for (const float LightX : {-560.0f, 0.0f, 300.0f})
	{
		if (APointLight* WorkLight = World->SpawnActor<APointLight>(
			APointLight::StaticClass(), FVector(LightX, -1080.0f, 480.0f), FRotator::ZeroRotator))
		{
			if (UPointLightComponent* Light = Cast<UPointLightComponent>(WorkLight->GetLightComponent()))
			{
				Light->SetLightColor(FLinearColor(1.0f, 0.9f, 0.75f));
				Light->SetIntensity(60000.0f);
				Light->SetAttenuationRadius(1800.0f);
			}
		}
	}
	auto SpawnPlayer = [&](float X, float PreviewSpeed, const TCHAR* Label)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmareDevCharacter* Player = World->SpawnActor<ANightmareDevCharacter>(
			ANightmareDevCharacter::StaticClass(),
			FVector(X, -850.0f, GroundZ + 90.0f), FRotator(0, 0, 0), Params);
		if (Player)
		{
			Player->SetAnimPreviewSpeed(PreviewSpeed);
			UE_LOG(LogNightmareCapture, Display, TEXT("ANIMCAP spawn %s skeletal=%d"),
				Label, Player->IsSkeletalVisualActive() ? 1 : 0);
		}
	};
	if (!bDebuffRow)
	{
		SpawnPlayer(-420.0f, 220.0f, TEXT("player_walk"));
		SpawnPlayer(-140.0f, 560.0f, TEXT("player_run"));
	}
	if (!bWeaponRow && !bDebuffRow)
	{
		// Jump-pose proof: held at apex height with the jump clip
		// scrubbed to Vz=0 (tuck). Unpossessed preview pawns get no
		// movement tick in the menu phase, so Jump()/LaunchCharacter
		// never move them (verified in capture logs); real airborne
		// physics + clip phase are acceptance-proven on the player.
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ANightmareDevCharacter* Jumper = World->SpawnActor<ANightmareDevCharacter>(
			ANightmareDevCharacter::StaticClass(),
			FVector(-560.0f, -850.0f, GroundZ + 340.0f), FRotator(0, 0, 0), Params))
		{
			Jumper->SetAnimPreviewJumpVelocity(0.0f);
			UE_LOG(LogNightmareCapture, Display, TEXT("JUMPCAP spawn player_jump skeletal=%d"),
				Jumper->IsSkeletalVisualActive() ? 1 : 0);
		}
	}

	auto SpawnEnemy = [&](float X, ENightmareEnemyLocomotionType Type,
		float PreviewDistance, const TCHAR* Label, int32 DebuffStacks = 0)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmareEnemyActor* Enemy = World->SpawnActor<ANightmareEnemyActor>(
			ANightmareEnemyActor::StaticClass(),
			FVector(X, -850.0f, GroundZ + 80.0f), FRotator(0, 0, 0), Params);
		if (Enemy)
		{
			FNightmareEnemyStats Stats;
			Stats.MoveSpeed = 170.0f;
			Stats.AttackPower = 0.0f;
			Enemy->ApplyStats(Stats);
			// The lot row sits under the canopy: the ground trace hits
			// the canopy roof (enemies ended up at Z~640-720 on top of
			// it, out of frame). Pin the row to the lot pad instead.
			Enemy->SetInjectedGroundZ(GroundZ);
			Enemy->SetLocomotionType(Type);
			Enemy->SetMoveMode(ENightmareEnemyMoveMode::Wander);
			Enemy->SetWanderDirection(FVector(1, 0, 0));
			Enemy->SetWanderSpeedScale(0.15f); // slow drift, full shamble rate
			Enemy->SetTimeUntilRetarget(60.0f);
			Enemy->SetDebuffStacks(DebuffStacks);
			if (bDebuffRow)
			{
				// Hold the comparison row in frame during shader delay.
				Enemy->SetActorTickEnabled(false);
			}
			if (PreviewDistance >= 0.0f)
			{
				Enemy->SetAnimPreviewDistance(PreviewDistance);
			}
			UE_LOG(LogNightmareCapture, Display, TEXT("ANIMCAP spawn %s skeletal=%d"),
				Label, Enemy->IsSkeletalVisualActive() ? 1 : 0);
		}
	};
	// Side-by-side locomotion read: upright Walk Shamble (left) vs prone
	// Hover Drag crawl floating at head height (right).
	if (bDebuffRow)
	{
		// 0-stack vs full 5-stack Walk pair (capture-set stacks,
		// labelled scenario): size + blood glow must read apart.
		SpawnEnemy(-260.0f, ENightmareEnemyLocomotionType::Walk, -1.0f, TEXT("enemy_debuff0"), 0);
		SpawnEnemy(40.0f, ENightmareEnemyLocomotionType::Walk, -1.0f, TEXT("enemy_debuff5"), 5);
		SpawnEnemy(340.0f, ENightmareEnemyLocomotionType::Hover, -1.0f, TEXT("enemy_hover_debuff3"), 3);
		UE_LOG(LogNightmareCapture, Display,
			TEXT("DEBUFFCAP walk 0 vs 5 + hover 3 (capture-set)"));
	}
	else
	{
		SpawnEnemy(140.0f, ENightmareEnemyLocomotionType::Walk, -1.0f, TEXT("enemy_walk_shamble"));
		SpawnEnemy(420.0f, ENightmareEnemyLocomotionType::Hover, -1.0f, TEXT("enemy_hover_drag"));
	}
	if (bWeaponRow)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANightmareCompanionActor* Companion = World->SpawnActor<ANightmareCompanionActor>(
			ANightmareCompanionActor::StaticClass(),
			FVector(700.0f, -850.0f, GroundZ + 90.0f), FRotator(0, 0, 0), Params);
		if (Companion)
		{
			Companion->SetSlotIndex(1);
			Companion->SetActorTickEnabled(false); // hold aim pose for capture
			UE_LOG(LogNightmareCapture, Display, TEXT("WEAPONCAP companion spawned anim=%s"),
				*Companion->GetCurrentAnimName());
		}
	}
}

void UNightmareCaptureSubsystem::SampleAnimBones(const TCHAR* Phase)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	auto SampleComp = [&](const TCHAR* Label, USkeletalMeshComponent* Comp,
		const FString& AnimName, const FVector& ActorLoc)
	{
		if (!Comp)
		{
			UE_LOG(LogNightmareCapture, Warning, TEXT("ANIMCAP %s %s NO_COMP"), Phase, Label);
			return;
		}
		int32 Logged = 0;
		const int32 NumBones = Comp->GetNumBones();
		for (int32 i = 0; i < NumBones && Logged < 8; ++i)
		{
			const FName Bone = Comp->GetBoneName(i);
			const FString BoneStr = Bone.ToString();
			if (BoneStr.Contains(TEXT("Arm")) || BoneStr.Contains(TEXT("Leg"))
				|| BoneStr.Contains(TEXT("Hand")) || BoneStr.Contains(TEXT("Foot"))
				|| BoneStr.Contains(TEXT("thigh")) || BoneStr.Contains(TEXT("calf")))
			{
				const FVector Rel = Comp->GetBoneLocation(Bone) - ActorLoc;
				UE_LOG(LogNightmareCapture, Display,
					TEXT("ANIMCAP %s %s anim=%s bone=%s rel=%s"),
					Phase, Label, *AnimName, *BoneStr, *Rel.ToString());
				++Logged;
			}
		}
		UE_LOG(LogNightmareCapture, Display, TEXT("ANIMCAP %s %s anim=%s bones=%d logged=%d actor=%s comp=%s bounds=%s visible=%d"),
			Phase, Label, *AnimName, NumBones, Logged, *ActorLoc.ToString(),
			*Comp->GetComponentLocation().ToString(),
			*Comp->Bounds.GetBox().ToString(), Comp->IsVisible() ? 1 : 0);
	};
	int32 PlayerIndex = 0;
	for (TActorIterator<ANightmareDevCharacter> It(World); It; ++It)
	{
		// The possessed pawn is also a DevCharacter; the preview row spawns
		// are the ones near Y=-850.
		if (FMath::Abs(It->GetActorLocation().Y + 850.0f) > 60.0f)
		{
			continue;
		}
		const FString Label = FString::Printf(TEXT("player%d_x%.0f"), PlayerIndex++, It->GetActorLocation().X);
		SampleComp(*Label, It->GetMesh(), It->GetCurrentAnimName(), It->GetActorLocation());
	}
	int32 EnemyIndex = 0;
	for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
	{
		if (FMath::Abs(It->GetActorLocation().Y + 850.0f) > 60.0f)
		{
			continue;
		}
		USkeletalMeshComponent* Comp = It->FindComponentByClass<USkeletalMeshComponent>();
		const FString Label = FString::Printf(TEXT("enemy%d_x%.0f"), EnemyIndex++, It->GetActorLocation().X);
		SampleComp(*Label, Comp, It->GetCurrentAnimName(), It->GetActorLocation());
	}
}

void UNightmareCaptureSubsystem::SpawnCompanionVerificationRow(UWorld* World)
{
	// Leader at lot center facing +Y (toward store); three companions
	// at formation offsets. They follow/shoot via normal Tick.
	const float GroundZ = 100.0f;
	if (APointLight* WorkLight = World->SpawnActor<APointLight>(
		APointLight::StaticClass(), FVector(0.0f, -900.0f, 520.0f), FRotator::ZeroRotator))
	{
		if (UPointLightComponent* Light = Cast<UPointLightComponent>(WorkLight->GetLightComponent()))
		{
			Light->SetLightColor(FLinearColor(1.0f, 0.9f, 0.75f));
			Light->SetIntensity(80000.0f);
			Light->SetAttenuationRadius(2200.0f);
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANightmareDevCharacter* Leader = World->SpawnActor<ANightmareDevCharacter>(
		ANightmareDevCharacter::StaticClass(),
		FVector(0.0f, -650.0f, GroundZ + 90.0f), FRotator(0, 90, 0), Params);
	for (int32 Slot = 1; Slot <= 3; ++Slot)
	{
		const FRotator LeaderYaw(0.0f, 90.0f, 0.0f);
		const FVector Loc = FVector(0.0f, -650.0f, GroundZ + 90.0f)
			+ LeaderYaw.RotateVector(ANightmareCompanionActor::FormationOffsetForSlot(Slot));
		ANightmareCompanionActor* Companion = World->SpawnActor<ANightmareCompanionActor>(
			ANightmareCompanionActor::StaticClass(), Loc, LeaderYaw, Params);
		if (Companion)
		{
			Companion->SetSlotIndex(Slot);
			Companion->SetLeader(Leader);
			UE_LOG(LogNightmareCapture, Display, TEXT("COMPANIONCAP spawn slot=%d loc=%s anim=%s"),
				Slot, *Loc.ToString(), *Companion->GetCurrentAnimName());
		}
	}
}
