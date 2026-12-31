// Copyright Epic Games, Inc. All Rights Reserved.

#include "NightmareSfxSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogNightmareSfx, Log, All);

void UNightmareSfxSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogNightmareSfx, Display, TEXT("SFX subsystem ready"));
}

const TCHAR* UNightmareSfxSubsystem::AssetPathFor(ENightmareSfx Sfx)
{
	switch (Sfx)
	{
	case ENightmareSfx::RifleFire:
		return TEXT("/Game/Audio/Sfx/sfx_rifle_fire.sfx_rifle_fire");
	case ENightmareSfx::RollCloth:
		return TEXT("/Game/Audio/Sfx/sfx_roll_cloth.sfx_roll_cloth");
	case ENightmareSfx::Pickup:
		return TEXT("/Game/Audio/Sfx/sfx_pickup.sfx_pickup");
	case ENightmareSfx::UseItem:
		return TEXT("/Game/Audio/Sfx/sfx_use_item.sfx_use_item");
	case ENightmareSfx::PlayerHurt:
		return TEXT("/Game/Audio/Sfx/sfx_player_hurt.sfx_player_hurt");
	case ENightmareSfx::EnemyGrowl:
		return TEXT("/Game/Audio/Sfx/sfx_enemy_growl.sfx_enemy_growl");
	case ENightmareSfx::EnemyHit:
		return TEXT("/Game/Audio/Sfx/sfx_enemy_hit.sfx_enemy_hit");
	case ENightmareSfx::RoundEscalation:
		return TEXT("/Game/Audio/Sfx/sfx_round_escalation.sfx_round_escalation");
	case ENightmareSfx::RoundHorde:
		return TEXT("/Game/Audio/Sfx/sfx_round_horde.sfx_round_horde");
	case ENightmareSfx::RoundLastStand:
		return TEXT("/Game/Audio/Sfx/sfx_round_last_stand.sfx_round_last_stand");
	case ENightmareSfx::RoundSettlement:
		return TEXT("/Game/Audio/Sfx/sfx_round_settlement.sfx_round_settlement");
	case ENightmareSfx::GrenadeExplosion:
		return TEXT("/Game/Audio/Sfx/sfx_grenade_explosion.sfx_grenade_explosion");
	default:
		return nullptr;
	}
}

const TCHAR* UNightmareSfxSubsystem::NameFor(ENightmareSfx Sfx)
{
	switch (Sfx)
	{
	case ENightmareSfx::RifleFire: return TEXT("rifle_fire");
	case ENightmareSfx::RollCloth: return TEXT("roll_cloth");
	case ENightmareSfx::Pickup: return TEXT("pickup");
	case ENightmareSfx::UseItem: return TEXT("use_item");
	case ENightmareSfx::PlayerHurt: return TEXT("player_hurt");
	case ENightmareSfx::EnemyGrowl: return TEXT("enemy_growl");
	case ENightmareSfx::EnemyHit: return TEXT("enemy_hit");
	case ENightmareSfx::RoundEscalation: return TEXT("round_escalation");
	case ENightmareSfx::RoundHorde: return TEXT("round_horde");
	case ENightmareSfx::RoundLastStand: return TEXT("round_last_stand");
	case ENightmareSfx::RoundSettlement: return TEXT("round_settlement");
	case ENightmareSfx::GrenadeExplosion: return TEXT("grenade_explosion");
	default: return TEXT("none");
	}
}

float UNightmareSfxSubsystem::VolumeFor(ENightmareSfx Sfx)
{
	// WAV peak/RMS are balanced in generate_sfx.py; these only trim
	// relative loudness (growl RMS is hot, cloth/pickup are soft).
	switch (Sfx)
	{
	case ENightmareSfx::RifleFire: return 0.95f;
	case ENightmareSfx::RollCloth: return 0.85f;
	case ENightmareSfx::Pickup: return 0.85f;
	case ENightmareSfx::UseItem: return 0.85f;
	case ENightmareSfx::PlayerHurt: return 0.90f;
	case ENightmareSfx::EnemyGrowl: return 0.60f;
	case ENightmareSfx::EnemyHit: return 0.85f;
	case ENightmareSfx::RoundEscalation: return 0.95f;
	case ENightmareSfx::RoundHorde: return 0.95f;
	case ENightmareSfx::RoundLastStand: return 0.95f;
	case ENightmareSfx::RoundSettlement: return 0.90f;
	case ENightmareSfx::GrenadeExplosion: return 1.0f;
	default: return 0.0f;
	}
}

