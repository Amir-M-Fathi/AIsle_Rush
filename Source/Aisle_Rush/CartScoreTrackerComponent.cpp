// Copyright Epic Games, Inc. All Rights Reserved.

#include "CartScoreTrackerComponent.h"
#include "Aisle_RushGameState.h"
#include "ProductItem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UCartScoreTrackerComponent::UCartScoreTrackerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<USoundBase> BeepFinder(TEXT("/Game/MyStuff/Audio/SFX_CartBeep.SFX_CartBeep"));
	if (BeepFinder.Succeeded())
	{
		ItemAddedSound = BeepFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		SparkleMesh = SphereFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SparkleMatFinder(TEXT("/Game/MyStuff/Material/M_CartSparkle.M_CartSparkle"));
	if (SparkleMatFinder.Succeeded())
	{
		SparkleMaterial = SparkleMatFinder.Object;
	}
}

void UCartScoreTrackerComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		Owner->Tags.AddUnique(FName("ShoppingCart"));
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(ScanTimerHandle, this, &UCartScoreTrackerComponent::RefreshCartScore, 0.05f, true);
	}
}

void UCartScoreTrackerComponent::SetCartOwner(AActor* NewOwner, const FString& DisplayName)
{
	OwnerPlayer = NewOwner;
	OwnerDisplayName = DisplayName.IsEmpty() ? TEXT("Player") : DisplayName;
	RefreshCartScore();
}

bool UCartScoreTrackerComponent::CanActorMoveCart(const AActor* PlayerActor) const
{
	if (!PlayerActor)
	{
		return false;
	}
	if (!OwnerPlayer.IsValid())
	{
		return true;
	}
	return OwnerPlayer.Get() == PlayerActor;
}

bool UCartScoreTrackerComponent::CanPlayerPushCart(const AActor* CartActor, const AActor* PlayerActor)
{
	if (!CartActor || !PlayerActor)
	{
		return false;
	}

	if (const UCartScoreTrackerComponent* Tracker = CartActor->FindComponentByClass<UCartScoreTrackerComponent>())
	{
		return Tracker->CanActorMoveCart(PlayerActor);
	}

	return true;
}

bool UCartScoreTrackerComponent::IsLocationInsideBasket(const FVector& WorldLocation) const
{
	const AActor* CartActor = GetOwner();
	if (!CartActor)
	{
		return false;
	}

	// Find the cart's BasketZone box so InteractTrigger / overhead widgets never inflate the capture volume
	const UBoxComponent* BasketZone = nullptr;
	TArray<UBoxComponent*> BoxComponents;
	CartActor->GetComponents<UBoxComponent>(BoxComponents);
	for (const UBoxComponent* Box : BoxComponents)
	{
		if (Box && Box->GetFName() == FName("BasketZone"))
		{
			BasketZone = Box;
			break;
		}
	}

	if (BasketZone)
	{
		const FVector LocalPos = BasketZone->GetComponentTransform().InverseTransformPosition(WorldLocation);
		const FVector HalfExtent = BasketZone->GetUnscaledBoxExtent();
		return FMath::Abs(LocalPos.X) <= HalfExtent.X &&
			FMath::Abs(LocalPos.Y) <= HalfExtent.Y &&
			FMath::Abs(LocalPos.Z) <= HalfExtent.Z;
	}

	// Fallback only if no BasketZone exists: use the cart's primary mesh bounds instead of full actor bounds
	FBox FallbackBox(ForceInit);
	if (const UStaticMeshComponent* CartMesh = Cast<UStaticMeshComponent>(CartActor->GetRootComponent()))
	{
		FallbackBox = CartMesh->Bounds.GetBox().ExpandBy(BoxPadding);
	}
	else
	{
		FVector Origin;
		FVector Extent;
		CartActor->GetActorBounds(true, Origin, Extent);
		FallbackBox = FBox::BuildAABB(Origin, Extent + FVector(BoxPadding, BoxPadding, BoxPadding));
	}
	return FallbackBox.IsInsideOrOn(WorldLocation);
}

