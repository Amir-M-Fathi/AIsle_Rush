// Copyright Epic Games, Inc. All Rights Reserved.

#include "AisleShoppingCart.h"
#include "Aisle_RushGameMode.h"
#include "Aisle_RushGameState.h"
#include "ProductItem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

AAisleShoppingCart::AAisleShoppingCart()
{
	PrimaryActorTick.bCanEverTick = true;

	CartMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CartMesh"));
	RootComponent = CartMesh;
	CartMesh->SetMobility(EComponentMobility::Movable);
	CartMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	// Automatically load the project's shopping-cart mesh so carts are never invisible
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CartMeshAsset(TEXT("/Game/MyStuff/assets/shopping-cart.shopping-cart"));
	if (CartMeshAsset.Succeeded())
	{
		CartMesh->SetStaticMesh(CartMeshAsset.Object);
		const FBoxSphereBounds Bounds = CartMeshAsset.Object->GetBounds();
		const float RawHeight = FMath::Max(Bounds.BoxExtent.Z * 2.0f, 1.0f);
		if (RawHeight < 65.0f)
		{
			const float Scale = FMath::Clamp(90.0f / RawHeight, 1.0f, 3.0f);
			CartMesh->SetWorldScale3D(FVector(Scale));
		}
	}

	BasketZone = CreateDefaultSubobject<UBoxComponent>(TEXT("BasketZone"));
	BasketZone->SetupAttachment(CartMesh);
	BasketZone->SetRelativeLocation(FVector(0.0f, 0.0f, 42.0f));
	BasketZone->SetBoxExtent(FVector(36.0f, 28.0f, 26.0f));
	BasketZone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	BasketZone->SetGenerateOverlapEvents(true);

	CartLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CartLabel"));
	CartLabel->SetupAttachment(CartMesh);
	CartLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 95.0f));
	CartLabel->SetHorizontalAlignment(EHTA_Center);
	CartLabel->SetVerticalAlignment(EVRTA_TextCenter);
	CartLabel->SetWorldSize(18.0f);
	CartLabel->SetTextRenderColor(FColor::Yellow);
	CartLabel->SetText(FText::FromString(TEXT("Cart: $0.00")));

	Tags.AddUnique(FName("ShoppingCart"));
}

void AAisleShoppingCart::BeginPlay()
{
	Super::BeginPlay();

	if (BasketZone)
	{
		BasketZone->OnComponentBeginOverlap.AddUniqueDynamic(this, &AAisleShoppingCart::OnBasketBeginOverlap);
		BasketZone->OnComponentEndOverlap.AddUniqueDynamic(this, &AAisleShoppingCart::OnBasketEndOverlap);
	}

	SnapToFloor();
	UpdateCartLabel();
}

void AAisleShoppingCart::SnapToFloor()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector CurrentLoc = GetActorLocation();
	const FVector TraceStart = CurrentLoc + FVector(0.0f, 0.0f, 80.0f);
	const FVector TraceEnd = CurrentLoc - FVector(0.0f, 0.0f, 500.0f);

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	if (OwnerCompetitor.IsValid())
	{
		Params.AddIgnoredActor(OwnerCompetitor.Get());
	}

	if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic, Params))
	{
		float BottomOffset = 0.0f;
		if (CartMesh && CartMesh->GetStaticMesh())
		{
			const FBoxSphereBounds LocalBounds = CartMesh->GetStaticMesh()->GetBounds();
			const float ScaleZ = CartMesh->GetComponentScale().Z;
			BottomOffset = (LocalBounds.Origin.Z - LocalBounds.BoxExtent.Z) * ScaleZ;
		}
		const FVector NewLoc(CurrentLoc.X, CurrentLoc.Y, Hit.ImpactPoint.Z - BottomOffset);
		SetActorLocation(NewLoc, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AAisleShoppingCart::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Billboard label toward the player's camera
	if (CartLabel && GetWorld())
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			FVector CamLoc;
			FRotator CamRot;
			PC->GetPlayerViewPoint(CamLoc, CamRot);
			const FVector ToCam = CamLoc - CartLabel->GetComponentLocation();
			if (!ToCam.IsNearlyZero())
			{
				FRotator LookRot = ToCam.Rotation();
				LookRot.Pitch = 0.0f;
				LookRot.Roll = 0.0f;
				CartLabel->SetWorldRotation(LookRot);
			}
		}
	}
}

void AAisleShoppingCart::SetCartOwner(AActor* NewOwner, const FString& DisplayName)
{
	OwnerCompetitor = NewOwner;
	OwnerDisplayName = DisplayName.IsEmpty() ? TEXT("Cart") : DisplayName;
	UpdateCartLabel();
	RecalculateTotalAndSync();
}

