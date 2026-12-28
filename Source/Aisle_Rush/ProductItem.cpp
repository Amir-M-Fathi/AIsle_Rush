// Copyright Epic Games, Inc. All Rights Reserved.

#include "ProductItem.h"
#include "Aisle_RushCharacter.h"
#include "Aisle_RushHUD.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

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
		UStaticMeshComponent* MeshComp = GetStaticMeshComponent();
		const bool bWasSimulating = MeshComp ? MeshComp->IsSimulatingPhysics() : true;
		ApplyProductData(ProductData, bWasSimulating);
	}
}

void AProductItem::ApplyProductData(const FProductData& NewData, bool bSimulatePhysics)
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
	MeshComp->SetSimulatePhysics(bSimulatePhysics);
	MeshComp->SetMassOverrideInKg(NAME_None, ProductData.MassInKg, true);
	MeshComp->SetLinearDamping(1.5f);
	MeshComp->SetAngularDamping(2.5f);

	Tags.AddUnique(FName("Grabbable"));
}

void AProductItem::MarkAsThrown(AActor* InThrower, float MaxActiveDuration, float ChargeRatio)
{
	bWasThrown = true;
	ThrowerActor = InThrower;
	ThrownChargeRatio = FMath::Clamp(ChargeRatio, 0.0f, 1.0f);
	if (UWorld* World = GetWorld())
	{
		ThrowExpireTime = World->GetTimeSeconds() + FMath::Max(0.1f, MaxActiveDuration);
	}
}

void AProductItem::ClearThrownState()
{
	bWasThrown = false;
	ThrowerActor = nullptr;
	ThrowExpireTime = 0.0f;
	ThrownChargeRatio = 0.0f;
}

void AProductItem::HandleProductHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!OtherActor || ProductData.EffectType == EProductEffectType::None)
	{
		return;
	}

	// Only trigger when actively thrown by a player
	if (!bWasThrown)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float CurrentTime = World->GetTimeSeconds();
	if (CurrentTime > ThrowExpireTime)
	{
		ClearThrownState();
		return;
	}

	const float ImpulseMagnitude = NormalImpulse.Size();
	const float ImpactSpeed = GetVelocity().Size();

	AAisle_RushCharacter* HitCharacter = Cast<AAisle_RushCharacter>(OtherActor);
	if (!HitCharacter)
	{
		// Disarm once the thrown object slows down on the ground/wall
		if (ImpactSpeed < ProductData.HitImpulseThreshold * 0.5f)
		{
			ClearThrownState();
		}
		return;
	}

	// Never affect the player who threw this item
	if (ThrowerActor.IsValid() && HitCharacter == ThrowerActor.Get())
	{
		return;
	}

	if (CurrentTime - LastEffectTime < EffectCooldown)
	{
		return;
	}

	if (ImpulseMagnitude < ProductData.HitImpulseThreshold && ImpactSpeed < ProductData.HitImpulseThreshold)
	{
		return;
	}

	LastEffectTime = CurrentTime;
	bWasThrown = false;
	OnProductHitPlayer(HitCharacter, ImpulseMagnitude);
	ClearThrownState();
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
		{
			// Longer right-click charge = longer stun, scaled by DataTable multiplier and capped at MaxStunDuration
			const float ChargeMultiplier = FMath::Lerp(1.0f, FMath::Max(1.0f, ProductData.MaxChargeDurationMultiplier), ThrownChargeRatio);
			const float RawDuration = ProductData.EffectDuration * ChargeMultiplier;
			const float FinalDuration = FMath::Min(RawDuration, FMath::Max(0.1f, ProductData.MaxStunDuration));
			const bool bTargetHasShield = HitCharacter->HasShield();
			HitCharacter->ApplyStun(FinalDuration);
			if (!bTargetHasShield)
			{
				if (APawn* ThrowerPawn = Cast<APawn>(ThrowerActor.Get()))
				{
					if (APlayerController* ThrowerPC = Cast<APlayerController>(ThrowerPawn->GetController()))
					{
						if (AAisle_RushHUD* ThrowerHUD = Cast<AAisle_RushHUD>(ThrowerPC->GetHUD()))
						{
							ThrowerHUD->TriggerStunHitmarker();
						}
					}
				}
			}
			Destroy();
		}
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
