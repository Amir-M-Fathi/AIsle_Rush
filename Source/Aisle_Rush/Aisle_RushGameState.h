// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Aisle_RushGameState.generated.h"

class AAisle_RushPlayerState;

UENUM(BlueprintType)
enum class EAisleMatchPhase : uint8
{
	WaitingForPlayers UMETA(DisplayName = "Waiting For Players"),
	Countdown         UMETA(DisplayName = "Countdown"),
	InProgress        UMETA(DisplayName = "In Progress"),
	Finished          UMETA(DisplayName = "Finished")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchPhaseChanged, EAisleMatchPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchTimeUpdated, float, RemainingTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnMatchFinished, FString, WinnerName, float, WinnerPrice, bool, bIsDraw);

/**
 * Replicated game state for 1v1 Aisle Rush matches.
 * Broadcasts match phase, countdown/timer, and final winner based on highest TotalPrice.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AAisle_RushGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AAisle_RushGameState();

	UPROPERTY(ReplicatedUsing = OnRep_MatchPhase, BlueprintReadOnly, Category = "Match")
	EAisleMatchPhase MatchPhase = EAisleMatchPhase::WaitingForPlayers;

	UPROPERTY(ReplicatedUsing = OnRep_RemainingTime, BlueprintReadOnly, Category = "Match")
	float RemainingTime = 120.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	float CountdownTime = 3.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	int32 RequiredPlayers = 2;

	UPROPERTY(ReplicatedUsing = OnRep_WinnerInfo, BlueprintReadOnly, Category = "Match|Result")
	FString WinnerName;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Result")
	int32 WinnerSlotIndex = -1;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Result")
	float WinnerPrice = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Result")
	bool bIsDraw = false;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchPhaseChanged OnMatchPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchTimeUpdated OnMatchTimeUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchFinished OnMatchFinished;

	/** Returns all connected Aisle_RushPlayerStates sorted by highest TotalPrice first */
	UFUNCTION(BlueprintPure, Category = "Match")
	TArray<AAisle_RushPlayerState*> GetLeaderboardSorted() const;

	/** Returns the opponent's PlayerState in a 1v1 match, or nullptr if not present */
	UFUNCTION(BlueprintPure, Category = "Match")
	AAisle_RushPlayerState* GetOpponentPlayerState(const APlayerState* SelfPlayerState) const;

	/** Formats remaining match time as MM:SS */
	UFUNCTION(BlueprintPure, Category = "Match")
	FString GetFormattedRemainingTime() const;

	void SetMatchPhase(EAisleMatchPhase NewPhase);
	void SetRemainingTime(float NewTime);
	void SetCountdownTime(float NewTime);
	void SetWinnerResult(const FString& InWinnerName, int32 InWinnerSlotIndex, float InWinnerPrice, bool bInIsDraw);
	void ClearWinnerResult();

protected:
	UFUNCTION()
	void OnRep_MatchPhase();

	UFUNCTION()
	void OnRep_RemainingTime();

	UFUNCTION()
	void OnRep_WinnerInfo();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
