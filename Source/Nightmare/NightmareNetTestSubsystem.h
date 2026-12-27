// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NightmareNetTestSubsystem.generated.h"

class ANightmarePickupActor;

/**
 * Dual-instance multiplayer verification harness (2026-12-27).
 * Inert unless launched with -NightmareNetHost or -NightmareNetClient.
 * Intended run (same PC, IpNetDriver fallback):
 *   host:   UnrealEditor.exe Nightmare.uproject /Game/Map/L_Dev?listen
 *           -game -NullRHI -nosteam -port=17777 -NightmareNetHost
 *   client: UnrealEditor.exe Nightmare.uproject 127.0.0.1:17777
 *           -game -NullRHI -nosteam -NightmareNetClient
 * Each side drives real gameplay entry points (collect/use/fire/
 * reload/roll RPCs on the client, host authority checks on the
 * server) and logs "NETTEST PASS/FAIL: <step>" + NETTEST DONE.
 * Scripts/run_net_dual.ps1 launches both and compares crate counts.
 * This proves listen-server replication on one machine only; Steam
 * session/relay and true two-machine play remain manual checks.
 */
UCLASS()
class NIGHTMARE_API UNightmareNetTestSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bActive; }

private:
	enum class EMode : uint8 { Host, Client };
	enum class EStep : uint8
	{
		// Host
		HostWaitClient,
		HostWaitPlaying,
		HostTeleportToPickup,
		HostWaitCollect,
		HostSpawnTouch,
		HostWaitTouchAndUse,
		HostDamageEnemyAndBreakCrate,
		HostWaitClientActions,
		HostWaitLogoutRefill,
		// Client
		ClientWaitPlaying,
		ClientCollect,
		ClientUse,
		ClientFireReloadRoll,
		ClientWaitSync,
		Done
	};

	void Report(bool bPass, const FString& Step);
	void Advance(EStep Next);
	void Finish();
	int32 CountActors(UClass* Class) const;
	FString InventorySignature(class ANightmareDevCharacter* Pawn) const;

	bool bActive = false;
	EMode Mode = EMode::Host;
	EStep Step = EStep::HostWaitClient;
	float StepTime = 0.0f;
	float TotalTime = 0.0f;
	int32 PassCount = 0;
	int32 FailCount = 0;
	int32 BaselineCrates = -1;
	int32 BaselineEnemies = -1;
	FString BaselineInventory;
	float ActionTimer = 0.0f;
	bool bFired = false;
	bool bReloaded = false;
	bool bRolled = false;
	bool bSawClientRoll = false;
	int32 SawClientAmmo = -1;
	TWeakObjectPtr<ANightmarePickupActor> TouchPickup;
};
