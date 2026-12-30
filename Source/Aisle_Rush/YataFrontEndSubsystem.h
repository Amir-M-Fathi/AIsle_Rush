#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YataFrontEndSubsystem.generated.h"

class SWidget;
class IInputProcessor;
class UGameViewportClient;

UCLASS()
class AISLE_RUSH_API UYataFrontEndSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
private:
    void MountMenu();
    bool PauseKey();
    void ClosePause(bool bReturnToMenu);
    TSharedPtr<IInputProcessor> PauseInput;
    bool bOwnsPause = false;
    bool bLeavingShop = false;
    bool bHadCursor = false;
    FTimerHandle MountTimer;
    TWeakObjectPtr<UGameViewportClient> MenuViewport;
    TSharedPtr<SWidget> MenuLayer;
};
