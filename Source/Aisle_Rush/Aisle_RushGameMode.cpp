// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushGameMode.h"
#include "AisleCheckoutZone.h"
#include "AisleShoppingCart.h"
#include "Aisle_RushGameState.h"
#include "Aisle_RushHUD.h"
#include "CartScoreTrackerComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "ProductItem.h"
#include "ProductTypes.h"
#include "ShelfSpawner.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AAisle_RushGameMode::AAisle_RushGameMode()
{
	GameStateClass = AAisle_RushGameState::StaticClass();
	HUDClass = AAisle_RushHUD::StaticClass();

	// Directly load the user's BP_ShoppingCart Blueprint (no reparenting required!)
	static ConstructorHelpers::FClassFinder<AActor> UserCartBP(TEXT("/Game/MyStuff/Blueprints/BP_ShoppingCart"));
	if (UserCartBP.Succeeded())
	{
		CartBlueprintClass = UserCartBP.Class;
	}
	else
	{
		CartBlueprintClass = AAisleShoppingCart::StaticClass();
	}

	static ConstructorHelpers::FObjectFinder<UDataTable> ProductsDTFinder(TEXT("/Game/MyStuff/Data/DT_Products.DT_Products"));
	if (ProductsDTFinder.Succeeded())
	{
		ShoppingListDataTable = ProductsDTFinder.Object;
	}
}

void AAisle_RushGameMode::BeginPlay()
{
	Super::BeginPlay();

	BuildShuffledSpawnList();

	if (bEnableTwoPlayerSplitscreen)
	{
		EnsureSecondLocalPlayer();
		SeparatePlayersIfTooClose();
	}

	RegisterAllLocalPlayers();

	if (AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>())
	{
		AisleGS->SetTargetPrice(TargetPrice);
		AisleGS->SetRemainingTime(MatchDurationSeconds);
		AisleGS->SetMatchPhase(bAutoStartMatch ? EAisleMatchPhase::Countdown : EAisleMatchPhase::InProgress);
	}

	if (bAutoStartMatch)
	{
		StartCountdownOrMatch();
		GetWorldTimerManager().SetTimer(MatchTickTimerHandle, this, &AAisle_RushGameMode::UpdateMatchTick, 0.25f, true);
	}
	else
	{
		GenerateRandomShoppingList();
	}
}

void AAisle_RushGameMode::BuildShuffledSpawnList()
{
	ShuffledSpawns.Reset();
	NextSpawnIndex = 0;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!SpawnPointTag.IsNone())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(SpawnPointTag))
			{
				ShuffledSpawns.Add(It->GetActorTransform());
			}
		}
	}

	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		ShuffledSpawns.Add(It->GetActorTransform());
	}

	for (int32 i = ShuffledSpawns.Num() - 1; i > 0; --i)
	{
		const int32 j = FMath::RandRange(0, i);
		ShuffledSpawns.Swap(i, j);
	}
}

AActor* AAisle_RushGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    // YR_CORNERS_PICK: use tagged starts regardless of NextSpawnIndex.
    if (Player && GetWorld())
    {
        const bool bYRFirst = Player == UGameplayStatics::GetPlayerController(GetWorld(), 0);
        const bool bYRSecond = Player == UGameplayStatics::GetPlayerController(GetWorld(), 1);
        if (bYRFirst || bYRSecond)
        {
            const FName YRTag(bYRFirst ? TEXT("YR01_P1") : TEXT("YR01_P2"));
            for (TActorIterator<APlayerStart> YRIt(GetWorld()); YRIt; ++YRIt)
            {
                if (YRIt->PlayerStartTag == YRTag) return *YRIt;
            }
        }
    }

	TArray<APlayerStart*> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Starts.Add(*It);
	}

	if (Starts.Num() > 0)
	{
		const int32 Idx = NextSpawnIndex % Starts.Num();
		++NextSpawnIndex;
		return Starts[Idx];
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

void AAisle_RushGameMode::EnsureSecondLocalPlayer()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UGameplayStatics::GetPlayerController(World, 1) != nullptr)
	{
		return;
	}

	UGameplayStatics::CreatePlayer(World, 1, true);
}

