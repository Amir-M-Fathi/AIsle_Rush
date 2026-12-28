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

	// Support comma-separated filters, e.g. "shelf-bags, shelf-end"
	TArray<FString> Filters;
	ShelfNameFilter.ParseIntoArray(Filters, TEXT(","), true);

	for (FString& Filter : Filters)
	{
		Filter.TrimStartAndEndInline();
		if (Filter.IsEmpty())
		{
			continue;
		}

		if (Actor->GetName().Contains(Filter, ESearchCase::IgnoreCase))
		{
			return true;
		}

#if WITH_EDITOR
		if (Actor->GetActorLabel().Contains(Filter, ESearchCase::IgnoreCase))
		{
			return true;
		}
#endif

		if (const UStaticMeshComponent* MeshComp = Actor->FindComponentByClass<UStaticMeshComponent>())
		{
			if (const UStaticMesh* StaticMesh = MeshComp->GetStaticMesh())
			{
				if (StaticMesh->GetName().Contains(Filter, ESearchCase::IgnoreCase))
				{
					return true;
				}
			}
		}
	}

	return false;
}

void AShelfSpawner::ClearSpawnedProducts()
{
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
	ClearSpawnedProducts();

	UWorld* World = GetWorld();
	if (!World || !ProductDataTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("AShelfSpawner: Missing World or ProductDataTable."));
		return;
	}

	struct FSpawnableRow
	{
		FName RowName = NAME_None;
		const FProductData* Data = nullptr;
	};

	TArray<FSpawnableRow> AvailableProducts;
	for (const TPair<FName, uint8*>& Pair : ProductDataTable->GetRowMap())
	{
		const FProductData* Row = reinterpret_cast<const FProductData*>(Pair.Value);
		if (Row && (Row->Mesh || Row->ItemClass) && Row->SpawnWeight > 0.0f)
		{
			AvailableProducts.Add({ Pair.Key, Row });
		}
	}

	if (AvailableProducts.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("AShelfSpawner: No valid product rows with Mesh or ItemClass and positive SpawnWeight found in DataTable."));
		return;
	}

	float TotalWeight = 0.0f;
	for (const FSpawnableRow& Entry : AvailableProducts)
	{
		TotalWeight += Entry.Data->SpawnWeight;
	}

	UClass* SpawnClass = ProductActorClass ? ProductActorClass.Get() : AProductItem::StaticClass();
	const int32 NumSlots = FMath::Max(1, SlotsPerRow);

	// Sort a copy of row heights ascending so each row's surface trace stays within its own vertical band
	TArray<float> SortedHeights = RowHeightFractions;
	SortedHeights.Sort();

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* ShelfActor = *It;
		if (!DoesActorMatchShelfFilter(ShelfActor))
		{
			continue;
		}

		TArray<UStaticMeshComponent*> ShelfMeshes;
		ShelfActor->GetComponents<UStaticMeshComponent>(ShelfMeshes);

		FVector Origin;
		FVector BoxExtent;
		ShelfActor->GetActorBounds(false, Origin, BoxExtent);

		const FVector RightAxis = ShelfActor->GetActorForwardVector();
		const FVector DepthAxis = ShelfActor->GetActorRightVector();
		const float MinZ = Origin.Z - BoxExtent.Z;
		const float FullHeight = BoxExtent.Z * 2.0f;

		for (int32 RowIdx = 0; RowIdx < SortedHeights.Num(); ++RowIdx)
		{
			const float HeightFrac = SortedHeights[RowIdx];
			const float BaseShelfZ = MinZ + (FullHeight * HeightFrac);

			// Compute safe vertical trace bounds so we never snap onto the plank above or below
			const float UpperFrac = (RowIdx + 1 < SortedHeights.Num())
				? FMath::Lerp(HeightFrac, SortedHeights[RowIdx + 1], 0.55f)
				: FMath::Max(HeightFrac + 0.15f, 1.05f);
			const float LowerFrac = (RowIdx - 1 >= 0)
				? FMath::Lerp(SortedHeights[RowIdx - 1], HeightFrac, 0.45f)
				: FMath::Max(0.0f, HeightFrac - 0.25f);
			const float TraceTopZ = MinZ + (FullHeight * UpperFrac);
			const float TraceBottomZ = MinZ + (FullHeight * LowerFrac);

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
					SlotPos.Z = BaseShelfZ + VerticalPadding;

					// Trace straight down onto the shelf mesh's complex geometry to find the exact plank top
					if (bSnapToShelfSurface && ShelfMeshes.Num() > 0)
					{
						FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ShelfSnapTrace), true, this);
						const FVector TraceStart(SlotPos.X, SlotPos.Y, TraceTopZ);
						const FVector TraceEnd(SlotPos.X, SlotPos.Y, TraceBottomZ);

						bool bFoundPlank = false;
						float BestPlankZ = -FLT_MAX;
						for (UStaticMeshComponent* ShelfMesh : ShelfMeshes)
						{
							if (!ShelfMesh || !ShelfMesh->GetStaticMesh())
							{
								continue;
							}
							FHitResult Hit;
							if (ShelfMesh->LineTraceComponent(Hit, TraceStart, TraceEnd, TraceParams))
							{
								if (Hit.ImpactNormal.Z > 0.7f && Hit.ImpactPoint.Z > BestPlankZ)
								{
									BestPlankZ = Hit.ImpactPoint.Z;
									bFoundPlank = true;
								}
							}
						}

						if (bFoundPlank)
						{
							SlotPos.Z = BestPlankZ + VerticalPadding;
						}
					}

					// Weighted random product selection
					const float PickValue = FMath::FRandRange(0.0f, TotalWeight);
					float RunningWeight = 0.0f;
					const FSpawnableRow* ChosenEntry = &AvailableProducts.Last();
					for (const FSpawnableRow& Candidate : AvailableProducts)
					{
						RunningWeight += Candidate.Data->SpawnWeight;
						if (PickValue <= RunningWeight)
						{
							ChosenEntry = &Candidate;
							break;
						}
					}
					const FProductData* ChosenData = ChosenEntry->Data;
					FProductData SpawnedData = *ChosenData;
					if (SpawnedData.ProductId.IsNone())
					{
						SpawnedData.ProductId = ChosenEntry->RowName;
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
							NewItem->ApplyProductData(SpawnedData, !bLockProductsOnShelf);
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
							if (ChosenData->EffectType == EProductEffectType::Shield)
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
