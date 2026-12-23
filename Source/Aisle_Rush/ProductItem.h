// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMeshActor.h"
#include "ProductTypes.h"
#include "ProductItem.generated.h"

/**
 * Grabbable product actor initialized from an FProductData row.
 * Works directly with GrabComponent (Left Click), Throw (Right Click),
 * BP_ShoppingCart, and built-in or Blueprint-custom hit effects.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AProductItem : public AStaticMeshActor
{
	GENERATED_BODY()

public:
	AProductItem();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product")
	FProductData ProductData;

	/** Minimum delay (seconds) before this product can trigger its hit effect again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|Ability", meta = (ClampMin = "0.1"))
	float EffectCooldown = 1.5f;

	/** Configures mesh, scale, physics, mass, damping, hit events, and Grabbable tag from ProductData. */
	UFUNCTION(BlueprintCallable, Category = "Product")
	void ApplyProductData(const FProductData& NewData);

	/** Override in Blueprint child classes to add custom abilities/VFX/SFX when hitting a player. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Product|Ability")
	void OnProductHitPlayer(AActor* HitPlayer, float ImpulseMagnitude);
	virtual void OnProductHitPlayer_Implementation(AActor* HitPlayer, float ImpulseMagnitude);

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

	UFUNCTION()
	void HandleProductHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

private:
	float LastEffectTime = -100.0f;
};
