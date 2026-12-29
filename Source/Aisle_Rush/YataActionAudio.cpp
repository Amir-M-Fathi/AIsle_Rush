#include "YataActionAudio.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "TimerManager.h"

namespace YataAction
{
    static TAutoConsoleVariable<float> Gain(TEXT("Yata.ActionVolume"),1.f,TEXT("Action effects multiplier 0 to 2"));
    static float Level(){return FMath::Clamp(Gain.GetValueOnGameThread(),0.f,2.f);}
}

void UYataActionAudio::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if (!World.IsGameWorld() || World.GetNetMode()==NM_DedicatedServer) return;
    for (const TCHAR* Label : {TEXT("Charge"),TEXT("Throw"),TEXT("Impact"),TEXT("Stun")})
    {
        const FString Name=FString(TEXT("S_Yata_"))+Label;
        const FString Path=FString(TEXT("/Game/MyStuff/Audio/YataAction/"))+Name+TEXT(".")+Name;
        USoundWave* W=LoadObject<USoundWave>(nullptr,*Path);
        if (!W || W->IsLooping())
        {
            UE_LOG(LogTemp,Warning,TEXT("YataAction missing or looping: %s"),*Path);
            W=nullptr;
        }
        Sounds.Add(W);
    }
    Range=NewObject<USoundAttenuation>(this);
    auto& S=Range->Attenuation;
    S.bAttenuate=true;
    S.bSpatialize=true;
    S.AttenuationShape=EAttenuationShape::Sphere;
    S.AttenuationShapeExtents=FVector(180.f,0.f,0.f);
    S.FalloffDistance=1250.f;
    World.GetTimerManager().SetTimer(Cleanup,this,&UYataActionAudio::Prune,.25f,true);
}
UYataActionAudio* UYataActionAudio::Lookup(AActor* Actor)
{
    auto* Sys=IsValid(Actor) && Actor->GetWorld() ? Actor->GetWorld()->GetSubsystem<UYataActionAudio>() : nullptr;
    return Sys && Sys->Sounds.Num()==4 ? Sys : nullptr;
}
void UYataActionAudio::StopCharge(AActor* Actor)
{
    if (auto* Sys=Lookup(Actor))
    {
        auto Old=Sys->Charging.FindRef(Actor);
        Sys->Charging.Remove(Actor);
        if (Old.IsValid()) Old->FadeOut(.025f,0.f);
    }
}
void UYataActionAudio::Charge(AActor* Actor,float Seconds)
{
    StopCharge(Actor);
    auto* Sys=Lookup(Actor);
    if (!Sys || !Sys->Sounds[0] || !Actor->GetRootComponent() || YataAction::Level()<=0.f) return;
    auto* AC=UGameplayStatics::SpawnSoundAttached(Sys->Sounds[0].Get(),Actor->GetRootComponent(),
        NAME_None,FVector::ZeroVector,FRotator::ZeroRotator,EAttachLocation::KeepRelativeOffset,true,
        .39f*YataAction::Level(),FMath::Clamp(1.5f/FMath::Max(.1f,Seconds),.5f,2.f),0.f,Sys->Range.Get());
    if (AC) Sys->Charging.Add(Actor,AC);
}
void UYataActionAudio::OneShot(int32 Id,FVector P,float Volume,float Pitch)
{
    if (Sounds[Id] && YataAction::Level()>0.f)
        UGameplayStatics::PlaySoundAtLocation(GetWorld(),Sounds[Id].Get(),P,FRotator::ZeroRotator,
            Volume*YataAction::Level(),Pitch,0.f,Range.Get());
}
void UYataActionAudio::Launch(AActor* Actor,UPrimitiveComponent* Item,float Ratio)
{
    StopCharge(Actor);
    auto* Sys=Lookup(Actor);
    if (!Sys || !IsValid(Item)) return;
    const float Power=FMath::Clamp(Ratio,0.f,1.f);
    Sys->OneShot(1,Item->GetComponentLocation(),.45f+.25f*Power,.92f+.18f*Power);
    FYataFlight& F=Sys->Flying.FindOrAdd(Item);
    F.Thrower=Actor;
    F.Until=Sys->GetWorld()->GetTimeSeconds()+4.;
    F.Power=Power;
    Item->OnComponentHit.AddUniqueDynamic(Sys,&UYataActionAudio::Impact);
}
void UYataActionAudio::Impact(UPrimitiveComponent* HitComp,AActor* Other,UPrimitiveComponent* OtherComp,FVector NormalImpulse,const FHitResult& Hit)
{
    FYataFlight* F=Flying.Find(HitComp);
    if (!F || !Other || Other==F->Thrower.Get() || Other==HitComp->GetOwner()) return;
    if (GetWorld()->GetTimeSeconds()<=F->Until)
        OneShot(2,Hit.ImpactPoint,.42f+.18f*F->Power,FMath::FRandRange(.95f,1.05f));
    Flying.Remove(HitComp);
    HitComp->OnComponentHit.RemoveDynamic(this,&UYataActionAudio::Impact);
}
void UYataActionAudio::Stun(AActor* Actor)
{
    StopCharge(Actor);
    if (auto* Sys=Lookup(Actor)) Sys->OneShot(3,Actor->GetActorLocation(),.34f,1.f);
}
void UYataActionAudio::Prune()
{
    for (auto It=Charging.CreateIterator();It;++It)
        if (!It.Key().IsValid() || !It.Value().IsValid()) It.RemoveCurrent();
    for (auto It=Flying.CreateIterator();It;++It)
    {
        if (It.Key().IsValid() && GetWorld()->GetTimeSeconds()<It.Value().Until) continue;
        if (auto* Item=It.Key().Get()) Item->OnComponentHit.RemoveDynamic(this,&UYataActionAudio::Impact);
        It.RemoveCurrent();
    }
}
void UYataActionAudio::Deinitialize()
{
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(Cleanup);
    for (auto& Pair:Flying)
        if (auto* Item=Pair.Key.Get()) Item->OnComponentHit.RemoveDynamic(this,&UYataActionAudio::Impact);
    for (auto& Pair:Charging)
        if (auto* AC=Pair.Value.Get()) AC->Stop();
    Flying.Empty();
    Charging.Empty();
    Sounds.Empty();
    Super::Deinitialize();
}
