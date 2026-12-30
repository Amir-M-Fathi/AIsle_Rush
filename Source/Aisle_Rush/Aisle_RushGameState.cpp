// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushGameState.h"
#include "CartScoreTrackerComponent.h"
#include "ProductItem.h"

AAisle_RushGameState::AAisle_RushGameState()
{
}

void AAisle_RushGameState::RegisterCompetitor(AActor* CompetitorActor, const FString& DisplayName, bool bIsPlayer)
{
	if (!CompetitorActor)
	{
		return;
	}

	for (FAisleCompetitorScore& Entry : Competitors)
	{
		if (Entry.ActorRef.Get() == CompetitorActor)
		{
			Entry.CompetitorName = DisplayName;
			Entry.bIsPlayer = bIsPlayer;
			OnLeaderboardUpdated.Broadcast();
			return;
		}
	}

	FAisleCompetitorScore NewEntry;
	NewEntry.ActorRef = CompetitorActor;
	NewEntry.CompetitorName = DisplayName.IsEmpty() ? (bIsPlayer ? TEXT("You") : TEXT("NPC")) : DisplayName;
	NewEntry.TotalPrice = 0.0f;
	NewEntry.ItemCount = 0;
	NewEntry.bIsPlayer = bIsPlayer;
	Competitors.Add(NewEntry);

	OnLeaderboardUpdated.Broadcast();
}

void AAisle_RushGameState::AddCompetitorPrice(AActor* CompetitorActor, float Amount, int32 ItemCount)
{
	if (!CompetitorActor)
	{
		return;
	}

	for (FAisleCompetitorScore& Entry : Competitors)
	{
		if (Entry.ActorRef.Get() == CompetitorActor)
		{
			Entry.TotalPrice = FMath::Max(0.0f, Entry.TotalPrice + Amount);
			Entry.ItemCount = FMath::Max(0, Entry.ItemCount + ItemCount);
			OnLeaderboardUpdated.Broadcast();
			return;
		}
	}

	// Auto-register if not seen before
	RegisterCompetitor(CompetitorActor, CompetitorActor->GetName(), false);
	AddCompetitorPrice(CompetitorActor, Amount, ItemCount);
}

void AAisle_RushGameState::SetCompetitorScore(AActor* CompetitorActor, float NewTotalPrice, int32 NewItemCount)
{
	if (!CompetitorActor)
	{
		return;
	}

	for (FAisleCompetitorScore& Entry : Competitors)
	{
		if (Entry.ActorRef.Get() == CompetitorActor)
		{
			Entry.TotalPrice = FMath::Max(0.0f, NewTotalPrice);
			Entry.ItemCount = FMath::Max(0, NewItemCount);
			OnLeaderboardUpdated.Broadcast();
			return;
		}
	}

	RegisterCompetitor(CompetitorActor, CompetitorActor->GetName(), false);
	SetCompetitorScore(CompetitorActor, NewTotalPrice, NewItemCount);
}

bool AAisle_RushGameState::GetCompetitorScore(const AActor* CompetitorActor, float& OutTotalPrice, int32& OutItemCount) const
{
	for (const FAisleCompetitorScore& Entry : Competitors)
	{
		if (Entry.ActorRef.Get() == CompetitorActor)
		{
			OutTotalPrice = Entry.TotalPrice;
			OutItemCount = Entry.ItemCount;
			return true;
		}
	}

	OutTotalPrice = 0.0f;
	OutItemCount = 0;
	return false;
}

TArray<FAisleCompetitorScore> AAisle_RushGameState::GetLeaderboardSorted() const
{
	TArray<FAisleCompetitorScore> Sorted = Competitors;
	Sorted.RemoveAll([](const FAisleCompetitorScore& Entry)
	{
		return !Entry.ActorRef.IsValid();
	});

	Sorted.Sort([](const FAisleCompetitorScore& A, const FAisleCompetitorScore& B)
	{
		if (!FMath::IsNearlyEqual(A.TotalPrice, B.TotalPrice))
		{
			return A.TotalPrice > B.TotalPrice;
		}
		if (A.ItemCount != B.ItemCount)
		{
			return A.ItemCount > B.ItemCount;
		}
		return A.bIsPlayer && !B.bIsPlayer;
	});

	return Sorted;
}

FString AAisle_RushGameState::GetFormattedRemainingTime() const
{
	const int32 TotalSeconds = FMath::Max(0, FMath::CeilToInt(RemainingTime));
	const int32 Minutes = TotalSeconds / 60;
	const int32 Seconds = TotalSeconds % 60;
	return FString::Printf(TEXT("%02d:%02d"), Minutes, Seconds);
}

