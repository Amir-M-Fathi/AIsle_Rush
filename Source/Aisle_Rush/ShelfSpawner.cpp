// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShelfSpawner.h"
#include "ProductItem.h"
#include "ProductTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AShelfSpawner::AShelfSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	ProductActorClass = AProductItem::StaticClass();
	RowHeightFractions = { 0.25f, 0.56f, 0.85f };
	SideDepthFractions = { -0.5f, 0.5f };
}

void AShelfSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (bSpawnOnBeginPlay)
	{
		RespawnAllProducts();
	}
}

bool AShelfSpawner::DoesActorMatchShelfFilter(const AActor* Actor) const
{
	if (!Actor || Actor == this || ShelfNameFilter.IsEmpty())
	{
		return false;
	}

	if (Actor->GetName().Contains(ShelfNameFilter, ESearchCase::IgnoreCase))
	{
		return true;
	}

#if WITH_EDITOR
	if (Actor->GetActorLabel().Contains(ShelfNameFilter, ESearchCase::IgnoreCase))
	{
		return true;
	}
#endif

	if (const UStaticMeshComponent* MeshComp = Actor->FindComponentByClass<UStaticMeshComponent>())
	{
		if (const UStaticMesh* StaticMesh = MeshComp->GetStaticMesh())
		{
			if (StaticMesh->GetName().Contains(ShelfNameFilter, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
	}

	return false;
}

void AShelfSpawner::ClearSpawnedProducts()
{
	if (!HasAuthority())
	{
		return;
	}

	for (AActor* Product : SpawnedProducts)
	{
		if (IsValid(Product))
		{
			Product->Destroy();
		}
	}
	SpawnedProducts.Empty();
}

TArray<AActor*> AShelfSpawner::GetSpawnedProducts() const
{
	TArray<AActor*> Result;
	for (AActor* Product : SpawnedProducts)
	{
		if (IsValid(Product))
		{
			Result.Add(Product);
		}
	}
	return Result;
}

void AShelfSpawner::RespawnAllProducts()
{
	if (!HasAuthority())
	{
		return;
	}

	ClearSpawnedProducts();

	UWorld* World = GetWorld();
	if (!World || !ProductDataTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("AShelfSpawner: Missing World or ProductDataTable."));
		return;
	}

	TArray<FProductData*> AvailableProducts;
	ProductDataTable->GetAllRows<FProductData>(TEXT("ShelfSpawner"), AvailableProducts);

	// Keep rows that have either a valid Mesh or a valid ItemClass Blueprint, and positive spawn weight
	AvailableProducts.RemoveAll([](const FProductData* Row)
	{
		return !Row || (!Row->Mesh && !Row->ItemClass) || Row->SpawnWeight <= 0.0f;
	});

	if (AvailableProducts.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("AShelfSpawner: No valid product rows with Mesh or ItemClass and positive SpawnWeight found in DataTable."));
		return;
	}

	float TotalWeight = 0.0f;
	for (const FProductData* Row : AvailableProducts)
	{
		TotalWeight += Row->SpawnWeight;
	}

	UClass* SpawnClass = ProductActorClass ? ProductActorClass.Get() : AProductItem::StaticClass();
	const int32 NumSlots = FMath::Max(1, SlotsPerRow);

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* ShelfActor = *It;
		if (!DoesActorMatchShelfFilter(ShelfActor))
		{
			continue;
		}

		FVector Origin;
		FVector BoxExtent;
		ShelfActor->GetActorBounds(false, Origin, BoxExtent);

		const FVector RightAxis = ShelfActor->GetActorForwardVector();
		const FVector DepthAxis = ShelfActor->GetActorRightVector();
		const float MinZ = Origin.Z - BoxExtent.Z;
		const float FullHeight = BoxExtent.Z * 2.0f;

		for (float HeightFrac : RowHeightFractions)
		{
			const float ShelfZ = MinZ + (FullHeight * HeightFrac) + VerticalPadding;

			for (float DepthFrac : SideDepthFractions)
			{
				const float DepthOffset = BoxExtent.Y * DepthFrac;

				for (int32 SlotIdx = 0; SlotIdx < NumSlots; ++SlotIdx)
				{
					if (FMath::FRand() > SlotFillChance)
					{
						continue;
					}

					const float Alpha = (NumSlots == 1) ? 0.5f : static_cast<float>(SlotIdx) / static_cast<float>(NumSlots - 1);
					const float SideSpan = BoxExtent.X * 0.68f;
					const float LateralOffset = FMath::Lerp(-SideSpan, SideSpan, Alpha);

					FVector SlotPos = Origin;
					SlotPos += RightAxis * LateralOffset;
					SlotPos += DepthAxis * DepthOffset;
					SlotPos.Z = ShelfZ;

					// Weighted random product selection
					const float PickValue = FMath::FRandRange(0.0f, TotalWeight);
					float RunningWeight = 0.0f;
					const FProductData* ChosenData = AvailableProducts.Last();
					for (const FProductData* Candidate : AvailableProducts)
					{
						RunningWeight += Candidate->SpawnWeight;
						if (PickValue <= RunningWeight)
						{
							ChosenData = Candidate;
							break;
						}
					}

					// Compensate for product meshes whose pivot is offset from their bottom center
					if (ChosenData->Mesh)
					{
						const FBoxSphereBounds MeshBounds = ChosenData->Mesh->GetBounds();
						const FVector ScaledOrigin = MeshBounds.Origin * ChosenData->MeshScale;
						const float ScaledHalfHeight = MeshBounds.BoxExtent.Z * ChosenData->MeshScale.Z;
						const float BottomZOffset = ScaledOrigin.Z - ScaledHalfHeight;
						SlotPos.Z -= BottomZOffset;
					}

					const FRotator SpawnRot(0.0f, ShelfActor->GetActorRotation().Yaw + FMath::RandRange(-10.0f, 10.0f), 0.0f);

					FActorSpawnParameters SpawnParams;
					SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

					UClass* RowSpawnClass = ChosenData->ItemClass ? ChosenData->ItemClass.Get() : SpawnClass;
					AActor* NewActor = World->SpawnActor<AActor>(RowSpawnClass, SlotPos, SpawnRot, SpawnParams);
					if (NewActor)
					{
						if (AProductItem* NewItem = Cast<AProductItem>(NewActor))
						{
							NewItem->ApplyProductData(*ChosenData, !bLockProductsOnShelf);
						}
						else if (UStaticMeshComponent* MeshComp = NewActor->FindComponentByClass<UStaticMeshComponent>())
						{
							if (ChosenData->Mesh)
							{
								MeshComp->SetStaticMesh(ChosenData->Mesh);
							}
							if (bLockProductsOnShelf)
							{
								MeshComp->SetSimulatePhysics(false);
							}

							// Tag non-AProductItem actors (e.g. BP_GrabbableObject) so Consume / Effects work on them too
							if (ChosenData->EffectType == EProductEffectType::SpeedBoost)
							{
								NewActor->Tags.AddUnique(FName("Effect_SpeedBoost"));
								NewActor->Tags.AddUnique(FName(*FString::Printf(TEXT("EffectDur_%.2f"), ChosenData->EffectDuration)));
								NewActor->Tags.AddUnique(FName(*FString::Printf(TEXT("EffectStr_%.2f"), ChosenData->EffectStrength)));
							}
							else if (ChosenData->EffectType == EProductEffectType::Shield)
							{
								NewActor->Tags.AddUnique(FName("Effect_Shield"));
								NewActor->Tags.AddUnique(FName(*FString::Printf(TEXT("EffectDur_%.2f"), ChosenData->EffectDuration)));
							}
						}
						SpawnedProducts.Add(NewActor);
					}
				}
			}
		}
	}

	UE_LOG(LogTemp, Log, TEXT("AShelfSpawner: Spawned %d products."), SpawnedProducts.Num());
}
