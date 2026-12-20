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

DEFINE_LOG_CATEGORY_STATIC(LogNightmareCapture, Log, All);

void UNightmareCaptureSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bActive = FParse::Param(FCommandLine::Get(), TEXT("NightmareCapture"));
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
	if (!bActive || bCaptured)
	{
		return;
	}
	Elapsed += DeltaTime;
	// Let the level, lighting and shader compilation settle first.
	if (Elapsed < 5.0f)
	{
		return;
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
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(
		ADirectionalLight::StaticClass(), FVector::ZeroVector, FRotator(-50.0f, 35.0f, 0.0f)))
	{
		Sun->GetLightComponent()->SetIntensity(3.0f);
	}

	USceneCaptureComponent2D* CaptureComp = CaptureActor->GetCaptureComponent2D();
	CaptureComp->TextureTarget = RenderTarget;
	CaptureComp->CaptureSource = SCS_FinalColorLDR;
	CaptureComp->bCaptureEveryFrame = false;
	CaptureComp->bCaptureOnMovement = false;
	// The level is night-lit; manual exposure keeps art captures readable.
	CaptureComp->PostProcessBlendWeight = 1.0f;
	CaptureComp->PostProcessSettings.bOverride_AutoExposureMethod = true;
	CaptureComp->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	CaptureComp->PostProcessSettings.bOverride_AutoExposureBias = true;
	CaptureComp->PostProcessSettings.AutoExposureBias = 6.0f;
	CaptureComp->CaptureScene();

	UKismetRenderingLibrary::ExportRenderTarget(World, RenderTarget, FPaths::GetPath(CapturePath), FPaths::GetCleanFilename(CapturePath));
	UE_LOG(LogNightmareCapture, Display, TEXT("CAPTURE DONE path=%s"), *CapturePath);

	bActive = false;
	UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
}
