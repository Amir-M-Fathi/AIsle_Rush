// Copyright Epic Games, Inc. All Rights Reserved.

#include "CartOverheadWidget.h"
#include "CartScoreTrackerComponent.h"

void UCartOverheadWidget::BindToCart(AActor* CartActor)
{
	if (UCartScoreTrackerComponent* OldTracker = BoundTracker.Get())
	{
		OldTracker->OnCartScoreUpdated.RemoveDynamic(this, &UCartOverheadWidget::HandleCartScoreUpdated);
	}

	BoundTracker = nullptr;

	if (!CartActor)
	{
		return;
	}

	if (UCartScoreTrackerComponent* Tracker = CartActor->FindComponentByClass<UCartScoreTrackerComponent>())
	{
		BoundTracker = Tracker;
		Tracker->OnCartScoreUpdated.AddUniqueDynamic(this, &UCartOverheadWidget::HandleCartScoreUpdated);
		RefreshCartUI();
	}
}

void UCartOverheadWidget::NativeDestruct()
{
	if (UCartScoreTrackerComponent* OldTracker = BoundTracker.Get())
	{
		OldTracker->OnCartScoreUpdated.RemoveDynamic(this, &UCartOverheadWidget::HandleCartScoreUpdated);
	}
	Super::NativeDestruct();
}

FString UCartOverheadWidget::GetOwnerName() const
{
	return BoundTracker.IsValid() ? BoundTracker->OwnerDisplayName : TEXT("Cart");
}

float UCartOverheadWidget::GetTotalPrice() const
{
	return BoundTracker.IsValid() ? BoundTracker->CurrentTotalPrice : 0.0f;
}

int32 UCartOverheadWidget::GetItemCount() const
{
	return BoundTracker.IsValid() ? BoundTracker->CurrentItemCount : 0;
}

void UCartOverheadWidget::RefreshCartUI()
{
	if (BoundTracker.IsValid())
	{
		OnCartDataUpdated(BoundTracker->OwnerDisplayName, BoundTracker->CurrentTotalPrice, BoundTracker->CurrentItemCount);
	}
}

void UCartOverheadWidget::HandleCartScoreUpdated(float NewTotalPrice, int32 NewItemCount)
{
	OnCartDataUpdated(GetOwnerName(), NewTotalPrice, NewItemCount);
}
