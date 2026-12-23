// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Aisle_RushPlayerState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerPriceChanged, float, NewTotalPrice, int32, NewItemCount);

/**
 * Replicated player state for 1v1 Aisle Rush matches.
 * Tracks each player's total cart price (used to determine the winner) and item count.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AAisle_RushPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	AAisle_RushPlayerState();

	/** Total price/cost of all products scored by this player (highest wins) */
	UPROPERTY(ReplicatedUsing = OnRep_ScoreStats, BlueprintReadOnly, Category = "Match|Score")
	float TotalPrice = 0.0f;

	/** Total number of products scored by this player */
	UPROPERTY(ReplicatedUsing = OnRep_ScoreStats, BlueprintReadOnly, Category = "Match|Score")
	int32 ItemCount = 0;

	/** Slot index in the 1v1 match (0 = Host / Player 1, 1 = Client / Player 2) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Player")
	int32 PlayerSlotIndex = -1;

	/** Fires on server and clients whenever TotalPrice or ItemCount changes */
	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnPlayerPriceChanged OnPriceChanged;

	/** Server-only: adds price and item count to this player */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Match|Score")
	void AddPrice(float Amount, int32 Count = 1);

	/** Server-only: overwrites total price and item count */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Match|Score")
	void SetTotalPrice(float NewTotalPrice, int32 NewItemCount);

	/** Server-only: resets score to zero for a new match */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Match|Score")
	void ResetScore();

	/** Server-only: sets slot index (0 or 1) */
	void SetPlayerSlotIndex(int32 NewSlotIndex);

	UFUNCTION(BlueprintPure, Category = "Match|Score")
	float GetTotalPrice() const { return TotalPrice; }

	UFUNCTION(BlueprintPure, Category = "Match|Score")
	int32 GetItemCount() const { return ItemCount; }

	UFUNCTION(BlueprintPure, Category = "Match|Player")
	int32 GetPlayerSlotIndex() const { return PlayerSlotIndex; }

protected:
	UFUNCTION()
	void OnRep_ScoreStats();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
