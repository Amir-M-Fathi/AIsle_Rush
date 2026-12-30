#include "YataFrontEndSubsystem.h"
#include "Aisle_RushGameState.h"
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
    TFunction<bool(const FKey&, bool)> MenuKey;
    virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
    virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        const FKey Key=Event.GetKey();
        const TPair<FKey, uint32> Entry(Key, Event.GetUserIndex());
        if (IsPauseKey(Key))
        {
            if (!Key.IsGamepadKey() && (Event.IsAltDown() || Event.IsControlDown() || Event.IsCommandDown() || Event.IsShiftDown())) return false;
            if (Event.IsRepeat()) return ConsumedKeys.Contains(Entry);
            const bool bHandled=Toggle && Toggle();
            if (bHandled) ConsumedKeys.AddUnique(Entry);
            return bHandled;
        }
        if (IsStickDirectionKey(Key))
        {
            if (MenuKey && bPauseOpen && bPauseOpen()) return true;
            return false;
        }
        if (IsNavKey(Key) && MenuKey)
        {
            if (Event.IsRepeat() && !ConsumedKeys.Contains(Entry) && !IsDirectionKey(Key)) return false;
            const bool bHandled=MenuKey(Key, Event.IsRepeat());
            if (bHandled) ConsumedKeys.AddUnique(Entry);
            return bHandled;
        }
        return false;
    }
    virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        const FKey Key=Event.GetKey();
        if (!IsPauseKey(Key) && !IsNavKey(Key) && !IsStickDirectionKey(Key)) return false;
        return ConsumedKeys.RemoveSingle(TPair<FKey, uint32>(Key, Event.GetUserIndex()))>0;
    }
    virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event) override
    {
        if (!MenuKey) return false;
        const FKey Key=Event.GetKey();
        const bool bX=(Key==EKeys::Gamepad_LeftX);
        const bool bY=(Key==EKeys::Gamepad_LeftY);
        if (!bX && !bY) return false;
        const float Val=Event.GetAnalogValue();
        FIntPoint& State=LastStick.FindOrAdd(Event.GetUserIndex());
        int32& Prev=bX ? State.X : State.Y;
        if (bPauseOpen && !bPauseOpen())
        {
            Prev=0;
            return false;
        }
        const float On=0.55f;
        const float Off=0.30f;
        int32 Dir=Prev;
        if (Val>=On) Dir=1;
        else if (Val<=-On) Dir=-1;
        else if (FMath::Abs(Val)<=Off) Dir=0;
        if (Dir==Prev) return false;
        Prev=Dir;
        if (Dir==0) return false;
        const FKey NavKey=bX
            ? (Dir>0 ? EKeys::Gamepad_DPad_Right : EKeys::Gamepad_DPad_Left)
            : (Dir>0 ? EKeys::Gamepad_DPad_Up : EKeys::Gamepad_DPad_Down);
        return MenuKey(NavKey, false);
    }
    TFunction<bool()> bPauseOpen;
private:
    static bool IsPauseKey(const FKey& Key)
    {
        return Key==EKeys::Escape || Key==EKeys::P || Key==EKeys::Gamepad_Special_Right;
    }
    static bool IsStickDirectionKey(const FKey& Key)
    {
        return Key==EKeys::Gamepad_LeftStick_Up || Key==EKeys::Gamepad_LeftStick_Down ||
               Key==EKeys::Gamepad_LeftStick_Left || Key==EKeys::Gamepad_LeftStick_Right;
    }
    static bool IsDirectionKey(const FKey& Key)
    {
        return Key==EKeys::Gamepad_DPad_Up || Key==EKeys::Gamepad_DPad_Down ||
               Key==EKeys::Gamepad_DPad_Left || Key==EKeys::Gamepad_DPad_Right ||
               Key==EKeys::Up || Key==EKeys::Down || Key==EKeys::Left || Key==EKeys::Right ||
               Key==EKeys::W || Key==EKeys::S || Key==EKeys::A || Key==EKeys::D;
    }
    static bool IsNavKey(const FKey& Key)
    {
        return IsDirectionKey(Key) ||
               Key==EKeys::Gamepad_FaceButton_Bottom || Key==EKeys::Gamepad_FaceButton_Right ||
               Key==EKeys::Enter || Key==EKeys::SpaceBar || Key==EKeys::Virtual_Gamepad_Accept.GetVirtualKey();
    }
    TArray<TPair<FKey, uint32>> ConsumedKeys;
    TMap<uint32, FIntPoint> LastStick;
};

