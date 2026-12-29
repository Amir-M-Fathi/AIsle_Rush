#include "AisleBubbleFX.h"
#include "Aisle_RushCharacter.h"
#include "ProductItem.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace AisleBubbleSettings
{
	static TAutoConsoleVariable<float> Radius(TEXT("Aisle.ShieldRadius"), 107.f, TEXT("Radius in cm for a 96 cm half-height capsule."));
	static TAutoConsoleVariable<float> Height(TEXT("Aisle.ShieldLift"), -3.f, TEXT("Bottom offset from feet in cm."));
	static TAutoConsoleVariable<float> Power(TEXT("Aisle.ShieldGlow"), 1.f, TEXT("Bubble brightness multiplier."));
	static TAutoConsoleVariable<float> Ground(TEXT("Aisle.ShieldLight"), 1.f, TEXT("Floor light multiplier. Zero disables."));
}

UAisleBubbleFX::UAisleBubbleFX()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Sphere = Ball.Object;
}

TStatId UAisleBubbleFX::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAisleBubbleFX, STATGROUP_Tickables);
}

void UAisleBubbleFX::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!GetWorld()->IsGameWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) return;
	ShieldMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/MyStuff/FX/AisleBubble/M_AR_Bubble_Cyan.M_AR_Bubble_Cyan"));
	if (ShieldMaterial)
	{
		UE_LOG(LogTemp, Display, TEXT("AisleBubble: Cyan shield loaded"));
	}
	else
	{
		ShieldMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/MyStuff/FX/AisleBubble/M_AR_Bubble.M_AR_Bubble"));
		UE_LOG(LogTemp, Warning, TEXT("AisleBubble: missing M_AR_Bubble_Cyan. Run Tools/BuildAisleCyan.py in the editor before Play."));
	}
}

void UAisleBubbleFX::Release(AActor* Player, FAisleBubbleVisual& Visual)
{
	if (IsValid(Player)) Player->OnActorHit.RemoveDynamic(this,&UAisleBubbleFX::OnBubbleContact);
	if (Visual.Shell.IsValid()) Visual.Shell->DestroyComponent();
	if (Visual.Light.IsValid()) Visual.Light->DestroyComponent();
}

void UAisleBubbleFX::Deinitialize()
{
	for (auto& Pair : Active) Release(Pair.Key.Get(),Pair.Value);
	Active.Empty();
	Super::Deinitialize();
}

void UAisleBubbleFX::OnBubbleContact(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!IsValid(SelfActor) || !IsValid(OtherActor) || !OtherActor->IsA<AProductItem>()) return;
	FAisleBubbleVisual* V = Active.Find(TWeakObjectPtr<AActor>(SelfActor));
	if (!V || V->End >= 0.f || !V->Material.IsValid() || !V->Shell.IsValid()) return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - V->LastImpact < .16f) return;
	const FVector Dir = (Hit.ImpactPoint - V->Shell->GetComponentLocation()).GetSafeNormal();
	V->LastImpact = Now;
	V->Material->SetVectorParameterValue(TEXT("Contact"),FLinearColor(Dir.X,Dir.Y,Dir.Z,1.f));
}