void UCartScoreTrackerComponent::CaptureItemsBeforeSnap()
{
	ItemsBeforeSnap.Empty();

	AActor* CartActor = GetOwner();
	UWorld* World = GetWorld();
	if (!CartActor || !World)
	{
		return;
	}

	PreSnapCartTransform = CartActor->GetActorTransform();

	for (TActorIterator<AProductItem> It(World); It; ++It)
	{
		AProductItem* Item = *It;
		if (!IsValid(Item) || Item->IsHidden() || Item->GetAttachParentActor() != nullptr)
		{
			continue;
		}

		if (IsLocationInsideBasket(Item->GetActorLocation()))
		{
			ItemsBeforeSnap.Add(Item);
		}
	}
}

void UCartScoreTrackerComponent::MoveCapturedItemsAfterSnap()
{
	AActor* CartActor = GetOwner();
	if (!CartActor || ItemsBeforeSnap.Num() == 0)
	{
		ItemsBeforeSnap.Empty();
		return;
	}

	const FTransform NewCartTransform = CartActor->GetActorTransform();

	for (const TWeakObjectPtr<AProductItem>& Entry : ItemsBeforeSnap)
	{
		AProductItem* Item = Entry.Get();
		if (!IsValid(Item) || Item->GetAttachParentActor() != nullptr)
		{
			continue;
		}

		const FTransform RelativeTransform = Item->GetActorTransform().GetRelativeTransform(PreSnapCartTransform);
		const FTransform TargetTransform = RelativeTransform * NewCartTransform;

		Item->SetActorTransform(TargetTransform, false, nullptr, ETeleportType::TeleportPhysics);

		if (UStaticMeshComponent* ItemMesh = Item->GetStaticMeshComponent())
		{
			if (ItemMesh->IsSimulatingPhysics())
			{
				ItemMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
				ItemMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			}
		}
	}

	ItemsBeforeSnap.Empty();
}

void UCartScoreTrackerComponent::RefreshCartScore()
{
	AActor* CartActor = GetOwner();
	UWorld* World = GetWorld();
	if (!CartActor || !World)
	{
		return;
	}

	// Keep items completely loose (physics on, never attached). Just count whichever items are currently inside BasketZone.
	AttachedCartItems.Empty();
	TSet<TWeakObjectPtr<AProductItem>> NewCartSet;
	TArray<AProductItem*> NewlyAddedItems;
	float NewTotalPrice = 0.0f;
	int32 NewItemCount = 0;

	for (TActorIterator<AProductItem> It(World); It; ++It)
	{
		AProductItem* Item = *It;
		if (!IsValid(Item) || Item->IsHidden())
		{
			continue;
		}

		// Skip items currently being carried by a player
		if (Item->GetAttachParentActor() != nullptr)
		{
			continue;
		}

		if (IsLocationInsideBasket(Item->GetActorLocation()))
		{
			AttachedCartItems.Add(Item);
			NewCartSet.Add(Item);
			if (bHasCompletedInitialScan && !KnownCartItems.Contains(Item))
			{
				NewlyAddedItems.Add(Item);
			}
			NewTotalPrice += Item->GetPrice();
			++NewItemCount;
		}
	}

	KnownCartItems = MoveTemp(NewCartSet);
	bHasCompletedInitialScan = true;

	const bool bChanged = !FMath::IsNearlyEqual(CurrentTotalPrice, NewTotalPrice) || (CurrentItemCount != NewItemCount);
	CurrentTotalPrice = NewTotalPrice;
	CurrentItemCount = NewItemCount;

	if (AAisle_RushGameState* GS = World->GetGameState<AAisle_RushGameState>())
	{
		if (OwnerPlayer.IsValid())
		{
			GS->SetCompetitorScore(OwnerPlayer.Get(), CurrentTotalPrice, CurrentItemCount);
		}
	}

	if (bEnableItemAddedFX && NewlyAddedItems.Num() > 0)
	{
		const float Now = World->GetTimeSeconds();
		for (AProductItem* AddedItem : NewlyAddedItems)
		{
			if (!IsValid(AddedItem))
			{
				continue;
			}
			const float* LastTime = ItemLastFXTime.Find(AddedItem);
			if (LastTime && (Now - *LastTime) < ItemFXCooldown)
			{
				continue;
			}
			ItemLastFXTime.Add(AddedItem, Now);
			PlayItemAddedFX(AddedItem->GetActorLocation() + FVector(0.0f, 0.0f, 18.0f));
		}
	}

	if (bChanged)
	{
		OnCartScoreUpdated.Broadcast(CurrentTotalPrice, CurrentItemCount);
	}
}

