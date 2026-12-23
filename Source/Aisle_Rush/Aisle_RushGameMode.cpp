// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushGameMode.h"
#include "Aisle_RushGameState.h"
#include "Aisle_RushHUD.h"
#include "Aisle_RushPlayerState.h"
#include "ShelfSpawner.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "TimerManager.h"

AAisle_RushGameMode::AAisle_RushGameMode()
{
	GameStateClass = AAisle_RushGameState::StaticClass();
	PlayerStateClass = AAisle_RushPlayerState::StaticClass();
	HUDClass = AAisle_RushHUD::StaticClass();
	bUseSeamlessTravel = false;
}

void AAisle_RushGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>())
	{
		AisleGS->RequiredPlayers = MaxPlayers;
		AisleGS->SetRemainingTime(MatchDurationSeconds);
		AisleGS->SetCountdownTime(CountdownDurationSeconds);
		AisleGS->SetMatchPhase(EAisleMatchPhase::WaitingForPlayers);
	}

	GetWorldTimerManager().SetTimer(MatchTickTimerHandle, this, &AAisle_RushGameMode::UpdateMatchTick, 0.25f, true);
}

void AAisle_RushGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	if (GetNumPlayers() >= MaxPlayers)
	{
		ErrorMessage = FString::Printf(TEXT("Match is full (%d/%d players)."), MaxPlayers, MaxPlayers);
		return;
	}

	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
}

void AAisle_RushGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	AssignPlayerSlot(NewPlayer);

	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	if (AisleGS && bAutoStartWhenFull && AisleGS->MatchPhase == EAisleMatchPhase::WaitingForPlayers && GetNumPlayers() >= MaxPlayers)
	{
		ForceStartMatch();
	}
}

void AAisle_RushGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);

	if (AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>())
	{
		if (AisleGS->MatchPhase == EAisleMatchPhase::Countdown || AisleGS->MatchPhase == EAisleMatchPhase::InProgress)
		{
			if (GetNumPlayers() < MaxPlayers)
			{
				// If a player disconnects during an active 1v1 match, finish and award the remaining player
				if (AisleGS->MatchPhase == EAisleMatchPhase::InProgress && GetNumPlayers() >= 1)
				{
					FinishMatch();
				}
				else
				{
					AisleGS->SetMatchPhase(EAisleMatchPhase::WaitingForPlayers);
				}
			}
		}
	}
}

AActor* AAisle_RushGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// Try to spread Player 1 and Player 2 across distinct PlayerStart actors
	TArray<APlayerStart*> Starts;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Starts.Add(*It);
	}

	if (Starts.Num() > 0)
	{
		int32 SlotIdx = 0;
		if (const AAisle_RushPlayerState* PS = Player ? Player->GetPlayerState<AAisle_RushPlayerState>() : nullptr)
		{
			SlotIdx = FMath::Max(0, PS->GetPlayerSlotIndex());
		}
		else
		{
			SlotIdx = FMath::Max(0, GetNumPlayers() - 1);
		}
		return Starts[SlotIdx % Starts.Num()];
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

void AAisle_RushGameMode::AssignPlayerSlot(APlayerController* NewPlayer)
{
	if (!NewPlayer)
	{
		return;
	}

	AAisle_RushPlayerState* NewPS = NewPlayer->GetPlayerState<AAisle_RushPlayerState>();
	if (!NewPS)
	{
		return;
	}

	TSet<int32> UsedSlots;
	if (const AGameStateBase* GS = GameState)
	{
		for (APlayerState* PS : GS->PlayerArray)
		{
			if (PS && PS != NewPS)
			{
				if (const AAisle_RushPlayerState* AislePS = Cast<AAisle_RushPlayerState>(PS))
				{
					if (AislePS->GetPlayerSlotIndex() >= 0)
					{
						UsedSlots.Add(AislePS->GetPlayerSlotIndex());
					}
				}
			}
		}
	}

	int32 ChosenSlot = 0;
	while (UsedSlots.Contains(ChosenSlot))
	{
		++ChosenSlot;
	}

	NewPS->SetPlayerSlotIndex(ChosenSlot);
	NewPS->SetPlayerName(FString::Printf(TEXT("Player %d"), ChosenSlot + 1));
}

void AAisle_RushGameMode::ForceStartMatch()
{
	AAisle_RushGameState* AisleGS = GetGameState<AAisle_RushGameState>();
	if (!AisleGS)
	{
		return;
	}

	AisleGS->ClearWinnerResult();
	InternalMatchRemaining = MatchDurationSeconds;
	AisleGS->SetRemainingTime(InternalMatchRemaining);

	for (APlayerState* PS : AisleGS->PlayerArray)
	{
		if (AAisle_RushPlayerState* AislePS = Cast<AAisle_RushPlayerState>(PS))
		{
			AislePS->ResetScore();
		}
	}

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

	ForceStartMatch();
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
	TArray<AAisle_RushPlayerState*> Ranked = AisleGS->GetLeaderboardSorted();
	if (Ranked.Num() == 0)
	{
		AisleGS->SetWinnerResult(TEXT("No Winner"), -1, 0.0f, true);
		return;
	}

	if (Ranked.Num() >= 2 && FMath::IsNearlyEqual(Ranked[0]->TotalPrice, Ranked[1]->TotalPrice))
	{
		AisleGS->SetWinnerResult(TEXT("DRAW"), -1, Ranked[0]->TotalPrice, true);
		return;
	}

	AAisle_RushPlayerState* Winner = Ranked[0];
	const FString DisplayName = Winner->GetPlayerName().IsEmpty()
		? FString::Printf(TEXT("Player %d"), Winner->GetPlayerSlotIndex() + 1)
		: Winner->GetPlayerName();

	AisleGS->SetWinnerResult(DisplayName, Winner->GetPlayerSlotIndex(), Winner->TotalPrice, false);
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

void AAisle_RushGameMode::AddPlayerPrice(AController* PlayerController, float Amount, int32 ItemCount)
{
	if (!PlayerController)
	{
		return;
	}

	if (AAisle_RushPlayerState* PS = PlayerController->GetPlayerState<AAisle_RushPlayerState>())
	{
		PS->AddPrice(Amount, ItemCount);
	}
}

void AAisle_RushGameMode::AddPlayerPriceByPawn(APawn* PlayerPawn, float Amount, int32 ItemCount)
{
	if (PlayerPawn)
	{
		AddPlayerPrice(PlayerPawn->GetController(), Amount, ItemCount);
	}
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
