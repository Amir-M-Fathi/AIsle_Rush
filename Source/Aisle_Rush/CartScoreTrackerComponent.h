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

	/** Sound played whenever a new product lands inside the shopping cart (defaults to SFX_CartBeep) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart|FX")
	TObjectPtr<class USoundBase> ItemAddedSound;

	/** Enables the barcode beep sound when a new item is added */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart|FX")
	bool bEnableItemAddedFX = true;

	/** Enables the mesh sparkle burst (disabled by default until a Niagara VFX is assigned) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart|FX")
	bool bEnableSparkleBurst = false;

	/** Minimum seconds before the same item can re-trigger the beep (prevents bounce spam) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart|FX", meta = (ClampMin = "0.0"))
	float ItemFXCooldown = 1.5f;

	/** Volume multiplier for ItemAddedSound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart|FX", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float ItemAddedVolume = 0.85f;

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

	// Non-owning view of the latest scoring scan, including removals.
	const TArray<TWeakObjectPtr<class AProductItem>>& GetReceiptItems() const { return AttachedCartItems; }

protected:
	virtual void BeginPlay() override;

private:
	FTimerHandle ScanTimerHandle;

	UPROPERTY()
	TArray<TWeakObjectPtr<class AProductItem>> AttachedCartItems;

	FTransform PreSnapCartTransform = FTransform::Identity;

	UPROPERTY()
	TArray<TWeakObjectPtr<class AProductItem>> ItemsBeforeSnap;

	UPROPERTY()
	TSet<TWeakObjectPtr<class AProductItem>> KnownCartItems;

	TMap<TWeakObjectPtr<class AProductItem>, float> ItemLastFXTime;

	bool bHasCompletedInitialScan = false;

	UPROPERTY(Transient)
	TObjectPtr<class UStaticMesh> SparkleMesh;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInterface> SparkleMaterial;

	struct FActiveSparkle
	{
		TWeakObjectPtr<class AStaticMeshActor> Actor;
		FVector Velocity = FVector::ZeroVector;
		float Age = 0.0f;
		float Lifetime = 0.4f;
		float StartScale = 0.14f;
	};

	TArray<FActiveSparkle> ActiveSparkles;
	FTimerHandle SparkleTickTimerHandle;

	/** Plays the barcode beep sound and emits a small golden sparkle burst at WorldLocation */
	void PlayItemAddedFX(const FVector& WorldLocation);
	void TickActiveSparkles();

	/** Shared oriented BasketZone containment check used by both scoring and snap carry-along */
	bool IsLocationInsideBasket(const FVector& WorldLocation) const;
};