void UCartScoreTrackerComponent::PlayItemAddedFX(const FVector& WorldLocation)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (ItemAddedSound)
	{
		const float PitchJitter = FMath::FRandRange(0.96f, 1.07f);
		UGameplayStatics::PlaySoundAtLocation(World, ItemAddedSound, WorldLocation, ItemAddedVolume, PitchJitter);
	}

	if (!bEnableSparkleBurst || !SparkleMesh)
	{
		return;
	}

	constexpr int32 SparkleCount = 8;
	for (int32 i = 0; i < SparkleCount; ++i)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* SparkleActor = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), WorldLocation, FRotator::ZeroRotator, Params);
		if (!SparkleActor)
		{
			continue;
		}

		UStaticMeshComponent* SM = SparkleActor->GetStaticMeshComponent();
		if (SM)
		{
			SM->SetMobility(EComponentMobility::Movable);
			SM->SetStaticMesh(SparkleMesh);
			if (SparkleMaterial)
			{
				SM->SetMaterial(0, SparkleMaterial);
			}
			SM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SM->SetCastShadow(false);
		}

		const float Angle = (2.0f * PI * i) / SparkleCount + FMath::FRandRange(-0.25f, 0.25f);
		const float HorizSpeed = FMath::FRandRange(70.0f, 125.0f);
		const float UpSpeed = FMath::FRandRange(110.0f, 190.0f);

		FActiveSparkle Sparkle;
		Sparkle.Actor = SparkleActor;
		Sparkle.Velocity = FVector(FMath::Cos(Angle) * HorizSpeed, FMath::Sin(Angle) * HorizSpeed, UpSpeed);
		Sparkle.Lifetime = FMath::FRandRange(0.32f, 0.48f);
		Sparkle.StartScale = FMath::FRandRange(0.11f, 0.17f);
		SparkleActor->SetActorScale3D(FVector(Sparkle.StartScale));
		ActiveSparkles.Add(Sparkle);
	}

	if (!World->GetTimerManager().IsTimerActive(SparkleTickTimerHandle))
	{
		World->GetTimerManager().SetTimer(SparkleTickTimerHandle, this, &UCartScoreTrackerComponent::TickActiveSparkles, 0.016f, true);
	}
}

void UCartScoreTrackerComponent::TickActiveSparkles()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		ActiveSparkles.Empty();
		return;
	}

	constexpr float Dt = 0.016f;
	for (int32 i = ActiveSparkles.Num() - 1; i >= 0; --i)
	{
		FActiveSparkle& S = ActiveSparkles[i];
		S.Age += Dt;

		AStaticMeshActor* Actor = S.Actor.Get();
		if (!IsValid(Actor) || S.Age >= S.Lifetime)
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
			ActiveSparkles.RemoveAtSwap(i);
			continue;
		}

		S.Velocity.Z -= 260.0f * Dt;
		Actor->AddActorWorldOffset(S.Velocity * Dt, false);

		const float Alpha = S.Age / S.Lifetime;
		const float Scale = S.StartScale * (1.0f - Alpha * Alpha);
		Actor->SetActorScale3D(FVector(FMath::Max(0.01f, Scale)));
	}

	if (ActiveSparkles.Num() == 0)
	{
		World->GetTimerManager().ClearTimer(SparkleTickTimerHandle);
	}
}
