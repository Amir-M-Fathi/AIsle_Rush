// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Aisle_RushHUD.generated.h"

/**
 * Draws the center crosshair, hovered product name + price, active status effect timers,
 * 2-slot hotbar, offline match timer, live NPC leaderboard, and end-of-match winner card.
 */
UCLASS()
class AISLE_RUSH_API AAisle_RushHUD : public AHUD
{
	GENERATED_BODY()

public:
	AAisle_RushHUD();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	bool bShowCrosshair = true;

	/** Set false when using a custom Blueprint UMG widget inheriting from AisleRushMatchHUDWidget */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match HUD")
	bool bShowLeaderboard = false;

	/** Temporary top-center Target Price display (set false once the artist's UMG Widget is wired up) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match HUD")
	bool bShowTargetPrice = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair", meta = (ClampMin = "1.0"))
	float DotSize = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair", meta = (ClampMin = "1.0"))
	float HoverDotSize = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	FLinearColor NormalDotColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	FLinearColor HoverDotColor = FLinearColor(0.2f, 1.0f, 0.45f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	float NameYOffset = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair", meta = (ClampMin = "0.5"))
	float NameScale = 1.25f;

	/** Draws a clean price tag above every BP_ShoppingCart on BOTH split-screen viewports (always upright & facing camera) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart Prices")
	bool bShowCartPrices = true;

	/** Height (cm) above the cart center where the price label floats */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart Prices", meta = (ClampMin = "40.0"))
	float CartPriceHeightOffset = 160.0f;

	/** Font scale for the floating cart price label */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart Prices", meta = (ClampMin = "0.5"))
	float CartPriceScale = 1.2f;

	/** Maximum distance (cm) at which floating cart prices are drawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cart Prices", meta = (ClampMin = "200.0"))
	float MaxCartPriceDistance = 2500.0f;

	/** Optional runtime-cached bold condensed font. */
	UPROPERTY(EditDefaultsOnly, Category="Match HUD")
	TObjectPtr<class UFont> ReceiptFont;

	/** Optional input label. Leave blank for a device-neutral grab prompt. */
	UPROPERTY(EditDefaultsOnly, Category="Match HUD")
	FString GrabHintKey;

	// Confirmation for the player who landed a stun.
	void TriggerStunHitmarker(float Duration = 0.26f);

	virtual void DrawHUD() override;

private:
	float StunMarkerUntil = 0.f;
	float StunMarkerDuration = 0.26f;
	TWeakObjectPtr<class UCartScoreTrackerComponent> ReceiptCart;
	TArray<FString> ReceiptKeys;
	TArray<FString> ReceiptNames;
	TArray<TWeakObjectPtr<class UTexture2D>> ReceiptIcons;
	float NextCartSearch = 0.f;
	float NextListSearch = 0.f;
	bool bReceiptLocked = false;

	void DrawTargetPriceBadge(UFont* Font, float CenterX);
	void DrawFinishBanner(UFont* Font, float CenterX);
	void DrawMatchLeaderboard(UFont* Font, float CenterX);
	void DrawFloatingCartPrices(UFont* Font);
};
