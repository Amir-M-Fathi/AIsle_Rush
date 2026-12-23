// Copyright Epic Games, Inc. All Rights Reserved.

#include "ProductItem.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"

AProductItem::AProductItem()
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(60.0f);
	SetMinNetUpdateFrequency(10.0f);

	UStaticMeshComponent* MeshComp = GetStaticMeshComponent();
	if (MeshComp)
	{
		MeshComp->SetMobility(EComponentMobility::Movable);
		MeshComp->SetCollisionProfileName(TEXT("PhysicsActor"));
		MeshComp->SetGenerateOverlapEvents(true);
		MeshComp->SetSimulatePhysics(true);
		MeshComp->SetLinearDamping(1.5f);
		MeshComp->SetAngularDamping(2.5f);
	}

	Tags.AddUnique(FName("Grabbable"));
}

void AProductItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AProductItem, ProductData);
}

void AProductItem::OnRep_ProductData()
{
	ApplyProductData(ProductData);
}

void AProductItem::BeginPlay()
{
	Super::BeginPlay();

	if (ProductData.Mesh)
	{
		ApplyProductData(ProductData);
	}
	else if (UStaticMeshComponent* MeshComp = GetStaticMeshComponent())
	{
		MeshComp->SetSimulatePhysics(HasAuthority());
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
	// Run physics simulation authoritatively on the server; clients follow replicated movement cleanly.
	MeshComp->SetSimulatePhysics(HasAuthority());
	MeshComp->SetMassOverrideInKg(NAME_None, ProductData.MassInKg, true);
	MeshComp->SetLinearDamping(1.5f);
	MeshComp->SetAngularDamping(2.5f);

	Tags.AddUnique(FName("Grabbable"));
}
