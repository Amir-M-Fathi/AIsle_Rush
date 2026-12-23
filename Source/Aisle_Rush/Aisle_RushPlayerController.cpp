// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushPlayerController.h"
#include "Aisle_RushCameraManager.h"
#include "Aisle_RushGameMode.h"
#include "Aisle_RushGameState.h"
#include "Aisle_RushPlayerState.h"
#include "AisleRushTestBot.h"
#include "Aisle_Rush.h"
#include "EngineUtils.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "SocketSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWeakWidget.h"
#include "Widgets/Text/STextBlock.h"

/**
 * Built-in Slate HUD + Direct IP Host/Join menu for fast 1v1 testing without requiring extra UMG assets.
 */
class SAisleRushMultiplayerOverlay : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAisleRushMultiplayerOverlay) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAisle_RushPlayerController>, OwnerPC)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerPC = InArgs._OwnerPC;

		ChildSlot
		[
			SNew(SOverlay)

			// Top-center compact match HUD (always visible)
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Top)
			.Padding(0.0f, 16.0f, 0.0f, 0.0f)
			[
				SNew(SBorder)
				.Padding(FMargin(18.0f, 10.0f))
				.BorderBackgroundColor(FLinearColor(0.04f, 0.06f, 0.09f, 0.80f))
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 16.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(this, &SAisleRushMultiplayerOverlay::GetPlayer1Text)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
						.ColorAndOpacity(FLinearColor(0.45f, 0.85f, 1.0f))
					]

					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 16.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(this, &SAisleRushMultiplayerOverlay::GetTimerAndPhaseText)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
						.ColorAndOpacity(FLinearColor::White)
					]

					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 16.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(this, &SAisleRushMultiplayerOverlay::GetPlayer2Text)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
						.ColorAndOpacity(FLinearColor(1.0f, 0.65f, 0.35f))
					]

					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("[M] 1v1 Menu")))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
						.ColorAndOpacity(FLinearColor(0.75f, 0.78f, 0.82f))
					]
				]
			]

			// Center winner banner when match finishes
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.Visibility(this, &SAisleRushMultiplayerOverlay::GetWinnerBannerVisibility)
				.Padding(FMargin(32.0f, 22.0f))
				.BorderBackgroundColor(FLinearColor(0.05f, 0.08f, 0.12f, 0.92f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("MATCH FINISHED")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
						.ColorAndOpacity(FLinearColor(1.0f, 0.85f, 0.25f))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Text(this, &SAisleRushMultiplayerOverlay::GetWinnerText)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
						.ColorAndOpacity(FLinearColor::White)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 10.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Press [M] to Restart Match")))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
						.ColorAndOpacity(FLinearColor(0.75f, 0.8f, 0.85f))
					]
				]
			]

			// Toggleable Host / Join panel ([M])
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.Visibility(this, &SAisleRushMultiplayerOverlay::GetMenuVisibility)
				.Padding(FMargin(24.0f, 20.0f))
				.BorderBackgroundColor(FLinearColor(0.04f, 0.06f, 0.09f, 0.95f))
				[
					SNew(SBox)
					.WidthOverride(380.0f)
					[
						SNew(SVerticalBox)

						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 10.0f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Aisle Rush - 1v1 Direct IP")))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
							.ColorAndOpacity(FLinearColor::White)
						]

						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 14.0f)
						[
							SNew(STextBlock)
							.Text(this, &SAisleRushMultiplayerOverlay::GetNetworkStatusText)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
							.ColorAndOpacity(FLinearColor(0.7f, 0.88f, 1.0f))
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Host IP (or IP:7777):")))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
							.ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.85f))
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
						[
							SAssignNew(IPTextBox, SEditableTextBox)
							.Text(FText::FromString(TEXT("127.0.0.1:7777")))
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 6.0f, 0.0f)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.OnClicked(this, &SAisleRushMultiplayerOverlay::OnHostClicked)
								[
									SNew(STextBlock).Text(FText::FromString(TEXT("Host (Listen)")))
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(6.0f, 0.0f, 0.0f, 0.0f)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.OnClicked(this, &SAisleRushMultiplayerOverlay::OnJoinClicked)
								[
									SNew(STextBlock).Text(FText::FromString(TEXT("Join IP")))
								]
							]
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 6.0f, 0.0f)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.OnClicked(this, &SAisleRushMultiplayerOverlay::OnStartMatchClicked)
								[
									SNew(STextBlock).Text(FText::FromString(TEXT("Start 1v1 Now")))
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(6.0f, 0.0f, 0.0f, 0.0f)
							[
								SNew(SButton)
								.HAlign(HAlign_Center)
								.OnClicked(this, &SAisleRushMultiplayerOverlay::OnRestartMatchClicked)
								[
									SNew(STextBlock).Text(FText::FromString(TEXT("Restart Match")))
								]
							]
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
						[
							SNew(SButton)
							.HAlign(HAlign_Center)
							.OnClicked(this, &SAisleRushMultiplayerOverlay::OnCloseClicked)
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("Resume Game [M]")))
							]
						]
					]
				]
			]
		];
	}

