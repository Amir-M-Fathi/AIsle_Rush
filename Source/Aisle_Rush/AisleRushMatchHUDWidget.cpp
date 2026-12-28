// Copyright Epic Games, Inc. All Rights Reserved.

#include "AisleRushMatchHUDWidget.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void UAisleRushMatchHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UWorld* World = GetWorld())
	{
		if (AAisle_RushGameState* GS = World->GetGameState<AAisle_RushGameState>())
		{
			CachedGameState = GS;
			GS->OnLeaderboardUpdated.AddUniqueDynamic(this, &UAisleRushMatchHUDWidget::HandleLeaderboardUpdated);
			GS->OnMatchTimeUpdated.AddUniqueDynamic(this, &UAisleRushMatchHUDWidget::HandleTimeUpdated);
			GS->OnTargetPriceChanged.AddUniqueDynamic(this, &UAisleRushMatchHUDWidget::HandleTargetPriceChanged);
			GS->OnShoppingListUpdated.AddUniqueDynamic(this, &UAisleRushMatchHUDWidget::HandleShoppingListUpdated);
			GS->OnMatchPhaseChanged.AddUniqueDynamic(this, &UAisleRushMatchHUDWidget::HandlePhaseChanged);
			GS->OnMatchFinished.AddUniqueDynamic(this, &UAisleRushMatchHUDWidget::HandleMatchFinished);
		}
	}

	RefreshUI();
}

void UAisleRushMatchHUDWidget::NativeDestruct()
{
	if (AAisle_RushGameState* GS = CachedGameState.Get())
	{
		GS->OnLeaderboardUpdated.RemoveDynamic(this, &UAisleRushMatchHUDWidget::HandleLeaderboardUpdated);
		GS->OnMatchTimeUpdated.RemoveDynamic(this, &UAisleRushMatchHUDWidget::HandleTimeUpdated);
		GS->OnTargetPriceChanged.RemoveDynamic(this, &UAisleRushMatchHUDWidget::HandleTargetPriceChanged);
		GS->OnShoppingListUpdated.RemoveDynamic(this, &UAisleRushMatchHUDWidget::HandleShoppingListUpdated);
		GS->OnMatchPhaseChanged.RemoveDynamic(this, &UAisleRushMatchHUDWidget::HandlePhaseChanged);
		GS->OnMatchFinished.RemoveDynamic(this, &UAisleRushMatchHUDWidget::HandleMatchFinished);
	}

	Super::NativeDestruct();
}

float UAisleRushMatchHUDWidget::GetPlayer1Price() const
{
	const AAisle_RushGameState* GS = CachedGameState.Get();
	if (!GS || !GetWorld())
	{
		return 0.0f;
	}
	if (const APawn* P1 = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		float Price = 0.0f;
		int32 Count = 0;
		GS->GetCompetitorScore(P1, Price, Count);
		return Price;
	}
	return 0.0f;
}

int32 UAisleRushMatchHUDWidget::GetPlayer1ItemCount() const
{
	const AAisle_RushGameState* GS = CachedGameState.Get();
	if (!GS || !GetWorld())
	{
		return 0;
	}
	if (const APawn* P1 = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		float Price = 0.0f;
		int32 Count = 0;
		GS->GetCompetitorScore(P1, Price, Count);
		return Count;
	}
	return 0;
}

float UAisleRushMatchHUDWidget::GetPlayer2Price() const
{
	const AAisle_RushGameState* GS = CachedGameState.Get();
	if (!GS || !GetWorld())
	{
		return 0.0f;
	}
	if (const APawn* P2 = UGameplayStatics::GetPlayerPawn(GetWorld(), 1))
	{
		float Price = 0.0f;
		int32 Count = 0;
		GS->GetCompetitorScore(P2, Price, Count);
		return Price;
	}
	return 0.0f;
}

int32 UAisleRushMatchHUDWidget::GetPlayer2ItemCount() const
{
	const AAisle_RushGameState* GS = CachedGameState.Get();
	if (!GS || !GetWorld())
	{
		return 0;
	}
	if (const APawn* P2 = UGameplayStatics::GetPlayerPawn(GetWorld(), 1))
	{
		float Price = 0.0f;
		int32 Count = 0;
		GS->GetCompetitorScore(P2, Price, Count);
		return Count;
	}
	return 0;
}

FString UAisleRushMatchHUDWidget::GetFormattedTime() const
{
	if (const AAisle_RushGameState* GS = CachedGameState.Get())
	{
		return GS->GetFormattedRemainingTime();
	}
	return TEXT("00:00");
}

TArray<FAisleCompetitorScore> UAisleRushMatchHUDWidget::GetSortedLeaderboard() const
{
	if (const AAisle_RushGameState* GS = CachedGameState.Get())
	{
		return GS->GetLeaderboardSorted();
	}
	return {};
}

float UAisleRushMatchHUDWidget::GetTargetPrice() const
{
	if (const AAisle_RushGameState* GS = CachedGameState.Get())
	{
		return GS->TargetPrice;
	}
	return 0.0f;
}

int32 UAisleRushMatchHUDWidget::GetWinnerPlayerIndex() const
{
	if (const AAisle_RushGameState* GS = CachedGameState.Get())
	{
		return GS->WinnerPlayerIndex;
	}
	return -1;
}

bool UAisleRushMatchHUDWidget::DidWinByTargetPrice() const
{
	if (const AAisle_RushGameState* GS = CachedGameState.Get())
	{
		return GS->bWonByTargetPrice;
	}
	return false;
}

TArray<FAisleShoppingListItem> UAisleRushMatchHUDWidget::GetShoppingList() const
{
	if (const AAisle_RushGameState* GS = CachedGameState.Get())
	{
		return GS->ShoppingList;
	}
	return {};
}

void UAisleRushMatchHUDWidget::RefreshUI()
{
	HandleLeaderboardUpdated();
	if (const AAisle_RushGameState* GS = CachedGameState.Get())
	{
		HandleTargetPriceChanged(GS->TargetPrice);
		HandleShoppingListUpdated();
		HandleTimeUpdated(GS->RemainingTime);
		HandlePhaseChanged(GS->MatchPhase);
	}
}

void UAisleRushMatchHUDWidget::HandleLeaderboardUpdated()
{
	OnScoresUpdated(GetPlayer1Price(), GetPlayer1ItemCount(), GetPlayer2Price(), GetPlayer2ItemCount());
}

void UAisleRushMatchHUDWidget::HandleTimeUpdated(float RemainingTime)
{
	OnTimerUpdated(GetFormattedTime(), RemainingTime);
}

void UAisleRushMatchHUDWidget::HandleTargetPriceChanged(float NewTargetPrice)
{
	OnTargetPriceChanged(NewTargetPrice);
}

void UAisleRushMatchHUDWidget::HandleShoppingListUpdated()
{
	OnShoppingListUpdated(GetShoppingList());
}

void UAisleRushMatchHUDWidget::HandlePhaseChanged(EAisleMatchPhase NewPhase)
{
	OnPhaseChanged(NewPhase);
}

void UAisleRushMatchHUDWidget::HandleMatchFinished(FString WinnerName, float WinnerPrice, bool bIsDraw)
{
	OnMatchEnded(WinnerName, WinnerPrice, bIsDraw);
}
