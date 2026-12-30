// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ProductTypes.h"
#include "Aisle_RushGameState.generated.h"

class UCartScoreTrackerComponent;
class UTexture2D;

USTRUCT(BlueprintType)
struct AISLE_RUSH_API FAisleShoppingListItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|ShoppingList")
	FName ProductId = NAME_None;

	/** Normalized key used to match AProductItem instances against this entry */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|ShoppingList")
	FString Key;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|ShoppingList")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|ShoppingList")
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|ShoppingList")
	float Price = 0.0f;
};

UENUM(BlueprintType)
enum class EAisleMatchPhase : uint8
{
	Countdown  UMETA(DisplayName = "Countdown"),
	InProgress UMETA(DisplayName = "In Progress"),
	Finished   UMETA(DisplayName = "Finished")
};

USTRUCT(BlueprintType)
struct AISLE_RUSH_API FAisleCompetitorScore
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Score")
	FString CompetitorName = TEXT("Competitor");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Score")
	float TotalPrice = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Score")
	int32 ItemCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Score")
	bool bIsPlayer = false;

	UPROPERTY()
	TWeakObjectPtr<AActor> ActorRef;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchPhaseChanged, EAisleMatchPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchTimeUpdated, float, RemainingTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTargetPriceChanged, float, NewTargetPrice);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnMatchFinished, FString, WinnerName, float, WinnerPrice, bool, bIsDraw);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLeaderboardUpdated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnShoppingListUpdated);

/**
 * Offline GameState for competitive supermarket matches against NPC shoppers.
 * Tracks every competitor's total collected price and decides the winner by highest TotalPrice.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AAisle_RushGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AAisle_RushGameState();

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	EAisleMatchPhase MatchPhase = EAisleMatchPhase::Countdown;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	float RemainingTime = 90.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	float CountdownTime = 3.0f;

	/** Target cart price required to win immediately at the checkout zone */
	UPROPERTY(BlueprintReadOnly, Category = "Match|Goal")
	float TargetPrice = 1500.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Match|Result")
	FString WinnerName;

	UPROPERTY(BlueprintReadOnly, Category = "Match|Result")
	float WinnerPrice = 0.0f;

	/** 0 = Player 1, 1 = Player 2, -1 = none/draw */
	UPROPERTY(BlueprintReadOnly, Category = "Match|Result")
	int32 WinnerPlayerIndex = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Match|Result")
	bool bWinnerIsPlayer = false;

	UPROPERTY(BlueprintReadOnly, Category = "Match|Result")
	bool bIsDraw = false;

	/** True if the winner reached TargetPrice at the checkout zone before the timer hit 0:00 */
	UPROPERTY(BlueprintReadOnly, Category = "Match|Result")
	bool bWonByTargetPrice = false;

	/** Number of shopping list items checked by the winner (or tied count on draw) */
	UPROPERTY(BlueprintReadOnly, Category = "Match|Result")
	int32 WinnerChecklistCount = 0;

	/** Total number of items in the shopping list when the match ended */
	UPROPERTY(BlueprintReadOnly, Category = "Match|Result")
	int32 WinnerChecklistRequired = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match|Score")
	TArray<FAisleCompetitorScore> Competitors;

	/** Shared random shopping list required (together with TargetPrice) to win at checkout */
	UPROPERTY(BlueprintReadOnly, Category = "Match|ShoppingList")
	TArray<FAisleShoppingListItem> ShoppingList;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchPhaseChanged OnMatchPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchTimeUpdated OnMatchTimeUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnTargetPriceChanged OnTargetPriceChanged;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchFinished OnMatchFinished;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnLeaderboardUpdated OnLeaderboardUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnShoppingListUpdated OnShoppingListUpdated;

	UFUNCTION(BlueprintCallable, Category = "Match|Score")
	void RegisterCompetitor(AActor* CompetitorActor, const FString& DisplayName, bool bIsPlayer);

	UFUNCTION(BlueprintCallable, Category = "Match|Score")
	void AddCompetitorPrice(AActor* CompetitorActor, float Amount, int32 ItemCount = 1);

	UFUNCTION(BlueprintCallable, Category = "Match|Score")
	void SetCompetitorScore(AActor* CompetitorActor, float NewTotalPrice, int32 NewItemCount);

	UFUNCTION(BlueprintPure, Category = "Match|Score")
	bool GetCompetitorScore(const AActor* CompetitorActor, float& OutTotalPrice, int32& OutItemCount) const;

	UFUNCTION(BlueprintPure, Category = "Match|Score")
	TArray<FAisleCompetitorScore> GetLeaderboardSorted() const;

	UFUNCTION(BlueprintPure, Category = "Match")
	FString GetFormattedRemainingTime() const;

	/** Builds a stable normalized matching key from product data */
	UFUNCTION(BlueprintPure, Category = "Match|ShoppingList")
	static FString MakeShoppingListKey(const FProductData& Data);

	/** Returns how many items from ShoppingList are currently inside CartTracker */
	UFUNCTION(BlueprintPure, Category = "Match|ShoppingList")
	int32 GetCartShoppingListProgress(const UCartScoreTrackerComponent* CartTracker, int32& OutRequiredCount) const;

	/** Returns true when CartTracker contains every item in ShoppingList (or list is empty) */
	UFUNCTION(BlueprintPure, Category = "Match|ShoppingList")
	bool DoesCartHaveAllShoppingListItems(const UCartScoreTrackerComponent* CartTracker) const;

	void SetShoppingList(const TArray<FAisleShoppingListItem>& NewList);
	void ResetAllScores();
	void SetMatchPhase(EAisleMatchPhase NewPhase);
	void SetRemainingTime(float NewTime);
	void SetCountdownTime(float NewTime);
	void SetTargetPrice(float NewTargetPrice);
	void SetWinnerResult(const FString& InWinnerName, float InWinnerPrice, bool bInWinnerIsPlayer, bool bInIsDraw, int32 InWinnerPlayerIndex = -1, bool bInWonByTargetPrice = false);
	void SetWinnerChecklistScore(int32 InCheckedCount, int32 InRequiredCount);
	void ClearWinnerResult();
};
