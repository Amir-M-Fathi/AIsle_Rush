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
#include "TimerManager.h"
#include "GrabComponent.h"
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

	// Create the Grab Component
	GrabComponent = CreateDefaultSubobject<UGrabComponent>(TEXT("Grab Component"));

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
	if (bIsStunned)
	{
		return;
	}

	if (GrabComponent && GrabComponent->IsHoldingObject())
	{
		GrabComponent->ThrowObject(ThrowStrength);
	}
}

void AAisle_RushCharacter::ApplyStun(float Duration)
{
	if (Duration <= 0.0f)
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

	MoveComp->MaxWalkSpeed = BaseMaxWalkSpeed * Multiplier;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(SpeedBoostTimerHandle, this, &AAisle_RushCharacter::EndSpeedBoost, Duration, false);
	}
}

void AAisle_RushCharacter::EndSpeedBoost()
{
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		if (BaseMaxWalkSpeed > 0.0f)
		{
			MoveComp->MaxWalkSpeed = BaseMaxWalkSpeed;
		}
	}
}

void AAisle_RushCharacter::ApplyKnockback(FVector Impulse)
{
	LaunchCharacter(Impulse, true, true);
}
