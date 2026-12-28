// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushHUD.h"
#include "Aisle_RushCharacter.h"
#include "Aisle_RushGameState.h"
#include "CartScoreTrackerComponent.h"
#include "GrabComponent.h"
#include "ProductItem.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace AisleTicket
{
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(21, 20, 22));
	const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(255, 248, 226));
	const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(255, 199, 22));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(213, 12, 39));
	const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(199, 192, 176));
	const FLinearColor Shadow(0.f, 0.f, 0.f, 0.38f);

	float Unit(float W, float H)
	{
		return FMath::Min(FMath::Min(W / 336.f, H / 320.f), FMath::Clamp(H / 640.f, 0.84f, 1.55f));
	}

	void Label(AHUD& HUD, UFont* Font, const FString& Text, FLinearColor Color,
		float X, float Y, float W, float H)
	{
		float TW = 0.f, TH = 0.f;
		HUD.GetTextSize(Text, TW, TH, Font, 1.f);
		if (TW <= 0.f || TH <= 0.f) return;
		const float Scale = FMath::Min(W / TW, H / TH);
		const float Left = X + (W - TW * Scale) * .5f;
		const float Top = Y + (H - TH * Scale) * .5f;
		HUD.DrawText(Text, Color, Left, Top, Font, Scale, false);
		if (H >= 14.f) HUD.DrawText(Text, Color, Left+H*.035f, Top, Font, Scale, false);
	}

	void Triangle(TArray<FCanvasUVTri>& Tris, FVector2D A, FVector2D B, FVector2D C, FLinearColor Tint)
	{
		FCanvasUVTri T{};
		T.V0_Pos = A; T.V1_Pos = B; T.V2_Pos = C;
		T.V0_UV = T.V1_UV = T.V2_UV = FVector2D::ZeroVector;
		T.V0_Color = T.V1_Color = T.V2_Color = Tint;
		Tris.Add(T);
	}

	void Tag(UCanvas* Surface, float X, float Y, float W, float H, FLinearColor Tint, bool Point = false)
	{
		const float D = H * .2f;
		const FVector2D A(X+D,Y), B(X+W,Y), C(X+W-D,Y+H), E(X,Y+H);
		TArray<FCanvasUVTri> Tris;
		Tris.Reserve(3);
		Triangle(Tris,A,B,C,Tint);
		Triangle(Tris,A,C,E,Tint);
		if (Point) Triangle(Tris,A,E,FVector2D(X-H*.32f,Y+H*.5f),Tint);
		Surface->K2_DrawTriangle(nullptr,Tris);
	}

	FString ProductKey(const AProductItem* Item)
	{
		return Item ? AAisle_RushGameState::MakeShoppingListKey(Item->ProductData) : FString();
	}

	void DrawSlots(AHUD& HUD, UCanvas* Surface, UFont* Font, const AAisle_RushCharacter& Player,
		float Center, float Top, float S)
	{
		const UGrabComponent* Grab = Player.GetGrabComponent();
		const UPrimitiveComponent* Held = Grab ? Grab->GetGrabbedComponent() : nullptr;
		const AActor* InHand = IsValid(Held) ? Held->GetOwner() : nullptr;

		for (int32 I = 0; I < 2; ++I)
		{
			const bool Active = Player.GetActiveInventorySlot() == I && IsValid(InHand);
			const AActor* Item = Active ? InHand : Player.GetInventorySlotItem(I);
			const AProductItem* Product = Cast<AProductItem>(Item);
			UTexture2D* Icon = Product ? Product->ProductData.Icon : nullptr;
			const FLinearColor Accent = Active ? Red : (Item ? Gold : Muted);
			const float X = Center + (I == 0 ? -155.f : 5.f) * S;
			auto Box = [&](FLinearColor Tint, float DX, float DY, float W, float H)
			{
				Tag(Surface, X + DX*S, Top + DY*S, W*S, H*S, Tint);
			};
			Box(Shadow, 2, 4, 150, 66);
			Box(Accent, 0, 0, 150, 66);
			Box(Ink, 2, 2, 146, 62);
			Box(Accent, 9, 0, 22, 22);
			Label(HUD, Font, I == 0 ? TEXT("1") : TEXT("2"), Active ? Paper : Ink, X+9*S, Top + 3*S, 22*S, 16*S);

			const bool HasIcon = IsValid(Icon);
			if (HasIcon)
			{
				HUD.DrawTexture(Icon, X + 29*S, Top + 7*S, 52*S, 52*S, 0.f, 0.f, 1.f, 1.f,
					FLinearColor::White, BLEND_Translucent);
			}
			FString Name;
			if (Product && Product->ProductData.EffectType == EProductEffectType::Shield) Name = TEXT("SHIELD");
			else if (Product && Product->ProductData.EffectType == EProductEffectType::Stun) Name = TEXT("STUN");
			else if (Item) Name = Active ? (Product ? Product->GetDisplayName().ToString().ToUpper() : TEXT("ITEM"))
				: Player.GetInventorySlotName(I).ToString().ToUpper();
			if (Name.IsEmpty()) Name = Item ? TEXT("ITEM") : TEXT("EMPTY");

			const float Left = X + (HasIcon ? 81.f : 24.f)*S;
			const float Width = (HasIcon ? 57.f : 110.f)*S;
			Label(HUD, Font, Name, Item ? Paper : Muted, Left, Top + (Item ? 14.f : 26.f)*S, Width, 16*S);
			if (Item)
			{
				Label(HUD, Font, Active ? TEXT("IN HAND") : TEXT("READY"), Active ? Gold : Accent, Left, Top + 37*S, Width, 12*S);
			}
		}
	}
}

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
	UFont* Font = ReceiptFont ? ReceiptFont.Get() : (GEngine ? GEngine->GetLargeFont() : nullptr);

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
		AisleTicket::Gold,
		AisleTicket::Red,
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

	// GTA-style red X around the crosshair when a thrown stun item hits a rival
	DrawStunHitmarker(CenterPos);

	// Power Charge Bar directly below crosshair while holding Right-Click
	if (bIsChargingThrow)
	{
		constexpr float BarW = 120.0f;
		constexpr float BarH = 8.0f;
		const float BarX = CenterX - (BarW * 0.5f);
		const float BarY = CenterY + 18.0f;

		DrawRect(AisleTicket::Ink, BarX - 2.0f, BarY - 2.0f, BarW + 4.0f, BarH + 4.0f);
		DrawRect(ChargeColor, BarX, BarY, BarW * ChargeRatio, BarH);

		if (Font && ChargeRatio >= 0.98f)
		{
			const FString FullText = TEXT("MAX POWER!");
			float TW = 0.0f, TH = 0.0f;
			GetTextSize(FullText, TW, TH, Font, 0.85f);
			DrawText(FullText, FLinearColor(1.0f, 0.2f, 0.15f, 1.0f), CenterX - TW * 0.5f, BarY + BarH + 6.0f, Font, 0.85f, false);
		}
	}

	if (bIsLookingAtGrabbable && !bIsChargingThrow && !ProductName.IsEmpty() && Font)
	{
		const FString TextStr = (HoveredPrice > 0.0f)
			? FString::Printf(TEXT("%s  ($%.2f)"), *ProductName.ToString(), HoveredPrice)
			: ProductName.ToString();
		const float Fit = AisleTicket::Unit(Canvas->ClipX, Canvas->ClipY);
		const float Base = CenterY + 36.f*Fit;
		const bool ShowKey = !GrabHintKey.IsEmpty();
		AisleTicket::Tag(Canvas, CenterX-132*Fit, Base, 264*Fit, 38*Fit, FLinearColor(0.008f,0.008f,0.008f,.88f));
		if (ShowKey)
		{
			AisleTicket::Tag(Canvas,CenterX-118*Fit,Base+5*Fit,32*Fit,28*Fit,AisleTicket::Paper);
			AisleTicket::Label(*this,Font,GrabHintKey,AisleTicket::Ink,CenterX-114*Fit,Base+9*Fit,24*Fit,20*Fit);
		}
		AisleTicket::Label(*this,Font,FString(TEXT("GRAB ")) + TextStr.ToUpper(),AisleTicket::Paper,
			CenterX-(ShowKey ? 79.f : 116.f)*Fit,Base+8*Fit,(ShowKey ? 194.f : 232.f)*Fit,22*Fit);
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

				const float HudScale = AisleTicket::Unit(Canvas->ClipX, Canvas->ClipY);
				const float SlotTop = Canvas->ClipY - 86.f * HudScale;
				float DrawY = SlotTop - 10.f * HudScale;
				const float BadgeScale = .8f * HudScale;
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

					DrawRect(AisleTicket::Ink, BoxX, BoxY, BoxW, BoxH);
					DrawText(Badge.Label, Badge.Color, BoxX + PadX, BoxY + PadY, Font, BadgeScale, false);

					DrawY -= (BoxH + 8.0f);
				}

				AisleTicket::DrawSlots(*this, Canvas, Font, *Character, CenterX, SlotTop, HudScale);
			}
		}
	}
}

