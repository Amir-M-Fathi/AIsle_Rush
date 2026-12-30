// Copyright Epic Games, Inc. All Rights Reserved.

#include "Aisle_RushHUD.h"
#include "Aisle_RushCharacter.h"
#include "Aisle_RushGameState.h"
#include "CartScoreTrackerComponent.h"
#include "GrabComponent.h"
#include "ProductItem.h"
#include "Components/PrimitiveComponent.h"
#include "Components/CapsuleComponent.h"
#include "CollisionQueryParams.h"
#include "HAL/IConsoleManager.h"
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
		const FProductData& Data = Item->ProductData;
		return Data.ProductId.IsNone() ? Data.DisplayName.ToString().ToUpper() : Data.ProductId.ToString();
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

namespace AisleStunStars
{
	static TAutoConsoleVariable<float> DownCm(
		TEXT("Aisle.StunDown"), 44.f,
		TEXT("Lower the orbit by this many world centimeters relative to the original placement."));
	static TAutoConsoleVariable<float> SizeMultiplier(
		TEXT("Aisle.StunSize"), 1.5f,
		TEXT("Scale the stun orbit and stars together. 1 = original."));

	// Three gold stars on a lavender orbit. Screen coordinates are local to each player.
	void Star(TArray<FCanvasUVTri>& Batch, FVector2D At, float Radius, float Roll)
	{
		const FLinearColor Edge = FLinearColor::FromSRGBColor(FColor(89,39,112));
		const FLinearColor Honey = FLinearColor::FromSRGBColor(FColor(255,144,12));
		const FLinearColor Light = FLinearColor::FromSRGBColor(FColor(255,242,112));
		for (int32 Layer = 0; Layer < 2; ++Layer)
		{
			const float R = Radius * (Layer == 0 ? 1.f : .80f);
			FVector2D Points[10];
			for (int32 I = 0; I < 10; ++I)
			{
				const float Angle = Roll - PI*.5f + I*PI*.2f;
				const float Arm = R * ((I%2) ? .52f : 1.f);
				Points[I] = At + FVector2D(Arm*FMath::Cos(Angle),Arm*FMath::Sin(Angle));
			}
			for (int32 I = 0; I < 10; ++I)
			{
				const FLinearColor Face = (I%2) ? Honey : Light;
				AisleTicket::Triangle(Batch,At,Points[I],Points[(I+1)%10],Layer == 0 ? Edge : Face);
			}
		}
	}

	void Orbit(TArray<FCanvasUVTri>& Batch, FVector2D Center, float Width, float Time, float Remaining)
	{
		const float Fade = FMath::Clamp(Remaining/.16f,0.f,1.f);
		const float Phase = Time*5.4f;
		const FLinearColor Trail(.66f,.32f,1.f,.88f*Fade);
		auto Point = [&](float A, float R)
		{
			return Center + FVector2D(Width*R*FMath::Cos(A),Width*R*.265f*FMath::Sin(A));
		};
		for (int32 I=0; I<3; ++I)
		{
			const float A = Phase + I*(2.f*PI/3.f);
			for (int32 J=0; J<12; ++J)
			{
				const float T = A-1.6f+J*.13f;
				const float D = .004f+.0035f*J;
				const FVector2D P = Point(T,1.f-D), Q = Point(T,1.f+D);
				const FVector2D U = Point(T+.13f,1.f+D+.0035f), V = Point(T+.13f,1.f-D-.0035f);
				AisleTicket::Triangle(Batch,P,Q,U,Trail);
				AisleTicket::Triangle(Batch,P,U,V,Trail);
			}
		}
		for (int32 I=0; I<3; ++I)
		{
			const float A = Phase + I*(2.f*PI/3.f);
			Star(Batch,Point(A,1.f),Width*(.39f+.06f*FMath::Sin(A))*Fade,A*.7f);
		}
	}

