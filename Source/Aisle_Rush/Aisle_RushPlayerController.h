// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Aisle_RushPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 * Local split-screen Player Controller for Aisle Rush.
 * Manages input mapping contexts for both Player 1 (Keyboard/Mouse) and Player 2 (Gamepad).
 */
UCLASS(abstract, config="Game")
class AISLE_RUSH_API AAisle_RushPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AAisle_RushPlayerController();

	/** Restarts the match if finished (bound to R key) */
	UFUNCTION(BlueprintCallable, Category = "Match")
	void TryRestartMatch();

	/** Quick console commands */
	UFUNCTION(Exec)
	void RestartMatch();

	UFUNCTION(Exec)
	void FinishMatch();

	UFUNCTION(Exec)
	void AddPrice(float Amount);

protected:
	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	bool ShouldUseTouchControls() const;
};
