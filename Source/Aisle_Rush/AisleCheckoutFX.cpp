#include "AisleCheckoutFX.h"
#include "AisleCheckoutZone.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace AisleCheckoutVisuals
{
    static TAutoConsoleVariable<float> Yaw(TEXT("Aisle.CheckoutYaw"),90.f,TEXT("Additional floor arrow rotation in degrees."));
    static TAutoConsoleVariable<float> Lift(TEXT("Aisle.CheckoutLift"),1.5f,TEXT("Marker height above zone origin in cm."));
}

UAisleCheckoutFX::UAisleCheckoutFX()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    FloorPlane = Plane.Object;
}

void UAisleCheckoutFX::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.IsGameWorld() || InWorld.GetNetMode()==NM_DedicatedServer || !FloorPlane) return;
    Marker = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/MyStuff/FX/Checkout/M_AR_Checkout.M_AR_Checkout"));
    if (!Marker)
    {
        UE_LOG(LogTemp, Warning, TEXT("Checkout FX missing. Run Tools/BuildAisleCheckout.py before Play."));
        return;
    }
    RefreshMarkers();
    InWorld.GetTimerManager().SetTimer(RefreshTimer,this,&UAisleCheckoutFX::RefreshMarkers,0.5f,true);
}

void UAisleCheckoutFX::RefreshMarkers()
{
    for (auto It=Plates.CreateIterator(); It; ++It)
        if (!It.Key().IsValid()) It.RemoveCurrent();
    for (TActorIterator<AAisleCheckoutZone> It(GetWorld()); It; ++It)
    {
        AAisleCheckoutZone* Zone=*It;
        if (!IsValid(Zone) || !Zone->GetRootComponent()) continue;
        auto& Entry=Plates.FindOrAdd(TWeakObjectPtr<AAisleCheckoutZone>(Zone));
        UStaticMeshComponent* Plate=Entry.Get();
        if (!Plate)
        {
            Plate=NewObject<UStaticMeshComponent>(Zone);
            Plate->SetupAttachment(Zone->GetRootComponent());
            Plate->SetMobility(EComponentMobility::Movable);
            Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Plate->SetGenerateOverlapEvents(false);
            Plate->SetCanEverAffectNavigation(false);
            Plate->SetCastShadow(false);
            Plate->SetAbsolute(false,false,true);
            Plate->SetStaticMesh(FloorPlane);
            Plate->SetMaterial(0,Marker);
            Plate->RegisterComponent();
            Entry=Plate;
        }
        // Plane spans 100 cm. The shader's full UV width spans 3.6 radii.
        const float S=Zone->ZoneRadius*3.6f/100.f;
        Plate->SetWorldScale3D(FVector(S,S,1.f));
        Plate->SetRelativeLocationAndRotation(FVector(0,0,AisleCheckoutVisuals::Lift.GetValueOnGameThread()),
            FRotator(0,AisleCheckoutVisuals::Yaw.GetValueOnGameThread(),0));
        if (IsValid(Zone->CircleMesh) && Plate->IsRegistered()) Zone->CircleMesh->SetHiddenInGame(true);
    }
}

void UAisleCheckoutFX::Deinitialize()
{
    if (UWorld* World=GetWorld()) World->GetTimerManager().ClearTimer(RefreshTimer);
    Plates.Empty();
    Super::Deinitialize();
}
