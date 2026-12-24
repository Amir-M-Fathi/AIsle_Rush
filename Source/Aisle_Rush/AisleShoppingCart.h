// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AisleShoppingCart.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UTextRenderComponent;
class AProductItem;

/**
 * Physical shopping cart owned by a single competitor (Player or NPC).
 * Tracks AProductItem actors placed inside its basket, updates the owner's TotalPrice,
 * and allows rivals to steal items right out of it.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AAisleShoppingCart : public AActor
{
	GENERATED_BODY()

public:
	AAisleShoppingCart();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cart|Components")
	UStaticMeshComponent* CartMesh;

	/** Overlap zone inside the basket that detects products placed in the cart */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cart|Components")
	UBoxComponent* BasketZone;

	/** Floating label showing owner name and current cart total price */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cart|Components")
	UTextRenderComponent* CartLabel;

	/** Competitor who owns this cart (Player Pawn or NPC Bot) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart")
	TWeakObjectPtr<AActor> OwnerCompetitor;

	/** Display name shown on the cart label */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart")
	FString OwnerDisplayName = TEXT("Cart");

	/** Assigns the owner of this cart */
	UFUNCTION(BlueprintCallable, Category = "Cart")
	void SetCartOwner(AActor* NewOwner, const FString& DisplayName);

	/** Places a product physically inside the cart basket and adds its price to the owner */
	UFUNCTION(BlueprintCallable, Category = "Cart")
	bool DepositProduct(AProductItem* Product);

	/** Removes and returns a random product from this cart (used when a rival steals an item) */
	UFUNCTION(BlueprintCallable, Category = "Cart")
	AProductItem* StealRandomProduct();

	/** Returns the number of products currently inside this cart */
	UFUNCTION(BlueprintPure, Category = "Cart")
	int32 GetItemCount() const;

	/** Returns the total price of all products currently inside this cart */
	UFUNCTION(BlueprintPure, Category = "Cart")
	float GetTotalCartPrice() const { return TotalCartPrice; }

	/** Clears all items from this cart (does not destroy them unless bDestroyItems is true) */
	UFUNCTION(BlueprintCallable, Category = "Cart")
	void ClearCart(bool bDestroyItems = false);

	/** Traces straight down and snaps the cart flush onto the floor so it never floats */
	UFUNCTION(BlueprintCallable, Category = "Cart")
	void SnapToFloor();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION()
	void OnBasketBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnBasketEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	UPROPERTY()
	TArray<TWeakObjectPtr<AProductItem>> ItemsInCart;

	float TotalCartPrice = 0.0f;

	void RecalculateTotalAndSync();
	void UpdateCartLabel();
};
