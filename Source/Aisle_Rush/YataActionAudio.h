#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YataActionAudio.generated.h"

class UPrimitiveComponent;
class UAudioComponent;
class USoundWave;
class USoundAttenuation;

struct FYataFlight
{
    TWeakObjectPtr<AActor> Thrower;
    double Until=0;
    float Power=0;
};

UCLASS()
class AISLE_RUSH_API UYataActionAudio : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;
    static void Charge(AActor* Actor, float Seconds);
    static void StopCharge(AActor* Actor);
    static void Launch(AActor* Actor,UPrimitiveComponent* Item,float Ratio);
    static void Stun(AActor* Actor);
private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundWave>> Sounds;
    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> Range;
    TMap<TWeakObjectPtr<AActor>,TWeakObjectPtr<UAudioComponent>> Charging;
    TMap<TWeakObjectPtr<UPrimitiveComponent>,FYataFlight> Flying;
    FTimerHandle Cleanup;
    void Prune();
    static UYataActionAudio* Lookup(AActor* Actor);
    void OneShot(int32 Id,FVector P,float Volume,float Pitch);
    UFUNCTION()
    void Impact(UPrimitiveComponent* HitComp,AActor* Other,UPrimitiveComponent* OtherComp,FVector NormalImpulse,const FHitResult& Hit);
};
