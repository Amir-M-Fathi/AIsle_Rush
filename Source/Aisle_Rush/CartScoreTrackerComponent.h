// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CartScoreTrackerComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCartScoreUpdated, float, TotalPrice, int32, ItemCount);

/**
 * Lightweight runtime component attached to ANY BP_ShoppingCart actor.
 * Scans AProductItem actors inside the cart's bounding box, keeps the owner's
 * GameState score in sync, and broadcasts OnCartScoreUpdated for UMG widgets.
 */
UCLASS(ClassGroup=(Custom), Blueprintable, meta=(BlueprintSpawnableComponent))
class AISLE_RUSH_API UCartScoreTrackerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCartScoreTrackerComponent();

	/** Player Pawn that owns this cart */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart|Score")
	TWeakObjectPtr<AActor> OwnerPlayer;

	/** Display name for this cart's owner (e.g. "Player 1" / "Player 2") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart|Score")
	FString OwnerDisplayName = TEXT("Player");

	/** Extra padding (cm) around the cart's bounding box when checking items inside */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart|Score", meta = (ClampMin = "0.0"))
	float BoxPadding = 12.0f;

	/** Current total price of all AProductItem actors inside this cart */
	UPROPERTY(BlueprintReadOnly, Category = "Cart|Score")
	float CurrentTotalPrice = 0.0f;

	/** Current number of AProductItem actors inside this cart */
	UPROPERTY(BlueprintReadOnly, Category = "Cart|Score")
	int32 CurrentItemCount = 0;

	/** Fires whenever the cart's total price or item count changes */
	UPROPERTY(BlueprintAssignable, Category = "Cart|Events")
	FOnCartScoreUpdated OnCartScoreUpdated;

	UFUNCTION(BlueprintCallable, Category = "Cart|Score")
	void SetCartOwner(AActor* NewOwner, const FString& DisplayName);

	UFUNCTION(BlueprintCallable, Category = "Cart|Score")
	void RefreshCartScore();

	/** Returns true if PlayerActor is allowed to push/move this cart (owner only) */
	UFUNCTION(BlueprintPure, Category = "Cart|Ownership")
	bool CanActorMoveCart(const AActor* PlayerActor) const;

	/** Static helper for BP_ShoppingCart's E-key graph: returns true if PlayerActor owns CartActor */
	UFUNCTION(BlueprintPure, Category = "Cart|Ownership")
	static bool CanPlayerPushCart(const AActor* CartActor, const AActor* PlayerActor);

	/** Saves the cart transform and all loose items inside BasketZone right before snapping the cart to the player */
	UFUNCTION(BlueprintCallable, Category = "Cart|Snap")
	void CaptureItemsBeforeSnap();

	/** Moves the previously captured items by the exact same transform delta as the cart so nothing spills on grab */
	UFUNCTION(BlueprintCallable, Category = "Cart|Snap")
	void MoveCapturedItemsAfterSnap();

protected:
	virtual void BeginPlay() override;

private:
	FTimerHandle ScanTimerHandle;

	UPROPERTY()
	TArray<TWeakObjectPtr<class AProductItem>> AttachedCartItems;

	FTransform PreSnapCartTransform = FTransform::Identity;

	UPROPERTY()
	TArray<TWeakObjectPtr<class AProductItem>> ItemsBeforeSnap;

	/** Shared oriented BasketZone containment check used by both scoring and snap carry-along */
	bool IsLocationInsideBasket(const FVector& WorldLocation) const;
};
