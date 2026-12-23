// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "GrabComponent.h"
#include "ProductItem.h"
#include "Aisle_Rush.h"

AAisle_RushCharacter::AAisle_RushCharacter()
{
	bReplicates = true;
	SetReplicateMovement(true);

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

		// Throwing
		if (ThrowAction)
		{
			EnhancedInputComponent->BindAction(ThrowAction, ETriggerEvent::Started, this, &AAisle_RushCharacter::DoThrow);
		}
	}
	else
	{
		UE_LOG(LogAisle_Rush, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}

	// 2-slot hotbar keys (1 and 2) work immediately with no extra Input Action asset needed
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &AAisle_RushCharacter::UseInventorySlot0);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AAisle_RushCharacter::UseInventorySlot1);
}

void AAisle_RushCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AAisle_RushCharacter, InventorySlot0);
	DOREPLIFETIME(AAisle_RushCharacter, InventorySlot1);
	DOREPLIFETIME(AAisle_RushCharacter, ActiveInventorySlot);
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
	// pass Jump to the character
	Jump();
}

void AAisle_RushCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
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

void AAisle_RushCharacter::DoThrow()
{
	if (bIsStunned || !GrabComponent || !GrabComponent->IsHoldingObject())
	{
		return;
	}

	// Smart Right-Click: consume SpeedBoost / Shield items directly; throw everything else
	if (UPrimitiveComponent* HeldComp = GrabComponent->GetGrabbedComponent())
	{
		if (AActor* HeldActor = HeldComp->GetOwner())
		{
			bool bIsConsumable = false;

			if (const AProductItem* ProductItem = Cast<AProductItem>(HeldActor))
			{
				const EProductEffectType Type = ProductItem->ProductData.EffectType;
				bIsConsumable = (Type == EProductEffectType::SpeedBoost || Type == EProductEffectType::Shield);
			}
			else
			{
				bIsConsumable = HeldActor->ActorHasTag(FName("Effect_SpeedBoost")) || HeldActor->ActorHasTag(FName("Effect_Shield"));
			}

			if (bIsConsumable)
			{
				if (HasAuthority())
				{
					ConsumeHeldProductInternal();
				}
				else
				{
					Server_ConsumeHeldProduct();
				}
				return;
			}
		}
	}

	GrabComponent->ThrowObject(ThrowStrength);
}

void AAisle_RushCharacter::Server_ConsumeHeldProduct_Implementation()
{
	ConsumeHeldProductInternal();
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
		const EProductEffectType Type = ProductItem->ProductData.EffectType;
		const float Duration = FMath::Max(0.1f, ProductItem->ProductData.EffectDuration);
		const float Strength = ProductItem->ProductData.EffectStrength;

		if (Type == EProductEffectType::SpeedBoost)
		{
			ApplySpeedBoost(Strength > 0.0f ? Strength : 2.0f, Duration);
		}
		else if (Type == EProductEffectType::Shield)
		{
			ApplyShield(Duration);
		}
		else
		{
			return false;
		}
	}
	else
	{
		float Duration = 5.0f;
		float Strength = 2.0f;
		for (const FName& Tag : HeldActor->Tags)
		{
			const FString TagStr = Tag.ToString();
			if (TagStr.StartsWith(TEXT("EffectDur_")))
			{
				Duration = FMath::Max(0.1f, FCString::Atof(*TagStr.Mid(10)));
			}
			else if (TagStr.StartsWith(TEXT("EffectStr_")))
			{
				Strength = FMath::Max(0.1f, FCString::Atof(*TagStr.Mid(10)));
			}
		}

		if (HeldActor->ActorHasTag(FName("Effect_SpeedBoost")))
		{
			ApplySpeedBoost(Strength, Duration);
		}
		else if (HeldActor->ActorHasTag(FName("Effect_Shield")))
		{
			ApplyShield(Duration);
		}
		else
		{
			return false;
		}
	}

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

void AAisle_RushCharacter::ApplySpeedBoost(float Multiplier, float Duration)
{
	if (Multiplier <= 0.0f || Duration <= 0.0f)
	{
		return;
	}

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	if (BaseMaxWalkSpeed <= 0.0f)
	{
		BaseMaxWalkSpeed = MoveComp->MaxWalkSpeed;
	}

	ActiveSpeedMultiplier = Multiplier;
	MoveComp->MaxWalkSpeed = BaseMaxWalkSpeed * Multiplier;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(SpeedBoostTimerHandle, this, &AAisle_RushCharacter::EndSpeedBoost, Duration, false);
	}
}

void AAisle_RushCharacter::EndSpeedBoost()
{
	ActiveSpeedMultiplier = 1.0f;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		if (BaseMaxWalkSpeed > 0.0f)
		{
			MoveComp->MaxWalkSpeed = BaseMaxWalkSpeed;
		}
	}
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

float AAisle_RushCharacter::GetRemainingSpeedBoostTime() const
{
	if (!GetWorld())
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, GetWorld()->GetTimerManager().GetTimerRemaining(SpeedBoostTimerHandle));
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

	if (HasAuthority())
	{
		UseInventorySlotInternal(SlotIndex);
	}
	else
	{
		Server_UseInventorySlot(SlotIndex);
	}
}

void AAisle_RushCharacter::Server_UseInventorySlot_Implementation(int32 SlotIndex)
{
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
