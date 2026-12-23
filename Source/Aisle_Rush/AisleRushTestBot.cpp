// Copyright Epic Games, Inc. All Rights Reserved.

#include "AisleRushTestBot.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

AAisleRushTestBot::AAisleRushTestBot()
{
	PrimaryActorTick.bCanEverTick = true;

	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Use smooth rotation toward movement direction
	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->RotationRate = FRotator(0.0f, 360.0f, 0.0f);
		MoveComp->MaxWalkSpeed = BotWalkSpeed;
	}

	// Ensure the world-space mesh is visible to all players
	if (USkeletalMeshComponent* WorldMesh = GetMesh())
	{
		WorldMesh->SetOwnerNoSee(false);
	}

	// Make capsule outline visible in Play mode when no skeletal mesh is assigned
	if (UCapsuleComponent* Cap = GetCapsuleComponent())
	{
		Cap->SetHiddenInGame(false);
		Cap->ShapeColor = FColor::Cyan;
	}

	// Floating status text above the bot so Stun / SpeedBoost / Knockback are easy to verify
	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("BotStatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.0f, 0.0f, 115.0f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetVerticalAlignment(EVRTA_TextCenter);
	StatusText->SetWorldSize(22.0f);
	StatusText->SetTextRenderColor(FColor::White);
	StatusText->SetText(FText::FromString(TEXT("BOT")));
}

void AAisleRushTestBot::BeginPlay()
{
	Super::BeginPlay();

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = BotWalkSpeed;
		InitialWalkSpeed = BotWalkSpeed;
		BaseMaxWalkSpeed = BotWalkSpeed;
	}

	ResetPatrolOrigin();
	UpdateStatusText();
}

void AAisleRushTestBot::ResetPatrolOrigin()
{
	PatrolOrigin = GetActorLocation();
	LastCheckLocation = PatrolOrigin;
	StuckTimer = 0.0f;
	NormalizedPatrolDir = PatrolDirection.GetSafeNormal2D();
	if (NormalizedPatrolDir.IsNearlyZero())
	{
		NormalizedPatrolDir = GetActorForwardVector().GetSafeNormal2D();
	}
	if (NormalizedPatrolDir.IsNearlyZero())
	{
		NormalizedPatrolDir = FVector::ForwardVector;
	}
}

void AAisleRushTestBot::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bEnablePatrol && !IsStunned())
	{
		// Only walk on server/standalone so replicated movement stays clean in multiplayer
		if (HasAuthority())
		{
			const FVector CurrentLoc = GetActorLocation();
			const FVector Offset = CurrentLoc - PatrolOrigin;
			const float ProjectedDist = FVector::DotProduct(Offset, NormalizedPatrolDir);

			if (CurrentDirSign > 0.0f && ProjectedDist >= PatrolDistance)
			{
				CurrentDirSign = -1.0f;
				StuckTimer = 0.0f;
				LastCheckLocation = CurrentLoc;
			}
			else if (CurrentDirSign < 0.0f && ProjectedDist <= -PatrolDistance)
			{
				CurrentDirSign = 1.0f;
				StuckTimer = 0.0f;
				LastCheckLocation = CurrentLoc;
			}
			else
			{
				// Auto-reverse if blocked by a shelf or wall in a tight aisle
				StuckTimer += DeltaTime;
				if (StuckTimer >= 0.35f)
				{
					const float MovedDist = FVector::Dist2D(CurrentLoc, LastCheckLocation);
					if (MovedDist < 12.0f)
					{
						CurrentDirSign *= -1.0f;
					}
					StuckTimer = 0.0f;
					LastCheckLocation = CurrentLoc;
				}
			}

			AddMovementInput(NormalizedPatrolDir * CurrentDirSign, 1.0f);
		}
	}

	UpdateStatusText();
}

void AAisleRushTestBot::UpdateStatusText()
{
	if (!StatusText)
	{
		return;
	}

	const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	const float CurrentSpeed = MoveComp ? MoveComp->MaxWalkSpeed : 0.0f;

	if (IsStunned())
	{
		StatusText->SetTextRenderColor(FColor::Red);
		StatusText->SetText(FText::FromString(TEXT("[BOT] STUNNED!")));
	}
	else if (CurrentSpeed > InitialWalkSpeed + 1.0f)
	{
		StatusText->SetTextRenderColor(FColor::Green);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[BOT] SPEED BOOST! (%.0f)"), CurrentSpeed)));
	}
	else
	{
		StatusText->SetTextRenderColor(FColor::Cyan);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[BOT] WALKING (%.0f)"), CurrentSpeed)));
	}

	// Billboard status text toward the local player's camera
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			FVector CamLoc;
			FRotator CamRot;
			PC->GetPlayerViewPoint(CamLoc, CamRot);
			const FVector ToCam = CamLoc - StatusText->GetComponentLocation();
			if (!ToCam.IsNearlyZero())
			{
				FRotator LookRot = ToCam.Rotation();
				LookRot.Pitch = 0.0f;
				LookRot.Roll = 0.0f;
				StatusText->SetWorldRotation(LookRot);
			}
		}
	}
}