bool UNightmareSfxSubsystem::IsPositional(ENightmareSfx Sfx)
{
	switch (Sfx)
	{
	case ENightmareSfx::GrenadeExplosion:
	case ENightmareSfx::RifleFire:
	case ENightmareSfx::RollCloth:
	case ENightmareSfx::EnemyGrowl:
	case ENightmareSfx::EnemyHit:
		return true;
	default:
		return false;
	}
}

float UNightmareSfxSubsystem::MaxDistanceFor(ENightmareSfx Sfx)
{
	switch (Sfx)
	{
	case ENightmareSfx::RifleFire: return 6000.0f;
	case ENightmareSfx::RollCloth: return 1800.0f;
	case ENightmareSfx::EnemyGrowl: return 4500.0f;
	case ENightmareSfx::EnemyHit: return 3500.0f;
	case ENightmareSfx::GrenadeExplosion: return 8000.0f;
	default: return 0.0f;
	}
}

float UNightmareSfxSubsystem::CooldownFor(ENightmareSfx Sfx)
{
	switch (Sfx)
	{
	case ENightmareSfx::RifleFire: return 0.07f;
	case ENightmareSfx::RollCloth: return 0.25f;
	case ENightmareSfx::Pickup: return 0.06f;
	case ENightmareSfx::UseItem: return 0.10f;
	case ENightmareSfx::PlayerHurt: return 0.35f;
	case ENightmareSfx::EnemyGrowl: return 1.10f;
	case ENightmareSfx::EnemyHit: return 0.05f;
	case ENightmareSfx::GrenadeExplosion: return 0.10f;
	case ENightmareSfx::RoundEscalation:
	case ENightmareSfx::RoundHorde:
	case ENightmareSfx::RoundLastStand:
	case ENightmareSfx::RoundSettlement:
		return 0.50f;
	default: return 0.0f;
	}
}

FVector2D UNightmareSfxSubsystem::PitchRangeFor(ENightmareSfx Sfx)
{
	switch (Sfx)
	{
	case ENightmareSfx::RifleFire: return FVector2D(0.97f, 1.03f);
	case ENightmareSfx::RollCloth: return FVector2D(0.94f, 1.06f);
	case ENightmareSfx::Pickup: return FVector2D(0.98f, 1.04f);
	case ENightmareSfx::UseItem: return FVector2D(0.98f, 1.03f);
	case ENightmareSfx::PlayerHurt: return FVector2D(0.95f, 1.05f);
	case ENightmareSfx::EnemyGrowl: return FVector2D(0.85f, 1.10f);
	case ENightmareSfx::EnemyHit: return FVector2D(0.92f, 1.08f);
	case ENightmareSfx::GrenadeExplosion: return FVector2D(0.94f, 1.04f);
	default: return FVector2D(1.0f, 1.0f); // round cues stay in tune with music
	}
}

ENightmareSfx UNightmareSfxSubsystem::SfxForRoundCue(ENightmareRoundCue Cue)
{
	switch (Cue)
	{
	case ENightmareRoundCue::Escalation: return ENightmareSfx::RoundEscalation;
	case ENightmareRoundCue::Horde: return ENightmareSfx::RoundHorde;
	case ENightmareRoundCue::LastStand: return ENightmareSfx::RoundLastStand;
	case ENightmareRoundCue::Settlement: return ENightmareSfx::RoundSettlement;
	}
	return ENightmareSfx::None;
}

float UNightmareSfxSubsystem::AttenuationForDistance(float DistanceCm, float MaxDistanceCm)
{
	if (MaxDistanceCm <= 0.0f)
	{
		return 1.0f;
	}
	constexpr float FullVolumeCm = 200.0f;
	if (DistanceCm <= FullVolumeCm)
	{
		return 1.0f;
	}
	if (DistanceCm >= MaxDistanceCm)
	{
		return 0.0f;
	}
	const float Alpha = (DistanceCm - FullVolumeCm) / (MaxDistanceCm - FullVolumeCm);
	return FMath::Pow(1.0f - Alpha, 1.5f);
}

UNightmareSfxSubsystem* UNightmareSfxSubsystem::Resolve(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}
	UWorld* World = GEngine->GetWorldFromContextObject(
		WorldContextObject, EGetWorldErrorMode::ReturnNull);
	if (!World || !World->GetGameInstance())
	{
		return nullptr;
	}
	return World->GetGameInstance()->GetSubsystem<UNightmareSfxSubsystem>();
}

