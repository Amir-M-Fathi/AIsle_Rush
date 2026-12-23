// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushHUD.h"
#include "Aisle_RushCharacter.h"
#include "GrabComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"

AAisle_RushHUD::AAisle_RushHUD()
{
}

void AAisle_RushHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!bShowCrosshair || !Canvas)
	{
		return;
	}

	const float CenterX = Canvas->ClipX * 0.5f;
	const float CenterY = Canvas->ClipY * 0.5f;

	bool bIsLookingAtGrabbable = false;
	FText ProductName;

	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const AAisle_RushCharacter* Character = Cast<AAisle_RushCharacter>(PC->GetPawn()))
		{
			if (const UGrabComponent* GrabComp = Character->GetGrabComponent())
			{
				if (GrabComp->IsLookingAtGrabbable())
				{
					bIsLookingAtGrabbable = true;
					ProductName = GrabComp->GetLookAtProductName();
				}
			}
		}
	}

	const float CurrentRadius = bIsLookingAtGrabbable ? HoverDotSize : DotSize;
	const FLinearColor DotColor = bIsLookingAtGrabbable ? HoverDotColor : NormalDotColor;

	// Draw a crisp small circle with a subtle dark outline so it stays visible on bright surfaces
	const FVector2D CenterPos(CenterX, CenterY);
	const float OutlineRadius = CurrentRadius + 1.2f;
	Canvas->K2_DrawPolygon(nullptr, CenterPos, FVector2D(OutlineRadius, OutlineRadius), 24, FLinearColor(0.0f, 0.0f, 0.0f, 0.6f));
	Canvas->K2_DrawPolygon(nullptr, CenterPos, FVector2D(CurrentRadius, CurrentRadius), 24, DotColor);

	if (bIsLookingAtGrabbable && !ProductName.IsEmpty())
	{
		UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
		if (Font)
		{
			const FString TextStr = ProductName.ToString();
			float TextWidth = 0.0f;
			float TextHeight = 0.0f;
			GetTextSize(TextStr, TextWidth, TextHeight, Font, NameScale);

			const float DrawX = CenterX - (TextWidth * 0.5f);
			const float DrawY = CenterY + NameYOffset;

			// Dark shadow for crisp readability
			DrawText(TextStr, FLinearColor(0.0f, 0.0f, 0.0f, 0.8f), DrawX + 1.5f, DrawY + 1.5f, Font, NameScale, false);
			DrawText(TextStr, FLinearColor::White, DrawX, DrawY, Font, NameScale, false);
		}
	}

	// Draw live countdown timers for active status effects (SpeedBoost, Shield, Stun)
	if (const APlayerController* PC = GetOwningPlayerController())
	{
		if (const AAisle_RushCharacter* Character = Cast<AAisle_RushCharacter>(PC->GetPawn()))
		{
			if (UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr)
			{
				struct FStatusBadge
				{
					FString Label;
					FLinearColor Color;
				};

				TArray<FStatusBadge> Badges;

				const float SpeedTime = Character->GetRemainingSpeedBoostTime();
				if (SpeedTime > 0.0f)
				{
					Badges.Add({ FString::Printf(TEXT("SPEED %.1fX  %.1fs"), Character->GetActiveSpeedMultiplier(), SpeedTime), FLinearColor(1.0f, 0.88f, 0.2f, 1.0f) });
				}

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
