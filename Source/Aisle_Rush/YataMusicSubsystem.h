#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YataMusicSubsystem.generated.h"

class UAudioComponent;
class USoundWave;

UCLASS()
class AISLE_RUSH_API UYataMusicSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

private:
    FTimerHandle Poll;
    bool bMenu = false;
    float LastGain = -1.f;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Player;
    void UpdateGain();
    float GetGain() const;
};
