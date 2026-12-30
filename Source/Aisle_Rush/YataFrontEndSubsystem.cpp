#include "YataFrontEndSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "InputCoreTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Text/STextBlock.h"

namespace YataFront
{
static const TCHAR* Section = TEXT("YataRush.Audio");
static const TCHAR* Map = TEXT("/Game/MyStuff/Level/Shop_Level1");
static const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(255,201,14));
static const FLinearColor Cream = FLinearColor::FromSRGBColor(FColor(255,246,222));
static const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(24,23,26));

struct FMix
{
    float Music=.7f, SFX=1.f;
    static void Set(const TCHAR* Name, float Value)
    {
        if (IConsoleVariable* Var=IConsoleManager::Get().FindConsoleVariable(Name))
            Var->Set(Value, ECVF_SetByConsole);
    }
    void Apply() const
    {
        Set(TEXT("Yata.MenuVolume"),.60f*Music);
        Set(TEXT("Yata.GameVolume"),(.30f/.70f)*Music);
        Set(TEXT("Yata.ActionVolume"),SFX);
        Set(TEXT("Yata.StepVolume"),.42f*SFX);
        Set(TEXT("Yata.CartGrabVolume"),.88f*SFX);
        Set(TEXT("Yata.ItemGrabVolume"),.66f*SFX);
        Set(TEXT("Yata.ShieldOnVolume"),.54f*SFX);
        Set(TEXT("Yata.ShieldOffVolume"),.42f*SFX);
    }
    void Read()
    {
        GConfig->GetFloat(Section,TEXT("Music"),Music,GGameUserSettingsIni);
        GConfig->GetFloat(Section,TEXT("SFX"),SFX,GGameUserSettingsIni);
        Music=FMath::Clamp(Music,0.f,1.f);
        SFX=FMath::Clamp(SFX,0.f,1.f);
    }
    void Save() const
    {
        GConfig->SetFloat(Section,TEXT("Music"),Music,GGameUserSettingsIni);
        GConfig->SetFloat(Section,TEXT("SFX"),SFX,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
};

// Scoped to the active local shop. Consume Escape before PIE maps it to Stop.
class FShopPauseInput final : public IInputProcessor
{
public:
    TFunction<bool()> Toggle;
    virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
    virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        const FKey Key=Event.GetKey();
        if (Key!=EKeys::Escape && Key!=EKeys::P) return false;
        if (Event.IsAltDown() || Event.IsControlDown() || Event.IsCommandDown() || Event.IsShiftDown()) return false;
        if (Event.IsRepeat()) return bConsumed;
        bConsumed=Toggle && Toggle();
        return bConsumed;
    }
    virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        if (!bConsumed || (Event.GetKey()!=EKeys::Escape && Event.GetKey()!=EKeys::P)) return false;
        bConsumed=false;
        return true;
    }
private:
    bool bConsumed=false;
};

