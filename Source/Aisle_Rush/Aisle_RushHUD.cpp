// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushHUD.h"
#include "Aisle_RushCharacter.h"
#include "Aisle_RushGameState.h"
#include "CartScoreTrackerComponent.h"
#include "GrabComponent.h"
#include "ProductItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

AAisle_RushHUD::AAisle_RushHUD()
{
}

void AAisle_RushHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const float CenterX = Canvas->ClipX * 0.5f;
	const float CenterY = Canvas->ClipY * 0.5f;
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;

	if (bShowCartPrices && Font)
	{
		DrawFloatingCartPrices(Font);
	}

	if (bShowTargetPrice && Font)
	{
		DrawTargetPriceBadge(Font, CenterX);
	}

	if (bShowLeaderboard && Font)
	{
		DrawMatchLeaderboard(Font, CenterX);
	}
	else if (Font)
	{
		DrawFinishBanner(Font, CenterX);
	}

	if (!bShowCrosshair)
	{
		return;
	}

	bool bIsLookingAtGrabbable = false;
	bool bIsChargingThrow = false;
	float ChargeRatio = 0.0f;
	FText ProductName;
	float HoveredPrice = -1.0f;

	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const AAisle_RushCharacter* Character = Cast<AAisle_RushCharacter>(PC->GetPawn()))
		{
			bIsChargingThrow = Character->IsChargingThrow();
			ChargeRatio = Character->GetThrowChargeRatio();

			if (const UGrabComponent* GrabComp = Character->GetGrabComponent())
			{
				if (GrabComp->IsLookingAtGrabbable())
				{
					bIsLookingAtGrabbable = true;
					ProductName = GrabComp->GetLookAtProductName();
					if (const AProductItem* HoveredProduct = Cast<AProductItem>(GrabComp->GetLookAtActor()))
					{
						HoveredPrice = HoveredProduct->GetPrice();
					}
				}
			}
		}
	}

	const float CurrentRadius = bIsChargingThrow
		? FMath::Lerp(DotSize, HoverDotSize + 2.5f, ChargeRatio)
		: (bIsLookingAtGrabbable ? HoverDotSize : DotSize);
	const FLinearColor ChargeColor = FMath::Lerp(
		FLinearColor(1.0f, 0.9f, 0.2f, 1.0f),
		FLinearColor(1.0f, 0.12f, 0.1f, 1.0f),
		ChargeRatio
	);
	const FLinearColor DotColor = bIsChargingThrow
		? ChargeColor
		: (bIsLookingAtGrabbable ? HoverDotColor : NormalDotColor);

	// Draw a crisp small circle with a subtle dark outline so it stays visible on bright surfaces
	const FVector2D CenterPos(CenterX, CenterY);
	const float OutlineRadius = CurrentRadius + 1.2f;
	Canvas->K2_DrawPolygon(nullptr, CenterPos, FVector2D(OutlineRadius, OutlineRadius), 24, FLinearColor(0.0f, 0.0f, 0.0f, 0.6f));
	Canvas->K2_DrawPolygon(nullptr, CenterPos, FVector2D(CurrentRadius, CurrentRadius), 24, DotColor);

	// Power Charge Bar directly below crosshair while holding Right-Click
	if (bIsChargingThrow)
	{
		constexpr float BarW = 120.0f;
		constexpr float BarH = 8.0f;
		const float BarX = CenterX - (BarW * 0.5f);
		const float BarY = CenterY + 18.0f;

		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), BarX - 2.0f, BarY - 2.0f, BarW + 4.0f, BarH + 4.0f);
		DrawRect(ChargeColor, BarX, BarY, BarW * ChargeRatio, BarH);

		if (Font && ChargeRatio >= 0.98f)
		{
			const FString FullText = TEXT("MAX POWER!");
			float TW = 0.0f, TH = 0.0f;
			GetTextSize(FullText, TW, TH, Font, 0.85f);
			DrawText(FullText, FLinearColor(1.0f, 0.2f, 0.15f, 1.0f), CenterX - TW * 0.5f, BarY + BarH + 6.0f, Font, 0.85f, false);
		}
	}

	if (bIsLookingAtGrabbable && !ProductName.IsEmpty() && Font)
	{
		const FString TextStr = (HoveredPrice > 0.0f)
			? FString::Printf(TEXT("%s  ($%.2f)"), *ProductName.ToString(), HoveredPrice)
			: ProductName.ToString();
		float TextWidth = 0.0f;
		float TextHeight = 0.0f;
		GetTextSize(TextStr, TextWidth, TextHeight, Font, NameScale);

		const float DrawX = CenterX - (TextWidth * 0.5f);
		const float DrawY = CenterY + NameYOffset;

		// Dark shadow for crisp readability
		DrawText(TextStr, FLinearColor(0.0f, 0.0f, 0.0f, 0.8f), DrawX + 1.5f, DrawY + 1.5f, Font, NameScale, false);
		DrawText(TextStr, FLinearColor::White, DrawX, DrawY, Font, NameScale, false);
	}

	// Draw live countdown timers for active status effects (Shield, Stun)
	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const AAisle_RushCharacter* Character = Cast<AAisle_RushCharacter>(PC->GetPawn()))
		{
			if (Font)
			{
				struct FStatusBadge
				{
					FString Label;
					FLinearColor Color;
				};

				TArray<FStatusBadge> Badges;

				const float ShieldTime = Character->GetRemainingShieldTime();
				if (ShieldTime > 0.0f)
				{
					Badges.Add({ FString::Printf(TEXT("SHIELD  %.1fs"), ShieldTime), FLinearColor(0.25f, 0.9f, 1.0f, 1.0f) });
				}

				const float StunTime = Character->GetRemainingStunTime();
				if (StunTime > 0.0f)
				{
					Badges.Add({ FString::Printf(TEXT("STUNNED  %.1fs"), StunTime), FLinearColor(1.0f, 0.25f, 0.25f, 1.0f) });
				}

				float DrawY = Canvas->ClipY - 110.0f;
				const float BadgeScale = 1.25f;
				const float PadX = 14.0f;
				const float PadY = 6.0f;

				for (const FStatusBadge& Badge : Badges)
				{
					float TW = 0.0f;
					float TH = 0.0f;
					GetTextSize(Badge.Label, TW, TH, Font, BadgeScale);

					const float BoxW = TW + PadX * 2.0f;
					const float BoxH = TH + PadY * 2.0f;
					const float BoxX = CenterX - BoxW * 0.5f;
					const float BoxY = DrawY - BoxH;

					DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f), BoxX, BoxY, BoxW, BoxH);
					DrawText(Badge.Label, Badge.Color, BoxX + PadX, BoxY + PadY, Font, BadgeScale, false);

					DrawY -= (BoxH + 8.0f);
				}

				// Draw 2-slot Minecraft-style hotbar at bottom center (keys 1 and 2)
				constexpr float SlotW = 150.0f;
				constexpr float SlotH = 64.0f;
				constexpr float SlotGap = 12.0f;
				const float TotalW = (SlotW * 2.0f) + SlotGap;
				const float StartX = CenterX - (TotalW * 0.5f);
				const float HotbarY = Canvas->ClipY - SlotH - 24.0f;

				for (int32 SlotIdx = 0; SlotIdx < 2; ++SlotIdx)
				{
					const float SlotX = StartX + SlotIdx * (SlotW + SlotGap);
					const bool bIsActive = (Character->GetActiveInventorySlot() == SlotIdx);
					const bool bHasItem = (Character->GetInventorySlotItem(SlotIdx) != nullptr);
					const FLinearColor BorderColor = bIsActive
						? FLinearColor(1.0f, 0.85f, 0.2f, 1.0f)
						: (bHasItem ? FLinearColor(0.35f, 0.95f, 0.55f, 0.95f) : FLinearColor(0.75f, 0.75f, 0.75f, 0.55f));

					// Outer border + dark inner box
					DrawRect(BorderColor, SlotX - 2.0f, HotbarY - 2.0f, SlotW + 4.0f, SlotH + 4.0f);
					DrawRect(FLinearColor(0.05f, 0.05f, 0.08f, 0.78f), SlotX, HotbarY, SlotW, SlotH);

					// Key label ("1" or "2")
					const FString KeyLabel = FString::Printf(TEXT("%d"), SlotIdx + 1);
					DrawText(KeyLabel, FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), SlotX + 8.0f, HotbarY + 5.0f, Font, 0.95f, false);

					// Show product icon texture if assigned; otherwise fall back to item name
					UTexture2D* SlotIcon = Character->GetInventorySlotIcon(SlotIdx);
					if (SlotIcon && bHasItem && !bIsActive)
					{
						constexpr float IconSize = 48.0f;
						const float IconX = SlotX + (SlotW - IconSize) * 0.5f;
						const float IconY = HotbarY + (SlotH - IconSize) * 0.5f;
						DrawTextureSimple(SlotIcon, IconX, IconY, IconSize / FMath::Max(1.0f, (float)SlotIcon->GetSizeX()), false);
					}
					else
					{
						const FString ItemLabel = bIsActive
							? TEXT("In Hand")
							: (bHasItem ? Character->GetInventorySlotName(SlotIdx).ToString() : TEXT("Empty"));
						const FLinearColor ItemColor = bIsActive
							? FLinearColor(1.0f, 0.85f, 0.2f, 1.0f)
							: (bHasItem ? FLinearColor::White : FLinearColor(1.0f, 1.0f, 1.0f, 0.35f));

						float IW = 0.0f;
						float IH = 0.0f;
						GetTextSize(ItemLabel, IW, IH, Font, 0.95f);
						DrawText(ItemLabel, ItemColor, SlotX + (SlotW - IW) * 0.5f, HotbarY + (SlotH - IH) * 0.5f + 6.0f, Font, 0.95f, false);
					}
				}
			}
		}
	}
}

