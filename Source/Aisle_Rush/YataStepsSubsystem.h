#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YataStepsSubsystem.generated.h"

class USoundWave;
class USoundAttenuation;

struct FYataStepState
{
    FVector Last = FVector::ZeroVector;
    float Phase = 0.f;
    float Time = 0.f;
    int32 Previous = INDEX_NONE;
    bool bReady = false;
};

UCLASS()
class AISLE_RUSH_API UYataStepsSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
private:
    FTimerHandle Timer;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundWave>> Clips;
    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> Attenuation;
    TMap<TWeakObjectPtr<AActor>,FYataStepState> Steps;
    void CheckSteps();
};
