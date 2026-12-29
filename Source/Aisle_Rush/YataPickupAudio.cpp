#include "YataPickupAudio.h"
#include "Aisle_RushCharacter.h"
#include "GrabComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

namespace YataPickup
{
    static TAutoConsoleVariable<float> CartGain(TEXT("Yata.CartGrabVolume"),.88f,TEXT("Cart grab gain 0..1"));
    static TAutoConsoleVariable<float> ItemGain(TEXT("Yata.ItemGrabVolume"),.66f,TEXT("Item grab gain 0..1"));
    static TAutoConsoleVariable<int32> Test(TEXT("Yata.PickupTest"),0,TEXT("1 cart, 2 item. Run during Play."));
    static USoundWave* LoadClip(const FString& Label)
    {
        const FString Name=FString(TEXT("S_YataPickup_"))+Label;
        for (const TCHAR* Folder : {TEXT("YataPickupV2"),TEXT("YataPickup")})
        {
            const FString Path=FString(TEXT("/Game/MyStuff/Audio/"))+Folder+TEXT("/")+Name+TEXT(".")+Name;
            USoundWave* Wave=LoadObject<USoundWave>(nullptr,*Path,nullptr,LOAD_NoWarn);
            if (Wave && !Wave->IsLooping()) return Wave;
        }
        UE_LOG(LogTemp,Error,TEXT("YataPickupV2: missing or looping %s. Run Tools/SetupYataPickup.py outside Play."),*Name);
        return nullptr;
    }
}

void UYataPickupAudio::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.IsGameWorld() || InWorld.GetNetMode()==NM_DedicatedServer) return;
    CartClip=YataPickup::LoadClip(TEXT("Cart"));
    ItemClip=YataPickup::LoadClip(TEXT("Item"));
    UE_LOG(LogTemp,Display,TEXT("YataPickupV2: cart=%s item=%s"),*GetNameSafe(CartClip.Get()),*GetNameSafe(ItemClip.Get()));
    InWorld.GetTimerManager().SetTimer(Timer,this,&UYataPickupAudio::Poll,.025f,true);
}
void UYataPickupAudio::Cue(bool bCart,bool bTest)
{
    USoundWave* Clip=bCart ? CartClip.Get() : ItemClip.Get();
    const float Gain=bTest ? 1.f : FMath::Clamp(bCart ? YataPickup::CartGain.GetValueOnGameThread() : YataPickup::ItemGain.GetValueOnGameThread(),0.f,1.f);
    UE_LOG(LogTemp,Display,TEXT("YataPickupV2: %s %s gain=%.2f"),bTest?TEXT("TEST"):TEXT("GRAB"),*GetNameSafe(Clip),Gain);
    if (Clip && Gain>0.f)
        UGameplayStatics::PlaySound2D(GetWorld(),Clip,Gain,1.f);
}
void UYataPickupAudio::Notify(AActor* OwnerActor,bool bCart)
{
    auto& State=Players.FindOrAdd(OwnerActor);
    double& Last=bCart ? State.CartTime : State.ItemTime;
    const double Now=GetWorld()->GetTimeSeconds();
    if (Now-Last<.07) return;
    Last=Now;
    Cue(bCart,false);
}
// Keep prior source hooks working, with a short guard against a duplicate poll.
void UYataPickupAudio::PlayCart(AActor* SourceActor)
{
    if (IsValid(SourceActor) && SourceActor->GetWorld())
        if (auto* S=SourceActor->GetWorld()->GetSubsystem<UYataPickupAudio>()) S->Notify(SourceActor,true);
}
void UYataPickupAudio::PlayItem(AActor* SourceActor)
{
    if (IsValid(SourceActor) && SourceActor->GetWorld())
        if (auto* S=SourceActor->GetWorld()->GetSubsystem<UYataPickupAudio>()) S->Notify(SourceActor,false);
}
void UYataPickupAudio::Poll()
{
    const int32 Request=YataPickup::Test.GetValueOnGameThread();
    if (Request!=0)
    {
        YataPickup::Test.AsVariable()->Set(TEXT("0"),ECVF_SetByConsole);
        Cue(Request==1,true);
    }
    for (auto It=Players.CreateIterator();It;++It)
        if (!It.Key().IsValid()) It.RemoveCurrent();
    for (TActorIterator<AAisle_RushCharacter> It(GetWorld());It;++It)
    {
        AAisle_RushCharacter* C=*It;
        if (!IsValid(C) || !C->IsPlayerControlled()) continue;
        auto& State=Players.FindOrAdd(C);
        // HeldCart is a protected reflected weak actor pointer in Aisle_RushCharacter.
        const FWeakObjectProperty* Prop=FindFProperty<FWeakObjectProperty>(C->GetClass(),TEXT("HeldCart"));
        UObject* Cart=Prop ? Prop->ContainerPtrToValuePtr<TWeakObjectPtr<AActor>>(C)->Get() : nullptr;
        UGrabComponent* Grab=C->FindComponentByClass<UGrabComponent>();
        UPrimitiveComponent* Item=Grab ? Grab->GetGrabbedComponent() : nullptr;
        const bool NewCart=IsValid(Cart) && Cart!=State.Cart.Get();
        const bool NewItem=IsValid(Item) && Item!=State.Item.Get();
        State.Cart=Cart;
        State.Item=Item;
        if (NewCart) Notify(C,true);
        if (NewItem)
        {
            const FIntProperty* Slot=FindFProperty<FIntProperty>(C->GetClass(),TEXT("ActiveInventorySlot"));
            const int32 Index=Slot ? Slot->GetPropertyValue_InContainer(C) : -1;
            const FObjectProperty* Stored=Index>=0 ? FindFProperty<FObjectProperty>(C->GetClass(),Index==0 ? TEXT("InventorySlot0") : TEXT("InventorySlot1")) : nullptr;
            if (!Stored || Stored->GetObjectPropertyValue_InContainer(C)!=Item->GetOwner()) Notify(C,false);
        }
    }
}
void UYataPickupAudio::Deinitialize()
{
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(Timer);
    Players.Empty();
    Super::Deinitialize();
}
