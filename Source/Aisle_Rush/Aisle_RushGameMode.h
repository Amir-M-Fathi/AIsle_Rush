// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Aisle_RushGameMode.generated.h"

class AAisle_RushGameState;
class UDataTable;

/**
 * Local 2-player split-screen GameMode for Aisle Rush.
 * Player 1 uses Keyboard + Mouse; Player 2 uses Gamepad (Xbox, PlayStation, or generic XInput).
 * Uses the user's BP_ShoppingCart Blueprint directly and attaches UCartScoreTrackerComponent
 * so dropped products automatically update each player's TotalPrice.
 */
UCLASS(abstract)
class AISLE_RUSH_API AAisle_RushGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAisle_RushGameMode();

	/** Automatically create Local Player 2 for split-screen on BeginPlay */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|Splitscreen")
	bool bEnableTwoPlayerSplitscreen = true;

	/** Minimum horizontal separation (cm) between Player 1 and Player 2 spawns/carts */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|Splitscreen", meta = (ClampMin = "150.0"))
	float PlayerSeparationDistance = 320.0f;

	/** Automatically spawn a personal BP_ShoppingCart for each player */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|Cart")
	bool bAutoSpawnPlayerCarts = true;

	/** Blueprint class to spawn for each player's shopping cart (defaults to /Game/MyStuff/Blueprints/BP_ShoppingCart) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|Cart")
	TSubclassOf<AActor> CartBlueprintClass;

	/** Actor tag used to find random spawn points in the level (falls back to PlayerStart actors) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|Spawns")
	FName SpawnPointTag = FName("SpawnPoint");

	/** Target cart price ($) required to win immediately at the checkout zone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Goal", meta = (ClampMin = "0.0"))
	float TargetPrice = 1500.0f;

	/** Number of random regular priced products picked for the shared shopping list at match start */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|ShoppingList", meta = (ClampMin = "0", ClampMax = "12"))
	int32 ShoppingListCount = 5;

	/** DataTable (row struct FProductData) used to build the shared random shopping list */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|ShoppingList")
	TObjectPtr<UDataTable> ShoppingListDataTable;

	/** Generates a new shared random shopping list (regular priced items only) and pushes it to GameState */
	UFUNCTION(BlueprintCallable, Category = "Match|ShoppingList")
	void GenerateRandomShoppingList();

	/** If true, the countdown/match timer starts automatically on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Timer")
	bool bAutoStartMatch = true;

	/** Match duration in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Timer", meta = (ClampMin = "10.0"))
	float MatchDurationSeconds = 90.0f;

	/** Pre-match countdown duration in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Timer", meta = (ClampMin = "0.0"))
	float CountdownDurationSeconds = 3.0f;

	/** Respawn shelf products when restarting the match */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Timer")
	bool bRespawnShelvesOnRestart = true;

	/** Updates the target price at runtime and syncs it to GameState/UI */
	UFUNCTION(BlueprintCallable, Category = "Match|Goal")
	void SetTargetPrice(float NewTargetPrice);

	/** Checks a cart at the checkout zone; ends the match immediately if its price >= TargetPrice */
	UFUNCTION(BlueprintCallable, Category = "Match|Goal")
	bool TryCheckoutCart(AActor* CartActor, AActor* PlayerActor = nullptr);

	/** Starts the match countdown/timer manually */
	UFUNCTION(BlueprintCallable, Category = "Match")
	void StartMatch();

	/** Resets scores, respawns shelves, and restarts the match */
	UFUNCTION(BlueprintCallable, Category = "Match")
	void RestartMatch();

	/** Ends the match immediately and decides the winner by highest TotalPrice */
	UFUNCTION(BlueprintCallable, Category = "Match")
	void FinishMatch();

	/** Adds collected price/cost to a specific player (0 = P1, 1 = P2) */
	UFUNCTION(BlueprintCallable, Category = "Match|Score")
	void AddPlayerPriceByIndex(int32 PlayerIndex, float Amount, int32 ItemCount = 1);

	/** Adds collected price/cost to any competitor actor */
	UFUNCTION(BlueprintCallable, Category = "Match|Score")
	void AddCompetitorPrice(AActor* CompetitorActor, float Amount, int32 ItemCount = 1);

	/** Registers a player in the match leaderboard */
	UFUNCTION(BlueprintCallable, Category = "Match|Score")
	void RegisterCompetitor(AActor* CompetitorActor, const FString& DisplayName, bool bIsPlayer);

protected:
	virtual void BeginPlay() override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

private:
	FTimerHandle MatchTickTimerHandle;
	float InternalCountdownRemaining = 0.0f;
	float InternalMatchRemaining = 0.0f;

	TArray<FTransform> ShuffledSpawns;
	int32 NextSpawnIndex = 0;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> SpawnedCarts;

	void BuildShuffledSpawnList();
	void EnsureSecondLocalPlayer();
	void SeparatePlayersIfTooClose();
	void EnsurePlayerCart(APlayerController* PC, int32 PlayerIndex, const FString& Label);
	void SnapActorToFloor(AActor* Actor, AActor* IgnoreActor);
	void RegisterAllLocalPlayers();
	int32 ResolvePlayerIndex(const AActor* PlayerActor) const;
	void UpdateMatchTick();
	void StartCountdownOrMatch();
	void EvaluateWinner(AAisle_RushGameState* AisleGS);
	void RespawnAllShelfSpawners();
};
