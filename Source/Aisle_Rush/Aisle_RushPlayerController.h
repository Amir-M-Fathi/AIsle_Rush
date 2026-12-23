// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Aisle_RushPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class SAisleRushMultiplayerOverlay;
class SWidget;

/**
 * First person Player Controller with built-in 1v1 Direct IP (Listen Server) support,
 * BlueprintCallable Host/Join/Match controls, and a ready-to-use Slate HUD & lobby menu.
 */
UCLASS(abstract, config="Game")
class AISLE_RUSH_API AAisle_RushPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AAisle_RushPlayerController();

	/** Opens the given map as a 1v1 Listen Server (works locally, in PIE/Standalone, and over Radmin/ZeroTier/Tailscale) */
	UFUNCTION(BlueprintCallable, Category = "Multiplayer|1v1")
	void HostGame(const FString& MapPath = TEXT("/Game/MyStuff/Level/Shop_Level"));

	/** Connects to a host by IP or IP:Port (e.g. "26.12.34.56" or "127.0.0.1:7777") */
	UFUNCTION(BlueprintCallable, Category = "Multiplayer|1v1")
	void JoinGame(const FString& IPAddress);

	/** Disconnects from the current session and reloads the local map */
	UFUNCTION(BlueprintCallable, Category = "Multiplayer|1v1")
	void LeaveGame();

	/** Returns the local machine IPv4 address for easy sharing with your teammate */
	UFUNCTION(BlueprintPure, Category = "Multiplayer|1v1")
	FString GetLocalIPAddress() const;

	/** Shows or hides the built-in Host / Join overlay (also bound to the M key) */
	UFUNCTION(BlueprintCallable, Category = "Multiplayer|UI")
	void ToggleMultiplayerMenu();

	UFUNCTION(BlueprintCallable, Category = "Multiplayer|UI")
	void SetMultiplayerMenuVisible(bool bVisible);

	UFUNCTION(BlueprintPure, Category = "Multiplayer|UI")
	bool IsMultiplayerMenuVisible() const { return bIsMultiplayerMenuVisible; }

	/** Requests the server to start the 1v1 match immediately */
	UFUNCTION(BlueprintCallable, Category = "Multiplayer|1v1")
	void RequestForceStartMatch();

	/** Requests the server to restart the match and respawn shelf products */
	UFUNCTION(BlueprintCallable, Category = "Multiplayer|1v1")
	void RequestRestartMatch();

	/** Requests the server to end the match and evaluate the winner */
	UFUNCTION(BlueprintCallable, Category = "Multiplayer|1v1")
	void RequestFinishMatch();

	/** Convenience function for Blueprints (e.g. BP_ShoppingCart) to add cart price to this player */
	UFUNCTION(BlueprintCallable, Category = "Multiplayer|Score")
	void RequestAddPrice(float Amount, int32 ItemCount = 1);

	/** Quick console commands for testing in Editor or Packaged builds */
	UFUNCTION(Exec)
	void Host1v1();

	UFUNCTION(Exec)
	void Join1v1(const FString& IPAddress);

	UFUNCTION(Exec)
	void StartMatch1v1();

	UFUNCTION(Exec)
	void RestartMatch1v1();

	UFUNCTION(Exec)
	void FinishMatch1v1();

	UFUNCTION(Exec)
	void AddPrice1v1(float Amount);

	UFUNCTION(Exec)
	void SpawnBot();

	UFUNCTION(Exec)
	void TestStunBot(float Duration = 2.0f);

	UFUNCTION(Exec)
	void TestSpeedBot(float Multiplier = 2.0f, float Duration = 4.0f);

	UFUNCTION(Exec)
	void TestKnockbackBot(float Strength = 800.0f);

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

	/** Automatically create the built-in C++ 1v1 HUD and Host/Join overlay */
	UPROPERTY(EditAnywhere, Category = "Multiplayer|UI")
	bool bEnableBuiltInMultiplayerUI = true;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Cleanup Slate overlay */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	UFUNCTION(Server, Reliable)
	void Server_ForceStartMatch();

	UFUNCTION(Server, Reliable)
	void Server_RestartMatch();

	UFUNCTION(Server, Reliable)
	void Server_FinishMatch();

	UFUNCTION(Server, Reliable)
	void Server_AddPrice(float Amount, int32 ItemCount);

private:
	bool bIsMultiplayerMenuVisible = false;
	TSharedPtr<SAisleRushMultiplayerOverlay> MultiplayerOverlay;
	TSharedPtr<SWidget> MultiplayerOverlayContainer;

	void CreateMultiplayerOverlay();
	void RemoveMultiplayerOverlay();
};
