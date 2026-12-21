// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NightmareCameraViewTypes.h"
#include "NightmareItemTypes.h"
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

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float ProjectileSpeed;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	float ProjectileDamage;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	TArray<FString> InventoryTestLabels;

	UPROPERTY(BlueprintReadWrite, Category = "Nightmare|HUD")
	bool bTestMode;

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
		, bHasEnemySpawner(false)
		, EnemyAliveCount(0)
		, EnemyNextSpawnSeconds(-1.0f)
		, CameraViewMode(ENightmareCameraViewMode::ThirdPerson)
		, CameraShoulder(ENightmareCameraShoulder::Right)
		, ProjectileSpeed(0.0f)
		, ProjectileDamage(0.0f)
		, bTestMode(false)
	{
	}
};

USTRUCT(BlueprintType)
struct NIGHTMARE_API FNightmareHudSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FNightmareHudStaminaBlock> StaminaBlocks;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FNightmareHudInventorySlot> InventorySlots;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FNightmareHudStatusIcon> StatusIcons;

	/** Selected slot inspection line, e.g. "[1] -SPD x0.40 (6s)  F use". */
	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FString SelectedItemLabel;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	FLinearColor SelectedItemColor;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	TArray<FString> TestLines;

	UPROPERTY(BlueprintReadOnly, Category = "Nightmare|HUD")
	bool bTestMode;

	FNightmareHudSnapshot()
		: SelectedItemColor(FLinearColor::White)
		, bTestMode(false)
	{
	}
};
