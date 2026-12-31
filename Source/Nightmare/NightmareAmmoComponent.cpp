// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareAmmoComponent.h"
#include "Net/UnrealNetwork.h"

UNightmareAmmoComponent::UNightmareAmmoComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // owner ticks us
	SetIsReplicatedByDefault(true);
	AmmoInMagazine = MagazineCapacity;
}

void UNightmareAmmoComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNightmareAmmoComponent, AmmoInMagazine);
	DOREPLIFETIME(UNightmareAmmoComponent, bReloading);
	DOREPLIFETIME(UNightmareAmmoComponent, ReloadTimeRemaining);
	DOREPLIFETIME(UNightmareAmmoComponent, GrenadesRemaining);
	DOREPLIFETIME(UNightmareAmmoComponent, MagazineCapacity);
	DOREPLIFETIME(UNightmareAmmoComponent, ReloadDurationSeconds);
}

bool UNightmareAmmoComponent::TryConsumeRound()
{
	if (bReloading || AmmoInMagazine <= 0)
	{
		return false;
	}
	--AmmoInMagazine;
	return true;
}

bool UNightmareAmmoComponent::TryStartReload()
{
	if (bReloading || AmmoInMagazine >= MagazineCapacity)
	{
		return false;
	}
	bReloading = true;
	ReloadTimeRemaining = FMath::Max(0.1f, ReloadDurationSeconds);
	return true;
}

void UNightmareAmmoComponent::TickAmmo(float DeltaSeconds)
{
	if (!bReloading)
	{
		return;
	}
	ReloadTimeRemaining -= DeltaSeconds;
	if (ReloadTimeRemaining <= 0.0f)
	{
		bReloading = false;
		ReloadTimeRemaining = 0.0f;
		AmmoInMagazine = MagazineCapacity; // reserve unlimited
	}
}

void UNightmareAmmoComponent::ResetAmmo()
{
	bReloading = false;
	ReloadTimeRemaining = 0.0f;
	AmmoInMagazine = MagazineCapacity;
	GrenadesRemaining = GrenadeCapacity;
}

bool UNightmareAmmoComponent::TryConsumeGrenade()
{
	if (GrenadesRemaining <= 0)
	{
		return false;
	}
	--GrenadesRemaining;
	return true;
}

void UNightmareAmmoComponent::SetMagazineProfile(int32 InCapacity, float InReloadSeconds)
{
	MagazineCapacity = FMath::Max(1, InCapacity);
	ReloadDurationSeconds = FMath::Max(0.1f, InReloadSeconds);
	ResetAmmo();
}

float UNightmareAmmoComponent::GetReloadProgress() const
{
	if (!bReloading)
	{
		return 1.0f;
	}
	const float Duration = FMath::Max(0.1f, ReloadDurationSeconds);
	return FMath::Clamp(1.0f - ReloadTimeRemaining / Duration, 0.0f, 1.0f);
}
