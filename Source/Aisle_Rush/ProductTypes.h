// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ProductTypes.generated.h"

class UStaticMesh;
class UTexture2D;
class AProductItem;

/**
 * Built-in gameplay effects that a product can trigger when thrown at a player.
 */
UENUM(BlueprintType)
enum class EProductEffectType : uint8
{
	None       UMETA(DisplayName = "None"),
	Stun       UMETA(DisplayName = "Stun"),
	Shield     UMETA(DisplayName = "Shield"),
	Knockback  UMETA(DisplayName = "Knockback"),
	Custom     UMETA(DisplayName = "Custom (Blueprint)")
};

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

	/** Optional 2D icon shown in the 2-slot hotbar HUD instead of the text name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product")
	UTexture2D* Icon = nullptr;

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

	/** Tick to allow this product in the shared random shopping list (still requires regular EffectType=None and Price > 0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|ShoppingList")
	bool bIncludeInShoppingList = false;

	/** Optional Blueprint actor class (e.g. BP_GrabbableObject or a custom ability BP) to spawn for this row */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|Ability")
	TSubclassOf<AActor> ItemClass;

	/** Built-in effect triggered when this product hits a player hard enough */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|Ability")
	EProductEffectType EffectType = EProductEffectType::None;

	/** Duration in seconds for Stun (base at 0% charge) or Shield effects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|Ability", meta = (ClampMin = "0.1"))
	float EffectDuration = 1.0f;

	/** Multiplier applied to EffectDuration at 100% throw charge (1.0 = no scaling, 3.0 = 3x at full charge) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|Ability", meta = (ClampMin = "1.0"))
	float MaxChargeDurationMultiplier = 3.0f;

	/** Maximum allowed stun duration in seconds after throw-charge scaling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|Ability", meta = (ClampMin = "0.1"))
	float MaxStunDuration = 3.0f;

	/** Launch strength for Knockback effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|Ability", meta = (ClampMin = "0.0"))
	float EffectStrength = 1.5f;

	/** Minimum impact impulse required to trigger the hit effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Product|Ability", meta = (ClampMin = "0.0"))
	float HitImpulseThreshold = 300.0f;
};