	void Draw(UCanvas* Surface, APlayerController* Viewer)
	{
		if (!Viewer || !Viewer->GetWorld()) return;
		UWorld* Scene = Viewer->GetWorld();
		FVector Eye;
		FRotator Facing;
		Viewer->GetPlayerViewPoint(Eye,Facing);
		const float Time = Scene->GetTimeSeconds();
		const float Scale = AisleTicket::Unit(Surface->ClipX,Surface->ClipY);
		if (Scale <= 0.f) return;
		for (TActorIterator<AAisle_RushCharacter> It(Scene); It; ++It)
		{
			AAisle_RushCharacter* Target = *It;
			if (!IsValid(Target) || Target == Viewer->GetViewTarget() || Target->IsHidden()) continue;
			const float Left = Target->GetRemainingStunTime();
			if (Left <= 0.f) continue;
			const UCapsuleComponent* Body = Target->GetCapsuleComponent();
			if (!Body) continue;
			const float HalfHeight = Body->GetScaledCapsuleHalfHeight();
			const FVector Head = Body->GetComponentLocation() + FVector(0,0,HalfHeight);
			// Measure projected height separately so moving the orbit cannot shrink it.
			const float Down = FMath::Clamp(DownCm.GetValueOnGameThread(),-80.f,120.f);
			const float Size = FMath::Clamp(SizeMultiplier.GetValueOnGameThread(),.4f,3.f);
			const FVector Anchor = Head + FVector(0,0,HalfHeight*(.31f+.025f*FMath::Sin(Time*7.f))-Down);
			if (FVector::DotProduct(Anchor-Eye,Facing.Vector()) <= 0.f) continue;
			FVector2D Pixel, Base, Reference;
			if (!Viewer->ProjectWorldLocationToScreen(Anchor,Pixel,true) ||
				!Viewer->ProjectWorldLocationToScreen(Head,Base,true) ||
				!Viewer->ProjectWorldLocationToScreen(Head+FVector(0,0,HalfHeight*.31f),Reference,true)) continue;
			const float Gap = static_cast<float>((Reference-Base).Size());
			if (Gap < 3.f) continue;
			const float Width = Size*FMath::Clamp(Gap*1.12f,12.f*Scale,56.f*Scale);
			if (Pixel.X < Width*1.46 || Pixel.X > Surface->ClipX-Width*1.46 ||
				Pixel.Y < Width*.73 || Pixel.Y > Surface->ClipY-Width*.73) continue;
			FCollisionQueryParams Query;
			Query.AddIgnoredActor(Target);
			if (Viewer->GetPawn()) Query.AddIgnoredActor(Viewer->GetPawn());
			if (Scene->LineTraceTestByChannel(Eye,Anchor,ECC_Visibility,Query)) continue;
			TArray<FCanvasUVTri> Batch;
			Batch.Reserve(132);
			Orbit(Batch,Pixel,Width,Time,Left);
			Surface->K2_DrawTriangle(nullptr,Batch);
		}
	}
}

namespace AisleShieldView
{
	static TAutoConsoleVariable<float> Strength(TEXT("Aisle.ShieldScreen"), .75f,
		TEXT("Shield tint for each shielded player's viewport, 0 to 2."));
	static TAutoConsoleVariable<float> CenterTint(TEXT("Aisle.ShieldCenter"), 0.f,
		TEXT("Shield center opacity before strength multiplier, 0 to 0.3."));

	static TAutoConsoleVariable<float> HexStrength(TEXT("Aisle.ShieldHex"),1.f,
		TEXT("Expiry honeycomb on the owner's screen. 0 = off; maximum 2."));

	void DrawCells(AHUD& HUD, float W, float H, float Left, float Amount)
	{
		const float Power = FMath::Clamp(HexStrength.GetValueOnGameThread(),0.f,2.f);
		if (Power <= 0.f || Left > .55f || Left <= 0.f) return;
		const float Phase = 1.f-Left/.55f;
		const float Short = FMath::Min(W,H);
		const float R = FMath::Max(12.f,Short*.045f);
		const float StepY = R*1.7320508f;
		const float Stroke = FMath::Max(1.f,R*.058f);
		constexpr float X[7] = {1,.5f,-.5f,-1,-.5f,.5f,1};
		constexpr float Y[7] = {0,.8660254f,.8660254f,0,-.8660254f,-.8660254f,0};
		for (int32 Col=0; Col*1.5f*R < W; ++Col)
		{
			const float CX = (Col*1.5f+.25f)*R;
			for (int32 Row=0; Row*StepY < H; ++Row)
			{
				const float CY = (Row+.25f+.5f*(Col%2))*StepY;
				const float Dist = FMath::Min(FMath::Min(CX,W-CX),FMath::Min(CY,H-CY));
				const float Depth = FMath::Clamp(Dist/(Short*.205f),0.f,1.f);
				if (Depth >= 1.f) continue;
				const float Noise = ((Col*73+Row*37+Row*Col*11)%101)*.01f;
				const float Start = .21f*Depth+.11f*Noise;
				const float Show = FMath::Clamp((Phase-Start)/.20f,0.f,1.f);
				const float Gone = FMath::Clamp((Phase-.47f-.28f*Noise-.07f*Depth)/.18f,0.f,1.f);
				const float Alpha = FMath::Clamp(.91f*Power*Amount*Show*(1.f-Gone)*(1.f-Depth*Depth),0.f,.85f);
				if (Alpha < .01f) continue;
				const float Size = R*(.96f-.32f*Gone);
				for (int32 K=0; K<6; ++K)
				{
					const float AX = CX+Size*X[K], AY = CY+Size*Y[K];
					const float BX = CX+Size*X[K+1], BY = CY+Size*Y[K+1];
					const float Pad = Stroke*1.7f;
					if (AX<Pad || BX<Pad || AY<Pad || BY<Pad || AX>W-Pad || BX>W-Pad || AY>H-Pad || BY>H-Pad) continue;
					HUD.DrawLine(AX,AY,BX,BY,FLinearColor(.01f,.31f,1.f,.26f*Alpha),Stroke*3.f);
					HUD.DrawLine(AX,AY,BX,BY,FLinearColor(.21f,.9f,1.f,Alpha),Stroke);
				}
			}
		}
	}

