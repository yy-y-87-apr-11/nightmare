// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareCaptureSubsystem.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/DirectionalLight.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "NightmarePickupActor.h"
#include "NightmareItemPresentation.h"
#include "NightmareCompanionActor.h"
#include "NightmareWeaponComponent.h"
#include "NightmareDevCharacter.h"
#include "NightmareEnemyActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "NightmareFlowGameMode.h"
#include "NightmareFlowPlayerController.h"
#include "NightmareFailPopupWidget.h"
#include "Blueprint/UserWidget.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "Engine/PointLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "NightmareItemSpawner.h"
#include "NightmareSceneLayout.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/PostProcessVolume.h"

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
	bAnimRow = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_ANIM")) == TEXT("1");
	bCompanionRow = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_COMPANIONS")) == TEXT("1");
	bWeaponRow = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_WEAPON")) == TEXT("1");
	if (bWeaponRow) { bAnimRow = true; }
	GaspCaptureMode = FCString::Atoi(*FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_GASP")));
	if (GaspCaptureMode > 0) { bAnimRow = true; }
	bNoFog = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_NOFOG")) == TEXT("1");
	bHudShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_HUD")) == TEXT("1");
	bMenuShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_MENU")) == TEXT("1");
	bSettlementShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_SETTLEMENT")) == TEXT("1");
	bFogView = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_FOGVIEW")) == TEXT("1");
	bPlayerView = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PLAYERVIEW")) == TEXT("1");
	bFirstPersonView = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_FIRSTPERSON")) == TEXT("1");
	bLabelView = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_LABELVIEW")) == TEXT("1");
	bDispersed = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_DISPERSED")) == TEXT("1");
	bStrafeShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_STRAFE")) == TEXT("1");
	bPerfShot = FPlatformMisc::GetEnvironmentVariable(TEXT("NIGHTMARE_CAPTURE_PERF")) == TEXT("1");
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

void UNightmareCaptureSubsystem::Tick(float DeltaTime)
{
	if (!bActive || (bCaptured && !bHudShotRequested))
	{
		return;
	}
	Elapsed += DeltaTime;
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
		if (!bMenuShotRequested && Elapsed >= 2.0f)
		{
			bMenuShotRequested = true;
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
			// Freeze AI so the sample is render/scene load, not a
			// fight; ticking pickups/spawners stay live.
			for (TActorIterator<ANightmareCompanionActor> It(ShotWorld); It; ++It)
			{
				It->SetGameplayFrozen(true);
			}
			for (TActorIterator<ANightmareEnemyActor> It(ShotWorld); It; ++It)
			{
				It->SetGameplayFrozen(true);
			}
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
			// Pin viewpoint each tick (no input in offscreen session).
			if (APawn* Pawn = PC->GetPawn())
			{
				const FVector Pin = PerfPhase == 0
					? FVector(0.0f, -950.0f, 190.0f)
					: FVector(0.0f, 2050.0f, 190.0f);
				Pawn->SetActorLocation(Pin, false, nullptr, ETeleportType::TeleportPhysics);
			}
			PC->SetControlRotation(FRotator(-4.0f, PerfPhase == 0 ? 90.0f : -90.0f, 0.0f));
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
				FlowGM->SetCompanionCount(3);
				FlowGM->StartGameplay(PC);
				bHudSetup = true;
				HudShotAt = Elapsed + 2.0f;
			}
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
	CaptureComp->CaptureScene();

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
	SpawnPlayer(-420.0f, 220.0f, TEXT("player_walk"));
	SpawnPlayer(-140.0f, 560.0f, TEXT("player_run"));
	if (!bWeaponRow)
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
		float PreviewDistance, const TCHAR* Label)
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
	SpawnEnemy(140.0f, ENightmareEnemyLocomotionType::Walk, -1.0f, TEXT("enemy_walk_shamble"));
	SpawnEnemy(420.0f, ENightmareEnemyLocomotionType::Hover, -1.0f, TEXT("enemy_hover_drag"));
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
