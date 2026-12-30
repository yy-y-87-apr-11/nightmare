// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "NightmarePlayerState.generated.h"
UCLASS()
class NIGHTMARE_API ANightmarePlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	ANightmarePlayerState();
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Net")
	bool bEliminated;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Net")
	bool bReady;
	/** Observer intervention points, host-authoritative, feeds settlement. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Nightmare|Net")
	float ObserverScore = 0.0f;
	void AddObserverScore(float Points) { if (HasAuthority()) { ObserverScore += Points; } }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
