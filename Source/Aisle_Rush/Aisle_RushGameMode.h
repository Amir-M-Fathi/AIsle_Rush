// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Aisle_RushGameMode.generated.h"

class AAisle_RushGameState;
class AAisle_RushPlayerState;

/**
 * 1v1 Listen-Server GameMode for Aisle Rush.
 * Enforces a 2-player maximum, manages countdown/match timer, and picks the winner by highest TotalPrice.
 */
UCLASS(abstract)
class AISLE_RUSH_API AAisle_RushGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAisle_RushGameMode();

	/** Maximum number of players allowed (1v1 = 2) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|1v1")
	int32 MaxPlayers = 2;

	/** Match duration in seconds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|1v1", meta = (ClampMin = "10.0"))
	float MatchDurationSeconds = 120.0f;

	/** Pre-match countdown duration in seconds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|1v1", meta = (ClampMin = "0.0"))
	float CountdownDurationSeconds = 3.0f;

	/** Automatically begin countdown as soon as both players (2/2) are connected */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|1v1")
	bool bAutoStartWhenFull = true;

	/** Respawn shelf items when restarting a match */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Match|1v1")
	bool bRespawnShelvesOnRestart = true;

	/** Starts the match countdown immediately (works even with 1 player for editor testing) */
	UFUNCTION(BlueprintCallable, Category = "Match|1v1")
	void ForceStartMatch();

	/** Resets scores, respawns shelves, and restarts the match flow */
	UFUNCTION(BlueprintCallable, Category = "Match|1v1")
	void RestartMatch();

	/** Ends the match immediately and decides the winner by highest TotalPrice */
	UFUNCTION(BlueprintCallable, Category = "Match|1v1")
	void FinishMatch();

	/** Awards cart price/cost to a specific player (called by shopping cart / checkout Blueprints) */
	UFUNCTION(BlueprintCallable, Category = "Match|Score")
	void AddPlayerPrice(AController* PlayerController, float Amount, int32 ItemCount = 1);

	/** Convenience overload taking a Pawn directly */
	UFUNCTION(BlueprintCallable, Category = "Match|Score")
	void AddPlayerPriceByPawn(APawn* PlayerPawn, float Amount, int32 ItemCount = 1);

protected:
	virtual void BeginPlay() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

private:
	FTimerHandle MatchTickTimerHandle;
	float InternalCountdownRemaining = 0.0f;
	float InternalMatchRemaining = 0.0f;

	void UpdateMatchTick();
	void AssignPlayerSlot(APlayerController* NewPlayer);
	void EvaluateWinner(AAisle_RushGameState* AisleGS);
	void RespawnAllShelfSpawners();
};