void AAisle_RushHUD::DrawTargetPriceBadge(UFont* Font, float CenterX)
{
	const UWorld* World = GetWorld();
	const AAisle_RushGameState* GS = World ? World->GetGameState<AAisle_RushGameState>() : nullptr;
	if (!GS)
	{
		return;
	}

	const FString TargetText = FString::Printf(TEXT("TARGET: $%.0f"), GS->TargetPrice);
	FString TimerText;
	FLinearColor TimerColor = FLinearColor::White;
	switch (GS->MatchPhase)
	{
	case EAisleMatchPhase::Countdown:
		TimerText = FString::Printf(TEXT("START IN %d"), FMath::CeilToInt(GS->CountdownTime));
		TimerColor = FLinearColor(1.0f, 0.85f, 0.2f, 1.0f);
		break;
	case EAisleMatchPhase::InProgress:
		TimerText = GS->GetFormattedRemainingTime();
		TimerColor = (GS->RemainingTime <= 15.0f) ? FLinearColor(1.0f, 0.35f, 0.35f, 1.0f) : FLinearColor::White;
		break;
	case EAisleMatchPhase::Finished:
		TimerText = GS->bWonByTargetPrice ? GS->GetFormattedRemainingTime() : TEXT("00:00");
		TimerColor = FLinearColor(1.0f, 0.85f, 0.2f, 1.0f);
		break;
	}

	const float TextScale = 1.25f;
	const float Gap = 20.0f;
	const float PadX = 16.0f;
	const float PadY = 6.0f;

	float TargetW = 0.0f, TargetH = 0.0f;
	GetTextSize(TargetText, TargetW, TargetH, Font, TextScale);
	float TimerW = 0.0f, TimerH = 0.0f;
	GetTextSize(TimerText, TimerW, TimerH, Font, TextScale);

	const float BoxW = TargetW + Gap + TimerW + PadX * 2.0f;
	const float BoxH = FMath::Max(TargetH, TimerH) + PadY * 2.0f;
	const float BoxX = CenterX - BoxW * 0.5f;
	const float BoxY = 14.0f;

	DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.80f), BoxX, BoxY, BoxW, BoxH);
	DrawRect(FLinearColor(1.0f, 0.85f, 0.2f, 1.0f), BoxX, BoxY, BoxW, 2.5f);
	DrawText(TargetText, FLinearColor(1.0f, 0.90f, 0.35f, 1.0f), BoxX + PadX, BoxY + PadY, Font, TextScale, false);
	DrawText(TimerText, TimerColor, BoxX + PadX + TargetW + Gap, BoxY + PadY, Font, TextScale, false);
}

