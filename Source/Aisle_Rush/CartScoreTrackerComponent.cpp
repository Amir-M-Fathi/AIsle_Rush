// Copyright Epic Games, Inc. All Rights Reserved.

#include "CartScoreTrackerComponent.h"
#include "Aisle_RushGameState.h"
#include "ProductItem.h"
#include "Components/BoxComponent.h"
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

bool UCartScoreTrackerComponent::IsLocationInsideBasket(const FVector& WorldLocation) const
{
	const AActor* CartActor = GetOwner();
	if (!CartActor)
	{
		return false;
	}

	// Find the cart's BasketZone box so InteractTrigger / overhead widgets never inflate the capture volume
	const UBoxComponent* BasketZone = nullptr;
	TArray<UBoxComponent*> BoxComponents;
	CartActor->GetComponents<UBoxComponent>(BoxComponents);
	for (const UBoxComponent* Box : BoxComponents)
	{
		if (Box && Box->GetFName() == FName("BasketZone"))
		{
			BasketZone = Box;
			break;
		}
	}

	if (BasketZone)
	{
		const FVector LocalPos = BasketZone->GetComponentTransform().InverseTransformPosition(WorldLocation);
		const FVector HalfExtent = BasketZone->GetUnscaledBoxExtent();
		return FMath::Abs(LocalPos.X) <= HalfExtent.X &&
			FMath::Abs(LocalPos.Y) <= HalfExtent.Y &&
			FMath::Abs(LocalPos.Z) <= HalfExtent.Z;
	}

	// Fallback only if no BasketZone exists: use the cart's primary mesh bounds instead of full actor bounds
	FBox FallbackBox(ForceInit);
	if (const UStaticMeshComponent* CartMesh = Cast<UStaticMeshComponent>(CartActor->GetRootComponent()))
	{
		FallbackBox = CartMesh->Bounds.GetBox().ExpandBy(BoxPadding);
	}
	else
	{
		FVector Origin;
		FVector Extent;
		CartActor->GetActorBounds(true, Origin, Extent);
		FallbackBox = FBox::BuildAABB(Origin, Extent + FVector(BoxPadding, BoxPadding, BoxPadding));
	}
	return FallbackBox.IsInsideOrOn(WorldLocation);
}

void UCartScoreTrackerComponent::CaptureItemsBeforeSnap()
{
	ItemsBeforeSnap.Empty();

	AActor* CartActor = GetOwner();
	UWorld* World = GetWorld();
	if (!CartActor || !World)
	{
		return;
	}

	PreSnapCartTransform = CartActor->GetActorTransform();

	for (TActorIterator<AProductItem> It(World); It; ++It)
	{
		AProductItem* Item = *It;
		if (!IsValid(Item) || Item->IsHidden() || Item->GetAttachParentActor() != nullptr)
		{
			continue;
		}

		if (IsLocationInsideBasket(Item->GetActorLocation()))
		{
			ItemsBeforeSnap.Add(Item);
		}
	}
}

void UCartScoreTrackerComponent::MoveCapturedItemsAfterSnap()
{
	AActor* CartActor = GetOwner();
	if (!CartActor || ItemsBeforeSnap.Num() == 0)
	{
		ItemsBeforeSnap.Empty();
		return;
	}

	const FTransform NewCartTransform = CartActor->GetActorTransform();

	for (const TWeakObjectPtr<AProductItem>& Entry : ItemsBeforeSnap)
	{
		AProductItem* Item = Entry.Get();
		if (!IsValid(Item) || Item->GetAttachParentActor() != nullptr)
		{
			continue;
		}

		const FTransform RelativeTransform = Item->GetActorTransform().GetRelativeTransform(PreSnapCartTransform);
		const FTransform TargetTransform = RelativeTransform * NewCartTransform;

		Item->SetActorTransform(TargetTransform, false, nullptr, ETeleportType::TeleportPhysics);

		if (UStaticMeshComponent* ItemMesh = Item->GetStaticMeshComponent())
		{
			if (ItemMesh->IsSimulatingPhysics())
			{
				ItemMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
				ItemMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			}
		}
	}

	ItemsBeforeSnap.Empty();
}

void UCartScoreTrackerComponent::RefreshCartScore()
{
	AActor* CartActor = GetOwner();
	UWorld* World = GetWorld();
	if (!CartActor || !World)
	{
		return;
	}

	// Keep items completely loose (physics on, never attached). Just count whichever items are currently inside BasketZone.
	AttachedCartItems.Empty();
	float NewTotalPrice = 0.0f;
	int32 NewItemCount = 0;

	for (TActorIterator<AProductItem> It(World); It; ++It)
	{
		AProductItem* Item = *It;
		if (!IsValid(Item) || Item->IsHidden())
		{
			continue;
		}

		// Skip items currently being carried by a player
		if (Item->GetAttachParentActor() != nullptr)
		{
			continue;
		}

		if (IsLocationInsideBasket(Item->GetActorLocation()))
		{
			AttachedCartItems.Add(Item);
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
