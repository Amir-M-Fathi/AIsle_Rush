// Copyright Epic Games, Inc. All Rights Reserved.

#include "AisleCheckoutZone.h"
#include "CartScoreTrackerComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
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

	Tags.AddUnique(FName("CheckoutZone"));
	UpdateZoneVisuals();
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
