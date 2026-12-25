// Copyright Epic Games, Inc. All Rights Reserved.

#include "AisleCheckoutZone.h"
#include "Aisle_RushGameMode.h"
#include "Aisle_RushGameState.h"
#include "CartScoreTrackerComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AAisleCheckoutZone::AAisleCheckoutZone()
{
	PrimaryActorTick.bCanEverTick = false;

	ZoneSphere = CreateDefaultSubobject<USphereComponent>(TEXT("ZoneSphere"));
	RootComponent = ZoneSphere;
	ZoneSphere->SetSphereRadius(ZoneRadius);
	ZoneSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ZoneSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	ZoneSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	ZoneSphere->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	ZoneSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	CircleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CircleMesh"));
	CircleMesh->SetupAttachment(RootComponent);
	CircleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CircleMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderAsset.Succeeded())
	{
		CircleMesh->SetStaticMesh(CylinderAsset.Object);
	}

	const float XYScale = ZoneRadius / 50.0f;
	CircleMesh->SetRelativeScale3D(FVector(XYScale, XYScale, 0.03f));
	CircleMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 1.5f));

	Tags.AddUnique(FName("CheckoutZone"));
}

void AAisleCheckoutZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateZoneVisuals();
}

void AAisleCheckoutZone::BeginPlay()
{
	Super::BeginPlay();
	UpdateZoneVisuals();

	if (ZoneSphere)
	{
		ZoneSphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &AAisleCheckoutZone::OnZoneBeginOverlap);
	}

	if (bCheckContinuously && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(CheckoutCheckTimerHandle, this, &AAisleCheckoutZone::CheckCartsInZone, 0.15f, true);
	}
}

void AAisleCheckoutZone::OnZoneBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!IsValid(OtherActor))
	{
		return;
	}

	if (OtherActor->FindComponentByClass<UCartScoreTrackerComponent>())
	{
		EvaluateCartActor(OtherActor);
	}
}

void AAisleCheckoutZone::CheckCartsInZone()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const AAisle_RushGameState* GS = World->GetGameState<AAisle_RushGameState>();
	if (!GS || GS->MatchPhase != EAisleMatchPhase::InProgress)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Candidate = *It;
		if (IsValid(Candidate) && Candidate->FindComponentByClass<UCartScoreTrackerComponent>())
		{
			if (IsCartInsideZone(Candidate))
			{
				EvaluateCartActor(Candidate);
				if (GS->MatchPhase == EAisleMatchPhase::Finished)
				{
					return;
				}
			}
		}
	}
}

void AAisleCheckoutZone::EvaluateCartActor(AActor* CartActor)
{
	UWorld* World = GetWorld();
	if (!World || !IsValid(CartActor))
	{
		return;
	}

	AAisle_RushGameMode* GM = World->GetAuthGameMode<AAisle_RushGameMode>();
	AAisle_RushGameState* GS = World->GetGameState<AAisle_RushGameState>();
	UCartScoreTrackerComponent* Tracker = CartActor->FindComponentByClass<UCartScoreTrackerComponent>();
	if (!GM || !GS || !Tracker || GS->MatchPhase != EAisleMatchPhase::InProgress)
	{
		return;
	}

	AActor* OwnerActor = Tracker->OwnerPlayer.Get();
	const bool bSuccess = GM->TryCheckoutCart(CartActor, OwnerActor);
	const float CurrentPrice = Tracker->CurrentTotalPrice;
	const float Target = GM->TargetPrice;

	if (bSuccess)
	{
		OnCheckoutAttempted.Broadcast(OwnerActor, CurrentPrice, Target, true);
		return;
	}

	// Throttle failure notifications so Blueprints/UI aren't spammed every 0.15s while parked
	const float Now = World->GetTimeSeconds();
	const float* LastTime = LastRejectBroadcastTime.Find(CartActor);
	if (!LastTime || (Now - *LastTime) >= 1.5f)
	{
		LastRejectBroadcastTime.Add(CartActor, Now);
		OnCheckoutAttempted.Broadcast(OwnerActor, CurrentPrice, Target, false);
	}
}

void AAisleCheckoutZone::UpdateZoneVisuals()
{
	if (ZoneSphere)
	{
		ZoneSphere->SetSphereRadius(ZoneRadius);
	}

	if (CircleMesh)
	{
		// BasicShapes/Cylinder has radius 50cm and height 100cm
		const float XYScale = ZoneRadius / 50.0f;
		CircleMesh->SetRelativeScale3D(FVector(XYScale, XYScale, 0.03f));
		CircleMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 1.5f));

		// Never create a dynamic material instance on a CDO/archetype — that causes
		// "Illegal reference to private object ... EditorOnlyData" when saving a Blueprint or Level.
		if (!IsTemplate() && GetWorld() && !GetWorld()->IsPreviewWorld())
		{
			if (!DynamicMaterial && CircleMesh->GetMaterial(0))
			{
				DynamicMaterial = CircleMesh->CreateAndSetMaterialInstanceDynamic(0);
			}
			if (DynamicMaterial)
			{
				DynamicMaterial->SetVectorParameterValue(TEXT("Color"), ZoneColor);
				DynamicMaterial->SetVectorParameterValue(TEXT("BaseColor"), ZoneColor);
			}
		}
	}
}

bool AAisleCheckoutZone::IsCartInsideZone(const AActor* CartActor) const
{
	if (!CartActor)
	{
		return false;
	}

	const float Dist2D = FVector::Dist2D(GetActorLocation(), CartActor->GetActorLocation());
	return Dist2D <= ZoneRadius;
}

bool AAisleCheckoutZone::IsPlayerCartInsideZone(const AActor* PlayerPawn) const
{
	if (!PlayerPawn || !GetWorld())
	{
		return false;
	}

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (const UCartScoreTrackerComponent* Tracker = It->FindComponentByClass<UCartScoreTrackerComponent>())
		{
			if (Tracker->OwnerPlayer.Get() == PlayerPawn)
			{
				return IsCartInsideZone(*It);
			}
		}
	}

	return false;
}
