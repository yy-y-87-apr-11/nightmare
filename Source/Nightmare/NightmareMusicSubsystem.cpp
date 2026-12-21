// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareMusicSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "NightmareFlowGameMode.h"
#include "NightmareGameState.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogNightmareMusic, Log, All);

namespace
{
	constexpr float PollIntervalSeconds = 0.25f;
	constexpr float FadeSeconds = 1.2f;
}

void UNightmareMusicSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogNightmareMusic, Display, TEXT("MUSIC subsystem ready"));
}

void UNightmareMusicSubsystem::Deinitialize()
{
	if (CurrentComponent)
	{
		CurrentComponent->Stop();
		CurrentComponent = nullptr;
	}
	Super::Deinitialize();
}

TStatId UNightmareMusicSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNightmareMusicSubsystem, STATGROUP_Tickables);
}

ENightmareMusicTrack UNightmareMusicSubsystem::TrackForPhase(ENightmareFlowPhase Phase)
{
	switch (Phase)
	{
	case ENightmareFlowPhase::MainMenu:
		return ENightmareMusicTrack::Menu;
	case ENightmareFlowPhase::Playing:
		return ENightmareMusicTrack::Gameplay;
	case ENightmareFlowPhase::FailedPopup:
	case ENightmareFlowPhase::WonPopup:
		return ENightmareMusicTrack::Countdown;
	}
	return ENightmareMusicTrack::None;
}

float UNightmareMusicSubsystem::VolumeForTrack(ENightmareMusicTrack Track)
{
	// WAV peaks/RMS are already balanced in generate_music.py; keep
	// gameplay slightly under menu so effects stay readable.
	switch (Track)
	{
	case ENightmareMusicTrack::Menu: return 0.80f;
	case ENightmareMusicTrack::Gameplay: return 0.70f;
	case ENightmareMusicTrack::Countdown: return 0.85f;
	default: return 0.0f;
	}
}

const TCHAR* UNightmareMusicSubsystem::TrackName(ENightmareMusicTrack Track)
{
	switch (Track)
	{
	case ENightmareMusicTrack::Menu: return TEXT("menu");
	case ENightmareMusicTrack::Gameplay: return TEXT("gameplay");
	case ENightmareMusicTrack::Countdown: return TEXT("countdown");
	default: return TEXT("none");
	}
}

USoundBase* UNightmareMusicSubsystem::LoadTrack(ENightmareMusicTrack Track)
{
	const TCHAR* Path = nullptr;
	switch (Track)
	{
	case ENightmareMusicTrack::Menu:
		Path = TEXT("/Game/Audio/music_menu.music_menu");
		break;
	case ENightmareMusicTrack::Gameplay:
		Path = TEXT("/Game/Audio/music_gameplay.music_gameplay");
		break;
	case ENightmareMusicTrack::Countdown:
		Path = TEXT("/Game/Audio/music_countdown.music_countdown");
		break;
	default:
		return nullptr;
	}
	return LoadObject<USoundBase>(nullptr, Path);
}

void UNightmareMusicSubsystem::SwitchTo(ENightmareMusicTrack Track)
{
	UWorld* World = GetWorld();
	if (!World || Track == CurrentTrack)
	{
		return;
	}
	USoundBase* Sound = LoadTrack(Track);
	if (!Sound)
	{
		if (!bLoggedMissing)
		{
			bLoggedMissing = true;
			UE_LOG(LogNightmareMusic, Warning,
				TEXT("MUSIC asset missing for track=%s (run Scripts/import_music.py)"),
				TrackName(Track));
		}
		CurrentTrack = Track;
		return;
	}
	if (CurrentComponent)
	{
		CurrentComponent->FadeOut(FadeSeconds, 0.0f);
	}
	CurrentComponent = UGameplayStatics::CreateSound2D(World, Sound, 1.0f, 1.0f, 0.0f, nullptr, true, false);
	if (CurrentComponent)
	{
		CurrentComponent->bIsUISound = false;
		CurrentComponent->SetTickableWhenPaused(true);
		CurrentComponent->FadeIn(FadeSeconds, VolumeForTrack(Track));
	}
	CurrentTrack = Track;
	UE_LOG(LogNightmareMusic, Display, TEXT("MUSIC switch track=%s volume=%.2f"),
		TrackName(Track), VolumeForTrack(Track));
}

void UNightmareMusicSubsystem::Tick(float DeltaTime)
{
	// World DeltaTime is 0 while the menu pauses the game; poll on real time.
	PollTimer += FApp::GetDeltaTime();
	if (PollTimer < PollIntervalSeconds)
	{
		return;
	}
	PollTimer = 0.0f;
	UWorld* World = GetWorld();
	if (!World || World->WorldType == EWorldType::EditorPreview)
	{
		return;
	}
	ENightmareFlowPhase Phase = ENightmareFlowPhase::MainMenu;
	bool bFound = false;
	if (const ANightmareGameState* GS = World->GetGameState<ANightmareGameState>())
	{
		Phase = GS->FlowPhase;
		bFound = true;
	}
	else if (const ANightmareFlowGameMode* GM = World->GetAuthGameMode<ANightmareFlowGameMode>())
	{
		Phase = GM->GetFlowPhase();
		bFound = true;
	}
	if (bFound)
	{
		SwitchTo(TrackForPhase(Phase));
	}
	else if (CurrentTrack == ENightmareMusicTrack::None)
	{
		// GameState/GameMode not replicated/spawned yet at boot: the game
		// always boots into the main menu, so start the menu track.
		SwitchTo(ENightmareMusicTrack::Menu);
	}
}
