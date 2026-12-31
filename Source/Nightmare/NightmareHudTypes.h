// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NightmareCameraViewTypes.h"
#include "NightmareItemTypes.h"
#include "NightmareRoundTypes.h"
#include "NightmareHudTypes.generated.h"

namespace NightmareHudDefaults
{
	/** Discrete stamina pips currently drawn. Extra reserved pips stay empty for future art. */
	static constexpr int32 ActiveStaminaBlocks = 10;
	static constexpr int32 ReservedStaminaBlocks = 4;
	static constexpr int32 StatusIconCount = 5;
}

UENUM(BlueprintType)
enum class ENightmareHudStatusIconKind : uint8
{
	Speed UMETA(DisplayName = "Speed"),
	Jump UMETA(DisplayName = "Jump"),
	Match UMETA(DisplayName = "Match"),
	Threat UMETA(DisplayName = "Threat"),
	Camera UMETA(DisplayName = "Camera")
};

USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareHudStaminaBlock
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor Color;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bFilled;

	/** Leftmost active pip (healthy / start cap). */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bIsHead;

	/** Rightmost active pip (danger / end cap). */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bIsTail;

	/** Unused future pip; never counts toward fill. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bReserved;

	FNightmareHudStaminaBlock()
		: Color(FLinearColor::Black)
		, bFilled(false)
		, bIsHead(false)
		, bIsTail(false)
		, bReserved(false)
	{
	}
};

USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareHudInventorySlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bOccupied;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bSelected;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	ENightmareItemEffectType EffectType;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor FillColor;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor FrameColor;

	/** Item name (醫療箱/鏽罐/噴霧罐). Empty when unoccupied. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString ItemName;

	/** Icon glyph (+ / >> / ^). Empty when unoccupied. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString IconGlyph;

	/** Full effect label, e.g. "-SPD x0.40 (6s)". Empty when unoccupied. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString Label;

	/** Slot-sized label, e.g. "+25" / "x0.40". */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString ShortLabel;

	/** Green = beneficial, red = harmful, gray = neutral. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor LabelColor;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bBeneficial;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bHarmful;

	FNightmareHudInventorySlot()
		: bOccupied(false)
		, bSelected(false)
		, EffectType(ENightmareItemEffectType::Stamina)
		, FillColor(FLinearColor::Black)
		, FrameColor(FLinearColor::Black)
		, LabelColor(FLinearColor::White)
		, bBeneficial(false)
		, bHarmful(false)
	{
	}
};

USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareHudStatusIcon
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	ENightmareHudStatusIconKind Kind;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor Color;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bActive;

	/** Icon glyph drawn inside the status box (>> / ^ / O / ! / V). */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString Glyph;

	/** Short caption under the glyph (加速/跳躍/生存/威脅/視角). */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString Caption;

	FNightmareHudStatusIcon()
		: Kind(ENightmareHudStatusIconKind::Speed)
		, Color(FLinearColor::Black)
		, bActive(false)
	{
	}
};