void AAisle_RushHUD::TriggerStunHitmarker()
{
	if (const UWorld* World = GetWorld())
	{
		StunHitmarkerEndTime = World->GetTimeSeconds() + FMath::Max(0.05f, StunHitmarkerDuration);
	}
}

void AAisle_RushHUD::DrawStunHitmarker(const FVector2D& CenterPos)
{
	if (!bShowStunHitmarker || !Canvas || StunHitmarkerEndTime <= 0.0f)
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Remaining = StunHitmarkerEndTime - World->GetTimeSeconds();
	if (Remaining <= 0.0f)
	{
		StunHitmarkerEndTime = -1.0f;
		return;
	}

	const float Duration = FMath::Max(0.05f, StunHitmarkerDuration);
	const float Alpha = FMath::Clamp(Remaining / Duration, 0.0f, 1.0f);
	const float Pop = FMath::Pow(Alpha, 0.6f);

	const float Gap = StunHitmarkerGap + StunHitmarkerPopDistance * Pop;
	const float Length = StunHitmarkerLength;
	const float Thickness = StunHitmarkerThickness;

	FLinearColor LineColor = StunHitmarkerColor;
	LineColor.A *= Alpha;

	const FLinearColor ShadowColor(0.0f, 0.0f, 0.0f, 0.35f * Alpha);

	const FVector2D Dirs[4] = {
		FVector2D( 0.7071f,  0.7071f),
		FVector2D(-0.7071f,  0.7071f),
		FVector2D( 0.7071f, -0.7071f),
		FVector2D(-0.7071f, -0.7071f)
	};

	for (const FVector2D& Dir : Dirs)
	{
		const FVector2D Start = CenterPos + Dir * Gap;
		const FVector2D End = CenterPos + Dir * (Gap + Length);

		DrawLine(Start.X, Start.Y, End.X, End.Y, ShadowColor, Thickness + 0.8f);
		DrawLine(Start.X, Start.Y, End.X, End.Y, LineColor, Thickness);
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

	FString TimerText;
	switch (GS->MatchPhase)
	{
	case EAisleMatchPhase::Countdown:
		TimerText = FString::Printf(TEXT("START IN %d"), FMath::CeilToInt(GS->CountdownTime));
		break;
	case EAisleMatchPhase::InProgress:
		TimerText = GS->GetFormattedRemainingTime();
		break;
	case EAisleMatchPhase::Finished:
		TimerText = GS->bWonByTargetPrice ? GS->GetFormattedRemainingTime() : TEXT("00:00");
		break;
	}

	using namespace AisleTicket;
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float S = FMath::Min(W / 760.f, H / 580.f);
	if (S <= 0.f) return;
	const APlayerController* OwnerPC = GetOwningPlayerController();
	const APawn* Me = OwnerPC ? OwnerPC->GetPawn() : nullptr;
	float Mine = 0.f, Rival = 0.f;
	bool HasRival = false;
	for (const FAisleCompetitorScore& Entry : GS->Competitors)
	{
		if (!Entry.ActorRef.IsValid()) continue;
		if (Entry.ActorRef.Get() == Me) Mine = Entry.TotalPrice;
		else if (Entry.bIsPlayer)
		{
			HasRival = true;
			Rival = FMath::Max(Rival, Entry.TotalPrice);
		}
	}
	const float Now = World->GetTimeSeconds();
	if (!ReceiptCart.IsValid() || ReceiptCart->OwnerPlayer.Get() != Me)
	{
		ReceiptCart.Reset();
		if (Me && Now >= NextCartSearch)
		{
			NextCartSearch = Now + .5f;
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				UCartScoreTrackerComponent* Found = It->FindComponentByClass<UCartScoreTrackerComponent>();
				if (Found && Found->OwnerPlayer.Get() == Me) { ReceiptCart = Found; break; }
			}
		}
	}
	if (ReceiptCart.IsValid()) Mine = ReceiptCart->CurrentTotalPrice;

	// Shared random shopping list from GameState (identical for both players).
	const TArray<FAisleShoppingListItem>& ShoppingList = GS->ShoppingList;
	TSet<FString> Collected;
	if (ReceiptCart.IsValid())
	{
		for (const auto& Ref : ReceiptCart->GetReceiptItems())
		{
			if (const AProductItem* P = Ref.Get())
			{
				const FString Key = ProductKey(P);
				if (!Key.IsEmpty())
				{
					Collected.Add(Key);
				}
			}
		}
	}
	auto TextBox = [&](const FString& Str, FLinearColor Tint, float X, float Y, float Width, float Height)
	{
		Label(*this,Font,Str,Tint,X,Y*S,Width*S,Height*S);
	};
	const float L = 14*S;
	const float R = W - 184*S;
	const float Bottom = 51.f + 27.f*ShoppingList.Num();
	DrawRect(Shadow,L+3*S,16*S,176*S,(Bottom-10)*S);
	DrawRect(Paper,L,12*S,176*S,(Bottom-12)*S);
	TArray<FCanvasUVTri> Teeth;
	for (int32 I=0; I<11; ++I)
	{
		const float X = L+16*I*S;
		Triangle(Teeth,{X,(Bottom-.5f)*S},{X+16*S,(Bottom-.5f)*S},{X+8*S,(Bottom+6)*S},Paper);
	}
	Canvas->K2_DrawTriangle(nullptr,Teeth);
	int32 Done = 0;
	for (const FAisleShoppingListItem& Entry : ShoppingList)
	{
		if (Collected.Contains(Entry.Key)) ++Done;
	}
	TextBox(TEXT("SHOPPING LIST"),Ink,L+7*S,20,119,17);
	TextBox(FString::Printf(TEXT("%d/%d"),Done,ShoppingList.Num()),Ink,L+129*S,20,40,17);
	DrawRect(Ink,L+8*S,41*S,160*S,2*S);
	bool Next = true;
	const FLinearColor Green = FLinearColor::FromSRGBColor(FColor(39,118,32));
	for (int32 I=0; I<ShoppingList.Num(); ++I)
	{
		const FAisleShoppingListItem& Entry = ShoppingList[I];
		const float Y = 47.f + 27.f*I;
		const bool Checked = Collected.Contains(Entry.Key);
		if (!Checked && Next)
		{
			DrawRect(Gold,L+5*S,Y*S,166*S,25*S);
			Next = false;
		}
		if (UTexture2D* Pic = Entry.Icon.Get())
			DrawTexture(Pic,L+8*S,(Y+1)*S,23*S,23*S,0,0,1,1);
		else TextBox(FString::FromInt(I+1),Ink,L+9*S,Y+5,18,14);
		const FString DisplayTitle = Entry.DisplayName.IsEmpty() ? Entry.Key : Entry.DisplayName.ToString();
		TextBox(DisplayTitle,Ink,L+33*S,Y+4,108,17);
		const float BX = L+148*S;
		DrawRect(Checked ? Green : Ink,BX,(Y+4)*S,17*S,17*S);
		if (Checked)
		{
			DrawLine(BX+3*S,(Y+12)*S,BX+7*S,(Y+16)*S,Paper,2.4f*S);
			DrawLine(BX+7*S,(Y+16)*S,BX+14*S,(Y+8)*S,Paper,2.4f*S);
			DrawLine(L+33*S,(Y+12)*S,L+141*S,(Y+14)*S,Green,2*S);
		}
		else DrawRect(Paper,BX+2*S,(Y+6)*S,13*S,13*S);
	}
	const bool Urgent = GS->MatchPhase == EAisleMatchPhase::InProgress && GS->RemainingTime <= 15.f;
	Tag(Canvas,CenterX-89*S,12*S,178*S,55*S,Urgent ? Red : Ink);
	TextBox(TimerText,Paper,CenterX-72*S,16,144,45);
	Tag(Canvas,CenterX-66*S,70*S,139*S,30*S,Red,true);
	Canvas->K2_DrawPolygon(nullptr,FVector2D(CenterX-63*S,85*S),FVector2D(3*S,3*S),12,Paper);
	TextBox(FString::Printf(TEXT("TARGET $%.0f"),GS->TargetPrice),Paper,CenterX-53*S,75,118,19);
	const float Progress = GS->TargetPrice > 0.f ? FMath::Clamp(Mine/GS->TargetPrice,0.f,1.f) : 0.f;
	DrawRect(Paper,CenterX-81*S,104*S,162*S,14*S);
	DrawRect(Ink,CenterX-80*S,105*S,160*S,12*S);
	DrawRect(Gold,CenterX-78*S,107*S,156*S*Progress,8*S);
	Tag(Canvas,R+14*S,12*S,123*S,24*S,Ink);
	TextBox(TEXT("CART TOTAL"),Paper,R+21*S,16,109,16);
	Tag(Canvas,R,35*S,170*S,32*S,Gold);
	TextBox(TEXT("YOU"),Ink,R+7*S,41,53,19);
	TextBox(FString::Printf(TEXT("$%.2f"),Mine),Ink,R+63*S,39,97,23);
	if (HasRival)
	{
		Tag(Canvas,R-4*S,68*S,170*S,32*S,Ink);
		TextBox(TEXT("RIVAL"),Paper,R+4*S,74,55,18);
		TextBox(FString::Printf(TEXT("$%.2f"),Rival),Paper,R+59*S,72,97,23);
	}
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
		: ((GS->bWonByTargetPrice && GS->ShoppingList.Num() > 0)
			? FString::Printf(TEXT("%s completed list & reached $%.0f"), *GS->WinnerName, GS->WinnerPrice)
			: FString::Printf(TEXT("%s reached $%.0f"), *GS->WinnerName, GS->WinnerPrice));

	const float CenterY = Canvas->ClipY * 0.5f;
	const float CardW = 340.0f;
	const float CardH = 110.0f;
	const float CardX = CenterX - CardW * 0.5f;
	const float CardY = CenterY - CardH * 0.5f;
	const FLinearColor AccentColor = GS->bIsDraw
		? AisleTicket::Paper
		: (bIAmWinner ? AisleTicket::Gold : AisleTicket::Red);

	DrawRect(AisleTicket::Ink, CardX, CardY, CardW, CardH);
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

		DrawRect(AisleTicket::Ink, CardX, CardY, CardW, CardH);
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
