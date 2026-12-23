// Copyright Epic Games, Inc. All Rights Reserved.

#include "ProductItem.h"
#include "Aisle_RushCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

AProductItem::AProductItem()
{
	PrimaryActorTick.bCanEverTick = false;

	UStaticMeshComponent* MeshComp = GetStaticMeshComponent();
	if (MeshComp)
	{
		MeshComp->SetMobility(EComponentMobility::Movable);
		MeshComp->SetCollisionProfileName(TEXT("PhysicsActor"));
		MeshComp->SetGenerateOverlapEvents(true);
		MeshComp->SetNotifyRigidBodyCollision(true);
		MeshComp->SetSimulatePhysics(true);
		MeshComp->SetLinearDamping(1.5f);
		MeshComp->SetAngularDamping(2.5f);
	}

	Tags.AddUnique(FName("Grabbable"));
}

void AProductItem::BeginPlay()
{
	Super::BeginPlay();

	if (UStaticMeshComponent* MeshComp = GetStaticMeshComponent())
	{
		MeshComp->SetNotifyRigidBodyCollision(true);
		MeshComp->OnComponentHit.AddUniqueDynamic(this, &AProductItem::HandleProductHit);
	}

	if (ProductData.Mesh)
	{
		ApplyProductData(ProductData);
	}
}

void AProductItem::ApplyProductData(const FProductData& NewData)
{
	ProductData = NewData;

	UStaticMeshComponent* MeshComp = GetStaticMeshComponent();
	if (!MeshComp)
	{
		return;
	}

	if (ProductData.Mesh)
	{
		MeshComp->SetStaticMesh(ProductData.Mesh);
	}

	SetActorScale3D(ProductData.MeshScale);

	MeshComp->SetMobility(EComponentMobility::Movable);
	MeshComp->SetCollisionProfileName(TEXT("PhysicsActor"));
	MeshComp->SetGenerateOverlapEvents(true);
	MeshComp->SetNotifyRigidBodyCollision(true);
	MeshComp->SetSimulatePhysics(true);
	MeshComp->SetMassOverrideInKg(NAME_None, ProductData.MassInKg, true);
	MeshComp->SetLinearDamping(1.5f);
	MeshComp->SetAngularDamping(2.5f);

	Tags.AddUnique(FName("Grabbable"));
}

void AProductItem::HandleProductHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!OtherActor || ProductData.EffectType == EProductEffectType::None)
	{
		return;
	}

	AAisle_RushCharacter* HitCharacter = Cast<AAisle_RushCharacter>(OtherActor);
	if (!HitCharacter)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float CurrentTime = World->GetTimeSeconds();
	if (CurrentTime - LastEffectTime < EffectCooldown)
	{
		return;
	}

	const float ImpulseMagnitude = NormalImpulse.Size();
	const float ImpactSpeed = GetVelocity().Size();
	if (ImpulseMagnitude < ProductData.HitImpulseThreshold && ImpactSpeed < ProductData.HitImpulseThreshold)
	{
		return;
	}

	LastEffectTime = CurrentTime;
	OnProductHitPlayer(HitCharacter, ImpulseMagnitude);
}

void AProductItem::OnProductHitPlayer_Implementation(AActor* HitPlayer, float ImpulseMagnitude)
{
	AAisle_RushCharacter* HitCharacter = Cast<AAisle_RushCharacter>(HitPlayer);
	if (!HitCharacter)
	{
		return;
	}

	switch (ProductData.EffectType)
	{
	case EProductEffectType::Stun:
		HitCharacter->ApplyStun(ProductData.EffectDuration);
		break;

	case EProductEffectType::SpeedBoost:
		HitCharacter->ApplySpeedBoost(ProductData.EffectStrength, ProductData.EffectDuration);
		break;

	case EProductEffectType::Knockback:
		{
			FVector Dir = HitCharacter->GetActorLocation() - GetActorLocation();
			Dir.Z = 0.3f;
			Dir.Normalize();
			HitCharacter->ApplyKnockback(Dir * ProductData.EffectStrength);
		}
		break;

	default:
		break;
	}
}