void AAisle_RushHUD::DrawFinishBanner(UFont* Font, float CenterX)
{
	const UWorld* World = GetWorld();
	const AAisle_RushGameState* GS = World ? World->GetGameState<AAisle_RushGameState>() : nullptr;
	if (!GS || GS->MatchPhase != EAisleMatchPhase::Finished)
	{
		return;
	}

	const APlayerController* PC = GetOwningPlayerController();
	const APawn* MyPawn = PC ? PC->GetPawn() : nullptr;
	int32 MyPlayerIdx = -1;
	if (MyPawn)
	{
		if (MyPawn->ActorHasTag(FName("Player1")))
		{
			MyPlayerIdx = 0;
		}
		else if (MyPawn->ActorHasTag(FName("Player2")))
		{
			MyPlayerIdx = 1;
		}
	}

	const bool bIAmWinner = (!GS->bIsDraw && MyPlayerIdx >= 0 && GS->WinnerPlayerIndex == MyPlayerIdx);
	const FString Title = GS->bIsDraw
		? TEXT("DRAW!")
		: (bIAmWinner ? TEXT("YOU WIN!") : FString::Printf(TEXT("%s WINS!"), *GS->WinnerName.ToUpper()));
	const FString SubTitle = GS->bIsDraw
		? FString::Printf(TEXT("Both carts tied at $%.0f"), GS->WinnerPrice)
		: FString::Printf(TEXT("%s reached $%.0f"), *GS->WinnerName, GS->WinnerPrice);

	const float CenterY = Canvas->ClipY * 0.5f;
	const float CardW = 340.0f;
	const float CardH = 110.0f;
	const float CardX = CenterX - CardW * 0.5f;
	const float CardY = CenterY - CardH * 0.5f;
	const FLinearColor AccentColor = GS->bIsDraw
		? FLinearColor(0.85f, 0.85f, 0.9f, 1.0f)
		: (bIAmWinner ? FLinearColor(0.2f, 1.0f, 0.45f, 1.0f) : FLinearColor(1.0f, 0.35f, 0.35f, 1.0f));

	DrawRect(FLinearColor(0.03f, 0.05f, 0.09f, 0.92f), CardX, CardY, CardW, CardH);
	DrawRect(AccentColor, CardX, CardY, CardW, 4.0f);

	float TW = 0.0f, TH = 0.0f;
	GetTextSize(Title, TW, TH, Font, 1.8f);
	DrawText(Title, AccentColor, CenterX - TW * 0.5f, CardY + 20.0f, Font, 1.8f, false);

	float SW = 0.0f, SH = 0.0f;
	GetTextSize(SubTitle, SW, SH, Font, 1.05f);
	DrawText(SubTitle, FLinearColor::White, CenterX - SW * 0.5f, CardY + 68.0f, Font, 1.05f, false);
}

