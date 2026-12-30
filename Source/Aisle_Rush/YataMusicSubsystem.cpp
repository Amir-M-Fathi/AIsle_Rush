#include "YataMusicSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

namespace YataMusic
{
    static TAutoConsoleVariable<float> MenuVolume(TEXT("Yata.MenuVolume"), 0.42f, TEXT("Menu music gain 0..1"));
    static TAutoConsoleVariable<float> MatchVolume(TEXT("Yata.GameVolume"), 0.30f, TEXT("Match music gain 0..1"));

    static const TCHAR* TrackFor(const FString& Level, bool& bIsMenu)
    {
        bIsMenu = Level == TEXT("MainMenu_Level");
        if (bIsMenu)
            return TEXT("/Game/MyStuff/Audio/YataMusic/Yata_Menu.Yata_Menu");
        const FString Prefix = TEXT("Shop_Level");
        bool bShop = Level.StartsWith(Prefix, ESearchCase::IgnoreCase);
        for (int32 Index = Prefix.Len(); bShop && Index < Level.Len(); ++Index)
        {
            bShop = FChar::IsDigit(Level[Index]);
        }
        if (Level == TEXT("Shop_Layout") || bShop)
            return TEXT("/Game/MyStuff/Audio/YataMusic/Yata_Gameplay.Yata_Gameplay");
        return nullptr;
    }
}

float UYataMusicSubsystem::GetGain() const
{
    const float Gain = bMenu ? YataMusic::MenuVolume.GetValueOnGameThread() : YataMusic::MatchVolume.GetValueOnGameThread();
    return FMath::Clamp(Gain, 0.f, 1.f);
}

void UYataMusicSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.IsGameWorld() || InWorld.GetNetMode() == NM_DedicatedServer || Player) return;
    const FString Level = UGameplayStatics::GetCurrentLevelName(&InWorld, true);
    const TCHAR* Path = YataMusic::TrackFor(Level, bMenu);
    if (!Path) return;
    USoundWave* Track = LoadObject<USoundWave>(nullptr, Path);
    if (!Track)
    {
        UE_LOG(LogTemp, Warning, TEXT("YataMusic: missing %s. Run Tools/ImportYataMusic.py and cook the music directory."), Path);
        return;
    }
    // One instance per world, independent of how many players or HUDs exist.
    Player = UGameplayStatics::CreateSound2D(&InWorld, Track, 1.f, 1.f, 0.f, nullptr, false, false);
    if (!Player)
    {
        UE_LOG(LogTemp, Warning, TEXT("YataMusic: no audio component for %s"), *Level);
        return;
    }
    Player->bIsUISound = bMenu;
    LastGain = GetGain();
    Player->FadeIn(0.45f, LastGain);
    InWorld.GetTimerManager().SetTimer(Poll, this, &UYataMusicSubsystem::UpdateGain, 0.25f, true);
    UE_LOG(LogTemp, Display, TEXT("YataMusic: %s -> %s"), *Level, Path);
}

void UYataMusicSubsystem::UpdateGain()
{
    const float Gain = GetGain();
    if (IsValid(Player) && !FMath::IsNearlyEqual(Gain, LastGain))
    {
        LastGain = Gain;
        if (Player->IsPlaying()) Player->AdjustVolume(0.2f, Gain);
        else if (Gain > 0.f) Player->FadeIn(0.2f, Gain);
    }
}

void UYataMusicSubsystem::Deinitialize()
{
    if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(Poll);
    if (IsValid(Player))
    {
        Player->Stop();
        Player->DestroyComponent();
    }
    Player = nullptr;
    Super::Deinitialize();
}
