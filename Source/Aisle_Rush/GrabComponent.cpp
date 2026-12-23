// Copyright Epic Games, Inc. All Rights Reserved.

#include "GrabComponent.h"
#include "ProductItem.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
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

	if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (OwnerPawn->IsLocallyControlled())
		{
			UpdateLookAtTarget();
		}
	}

	if (OwnerHasAuthority())
	{
		if (PhysicsHandle && PhysicsHandle->GetGrabbedComponent())
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			if (GetServerViewPoint(ViewLocation, ViewRotation))
			{
				const FVector LocalHoldOffset = bUseTransformAsHoldPoint ? GetRelativeLocation() : FVector(HoldDistance, 0.0f, 0.0f);
				const FRotator LocalHoldRot = bUseTransformAsHoldPoint ? GetRelativeRotation() : FRotator::ZeroRotator;
				const FVector TargetLocation = ViewLocation + ViewRotation.RotateVector(LocalHoldOffset + HoldOffset);
				const FRotator TargetRotation = (ViewRotation.Quaternion() * LocalHoldRot.Quaternion()).Rotator();
				PhysicsHandle->SetTargetLocationAndRotation(TargetLocation, TargetRotation);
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

bool UGrabComponent::IsGrabbableComponent(const UPrimitiveComponent* Comp, const AActor* Actor) const
{
	if (!Comp || Comp->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
	{
		return false;
	}

	const bool bHasGrabTag = Comp->ComponentHasTag(GrabTag) || (Actor && Actor->ActorHasTag(GrabTag));
	const bool bIsProductItem = Actor && Actor->IsA(AProductItem::StaticClass());

	// Allow grabbing simulating objects AND resting shelf products (physics turns on automatically when grabbed)
	if (!Comp->IsSimulatingPhysics() && !bIsProductItem && !bHasGrabTag)
	{
		return false;
	}

	if (bRequireTag && !bHasGrabTag)
	{
		return false;
	}

	return true;
}

bool UGrabComponent::FindGrabbableTarget(const FVector& Start, const FRotator& ViewRotation, FHitResult& OutHit, bool bAllowDebugDraw) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector End = Start + (ViewRotation.Vector() * GrabDistance);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());

	// Ignore shopping carts so products sitting inside the hollow basket can always be targeted cleanly
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(FName("ShoppingCart")))
		{
			QueryParams.AddIgnoredActor(*It);
		}
	}

	// Pass 1: Precise line trace directly under the center crosshair dot
	FHitResult LineHit;
	if (World->LineTraceSingleByChannel(LineHit, Start, End, ECC_Visibility, QueryParams))
	{
		if (IsGrabbableComponent(LineHit.GetComponent(), LineHit.GetActor()))
		{
			OutHit = LineHit;
			if (bAllowDebugDraw && bDrawDebug)
			{
				DrawDebugLine(World, Start, LineHit.ImpactPoint, FColor::Green, false, 1.5f, 0, 1.5f);
				DrawDebugSphere(World, LineHit.ImpactPoint, 6.0f, 10, FColor::Green, false, 1.5f);
			}
			return true;
		}
	}

	// Pass 2: Generous multi-sphere sweep fallback (picks the first grabbable physics object)
	const float SweepRadius = FMath::Clamp(GrabRadius, 4.0f, 18.0f);
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(SweepRadius);
	TArray<FHitResult> MultiHits;

	World->SweepMultiByChannel(MultiHits, Start, End, FQuat::Identity, TraceChannel, Sphere, QueryParams);
	if (MultiHits.Num() == 0 && TraceChannel != ECC_Visibility)
	{
		World->SweepMultiByChannel(MultiHits, Start, End, FQuat::Identity, ECC_Visibility, Sphere, QueryParams);
	}

	for (const FHitResult& Hit : MultiHits)
	{
		if (IsGrabbableComponent(Hit.GetComponent(), Hit.GetActor()))
		{
			OutHit = Hit;
			if (bAllowDebugDraw && bDrawDebug)
			{
				DrawDebugLine(World, Start, Hit.ImpactPoint, FColor::Green, false, 1.5f, 0, 1.5f);
				DrawDebugSphere(World, Hit.ImpactPoint, SweepRadius, 12, FColor::Green, false, 1.5f);
			}
			return true;
		}
	}

	if (bAllowDebugDraw && bDrawDebug)
	{
		DrawDebugLine(World, Start, End, FColor::Red, false, 1.5f, 0, 1.5f);
	}

	return false;
}

