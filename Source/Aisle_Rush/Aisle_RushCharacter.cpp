// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushCharacter.h"
#include "YataPickupAudio.h"
#include "YataActionAudio.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "GrabComponent.h"
#include "ProductItem.h"
#include "CartScoreTrackerComponent.h"
#include "EngineUtils.h"
#include "PhysicsEngine/BodySetup.h"
#include "Aisle_Rush.h"

AAisle_RushCharacter::AAisle_RushCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// Create the Grab Component (SceneComponent attached to camera so its Transform can be edited manually in Blueprint)
	GrabComponent = CreateDefaultSubobject<UGrabComponent>(TEXT("Grab Component"));
	GrabComponent->SetupAttachment(FirstPersonCameraComponent);
	GrabComponent->SetRelativeLocation(FVector(150.0f, 0.0f, 0.0f));

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
}

void AAisle_RushCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AAisle_RushCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AAisle_RushCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AAisle_RushCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AAisle_RushCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AAisle_RushCharacter::LookInput);

		// Grabbing
		if (GrabAction)
		{
			EnhancedInputComponent->BindAction(GrabAction, ETriggerEvent::Started, this, &AAisle_RushCharacter::DoGrabStart);
			EnhancedInputComponent->BindAction(GrabAction, ETriggerEvent::Completed, this, &AAisle_RushCharacter::DoGrabEnd);
		}

		// Throwing (hold right-click to charge power, release to throw; Shield consumes immediately)
		if (ThrowAction)
		{
			EnhancedInputComponent->BindAction(ThrowAction, ETriggerEvent::Started, this, &AAisle_RushCharacter::DoThrow);
			EnhancedInputComponent->BindAction(ThrowAction, ETriggerEvent::Completed, this, &AAisle_RushCharacter::DoThrowRelease);
			EnhancedInputComponent->BindAction(ThrowAction, ETriggerEvent::Canceled, this, &AAisle_RushCharacter::DoThrowRelease);
		}
	}
	else
	{
		UE_LOG(LogAisle_Rush, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}

	// 2-slot hotbar keys (1 and 2) work immediately with no extra Input Action asset needed
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &AAisle_RushCharacter::UseInventorySlot0);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AAisle_RushCharacter::UseInventorySlot1);

	// Universal Gamepad bindings (works for Xbox, PlayStation, and generic XInput controllers)
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &AAisle_RushCharacter::DoJumpStart);
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Released, this, &AAisle_RushCharacter::DoJumpEnd);

	PlayerInputComponent->BindKey(EKeys::Gamepad_RightTrigger, IE_Pressed, this, &AAisle_RushCharacter::DoGrabStart);
	PlayerInputComponent->BindKey(EKeys::Gamepad_RightTrigger, IE_Released, this, &AAisle_RushCharacter::DoGrabEnd);
	PlayerInputComponent->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &AAisle_RushCharacter::DoGrabStart);
	PlayerInputComponent->BindKey(EKeys::Gamepad_RightShoulder, IE_Released, this, &AAisle_RushCharacter::DoGrabEnd);

	PlayerInputComponent->BindKey(EKeys::Gamepad_LeftTrigger, IE_Pressed, this, &AAisle_RushCharacter::DoThrow);
	PlayerInputComponent->BindKey(EKeys::Gamepad_LeftTrigger, IE_Released, this, &AAisle_RushCharacter::DoThrowRelease);
	PlayerInputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &AAisle_RushCharacter::DoThrow);
	PlayerInputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Released, this, &AAisle_RushCharacter::DoThrowRelease);

	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AAisle_RushCharacter::UseInventorySlot0);
	PlayerInputComponent->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, this, &AAisle_RushCharacter::UseInventorySlot0);
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &AAisle_RushCharacter::UseInventorySlot1);
	PlayerInputComponent->BindKey(EKeys::Gamepad_DPad_Right, IE_Pressed, this, &AAisle_RushCharacter::UseInventorySlot1);

	// Gamepad Y / Triangle: grab and push/release the nearest BP_ShoppingCart (equivalent to keyboard E)
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AAisle_RushCharacter::DoCartInteract);
}


