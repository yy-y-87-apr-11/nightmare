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
	constexpr float FadeSeconds = 0.7f;
	// PIE 2026-12-25: settlement crossfade was imperceptible (same source
	// track, 0.7s both ways masks the ending beat). Dip fast, brief
	// silence, then ending enters quickly on its heavy beat.
	constexpr float SettlementDip = 0.15f;
	constexpr float SettlementSilence = 1.10f;
	constexpr float EndingFadeIn = 0.12f;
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
		return ENightmareMusicTrack::Ending;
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
	case ENightmareMusicTrack::Ending: return 0.45f; // victory SFX rings for seconds; ending stays under it
	default: return 0.0f;
	}
}

const TCHAR* UNightmareMusicSubsystem::TrackName(ENightmareMusicTrack Track)
{
	switch (Track)
	{
	case ENightmareMusicTrack::Menu: return TEXT("menu");
	case ENightmareMusicTrack::Gameplay: return TEXT("gameplay");
	case ENightmareMusicTrack::Ending: return TEXT("ending");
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
	case ENightmareMusicTrack::Ending:
		Path = TEXT("/Game/Audio/music_ending.music_ending");
		break;
	default:
		return nullptr;
	}
	return LoadObject<USoundBase>(nullptr, Path);
}

float UNightmareMusicSubsystem::VolumeForPhase(ENightmareFlowPhase Phase)
{
	if (Phase == ENightmareFlowPhase::FailedPopup) { return 0.18f; }
	return VolumeForTrack(TrackForPhase(Phase));
}
float UNightmareMusicSubsystem::StartTimeForTrack(ENightmareMusicTrack Track)
{
	return Track == ENightmareMusicTrack::Ending ? 13.85f : 0.0f; // just before the 14s beat
}
float UNightmareMusicSubsystem::CrossfadeSeconds() { return FadeSeconds; }
float UNightmareMusicSubsystem::SettlementDipSeconds() { return SettlementDip; }
float UNightmareMusicSubsystem::SettlementSilenceSeconds() { return SettlementSilence; }
float UNightmareMusicSubsystem::EndingFadeInSeconds() { return EndingFadeIn; }
void UNightmareMusicSubsystem::SwitchTo(ENightmareMusicTrack Track, ENightmareFlowPhase Phase)
{
	UWorld* World = GetWorld();
	if (!World || (Track == CurrentTrack && Phase == CurrentPhase))
	{
		return;
	}
	const bool bSettlement = Track == ENightmareMusicTrack::Ending
		&& CurrentTrack == ENightmareMusicTrack::Gameplay;
	if (CurrentComponent)
	{
		CurrentComponent->FadeOut(bSettlement ? SettlementDip : FadeSeconds, 0.0f);
		CurrentComponent = nullptr;
	}
	CurrentTrack = Track;
	CurrentPhase = Phase;
	if (bSettlement)
	{
		PendingTrack = Track;
		PendingPhase = Phase;
		PendingDelaySeconds = SettlementDip + SettlementSilence;
		UE_LOG(LogNightmareMusic, Display,
			TEXT("MUSIC settlement dip=%.2f silence=%.2f endingFadeIn=%.2f volume=%.2f start=%.2f"),
			SettlementDip, SettlementSilence, EndingFadeIn,
			VolumeForPhase(Phase), StartTimeForTrack(Track));
		return;
	}
	PendingTrack = ENightmareMusicTrack::None;
	StartTrack(Track, Phase, FadeSeconds);
}

void UNightmareMusicSubsystem::StartTrack(ENightmareMusicTrack Track, ENightmareFlowPhase Phase, float FadeInSeconds)
{
	UWorld* World = GetWorld();
	if (!World) { return; }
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
		return;
	}
	CurrentComponent = UGameplayStatics::CreateSound2D(World, Sound, 1.0f, 1.0f, StartTimeForTrack(Track), nullptr, true, false);
	if (CurrentComponent)
	{
		CurrentComponent->bIsUISound = false;
		CurrentComponent->SetTickableWhenPaused(true);
		CurrentComponent->FadeIn(FadeInSeconds, VolumeForPhase(Phase));
	}
	UE_LOG(LogNightmareMusic, Display, TEXT("MUSIC switch track=%s phase=%d volume=%.2f start=%.2f fadeIn=%.2f"),
		TrackName(Track), static_cast<int32>(Phase), VolumeForPhase(Phase),
		StartTimeForTrack(Track), FadeInSeconds);
}

void UNightmareMusicSubsystem::Tick(float DeltaTime)
{
	// World DeltaTime is 0 while the menu pauses the game; poll on real time.
	PollTimer += FApp::GetDeltaTime();
	if (PendingTrack != ENightmareMusicTrack::None)
	{
		PendingDelaySeconds -= FApp::GetDeltaTime();
		if (PendingDelaySeconds <= 0.0f)
		{
			const ENightmareMusicTrack Track = PendingTrack;
			const ENightmareFlowPhase Phase = PendingPhase;
			PendingTrack = ENightmareMusicTrack::None;
			StartTrack(Track, Phase, EndingFadeIn);
		}
	}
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
		SwitchTo(TrackForPhase(Phase), Phase);
	}
	else if (CurrentTrack == ENightmareMusicTrack::None)
	{
		// GameState/GameMode not replicated/spawned yet at boot: the game
		// always boots into the main menu, so start the menu track.
		SwitchTo(ENightmareMusicTrack::Menu, ENightmareFlowPhase::MainMenu);
	}
}
