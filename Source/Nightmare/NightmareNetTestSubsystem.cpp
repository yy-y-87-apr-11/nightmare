// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareNetTestSubsystem.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NightmareAmmoComponent.h"
#include "NightmareCompanionActor.h"
#include "NightmareDestructibleCrate.h"
#include "NightmareDevCharacter.h"
#include "NightmareEnemyActor.h"
#include "NightmareEnemyHealthComponent.h"
#include "NightmareFlowGameMode.h"
#include "NightmareGameState.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "NightmarePickupActor.h"
#include "NightmareProjectileActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogNightmareNetTest, Log, All);

namespace
{
constexpr float StepTimeout = 45.0f;
constexpr float TotalTimeout = 150.0f;

ANightmareDevCharacter* LocalPawn(UWorld* World)
{
	if (!World) { return nullptr; }
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && PC->IsLocalController())
		{
			return Cast<ANightmareDevCharacter>(PC->GetPawn());
		}
	}
	return nullptr;
}

ANightmareDevCharacter* RemotePawn(UWorld* World)
{
	if (!World) { return nullptr; }
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && !PC->IsLocalController())
		{
			return Cast<ANightmareDevCharacter>(PC->GetPawn());
		}
	}
	return nullptr;
}
} // namespace

void UNightmareNetTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const TCHAR* Cmd = FCommandLine::Get();
	if (FParse::Param(Cmd, TEXT("NightmareNetHost")))
	{
		bActive = true;
		Mode = EMode::Host;
		Step = EStep::HostWaitClient;
	}
	else if (FParse::Param(Cmd, TEXT("NightmareNetClient")))
	{
		bActive = true;
		Mode = EMode::Client;
		Step = EStep::ClientWaitPlaying;
	}
	if (bActive)
	{
		UE_LOG(LogNightmareNetTest, Display, TEXT("NETTEST BEGIN mode=%s"),
			Mode == EMode::Host ? TEXT("host") : TEXT("client"));
	}
}

TStatId UNightmareNetTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNightmareNetTestSubsystem, STATGROUP_Tickables);
}

void UNightmareNetTestSubsystem::Report(bool bPass, const FString& StepName)
{
	if (bPass) { ++PassCount; } else { ++FailCount; }
	UE_LOG(LogNightmareNetTest, Display, TEXT("NETTEST %s: %s"),
		bPass ? TEXT("PASS") : TEXT("FAIL"), *StepName);
}

void UNightmareNetTestSubsystem::Advance(EStep Next)
{
	Step = Next;
	StepTime = 0.0f;
	ActionTimer = 0.0f;
}

void UNightmareNetTestSubsystem::Finish()
{
	UE_LOG(LogNightmareNetTest, Display, TEXT("NETTEST DONE mode=%s pass=%d fail=%d"),
		Mode == EMode::Host ? TEXT("host") : TEXT("client"), PassCount, FailCount);
	bActive = false;
	if (UWorld* World = GetWorld())
	{
		UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
	}
}

int32 UNightmareNetTestSubsystem::CountActors(UClass* Class) const
{
	int32 Count = 0;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World, Class); It; ++It) { ++Count; }
	}
	return Count;
}

FString UNightmareNetTestSubsystem::InventorySignature(ANightmareDevCharacter* Pawn) const
{
	if (!Pawn || !Pawn->GetInventory()) { return TEXT("none"); }
	FString Sig;
	for (int32 Slot = 0; Slot < Pawn->GetInventory()->GetSlotCount(); ++Slot)
	{
		const UNightmareItemInstance* Item = Pawn->GetInventory()->GetSlotItem(Slot);
		Sig += Item
			? FString::Printf(TEXT("[%s uses=%d]"), *Item->GetItemId().ToString(), Item->GetRemainingUses())
			: TEXT("[empty]");
	}
	return Sig;
}

void UNightmareNetTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive) { return; }
	UWorld* World = GetWorld();
	if (!World) { return; }
	StepTime += DeltaTime;
	TotalTime += DeltaTime;
	if (TotalTime > TotalTimeout)
	{
		Report(false, TEXT("total-timeout"));
		Finish();
		return;
	}
	const bool bTimedOut = StepTime > StepTimeout;
	if (Mode == EMode::Host)
	{
		// Latch client evidence whenever it happens: the client
		// quits as soon as its own checks pass, which can be
		// before the host reaches the roll-check step.
		if (ANightmareDevCharacter* Remote = RemotePawn(World))
		{
			if (Remote->GetRollsPerformed() >= 1) { bSawClientRoll = true; }
			if (Remote->GetAmmo()) { SawClientAmmo = Remote->GetAmmo()->GetAmmoInMagazine(); }
		}
	}
	ANightmareFlowGameMode* GM = World->GetAuthGameMode<ANightmareFlowGameMode>();
	ANightmareGameState* GS = World->GetGameState<ANightmareGameState>();

	switch (Step)
	{
	case EStep::HostWaitClient:
		if (GM && GM->GetHumanPlayerCount() >= 2)
		{
			Report(true, FString::Printf(TEXT("host-join humans=%d"), GM->GetHumanPlayerCount()));
			GM->SetCompanionCount(3);
			if (APlayerController* HostPC = World->GetFirstPlayerController())
			{
				GM->StartGameplay(HostPC);
			}
			Advance(EStep::HostWaitPlaying);
		}
		else if (bTimedOut) { Report(false, TEXT("host-join")); Finish(); }
		break;

	case EStep::HostWaitPlaying:
		if (GM && GM->GetFlowPhase() == ENightmareFlowPhase::Playing && StepTime > 2.0f)
		{
			const int32 Pawns = CountActors(ANightmareDevCharacter::StaticClass());
			const int32 Companions = CountActors(ANightmareCompanionActor::StaticClass());
			const int32 Pickups = CountActors(ANightmarePickupActor::StaticClass());
			const int32 Enemies = CountActors(ANightmareEnemyActor::StaticClass());
			BaselineCrates = CountActors(ANightmareDestructibleCrate::StaticClass());
			BaselineEnemies = Enemies;
			UE_LOG(LogNightmareNetTest, Display,
				TEXT("NETTEST host world pawns=%d companions=%d pickups=%d enemies=%d crates=%d"),
				Pawns, Companions, Pickups, Enemies, BaselineCrates);
			Report(Pawns == 2, TEXT("host-player-spawn-2"));
			Report(Companions == 2, TEXT("host-companions-cap4")); // 2 humans + 2 NPC
			Report(Pickups > 0 && Enemies > 0, TEXT("host-world-spawn"));
			Report(BaselineCrates > 0, FString::Printf(TEXT("host-crates count=%d"), BaselineCrates));
			// Freeze companions/enemies so the scripted collect/use
			// sequence is not raced by AI; sync checks unfreeze one.
			for (TActorIterator<ANightmareCompanionActor> It(World); It; ++It) { It->SetGameplayFrozen(true); }
			for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It) { It->SetGameplayFrozen(true); }
			Advance(EStep::HostTeleportToPickup);
		}
		else if (bTimedOut) { Report(false, TEXT("host-playing")); Finish(); }
		break;

	case EStep::HostTeleportToPickup:
	{
		ANightmareDevCharacter* Client = RemotePawn(World);
		ANightmarePickupActor* Target = nullptr;
		for (TActorIterator<ANightmarePickupActor> It(World); It; ++It)
		{
			if (!It->IsCollected()
				&& It->GetItemDef().InteractMode == ENightmareItemInteractMode::HoldToUse)
			{
				Target = *It;
				break;
			}
		}
		if (Client && Target)
		{
			BaselineInventory = InventorySignature(Client);
			Client->SetActorLocation(Target->GetActorLocation() + FVector(100.0f, 0.0f, 60.0f),
				false, nullptr, ETeleportType::TeleportPhysics);
			if (UCharacterMovementComponent* Move = Client->GetCharacterMovement())
			{
				Move->StopMovementImmediately();
			}
			UE_LOG(LogNightmareNetTest, Display,
				TEXT("NETTEST host teleported client to pickup id=%s inv=%s"),
				*Target->GetItemDef().ItemId.ToString(), *BaselineInventory);
			Advance(EStep::HostWaitCollect);
		}
		else if (bTimedOut) { Report(false, TEXT("host-teleport-pickup")); Finish(); }
		break;
	}

	case EStep::HostWaitCollect:
	{
		ANightmareDevCharacter* Client = RemotePawn(World);
		if (Client && Client->GetInventory() && Client->GetInventory()->CountOccupied() >= 1)
		{
			Report(true, FString::Printf(TEXT("host-collect-rpc inv=%s"),
				*InventorySignature(Client)));
			Advance(EStep::HostSpawnTouch);
		}
		else if (bTimedOut) { Report(false, TEXT("host-collect-rpc")); Advance(EStep::HostSpawnTouch); }
		break;
	}

	case EStep::HostSpawnTouch:
	{
		ANightmareDevCharacter* Client = RemotePawn(World);
		if (Client)
		{
			BaselineInventory = InventorySignature(Client);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ANightmarePickupActor* Touch = World->SpawnActor<ANightmarePickupActor>(
				ANightmarePickupActor::StaticClass(),
				Client->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f),
				FRotator::ZeroRotator, Params);
			if (Touch)
			{
				FNightmareItemDef Def;
				Def.ItemId = TEXT("NetTestTouch");
				Def.DisplayName = TEXT("NetTestTouch");
				Def.InteractMode = ENightmareItemInteractMode::TouchInstant;
				Def.EffectType = ENightmareItemEffectType::Stamina;
				Def.StaminaDeltaOnUse = 25.0f;
				Touch->SetItemDef(Def);
				TouchPickup = Touch;
			}
			Advance(EStep::HostWaitTouchAndUse);
		}
		else if (bTimedOut) { Report(false, TEXT("host-touch-spawn")); Finish(); }
		break;
	}

	case EStep::HostWaitTouchAndUse:
	{
		ANightmareDevCharacter* Client = RemotePawn(World);
		const bool bTouchDone = !TouchPickup.IsValid() || TouchPickup->IsCollected();
		const bool bUsed = Client && InventorySignature(Client) != BaselineInventory;
		if (bTouchDone && bUsed)
		{
			Report(true, TEXT("host-touch-apply"));
			Report(true, FString::Printf(TEXT("host-use-rpc inv=%s"),
				*InventorySignature(Client)));
			Advance(EStep::HostDamageEnemyAndBreakCrate);
		}
		else if (bTimedOut)
		{
			Report(bTouchDone, TEXT("host-touch-apply"));
			Report(bUsed, TEXT("host-use-rpc"));
			Advance(EStep::HostDamageEnemyAndBreakCrate);
		}
		break;
	}

	case EStep::HostDamageEnemyAndBreakCrate:
	{
		bool bEnemyDamaged = false;
		for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
		{
			It->SetGameplayFrozen(false);
			bEnemyDamaged = It->TryTakeProjectileHit(10.0f);
			It->SetGameplayFrozen(true);
			break;
		}
		Report(bEnemyDamaged, TEXT("host-enemy-damage"));
		bool bCrateBroke = false;
		for (TActorIterator<ANightmareDestructibleCrate> It(World); It; ++It)
		{
			if (It->GetHealth() <= 200.0f) // destructible batch, not 100k props
			{
				bCrateBroke = It->ApplyCrateDamage(10000.0f, FVector(200.0f, 0.0f, 100.0f));
				break;
			}
		}
		Report(bCrateBroke, TEXT("host-crate-break"));
		Advance(EStep::HostWaitClientActions);
		break;
	}

	case EStep::HostWaitClientActions:
	{
		ANightmareDevCharacter* Client = RemotePawn(World);
		const bool bClientRolled = bSawClientRoll || (Client && Client->GetRollsPerformed() >= 1);
		const bool bAmmo = SawClientAmmo >= 0;
		if (bClientRolled && StepTime > 1.0f)
		{
			Report(true, TEXT("host-client-roll-visual"));
			Report(bAmmo, FString::Printf(TEXT("host-client-ammo ammo=%d"), SawClientAmmo));
			Advance(EStep::HostWaitLogoutRefill);
		}
		else if (bTimedOut)
		{
			Report(bClientRolled, TEXT("host-client-roll-visual"));
			Advance(EStep::HostWaitLogoutRefill);
		}
		break;
	}

	case EStep::HostWaitLogoutRefill:
		if (GM && GM->GetHumanPlayerCount() <= 1)
		{
			const int32 Companions = CountActors(ANightmareCompanionActor::StaticClass());
			Report(Companions >= 3, FString::Printf(
				TEXT("host-logout-companion-refill companions=%d"), Companions));
			Finish();
		}
		else if (StepTime > 60.0f)
		{
			Report(false, TEXT("host-logout-companion-refill"));
			Finish();
		}
		break;

	case EStep::ClientWaitPlaying:
		if (GS && GS->FlowPhase == ENightmareFlowPhase::Playing && LocalPawn(World) && StepTime > 2.0f)
		{
			const int32 Companions = CountActors(ANightmareCompanionActor::StaticClass());
			const int32 Pickups = CountActors(ANightmarePickupActor::StaticClass());
			const int32 Enemies = CountActors(ANightmareEnemyActor::StaticClass());
			BaselineCrates = CountActors(ANightmareDestructibleCrate::StaticClass());
			BaselineEnemies = Enemies;
			int32 RolledDefs = 0;
			FString SampleDef;
			for (TActorIterator<ANightmarePickupActor> It(World); It; ++It)
			{
				const FNightmareItemDef Def = It->GetItemDef();
				if (Def.ItemId != FName(TEXT("Pickup")))
				{
					++RolledDefs;
					if (SampleDef.IsEmpty())
					{
						SampleDef = FString::Printf(TEXT("%s mode=%d delta=%.0f"),
							*Def.ItemId.ToString(), static_cast<int32>(Def.InteractMode),
							Def.StaminaDeltaOnUse);
					}
				}
			}
			UE_LOG(LogNightmareNetTest, Display,
				TEXT("NETTEST client world companions=%d pickups=%d rolledDefs=%d sample=%s enemies=%d crates=%d humans=%d"),
				Companions, Pickups, RolledDefs, *SampleDef, Enemies, BaselineCrates,
				GS->HumanPlayerCount);
			Report(true, TEXT("client-pawn-spawn"));
			Report(Companions == 2, TEXT("client-companions-replicated"));
			Report(Pickups > 0 && RolledDefs > 0, TEXT("client-pickup-defs-replicated"));
			Report(Enemies > 0, TEXT("client-enemies-replicated"));
			Report(BaselineCrates > 0, FString::Printf(TEXT("client-crates count=%d"), BaselineCrates));
			Advance(EStep::ClientCollect);
		}
		else if (bTimedOut) { Report(false, TEXT("client-playing")); Finish(); }
		break;

	case EStep::ClientCollect:
	{
		ANightmareDevCharacter* Pawn = LocalPawn(World);
		ActionTimer -= DeltaTime;
		if (Pawn && ActionTimer <= 0.0f)
		{
			ActionTimer = 1.0f;
			Pawn->TryCollectNearbyPickups(); // Server RPC path
		}
		if (Pawn && Pawn->GetInventory() && Pawn->GetInventory()->CountOccupied() >= 1)
		{
			BaselineInventory = InventorySignature(Pawn);
			Report(true, FString::Printf(TEXT("client-collect-inventory-replicated inv=%s feedback=%d"),
				*BaselineInventory, Pawn->GetHudFeedbackCount()));
			Report(Pawn->GetHudFeedbackCount() >= 1, TEXT("client-collect-feedback-rpc"));
			Advance(EStep::ClientUse);
		}
		else if (bTimedOut) { Report(false, TEXT("client-collect-inventory-replicated")); Advance(EStep::ClientUse); }
		break;
	}

	case EStep::ClientUse:
	{
		ANightmareDevCharacter* Pawn = LocalPawn(World);
		if (!bFired && StepTime > 3.0f && Pawn) // let touch item land first
		{
			bFired = true;
			Pawn->TryUseInventorySlot(0); // Server RPC path
		}
		if (Pawn && bFired && InventorySignature(Pawn) != BaselineInventory)
		{
			Report(true, FString::Printf(TEXT("client-use-inventory-replicated inv=%s"),
				*InventorySignature(Pawn)));
			bFired = false;
			Advance(EStep::ClientFireReloadRoll);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("client-use-inventory-replicated"));
			bFired = false;
			Advance(EStep::ClientFireReloadRoll);
		}
		break;
	}

	case EStep::ClientFireReloadRoll:
	{
		ANightmareDevCharacter* Pawn = LocalPawn(World);
		if (!Pawn) { break; }
		if (!bFired && StepTime > 0.5f)
		{
			bFired = true;
			Pawn->TryFireProjectile();
			UE_LOG(LogNightmareNetTest, Display, TEXT("NETTEST client fired ammo=%d"),
				Pawn->GetAmmo() ? Pawn->GetAmmo()->GetAmmoInMagazine() : -1);
		}
		else if (bFired && !bReloaded && StepTime > 1.5f)
		{
			bReloaded = true;
			Pawn->TryReload(); // Server RPC path
		}
		else if (bReloaded && !bRolled && StepTime > 4.0f)
		{
			bRolled = true;
			const bool bRollOk = Pawn->TryStartRoll(Pawn->GetActorForwardVector());
			Report(bRollOk, TEXT("client-roll-local"));
		}
		if (bRolled && StepTime > 5.0f)
		{
			const int32 Ammo = Pawn->GetAmmo() ? Pawn->GetAmmo()->GetAmmoInMagazine() : -1;
			Report(Ammo == 8, FString::Printf(TEXT("client-reload-ammo-replicated ammo=%d"), Ammo));
			Advance(EStep::ClientWaitSync);
		}
		else if (bTimedOut)
		{
			Report(false, TEXT("client-fire-reload-roll"));
			Advance(EStep::ClientWaitSync);
		}
		break;
	}

	case EStep::ClientWaitSync:
	{
		bool bEnemyHurt = false;
		for (TActorIterator<ANightmareEnemyActor> It(World); It; ++It)
		{
			if (It->GetEnemyHealth()
				&& It->GetEnemyHealth()->GetCurrentHealth() < It->GetEnemyHealth()->GetMaxHealth())
			{
				bEnemyHurt = true;
				break;
			}
		}
		const int32 Crates = CountActors(ANightmareDestructibleCrate::StaticClass());
		if (bEnemyHurt && BaselineCrates > 0 && Crates < BaselineCrates)
		{
			Report(true, TEXT("client-enemy-health-replicated"));
			Report(true, FString::Printf(TEXT("client-crate-break-replicated crates=%d->%d"),
				BaselineCrates, Crates));
			Finish(); // quitting exercises host logout refill
		}
		else if (bTimedOut)
		{
			Report(bEnemyHurt, TEXT("client-enemy-health-replicated"));
			Report(BaselineCrates > 0 && Crates < BaselineCrates,
				FString::Printf(TEXT("client-crate-break-replicated crates=%d->%d"),
					BaselineCrates, Crates));
			Finish();
		}
		break;
	}

	case EStep::Done:
		Finish();
		break;
	}
}