void AAisle_RushCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AAisle_RushCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AAisle_RushCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AAisle_RushCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AAisle_RushCharacter::DoJumpStart()
{
	if (IsHoldingCart())
	{
		return;
	}

	// pass Jump to the character
	Jump();
}

void AAisle_RushCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

bool AAisle_RushCharacter::CanJumpInternal_Implementation() const
{
	if (IsHoldingCart())
	{
		return false;
	}

	return Super::CanJumpInternal_Implementation();
}

bool AAisle_RushCharacter::IsHoldingCart() const
{
	if (HeldCart.IsValid())
	{
		return true;
	}

	// Also detect carts attached directly to this character (e.g., BP_ShoppingCart grabbed with keyboard E via AttachToActor)
	TArray<AActor*> AttachedActors;
	GetAttachedActors(AttachedActors);
	for (const AActor* Attached : AttachedActors)
	{
		if (IsValid(Attached) && (Attached->ActorHasTag(FName("ShoppingCart")) || Attached->GetName().Contains(TEXT("ShoppingCart"))))
		{
			return true;
		}
	}

	return false;
}

void AAisle_RushCharacter::DoGrabStart()
{
	if (GrabComponent)
	{
		GrabComponent->HandleGrabPressed();
	}
}

void AAisle_RushCharacter::DoGrabEnd()
{
	if (GrabComponent)
	{
		GrabComponent->HandleGrabReleased();
	}
}

void AAisle_RushCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsChargingThrow)
	{
		if (bIsStunned || !GrabComponent || !GrabComponent->IsHoldingObject())
		{
			ResetThrowCharge();
			return;
		}

		ThrowChargeTime = FMath::Min(ThrowChargeTime + DeltaTime, FMath::Max(0.1f, MaxChargeTime));
		const float ChargeRatio = GetThrowChargeRatio();
		GrabComponent->SetThrowChargeRatio(ChargeRatio);

		// Subtle camera shake that ramps up as throw charge increases
		if (ChargeRatio > 0.15f && GetController())
		{
			const float ShakeStrength = FMath::Pow(ChargeRatio, 2.0f) * 0.12f;
			AddControllerYawInput(FMath::FRandRange(-ShakeStrength, ShakeStrength));
			AddControllerPitchInput(FMath::FRandRange(-ShakeStrength, ShakeStrength));
		}
	}

	// Keep the grabbed BP_ShoppingCart smoothly positioned in front of the player with handles facing them
	// Use ETeleportType::None so loose items inside collide cleanly instead of tunneling through the floor
	if (AActor* Cart = HeldCart.Get())
	{
		const FVector ForwardFlat = GetActorForwardVector().GetSafeNormal2D();
		const FVector TargetLoc = GetActorLocation() + ForwardFlat * HeldCartForwardDistance + FVector(0.0f, 0.0f, HeldCartZOffset + CartHeldZAdjust);
		const FRotator TargetRot(0.0f, GetActorRotation().Yaw + CartHeldYawOffset, 0.0f);
		Cart->SetActorLocationAndRotation(TargetLoc, TargetRot, false, nullptr, ETeleportType::None);
	}
}