void AAisle_RushGameMode::SeparatePlayersIfTooClose()
{
    // YR_CORNERS_ALIGN: both pawns now exist in normal split-screen startup.
    // Correct an early fallback before RegisterAllLocalPlayers creates the carts.
    if (UWorld* YRWorld = GetWorld())
    {
        APlayerStart* YRLeft = nullptr;
        APlayerStart* YRRight = nullptr;
        for (TActorIterator<APlayerStart> YRIt(YRWorld); YRIt; ++YRIt)
        {
            if (YRIt->PlayerStartTag == FName(TEXT("YR01_P1"))) YRLeft = *YRIt;
            if (YRIt->PlayerStartTag == FName(TEXT("YR01_P2"))) YRRight = *YRIt;
        }
        if (YRLeft && YRRight)
        {
            for (int32 YRI = 0; YRI < 2; ++YRI)
            {
                APlayerController* YRPC = UGameplayStatics::GetPlayerController(YRWorld, YRI);
                APawn* YRPawn = YRPC ? YRPC->GetPawn() : nullptr;
                if (!YRPawn) continue;
                APlayerStart* YRStart = YRI == 0 ? YRLeft : YRRight;
                const FRotator YRRot(0.f, YRStart->GetActorRotation().Yaw, 0.f);
                YRPawn->SetActorLocationAndRotation(YRStart->GetActorLocation(), YRRot,
                    false, nullptr, ETeleportType::TeleportPhysics);
                YRPC->SetControlRotation(YRRot);
            }
            return;
        }
    }

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC0 = UGameplayStatics::GetPlayerController(World, 0);
	APlayerController* PC1 = UGameplayStatics::GetPlayerController(World, 1);
	APawn* Pawn0 = PC0 ? PC0->GetPawn() : nullptr;
	APawn* Pawn1 = PC1 ? PC1->GetPawn() : nullptr;
	if (!Pawn0 || !Pawn1)
	{
		return;
	}

	const float Dist2D = FVector::Dist2D(Pawn0->GetActorLocation(), Pawn1->GetActorLocation());
	if (Dist2D < PlayerSeparationDistance)
	{
		// Place Player 2 cleanly apart to the right of Player 1
		const FVector Offset = Pawn0->GetActorRightVector().GetSafeNormal2D() * PlayerSeparationDistance;
		Pawn1->SetActorLocation(Pawn0->GetActorLocation() + Offset, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AAisle_RushGameMode::SnapActorToFloor(AActor* Actor, AActor* IgnoreActor)
{
	UWorld* World = GetWorld();
	if (!Actor || !World)
	{
		return;
	}

	const FVector CurrentLoc = Actor->GetActorLocation();
	const FVector TraceStart = CurrentLoc + FVector(0.0f, 0.0f, 60.0f);
	const FVector TraceEnd = CurrentLoc - FVector(0.0f, 0.0f, 1000.0f);

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Actor);
	if (IgnoreActor)
	{
		Params.AddIgnoredActor(IgnoreActor);
	}
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}
	for (const TObjectPtr<AActor>& Cart : SpawnedCarts)
	{
		if (IsValid(Cart))
		{
			Params.AddIgnoredActor(Cart);
		}
	}

	if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, Params))
	{
		// Measure only the cart's static mesh bounds (ignores tall trigger/overlap boxes)
		float LowestZ = CurrentLoc.Z;
		bool bFoundMesh = false;
		TArray<UStaticMeshComponent*> MeshComps;
		Actor->GetComponents<UStaticMeshComponent>(MeshComps);
		for (const UStaticMeshComponent* MeshComp : MeshComps)
		{
			if (MeshComp && MeshComp->GetStaticMesh())
			{
				const FBoxSphereBounds WorldBounds = MeshComp->Bounds;
				const float MeshMinZ = WorldBounds.Origin.Z - WorldBounds.BoxExtent.Z;
				if (!bFoundMesh || MeshMinZ < LowestZ)
				{
					LowestZ = MeshMinZ;
					bFoundMesh = true;
				}
			}
		}

		const float BottomOffset = bFoundMesh ? (LowestZ - CurrentLoc.Z) : 0.0f;
		const FVector TargetLoc(CurrentLoc.X, CurrentLoc.Y, Hit.ImpactPoint.Z - BottomOffset + 1.0f);
		Actor->SetActorLocation(TargetLoc, false, nullptr, ETeleportType::TeleportPhysics);

		if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(Actor->GetRootComponent()))
		{
			RootPrim->SetPhysicsLinearVelocity(FVector::ZeroVector);
			RootPrim->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}
	}
}