	void Draw(AHUD& HUD, UCanvas* Surface, APlayerController* Viewer)
	{
		const auto* Player = Viewer ? Cast<AAisle_RushCharacter>(Viewer->GetPawn()) : nullptr;
		if (!IsValid(Player) || Viewer->GetViewTarget() != Player || !Player->HasShield()) return;
		const float Left = Player->GetRemainingShieldTime();
		const float W = Surface->ClipX, H = Surface->ClipY;
		const float Amount = FMath::Clamp(Strength.GetValueOnGameThread(),0.f,2.f);
		if (Left <= 0.f || W <= 0.f || H <= 0.f || Amount <= 0.f) return;
		const float Core = FMath::Clamp(CenterTint.GetValueOnGameThread(),0.f,.3f);
		const float Pulse = Left < 1.f ? .84f+.16f*FMath::Cos(Left*18.849556f) : 1.f;
		const float Gain = Amount*Pulse*FMath::Clamp(Left/.22f,0.f,1.f);


		DrawCells(HUD,W,H,Left,Amount);
		// No geometry over the aiming area unless center tint is explicitly requested.
		if (Core > 0.f)
			HUD.DrawRect(FLinearColor(.01f,.25f,1.f,FMath::Clamp(Core*Gain,0.f,.18f)),0.f,0.f,W,H);

		const int32 Depth = FMath::FloorToInt(FMath::Min(W,H)*.135f);
		if (Depth < 1) return;
		const int32 Steps = FMath::Min(Depth,48);
		for (int32 I=0; I<Steps; ++I)
		{
			const float D = static_cast<float>((Depth*I)/Steps);
			const float Span = static_cast<float>((Depth*(I+1))/Steps)-D;
			const float T = 1.f-static_cast<float>(I)/Steps;
			const float Halo = T*T;
			const float Rim = Halo*Halo*Halo*Halo;
			const float Alpha = FMath::Clamp(Gain*(.19f*Halo+.25f*Rim),0.f,.48f);
			const FLinearColor Color(.008f+.035f*Rim,.28f+.47f*Rim,1.f,Alpha);
			HUD.DrawRect(Color,0.f,D,W,Span);
			HUD.DrawRect(Color,0.f,H-D-Span,W,Span);
			HUD.DrawRect(Color,D,0.f,Span,H);
			HUD.DrawRect(Color,W-D-Span,0.f,Span,H);
		}
	}
}

AAisle_RushHUD::AAisle_RushHUD()
{
}

