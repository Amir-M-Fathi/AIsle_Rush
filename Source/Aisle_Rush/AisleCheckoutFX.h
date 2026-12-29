#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AisleCheckoutFX.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class AAisleCheckoutZone;

UCLASS()
class AISLE_RUSH_API UAisleCheckoutFX : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    UAisleCheckoutFX();
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
private:
    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> FloorPlane;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> Marker;
    FTimerHandle RefreshTimer;
    TMap<TWeakObjectPtr<AAisleCheckoutZone>, TWeakObjectPtr<UStaticMeshComponent>> Plates;
    void RefreshMarkers();
};