void AAisle_RushHUD::DrawMatchLeaderboard(UFont* Font, float CenterX)
{
	const UWorld* World = GetWorld();
	const AAisle_RushGameState* GS = World ? World->GetGameState<AAisle_RushGameState>() : nullptr;
	if (!GS)
	{
		return;
	}

	// Top-center match timer / phase badge
	FString TimerText;
	FLinearColor TimerColor = FLinearColor::White;
	switch (GS->MatchPhase)
	{
	case EAisleMatchPhase::Countdown:
		TimerText = FString::Printf(TEXT("START IN %d"), FMath::CeilToInt(GS->CountdownTime));
		TimerColor = FLinearColor(1.0f, 0.85f, 0.2f, 1.0f);
		break;
	case EAisleMatchPhase::InProgress:
		TimerText = GS->GetFormattedRemainingTime();
		TimerColor = (GS->RemainingTime <= 15.0f) ? FLinearColor(1.0f, 0.35f, 0.35f, 1.0f) : FLinearColor::White;
		break;
	case EAisleMatchPhase::Finished:
		TimerText = TEXT("TIME UP!");
		TimerColor = FLinearColor(1.0f, 0.85f, 0.2f, 1.0f);
		break;
	}

	const float TimerScale = 1.6f;
	float TimerW = 0.0f;
	float TimerH = 0.0f;
	GetTextSize(TimerText, TimerW, TimerH, Font, TimerScale);
	const float TimerBoxW = TimerW + 32.0f;
	const float TimerBoxH = TimerH + 14.0f;
	DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.80f), CenterX - TimerBoxW * 0.5f, 16.0f, TimerBoxW, TimerBoxH);
	DrawText(TimerText, TimerColor, CenterX - TimerW * 0.5f, 23.0f, Font, TimerScale, false);

	// Top-right live leaderboard (ranked by highest TotalPrice)
	const TArray<FAisleCompetitorScore> Ranked = GS->GetLeaderboardSorted();
	if (Ranked.Num() > 0)
	{
		const float PanelW = 240.0f;
		const float RowH = 26.0f;
		const float HeaderH = 28.0f;
		const float PanelH = HeaderH + Ranked.Num() * RowH + 10.0f;
		const float PanelX = Canvas->ClipX - PanelW - 20.0f;
		const float PanelY = 16.0f;

		DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.78f), PanelX, PanelY, PanelW, PanelH);
		DrawText(TEXT("LEADERBOARD ($)"), FLinearColor(1.0f, 0.85f, 0.25f, 1.0f), PanelX + 12.0f, PanelY + 6.0f, Font, 0.95f, false);

		for (int32 i = 0; i < Ranked.Num(); ++i)
		{
			const FAisleCompetitorScore& Entry = Ranked[i];
			const float RowY = PanelY + HeaderH + i * RowH + 4.0f;
			const FLinearColor RowColor = Entry.bIsPlayer
				? FLinearColor(0.35f, 0.95f, 1.0f, 1.0f)
				: (i == 0 ? FLinearColor(1.0f, 0.85f, 0.35f, 1.0f) : FLinearColor::White);

			const FString RowLabel = FString::Printf(TEXT("%d. %s"), i + 1, *Entry.CompetitorName);
			const FString PriceLabel = FString::Printf(TEXT("$%.2f"), Entry.TotalPrice);

			float PriceW = 0.0f;
			float PriceH = 0.0f;
			GetTextSize(PriceLabel, PriceW, PriceH, Font, 0.95f);

			DrawText(RowLabel, RowColor, PanelX + 12.0f, RowY, Font, 0.95f, false);
			DrawText(PriceLabel, RowColor, PanelX + PanelW - PriceW - 12.0f, RowY, Font, 0.95f, false);
		}
	}

	// Center results banner when the match finishes
	if (GS->MatchPhase == EAisleMatchPhase::Finished)
	{
		const float CenterY = Canvas->ClipY * 0.5f;
		const float CardW = 360.0f;
		const float CardH = 120.0f + Ranked.Num() * 26.0f;
		const float CardX = CenterX - CardW * 0.5f;
		const float CardY = CenterY - CardH * 0.5f;

		DrawRect(FLinearColor(0.03f, 0.05f, 0.09f, 0.92f), CardX, CardY, CardW, CardH);
		DrawRect(FLinearColor(1.0f, 0.85f, 0.2f, 1.0f), CardX, CardY, CardW, 3.0f);

		const FString Title = GS->bIsDraw
			? FString::Printf(TEXT("DRAW!  ($%.2f)"), GS->WinnerPrice)
			: FString::Printf(TEXT("WINNER: %s  ($%.2f)"), *GS->WinnerName, GS->WinnerPrice);

		float TitleW = 0.0f;
		float TitleH = 0.0f;
		GetTextSize(Title, TitleW, TitleH, Font, 1.3f);
		DrawText(Title, FLinearColor(1.0f, 0.85f, 0.2f, 1.0f), CenterX - TitleW * 0.5f, CardY + 20.0f, Font, 1.3f, false);

		float ListY = CardY + 62.0f;
		for (int32 i = 0; i < Ranked.Num(); ++i)
		{
			const FAisleCompetitorScore& Entry = Ranked[i];
			const FLinearColor RowColor = Entry.bIsPlayer ? FLinearColor(0.35f, 0.95f, 1.0f, 1.0f) : FLinearColor::White;
			const FString Line = FString::Printf(TEXT("%d. %s   —   $%.2f (%d items)"), i + 1, *Entry.CompetitorName, Entry.TotalPrice, Entry.ItemCount);
			float LW = 0.0f;
			float LH = 0.0f;
			GetTextSize(Line, LW, LH, Font, 0.95f);
			DrawText(Line, RowColor, CenterX - LW * 0.5f, ListY, Font, 0.95f, false);
			ListY += 26.0f;
		}

		const FString Hint = TEXT("Press [R] to Restart Match");
		float HW = 0.0f;
		float HH = 0.0f;
		GetTextSize(Hint, HW, HH, Font, 1.0f);
		DrawText(Hint, FLinearColor(0.8f, 0.85f, 0.9f, 1.0f), CenterX - HW * 0.5f, CardY + CardH - 36.0f, Font, 1.0f, false);
	}
}

