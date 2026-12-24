// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AisleCheckoutZone.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Large blue circular checkout zone placed in the center of the arena.
 * At time 0:00, ONLY players whose own BP_ShoppingCart is inside this circle
 * keep their cart's TotalPrice. Carts outside receive $0.00.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AAisleCheckoutZone : public AActor
{
	GENERATED_BODY()

public:
	AAisleCheckoutZone();

	/** Radius of the checkout circle in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkout Zone", meta = (ClampMin = "50.0"))
	float ZoneRadius = 260.0f;

	/** Visual color of the checkout circle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkout Zone")
	FLinearColor ZoneColor = FLinearColor(0.08f, 0.45f, 1.0f, 1.0f);

	/** Trigger volume representing the checkout zone */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Checkout Zone|Components")
	USphereComponent* ZoneSphere;

	/** Flat blue disc visual so the checkout circle is clearly visible on the floor */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Checkout Zone|Components")
	UStaticMeshComponent* CircleMesh;

	/** Updates visual disc and sphere radius when changed in Editor or Blueprint */
	UFUNCTION(BlueprintCallable, Category = "Checkout Zone")
	void UpdateZoneVisuals();

	/** Returns true if the given cart actor is horizontally inside the circle */
	UFUNCTION(BlueprintPure, Category = "Checkout Zone")
	bool IsCartInsideZone(const AActor* CartActor) const;

	/** Returns true if PlayerPawn's owned BP_ShoppingCart is currently inside the circle */
	UFUNCTION(BlueprintPure, Category = "Checkout Zone")
	bool IsPlayerCartInsideZone(const AActor* PlayerPawn) const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
};
