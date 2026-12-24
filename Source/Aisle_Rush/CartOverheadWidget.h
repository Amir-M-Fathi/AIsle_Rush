// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CartOverheadWidget.generated.h"

class UCartScoreTrackerComponent;

/**
 * Clean UMG Widget base class for displaying a floating price tag above each BP_ShoppingCart.
 * Create a Widget Blueprint inheriting from CartOverheadWidget, design your look in UMG,
 * and implement OnCartDataUpdated.
 */
UCLASS(Abstract, Blueprintable)
class AISLE_RUSH_API UCartOverheadWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Called automatically whenever this cart's owner, total price, or item count changes */
	UFUNCTION(BlueprintImplementableEvent, Category = "Cart UI|Events")
	void OnCartDataUpdated(const FString& OwnerName, float TotalPrice, int32 ItemCount);

	/** Call once from BP_ShoppingCart BeginPlay with Self to connect this widget to the cart's live price */
	UFUNCTION(BlueprintCallable, Category = "Cart UI")
	void BindToCart(AActor* CartActor);

	UFUNCTION(BlueprintPure, Category = "Cart UI")
	FString GetOwnerName() const;

	UFUNCTION(BlueprintPure, Category = "Cart UI")
	float GetTotalPrice() const;

	UFUNCTION(BlueprintPure, Category = "Cart UI")
	int32 GetItemCount() const;

	UFUNCTION(BlueprintCallable, Category = "Cart UI")
	void RefreshCartUI();

protected:
	virtual void NativeDestruct() override;

private:
	UPROPERTY()
	TWeakObjectPtr<UCartScoreTrackerComponent> BoundTracker;

	UFUNCTION()
	void HandleCartScoreUpdated(float NewTotalPrice, int32 NewItemCount);
};
