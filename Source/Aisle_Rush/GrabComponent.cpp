// Copyright Epic Games, Inc. All Rights Reserved.

#include "GrabComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"

UGrabComponent::UGrabComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UGrabComponent::BeginPlay()
{
	Super::BeginPlay();

	GetOrCreatePhysicsHandle();

	if (AActor* Owner = GetOwner())
	{
		CachedCamera = Owner->FindComponentByClass<UCameraComponent>();
	}
}

void UGrabComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (PhysicsHandle && PhysicsHandle->GetGrabbedComponent())
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		if (GetViewPoint(ViewLocation, ViewRotation))
		{
			const FVector TargetLocation = ViewLocation + (ViewRotation.Vector() * HoldDistance);
			PhysicsHandle->SetTargetLocationAndRotation(TargetLocation, ViewRotation);
		}
	}
}

UPhysicsHandleComponent* UGrabComponent::GetOrCreatePhysicsHandle()
{
	if (PhysicsHandle)
	{
		return PhysicsHandle;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	PhysicsHandle = Owner->FindComponentByClass<UPhysicsHandleComponent>();
	if (!PhysicsHandle)
	{
		PhysicsHandle = NewObject<UPhysicsHandleComponent>(Owner, TEXT("GrabPhysicsHandle"));
		if (PhysicsHandle)
		{
			PhysicsHandle->RegisterComponent();
		}
	}

	return PhysicsHandle;
}

bool UGrabComponent::GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	if (CachedCamera)
	{
		OutLocation = CachedCamera->GetComponentLocation();
		OutRotation = CachedCamera->GetComponentRotation();
		return true;
	}

	if (AActor* Owner = GetOwner())
	{
		Owner->GetActorEyesViewPoint(OutLocation, OutRotation);
		return true;
	}

	return false;
}

bool UGrabComponent::TryGrab()
{
	UPhysicsHandleComponent* Handle = GetOrCreatePhysicsHandle();
	if (!Handle || Handle->GetGrabbedComponent())
	{
		return false;
	}

	FVector Start;
	FRotator ViewRotation;
	if (!GetViewPoint(Start, ViewRotation))
	{
		return false;
	}

	const FVector End = Start + (ViewRotation.Vector() * GrabDistance);

	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());

	const FCollisionShape Sphere = FCollisionShape::MakeSphere(GrabRadius);
	bool bHit = GetWorld()->SweepSingleByChannel(
		HitResult,
		Start,
		End,
		FQuat::Identity,
		TraceChannel,
		Sphere,
		QueryParams
	);

	// Fallback to Visibility channel if PhysicsBody trace did not hit anything
	if (!bHit && TraceChannel != ECC_Visibility)
	{
		bHit = GetWorld()->SweepSingleByChannel(
			HitResult,
			Start,
			End,
			FQuat::Identity,
			ECC_Visibility,
			Sphere,
			QueryParams
		);
	}

	if (bDrawDebug)
	{
		DrawDebugLine(GetWorld(), Start, End, bHit ? FColor::Green : FColor::Red, false, 1.5f, 0, 1.5f);
		if (bHit)
		{
			DrawDebugSphere(GetWorld(), HitResult.ImpactPoint, GrabRadius, 12, FColor::Green, false, 1.5f);
		}
	}

	if (!bHit)
	{
		return false;
	}

	UPrimitiveComponent* HitComponent = HitResult.GetComponent();
	AActor* HitActor = HitResult.GetActor();
	if (!HitComponent || !HitComponent->IsSimulatingPhysics())
	{
		return false;
	}

	if (bRequireTag)
	{
		const bool bComponentHasTag = HitComponent->ComponentHasTag(GrabTag);
		const bool bActorHasTag = HitActor && HitActor->ActorHasTag(GrabTag);
		if (!bComponentHasTag && !bActorHasTag)
		{
			return false;
		}
	}

	HitComponent->WakeAllRigidBodies();
	Handle->GrabComponentAtLocationWithRotation(
		HitComponent,
		NAME_None,
		HitComponent->GetComponentLocation(),
		HitComponent->GetComponentRotation()
	);

	if (Handle->GetGrabbedComponent())
	{
		OnObjectGrabbed.Broadcast(HitComponent);
		return true;
	}

	return false;
}

void UGrabComponent::Release()
{
	if (PhysicsHandle && PhysicsHandle->GetGrabbedComponent())
	{
		UPrimitiveComponent* ReleasedComponent = PhysicsHandle->GetGrabbedComponent();
		PhysicsHandle->ReleaseComponent();
		OnObjectReleased.Broadcast(ReleasedComponent);
	}
}

void UGrabComponent::ToggleGrab()
{
	if (IsHoldingObject())
	{
		Release();
	}
	else
	{
		TryGrab();
	}
}

void UGrabComponent::HandleGrabPressed()
{
	if (bToggleMode)
	{
		ToggleGrab();
	}
	else
	{
		TryGrab();
	}
}

void UGrabComponent::HandleGrabReleased()
{
	if (!bToggleMode)
	{
		Release();
	}
}

void UGrabComponent::ThrowObject(float ImpulseStrength)
{
	if (!PhysicsHandle || !PhysicsHandle->GetGrabbedComponent())
	{
		return;
	}

	UPrimitiveComponent* HeldComponent = PhysicsHandle->GetGrabbedComponent();
	FVector ViewLocation;
	FRotator ViewRotation;
	const bool bHasView = GetViewPoint(ViewLocation, ViewRotation);

	Release();

	if (bHasView && HeldComponent->IsSimulatingPhysics())
	{
		HeldComponent->AddImpulse(ViewRotation.Vector() * ImpulseStrength, NAME_None, true);
	}
}

bool UGrabComponent::IsHoldingObject() const
{
	return PhysicsHandle && PhysicsHandle->GetGrabbedComponent() != nullptr;
}

UPrimitiveComponent* UGrabComponent::GetGrabbedComponent() const
{
	return PhysicsHandle ? PhysicsHandle->GetGrabbedComponent() : nullptr;
}