void AAisle_RushCharacter::DoCartInteract()
{
	if (bIsStunned)
	{
		return;
	}

	// Release currently pushed cart
	if (AActor* ExistingCart = HeldCart.Get())
	{
		if (UCapsuleComponent* Cap = GetCapsuleComponent())
		{
			Cap->IgnoreActorWhenMoving(ExistingCart, false);
		}
		if (UPrimitiveComponent* CartRoot = Cast<UPrimitiveComponent>(ExistingCart->GetRootComponent()))
		{
			CartRoot->IgnoreActorWhenMoving(this, false);
			const UBodySetup* BodySetup = CartRoot->GetBodySetup();
			if (BodySetup && BodySetup->GetCollisionTraceFlag() != CTF_UseComplexAsSimple)
			{
				CartRoot->SetSimulatePhysics(true);
				CartRoot->WakeAllRigidBodies();
			}
		}
		HeldCart = nullptr;
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Find this player's cart using BP_ShoppingCart's InteractTrigger (behind the handles,
	// matching Keyboard E) or fall back to 230 cm proximity if no InteractTrigger exists.
	const FVector MyLoc = GetActorLocation();
	AActor* NearestCart = nullptr;
	float BestDistSq = FLT_MAX;
	const float MaxFallbackDistSq = 230.0f * 230.0f;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Candidate = *It;
		if (!IsValid(Candidate) || Candidate == this)
		{
			continue;
		}
		const bool bIsCart = Candidate->ActorHasTag(FName("ShoppingCart")) || Candidate->GetName().Contains(TEXT("ShoppingCart"));
		if (!bIsCart)
		{
			continue;
		}
		// Only allow moving this player's OWN cart (rivals can still steal items inside it!)
		if (!UCartScoreTrackerComponent::CanPlayerPushCart(Candidate, this))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared2D(MyLoc, Candidate->GetActorLocation());

		// Require the player to be inside BP_ShoppingCart's InteractTrigger (on the handles) if present
		UPrimitiveComponent* InteractTrigger = nullptr;
		TInlineComponentArray<UPrimitiveComponent*> PrimComps(Candidate);
		for (UPrimitiveComponent* Comp : PrimComps)
		{
			if (Comp && Comp->GetFName() == FName("InteractTrigger"))
			{
				InteractTrigger = Comp;
				break;
			}
		}

		if (InteractTrigger)
		{
			if (!InteractTrigger->IsOverlappingActor(this))
			{
				continue;
			}
		}
		else if (DistSq >= MaxFallbackDistSq)
		{
			continue;
		}

		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			NearestCart = Candidate;
		}
	}

	if (NearestCart)
	{
		HeldCart = NearestCart;
		UYataPickupAudio::PlayCart(this);
		HeldCartForwardDistance = FMath::Clamp(FVector::Dist2D(MyLoc, NearestCart->GetActorLocation()), 115.0f, 155.0f);
		HeldCartZOffset = NearestCart->GetActorLocation().Z - MyLoc.Z;

		UCartScoreTrackerComponent* Tracker = NearestCart->FindComponentByClass<UCartScoreTrackerComponent>();
		if (Tracker)
		{
			Tracker->CaptureItemsBeforeSnap();
		}

		// Ignore collision between this player and their held cart so it never pushes them backward
		if (UCapsuleComponent* Cap = GetCapsuleComponent())
		{
			Cap->IgnoreActorWhenMoving(NearestCart, true);
		}
		if (UPrimitiveComponent* CartRoot = Cast<UPrimitiveComponent>(NearestCart->GetRootComponent()))
		{
			CartRoot->IgnoreActorWhenMoving(this, true);
			CartRoot->SetSimulatePhysics(false);
		}

		// Snap immediately to the held position AND carry all loose items inside BasketZone along in the same frame
		const FVector ForwardFlat = GetActorForwardVector().GetSafeNormal2D();
		const FVector TargetLoc = GetActorLocation() + ForwardFlat * HeldCartForwardDistance + FVector(0.0f, 0.0f, HeldCartZOffset + CartHeldZAdjust);
		const FRotator TargetRot(0.0f, GetActorRotation().Yaw + CartHeldYawOffset, 0.0f);
		NearestCart->SetActorLocationAndRotation(TargetLoc, TargetRot, false, nullptr, ETeleportType::TeleportPhysics);

		if (Tracker)
		{
			Tracker->MoveCapturedItemsAfterSnap();
		}
	}
}

void AAisle_RushCharacter::ResetThrowCharge()
{
	bIsChargingThrow = false;
	UYataActionAudio::StopCharge(this);
	ThrowChargeTime = 0.0f;
	if (GrabComponent)
	{
		GrabComponent->SetThrowChargeRatio(0.0f);
	}
}