/** One teammate row for the left-side ledger (NPC or human). */
USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareHudTeammate
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString Name;

	/** 0..1 stamina fraction; 0 = down/dead (stamina latch). */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	float StaminaRatio = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bAlive = true;

	/** Occupied inventory slots (0..3), shown as pips. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	int32 ItemCount = 0;
};

USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareHudBuildInput
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float StaminaCurrent;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float StaminaMax;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	int32 StaminaActiveBlocks;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	int32 StaminaReservedBlocks;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	TArray<bool> InventoryOccupied;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	TArray<ENightmareItemEffectType> InventoryEffects;

	/** Rolled def per slot (valid where InventoryOccupied), for labels. */
	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	TArray<FNightmareItemDef> InventoryDefs;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	int32 SelectedInventorySlot;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bSpeedEffectActive;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bJumpEffectActive;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float SpeedTimeRemaining;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float JumpTimeRemaining;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	ENightmareMatchState MatchState;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float MatchElapsedSeconds;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float SurviveDurationSeconds;

	/** Authoritative round clock (GameMode on host, GameState on clients). */
	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float RoundElapsedSeconds;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float RoundDurationSeconds;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	ENightmareRoundPhase RoundPhase;

	/** Show the top-centre countdown + phase label (Playing only). */
	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bRoundClockActive;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bHasEnemySpawner;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	int32 EnemyAliveCount;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float EnemyNextSpawnSeconds;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	ENightmareCameraViewMode CameraViewMode;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	ENightmareCameraShoulder CameraShoulder;

	/** Magazine state (reserve unlimited). */
	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	int32 AmmoInMagazine;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	int32 MagazineCapacity;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bReloading;

	/** Per-player grenade stock (G to eject). */
	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	int32 GrenadesRemaining;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	int32 GrenadeCapacity;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float ProjectileSpeed;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float ProjectileDamage;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	TArray<FString> InventoryTestLabels;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bTestMode;

	/** Spectator: hide own stamina/inventory/ammo, keep teammate
	 *  bars, toasts, announcements and the round clock. */
	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bSpectatorMode;

	/** Teammates for the left-side status ledger (max 3 rows drawn). */
	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	TArray<FNightmareHudTeammate> Teammates;

	FNightmareHudBuildInput()
		: StaminaCurrent(0.0f)
		, StaminaMax(0.0f)
		, StaminaActiveBlocks(NightmareHudDefaults::ActiveStaminaBlocks)
		, StaminaReservedBlocks(NightmareHudDefaults::ReservedStaminaBlocks)
		, SelectedInventorySlot(0)
		, bSpeedEffectActive(false)
		, bJumpEffectActive(false)
		, SpeedTimeRemaining(0.0f)
		, JumpTimeRemaining(0.0f)
		, MatchState(ENightmareMatchState::Playing)
		, MatchElapsedSeconds(0.0f)
		, SurviveDurationSeconds(0.0f)
		, RoundElapsedSeconds(0.0f)
		, RoundDurationSeconds(NightmareRound::SurviveDurationSeconds)
		, RoundPhase(ENightmareRoundPhase::Exploration)
		, bRoundClockActive(false)
		, bHasEnemySpawner(false)
		, EnemyAliveCount(0)
		, EnemyNextSpawnSeconds(-1.0f)
		, CameraViewMode(ENightmareCameraViewMode::ThirdPerson)
		, CameraShoulder(ENightmareCameraShoulder::Right)
		, AmmoInMagazine(0)
		, MagazineCapacity(0)
		, bReloading(false)
		, GrenadesRemaining(0)
		, GrenadeCapacity(0)
		, ProjectileSpeed(0.0f)
		, ProjectileDamage(0.0f)
		, bTestMode(false)
		, bSpectatorMode(false)
	{
	}
};

USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareHudSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FNightmareHudStaminaBlock> StaminaBlocks;

	/** Continuous health-bar fill 0..1 (the pips alone read as "wrong":
	 *  10 coarse steps plus 4 never-filled reserved pips). */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	float StaminaRatio;

	/** e.g. "體力 823 / 1000". */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString StaminaText;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor StaminaBarColor;

	/** Countdown label "m:ss" (300 - elapsed) and current phase name. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString CountdownText;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString PhaseText;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor CountdownColor;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bShowRoundClock;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FNightmareHudInventorySlot> InventorySlots;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FNightmareHudStatusIcon> StatusIcons;

	/** Selected slot inspection line, e.g. "[1] -SPD x0.40 (6s)  F use". */
	/** e.g. "彈匣 8 / 8", empty/reloading prompts included. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString AmmoText;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor AmmoColor;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString SelectedItemLabel;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor SelectedItemColor;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FString> TestLines;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bTestMode;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bSpectatorMode = false;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FNightmareHudTeammate> Teammates;

	/** Magazine state mirrored for the pip row (AmmoText stays the label). */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	int32 AmmoInMagazine = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	int32 MagazineCapacity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bReloading = false;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	int32 GrenadesRemaining = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	int32 GrenadeCapacity = 0;

	/** Round progress 0..1; drives the blood-moon medallion shadow. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	float RoundProgress = 0.0f;

	/** C fade logic: urgent states pin HUD opacity to 1, calm fades. */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bUrgent = false;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	float TargetHudOpacity = 1.0f;

	FNightmareHudSnapshot()
		: StaminaRatio(0.0f)
		, StaminaBarColor(FLinearColor::White)
		, CountdownColor(FLinearColor::White)
		, bShowRoundClock(false)
		, AmmoColor(FLinearColor::White)
		, SelectedItemColor(FLinearColor::White)
		, bTestMode(false)
	{
	}
};
