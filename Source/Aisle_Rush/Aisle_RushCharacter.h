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
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnShieldStateChanged, bool, bHasShield);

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

	/** Broadcast whenever the character gains or loses shield */
	UPROPERTY(BlueprintAssignable, Category ="Effects")
	FOnShieldStateChanged OnShieldChanged;
	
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

	/** Handles throw/consume input (right mouse press) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoThrow();

	UFUNCTION(Server, Reliable)
	void Server_ConsumeHeldProduct();

	bool ConsumeHeldProductInternal();

	bool bIsStunned = false;
	bool bHasShield = false;
	float BaseMaxWalkSpeed = 0.0f;
	float ActiveSpeedMultiplier = 1.0f;
	FTimerHandle StunTimerHandle;
	FTimerHandle SpeedBoostTimerHandle;
	FTimerHandle ShieldTimerHandle;

	void EndStun();
	void EndSpeedBoost();
	void EndShield();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(Server, Reliable)
	void Server_UseInventorySlot(int32 SlotIndex);

	void UseInventorySlotInternal(int32 SlotIndex);
	void UseInventorySlot0();
	void UseInventorySlot1();

	UPROPERTY(Replicated)
	TObjectPtr<AActor> InventorySlot0 = nullptr;

	UPROPERTY(Replicated)
	TObjectPtr<AActor> InventorySlot1 = nullptr;

	/** Which inventory slot is currently equipped in hand (-1 = none / world item) */
	UPROPERTY(Replicated)
	int32 ActiveInventorySlot = -1;

	void StashActorInSlot(AActor* Actor, TObjectPtr<AActor>& SlotRef);
	void EquipActorFromSlot(int32 SlotIndex, TObjectPtr<AActor>& SlotRef);
	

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

	/** Grants immunity against Stun and Knockback for Duration seconds */
	UFUNCTION(BlueprintCallable, Category="Effects")
	void ApplyShield(float Duration = 5.0f);

	/** Launches the character with the given impulse vector */
	UFUNCTION(BlueprintCallable, Category="Effects")
	void ApplyKnockback(FVector Impulse);

	/** Returns true while the character is stunned */
	UFUNCTION(BlueprintPure, Category="Effects")
	bool IsStunned() const { return bIsStunned; }

	/** Returns true while the character has an active shield */
	UFUNCTION(BlueprintPure, Category="Effects")
	bool HasShield() const { return bHasShield; }

	/** Remaining stun duration in seconds (0 if not stunned) */
	UFUNCTION(BlueprintPure, Category="Effects")
	float GetRemainingStunTime() const;

	/** Remaining speed boost duration in seconds (0 if inactive) */
	UFUNCTION(BlueprintPure, Category="Effects")
	float GetRemainingSpeedBoostTime() const;

	/** Remaining shield duration in seconds (0 if inactive) */
	UFUNCTION(BlueprintPure, Category="Effects")
	float GetRemainingShieldTime() const;

	/** Current active speed multiplier (1.0 if inactive) */
	UFUNCTION(BlueprintPure, Category="Effects")
	float GetActiveSpeedMultiplier() const { return ActiveSpeedMultiplier; }

	/** Stores the held item in slot (0 or 1), or swaps/equips the stored item back into the hand */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void UseInventorySlot(int32 SlotIndex);

	/** Returns the actor stored in inventory slot 0 or 1 (nullptr if empty) */
	UFUNCTION(BlueprintPure, Category="Inventory")
	AActor* GetInventorySlotItem(int32 SlotIndex) const;

	/** Returns the display name of the actor stored in inventory slot 0 or 1 */
	UFUNCTION(BlueprintPure, Category="Inventory")
	FText GetInventorySlotName(int32 SlotIndex) const;

	/** Returns the 2D icon of the product stored in inventory slot 0 or 1 (nullptr if none) */
	UFUNCTION(BlueprintPure, Category="Inventory")
	UTexture2D* GetInventorySlotIcon(int32 SlotIndex) const;

	/** Returns which slot (0 or 1) is currently equipped in hand, or -1 if none */
	UFUNCTION(BlueprintPure, Category="Inventory")
	int32 GetActiveInventorySlot() const { return ActiveInventorySlot; }

};