class SYataFront : public SCompoundWidget
{
    TWeakObjectPtr<APlayerController> PC;
    FMix Mix;
    TFunction<void(bool)> EndPause;
    bool bPauseScreen=false;
    TSharedPtr<SWidgetSwitcher> Pages;
    const FSlateBrush* WhiteBrush=nullptr;
    int32 Hover=-1;
    TSharedRef<SWidget> Label(const TCHAR* Copy,int32 Pt,FLinearColor Color)
    {
        return SNew(STextBlock).Text(FText::FromString(Copy))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold",Pt)).ColorAndOpacity(Color);
    }
    FReply Select(int32 Id)
    {
        if (!PC.IsValid()) return FReply::Handled();
        if (bPauseScreen && (Id==0 || Id==3))
        {
            // Keep the widget alive until its callback completes.
            const TSharedRef<SWidget> Guard=AsShared();
            EndPause(Id==3);
            return FReply::Handled();
        }
        if (Id==0)
        {
            PC->SetInputMode(FInputModeGameOnly());
            PC->bShowMouseCursor=false;
            UGameplayStatics::OpenLevel(PC.Get(),FName(Map));
        }
        else if (Id==3)
            UKismetSystemLibrary::QuitGame(PC.Get(),PC.Get(),EQuitPreference::Quit,false);
        else
        {
            if (Id==4) Mix.Save();
            Hover=-1;
            Pages->SetActiveWidgetIndex(Id>=4 ? 0 : Id);
            if (bPauseScreen) FSlateApplication::Get().SetKeyboardFocus(AsShared(),EFocusCause::SetDirectly);
        }
        return FReply::Handled();
    }
    TSharedRef<SWidget> Button(const TCHAR* Copy,int32 Id)
    {
        return SNew(SButton)
            .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill).ContentPadding(0)
            .OnHovered_Lambda([this,Id](){Hover=Id;})
            .OnUnhovered_Lambda([this,Id](){if(Hover==Id) Hover=-1;})
            .OnClicked_Lambda([this,Id](){return Select(Id);})
            [
                SNew(SBorder).BorderImage(WhiteBrush)
                .BorderBackgroundColor_Lambda([this,Id](){return FSlateColor(Hover==Id ? Gold : Ink);})
                .Padding(FMargin(18,1)).VAlign(VAlign_Center)
                [
                    SNew(STextBlock).Text(FText::FromString(Copy))
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold",25))
                    .ColorAndOpacity_Lambda([this,Id](){return FSlateColor(Hover==Id ? Ink : Cream);})
                ]
            ];
    }
    TSharedRef<SWidget> PausePanel()
    {
        return SNew(SBorder).BorderImage(WhiteBrush)
            .BorderBackgroundColor(FLinearColor(.002f,.003f,.009f,.68f)).Padding(20)
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                [
                    SNew(SBox).WidthOverride(425)
                    [
                        SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(Gold).Padding(FMargin(0,7,0,0))
                        [
                            SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(Ink).Padding(28)
                            [
                                SNew(SVerticalBox)
                                +SVerticalBox::Slot().AutoHeight().Padding(18,0,0,6)[Label(TEXT("YATA RUSH"),15,Gold)]
                                +SVerticalBox::Slot().AutoHeight().Padding(18,0,0,20)[Label(TEXT("PAUSED"),38,Cream)]
                                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(62)[Button(TEXT("RESUME"),0)]]
                                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(62)[Button(TEXT("OPTION"),1)]]
                                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(62)[Button(TEXT("QUIT"),3)]]
                                +SVerticalBox::Slot().AutoHeight().Padding(18,18,0,2)[Label(TEXT("QUIT RETURNS TO MAIN MENU"),12,Gold)]
                            ]
                        ]
                    ]
                ]
            ];
    }
    TSharedRef<SWidget> Main()
    {
        const TCHAR* Names[]={TEXT("JOIN GAME"),TEXT("OPTION"),TEXT("CREDIT"),TEXT("QUIT")};
        auto List=SNew(SVerticalBox);
        for (int32 i=0;i<4;i++)
            List->AddSlot().FillHeight(1.f)[Button(Names[i],i)];
        // Coordinates in the original menu art, independent of resolution.
        return SNew(SConstraintCanvas)
            +SConstraintCanvas::Slot().Anchors(FAnchors(.021f,.486f,.240f,.855f)).Offset(FMargin(0))
            [
                SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(Ink).Padding(0)
                [
                    SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                    [SNew(SBox).WidthOverride(350).HeightOverride(252)[List]]
                ]
            ];
    }
    TSharedRef<SWidget> Control(bool bMusic)
    {
        return SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[Label(bMusic?TEXT("MUSIC"):TEXT("SFX"),23,Cream)]
                +SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",23)).ColorAndOpacity(Gold)
                    .Text_Lambda([this,bMusic](){return FText::FromString(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(100.f*(bMusic?Mix.Music:Mix.SFX))));})
                ]
            ]
            +SVerticalBox::Slot().AutoHeight().Padding(0,14,0,25)
            [
                SNew(SSlider).SliderHandleColor(Gold).SliderBarColor(Cream).StepSize(.01f)
                .Value_Lambda([this,bMusic](){return bMusic?Mix.Music:Mix.SFX;})
                .OnValueChanged_Lambda([this,bMusic](float V){(bMusic?Mix.Music:Mix.SFX)=V;Mix.Apply();})
                .OnMouseCaptureEnd_Lambda([this](){Mix.Save();})
            ];
    }
    TSharedRef<SWidget> Card(bool bAudio)
    {
        auto Body=SNew(SVerticalBox);
        Body->AddSlot().AutoHeight().Padding(0,0,0,26)[Label(bAudio?TEXT("OPTION  /  AUDIO"):TEXT("CREDIT  /  YATA RUSH"),32,Gold)];
        if (bAudio)
        {
            Body->AddSlot().AutoHeight()[Control(true)];
            Body->AddSlot().AutoHeight()[Control(false)];
        }
        else
        {
            const TCHAR* Lines[]={
                TEXT("بلک فرایدی در یاتا  |  آخرین نان"),
                TEXT("صبح بلک فرایدی، دو رفیق جلوی درِ یاتا با هم قول گذاشتند"),
                TEXT("هر کدام زودتر خریدش را تمام کرد، برای دیگری صبحانه بخرد."),
                TEXT("درها که باز شد، از بلندگو شنیدند: «فقط سه دقیقه وقت دارید!»"),
                TEXT("دو دقیقه و پنجاه ثانیه بعد، هر دو به قفسه‌ی نان رسیدند."),
                TEXT("دو فهرست خرید، دو سبد پُر و فقط یک نان!"),
                TEXT("حالا شما بگویید، صبحانه مهمان کیست؟"),
                TEXT("«یاتا راش» را برای فروشگاه خیالی «یاتا» ساختیم تا نشان بدهیم"),
                TEXT("چطور می‌شود محصولات و تخفیف‌های فروشگاه‌هایی مثل والمارت"),
                TEXT("یا شهروند را به ماجرای یک بازی تبلیغاتی تبدیل کرد.")};
            int32 Line=0;
            for (const TCHAR* Copy: Lines)
            {
                Body->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0,Line==7?18:3,0,3)
                    [Label(Copy,Line==0?24:20,(Line==0 || Line==6)?Gold:Cream)];
                ++Line;
            }
            Body->AddSlot().AutoHeight().Padding(0,24,0,5)[Label(TEXT("Mehrdad Ashjaee   /   Amirmohammad Fathi"),21,Gold)];
            Body->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0,12,0,4)
                [Label(TEXT("بخشی از مدل‌های سه‌بعدی بازی از مجموعه‌های کِنی انتخاب شده‌اند."),18,Cream)];
            Body->AddSlot().AutoHeight().HAlign(HAlign_Right)
            [
                SNew(SButton)
                .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                .ContentPadding(FMargin(0,4))
                .ToolTipText(FText::FromString(TEXT("https://kenney.nl/assets/category:3D")))
                .OnClicked_Lambda([]()
                {
                    FPlatformProcess::LaunchURL(TEXT("https://kenney.nl/assets/category:3D"),nullptr,nullptr);
                    return FReply::Handled();
                })
                [Label(TEXT("Kenney   /   3D Assets   /   kenney.nl"),17,Gold)]
            ];
        }
        Body->AddSlot().AutoHeight().Padding(0,23,0,0).HAlign(HAlign_Left)
            [SNew(SBox).HeightOverride(55).WidthOverride(285)[Button(bAudio?TEXT("SAVE & BACK"):TEXT("BACK"),bAudio?4:5)]];
        return SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(FLinearColor(0,0,0,.76f)).Padding(30)
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                [
                    SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(Gold).Padding(FMargin(0,7,0,0))
                    [
                        SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(Ink).Padding(46)
                        [SNew(SBox).MinDesiredWidth(bAudio?630.f:880.f)[Body]]
                    ]
                ]
            ];
    }
