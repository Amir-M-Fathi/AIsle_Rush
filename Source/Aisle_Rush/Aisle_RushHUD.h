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

	virtual void DrawHUD() override;

private:
	void DrawMatchLeaderboard(UFont* Font, float CenterX);
};