bool UNightmareSfxSubsystem::PlaySfx2D(const UObject* WorldContextObject, ENightmareSfx Sfx)
{
	UNightmareSfxSubsystem* Subsystem = Resolve(WorldContextObject);
	return Subsystem && Subsystem->Play2D(Sfx);
}

bool UNightmareSfxSubsystem::PlaySfxAtLocation(
	const UObject* WorldContextObject, ENightmareSfx Sfx, const FVector& Location)
{
	UNightmareSfxSubsystem* Subsystem = Resolve(WorldContextObject);
	return Subsystem && Subsystem->PlayAtLocation(Sfx, Location);
}

bool UNightmareSfxSubsystem::PlayRoundCue(
	const UObject* WorldContextObject, ENightmareRoundCue Cue)
{
	UNightmareSfxSubsystem* Subsystem = Resolve(WorldContextObject);
	return Subsystem && Subsystem->PlayCue(Cue);
}

bool UNightmareSfxSubsystem::Play2D(ENightmareSfx Sfx)
{
	return PlayInternal(Sfx, nullptr);
}

bool UNightmareSfxSubsystem::PlayAtLocation(ENightmareSfx Sfx, const FVector& Location)
{
	return PlayInternal(Sfx, &Location);
}

bool UNightmareSfxSubsystem::PlayCue(ENightmareRoundCue Cue)
{
	return PlayInternal(SfxForRoundCue(Cue), nullptr);
}

USoundBase* UNightmareSfxSubsystem::LoadSfx(ENightmareSfx Sfx)
{
	if (const TObjectPtr<USoundBase>* Cached = Cache.Find(Sfx))
	{
		return Cached->Get();
	}
	const TCHAR* Path = AssetPathFor(Sfx);
	USoundBase* Sound = Path ? LoadObject<USoundBase>(nullptr, Path) : nullptr;
	if (!Sound)
	{
		if (!LoggedMissing.Contains(Sfx))
		{
			LoggedMissing.Add(Sfx);
			UE_LOG(LogNightmareSfx, Warning,
				TEXT("SFX asset missing for %s (run Scripts/import_sfx.py)"),
				NameFor(Sfx));
		}
		return nullptr;
	}
	Cache.Add(Sfx, Sound);
	return Sound;
}

bool UNightmareSfxSubsystem::PlayInternal(ENightmareSfx Sfx, const FVector* Location)
{
	UWorld* World = GetWorld();
	if (!World || Sfx == ENightmareSfx::None
		|| World->WorldType == EWorldType::EditorPreview
		|| World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}

	// Spam cap first, so a throttled sound never pays the load cost.
	// Real time (not world time) so pausing cannot wedge the throttle.
	const double Now = FApp::GetCurrentTime();
	if (const double* Last = LastPlayTime.Find(Sfx))
	{
		if (Now - *Last < CooldownFor(Sfx))
		{
			return false;
		}
	}

	float Volume = VolumeFor(Sfx);
	if (Location)
	{
		if (const APlayerCameraManager* Camera =
			UGameplayStatics::GetPlayerCameraManager(World, 0))
		{
			const float Distance = static_cast<float>(
				FVector::Dist(*Location, Camera->GetCameraLocation()));
			Volume *= AttenuationForDistance(Distance, MaxDistanceFor(Sfx));
			if (Volume < 0.02f)
			{
				return false; // inaudible: do not burn the cooldown either
			}
		}
	}

	USoundBase* Sound = LoadSfx(Sfx);
	if (!Sound)
	{
		return false;
	}

	const FVector2D PitchRange = PitchRangeFor(Sfx);
	const float Pitch = FMath::FRandRange(
		static_cast<float>(PitchRange.X), static_cast<float>(PitchRange.Y));

	if (Location)
	{
		UGameplayStatics::PlaySoundAtLocation(
			World, Sound, *Location, FRotator::ZeroRotator, Volume, Pitch);
	}
	else
	{
		// bIsUISound so round cues still land if the world is paused
		// (menu / settlement popup); gameplay 2D sounds are unaffected.
		UGameplayStatics::PlaySound2D(
			World, Sound, Volume, Pitch, 0.0f, nullptr, nullptr, true);
	}
	LastPlayTime.Add(Sfx, Now);
	return true;
}