void AAisle_RushGameMode::EnsurePlayerCart(APlayerController* PC, int32 PlayerIndex, const FString& Label)
{
	UWorld* World = GetWorld();
	if (!bAutoSpawnPlayerCarts || !PC || !World)
	{
		return;
	}

	APawn* PlayerPawn = PC->GetPawn();
	if (!PlayerPawn)
	{
		return;
	}

	// Check if this player already has a tracked cart
	for (const TObjectPtr<AActor>& ExistingCart : SpawnedCarts)
	{
		if (IsValid(ExistingCart))
		{
			if (UCartScoreTrackerComponent* Tracker = ExistingCart->FindComponentByClass<UCartScoreTrackerComponent>())
			{
				if (Tracker->OwnerPlayer.Get() == PlayerPawn)
				{
					Tracker->SetCartOwner(PlayerPawn, Label);
					return;
				}
			}
		}
	}

	// Spawn each player's cart in front of them, offset to opposite sides so the two carts stay well separated
	const float SideSign = (PlayerIndex == 0) ? -1.0f : 1.0f;
	const FVector SpawnLoc = PlayerPawn->GetActorLocation()
		+ PlayerPawn->GetActorForwardVector().GetSafeNormal2D() * 145.0f
		+ PlayerPawn->GetActorRightVector().GetSafeNormal2D() * (SideSign * 95.0f);
	const FRotator SpawnRot = FRotator(0.0f, PlayerPawn->GetActorRotation().Yaw, 0.0f);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	UClass* SpawnClass = CartBlueprintClass ? CartBlueprintClass.Get() : AAisleShoppingCart::StaticClass();
	AActor* NewCart = World->SpawnActor<AActor>(SpawnClass, SpawnLoc, SpawnRot, Params);
	if (NewCart)
	{
		NewCart->Tags.AddUnique(FName("ShoppingCart"));
		NewCart->Tags.AddUnique(FName(*FString::Printf(TEXT("Cart_P%d"), PlayerIndex + 1)));

		SnapActorToFloor(NewCart, PlayerPawn);

		// Re-snap on next tick after BP_ShoppingCart's BeginPlay finishes so it never stays floating
		TWeakObjectPtr<AActor> WeakCart(NewCart);
		TWeakObjectPtr<AActor> WeakPawn(PlayerPawn);
		World->GetTimerManager().SetTimerForNextTick([this, WeakCart, WeakPawn]()
		{
			if (WeakCart.IsValid())
			{
				SnapActorToFloor(WeakCart.Get(), WeakPawn.Get());
			}
		});

		// Attach UCartScoreTrackerComponent dynamically so BP_ShoppingCart automatically tracks AProductItem prices!
		UCartScoreTrackerComponent* Tracker = NewCart->FindComponentByClass<UCartScoreTrackerComponent>();
		if (!Tracker)
		{
			Tracker = NewObject<UCartScoreTrackerComponent>(NewCart, TEXT("CartScoreTracker"));
			if (Tracker)
			{
				Tracker->RegisterComponent();
			}
		}

		if (Tracker)
		{
			Tracker->SetCartOwner(PlayerPawn, Label);
		}

		SpawnedCarts.Add(NewCart);
	}
}

void AAisle_RushGameMode::RegisterAllLocalPlayers()
{
	UWorld* World = GetWorld();
	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	if (!World || !AisleGS)
	{
		return;
	}

	for (int32 PlayerIdx = 0; PlayerIdx < 2; ++PlayerIdx)
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, PlayerIdx))
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				const FName PlayerTag = (PlayerIdx == 0) ? FName("Player1") : FName("Player2");
				Pawn->Tags.AddUnique(PlayerTag);

				const FString Name = FString::Printf(TEXT("Player %d"), PlayerIdx + 1);
				AisleGS->RegisterCompetitor(Pawn, Name, true);
				EnsurePlayerCart(PC, PlayerIdx, Name);
			}
		}
	}
}

int32 AAisle_RushGameMode::ResolvePlayerIndex(const AActor* PlayerActor) const
{
	if (!PlayerActor)
	{
		return -1;
	}

	if (PlayerActor->ActorHasTag(FName("Player1")))
	{
		return 0;
	}
	if (PlayerActor->ActorHasTag(FName("Player2")))
	{
		return 1;
	}

	if (UWorld* World = GetWorld())
	{
		for (int32 PlayerIdx = 0; PlayerIdx < 2; ++PlayerIdx)
		{
			if (UGameplayStatics::GetPlayerPawn(World, PlayerIdx) == PlayerActor)
			{
				return PlayerIdx;
			}
		}
	}

	return -1;
}

