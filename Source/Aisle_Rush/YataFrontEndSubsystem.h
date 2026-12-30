#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YataFrontEndSubsystem.generated.h"

class SWidget;
class IInputProcessor;
class UGameViewportClient;
struct FKey;

UCLASS()
class AISLE_RUSH_API UYataFrontEndSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
private:
    void MountMenu();
    void CheckMatchEnd();
    void ShowEndMenu();
    void CloseEndMenu(bool bRetry);
    bool PauseKey();
    bool PauseNavKey(const FKey& Key, bool bRepeat);
    void ClosePause(bool bReturnToMenu);
    TSharedPtr<IInputProcessor> PauseInput;
    bool bOwnsPause = false;
    bool bOwnsEndMenu = false;
    bool bScheduledEndMenu = false;
    bool bLeavingShop = false;
    bool bHadCursor = false;
    FTimerHandle MountTimer;
    FTimerHandle MatchWatchTimer;
    FTimerHandle EndMenuTimer;
    TWeakObjectPtr<UGameViewportClient> MenuViewport;
    TSharedPtr<SWidget> MenuLayer;
};
