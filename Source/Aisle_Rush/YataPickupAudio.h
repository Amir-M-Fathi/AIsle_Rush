#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YataPickupAudio.generated.h"

class USoundWave;
struct FYataPickupState
{
    TWeakObjectPtr<UObject> Cart;
    TWeakObjectPtr<UObject> Item;
    double CartTime = -1.;
    double ItemTime = -1.;
};

UCLASS()
class AISLE_RUSH_API UYataPickupAudio : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    static void PlayCart(AActor* SourceActor);
    static void PlayItem(AActor* SourceActor);
private:
    UPROPERTY(Transient)
    TObjectPtr<USoundWave> CartClip;
    UPROPERTY(Transient)
    TObjectPtr<USoundWave> ItemClip;
    FTimerHandle Timer;
    TMap<TWeakObjectPtr<AActor>,FYataPickupState> Players;
    void Poll();
    void Cue(bool bCart,bool bTest);
    void Notify(AActor* OwnerActor,bool bCart);
};