void AAisle_RushHUD::TriggerStunHitmarker(float Duration)
{
	if (const UWorld* Scene = GetWorld())
	{
		StunMarkerDuration = FMath::Max(Duration, 0.01f);
		StunMarkerUntil = Scene->GetTimeSeconds() + StunMarkerDuration;
	}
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

	AisleShieldView::Draw(*this,Canvas,GetOwningPlayerController());
	AisleStunStars::Draw(Canvas,GetOwningPlayerController());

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


	if (const UWorld* Scene = GetWorld())
	{
		const float Remaining = StunMarkerUntil - Scene->GetTimeSeconds();
		if (Remaining > 0.f)
		{
			const float Alpha = FMath::Clamp(Remaining / StunMarkerDuration, 0.f, 1.f);
			const float Scale = AisleTicket::Unit(Canvas->ClipX, Canvas->ClipY);
			const float Inner = (8.f + 5.f * Alpha * Alpha) * Scale;
			const float Outer = Inner + 7.f * Scale;
			for (int32 I = 0; I < 4; ++I)
			{
				const float DX = (I & 1) ? 1.f : -1.f;
				const float DY = (I & 2) ? 1.f : -1.f;
				const float X0 = CenterX + DX * Inner, Y0 = CenterY + DY * Inner;
				const float X1 = CenterX + DX * Outer, Y1 = CenterY + DY * Outer;
				DrawLine(X0,Y0,X1,Y1,FLinearColor(.1f,.02f,.21f,Alpha),5.f*Scale);
				DrawLine(X0,Y0,X1,Y1,FLinearColor(1.f,.8f,.08f,Alpha),2.5f*Scale);
			}
		}
	}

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

	// Keep the top-left checklist synchronized with the authoritative GameState shopping list.
	if (GS->ShoppingList.Num() > 0)
	{
		bool bListMatches = (ReceiptKeys.Num() == GS->ShoppingList.Num());
		if (bListMatches)
		{
			for (int32 I = 0; I < GS->ShoppingList.Num(); ++I)
			{
				if (ReceiptKeys[I] != GS->ShoppingList[I].Key) { bListMatches = false; break; }
			}
		}
		if (!bListMatches)
		{
			ReceiptKeys.Reset(); ReceiptNames.Reset(); ReceiptIcons.Reset();
			for (const FAisleShoppingListItem& Entry : GS->ShoppingList)
			{
				ReceiptKeys.Add(Entry.Key);
				const FString Title = Entry.DisplayName.ToString();
				ReceiptNames.Add(Title.IsEmpty() ? Entry.Key : Title);
				ReceiptIcons.Add(Entry.Icon);
			}
			bReceiptLocked = true;
		}
	}
	else if (!bReceiptLocked && Now >= NextListSearch)
	{
		NextListSearch = Now + 1.f;
		TMap<FString, AProductItem*> Products;
		for (TActorIterator<AProductItem> It(GetWorld()); It; ++It)
		{
			AProductItem* P = *It;
			if (!IsValid(P) || P->IsHidden() || P->GetPrice() <= 0.f) continue;
			const FString Key = AAisle_RushGameState::MakeShoppingListKey(P->ProductData);
			if (!Key.IsEmpty()) Products.Add(Key,P);
		}
		if (Products.Num())
		{
			ReceiptKeys.Reset(); ReceiptNames.Reset(); ReceiptIcons.Reset();
			Products.GetKeys(ReceiptKeys);
			ReceiptKeys.Sort();
			if (ReceiptKeys.Num() > 5) ReceiptKeys.SetNum(5);
			for (const FString& Key : ReceiptKeys)
			{
				const AProductItem* P = Products.FindChecked(Key);
				FString Title = P->GetDisplayName().ToString();
				ReceiptNames.Add(Title.IsEmpty() ? Key : Title);
				ReceiptIcons.Add(P->ProductData.Icon);
			}
			bReceiptLocked = GS->MatchPhase != EAisleMatchPhase::Countdown;
		}
	}
	TSet<FString> Collected;
	if (ReceiptCart.IsValid())
	{
		for (const auto& Ref : ReceiptCart->GetReceiptItems())
		{
			if (const AProductItem* P = Ref.Get()) Collected.Add(AAisle_RushGameState::MakeShoppingListKey(P->ProductData));
		}
	}
	auto TextBox = [&](const FString& Str, FLinearColor Tint, float X, float Y, float Width, float Height)
	{
		Label(*this,Font,Str,Tint,X,Y*S,Width*S,Height*S);
	};
	const float L = 14*S;
	const float R = W - 184*S;
	const float Bottom = 51.f + 27.f*ReceiptKeys.Num();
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
	for (const FString& Key : ReceiptKeys) if (Collected.Contains(Key)) ++Done;
	TextBox(TEXT("SHOPPING LIST"),Ink,L+7*S,20,119,17);
	TextBox(FString::Printf(TEXT("%d/%d"),Done,ReceiptKeys.Num()),Ink,L+129*S,20,40,17);
	DrawRect(Ink,L+8*S,41*S,160*S,2*S);
	bool Next = true;
	const FLinearColor Green = FLinearColor::FromSRGBColor(FColor(39,118,32));
	for (int32 I=0; I<ReceiptKeys.Num(); ++I)
	{
		const float Y = 47.f + 27.f*I;
		const bool Checked = Collected.Contains(ReceiptKeys[I]);
		if (!Checked && Next)
		{
			DrawRect(Gold,L+5*S,Y*S,166*S,25*S);
			Next = false;
		}
		if (UTexture2D* Pic = ReceiptIcons[I].Get())
			DrawTexture(Pic,L+8*S,(Y+1)*S,23*S,23*S,0,0,1,1);
		else TextBox(FString::FromInt(I+1),Ink,L+9*S,Y+5,18,14);
		TextBox(ReceiptNames[I],Ink,L+33*S,Y+4,108,17);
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
		? (GS->WinnerChecklistRequired > 0
			? FString::Printf(TEXT("Both tied at %d/%d checked"), GS->WinnerChecklistCount, GS->WinnerChecklistRequired)
			: TEXT("Both players tied"))
		: (GS->WinnerChecklistRequired > 0
			? FString::Printf(TEXT("%s checked %d/%d items"), *GS->WinnerName, GS->WinnerChecklistCount, GS->WinnerChecklistRequired)
			: FString::Printf(TEXT("%s won the match"), *GS->WinnerName));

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