private:
	TWeakObjectPtr<AAisle_RushPlayerController> OwnerPC;
	TSharedPtr<SEditableTextBox> IPTextBox;

	const AAisle_RushGameState* GetGameState() const
	{
		if (OwnerPC.IsValid() && OwnerPC->GetWorld())
		{
			return OwnerPC->GetWorld()->GetGameState<AAisle_RushGameState>();
		}
		return nullptr;
	}

	const AAisle_RushPlayerState* GetPlayerStateBySlot(int32 SlotIndex) const
	{
		if (const AAisle_RushGameState* GS = GetGameState())
		{
			for (APlayerState* PS : GS->PlayerArray)
			{
				if (const AAisle_RushPlayerState* AislePS = Cast<AAisle_RushPlayerState>(PS))
				{
					if (AislePS->GetPlayerSlotIndex() == SlotIndex)
					{
						return AislePS;
					}
				}
			}
		}
		return nullptr;
	}

	FText GetPlayer1Text() const
	{
		if (const AAisle_RushPlayerState* P1 = GetPlayerStateBySlot(0))
		{
			return FText::FromString(FString::Printf(TEXT("P1: $%.2f (%d)"), P1->GetTotalPrice(), P1->GetItemCount()));
		}
		return FText::FromString(TEXT("P1: Waiting..."));
	}

	FText GetPlayer2Text() const
	{
		if (const AAisle_RushPlayerState* P2 = GetPlayerStateBySlot(1))
		{
			return FText::FromString(FString::Printf(TEXT("P2: $%.2f (%d)"), P2->GetTotalPrice(), P2->GetItemCount()));
		}
		return FText::FromString(TEXT("P2: Waiting..."));
	}

	FText GetTimerAndPhaseText() const
	{
		const AAisle_RushGameState* GS = GetGameState();
		if (!GS)
		{
			return FText::FromString(TEXT("1v1"));
		}

		switch (GS->MatchPhase)
		{
		case EAisleMatchPhase::WaitingForPlayers:
			return FText::FromString(FString::Printf(TEXT("WAITING %d/%d"), GS->PlayerArray.Num(), GS->RequiredPlayers));
		case EAisleMatchPhase::Countdown:
			return FText::FromString(FString::Printf(TEXT("START IN %d"), FMath::CeilToInt(GS->CountdownTime)));
		case EAisleMatchPhase::InProgress:
			return FText::FromString(GS->GetFormattedRemainingTime());
		case EAisleMatchPhase::Finished:
			return FText::FromString(TEXT("FINISHED"));
		default:
			return FText::FromString(TEXT("1v1"));
		}
	}

	FText GetWinnerText() const
	{
		const AAisle_RushGameState* GS = GetGameState();
		if (!GS)
		{
			return FText::GetEmpty();
		}

		if (GS->bIsDraw)
		{
			return FText::FromString(FString::Printf(TEXT("DRAW! Both players reached $%.2f"), GS->WinnerPrice));
		}

		return FText::FromString(FString::Printf(TEXT("Winner: %s  ($%.2f)"), *GS->WinnerName, GS->WinnerPrice));
	}

	FText GetNetworkStatusText() const
	{
		if (!OwnerPC.IsValid())
		{
			return FText::GetEmpty();
		}

		const FString RoleLabel = OwnerPC->HasAuthority() ? TEXT("Host / Local") : TEXT("Client");
		const FString LocalIP = OwnerPC->GetLocalIPAddress();
		return FText::FromString(FString::Printf(TEXT("Role: %s  |  Your IP: %s:7777"), *RoleLabel, *LocalIP));
	}

	EVisibility GetMenuVisibility() const
	{
		return (OwnerPC.IsValid() && OwnerPC->IsMultiplayerMenuVisible()) ? EVisibility::Visible : EVisibility::Collapsed;
	}

	EVisibility GetWinnerBannerVisibility() const
	{
		if (const AAisle_RushGameState* GS = GetGameState())
		{
			if (GS->MatchPhase == EAisleMatchPhase::Finished && (!OwnerPC.IsValid() || !OwnerPC->IsMultiplayerMenuVisible()))
			{
				return EVisibility::Visible;
			}
		}
		return EVisibility::Collapsed;
	}

	FReply OnHostClicked()
	{
		if (OwnerPC.IsValid())
		{
			OwnerPC->HostGame();
		}
		return FReply::Handled();
	}

	FReply OnJoinClicked()
	{
		if (OwnerPC.IsValid() && IPTextBox.IsValid())
		{
			OwnerPC->JoinGame(IPTextBox->GetText().ToString());
		}
		return FReply::Handled();
	}

	FReply OnStartMatchClicked()
	{
		if (OwnerPC.IsValid())
		{
			OwnerPC->RequestForceStartMatch();
			OwnerPC->SetMultiplayerMenuVisible(false);
		}
		return FReply::Handled();
	}

	FReply OnRestartMatchClicked()
	{
		if (OwnerPC.IsValid())
		{
			OwnerPC->RequestRestartMatch();
			OwnerPC->SetMultiplayerMenuVisible(false);
		}
		return FReply::Handled();
	}

	FReply OnCloseClicked()
	{
		if (OwnerPC.IsValid())
		{
			OwnerPC->SetMultiplayerMenuVisible(false);
		}
		return FReply::Handled();
	}
};