public:
    virtual bool SupportsKeyboardFocus() const override { return true; }
    void BackFromPause()
    {
        if (Pages->GetActiveWidgetIndex()==1) Select(4);
        else Select(0);
    }
    SLATE_BEGIN_ARGS(SYataFront) {}
        SLATE_ARGUMENT(TFunction<void(bool)>, OnPauseDone)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args, APlayerController* Owner)
    {
        PC=Owner;
        EndPause=Args._OnPauseDone;
        bPauseScreen=static_cast<bool>(EndPause);
        Mix.Read();
        WhiteBrush=FCoreStyle::Get().GetBrush("WhiteBrush");
        ChildSlot
        [
            SAssignNew(Pages,SWidgetSwitcher)
            +SWidgetSwitcher::Slot()[bPauseScreen ? PausePanel() : Main()]
            +SWidgetSwitcher::Slot()[Card(true)]
            +SWidgetSwitcher::Slot()[Card(false)]
        ];
    }
};
}

void UYataFrontEndSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.IsGameWorld() || InWorld.GetNetMode()==NM_DedicatedServer) return;
    YataFront::FMix Settings;
    Settings.Read();
    Settings.Apply();
    const FString LevelName=UGameplayStatics::GetCurrentLevelName(&InWorld,true);
    if (InWorld.GetNetMode()==NM_Standalone && FSlateApplication::IsInitialized() &&
        (LevelName==TEXT("Shop_Layout") || LevelName.StartsWith(TEXT("Shop_Level"))))
    {
        TSharedRef<YataFront::FShopPauseInput> Keys=MakeShared<YataFront::FShopPauseInput>();
        TWeakObjectPtr<UYataFrontEndSubsystem> WeakThis(this);
        Keys->Toggle=[WeakThis](){return WeakThis.IsValid() && WeakThis->PauseKey();};
        PauseInput=Keys;
        FSlateApplication::Get().RegisterInputPreProcessor(PauseInput);
    }
    if (LevelName==TEXT("MainMenu_Level"))
        InWorld.GetTimerManager().SetTimer(MountTimer,this,&UYataFrontEndSubsystem::MountMenu,.1f,true);
}

