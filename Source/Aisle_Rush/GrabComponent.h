// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GrabComponent.generated.h"

class UPhysicsHandleComponent;
class UPrimitiveComponent;
class UCameraComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGrabStateChanged, UPrimitiveComponent*, GrabbedComponent);

/**
 * Reusable, network-replicated component that lets a character grab and carry physics objects
 * using a server-authoritative Physics Handle so both players see items in each other's hands.
 */
UCLASS(ClassGroup=(Custom), Blueprintable, meta=(BlueprintSpawnableComponent))
class AISLE_RUSH_API UGrabComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGrabComponent();

	/** Maximum distance from the camera to search for a grabbable object */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grab", meta=(ClampMin="50.0"))
	float GrabDistance = 300.0f;

	/** Radius of the sphere trace used to detect nearby objects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grab", meta=(ClampMin="1.0"))
	float GrabRadius = 30.0f;

	/** Distance in front of the camera where the grabbed object is held */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grab", meta=(ClampMin="50.0"))
	float HoldDistance = 150.0f;

	/** Trace channel used to find grabbable objects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grab")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_PhysicsBody;

	/** If true, only actors or components with GrabTag can be grabbed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grab")
	bool bRequireTag = false;

	/** Tag required on the actor or component when bRequireTag is enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grab")
	FName GrabTag = FName("Grabbable");

	/** If true, pressing once grabs and pressing again releases. If false, hold to grab and release to drop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grab")
	bool bToggleMode = false;

	/** Draw debug trace lines in the viewport */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grab|Debug")
	bool bDrawDebug = false;

	/** Broadcast when an object is grabbed */
	UPROPERTY(BlueprintAssignable, Category="Grab|Events")
	FOnGrabStateChanged OnObjectGrabbed;

	/** Broadcast when an object is released */
	UPROPERTY(BlueprintAssignable, Category="Grab|Events")
	FOnGrabStateChanged OnObjectReleased;

	/** Attempts to grab a physics object in front of the camera */
	UFUNCTION(BlueprintCallable, Category="Grab")
	bool TryGrab();

	/** Releases the currently held object, if any */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void Release();

	/** Toggles between grabbing and releasing */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void ToggleGrab();

	/** Called when the grab input button is pressed */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void HandleGrabPressed();

	/** Called when the grab input button is released */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void HandleGrabReleased();

	/** Releases the held object and applies an impulse forward */
	UFUNCTION(BlueprintCallable, Category="Grab")
	void ThrowObject(float ImpulseStrength = 800.0f);

	/** Returns true if currently holding an object */
	UFUNCTION(BlueprintPure, Category="Grab")
	bool IsHoldingObject() const;

	/** Returns the currently grabbed primitive component, or nullptr */
	UFUNCTION(BlueprintPure, Category="Grab")
	UPrimitiveComponent* GetGrabbedComponent() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(Server, Reliable)
	void Server_RequestGrab(FVector ViewLocation, FRotator ViewRotation);

	UFUNCTION(Server, Reliable)
	void Server_RequestRelease();

	UFUNCTION(Server, Reliable)
	void Server_RequestThrow(FVector ViewLocation, FRotator ViewRotation, float ImpulseStrength);

	UFUNCTION(Server, Unreliable)
	void Server_UpdateAim(FVector ViewLocation, FRotator ViewRotation);

	UFUNCTION()
	void OnRep_ReplicatedGrabbedComponent();

private:
	UPROPERTY()
	UPhysicsHandleComponent* PhysicsHandle = nullptr;

	UPROPERTY()
	UCameraComponent* CachedCamera = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_ReplicatedGrabbedComponent)
	TObjectPtr<UPrimitiveComponent> ReplicatedGrabbedComponent = nullptr;

	UPROPERTY()
	TObjectPtr<UPrimitiveComponent> LastNotifiedGrabbedComponent = nullptr;

	FVector CachedServerViewLocation = FVector::ZeroVector;
	FRotator CachedServerViewRotation = FRotator::ZeroRotator;
	bool bHasServerView = false;
	float AimSendAccumulator = 0.0f;

	UPhysicsHandleComponent* GetOrCreatePhysicsHandle();
	bool GetLocalViewPoint(FVector& OutLocation, FRotator& OutRotation) const;
	bool GetServerViewPoint(FVector& OutLocation, FRotator& OutRotation) const;
	bool TryGrabInternal(const FVector& Start, const FRotator& ViewRotation);
	void ReleaseInternal();
	void ThrowInternal(const FVector& ViewLocation, const FRotator& ViewRotation, float ImpulseStrength);
	bool OwnerHasAuthority() const;
};