class SYataFront : public SCompoundWidget
{
    TWeakObjectPtr<APlayerController> PC;
    FMix Mix;
    TFunction<void(bool)> EndPause;
    TFunction<void(bool)> EndMatch;
    FString EndTitle;
    FString EndSubtitle;
    bool bPauseScreen=false;
    bool bEndScreen=false;
    TSharedPtr<SWidgetSwitcher> Pages;
    const FSlateBrush* WhiteBrush=nullptr;
    int32 Hover=-1;
    int32 OptionRow=0;
    TSharedRef<SWidget> Label(const TCHAR* Copy,int32 Pt,FLinearColor Color)
    {
        return SNew(STextBlock).Text(FText::FromString(Copy))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold",Pt)).ColorAndOpacity(Color);
    }
    FReply Select(int32 Id)
    {
        if (!PC.IsValid()) return FReply::Handled();
        if (bEndScreen && (Id==10 || Id==11))
        {
            const TSharedRef<SWidget> Guard=AsShared();
            EndMatch(Id==10);
            return FReply::Handled();
        }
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
            const int32 NextPage=(Id>=4 ? 0 : Id);
            Pages->SetActiveWidgetIndex(NextPage);
            if (bPauseScreen)
            {
                if (NextPage==1)
                {
                    OptionRow=0;
                    Hover=-1;
                }
                else
                {
                    Hover=0;
                }
                FSlateApplication::Get().SetKeyboardFocus(AsShared(),EFocusCause::SetDirectly);
            }
            else
            {
                Hover=-1;
            }
        }
        return FReply::Handled();
    }
    TSharedRef<SWidget> Button(const TCHAR* Copy,int32 Id)
    {
        return SNew(SButton)
            .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill).ContentPadding(0)
            .OnHovered_Lambda([this,Id]()
            {
                Hover=Id;
                if (bPauseScreen && Pages.IsValid() && Pages->GetActiveWidgetIndex()==1 && Id==4)
                    OptionRow=2;
            })
            .OnUnhovered_Lambda([this,Id]()
            {
                if (!bPauseScreen && !bEndScreen && Hover==Id) Hover=-1;
            })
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
    TSharedRef<SWidget> EndPanel()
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
                                +SVerticalBox::Slot().AutoHeight().Padding(18,0,0,8)[Label(*EndTitle,32,Cream)]
                                +SVerticalBox::Slot().AutoHeight().Padding(18,0,0,20)[Label(*EndSubtitle,14,Gold)]
                                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(62)[Button(TEXT("RETRY"),10)]]
                                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(62)[Button(TEXT("MAIN MENU"),11)]]
                            ]
                        ]
                    ]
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
        const int32 Row=bMusic ? 0 : 1;
        return SNew(SBorder).BorderImage(WhiteBrush)
            .BorderBackgroundColor_Lambda([this,Row]()
            {
                const bool bSel=bPauseScreen && Pages.IsValid() && Pages->GetActiveWidgetIndex()==1 && OptionRow==Row;
                return FSlateColor(bSel ? Gold : Ink);
            })
            .Padding(FMargin(6,0,0,0))
            [
                SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(Ink).Padding(FMargin(14,8,10,8))
                [
                    SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().FillWidth(1)
                        [
                            SNew(STextBlock).Text(FText::FromString(bMusic?TEXT("MUSIC"):TEXT("SFX")))
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold",23))
                            .ColorAndOpacity_Lambda([this,Row]()
                            {
                                const bool bSel=bPauseScreen && Pages.IsValid() && Pages->GetActiveWidgetIndex()==1 && OptionRow==Row;
                                return FSlateColor(bSel ? Gold : Cream);
                            })
                        ]
                        +SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",23)).ColorAndOpacity(Gold)
                            .Text_Lambda([this,bMusic](){return FText::FromString(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(100.f*(bMusic?Mix.Music:Mix.SFX))));})
                        ]
                    ]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,10)
                    [
                        SNew(SSlider).SliderHandleColor(Gold).SliderBarColor(Cream).StepSize(.01f)
                        .Value_Lambda([this,bMusic](){return bMusic?Mix.Music:Mix.SFX;})
                        .OnValueChanged_Lambda([this,bMusic,Row](float V)
                        {
                            if (bPauseScreen) { OptionRow=Row; Hover=-1; }
                            (bMusic?Mix.Music:Mix.SFX)=V;Mix.Apply();
                        })
                        .OnMouseCaptureEnd_Lambda([this](){Mix.Save();})
                    ]
                ]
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
                TEXT("Black Friday at Yata  |  The Last Loaf"),
                TEXT("On Black Friday morning, two friends made a pact outside Yata:"),
                TEXT("whoever finishes shopping first buys breakfast for the other."),
                TEXT("As the doors swung open, the loudspeaker boomed: \"You only have three minutes!\""),
                TEXT("Two minutes and fifty seconds later, both reached the bread aisle."),
                TEXT("Two shopping lists, two full carts, and only one loaf left!"),
                TEXT("So tell us - who's buying breakfast?"),
                TEXT("We built \"Yata Rush\" for the fictional store \"Yata\" to show"),
                TEXT("how products and discounts from stores like Walmart"),
                TEXT("or Shahrvand can be turned into an advergame adventure.")};
            int32 Line=0;
            for (const TCHAR* Copy: Lines)
            {
                Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,Line==7?18:3,0,3)
                    [Label(Copy,Line==0?24:20,(Line==0 || Line==6)?Gold:Cream)];
                ++Line;
            }
            Body->AddSlot().AutoHeight().Padding(0,24,0,5)[Label(TEXT("Mehrdad Ashjaee   /   Amirmohammad Fathi"),21,Gold)];
            Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,12,0,4)
                [Label(TEXT("Selected 3D models in this game are sourced from Kenney's asset packs."),18,Cream)];
            Body->AddSlot().AutoHeight().HAlign(HAlign_Left)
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
    bool HandlePauseNavKey(const FKey& Key, bool bRepeat)
    {
        if (!Pages.IsValid()) return false;
        const bool bUp=(Key==EKeys::Gamepad_DPad_Up || Key==EKeys::Gamepad_LeftStick_Up || Key==EKeys::Up || Key==EKeys::W);
        const bool bDown=(Key==EKeys::Gamepad_DPad_Down || Key==EKeys::Gamepad_LeftStick_Down || Key==EKeys::Down || Key==EKeys::S);
        const bool bLeft=(Key==EKeys::Gamepad_DPad_Left || Key==EKeys::Gamepad_LeftStick_Left || Key==EKeys::Left || Key==EKeys::A);
        const bool bRight=(Key==EKeys::Gamepad_DPad_Right || Key==EKeys::Gamepad_LeftStick_Right || Key==EKeys::Right || Key==EKeys::D);
        const bool bAccept=(Key==EKeys::Gamepad_FaceButton_Bottom || Key==EKeys::Enter || Key==EKeys::SpaceBar || Key==EKeys::Virtual_Gamepad_Accept.GetVirtualKey());
        const bool bBack=(Key==EKeys::Gamepad_FaceButton_Right);
        if (bEndScreen)
        {
            if (bUp || bDown)
            {
                Hover=(Hover==10) ? 11 : 10;
                return true;
            }
            if (bAccept)
            {
                if (!bRepeat) Select(Hover==11 ? 11 : 10);
                return true;
            }
            return bBack;
        }
        if (!bPauseScreen) return false;
        const int32 Page=Pages->GetActiveWidgetIndex();
        if (Page==0)
        {
            static constexpr int32 PauseIds[]={0,1,3};
            if (bUp || bDown)
            {
                int32 Idx=0;
                for (int32 i=0;i<3;++i) if (PauseIds[i]==Hover) { Idx=i; break; }
                Idx=(Idx + (bDown ? 1 : 2)) % 3;
                Hover=PauseIds[Idx];
                return true;
            }
            if (bAccept)
            {
                if (!bRepeat) Select(Hover>=0 ? Hover : 0);
                return true;
            }
            if (bBack)
            {
                if (!bRepeat) BackFromPause();
                return true;
            }
            return false;
        }
        if (Page==1)
        {
            if (bUp || bDown)
            {
                OptionRow=(OptionRow + (bDown ? 1 : 2)) % 3;
                Hover=(OptionRow==2) ? 4 : -1;
                return true;
            }
            if ((bLeft || bRight) && (OptionRow==0 || OptionRow==1))
            {
                float& Target=(OptionRow==0) ? Mix.Music : Mix.SFX;
                Target=FMath::Clamp(Target + (bRight ? 0.05f : -0.05f), 0.f, 1.f);
                Mix.Apply();
                Mix.Save();
                return true;
            }
            if (bAccept)
            {
                if (!bRepeat && OptionRow==2) Select(4);
                return true;
            }
            if (bBack)
            {
                if (!bRepeat) BackFromPause();
                return true;
            }
            return false;
        }
        return false;
    }
    SLATE_BEGIN_ARGS(SYataFront) {}
        SLATE_ARGUMENT(TFunction<void(bool)>, OnPauseDone)
        SLATE_ARGUMENT(TFunction<void(bool)>, OnEndDone)
        SLATE_ARGUMENT(FString, EndTitleText)
        SLATE_ARGUMENT(FString, EndSubtitleText)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args, APlayerController* Owner)
    {
        PC=Owner;
        EndPause=Args._OnPauseDone;
        EndMatch=Args._OnEndDone;
        EndTitle=Args._EndTitleText;
        EndSubtitle=Args._EndSubtitleText;
        bPauseScreen=static_cast<bool>(EndPause);
        bEndScreen=static_cast<bool>(EndMatch);
        Hover=bEndScreen ? 10 : (bPauseScreen ? 0 : -1);
        OptionRow=0;
        Mix.Read();
        WhiteBrush=FCoreStyle::Get().GetBrush("WhiteBrush");
        ChildSlot
        [
            SAssignNew(Pages,SWidgetSwitcher)
            +SWidgetSwitcher::Slot()[bEndScreen ? EndPanel() : (bPauseScreen ? PausePanel() : Main())]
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
        Keys->bPauseOpen=[WeakThis](){return WeakThis.IsValid() && (WeakThis->bOwnsPause || WeakThis->bOwnsEndMenu) && WeakThis->MenuLayer.IsValid();};
        Keys->MenuKey=[WeakThis](const FKey& Key, bool bRepeat){return WeakThis.IsValid() && WeakThis->PauseNavKey(Key, bRepeat);};
        PauseInput=Keys;
        FSlateApplication::Get().RegisterInputPreProcessor(PauseInput);
        InWorld.GetTimerManager().SetTimer(MatchWatchTimer,this,&UYataFrontEndSubsystem::CheckMatchEnd,0.2f,true);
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

void UYataFrontEndSubsystem::CheckMatchEnd()
{
    UWorld* W=GetWorld();
    if (!W || bLeavingShop || bScheduledEndMenu) return;
    const AAisle_RushGameState* GS=W->GetGameState<AAisle_RushGameState>();
    if (!GS || GS->MatchPhase!=EAisleMatchPhase::Finished) return;
    bScheduledEndMenu=true;
    W->GetTimerManager().ClearTimer(MatchWatchTimer);
    W->GetTimerManager().SetTimer(EndMenuTimer,this,&UYataFrontEndSubsystem::ShowEndMenu,5.0f,false);
}

void UYataFrontEndSubsystem::ShowEndMenu()
{
    UWorld* W=GetWorld();
    if (!W || bLeavingShop || bOwnsEndMenu || W->bIsTearingDown) return;
    UGameViewportClient* Viewport=W->GetGameViewport();
    APlayerController* Owner=W->GetFirstPlayerController();
    if (!Viewport || !Owner || !Owner->IsLocalController()) return;
    if (bOwnsPause)
    {
        if (MenuViewport.IsValid() && MenuLayer.IsValid())
            MenuViewport->RemoveViewportWidgetContent(MenuLayer.ToSharedRef());
        MenuLayer.Reset();
        bOwnsPause=false;
    }
    const AAisle_RushGameState* GS=W->GetGameState<AAisle_RushGameState>();
    FString Title=TEXT("MATCH OVER");
    FString Subtitle=TEXT("TIME UP");
    if (GS)
    {
        Title=GS->bIsDraw ? TEXT("DRAW!") : FString::Printf(TEXT("%s WINS!"), *GS->WinnerName.ToUpper());
        Subtitle=(GS->WinnerChecklistRequired>0)
            ? FString::Printf(TEXT("CHECKOUT  %d / %d"), GS->WinnerChecklistCount, GS->WinnerChecklistRequired)
            : TEXT("MATCH COMPLETE");
    }
    UGameplayStatics::SetGamePaused(W,true);
    bOwnsEndMenu=true;
    bHadCursor=Owner->bShowMouseCursor;
    MenuViewport=Viewport;
    TWeakObjectPtr<UYataFrontEndSubsystem> WeakThis(this);
    MenuLayer=SNew(YataFront::SYataFront, Owner)
        .EndTitleText(Title)
        .EndSubtitleText(Subtitle)
        .OnEndDone([WeakThis](bool bRetry)
        {
            if (WeakThis.IsValid()) WeakThis->CloseEndMenu(bRetry);
        });
    Viewport->AddViewportWidgetContent(MenuLayer.ToSharedRef(),10000);
    Owner->bShowMouseCursor=true;
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(MenuLayer);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Owner->SetInputMode(Mode);
    FSlateApplication::Get().SetKeyboardFocus(MenuLayer,EFocusCause::SetDirectly);
}

void UYataFrontEndSubsystem::CloseEndMenu(bool bRetry)
{
    UWorld* W=GetWorld();
    if (!W || !bOwnsEndMenu || bLeavingShop) return;
    if (UGameplayStatics::IsGamePaused(W)) UGameplayStatics::SetGamePaused(W,false);
    bOwnsEndMenu=false;
    bLeavingShop=true;
    if (MenuViewport.IsValid() && MenuLayer.IsValid())
        MenuViewport->RemoveViewportWidgetContent(MenuLayer.ToSharedRef());
    MenuLayer.Reset();
    if (APlayerController* Owner=W->GetFirstPlayerController())
    {
        Owner->bShowMouseCursor=false;
        Owner->SetInputMode(FInputModeGameOnly());
        FSlateApplication::Get().SetAllUserFocusToGameViewport(EFocusCause::SetDirectly);
    }
    APlayerController* Second=UGameplayStatics::GetPlayerController(W,1);
    if (Second && Second->IsLocalController())
        UGameplayStatics::RemovePlayer(Second,true);
    const FString TargetMap=bRetry ? UGameplayStatics::GetCurrentLevelName(W,true) : FString(TEXT("/Game/MyStuff/Level/MainMenu_Level"));
    UGameplayStatics::OpenLevel(W,FName(*TargetMap));
}

bool UYataFrontEndSubsystem::PauseKey()
{
    UWorld* W=GetWorld();
    if (!W || bLeavingShop || bOwnsEndMenu || W->bIsTearingDown) return false;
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

bool UYataFrontEndSubsystem::PauseNavKey(const FKey& Key, bool bRepeat)
{
    UWorld* W=GetWorld();
    if (!W || (!bOwnsPause && !bOwnsEndMenu) || bLeavingShop || W->bIsTearingDown || !MenuLayer.IsValid()) return false;
    const auto Panel=StaticCastSharedPtr<YataFront::SYataFront>(MenuLayer);
    return Panel->HandlePauseNavKey(Key, bRepeat);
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
    if (UWorld* W=GetWorld())
    {
        W->GetTimerManager().ClearTimer(MountTimer);
        W->GetTimerManager().ClearTimer(MatchWatchTimer);
        W->GetTimerManager().ClearTimer(EndMenuTimer);
    }
    if (MenuViewport.IsValid() && MenuLayer.IsValid())
        MenuViewport->RemoveViewportWidgetContent(MenuLayer.ToSharedRef());
    MenuLayer.Reset();
    Super::Deinitialize();
}
