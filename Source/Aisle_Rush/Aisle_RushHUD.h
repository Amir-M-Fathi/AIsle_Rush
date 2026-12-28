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

	/** Shows a GTA-style red X around the center crosshair when a thrown Stun item hits a rival */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair|Hitmarker")
	bool bShowStunHitmarker = true;

	/** Duration (seconds) the red X hitmarker stays visible before fading out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair|Hitmarker", meta = (ClampMin = "0.05"))
	float StunHitmarkerDuration = 0.35f;

	/** Color of the stun hitmarker X */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair|Hitmarker")
	FLinearColor StunHitmarkerColor = FLinearColor(1.0f, 0.0f, 0.0f, 1.0f);

	/** Distance (px) from the center dot to where each line starts after settling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair|Hitmarker", meta = (ClampMin = "0.0"))
	float StunHitmarkerGap = 3.0f;

	/** Extra outward offset (px) added right at the moment of impact for the pop effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair|Hitmarker", meta = (ClampMin = "0.0"))
	float StunHitmarkerPopDistance = 2.0f;

	/** Length (px) of each of the 4 hitmarker lines */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair|Hitmarker", meta = (ClampMin = "1.0"))
	float StunHitmarkerLength = 4.5f;

	/** Thickness (px) of each hitmarker line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair|Hitmarker", meta = (ClampMin = "0.5"))
	float StunHitmarkerThickness = 1.4f;

	/** Triggers the red X stun hitmarker on this player's crosshair */
	UFUNCTION(BlueprintCallable, Category = "Crosshair|Hitmarker")
	void TriggerStunHitmarker();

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

	virtual void DrawHUD() override;

private:
	TWeakObjectPtr<class UCartScoreTrackerComponent> ReceiptCart;
	float NextCartSearch = 0.f;
	float StunHitmarkerEndTime = -1.0f;

	void DrawStunHitmarker(const FVector2D& CenterPos);
	void DrawTargetPriceBadge(UFont* Font, float CenterX);
	void DrawFinishBanner(UFont* Font, float CenterX);
	void DrawMatchLeaderboard(UFont* Font, float CenterX);
	void DrawFloatingCartPrices(UFont* Font);
};
