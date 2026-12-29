#include "YataStepsSubsystem.h"
#include "Aisle_RushCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

namespace YataSteps
{
    static TAutoConsoleVariable<float> Volume(TEXT("Yata.StepVolume"),0.42f,TEXT("Footstep volume 0..1"));
    static TAutoConsoleVariable<float> Rate(TEXT("Yata.StepRate"),1.f,TEXT("Step frequency multiplier 0.6..1.4"));

    static bool Advance(float Distance, float Speed, float RateScale, float& Phase)
    {
        const float Run = FMath::Clamp((Speed-150.f)/450.f,0.f,1.f);
        const float Stride = 68.f+Run*80.f;
        Phase += Distance*RateScale/Stride;
        if (Phase < 1.f) return false;
        Phase = FMath::Fmod(Phase,1.f);
        return true;
    }
}

void UYataStepsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.IsGameWorld() || InWorld.GetNetMode()==NM_DedicatedServer ||
        UGameplayStatics::GetCurrentLevelName(&InWorld,true)==TEXT("MainMenu_Level")) return;
    for (int32 I=1; I<=8; ++I)
    {
        const FString Name=FString::Printf(TEXT("S_YataStep_%02d"),I);
        const FString Path=FString(TEXT("/Game/MyStuff/Audio/YataSteps/"))+Name+TEXT(".")+Name;
        if (USoundWave* Wave=LoadObject<USoundWave>(nullptr,*Path))
        {
            if (!Wave->IsLooping()) Clips.Add(Wave);
        }
    }
    if (Clips.Num()<8)
        UE_LOG(LogTemp,Warning,TEXT("YataSteps: %d/8 clips ready. Run Tools/ImportYataSteps.py and disable Looping."), Clips.Num());
    if (Clips.IsEmpty()) return;
    Attenuation=NewObject<USoundAttenuation>(this);
    auto& Settings=Attenuation->Attenuation;
    Settings.bAttenuate=true;
    Settings.bSpatialize=true;
    Settings.AttenuationShape=EAttenuationShape::Sphere;
    Settings.AttenuationShapeExtents=FVector(180.f,0.f,0.f);
    Settings.FalloffDistance=1050.f;
    InWorld.GetTimerManager().SetTimer(Timer,this,&UYataStepsSubsystem::CheckSteps,0.033f,true);
}

void UYataStepsSubsystem::CheckSteps()
{
    UWorld* World=GetWorld();
    if (!World) return;
    const float Now=World->GetTimeSeconds();
    for (auto It=Steps.CreateIterator();It;++It)
        if (!It.Key().IsValid()) It.RemoveCurrent();
    for (TActorIterator<AAisle_RushCharacter> It(World);It;++It)
    {
        AAisle_RushCharacter* C=*It;
        if (!IsValid(C)) continue;
        auto& State=Steps.FindOrAdd(TWeakObjectPtr<AActor>(C));
        const FVector P=C->GetActorLocation();
        const float Travel=static_cast<float>(FVector::Dist2D(P,State.Last));
        const float Dt=Now-State.Time;
        if (State.bReady && Dt<=0.f) continue;
        State.Last=P;
        State.Time=Now;
        const auto* Move=C->GetCharacterMovement();
        const float Speed=static_cast<float>(C->GetVelocity().Size2D());
        if (!Move || !Move->IsMovingOnGround() || C->IsStunned() || Speed<12.f ||
            !C->IsPlayerControlled() || (State.bReady && (Dt>.2f || Travel>Speed*Dt*2.f+20.f)))
        {
            State.bReady=false;
            State.Phase=0.f;
            continue;
        }
        if (!State.bReady)
        {
            State.bReady=true;
            State.Phase=.68f;
            continue;
        }
        const float Rate=FMath::Clamp(YataSteps::Rate.GetValueOnGameThread(),.6f,1.4f);
        if (!YataSteps::Advance(Travel,Speed,Rate,State.Phase)) continue;
        int32 Index=FMath::RandRange(0,Clips.Num()-1);
        if (Index==State.Previous && Clips.Num()>1)
            Index=(Index+FMath::RandRange(1,Clips.Num()-1))%Clips.Num();
        State.Previous=Index;
        const float Gain=FMath::Clamp(YataSteps::Volume.GetValueOnGameThread(),0.f,1.f)
                         * FMath::Clamp(.57f+Speed*.0008f,.55f,1.f);
        if (Gain>0.f)
            UGameplayStatics::PlaySoundAtLocation(World,Clips[Index].Get(),Move->GetActorFeetLocation(),
                FRotator::ZeroRotator,Gain,FMath::FRandRange(.96f,1.04f),0.f,Attenuation.Get());
    }
}

void UYataStepsSubsystem::Deinitialize()
{
    if (UWorld* World=GetWorld()) World->GetTimerManager().ClearTimer(Timer);
    Steps.Empty();
    Clips.Empty();
    Attenuation=nullptr;
    Super::Deinitialize();
}
