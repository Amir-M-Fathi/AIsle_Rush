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

	/** Minimum impulse strength for a quick right-click throw */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category ="Grab", meta=(ClampMin="100.0"))
	float MinThrowStrength = 800.0f;

	/** Maximum impulse strength when fully charged by holding right-click */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category ="Grab", meta=(ClampMin="100.0"))
	float MaxThrowStrength = 2600.0f;

	/** Seconds to hold right-click to reach 100% throw charge */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category ="Grab", meta=(ClampMin="0.1"))
	float MaxChargeTime = 1.5f;

	/** Impulse strength fallback for direct DoThrow() calls */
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

	virtual bool CanJumpInternal_Implementation() const override;

	/** Handles grab start input (left mouse press) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoGrabStart();

	/** Handles grab end input (left mouse release) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoGrabEnd();

	/** Handles throw/consume start (right mouse press) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoThrow();

	/** Handles releasing right mouse button to throw with accumulated charge */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoThrowRelease();

	virtual void Tick(float DeltaTime) override;

	bool ConsumeHeldProductInternal();

	bool bIsStunned = false;
	bool bHasShield = false;
	bool bIsChargingThrow = false;
	float ThrowChargeTime = 0.0f;
	FTimerHandle StunTimerHandle;
	FTimerHandle ShieldTimerHandle;

	void EndStun();
	void EndShield();
	void ResetThrowCharge();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

	void UseInventorySlotInternal(int32 SlotIndex);
	void UseInventorySlot0();
	void UseInventorySlot1();

	UPROPERTY()
	TObjectPtr<AActor> InventorySlot0 = nullptr;

	UPROPERTY()
	TObjectPtr<AActor> InventorySlot1 = nullptr;

	/** Which inventory slot is currently equipped in hand (-1 = none / world item) */
	UPROPERTY()
	int32 ActiveInventorySlot = -1;

	void StashActorInSlot(AActor* Actor, TObjectPtr<AActor>& SlotRef);
	void EquipActorFromSlot(int32 SlotIndex, TObjectPtr<AActor>& SlotRef);
	

	/** Grabs/releases the nearest shopping cart (bound to Gamepad Y / Triangle) */
	UFUNCTION(BlueprintCallable, Category="Cart")
	void DoCartInteract();

	/** Returns the shopping cart currently being pushed by this character, or nullptr */
	UFUNCTION(BlueprintPure, Category="Cart")
	AActor* GetHeldCart() const { return HeldCart.Get(); }

	/** Returns true if this character is currently holding/pushing a shopping cart (gamepad or keyboard) */
	UFUNCTION(BlueprintPure, Category="Cart")
	bool IsHoldingCart() const;

	/** Yaw rotation offset (degrees) applied when pushing BP_ShoppingCart with Gamepad Y/Triangle (adjust to 90, -90, 0, or 180 so handles face you) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart")
	float CartHeldYawOffset = 90.0f;

	/** Extra Z adjustment (cm) applied while pushing BP_ShoppingCart with Gamepad */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart")
	float CartHeldZAdjust = 0.0f;

protected:
	UPROPERTY()
	TWeakObjectPtr<AActor> HeldCart;

	float HeldCartForwardDistance = 120.0f;
	float HeldCartZOffset = 0.0f;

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

	/** Remaining shield duration in seconds (0 if inactive) */
	UFUNCTION(BlueprintPure, Category="Effects")
	float GetRemainingShieldTime() const;

	/** Returns true while right-click is being held to charge a throw */
	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsChargingThrow() const { return bIsChargingThrow; }

	/** Returns normalized throw charge progress (0.0 to 1.0) */
	UFUNCTION(BlueprintPure, Category="Grab")
	float GetThrowChargeRatio() const;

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