AAisle_RushPlayerController::AAisle_RushPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AAisle_RushCameraManager::StaticClass();
}

void AAisle_RushPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// only spawn touch controls on local player controllers
	if (ShouldUseTouchControls() && IsLocalPlayerController())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);
		}
		else
		{
			UE_LOG(LogAisle_Rush, Error, TEXT("Could not spawn mobile controls widget."));
		}
	}

	if (bEnableBuiltInMultiplayerUI && IsLocalPlayerController())
	{
		CreateMultiplayerOverlay();
	}
}

void AAisle_RushPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveMultiplayerOverlay();
	Super::EndPlay(EndPlayReason);
}

void AAisle_RushPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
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
			InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AAisle_RushPlayerController::ToggleMultiplayerMenu);
		}
	}
}

bool AAisle_RushPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AAisle_RushPlayerController::CreateMultiplayerOverlay()
{
	if (!GEngine || !GEngine->GameViewport || MultiplayerOverlay.IsValid())
	{
		return;
	}

	MultiplayerOverlay = SNew(SAisleRushMultiplayerOverlay)
		.OwnerPC(this);

	MultiplayerOverlayContainer = SNew(SWeakWidget)
		.PossiblyNullContent(MultiplayerOverlay.ToSharedRef());

	GEngine->GameViewport->AddViewportWidgetContent(MultiplayerOverlayContainer.ToSharedRef(), 10);
}

void AAisle_RushPlayerController::RemoveMultiplayerOverlay()
{
	if (GEngine && GEngine->GameViewport && MultiplayerOverlayContainer.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(MultiplayerOverlayContainer.ToSharedRef());
	}

	MultiplayerOverlayContainer.Reset();
	MultiplayerOverlay.Reset();
}

void AAisle_RushPlayerController::ToggleMultiplayerMenu()
{
	SetMultiplayerMenuVisible(!bIsMultiplayerMenuVisible);
}

void AAisle_RushPlayerController::SetMultiplayerMenuVisible(bool bVisible)
{
	bIsMultiplayerMenuVisible = bVisible;

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (bIsMultiplayerMenuVisible)
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
		bShowMouseCursor = true;
	}
	else
	{
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		bShowMouseCursor = false;
	}
}

void AAisle_RushPlayerController::HostGame(const FString& MapPath)
{
	const FString TargetMap = MapPath.IsEmpty() ? TEXT("/Game/MyStuff/Level/Shop_Level") : MapPath;
	SetMultiplayerMenuVisible(false);
	UGameplayStatics::OpenLevel(this, FName(*TargetMap), true, TEXT("listen"));
}

void AAisle_RushPlayerController::JoinGame(const FString& IPAddress)
{
	FString CleanedAddress = IPAddress.TrimStartAndEnd();
	if (CleanedAddress.IsEmpty())
	{
		UE_LOG(LogAisle_Rush, Warning, TEXT("JoinGame called with an empty IP address."));
		return;
	}

	if (!CleanedAddress.Contains(TEXT(":")))
	{
		CleanedAddress += TEXT(":7777");
	}

	SetMultiplayerMenuVisible(false);
	ClientTravel(CleanedAddress, TRAVEL_Absolute);
}

void AAisle_RushPlayerController::LeaveGame()
{
	SetMultiplayerMenuVisible(false);
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/MyStuff/Level/Shop_Level")), true);
}