float AAisle_RushCharacter::GetThrowChargeRatio() const
{
	if (!bIsChargingThrow || MaxChargeTime <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(ThrowChargeTime / MaxChargeTime, 0.0f, 1.0f);
}

void AAisle_RushCharacter::DoThrow()
{
	if (bIsStunned || !GrabComponent || !GrabComponent->IsHoldingObject())
	{
		return;
	}

	// Smart Right-Click: consume Shield items immediately; charge everything else
	if (UPrimitiveComponent* HeldComp = GrabComponent->GetGrabbedComponent())
	{
		if (AActor* HeldActor = HeldComp->GetOwner())
		{
			bool bIsShieldConsumable = false;

			if (const AProductItem* ProductItem = Cast<AProductItem>(HeldActor))
			{
				bIsShieldConsumable = (ProductItem->ProductData.EffectType == EProductEffectType::Shield);
			}
			else
			{
				bIsShieldConsumable = HeldActor->ActorHasTag(FName("Effect_Shield"));
			}

			if (bIsShieldConsumable)
			{
				ConsumeHeldProductInternal();
				return;
			}
		}
	}

	bIsChargingThrow = true;
	UYataActionAudio::Charge(this,MaxChargeTime);
	ThrowChargeTime = 0.0f;
	GrabComponent->SetThrowChargeRatio(0.0f);
}

void AAisle_RushCharacter::DoThrowRelease()
{
	if (!bIsChargingThrow)
	{
		return;
	}

	const float ChargeRatio = GetThrowChargeRatio();
	ResetThrowCharge();

	if (bIsStunned || !GrabComponent || !GrabComponent->IsHoldingObject())
	{
		return;
	}

	const float Impulse = FMath::Lerp(MinThrowStrength, MaxThrowStrength, ChargeRatio);
	GrabComponent->ThrowObject(Impulse, ChargeRatio);
}

bool AAisle_RushCharacter::ConsumeHeldProductInternal()
{
	if (!GrabComponent || !GrabComponent->IsHoldingObject())
	{
		return false;
	}

	UPrimitiveComponent* HeldComp = GrabComponent->GetGrabbedComponent();
	AActor* HeldActor = HeldComp ? HeldComp->GetOwner() : nullptr;
	if (!HeldActor)
	{
		return false;
	}

	if (AProductItem* ProductItem = Cast<AProductItem>(HeldActor))
	{
		if (ProductItem->ProductData.EffectType == EProductEffectType::Shield)
		{
			ApplyShield(FMath::Max(0.1f, ProductItem->ProductData.EffectDuration));
		}
		else
		{
			return false;
		}
	}
	else
	{
		float Duration = 5.0f;
		for (const FName& Tag : HeldActor->Tags)
		{
			const FString TagStr = Tag.ToString();
			if (TagStr.StartsWith(TEXT("EffectDur_")))
			{
				Duration = FMath::Max(0.1f, FCString::Atof(*TagStr.Mid(10)));
			}
		}

		if (HeldActor->ActorHasTag(FName("Effect_Shield")))
		{
			ApplyShield(Duration);
		}
		else
		{
			return false;
		}
	}

	ResetThrowCharge();
	GrabComponent->Release();
	HeldActor->Destroy();
	return true;
}

void AAisle_RushCharacter::ApplyStun(float Duration)
{
	if (Duration <= 0.0f || bHasShield)
	{
		return;
	}

	if (!bIsStunned)
	{
		bIsStunned = true;
		UYataActionAudio::Stun(this);

		if (AController* PC = GetController())
		{
			PC->SetIgnoreMoveInput(true);
			PC->SetIgnoreLookInput(true);
		}

		if (GrabComponent && GrabComponent->IsHoldingObject())
		{
			GrabComponent->Release();
		}

		OnStunChanged.Broadcast(true);
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(StunTimerHandle, this, &AAisle_RushCharacter::EndStun, Duration, false);
	}
}

void AAisle_RushCharacter::EndStun()
{
	bIsStunned = false;

	if (AController* PC = GetController())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}

	OnStunChanged.Broadcast(false);
}