void AAisle_RushHUD::DrawFloatingCartPrices(UFont* Font)
{
	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayerController();
	if (!World || !PC || !Canvas)
	{
		return;
	}

	FVector CamLoc;
	FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);
	const FVector CamForward = CamRot.Vector();

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* CartActor = *It;
		if (!IsValid(CartActor))
		{
			continue;
		}

		const UCartScoreTrackerComponent* Tracker = CartActor->FindComponentByClass<UCartScoreTrackerComponent>();
		if (!Tracker)
		{
			continue;
		}

		const FVector WorldPos = CartActor->GetActorLocation() + FVector(0.0f, 0.0f, CartPriceHeightOffset);
		const FVector ToCart = WorldPos - CamLoc;
		const float Dist = ToCart.Size();

		// Skip carts behind this camera or too far away
		if (Dist > MaxCartPriceDistance || FVector::DotProduct(CamForward, ToCart) <= 0.0f)
		{
			continue;
		}

		// Official split-screen-safe projection: returns coordinates strictly relative to THIS player's viewport half
		FVector2D ScreenPos;
		if (!PC->ProjectWorldLocationToScreen(WorldPos, ScreenPos, true))
		{
			continue;
		}

		// Keep strictly inside this player's split-screen viewport bounds
		if (ScreenPos.X < 0.0f || ScreenPos.X > Canvas->ClipX || ScreenPos.Y < 0.0f || ScreenPos.Y > Canvas->ClipY)
		{
			continue;
		}

		const FString Label = FString::Printf(TEXT("$%.0f"), Tracker->CurrentTotalPrice);
		float TW = 0.0f;
		float TH = 0.0f;
		GetTextSize(Label, TW, TH, Font, CartPriceScale);

		const bool bIsMyCart = (Tracker->OwnerPlayer.Get() == PC->GetPawn());
		const FLinearColor AccentColor = bIsMyCart
			? FLinearColor(0.25f, 0.95f, 1.0f, 1.0f)
			: FLinearColor(1.0f, 0.82f, 0.2f, 1.0f);

		const float PadX = 10.0f;
		const float PadY = 4.0f;
		const float BoxW = TW + PadX * 2.0f;
		const float BoxH = TH + PadY * 2.0f;
		const float BoxX = ScreenPos.X - BoxW * 0.5f;
		const float BoxY = ScreenPos.Y - BoxH * 0.5f;

		DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.78f), BoxX, BoxY, BoxW, BoxH);
		DrawText(Label, AccentColor, BoxX + PadX, BoxY + PadY, Font, CartPriceScale, false);
	}
}