void UYataFrontEndSubsystem::MountMenu()
{
    UWorld* W=GetWorld();
    if (!W || MenuLayer.IsValid()) return;
    APlayerController* Owner=W->GetFirstPlayerController();
    UGameViewportClient* Viewport=W->GetGameViewport();
    if (!Owner || !Owner->IsLocalController() || !Viewport) return;
    W->GetTimerManager().ClearTimer(MountTimer);
    MenuViewport=Viewport;
    MenuLayer=SNew(YataFront::SYataFront, Owner);
    Viewport->AddViewportWidgetContent(MenuLayer.ToSharedRef(),10000);
    Owner->bShowMouseCursor=true;
    FInputModeUIOnly Mode;
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Owner->SetInputMode(Mode);
}

bool UYataFrontEndSubsystem::PauseKey()
{
    UWorld* W=GetWorld();
    if (!W || bLeavingShop || W->bIsTearingDown) return false;
    UGameViewportClient* Viewport=W->GetGameViewport();
    APlayerController* Owner=W->GetFirstPlayerController();
    if (!Viewport || !Owner || !Owner->IsLocalController()) return false;
    const TSharedPtr<SViewport> GameView=Viewport->GetGameViewportWidget();
    if (!GameView.IsValid()) return false;
    const bool bGameFocus=GameView->HasKeyboardFocus() || GameView->HasFocusedDescendants();
    if (bOwnsPause && MenuLayer.IsValid())
    {
        if (!bGameFocus && !MenuLayer->HasKeyboardFocus() && !MenuLayer->HasFocusedDescendants()) return false;
        const auto Panel=StaticCastSharedPtr<YataFront::SYataFront>(MenuLayer);
        Panel->BackFromPause();
        if (bOwnsPause) FSlateApplication::Get().SetKeyboardFocus(MenuLayer,EFocusCause::SetDirectly);
        return true;
    }
    if (!bGameFocus || UGameplayStatics::IsGamePaused(W)) return false;
    if (!UGameplayStatics::SetGamePaused(W,true)) return false;
    bOwnsPause=true;
    bHadCursor=Owner->bShowMouseCursor;
    MenuViewport=Viewport;
    TWeakObjectPtr<UYataFrontEndSubsystem> WeakThis(this);
    MenuLayer=SNew(YataFront::SYataFront, Owner).OnPauseDone([WeakThis](bool bQuit)
    {
        if (WeakThis.IsValid()) WeakThis->ClosePause(bQuit);
    });
    Viewport->AddViewportWidgetContent(MenuLayer.ToSharedRef(),10000);
    Owner->bShowMouseCursor=true;
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(MenuLayer);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Owner->SetInputMode(Mode);
    FSlateApplication::Get().SetKeyboardFocus(MenuLayer,EFocusCause::SetDirectly);
    return true;
}

void UYataFrontEndSubsystem::ClosePause(bool bReturnToMenu)
{
    UWorld* W=GetWorld();
    if (!W || !bOwnsPause || bLeavingShop) return;
    if (UGameplayStatics::IsGamePaused(W) && !UGameplayStatics::SetGamePaused(W,false)) return;
    bOwnsPause=false;
    bLeavingShop=bReturnToMenu;
    if (MenuViewport.IsValid() && MenuLayer.IsValid())
        MenuViewport->RemoveViewportWidgetContent(MenuLayer.ToSharedRef());
    MenuLayer.Reset();
    if (APlayerController* Owner=W->GetFirstPlayerController())
    {
        Owner->bShowMouseCursor=bHadCursor;
        Owner->SetInputMode(FInputModeGameOnly());
        FSlateApplication::Get().SetAllUserFocusToGameViewport(EFocusCause::SetDirectly);
    }
    if (bReturnToMenu)
    {
        APlayerController* Second=UGameplayStatics::GetPlayerController(W,1);
        if (Second && Second->IsLocalController())
            UGameplayStatics::RemovePlayer(Second,true);
        UGameplayStatics::OpenLevel(W,FName(TEXT("/Game/MyStuff/Level/MainMenu_Level")));
    }
}

void UYataFrontEndSubsystem::Deinitialize()
{
    if (PauseInput.IsValid() && FSlateApplication::IsInitialized())
        FSlateApplication::Get().UnregisterInputPreProcessor(PauseInput);
    PauseInput.Reset();
    if (UWorld* W=GetWorld()) W->GetTimerManager().ClearTimer(MountTimer);
    if (MenuViewport.IsValid() && MenuLayer.IsValid())
        MenuViewport->RemoveViewportWidgetContent(MenuLayer.ToSharedRef());
    MenuLayer.Reset();
    Super::Deinitialize();
}
