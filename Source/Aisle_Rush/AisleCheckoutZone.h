// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AisleCheckoutZone.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnCheckoutAttempted, AActor*, PlayerActor, float, CartPrice, float, TargetPrice, bool, bSuccess);

/**
 * Checkout zone placed in the supermarket (counter / cashier area).
 * During the match, whenever a player brings their own BP_ShoppingCart inside this zone,
 * the zone checks its live price against GameMode's TargetPrice. If CartPrice >= TargetPrice,
 * that player immediately wins the match.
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

	/** Continuously check carts inside the zone (catches items dropped into a parked cart) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkout Zone")
	bool bCheckContinuously = true;

	/** Fires when a player's cart is evaluated at this checkout zone */
	UPROPERTY(BlueprintAssignable, Category = "Checkout Zone|Events")
	FOnCheckoutAttempted OnCheckoutAttempted;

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
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	FTimerHandle CheckoutCheckTimerHandle;
	TMap<TWeakObjectPtr<AActor>, float> LastRejectBroadcastTime;

	UFUNCTION()
	void OnZoneBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void CheckCartsInZone();
	void EvaluateCartActor(AActor* CartActor);
};
