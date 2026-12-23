// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ProductTypes.generated.h"

class UStaticMesh;

/**
 * Categories of supermarket products that can be spawned on shelves.
 */
UENUM(BlueprintType)
enum class EProductType : uint8
{
	Bag      UMETA(DisplayName = "Bag"),
	Bottle   UMETA(DisplayName = "Bottle"),
	Box      UMETA(DisplayName = "Box"),
	Bread    UMETA(DisplayName = "Bread"),
	Can      UMETA(DisplayName = "Can"),
	Carton   UMETA(DisplayName = "Carton"),
	Clothing UMETA(DisplayName = "Clothing"),
	Flower   UMETA(DisplayName = "Flower"),
	Custom   UMETA(DisplayName = "Custom")
};

/**
 * DataTable row describing a single product (mesh, scale, price, score, physics mass).
 */
USTRUCT(BlueprintType)
struct AISLE_RUSH_API FProductData : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product")
	FName ProductId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product")
	FText DisplayName = FText::FromString(TEXT("Product"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product")
	EProductType ProductType = EProductType::Bag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product")
	UStaticMesh* Mesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product")
	FVector MeshScale = FVector(1.0f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product", meta = (ClampMin = "0.0"))
	float Price = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product", meta = (ClampMin = "0"))
	int32 Score = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product", meta = (ClampMin = "0.1"))
	float MassInKg = 15.0f;

	/** Relative spawn chance weight in ShelfSpawner (0 = disabled, higher = more common) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product", meta = (ClampMin = "0.0"))
	float SpawnWeight = 1.0f;
};