void AAisle_RushGameMode::SetTargetPrice(float NewTargetPrice)
{
	TargetPrice = FMath::Max(0.0f, NewTargetPrice);
	if (AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>())
	{
		AisleGS->SetTargetPrice(TargetPrice);
	}
}

void AAisle_RushGameMode::GenerateRandomShoppingList()
{
	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	UWorld* World = GetWorld();
	if (!AisleGS || !World)
	{
		return;
	}

	TArray<FAisleShoppingListItem> Candidates;
	TSet<FString> SeenKeys;

	auto TryAddCandidate = [&Candidates, &SeenKeys](const FProductData& Data, FName FallbackRowName = NAME_None)
	{
		if (!Data.bIncludeInShoppingList)
		{
			return;
		}

		// Only regular priced items (exclude Shield, Stun, Knockback, Custom/special items)
		if (Data.EffectType != EProductEffectType::None)
		{
			UE_LOG(LogTemp, Warning, TEXT("ShoppingList: Skipped '%s' (EffectType != None)."), *FallbackRowName.ToString());
			return;
		}

		if (Data.Price <= 0.0f)
		{
			UE_LOG(LogTemp, Warning, TEXT("ShoppingList: Skipped '%s' (Price <= 0)."), *FallbackRowName.ToString());
			return;
		}

		FProductData EffectiveData = Data;
		if (EffectiveData.ProductId.IsNone() && !FallbackRowName.IsNone())
		{
			EffectiveData.ProductId = FallbackRowName;
		}

		const FString Key = AAisle_RushGameState::MakeShoppingListKey(EffectiveData);
		if (Key.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("ShoppingList: Skipped '%s' (empty Key)."), *FallbackRowName.ToString());
			return;
		}
		if (SeenKeys.Contains(Key))
		{
			UE_LOG(LogTemp, Warning, TEXT("ShoppingList: Skipped '%s' (duplicate Key '%s')."), *FallbackRowName.ToString(), *Key);
			return;
		}

		SeenKeys.Add(Key);

		FAisleShoppingListItem Entry;
		Entry.ProductId = EffectiveData.ProductId;
		Entry.Key = Key;
		Entry.DisplayName = EffectiveData.DisplayName.IsEmpty() ? FText::FromString(Key) : EffectiveData.DisplayName;
		Entry.Icon = EffectiveData.Icon;
		Entry.Price = EffectiveData.Price;
		Candidates.Add(MoveTemp(Entry));
	};

	UDataTable* TableToUse = ShoppingListDataTable.Get();
	if (!TableToUse)
	{
		for (TActorIterator<AShelfSpawner> It(World); It; ++It)
		{
			if (It->ProductDataTable)
			{
				TableToUse = It->ProductDataTable;
				break;
			}
		}
	}

	if (TableToUse)
	{
		for (const TPair<FName, uint8*>& Pair : TableToUse->GetRowMap())
		{
			const FProductData* Row = reinterpret_cast<const FProductData*>(Pair.Value);
			if (!Row || !Row->bIncludeInShoppingList)
			{
				continue;
			}
			if (Row->SpawnWeight <= 0.0f)
			{
				UE_LOG(LogTemp, Warning, TEXT("ShoppingList: Skipped '%s' (SpawnWeight <= 0)."), *Pair.Key.ToString());
				continue;
			}
			if (!Row->Mesh && !Row->ItemClass)
			{
				UE_LOG(LogTemp, Warning, TEXT("ShoppingList: Skipped '%s' (missing both Mesh and ItemClass)."), *Pair.Key.ToString());
				continue;
			}
			TryAddCandidate(*Row, Pair.Key);
		}
	}

	// Fallback if no DataTable was available or yielded no eligible items
	if (Candidates.Num() == 0)
	{
		for (TActorIterator<AProductItem> It(World); It; ++It)
		{
			const AProductItem* Item = *It;
			if (!IsValid(Item) || Item->IsHidden())
			{
				continue;
			}
			TryAddCandidate(Item->ProductData);
		}
	}

	// Shuffle candidates randomly (Fisher-Yates)
	for (int32 i = Candidates.Num() - 1; i > 0; --i)
	{
		const int32 j = FMath::RandRange(0, i);
		Candidates.Swap(i, j);
	}

	const int32 FinalCount = FMath::Clamp(ShoppingListCount, 0, Candidates.Num());
	Candidates.SetNum(FinalCount);

	AisleGS->SetShoppingList(Candidates);
	UE_LOG(LogTemp, Log, TEXT("AAisle_RushGameMode: Generated shared random shopping list with %d items."), Candidates.Num());
}

