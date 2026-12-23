// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Aisle_RushHUD.generated.h"

/**
 * Draws a clean center crosshair dot and the display name of the grabbable product
 * currently under the player's aim. Zero manual Blueprint graph wiring required.
 */
UCLASS()
class AISLE_RUSH_API AAisle_RushHUD : public AHUD
{
	GENERATED_BODY()

public:
	AAisle_RushHUD();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	bool bShowCrosshair = true;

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
};
