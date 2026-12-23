// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushGameState.h"
#include "Aisle_RushPlayerState.h"
#include "Net/UnrealNetwork.h"

AAisle_RushGameState::AAisle_RushGameState()
{
	bReplicates = true;
}

void AAisle_RushGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AAisle_RushGameState, MatchPhase);
	DOREPLIFETIME(AAisle_RushGameState, RemainingTime);
	DOREPLIFETIME(AAisle_RushGameState, CountdownTime);
	DOREPLIFETIME(AAisle_RushGameState, RequiredPlayers);
	DOREPLIFETIME(AAisle_RushGameState, WinnerName);
	DOREPLIFETIME(AAisle_RushGameState, WinnerSlotIndex);
	DOREPLIFETIME(AAisle_RushGameState, WinnerPrice);
	DOREPLIFETIME(AAisle_RushGameState, bIsDraw);
}

TArray<AAisle_RushPlayerState*> AAisle_RushGameState::GetLeaderboardSorted() const
{
	TArray<AAisle_RushPlayerState*> Result;
	for (APlayerState* PS : PlayerArray)
	{
		if (AAisle_RushPlayerState* AislePS = Cast<AAisle_RushPlayerState>(PS))
		{
			Result.Add(AislePS);
		}
	}

	Result.Sort([](const AAisle_RushPlayerState& A, const AAisle_RushPlayerState& B)
	{
		if (!FMath::IsNearlyEqual(A.TotalPrice, B.TotalPrice))
		{
			return A.TotalPrice > B.TotalPrice;
		}
		return A.ItemCount > B.ItemCount;
	});

	return Result;
}

AAisle_RushPlayerState* AAisle_RushGameState::GetOpponentPlayerState(const APlayerState* SelfPlayerState) const
{
	for (APlayerState* PS : PlayerArray)
	{
		if (PS && PS != SelfPlayerState)
		{
			if (AAisle_RushPlayerState* AislePS = Cast<AAisle_RushPlayerState>(PS))
			{
				return AislePS;
			}
		}
	}
	return nullptr;
}

FString AAisle_RushGameState::GetFormattedRemainingTime() const
{
	const int32 TotalSeconds = FMath::Max(0, FMath::CeilToInt(RemainingTime));
	const int32 Minutes = TotalSeconds / 60;
	const int32 Seconds = TotalSeconds % 60;
	return FString::Printf(TEXT("%02d:%02d"), Minutes, Seconds);
}

void AAisle_RushGameState::SetMatchPhase(EAisleMatchPhase NewPhase)
{
	if (!HasAuthority() || MatchPhase == NewPhase)
	{
		return;
	}

	MatchPhase = NewPhase;
	OnMatchPhaseChanged.Broadcast(MatchPhase);
}

void AAisle_RushGameState::SetRemainingTime(float NewTime)
{
	if (!HasAuthority())
	{
		return;
	}

	RemainingTime = FMath::Max(0.0f, NewTime);
	OnMatchTimeUpdated.Broadcast(RemainingTime);
}

void AAisle_RushGameState::SetCountdownTime(float NewTime)
{
	if (!HasAuthority())
	{
		return;
	}

	CountdownTime = FMath::Max(0.0f, NewTime);
}

void AAisle_RushGameState::SetWinnerResult(const FString& InWinnerName, int32 InWinnerSlotIndex, float InWinnerPrice, bool bInIsDraw)
{
	if (!HasAuthority())
	{
		return;
	}

	WinnerName = InWinnerName;
	WinnerSlotIndex = InWinnerSlotIndex;
	WinnerPrice = InWinnerPrice;
	bIsDraw = bInIsDraw;
	OnMatchFinished.Broadcast(WinnerName, WinnerPrice, bIsDraw);
}

void AAisle_RushGameState::ClearWinnerResult()
{
	if (!HasAuthority())
	{
		return;
	}

	WinnerName.Reset();
	WinnerSlotIndex = -1;
	WinnerPrice = 0.0f;
	bIsDraw = false;
}

void AAisle_RushGameState::OnRep_MatchPhase()
{
	OnMatchPhaseChanged.Broadcast(MatchPhase);
}

void AAisle_RushGameState::OnRep_RemainingTime()
{
	OnMatchTimeUpdated.Broadcast(RemainingTime);
}

void AAisle_RushGameState::OnRep_WinnerInfo()
{
	if (MatchPhase == EAisleMatchPhase::Finished)
	{
		OnMatchFinished.Broadcast(WinnerName, WinnerPrice, bIsDraw);
	}
}
