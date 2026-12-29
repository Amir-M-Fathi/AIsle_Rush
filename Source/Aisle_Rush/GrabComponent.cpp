// Copyright Epic Games, Inc. All Rights Reserved.

#include "GrabComponent.h"
#include "YataPickupAudio.h"
#include "YataActionAudio.h"
#include "ProductItem.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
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

	if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (OwnerPawn->IsLocallyControlled())
		{
			UpdateLookAtTarget();
		}
	}

	if (PhysicsHandle && PhysicsHandle->GetGrabbedComponent())
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		if (GetViewPoint(ViewLocation, ViewRotation))
		{
			const FVector LocalHoldOffset = bUseTransformAsHoldPoint ? GetRelativeLocation() : FVector(HoldDistance, 0.0f, 0.0f);
			const FRotator LocalHoldRot = bUseTransformAsHoldPoint ? GetRelativeRotation() : FRotator::ZeroRotator;

			// Subtle pullback & power vibration while charging a throw
			FVector ChargeOffset = FVector::ZeroVector;
			if (CurrentChargeRatio > 0.01f)
			{
				ChargeOffset.X -= CurrentChargeRatio * 22.0f;
				const float ShakeAmp = CurrentChargeRatio * CurrentChargeRatio * 3.0f;
				ChargeOffset.Y += FMath::FRandRange(-ShakeAmp, ShakeAmp);
				ChargeOffset.Z += FMath::FRandRange(-ShakeAmp, ShakeAmp);
			}

			const FVector TargetLocation = ViewLocation + ViewRotation.RotateVector(LocalHoldOffset + HoldOffset + ChargeOffset);
			const FRotator TargetRotation = (ViewRotation.Quaternion() * LocalHoldRot.Quaternion()).Rotator();
			PhysicsHandle->SetTargetLocationAndRotation(TargetLocation, TargetRotation);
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

	// Pass 1b: Object-type line trace targeting PhysicsBody items directly so oversized
	// shelf simple-collision boxes (e.g. shelf-end / shelf-bags) never block hovering or grabbing.
	FCollisionObjectQueryParams PhysicsObjectParams;
	PhysicsObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	if (World->LineTraceSingleByObjectType(LineHit, Start, End, PhysicsObjectParams, QueryParams))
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

	// Pass 2: Generous multi-sphere sweep fallback (object-type first so shelves never block the sweep)
	const float SweepRadius = FMath::Clamp(GrabRadius, 4.0f, 18.0f);
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(SweepRadius);
	TArray<FHitResult> MultiHits;

	World->SweepMultiByObjectType(MultiHits, Start, End, FQuat::Identity, PhysicsObjectParams, Sphere, QueryParams);
	if (MultiHits.Num() == 0)
	{
		World->SweepMultiByChannel(MultiHits, Start, End, FQuat::Identity, TraceChannel, Sphere, QueryParams);
	}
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
	if (!GetViewPoint(Start, ViewRotation))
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
		OnObjectGrabbed.Broadcast(HitComponent);
		UYataPickupAudio::PlayItem(GetOwner());
		return true;
	}

	return false;
}

bool UGrabComponent::GrabComponentDirectly(UPrimitiveComponent* TargetComponent)
{
	if (!TargetComponent)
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
		Release();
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
		OnObjectGrabbed.Broadcast(TargetComponent);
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

void UGrabComponent::ThrowObject(float ImpulseStrength, float ChargeRatio)
{
	CurrentChargeRatio = 0.0f;
	if (!PhysicsHandle || !PhysicsHandle->GetGrabbedComponent())
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	if (!GetViewPoint(ViewLocation, ViewRotation))
	{
		return;
	}

	UPrimitiveComponent* HeldComponent = PhysicsHandle->GetGrabbedComponent();
	Release();

	if (HeldComponent && HeldComponent->IsSimulatingPhysics())
	{
		if (AProductItem* ProductItem = Cast<AProductItem>(HeldComponent->GetOwner()))
		{
			ProductItem->MarkAsThrown(GetOwner(), 4.0f, ChargeRatio);
		}
		HeldComponent->AddImpulse(ViewRotation.Vector() * ImpulseStrength, NAME_None, true);
		UYataActionAudio::Launch(GetOwner(),HeldComponent,ChargeRatio);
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