bool AAisle_RushGameMode::TryCheckoutCart(AActor* CartActor, AActor* PlayerActor)
{
	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	if (!CartActor || !AisleGS || AisleGS->MatchPhase != EAisleMatchPhase::InProgress)
	{
		return false;
	}

	UCartScoreTrackerComponent* Tracker = CartActor->FindComponentByClass<UCartScoreTrackerComponent>();
	if (!Tracker)
	{
		return false;
	}

	// Ensure the cart's score is completely up-to-date right before checking out
	Tracker->RefreshCartScore();

	AActor* OwnerActor = PlayerActor ? PlayerActor : Tracker->OwnerPlayer.Get();
	if (!OwnerActor || Tracker->OwnerPlayer.Get() != OwnerActor)
	{
		return false;
	}

	const bool bMeetsTargetPrice = (Tracker->CurrentTotalPrice + KINDA_SMALL_NUMBER >= TargetPrice);
	const bool bHasAllListItems = AisleGS->DoesCartHaveAllShoppingListItems(Tracker);
	if (!bMeetsTargetPrice || !bHasAllListItems)
	{
		return false;
	}

	const int32 WinnerIdx = ResolvePlayerIndex(OwnerActor);
	const FString WinnerName = (WinnerIdx >= 0)
		? FString::Printf(TEXT("Player %d"), WinnerIdx + 1)
		: Tracker->OwnerDisplayName;

	AisleGS->SetCompetitorScore(OwnerActor, Tracker->CurrentTotalPrice, Tracker->CurrentItemCount);
	const int32 RequiredCount = AisleGS->ShoppingList.Num();
	AisleGS->SetWinnerChecklistScore(RequiredCount, RequiredCount);
	AisleGS->SetWinnerResult(WinnerName, Tracker->CurrentTotalPrice, true, false, WinnerIdx, true);
	AisleGS->SetMatchPhase(EAisleMatchPhase::Finished);
	return true;
}

void AAisle_RushGameMode::StartMatch()
{
	StartCountdownOrMatch();
	GetWorldTimerManager().SetTimer(MatchTickTimerHandle, this, &AAisle_RushGameMode::UpdateMatchTick, 0.25f, true);
}

void AAisle_RushGameMode::StartCountdownOrMatch()
{
	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	if (!AisleGS)
	{
		return;
	}

	AisleGS->ClearWinnerResult();
	AisleGS->ResetAllScores();
	AisleGS->SetTargetPrice(TargetPrice);
	GenerateRandomShoppingList();

	InternalMatchRemaining = MatchDurationSeconds;
	AisleGS->SetRemainingTime(InternalMatchRemaining);

	if (CountdownDurationSeconds > 0.0f)
	{
		InternalCountdownRemaining = CountdownDurationSeconds;
		AisleGS->SetCountdownTime(InternalCountdownRemaining);
		AisleGS->SetMatchPhase(EAisleMatchPhase::Countdown);
	}
	else
	{
		AisleGS->SetMatchPhase(EAisleMatchPhase::InProgress);
	}
}

void AAisle_RushGameMode::RestartMatch()
{
	if (bRespawnShelvesOnRestart)
	{
		RespawnAllShelfSpawners();
	}

	RegisterAllLocalPlayers();
	StartMatch();
}

void AAisle_RushGameMode::FinishMatch()
{
	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	if (!AisleGS || AisleGS->MatchPhase == EAisleMatchPhase::Finished)
	{
		return;
	}

	InternalMatchRemaining = 0.0f;
	AisleGS->SetRemainingTime(0.0f);
	EvaluateWinner(AisleGS);
	AisleGS->SetMatchPhase(EAisleMatchPhase::Finished);
}