void AAisle_RushCharacter::ApplyShield(float Duration)
{
	if (Duration <= 0.0f)
	{
		return;
	}

	const bool bWasActive = bHasShield;
	bHasShield = true;

	if (!bWasActive)
	{
		OnShieldChanged.Broadcast(true);
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(ShieldTimerHandle, this, &AAisle_RushCharacter::EndShield, Duration, false);
	}
}

void AAisle_RushCharacter::EndShield()
{
	if (!bHasShield)
	{
		return;
	}

	bHasShield = false;
	OnShieldChanged.Broadcast(false);
}

void AAisle_RushCharacter::ApplyKnockback(FVector Impulse)
{
	if (bHasShield)
	{
		return;
	}

	LaunchCharacter(Impulse, true, true);
}

float AAisle_RushCharacter::GetRemainingStunTime() const
{
	if (!bIsStunned || !GetWorld())
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, GetWorld()->GetTimerManager().GetTimerRemaining(StunTimerHandle));
}

float AAisle_RushCharacter::GetRemainingShieldTime() const
{
	if (!bHasShield || !GetWorld())
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, GetWorld()->GetTimerManager().GetTimerRemaining(ShieldTimerHandle));
}

void AAisle_RushCharacter::UseInventorySlot0()
{
	UseInventorySlot(0);
}

void AAisle_RushCharacter::UseInventorySlot1()
{
	UseInventorySlot(1);
}

void AAisle_RushCharacter::UseInventorySlot(int32 SlotIndex)
{
	if (bIsStunned || (SlotIndex != 0 && SlotIndex != 1))
	{
		return;
	}

	UseInventorySlotInternal(SlotIndex);
}

void AAisle_RushCharacter::StashActorInSlot(AActor* Actor, TObjectPtr<AActor>& SlotRef)
{
	if (!IsValid(Actor))
	{
		return;
	}

	if (AProductItem* ProductItem = Cast<AProductItem>(Actor))
	{
		ProductItem->ClearThrownState();
	}

	if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Actor->GetRootComponent()))
	{
		Prim->SetSimulatePhysics(false);
	}
	else if (UStaticMeshComponent* MeshComp = Actor->FindComponentByClass<UStaticMeshComponent>())
	{
		MeshComp->SetSimulatePhysics(false);
	}

	Actor->SetActorEnableCollision(false);
	Actor->SetActorHiddenInGame(true);
	SlotRef = Actor;
}

void AAisle_RushCharacter::EquipActorFromSlot(int32 SlotIndex, TObjectPtr<AActor>& SlotRef)
{
	AActor* ItemToEquip = SlotRef;
	SlotRef = nullptr;

	if (!IsValid(ItemToEquip) || !GrabComponent)
	{
		ActiveInventorySlot = -1;
		return;
	}

	const FVector SpawnLoc = FirstPersonCameraComponent
		? (FirstPersonCameraComponent->GetComponentLocation() + FirstPersonCameraComponent->GetForwardVector() * GrabComponent->HoldDistance)
		: (GetActorLocation() + GetActorForwardVector() * 120.0f);
	const FRotator SpawnRot = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetComponentRotation() : GetActorRotation();

	ItemToEquip->SetActorLocationAndRotation(SpawnLoc, SpawnRot, false, nullptr, ETeleportType::TeleportPhysics);
	ItemToEquip->SetActorHiddenInGame(false);
	ItemToEquip->SetActorEnableCollision(true);

	UPrimitiveComponent* TargetComp = ItemToEquip->FindComponentByClass<UStaticMeshComponent>();
	if (!TargetComp)
	{
		TargetComp = Cast<UPrimitiveComponent>(ItemToEquip->GetRootComponent());
	}

	if (TargetComp)
	{
		TargetComp->SetMobility(EComponentMobility::Movable);
		TargetComp->SetSimulatePhysics(true);
		TargetComp->WakeAllRigidBodies();
		GrabComponent->GrabComponentDirectly(TargetComp);
		ActiveInventorySlot = SlotIndex;
	}
	else
	{
		ActiveInventorySlot = -1;
	}
}