FString AAisle_RushPlayerController::GetLocalIPAddress() const
{
	if (ISocketSubsystem* SocketSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
	{
		bool bCanBindAll = false;
		TSharedRef<FInternetAddr> LocalAddr = SocketSub->GetLocalHostAddr(*GLog, bCanBindAll);
		if (LocalAddr->IsValid())
		{
			return LocalAddr->ToString(false);
		}
	}
	return TEXT("127.0.0.1");
}

void AAisle_RushPlayerController::RequestForceStartMatch()
{
	if (HasAuthority())
	{
		Server_ForceStartMatch_Implementation();
	}
	else
	{
		Server_ForceStartMatch();
	}
}

void AAisle_RushPlayerController::Server_ForceStartMatch_Implementation()
{
	if (UWorld* World = GetWorld())
	{
		if (AAisle_RushGameMode* GM = World->GetAuthGameMode<AAisle_RushGameMode>())
		{
			GM->ForceStartMatch();
		}
	}
}

void AAisle_RushPlayerController::RequestRestartMatch()
{
	if (HasAuthority())
	{
		Server_RestartMatch_Implementation();
	}
	else
	{
		Server_RestartMatch();
	}
}

void AAisle_RushPlayerController::Server_RestartMatch_Implementation()
{
	if (UWorld* World = GetWorld())
	{
		if (AAisle_RushGameMode* GM = World->GetAuthGameMode<AAisle_RushGameMode>())
		{
			GM->RestartMatch();
		}
	}
}

void AAisle_RushPlayerController::RequestFinishMatch()
{
	if (HasAuthority())
	{
		Server_FinishMatch_Implementation();
	}
	else
	{
		Server_FinishMatch();
	}
}

void AAisle_RushPlayerController::Server_FinishMatch_Implementation()
{
	if (UWorld* World = GetWorld())
	{
		if (AAisle_RushGameMode* GM = World->GetAuthGameMode<AAisle_RushGameMode>())
		{
			GM->FinishMatch();
		}
	}
}

void AAisle_RushPlayerController::RequestAddPrice(float Amount, int32 ItemCount)
{
	if (HasAuthority())
	{
		Server_AddPrice_Implementation(Amount, ItemCount);
	}
	else
	{
		Server_AddPrice(Amount, ItemCount);
	}
}

void AAisle_RushPlayerController::Server_AddPrice_Implementation(float Amount, int32 ItemCount)
{
	if (AAisle_RushPlayerState* PS = GetPlayerState<AAisle_RushPlayerState>())
	{
		PS->AddPrice(Amount, ItemCount);
	}
}

void AAisle_RushPlayerController::Host1v1()
{
	HostGame();
}

void AAisle_RushPlayerController::Join1v1(const FString& IPAddress)
{
	JoinGame(IPAddress);
}

void AAisle_RushPlayerController::StartMatch1v1()
{
	RequestForceStartMatch();
}

void AAisle_RushPlayerController::RestartMatch1v1()
{
	RequestRestartMatch();
}

void AAisle_RushPlayerController::FinishMatch1v1()
{
	RequestFinishMatch();
}

void AAisle_RushPlayerController::AddPrice1v1(float Amount)
{
	RequestAddPrice(Amount, 1);
}

void AAisle_RushPlayerController::SpawnBot()
{
	UWorld* World = GetWorld();
	if (!World || !HasAuthority())
	{
		return;
	}

	APawn* MyPawn = GetPawn();
	FVector SpawnLoc = MyPawn ? MyPawn->GetActorLocation() + MyPawn->GetActorForwardVector() * 350.0f + FVector(0.0f, 0.0f, 20.0f) : FVector(0.0f, 0.0f, 120.0f);
	FRotator SpawnRot = MyPawn ? MyPawn->GetActorRotation() : FRotator::ZeroRotator;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AAisleRushTestBot* Bot = World->SpawnActor<AAisleRushTestBot>(AAisleRushTestBot::StaticClass(), SpawnLoc, SpawnRot, Params);
	if (Bot)
	{
		Bot->PatrolDirection = MyPawn ? MyPawn->GetActorRightVector() : FVector(1.0f, 0.0f, 0.0f);
		Bot->ResetPatrolOrigin();
	}
}

void AAisle_RushPlayerController::TestStunBot(float Duration)
{
	if (!GetWorld() || !HasAuthority())
	{
		return;
	}

	for (TActorIterator<AAisleRushTestBot> It(GetWorld()); It; ++It)
	{
		It->ApplyStun(Duration);
	}
}

void AAisle_RushPlayerController::TestSpeedBot(float Multiplier, float Duration)
{
	if (!GetWorld() || !HasAuthority())
	{
		return;
	}

	for (TActorIterator<AAisleRushTestBot> It(GetWorld()); It; ++It)
	{
		It->ApplySpeedBoost(Multiplier, Duration);
	}
}

void AAisle_RushPlayerController::TestKnockbackBot(float Strength)
{
	if (!GetWorld() || !HasAuthority())
	{
		return;
	}

	const APawn* MyPawn = GetPawn();
	const FVector PushDir = MyPawn ? MyPawn->GetActorForwardVector().GetSafeNormal2D() : FVector::ForwardVector;
	const FVector Impulse = (PushDir * Strength) + FVector(0.0f, 0.0f, Strength * 0.4f);

	for (TActorIterator<AAisleRushTestBot> It(GetWorld()); It; ++It)
	{
		It->ApplyKnockback(Impulse);
	}
}