void UAisleBubbleFX::Tick(float DeltaSeconds)
{
	if (!Sphere || !ShieldMaterial) return;
	UWorld* Scene = GetWorld();
	const float Now = Scene->GetTimeSeconds();
	for (TActorIterator<AAisle_RushCharacter> It(Scene); It; ++It)
	{
		AAisle_RushCharacter* Player = *It;
		if (!IsValid(Player) || !Player->HasShield()) continue;
		const TWeakObjectPtr<AActor> Key(Player);
		if (FAisleBubbleVisual* Old = Active.Find(Key))
		{
			if (Old->End >= 0.f) { Old->Start = Now; Old->End = -1.f; Old->LastImpact = -100.f; }
			continue;
		}
		auto* Shell = NewObject<UStaticMeshComponent>(Player);
		Shell->SetMobility(EComponentMobility::Movable);
		Shell->SetStaticMesh(Sphere);
		Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shell->SetGenerateOverlapEvents(false);
		Shell->SetCanEverAffectNavigation(false);
		Shell->SetCastShadow(false);
		Shell->SetOwnerNoSee(true);
		Shell->SetupAttachment(Player->GetCapsuleComponent());
		Shell->SetAbsolute(false,true,true);
		auto* MID = UMaterialInstanceDynamic::Create(ShieldMaterial,Shell);
		if (!MID) { Shell->DestroyComponent(); continue; }
		Shell->SetMaterial(0,MID);
		Shell->RegisterComponent();
		auto* Glow = NewObject<UPointLightComponent>(Player);
		Glow->SetMobility(EComponentMobility::Movable);
		Glow->SetupAttachment(Player->GetCapsuleComponent());
		Glow->SetCastShadows(false);
		Glow->SetLightColor(FLinearColor(.01f,.56f,1.f));
		Glow->SetIntensity(0.f);
		Glow->RegisterComponent();
		FAisleBubbleVisual& V = Active.Add(Key);
		V.Shell = Shell; V.Material = MID; V.Light = Glow; V.Start = Now;
		Player->OnActorHit.AddUniqueDynamic(this,&UAisleBubbleFX::OnBubbleContact);
	}
	for (auto It = Active.CreateIterator(); It; ++It)
	{
		auto* Player = Cast<AAisle_RushCharacter>(It.Key().Get());
		FAisleBubbleVisual& V = It.Value();
		if (!Player || !V.Shell.IsValid() || !V.Material.IsValid())
		{
			Release(Player,V); It.RemoveCurrent(); continue;
		}
		if (!Player->HasShield() && V.End < 0.f) V.End = Now;
		const float Break = V.End < 0.f ? 0.f : (Now-V.End)/.34f;
		if (Break >= 1.f) { Release(Player,V); It.RemoveCurrent(); continue; }
		const float Age = Now-V.Start;
		const float Appear = FMath::Clamp(Age/.19f,0.f,1.f);
		const float Growth = 1.f-FMath::Pow(1.f-Appear,3.f);
		const float Left = Player->GetRemainingShieldTime();
		const float Pulse = Left < 1.f && V.End < 0.f ? .78f+.33f*FMath::Cos(Left*18.85f) : 1.f;
		// Reveal the Cyan material's hex seams before the shield expires.
		const float Reveal = FMath::Clamp((.55f-Left)/.26f,0.f,1.f);
		const float HexPhase = V.End < 0.f ? .19f*Reveal : .19f+.81f*Break;
		const float Half = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const float Unit = Half/96.f;
		const float Radius = Unit*FMath::Clamp(AisleBubbleSettings::Radius.GetValueOnGameThread(),20.f,240.f);
		const float Lift = Unit*AisleBubbleSettings::Height.GetValueOnGameThread();
		const FVector Feet = Player->GetActorLocation()-FVector(0,0,Half);
		V.Shell->SetWorldLocation(Feet+FVector(0,0,Radius+Lift));
		V.Shell->SetWorldScale3D(FVector((Radius/50.f)*(.08f+.92f*Growth+.12f*Break)));
		V.Material->SetScalarParameterValue(TEXT("AgeSec"),Age);
		V.Material->SetScalarParameterValue(TEXT("ImpactAge"),FMath::Min(2.f,Now-V.LastImpact));
		V.Material->SetScalarParameterValue(TEXT("Dissolve"),HexPhase);
		V.Material->SetScalarParameterValue(TEXT("Energy"),Appear*Pulse*(1.f+.17f*Reveal)*FMath::Clamp(AisleBubbleSettings::Power.GetValueOnGameThread(),0.f,4.f));
		if (V.Light.IsValid())
		{
			V.Light->SetWorldLocation(Feet+FVector(0,0,28.f*Unit));
			V.Light->SetAttenuationRadius(Radius*1.35f);
			V.Light->SetIntensity(65.f*Unit*Unit*Growth*Pulse*(1.f-Break)*FMath::Clamp(AisleBubbleSettings::Ground.GetValueOnGameThread(),0.f,6.f));
		}
	}
}