void AAisle_RushCharacter::UseInventorySlotInternal(int32 SlotIndex)
{
	if (!GrabComponent || (SlotIndex != 0 && SlotIndex != 1))
	{
		return;
	}

	TObjectPtr<AActor>& TargetSlot = (SlotIndex == 0) ? InventorySlot0 : InventorySlot1;
	UPrimitiveComponent* HeldComp = GrabComponent->GetGrabbedComponent();
	AActor* HeldActor = HeldComp ? HeldComp->GetOwner() : nullptr;

	// If player is no longer holding anything, clear ActiveInventorySlot
	if (!IsValid(HeldActor))
	{
		ActiveInventorySlot = -1;
	}

	// Case 1: Holding an item that came from an inventory slot
	if (ActiveInventorySlot != -1 && IsValid(HeldActor))
	{
		TObjectPtr<AActor>& CurrentSlot = (ActiveInventorySlot == 0) ? InventorySlot0 : InventorySlot1;

		// Save the currently held inventory item back into its own slot
		GrabComponent->Release();
		StashActorInSlot(HeldActor, CurrentSlot);

		// Pressed the same slot again -> just put it away
		if (ActiveInventorySlot == SlotIndex)
		{
			ActiveInventorySlot = -1;
			return;
		}

		// Pressed the other slot -> equip it if it has an item
		ActiveInventorySlot = -1;
		if (IsValid(TargetSlot))
		{
			EquipActorFromSlot(SlotIndex, TargetSlot);
		}
		return;
	}

	// Case 2: Target slot is empty -> store the newly grabbed world item
	if (!IsValid(TargetSlot))
	{
		TargetSlot = nullptr;
		if (!IsValid(HeldActor))
		{
			return;
		}

		GrabComponent->Release();
		StashActorInSlot(HeldActor, TargetSlot);
		ActiveInventorySlot = -1;
		return;
	}

	// Case 3: Target slot has an item and hand holds a brand-new world item -> drop world item, equip slot item
	if (IsValid(HeldActor))
	{
		GrabComponent->Release();
	}

	EquipActorFromSlot(SlotIndex, TargetSlot);
}

AActor* AAisle_RushCharacter::GetInventorySlotItem(int32 SlotIndex) const
{
	if (SlotIndex == 0)
	{
		return IsValid(InventorySlot0) ? InventorySlot0.Get() : nullptr;
	}
	if (SlotIndex == 1)
	{
		return IsValid(InventorySlot1) ? InventorySlot1.Get() : nullptr;
	}
	return nullptr;
}

FText AAisle_RushCharacter::GetInventorySlotName(int32 SlotIndex) const
{
	const AActor* Item = GetInventorySlotItem(SlotIndex);
	if (!Item)
	{
		return FText::GetEmpty();
	}

	if (const AProductItem* ProductItem = Cast<AProductItem>(Item))
	{
		const FText DisplayName = ProductItem->GetDisplayName();
		if (!DisplayName.IsEmpty())
		{
			return DisplayName;
		}
	}

#if WITH_EDITOR
	FString NameStr = Item->GetActorLabel();
#else
	FString NameStr = Item->GetName();
#endif
	NameStr.ReplaceInline(TEXT("BP_"), TEXT(""));
	NameStr.ReplaceInline(TEXT("_C"), TEXT(""));
	NameStr.ReplaceInline(TEXT("_"), TEXT(" "));
	return FText::FromString(NameStr.TrimStartAndEnd());
}

UTexture2D* AAisle_RushCharacter::GetInventorySlotIcon(int32 SlotIndex) const
{
	const AActor* Item = GetInventorySlotItem(SlotIndex);
	if (const AProductItem* ProductItem = Cast<AProductItem>(Item))
	{
		return ProductItem->ProductData.Icon;
	}
	return nullptr;
}