void AAisle_RushGameMode::EvaluateWinner(AAisle_RushGameState* AisleGS)
{
	// When the timer hits 0:00, whoever has the most checked shopping-list items in their cart wins.
	// If the top two competitors have the same checklist count, the match is a DRAW.
	UWorld* World = GetWorld();
	TMap<AActor*, UCartScoreTrackerComponent*> CartByOwner;
	if (World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (UCartScoreTrackerComponent* Tracker = It->FindComponentByClass<UCartScoreTrackerComponent>())
			{
				if (AActor* CartOwner = Tracker->OwnerPlayer.Get())
				{
					Tracker->RefreshCartScore();
					CartByOwner.Add(CartOwner, Tracker);
				}
			}
		}
	}

	struct FChecklistRank
	{
		FAisleCompetitorScore Score;
		int32 CheckedCount = 0;
	};

	const int32 RequiredCount = AisleGS->ShoppingList.Num();
	TArray<FChecklistRank> Ranked;
	for (const FAisleCompetitorScore& Entry : AisleGS->Competitors)
	{
		AActor* EntryOwner = Entry.ActorRef.Get();
		if (!EntryOwner)
		{
			continue;
		}
		int32 CheckedCount = 0;
		if (UCartScoreTrackerComponent* const* FoundTracker = CartByOwner.Find(EntryOwner))
		{
			int32 DummyRequired = 0;
			CheckedCount = AisleGS->GetCartShoppingListProgress(*FoundTracker, DummyRequired);
		}
		FChecklistRank RankEntry;
		RankEntry.Score = Entry;
		RankEntry.CheckedCount = CheckedCount;
		Ranked.Add(RankEntry);
	}

	if (Ranked.Num() == 0)
	{
		AisleGS->SetWinnerChecklistScore(0, RequiredCount);
		AisleGS->SetWinnerResult(TEXT("No Winner"), 0.0f, false, true, -1, false);
		return;
	}

	Ranked.Sort([](const FChecklistRank& A, const FChecklistRank& B)
	{
		if (A.CheckedCount != B.CheckedCount)
		{
			return A.CheckedCount > B.CheckedCount;
		}
		return A.Score.bIsPlayer && !B.Score.bIsPlayer;
	});

	if (Ranked.Num() >= 2 && Ranked[0].CheckedCount == Ranked[1].CheckedCount)
	{
		AisleGS->SetWinnerChecklistScore(Ranked[0].CheckedCount, RequiredCount);
		AisleGS->SetWinnerResult(TEXT("DRAW"), Ranked[0].Score.TotalPrice, false, true, -1, false);
		return;
	}

	const int32 WinnerIdx = ResolvePlayerIndex(Ranked[0].Score.ActorRef.Get());
	AisleGS->SetWinnerChecklistScore(Ranked[0].CheckedCount, RequiredCount);
	AisleGS->SetWinnerResult(Ranked[0].Score.CompetitorName, Ranked[0].Score.TotalPrice, Ranked[0].Score.bIsPlayer, false, WinnerIdx, false);
}

void AAisle_RushGameMode::UpdateMatchTick()
{
	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	if (!AisleGS)
	{
		return;
	}

	constexpr float TickStep = 0.25f;

	if (AisleGS->MatchPhase == EAisleMatchPhase::Countdown)
	{
		InternalCountdownRemaining -= TickStep;
		AisleGS->SetCountdownTime(InternalCountdownRemaining);

		if (InternalCountdownRemaining <= 0.0f)
		{
			InternalCountdownRemaining = 0.0f;
			AisleGS->SetCountdownTime(0.0f);
			AisleGS->SetMatchPhase(EAisleMatchPhase::InProgress);
		}
	}
	else if (AisleGS->MatchPhase == EAisleMatchPhase::InProgress)
	{
		InternalMatchRemaining -= TickStep;
		AisleGS->SetRemainingTime(InternalMatchRemaining);

		if (InternalMatchRemaining <= 0.0f)
		{
			FinishMatch();
		}
	}
}

void AAisle_RushGameMode::RegisterCompetitor(AActor* CompetitorActor, const FString& DisplayName, bool bIsPlayer)
{
	if (AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>())
	{
		AisleGS->RegisterCompetitor(CompetitorActor, DisplayName, bIsPlayer);
	}
}

void AAisle_RushGameMode::AddPlayerPriceByIndex(int32 PlayerIndex, float Amount, int32 ItemCount)
{
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, PlayerIndex))
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				AddCompetitorPrice(Pawn, Amount, ItemCount);
			}
		}
	}
}

void AAisle_RushGameMode::AddCompetitorPrice(AActor* CompetitorActor, float Amount, int32 ItemCount)
{
	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	if (!AisleGS || !CompetitorActor)
	{
		return;
	}

	AisleGS->AddCompetitorPrice(CompetitorActor, Amount, ItemCount);
}

void AAisle_RushGameMode::RespawnAllShelfSpawners()
{
	if (!GetWorld())
	{
		return;
	}

	for (TActorIterator<AShelfSpawner> It(GetWorld()); It; ++It)
	{
		It->RespawnAllProducts();
	}
}
