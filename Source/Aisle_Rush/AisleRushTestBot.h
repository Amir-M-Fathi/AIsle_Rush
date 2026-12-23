// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Aisle_RushCharacter.h"
#include "AisleRushTestBot.generated.h"

class UTextRenderComponent;

/**
 * Simple walking test bot inheriting from AAisle_RushCharacter.
 * Supports SpeedBoost, Knockback, and Stun out of the box with no NavMesh required.
 */
UCLASS(Blueprintable)
class AISLE_RUSH_API AAisleRushTestBot : public AAisle_RushCharacter
{
	GENERATED_BODY()

public:
	AAisleRushTestBot();

	/** How far (in cm) the bot walks from its spawn point before turning around */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|Patrol", meta = (ClampMin = "50.0"))
	float PatrolDistance = 120.0f;

	/** Direction axis (in world space) used for simple back-and-forth patrol */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|Patrol")
	FVector PatrolDirection = FVector(1.0f, 0.0f, 0.0f);

	/** Base walking speed for the bot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|Patrol", meta = (ClampMin = "50.0"))
	float BotWalkSpeed = 160.0f;

	/** If true, the bot automatically patrols back and forth */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|Patrol")
	bool bEnablePatrol = true;

	/** Shows live state (WALKING / STUNNED / SPEED BOOST) and current MaxWalkSpeed above the bot */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bot|UI")
	UTextRenderComponent* StatusText;

	/** Helper to reset the patrol center to the bot's current location */
	UFUNCTION(BlueprintCallable, Category = "Bot|Patrol")
	void ResetPatrolOrigin();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	FVector PatrolOrigin = FVector::ZeroVector;
	FVector NormalizedPatrolDir = FVector::ForwardVector;
	FVector LastCheckLocation = FVector::ZeroVector;
	float StuckTimer = 0.0f;
	float CurrentDirSign = 1.0f;
	float InitialWalkSpeed = 160.0f;

	void UpdateStatusText();
};
