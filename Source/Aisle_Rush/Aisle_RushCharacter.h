// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Aisle_RushCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UGrabComponent;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnStunStateChanged, bool, bIsStunned);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AAisle_RushCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

	/** Component that handles grabbing physics objects */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UGrabComponent* GrabComponent;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;

	/** Grab Input Action (Left Mouse Button) */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* GrabAction;

	/** Throw Input Action (Right Mouse Button) */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* ThrowAction;

	/** Impulse strength used when throwing a grabbed object */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category ="Grab", meta=(ClampMin="100.0"))
	float ThrowStrength = 1200.0f;

	/** Broadcast whenever the character enters or exits stun state */
	UPROPERTY(BlueprintAssignable, Category ="Effects")
	FOnStunStateChanged OnStunChanged;
	
public:
	AAisle_RushCharacter();

protected:

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	/** Handles grab start input (left mouse press) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoGrabStart();

	/** Handles grab end input (left mouse release) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoGrabEnd();

	/** Handles throw input (right mouse press) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoThrow();

	bool bIsStunned = false;
	float BaseMaxWalkSpeed = 0.0f;
	FTimerHandle StunTimerHandle;
	FTimerHandle SpeedBoostTimerHandle;

	void EndStun();
	void EndSpeedBoost();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	

public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Returns grab component **/
	UGrabComponent* GetGrabComponent() const { return GrabComponent; }

	/** Stuns the character (disables movement and look input) for Duration seconds */
	UFUNCTION(BlueprintCallable, Category="Effects")
	void ApplyStun(float Duration = 1.0f);

	/** Temporarily multiplies MaxWalkSpeed for Duration seconds */
	UFUNCTION(BlueprintCallable, Category="Effects")
	void ApplySpeedBoost(float Multiplier = 1.5f, float Duration = 3.0f);

	/** Launches the character with the given impulse vector */
	UFUNCTION(BlueprintCallable, Category="Effects")
	void ApplyKnockback(FVector Impulse);

	/** Returns true while the character is stunned */
	UFUNCTION(BlueprintPure, Category="Effects")
	bool IsStunned() const { return bIsStunned; }

};