FString AAisle_RushGameState::MakeShoppingListKey(const FProductData& Data)
{
	FString Key = Data.ProductId.IsNone() ? Data.DisplayName.ToString() : Data.ProductId.ToString();
	Key.TrimStartAndEndInline();
	return Key.ToUpper();
}

void AAisle_RushGameState::SetShoppingList(const TArray<FAisleShoppingListItem>& NewList)
{
	ShoppingList = NewList;
	OnShoppingListUpdated.Broadcast();
}

int32 AAisle_RushGameState::GetCartShoppingListProgress(const UCartScoreTrackerComponent* CartTracker, int32& OutRequiredCount) const
{
	OutRequiredCount = ShoppingList.Num();
	if (!CartTracker || ShoppingList.Num() == 0)
	{
		return 0;
	}

	TSet<FString> CollectedKeys;
	for (const TWeakObjectPtr<AProductItem>& ItemRef : CartTracker->GetReceiptItems())
	{
		if (const AProductItem* Item = ItemRef.Get())
		{
			const FString Key = MakeShoppingListKey(Item->ProductData);
			if (!Key.IsEmpty())
			{
				CollectedKeys.Add(Key);
			}
		}
	}

	int32 MatchedCount = 0;
	for (const FAisleShoppingListItem& Required : ShoppingList)
	{
		if (CollectedKeys.Contains(Required.Key))
		{
			++MatchedCount;
		}
	}

	return MatchedCount;
}

bool AAisle_RushGameState::DoesCartHaveAllShoppingListItems(const UCartScoreTrackerComponent* CartTracker) const
{
	if (ShoppingList.Num() == 0)
	{
		return true;
	}

	int32 RequiredCount = 0;
	const int32 MatchedCount = GetCartShoppingListProgress(CartTracker, RequiredCount);
	return MatchedCount >= RequiredCount;
}

void AAisle_RushGameState::ResetAllScores()
{
	for (FAisleCompetitorScore& Entry : Competitors)
	{
		Entry.TotalPrice = 0.0f;
		Entry.ItemCount = 0;
	}
	OnLeaderboardUpdated.Broadcast();
}

void AAisle_RushGameState::SetMatchPhase(EAisleMatchPhase NewPhase)
{
	if (MatchPhase == NewPhase)
	{
		return;
	}

	MatchPhase = NewPhase;
	OnMatchPhaseChanged.Broadcast(MatchPhase);
}

void AAisle_RushGameState::SetRemainingTime(float NewTime)
{
	RemainingTime = FMath::Max(0.0f, NewTime);
	OnMatchTimeUpdated.Broadcast(RemainingTime);
}

void AAisle_RushGameState::SetCountdownTime(float NewTime)
{
	CountdownTime = FMath::Max(0.0f, NewTime);
}

void AAisle_RushGameState::SetTargetPrice(float NewTargetPrice)
{
	TargetPrice = FMath::Max(0.0f, NewTargetPrice);
	OnTargetPriceChanged.Broadcast(TargetPrice);
}

void AAisle_RushGameState::SetWinnerResult(const FString& InWinnerName, float InWinnerPrice, bool bInWinnerIsPlayer, bool bInIsDraw, int32 InWinnerPlayerIndex, bool bInWonByTargetPrice)
{
	WinnerName = InWinnerName;
	WinnerPrice = InWinnerPrice;
	bWinnerIsPlayer = bInWinnerIsPlayer;
	bIsDraw = bInIsDraw;
	WinnerPlayerIndex = InWinnerPlayerIndex;
	bWonByTargetPrice = bInWonByTargetPrice;
	OnMatchFinished.Broadcast(WinnerName, WinnerPrice, bIsDraw);
}

void AAisle_RushGameState::SetWinnerChecklistScore(int32 InCheckedCount, int32 InRequiredCount)
{
	WinnerChecklistCount = FMath::Max(0, InCheckedCount);
	WinnerChecklistRequired = FMath::Max(0, InRequiredCount);
}

void AAisle_RushGameState::ClearWinnerResult()
{
	WinnerName.Reset();
	WinnerPrice = 0.0f;
	WinnerPlayerIndex = -1;
	bWinnerIsPlayer = false;
	bIsDraw = false;
	bWonByTargetPrice = false;
	WinnerChecklistCount = 0;
	WinnerChecklistRequired = 0;
}
