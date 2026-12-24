// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushPlayerController.h"
#include "Aisle_RushCameraManager.h"
#include "Aisle_RushGameMode.h"
#include "Aisle_RushGameState.h"
#include "Aisle_Rush.h"
#include "Blueprint/UserWidget.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Widgets/Input/SVirtualJoystick.h"

AAisle_RushPlayerController::AAisle_RushPlayerController()
{
	PlayerCameraManagerClass = AAisle_RushCameraManager::StaticClass();
}

void AAisle_RushPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (ShouldUseTouchControls() && IsLocalPlayerController())
	{
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);
		if (MobileControlsWidget)
		{
			MobileControlsWidget->AddToPlayerScreen(0);
		}
		else
		{
			UE_LOG(LogAisle_Rush, Error, TEXT("Could not spawn mobile controls widget."));
		}
	}
}

void AAisle_RushPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (IsLocalPlayerController())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}

		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AAisle_RushPlayerController::TryRestartMatch);
		}
	}
}

bool AAisle_RushPlayerController::ShouldUseTouchControls() const
{
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AAisle_RushPlayerController::TryRestartMatch()
{
	if (UWorld* World = GetWorld())
	{
		if (const AAisle_RushGameState* GS = World->GetGameState<AAisle_RushGameState>())
		{
			if (GS->MatchPhase == EAisleMatchPhase::Finished)
			{
				RestartMatch();
			}
		}
	}
}

void AAisle_RushPlayerController::RestartMatch()
{
	if (UWorld* World = GetWorld())
	{
		if (AAisle_RushGameMode* GM = World->GetAuthGameMode<AAisle_RushGameMode>())
		{
			GM->RestartMatch();
		}
	}
}

void AAisle_RushPlayerController::FinishMatch()
{
	if (UWorld* World = GetWorld())
	{
		if (AAisle_RushGameMode* GM = World->GetAuthGameMode<AAisle_RushGameMode>())
		{
			GM->FinishMatch();
		}
	}
}

void AAisle_RushPlayerController::AddPrice(float Amount)
{
	if (UWorld* World = GetWorld())
	{
		if (AAisle_RushGameMode* GM = World->GetAuthGameMode<AAisle_RushGameMode>())
		{
			GM->AddCompetitorPrice(GetPawn(), Amount, 1);
		}
	}
}