FText UGrabComponent::ResolveActorDisplayName(const AActor* Actor) const
{
	if (!Actor)
	{
		return FText::GetEmpty();
	}

	if (const AProductItem* ProductItem = Cast<AProductItem>(Actor))
	{
		const FText DisplayName = ProductItem->GetDisplayName();
		if (!DisplayName.IsEmpty())
		{
			return DisplayName;
		}
	}

#if WITH_EDITOR
	FString NameStr = Actor->GetActorLabel();
#else
	FString NameStr = Actor->GetName();
#endif

	NameStr.ReplaceInline(TEXT("BP_"), TEXT(""));
	NameStr.ReplaceInline(TEXT("_C"), TEXT(""));
	NameStr.ReplaceInline(TEXT("_"), TEXT(" "));
	return FText::FromString(NameStr.TrimStartAndEnd());
}

void UGrabComponent::UpdateLookAtTarget()
{
	if (IsHoldingObject())
	{
		CurrentLookAtActor = nullptr;
		CurrentLookAtName = FText::GetEmpty();
		bIsLookingAtGrabbable = false;
		return;
	}

	FVector Start;
	FRotator ViewRotation;
	if (!GetLocalViewPoint(Start, ViewRotation))
	{
		CurrentLookAtActor = nullptr;
		CurrentLookAtName = FText::GetEmpty();
		bIsLookingAtGrabbable = false;
		return;
	}

	FHitResult HitResult;
	if (FindGrabbableTarget(Start, ViewRotation, HitResult, false))
	{
		AActor* HitActor = HitResult.GetActor();
		CurrentLookAtActor = HitActor;
		CurrentLookAtName = ResolveActorDisplayName(HitActor);
		bIsLookingAtGrabbable = true;
	}
	else
	{
		CurrentLookAtActor = nullptr;
		CurrentLookAtName = FText::GetEmpty();
		bIsLookingAtGrabbable = false;
	}
}

bool UGrabComponent::TryGrabInternal(const FVector& Start, const FRotator& ViewRotation)
{
	UPhysicsHandleComponent* Handle = GetOrCreatePhysicsHandle();
	if (!Handle || Handle->GetGrabbedComponent())
	{
		return false;
	}

	FHitResult HitResult;
	if (!FindGrabbableTarget(Start, ViewRotation, HitResult, true))
	{
		return false;
	}

	UPrimitiveComponent* HitComponent = HitResult.GetComponent();
	if (!HitComponent)
	{
		return false;
	}

	if (!HitComponent->IsSimulatingPhysics())
	{
		HitComponent->SetMobility(EComponentMobility::Movable);
		HitComponent->SetSimulatePhysics(true);
	}
	HitComponent->WakeAllRigidBodies();
	if (AProductItem* ProductItem = Cast<AProductItem>(HitComponent->GetOwner()))
	{
		ProductItem->ClearThrownState();
	}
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

bool UGrabComponent::GrabComponentDirectly(UPrimitiveComponent* TargetComponent)
{
	if (!TargetComponent || !OwnerHasAuthority())
	{
		return false;
	}

	UPhysicsHandleComponent* Handle = GetOrCreatePhysicsHandle();
	if (!Handle)
	{
		return false;
	}

	if (Handle->GetGrabbedComponent())
	{
		ReleaseInternal();
	}

	if (!TargetComponent->IsSimulatingPhysics())
	{
		TargetComponent->SetMobility(EComponentMobility::Movable);
		TargetComponent->SetSimulatePhysics(true);
	}
	TargetComponent->WakeAllRigidBodies();

	if (AProductItem* ProductItem = Cast<AProductItem>(TargetComponent->GetOwner()))
	{
		ProductItem->ClearThrownState();
	}

	Handle->GrabComponentAtLocationWithRotation(
		TargetComponent,
		NAME_None,
		TargetComponent->GetComponentLocation(),
		TargetComponent->GetComponentRotation()
	);

	if (Handle->GetGrabbedComponent())
	{
		ReplicatedGrabbedComponent = TargetComponent;
		LastNotifiedGrabbedComponent = TargetComponent;
		OnObjectGrabbed.Broadcast(TargetComponent);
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
		if (AProductItem* ProductItem = Cast<AProductItem>(HeldComponent->GetOwner()))
		{
			ProductItem->MarkAsThrown(GetOwner());
		}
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
