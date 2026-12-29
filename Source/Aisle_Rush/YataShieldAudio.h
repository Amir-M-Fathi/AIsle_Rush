#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YataShieldAudio.generated.h"

class USoundWave;
class USoundAttenuation;

UCLASS()
class AISLE_RUSH_API UYataShieldAudio : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

private:
    FTimerHandle Poll;
    TMap<TWeakObjectPtr<AActor>, double> Active;
    UPROPERTY(Transient)
    TObjectPtr<USoundWave> Activate;
    UPROPERTY(Transient)
    TObjectPtr<USoundWave> Expire;
    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> Range;
    void CheckShields();
    void PlayCue(AActor* SourceActor, bool bOn);
};
