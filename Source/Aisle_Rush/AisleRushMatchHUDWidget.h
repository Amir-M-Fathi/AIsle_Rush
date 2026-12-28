// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Aisle_RushGameState.h"
#include "AisleRushMatchHUDWidget.generated.h"

/**
 * Clean UMG Widget base class for designers to build the Match UI visually in Blueprints.
 * Create a Widget Blueprint inheriting from AisleRushMatchHUDWidget, design your layout,
 * and implement the events below (no C++ editing needed).
 */
UCLASS(Abstract, Blueprintable)
class AISLE_RUSH_API UAisleRushMatchHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Called whenever Player 1 or Player 2 cart price/item count changes */
	UFUNCTION(BlueprintImplementableEvent, Category = "Match UI|Events")
	void OnScoresUpdated(float Player1Price, int32 Player1Items, float Player2Price, int32 Player2Items);

	/** Called whenever the match timer updates */
	UFUNCTION(BlueprintImplementableEvent, Category = "Match UI|Events")
	void OnTimerUpdated(const FString& FormattedTime, float RemainingSeconds);

	/** Called whenever the match phase changes (Countdown / InProgress / Finished) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Match UI|Events")
	void OnPhaseChanged(EAisleMatchPhase NewPhase);

	/** Called whenever the match target price changes */
	UFUNCTION(BlueprintImplementableEvent, Category = "Match UI|Events")
	void OnTargetPriceChanged(float NewTargetPrice);

	/** Called whenever the shared random shopping list changes */
	UFUNCTION(BlueprintImplementableEvent, Category = "Match UI|Events")
	void OnShoppingListUpdated(const TArray<FAisleShoppingListItem>& Items);

	/** Called when the match finishes with the winner info */
	UFUNCTION(BlueprintImplementableEvent, Category = "Match UI|Events")
	void OnMatchEnded(const FString& WinnerName, float WinnerPrice, bool bIsDraw);

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	TArray<FAisleShoppingListItem> GetShoppingList() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	float GetTargetPrice() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	int32 GetWinnerPlayerIndex() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	bool DidWinByTargetPrice() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	float GetPlayer1Price() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	int32 GetPlayer1ItemCount() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	float GetPlayer2Price() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	int32 GetPlayer2ItemCount() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	FString GetFormattedTime() const;

	UFUNCTION(BlueprintPure, Category = "Match UI|Data")
	TArray<FAisleCompetitorScore> GetSortedLeaderboard() const;

	/** Manually pushes current GameState data into the Blueprint events */
	UFUNCTION(BlueprintCallable, Category = "Match UI|Data")
	void RefreshUI();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY()
	TWeakObjectPtr<AAisle_RushGameState> CachedGameState;

	UFUNCTION()
	void HandleLeaderboardUpdated();

	UFUNCTION()
	void HandleTimeUpdated(float RemainingTime);

	UFUNCTION()
	void HandleTargetPriceChanged(float NewTargetPrice);

	UFUNCTION()
	void HandleShoppingListUpdated();

	UFUNCTION()
	void HandlePhaseChanged(EAisleMatchPhase NewPhase);

	UFUNCTION()
	void HandleMatchFinished(FString WinnerName, float WinnerPrice, bool bIsDraw);
};
