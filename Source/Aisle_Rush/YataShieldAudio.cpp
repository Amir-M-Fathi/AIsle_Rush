#include "YataShieldAudio.h"
#include "Aisle_RushCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

namespace YataShieldSFX
{
    static TAutoConsoleVariable<float> OnGain(TEXT("Yata.ShieldOnVolume"),0.54f,TEXT("Shield on volume 0..1"));
    static TAutoConsoleVariable<float> OffGain(TEXT("Yata.ShieldOffVolume"),0.42f,TEXT("Shield off volume 0..1"));

    static int32 Transition(bool Enabled, const double* PreviousEnd, double End)
    {
        if (!Enabled) return PreviousEnd ? -1 : 0;
        return (!PreviousEnd || End > *PreviousEnd + 0.045) ? 1 : 0;
    }
}

void UYataShieldAudio::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.IsGameWorld() || InWorld.GetNetMode()==NM_DedicatedServer ||
        UGameplayStatics::GetCurrentLevelName(&InWorld,true)==TEXT("MainMenu_Level")) return;
    Activate=LoadObject<USoundWave>(nullptr,TEXT("/Game/MyStuff/Audio/YataShield/S_YataShield_On.S_YataShield_On"));
    Expire=LoadObject<USoundWave>(nullptr,TEXT("/Game/MyStuff/Audio/YataShield/S_YataShield_Off.S_YataShield_Off"));
    if (!Activate || !Expire)
    {
        UE_LOG(LogTemp,Warning,TEXT("YataShieldAudio: missing sounds. Run Tools/ImportYataShield.py before Play."));
        return;
    }
    Range=NewObject<USoundAttenuation>(this);
    auto& Settings=Range->Attenuation;
    Settings.bAttenuate=true;
    Settings.bSpatialize=true;
    Settings.AttenuationShape=EAttenuationShape::Sphere;
    Settings.AttenuationShapeExtents=FVector(200.f,0.f,0.f);
    Settings.FalloffDistance=1250.f;
    InWorld.GetTimerManager().SetTimer(Poll,this,&UYataShieldAudio::CheckShields,0.025f,true);
}

void UYataShieldAudio::CheckShields()
{
    UWorld* World=GetWorld();
    if (!World) return;
    for (auto It=Active.CreateIterator();It;++It)
        if (!It.Key().IsValid()) It.RemoveCurrent();
    for (TActorIterator<AAisle_RushCharacter> It(World);It;++It)
    {
        AAisle_RushCharacter* C=*It;
        if (!IsValid(C)) continue;
        const TWeakObjectPtr<AActor> Key(C);
        const bool Enabled=C->HasShield();
        const double End=World->GetTimeSeconds()+C->GetRemainingShieldTime();
        const int32 Cue=YataShieldSFX::Transition(Enabled,Active.Find(Key),End);
        if (Cue==0) continue;
        if (Enabled) Active.Add(Key,End);
        else Active.Remove(Key);
        PlayCue(C,Enabled);
    }
}

void UYataShieldAudio::PlayCue(AActor* SourceActor, bool bOn)
{
    USoundWave* Wave=bOn ? Activate.Get() : Expire.Get();
    const float Gain=bOn ? YataShieldSFX::OnGain.GetValueOnGameThread() : YataShieldSFX::OffGain.GetValueOnGameThread();
    if (!Wave || Wave->IsLooping() || Gain<=0.f) return;
    UGameplayStatics::PlaySoundAtLocation(GetWorld(),Wave,SourceActor->GetActorLocation(),
        FRotator::ZeroRotator,FMath::Clamp(Gain,0.f,1.f),1.f,0.f,Range.Get());
}

void UYataShieldAudio::Deinitialize()
{
    if (UWorld* World=GetWorld()) World->GetTimerManager().ClearTimer(Poll);
    Active.Empty();
    Super::Deinitialize();
}
