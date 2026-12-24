// Copyright Epic Games, Inc. All Rights Reserved.

#include "CartScoreTrackerComponent.h"
#include "Aisle_RushGameState.h"
#include "ProductItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

UCartScoreTrackerComponent::UCartScoreTrackerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCartScoreTrackerComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		Owner->Tags.AddUnique(FName("ShoppingCart"));
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(ScanTimerHandle, this, &UCartScoreTrackerComponent::RefreshCartScore, 0.05f, true);
	}
}

void UCartScoreTrackerComponent::SetCartOwner(AActor* NewOwner, const FString& DisplayName)
{
	OwnerPlayer = NewOwner;
	OwnerDisplayName = DisplayName.IsEmpty() ? TEXT("Player") : DisplayName;
	RefreshCartScore();
}

bool UCartScoreTrackerComponent::CanActorMoveCart(const AActor* PlayerActor) const
{
	if (!PlayerActor)
	{
		return false;
	}
	if (!OwnerPlayer.IsValid())
	{
		return true;
	}
	return OwnerPlayer.Get() == PlayerActor;
}

bool UCartScoreTrackerComponent::CanPlayerPushCart(const AActor* CartActor, const AActor* PlayerActor)
{
	if (!CartActor || !PlayerActor)
	{
		return false;
	}

	if (const UCartScoreTrackerComponent* Tracker = CartActor->FindComponentByClass<UCartScoreTrackerComponent>())
	{
		return Tracker->CanActorMoveCart(PlayerActor);
	}

	return true;
}

void UCartScoreTrackerComponent::RefreshCartScore()
{
	AActor* CartActor = GetOwner();
	UWorld* World = GetWorld();
	if (!CartActor || !World)
	{
		return;
	}

	FVector Origin;
	FVector Extent;
	CartActor->GetActorBounds(false, Origin, Extent);

	// Slightly padded box around the cart basket
	const FVector PaddedExtent = Extent + FVector(BoxPadding, BoxPadding, BoxPadding + 10.0f);
	const FBox CartBox = FBox::BuildAABB(Origin, PaddedExtent);

	// 1. Clean out items that were grabbed back out of the cart (physics turned back on or detached) or destroyed
	for (auto It = AttachedCartItems.CreateIterator(); It; ++It)
	{
		AProductItem* Item = It->Get();
		if (!IsValid(Item) || Item->IsHidden())
		{
			It.RemoveCurrent();
			continue;
		}

		UStaticMeshComponent* ItemMesh = Item->GetStaticMeshComponent();
		const bool bWasGrabbedOut = (ItemMesh && ItemMesh->IsSimulatingPhysics()) || (Item->GetAttachParentActor() != CartActor);
		if (bWasGrabbedOut)
		{
			if (Item->GetAttachParentActor() == CartActor)
			{
				Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			}
			It.RemoveCurrent();
		}
	}

	// 2. Attach newly dropped AProductItem actors inside the cart so they ride smoothly without falling through
	for (TActorIterator<AProductItem> It(World); It; ++It)
	{
		AProductItem* Item = *It;
		if (!IsValid(Item) || Item->IsHidden())
		{
			continue;
		}

		// Already attached to this cart
		if (Item->GetAttachParentActor() == CartActor)
		{
			continue;
		}

		// Skip items carried by another actor or cart
		if (Item->GetAttachParentActor() != nullptr)
		{
			continue;
		}

		if (CartBox.IsInsideOrOn(Item->GetActorLocation()))
		{
			Item->ClearThrownState();
			if (UStaticMeshComponent* ItemMesh = Item->GetStaticMeshComponent())
			{
				ItemMesh->SetSimulatePhysics(false);
				ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			}
			Item->AttachToActor(CartActor, FAttachmentTransformRules::KeepWorldTransform);
			AttachedCartItems.AddUnique(Item);
		}
	}

	// 3. Recompute exact TotalPrice and ItemCount from all items riding in this cart
	float NewTotalPrice = 0.0f;
	int32 NewItemCount = 0;
	for (const TWeakObjectPtr<AProductItem>& Entry : AttachedCartItems)
	{
		if (const AProductItem* Item = Entry.Get())
		{
			NewTotalPrice += Item->GetPrice();
			++NewItemCount;
		}
	}

	const bool bChanged = !FMath::IsNearlyEqual(CurrentTotalPrice, NewTotalPrice) || (CurrentItemCount != NewItemCount);
	CurrentTotalPrice = NewTotalPrice;
	CurrentItemCount = NewItemCount;

	if (AAisle_RushGameState* GS = World->GetGameState<AAisle_RushGameState>())
	{
		if (OwnerPlayer.IsValid())
		{
			GS->SetCompetitorScore(OwnerPlayer.Get(), CurrentTotalPrice, CurrentItemCount);
		}
	}

	if (bChanged)
	{
		OnCartScoreUpdated.Broadcast(CurrentTotalPrice, CurrentItemCount);
	}
}
