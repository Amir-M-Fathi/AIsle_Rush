// Copyright Epic Games, Inc. All Rights Reserved.

#include "GrabComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"

UGrabComponent::UGrabComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UGrabComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UGrabComponent, ReplicatedGrabbedComponent);
}

void UGrabComponent::BeginPlay()
{
	Super::BeginPlay();

	if (OwnerHasAuthority())
	{
		GetOrCreatePhysicsHandle();
	}

	if (AActor* Owner = GetOwner())
	{
		CachedCamera = Owner->FindComponentByClass<UCameraComponent>();
	}
}

void UGrabComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (OwnerHasAuthority())
	{
		if (PhysicsHandle && PhysicsHandle->GetGrabbedComponent())
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			if (GetServerViewPoint(ViewLocation, ViewRotation))
			{
				const FVector TargetLocation = ViewLocation + (ViewRotation.Vector() * HoldDistance);
				PhysicsHandle->SetTargetLocationAndRotation(TargetLocation, ViewRotation);
			}
		}
	}
	else
	{
		// Locally controlled client streams its camera transform while holding an object so the server hold point matches closely
		const APawn* OwnerPawn = Cast<APawn>(GetOwner());
		if (OwnerPawn && OwnerPawn->IsLocallyControlled() && ReplicatedGrabbedComponent)
		{
			AimSendAccumulator += DeltaTime;
			if (AimSendAccumulator >= 0.033f) // ~30 Hz
			{
				AimSendAccumulator = 0.0f;
				FVector ViewLocation;
				FRotator ViewRotation;
				if (GetLocalViewPoint(ViewLocation, ViewRotation))
				{
					Server_UpdateAim(ViewLocation, ViewRotation);
				}
			}
		}
	}
}

bool UGrabComponent::OwnerHasAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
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

bool UGrabComponent::GetLocalViewPoint(FVector& OutLocation, FRotator& OutRotation) const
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

bool UGrabComponent::GetServerViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (OwnerPawn->IsLocallyControlled())
		{
			return GetLocalViewPoint(OutLocation, OutRotation);
		}
	}

	if (bHasServerView)
	{
		OutLocation = CachedServerViewLocation;
		OutRotation = CachedServerViewRotation;
		return true;
	}

	return GetLocalViewPoint(OutLocation, OutRotation);
}

bool UGrabComponent::TryGrab()
{
	FVector Start;
	FRotator ViewRotation;
	if (!GetLocalViewPoint(Start, ViewRotation))
	{
		return false;
	}

	if (OwnerHasAuthority())
	{
		return TryGrabInternal(Start, ViewRotation);
	}

	Server_RequestGrab(Start, ViewRotation);
	return true;
}

void UGrabComponent::Server_RequestGrab_Implementation(FVector ViewLocation, FRotator ViewRotation)
{
	// Basic sanity clamp so a client cannot grab from across the map
	if (const AActor* Owner = GetOwner())
	{
		const float DistFromOwner = FVector::Dist(ViewLocation, Owner->GetActorLocation());
		if (DistFromOwner > 250.0f)
		{
			Owner->GetActorEyesViewPoint(ViewLocation, ViewRotation);
		}
	}

	CachedServerViewLocation = ViewLocation;
	CachedServerViewRotation = ViewRotation;
	bHasServerView = true;

	TryGrabInternal(ViewLocation, ViewRotation);
}

bool UGrabComponent::TryGrabInternal(const FVector& Start, const FRotator& ViewRotation)
{
	UPhysicsHandleComponent* Handle = GetOrCreatePhysicsHandle();
	if (!Handle || Handle->GetGrabbedComponent())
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
		ReplicatedGrabbedComponent = HitComponent;
		LastNotifiedGrabbedComponent = HitComponent;
		OnObjectGrabbed.Broadcast(HitComponent);
		return true;
	}

	return false;
}

void UGrabComponent::Release()
{
	if (OwnerHasAuthority())
	{
		ReleaseInternal();
	}
	else
	{
		Server_RequestRelease();
	}
}

void UGrabComponent::Server_RequestRelease_Implementation()
{
	ReleaseInternal();
}

void UGrabComponent::ReleaseInternal()
{
	if (PhysicsHandle && PhysicsHandle->GetGrabbedComponent())
	{
		UPrimitiveComponent* ReleasedComponent = PhysicsHandle->GetGrabbedComponent();
		PhysicsHandle->ReleaseComponent();
		ReplicatedGrabbedComponent = nullptr;
		LastNotifiedGrabbedComponent = nullptr;
		bHasServerView = false;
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
	FVector ViewLocation;
	FRotator ViewRotation;
	if (!GetLocalViewPoint(ViewLocation, ViewRotation))
	{
		return;
	}

	if (OwnerHasAuthority())
	{
		ThrowInternal(ViewLocation, ViewRotation, ImpulseStrength);
	}
	else
	{
		Server_RequestThrow(ViewLocation, ViewRotation, ImpulseStrength);
	}
}

void UGrabComponent::Server_RequestThrow_Implementation(FVector ViewLocation, FRotator ViewRotation, float ImpulseStrength)
{
	ThrowInternal(ViewLocation, ViewRotation, ImpulseStrength);
}

void UGrabComponent::ThrowInternal(const FVector& ViewLocation, const FRotator& ViewRotation, float ImpulseStrength)
{
	if (!PhysicsHandle || !PhysicsHandle->GetGrabbedComponent())
	{
		return;
	}

	UPrimitiveComponent* HeldComponent = PhysicsHandle->GetGrabbedComponent();
	ReleaseInternal();

	if (HeldComponent && HeldComponent->IsSimulatingPhysics())
	{
		HeldComponent->AddImpulse(ViewRotation.Vector() * ImpulseStrength, NAME_None, true);
	}
}

void UGrabComponent::Server_UpdateAim_Implementation(FVector ViewLocation, FRotator ViewRotation)
{
	if (const AActor* Owner = GetOwner())
	{
		const float DistFromOwner = FVector::Dist(ViewLocation, Owner->GetActorLocation());
		if (DistFromOwner <= 250.0f)
		{
			CachedServerViewLocation = ViewLocation;
			CachedServerViewRotation = ViewRotation;
			bHasServerView = true;
		}
	}
}

void UGrabComponent::OnRep_ReplicatedGrabbedComponent()
{
	if (LastNotifiedGrabbedComponent && LastNotifiedGrabbedComponent != ReplicatedGrabbedComponent)
	{
		OnObjectReleased.Broadcast(LastNotifiedGrabbedComponent);
	}

	if (ReplicatedGrabbedComponent && ReplicatedGrabbedComponent != LastNotifiedGrabbedComponent)
	{
		OnObjectGrabbed.Broadcast(ReplicatedGrabbedComponent);
	}

	LastNotifiedGrabbedComponent = ReplicatedGrabbedComponent;
}

bool UGrabComponent::IsHoldingObject() const
{
	if (OwnerHasAuthority())
	{
		return PhysicsHandle && PhysicsHandle->GetGrabbedComponent() != nullptr;
	}
	return ReplicatedGrabbedComponent != nullptr;
}

UPrimitiveComponent* UGrabComponent::GetGrabbedComponent() const
{
	if (OwnerHasAuthority())
	{
		return PhysicsHandle ? PhysicsHandle->GetGrabbedComponent() : nullptr;
	}
	return ReplicatedGrabbedComponent;
}
