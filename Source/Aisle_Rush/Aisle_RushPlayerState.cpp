// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushPlayerState.h"
#include "Net/UnrealNetwork.h"

AAisle_RushPlayerState::AAisle_RushPlayerState()
{
	bReplicates = true;
}

void AAisle_RushPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AAisle_RushPlayerState, TotalPrice);
	DOREPLIFETIME(AAisle_RushPlayerState, ItemCount);
	DOREPLIFETIME(AAisle_RushPlayerState, PlayerSlotIndex);
}

void AAisle_RushPlayerState::AddPrice(float Amount, int32 Count)
{
	if (!HasAuthority())
	{
		return;
	}

	TotalPrice = FMath::Max(0.0f, TotalPrice + Amount);
	ItemCount = FMath::Max(0, ItemCount + Count);
	OnPriceChanged.Broadcast(TotalPrice, ItemCount);
}

void AAisle_RushPlayerState::SetTotalPrice(float NewTotalPrice, int32 NewItemCount)
{
	if (!HasAuthority())
	{
		return;
	}

	TotalPrice = FMath::Max(0.0f, NewTotalPrice);
	ItemCount = FMath::Max(0, NewItemCount);
	OnPriceChanged.Broadcast(TotalPrice, ItemCount);
}

void AAisle_RushPlayerState::ResetScore()
{
	if (!HasAuthority())
	{
		return;
	}

	TotalPrice = 0.0f;
	ItemCount = 0;
	OnPriceChanged.Broadcast(TotalPrice, ItemCount);
}

void AAisle_RushPlayerState::SetPlayerSlotIndex(int32 NewSlotIndex)
{
	if (HasAuthority())
	{
		PlayerSlotIndex = NewSlotIndex;
	}
}

void AAisle_RushPlayerState::OnRep_ScoreStats()
{
	OnPriceChanged.Broadcast(TotalPrice, ItemCount);
}