bool AAisleShoppingCart::DepositProduct(AProductItem* Product)
{
	if (!IsValid(Product))
	{
		return false;
	}

	// Already in this cart
	for (const auto& Entry : ItemsInCart)
	{
		if (Entry.Get() == Product)
		{
			return false;
		}
	}

	Product->ClearThrownState();

	// Place visibly inside the basket area with a slight random offset so stacked items look natural
	const FVector BasketWorld = BasketZone ? BasketZone->GetComponentLocation() : GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
	const FVector Jitter(FMath::FRandRange(-14.0f, 14.0f), FMath::FRandRange(-10.0f, 10.0f), FMath::FRandRange(2.0f, 14.0f));

	if (UStaticMeshComponent* ItemMesh = Product->GetStaticMeshComponent())
	{
		ItemMesh->SetSimulatePhysics(false);
		ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	Product->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Product->SetActorLocationAndRotation(BasketWorld + Jitter, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	Product->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	Product->SetActorHiddenInGame(false);
	Product->SetActorEnableCollision(true);

	ItemsInCart.Add(Product);
	RecalculateTotalAndSync();
	return true;
}

AProductItem* AAisleShoppingCart::StealRandomProduct()
{
	// Remove any destroyed/stale entries first
	ItemsInCart.RemoveAll([](const TWeakObjectPtr<AProductItem>& Entry)
	{
		return !Entry.IsValid();
	});

	if (ItemsInCart.Num() == 0)
	{
		return nullptr;
	}

	const int32 PickIdx = FMath::RandRange(0, ItemsInCart.Num() - 1);
	AProductItem* Stolen = ItemsInCart[PickIdx].Get();
	ItemsInCart.RemoveAtSwap(PickIdx);

	if (IsValid(Stolen))
	{
		Stolen->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}

	RecalculateTotalAndSync();
	return Stolen;
}

int32 AAisleShoppingCart::GetItemCount() const
{
	int32 Count = 0;
	for (const auto& Entry : ItemsInCart)
	{
		if (Entry.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

void AAisleShoppingCart::ClearCart(bool bDestroyItems)
{
	for (const auto& Entry : ItemsInCart)
	{
		if (AProductItem* Item = Entry.Get())
		{
			Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			if (bDestroyItems)
			{
				Item->Destroy();
			}
		}
	}
	ItemsInCart.Empty();
	RecalculateTotalAndSync();
}

void AAisleShoppingCart::OnBasketBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AProductItem* Product = Cast<AProductItem>(OtherActor);
	if (!IsValid(Product))
	{
		return;
	}

	// Ignore items already attached to this cart
	for (const auto& Entry : ItemsInCart)
	{
		if (Entry.Get() == Product)
		{
			return;
		}
	}

	// Avoid stealing an item currently carried by another actor
	if (Product->GetAttachParentActor() != nullptr)
	{
		return;
	}

	DepositProduct(Product);
}

void AAisleShoppingCart::OnBasketEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	AProductItem* Product = Cast<AProductItem>(OtherActor);
	if (!IsValid(Product))
	{
		return;
	}

	// Only remove from cart if it was detached (e.g. player grabbed it out)
	if (Product->GetAttachParentActor() == this)
	{
		return;
	}

	const int32 Removed = ItemsInCart.RemoveAll([Product](const TWeakObjectPtr<AProductItem>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == Product;
	});

	if (Removed > 0)
	{
		RecalculateTotalAndSync();
	}
}

void AAisleShoppingCart::RecalculateTotalAndSync()
{
	TotalCartPrice = 0.0f;
	int32 ValidCount = 0;

	for (auto It = ItemsInCart.CreateIterator(); It; ++It)
	{
		if (AProductItem* Item = It->Get())
		{
			TotalCartPrice += Item->GetPrice();
			++ValidCount;
		}
		else
		{
			It.RemoveCurrent();
		}
	}

	// Sync exact total directly to GameState so stealing/removing immediately updates the leaderboard
	if (UWorld* World = GetWorld())
	{
		if (AAisle_RushGameState* GS = World->GetGameState<AAisle_RushGameState>())
		{
			if (OwnerCompetitor.IsValid())
			{
				GS->SetCompetitorScore(OwnerCompetitor.Get(), TotalCartPrice, ValidCount);
			}
		}
	}

	UpdateCartLabel();
}

void AAisleShoppingCart::UpdateCartLabel()
{
	if (!CartLabel)
	{
		return;
	}

	CartLabel->SetText(FText::FromString(FString::Printf(TEXT("%s\n$%.2f (%d)"), *OwnerDisplayName, TotalCartPrice, GetItemCount())));
}
