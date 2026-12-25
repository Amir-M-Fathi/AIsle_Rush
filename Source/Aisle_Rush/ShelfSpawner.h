// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShelfSpawner.generated.h"

class UDataTable;
class AProductItem;

/**
 * Finds all shelf actors matching ShelfNameFilter (e.g. "shelf-bags") in the level
 * and randomly spawns products from ProductDataTable across their shelf rows on BeginPlay.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AShelfSpawner : public AActor
{
	GENERATED_BODY()

public:
	AShelfSpawner();

	/** DataTable whose Row Struct is FProductData */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner")
	UDataTable* ProductDataTable = nullptr;

	/** Optional Blueprint subclass of AProductItem to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner")
	TSubclassOf<AProductItem> ProductActorClass;

	/** Matches any actor whose Label, Name, or StaticMesh name contains this text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner")
	FString ShelfNameFilter = TEXT("shelf-bags");

	/** Spawn products automatically when the game starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner")
	bool bSpawnOnBeginPlay = true;

	/** Chance (0..1) that any given slot actually spawns a product */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SlotFillChance = 0.85f;

	/** Number of product slots horizontally along each shelf row (X axis) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner|Layout", meta = (ClampMin = "1"))
	int32 SlotsPerRow = 3;

	/** Normalized shelf row heights (0 = bottom, 1 = top of shelf bounds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner|Layout")
	TArray<float> RowHeightFractions;

	/** Normalized depth offsets along local Y axis (-1..1, e.g. both sides of the shelf) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner|Layout")
	TArray<float> SideDepthFractions;

	/** Vertical clearance added above each shelf surface (in cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner|Layout")
	float VerticalPadding = 0.5f;

	/** Traces downward onto each shelf plank so products sit flush instead of floating or sinking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner|Layout")
	bool bSnapToShelfSurface = true;

	/** If true, spawned products stay still on shelves until grabbed (prevents physics popping/falling) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shelf Spawner")
	bool bLockProductsOnShelf = true;

	/** Clears previous spawns and randomly populates every matching shelf */
	UFUNCTION(BlueprintCallable, Category = "Shelf Spawner")
	void RespawnAllProducts();

	/** Destroys all products spawned by this spawner */
	UFUNCTION(BlueprintCallable, Category = "Shelf Spawner")
	void ClearSpawnedProducts();

	/** Returns the list of currently spawned product actors */
	UFUNCTION(BlueprintPure, Category = "Shelf Spawner")
	TArray<AActor*> GetSpawnedProducts() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TArray<TObjectPtr<AActor>> SpawnedProducts;

	bool DoesActorMatchShelfFilter(const AActor* Actor) const;
};
