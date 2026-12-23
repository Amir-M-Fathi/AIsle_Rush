// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMeshActor.h"
#include "ProductTypes.h"
#include "ProductItem.generated.h"

/**
 * Grabbable product actor initialized from an FProductData row.
 * Works directly with GrabComponent (Left Click) and BP_ShoppingCart.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AProductItem : public AStaticMeshActor
{
	GENERATED_BODY()

public:
	AProductItem();

	UPROPERTY(ReplicatedUsing = OnRep_ProductData, EditAnywhere, BlueprintReadWrite, Category = "Product")
	FProductData ProductData;

	/** Configures mesh, scale, physics, mass, damping, and Grabbable tag from ProductData. */
	UFUNCTION(BlueprintCallable, Category = "Product")
	void ApplyProductData(const FProductData& NewData);

	UFUNCTION(BlueprintPure, Category = "Product")
	float GetPrice() const { return ProductData.Price; }

	UFUNCTION(BlueprintPure, Category = "Product")
	int32 GetScore() const { return ProductData.Score; }

	UFUNCTION(BlueprintPure, Category = "Product")
	EProductType GetProductType() const { return ProductData.ProductType; }

	UFUNCTION(BlueprintPure, Category = "Product")
	FText GetDisplayName() const { return ProductData.DisplayName; }

	UFUNCTION(BlueprintPure, Category = "Product")
	FName GetProductId() const { return ProductData.ProductId; }

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_ProductData();
};
