#include "LabMenuOverlay.h"
#include "LabSimSubsystem.h"
#include "LabUiStyles.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "LabChemistCharacter.h"
#include "LabLocalizationSubsystem.h"
#include "LabScalabilitySubsystem.h"
#include "LabFont.h"
#include "Widgets/SWidget.h"
#include "Layout/Children.h"
#include "DynamicRHI.h"
#include "RHI.h"
#include "Misc/App.h"
#include "GameFramework/GameUserSettings.h"
#include "Widgets/Layout/SUniformGridPanel.h"

using namespace LabShell;

static TArray<FIntPoint> LabDisplaySizes(FIntPoint Desktop)
{
    TArray<FIntPoint> Sizes={{1280,720},{1280,800},{1600,900},{1920,1080},{1920,1200},
        {2560,1080},{2560,1440},{3840,2160}};
    if (Desktop.X>0 && Desktop.Y>0)
    {
        Sizes.RemoveAll([Desktop](FIntPoint V){ return V.X>Desktop.X || V.Y>Desktop.Y; });
        Sizes.AddUnique(Desktop);
    }
    return Sizes;
}

void SLabMenuOverlay::ApplyDisplay(UGameUserSettings* Settings)
{
    auto& P=Sim->Profile;
    const float Scale=Graphics->ResolutionPercent;
    const bool Restart=Graphics->bRestartForRHI;
    Settings->ApplySettings(false);
    Settings->ConfirmVideoMode();
    Settings->SaveSettings();
    P.DisplayMode=int32(Settings->GetFullscreenMode());
    P.DisplayWidth=Settings->GetScreenResolution().X;
    P.DisplayHeight=Settings->GetScreenResolution().Y;
    P.bVSync=Settings->IsVSyncEnabled();
    P.FpsLimit=FMath::RoundToInt(Settings->GetFrameRateLimit());
    Graphics->ApplyTier(Graphics->ActiveTier);
    Graphics->SetResolutionPercent(Scale);
    Graphics->bRestartForRHI=Restart;
    Sim->SaveProfile();
}

void SLabMenuOverlay::Video()
{
    Body->AddSlot().AutoHeight().Padding(0,0,0,15)
    [ SNew(STextBlock).ColorAndOpacity(TextSecondary).Font(LabFont::Get("Regular",13)).Text_Lambda([this]{
        return FText::FromString(FString::Printf(TEXT("%s    ·    %s    ·    %.0f FPS"), *GRHIAdapterName,
            GDynamicRHI ? GDynamicRHI->GetName() : TEXT("—"),VideoFrameSeconds>0 ? 1./VideoFrameSeconds : 0.));
    }) ];
    if (auto* Settings=UGameUserSettings::GetGameUserSettings())
    {
        auto Apply=[this,Settings]{ ApplyDisplay(Settings); };
        auto Choice=[this](const TCHAR* Key,const FString& Value,TFunction<void()> Next){
            Body->AddSlot().AutoHeight().Padding(0,4)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[LabText(Tr(Key),13)]
                +SHorizontalBox::Slot()[SettingsButton(Value,[this,Next]{ Next(); Refresh(); },true)]];
        };
        const TCHAR* Modes[]={TEXT("Fullscreen"),TEXT("Borderless"),TEXT("Windowed")};
        int32 Mode=int32(Settings->GetFullscreenMode());
        Choice(TEXT("DisplayMode"),Tr(Modes[Mode]),[Settings,Mode,Apply]{
            Settings->SetFullscreenMode(EWindowMode::Type((Mode+1)%3));
            Apply();
        });
        const FIntPoint Native=Settings->GetDesktopResolution();
        const FIntPoint Size=Settings->GetScreenResolution();
        Choice(TEXT("Resolution"),FString::Printf(TEXT("%d × %d"),Size.X,Size.Y)+(Size==Native ? TEXT("  ·  ")+Tr(TEXT("NativeSize")) : FString()),[Settings,Native,Size,Apply]{
            const auto Sizes=LabDisplaySizes(Native);
            Settings->SetScreenResolution(Sizes[(Sizes.Find(Size)+1)%Sizes.Num()]);
            Apply();
        });
        const int32 Cap=FMath::RoundToInt(Settings->GetFrameRateLimit());
        Choice(TEXT("FrameLimit"),Cap ? FString::FromInt(Cap) : Tr(TEXT("Unlimited")),[Settings,Cap,Apply]{
            const TArray<int32> Limits={30,60,90,120,0};
            Settings->SetFrameRateLimit(Limits[(Limits.Find(Cap)+1)%Limits.Num()]);
            Apply();
        });
        Toggle(Tr(TEXT("VSync")),Settings->IsVSyncEnabled(),[Settings,Apply](bool V){ Settings->SetVSyncEnabled(V); Apply(); });
    }
    int32 Level = 3;
    for (const TCHAR* Key : {TEXT("Ultra"),TEXT("High"),TEXT("Balanced"),TEXT("Potato")})
    {
        const bool Selected=int32(Graphics->ActiveTier)==Level;
        const auto Color=Selected ? OnAccent : TextPrimary;
        Body->AddSlot().AutoHeight().Padding(0,4)
        [
            SNew(SButton).ButtonStyle(ActionStyle(Selected)).ContentPadding(FMargin(16,8))
            .OnClicked_Lambda([this,Level]{
                Graphics->ApplyTier(ELabGraphicsTier(Level));
                Sim->Profile.GraphicsTier = Level;
                Sim->Profile.ResolutionScale = Graphics->ResolutionPercent;
                Sim->SaveProfile();
                Refresh();
                return FReply::Handled();
            })
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[LabText(Tr(Key),14,Color,Selected)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [LabText(Level>=2 ? TEXT("Lumen") : TEXT("SSR"),12,Selected ? OnAccent : TextSecondary)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(24,0,0,0)
                    [SNew(SBox).WidthOverride(64)[LabText(FString::Printf(TEXT("%.0f%%"),ULabScalabilitySubsystem::DefaultScale(Level)),13,Selected ? OnAccent : AccentPrimary,true)]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("check"),21,Selected ? OnAccent : FLinearColor::Transparent)]
            ]
        ];
        --Level;
    }
    if (Graphics->bRestartForRHI) Label(Tr(TEXT("Restart")));
    Slider(Tr(TEXT("Scale")),(Graphics->ResolutionPercent-50.f)/50.f,[this](float Value){
        Sim->Profile.GraphicsTier = int32(Graphics->ActiveTier);
        Sim->Profile.ResolutionScale = FMath::RoundToFloat(50.f + 50.f*Value);
        Graphics->SetResolutionPercent(Sim->Profile.ResolutionScale);
    },50,100);
    Slider(Tr(TEXT("FieldView")),(Sim->Profile.FieldOfView-70)/35,[this](float V){
        Sim->Profile.FieldOfView=FMath::RoundToFloat(70+35*V);
    },70,105,TEXT("°"));
    Slider(Tr(TEXT("Brightness")),Sim->Profile.Brightness,[this](float V){
        Sim->Profile.Brightness=FMath::Clamp(V,0.f,1.f);
    },0,100,TEXT("%"));
    SettingsPreview->AddSlot().AutoHeight()[LabText(Tr(TEXT("Brightness")),15,TextPrimary,true)];
    auto Swatches=SNew(SHorizontalBox);
    for (int32 I=0;I<7;++I)
        Swatches->AddSlot().FillWidth(1).Padding(I ? 3 : 0,0,0,0)
            [SNew(SBox).HeightOverride(84)[SNew(SBorder).BorderImage(&HudTile)
                .BorderBackgroundColor_Lambda([this,I]{
                    const float V=(I+1)/8.f;
                    const float Shade=FMath::Pow(V,FMath::Lerp(3.2f,1.2f,Sim->Profile.Brightness));
                    return FSlateColor(FLinearColor(Shade,Shade,Shade));
                })]];
    SettingsPreview->AddSlot().AutoHeight().Padding(0,18,0,0)[Swatches];
}

void SLabMenuOverlay::Audio()
{
    auto& P=Sim->Profile;
    Slider(Tr(TEXT("Master")),P.MasterVolume,[this](float V){ Sim->Profile.MasterVolume=V; },0,100,TEXT("%"),0);
    Slider(Tr(TEXT("Sfx")),P.SfxVolume,[this](float V){ Sim->Profile.SfxVolume=V; },0,100,TEXT("%"),1);
    Slider(Tr(TEXT("Ambience")),P.AmbienceVolume,[this](float V){ Sim->Profile.AmbienceVolume=V; },0,100,TEXT("%"),2);
    Slider(Tr(TEXT("UiVolume")),P.UiVolume,[this](float V){ Sim->Profile.UiVolume=V; },0,100,TEXT("%"),3);
    Slider(Tr(TEXT("Music")),P.MusicVolume,[this](float V){ Sim->Profile.MusicVolume=V; },0,100,TEXT("%"),4);
    SettingsPreview->AddSlot().AutoHeight()[LabText(Tr(TEXT("Audio")),15,TextPrimary,true)];
    const TCHAR* Labels[]={TEXT("Master"),TEXT("Sfx"),TEXT("Ambience"),TEXT("UiVolume"),TEXT("Music")};
    for (int32 Ch=0;Ch<5;++Ch)
    {
        auto Bars=SNew(SHorizontalBox);
        SettingsPreview->AddSlot().AutoHeight().Padding(0,12,0,5)[LabText(Tr(Labels[Ch]),13,TextSecondary)];
        SettingsPreview->AddSlot().AutoHeight()[Bars];
        for (int32 Seg=0;Seg<20;++Seg)
            Bars->AddSlot().FillWidth(1).Padding(1,0)
                [SNew(SBox).HeightOverride(16)[SNew(SBorder).BorderImage(&KeycapBrush)
                    .BorderBackgroundColor_Lambda([this,Ch,Seg]{
                        const auto& Profile=Sim->Profile;
                        const float Gains[]={Profile.MasterVolume,Profile.SfxVolume,Profile.AmbienceVolume,Profile.UiVolume,Profile.MusicVolume};
                        const bool Lit=!(Profile.MutedChannels & (1<<Ch)) && Gains[Ch]*20.f>Seg;
                        return FSlateColor(Lit ? AccentCyan : BorderSubtle.CopyWithNewOpacity(.35f));
                    })]];
    }
}

void SLabMenuOverlay::General()
{
    auto Grid=SNew(SUniformGridPanel).SlotPadding(FMargin(4));
    int32 I=0;
    for (const auto& Pair : Loc->Languages())
    {
        const FString Code=Pair.Key;
        const bool Active=Code==Loc->Language();
        const auto NativeName=Pair.Value.FindRef(TEXT("Language"));
        auto Choice=SNew(SLabRailButton).ButtonStyle(ActionStyle(Active)).ContentPadding(FMargin(16,14))
            .HAlign(HAlign_Fill).Cursor(EMouseCursor::Hand).AccessibleText(FText::FromString(NativeName))
            .OnClicked_Lambda([this,Code]{
                PressSound();
                Loc->Select(Code);
                Refresh();
                return FReply::Handled();
            })[SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()
                    [SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().FillWidth(1)[LabText(Code,11,Active ? AccentPrimary : TextMuted,true,false)]
                        +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).HeightOverride(17)
                            .Visibility(Active ? EVisibility::HitTestInvisible : EVisibility::Hidden)
                            [Icon(TEXT("check"),17,AccentPrimary)]]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)
                    [SNew(SBox).HeightOverride(27)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                        .HAlign(HAlign_Left).StretchDirection(EStretchDirection::DownOnly)
                        [LabText(NativeName,15,Active ? OnAccent : TextPrimary,true,false)]]]];
        Choice->SetMotionSource(Sim);
        Grid->AddSlot(I%3,I/3)[Choice];
        ++I;
    }
    Body->AddSlot().AutoHeight().Padding(0,0,0,24)[Grid];
}

void SLabMenuOverlay::ResetSettings()
{
    auto& P=Sim->Profile;
    P.bClassroom=P.bHardcore=P.bInvertY=P.bReducedMotion=Chemist->bReducedMotion=false;
    P.MasterVolume=P.SfxVolume=1;
    P.MusicVolume=.65f; P.UiVolume=.6f; P.AmbienceVolume=.5f; P.MutedChannels=0;
    P.MouseSensitivity=1; P.FieldOfView=90;
    P.ShakeStrength=.72f; P.bReduceFlash=false; P.Brightness=.75f;
    P.HudScale=1.f; P.SafeMargin=.05f; P.bShowCrosshair=true; P.bShowKeyHints=true;
    Chemist->RestoreBindings();
    if (auto* Settings=UGameUserSettings::GetGameUserSettings())
    {
        Settings->SetVSyncEnabled(false);
        Settings->SetFrameRateLimit(0);
        ApplyDisplay(Settings);
    }
    Graphics->ApplyTier(Graphics->ActiveTier);
    Graphics->SetResolutionPercent(ULabScalabilitySubsystem::DefaultScale(int32(Graphics->ActiveTier)));
    P.ResolutionScale=Graphics->ResolutionPercent;
    Sim->SaveProfile();
    Refresh();
}

void SLabMenuOverlay::Access()
{
    Toggle(Tr(TEXT("Classroom")),Sim->Profile.bClassroom,[this](bool V){
        Sim->Profile.bClassroom=V;
        if (V) Sim->Profile.bHardcore=false;
    });
    Label(Tr(TEXT("ClassNote")));
    Toggle(Tr(TEXT("Hardcore")),Sim->Profile.bHardcore,[this](bool V){
        Sim->Profile.bHardcore=V;
        if (V) Sim->Profile.bClassroom=false;
    });
    Label(Tr(TEXT("HardNote")));
    Toggle(Tr(TEXT("Motion")),Chemist->bReducedMotion,[this](bool V){
        Chemist->bReducedMotion=Sim->Profile.bReducedMotion=V;
    });
    Label(Tr(TEXT("MotionInfo")));
    Slider(Tr(TEXT("ShakeStrength")),Sim->Profile.ShakeStrength,[this](float V){
        Sim->Profile.ShakeStrength=FMath::Clamp(V,0.f,1.f);
    },0,100,TEXT("%"));
    Toggle(Tr(TEXT("ReduceFlash")),Sim->Profile.bReduceFlash,[this](bool V){
        Sim->Profile.bReduceFlash=V;
    });
    Slider(Tr(TEXT("HudScale")),(Sim->Profile.HudScale-.85f)/.40f,[this](float V){
        Sim->Profile.HudScale=FMath::Clamp(.85f+.40f*V,.85f,1.25f);
    },85,125,TEXT("%"));
    Slider(Tr(TEXT("SafeMargin")),Sim->Profile.SafeMargin/.08f,[this](float V){
        Sim->Profile.SafeMargin=FMath::Clamp(.08f*V,0.f,.08f);
    },0,8,TEXT("%"));
    Toggle(Tr(TEXT("ShowCrosshair")),Sim->Profile.bShowCrosshair,[this](bool V){
        Sim->Profile.bShowCrosshair=V;
    });
    Toggle(Tr(TEXT("ShowKeyHints")),Sim->Profile.bShowKeyHints,[this](bool V){
        Sim->Profile.bShowKeyHints=V;
    });
    SettingsPreview->AddSlot().AutoHeight()[LabText(Tr(TEXT("HudScale")),15,TextPrimary,true)];
    auto Hints=SNew(SHorizontalBox);
    for (const TCHAR* Id : {TEXT("Grab"),TEXT("Uncap"),TEXT("Inspect")})
        Hints->AddSlot().AutoWidth().Padding(2,0)[Keycap(Chemist->Binding(Id).GetDisplayName().ToString(),true)];
    SettingsPreview->AddSlot().AutoHeight().Padding(0,18,0,0)
        [SNew(SBox).HeightOverride(164)
            [SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceBase)
                .Padding_Lambda([this]{ const float M=Sim->Profile.SafeMargin; return FMargin(6+272*M,6+164*M); })
                [SNew(SBorder).BorderImage(&HudTile).BorderBackgroundColor(SurfaceHud.CopyWithNewOpacity(.4f)).Padding(8)
                    [SNew(SOverlay)
                        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
                        [SNew(SBox).WidthOverride_Lambda([this]{return FOptionalSize(74*Sim->Profile.HudScale);})
                            .HeightOverride_Lambda([this]{return FOptionalSize(22*Sim->Profile.HudScale);})
                            [Backdrop(AccentIce.CopyWithNewOpacity(.5f))]]
                        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                        [SNew(SBox).WidthOverride(5).HeightOverride(5)
                            .Visibility_Lambda([this]{return Sim->Profile.bShowCrosshair ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
                            [Backdrop(GoldGlow)]]
                        +SOverlay::Slot().VAlign(VAlign_Bottom)
                        [SNew(SBox).HeightOverride(30)
                            .Visibility_Lambda([this]{return Sim->Profile.bShowKeyHints ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
                            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Hints]]]]]]];
}

void SLabMenuOverlay::Controls()
{
    Slider(Tr(TEXT("Sensitivity")),(Sim->Profile.MouseSensitivity-.1f)/2.9f,[this](float V){
        Sim->Profile.MouseSensitivity=FMath::RoundToFloat(10.f+290.f*V)/100.f;
    },10,300);
    Toggle(Tr(TEXT("Invert")),Sim->Profile.bInvertY,[this](bool V){ Sim->Profile.bInvertY=V; });
    Body->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0,8)[SettingsButton(Tr(TEXT("Defaults")),[this]{
        Pending=NAME_None;
        BindNotice.Reset();
        Sim->Profile.MouseSensitivity=1;
        Sim->Profile.bInvertY=false;
        Chemist->RestoreBindings();
        Refresh();
    })];
    if (!BindNotice.IsEmpty()) Label(BindNotice);
    auto Left=SNew(SVerticalBox);
    auto Right=SNew(SVerticalBox);
    Body->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().Padding(0,0,16,0)[Left]
        +SHorizontalBox::Slot().Padding(16,0,0,0)[Right]];
    auto Group=[this](TSharedRef<SVerticalBox> Column,const TCHAR* Name,std::initializer_list<const TCHAR*> Actions){
        Column->AddSlot().AutoHeight().Padding(0,12,0,4)[LabText(Tr(Name),12,TextSecondary,true)];
        Column->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(1)[Backdrop(BorderSubtle)]];
        for (FName Id : Actions)
        {
            const FString Key=Pending==Id ? Tr(TEXT("Press")) : Chemist->Binding(Id).GetDisplayName().ToString();
            Column->AddSlot().AutoHeight().Padding(0,4)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[LabText(Loc->Text(Id.ToString()),13)]
                +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(132)[Button(Key,[this,Id]{
                    Pending=Id;
                    BindNotice.Reset();
                    Refresh();
                },Pending==Id)]]];
        }
    };
    Group(Left,TEXT("MoveGroup"),{TEXT("MoveForward"),TEXT("MoveBack"),TEXT("MoveLeft"),TEXT("MoveRight")});
    const std::initializer_list<const TCHAR*> LabActions={
        TEXT("Grab"),TEXT("Uncap"),TEXT("Inspect"),TEXT("Reset"),TEXT("Indicator"),TEXT("Hood")};
    Group(Right,TEXT("LabActions"),LabActions);
    Group(Left,TEXT("SystemKeys"),{TEXT("Tutorial"),TEXT("SupplyCabinet")});
    Left->AddSlot().AutoHeight().Padding(0,8)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot()[LabText(Tr(TEXT("Menu")),13)]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(116)[LabText(TEXT("Tab / Esc"),13,TextSecondary)]]];
    SettingsPreview->AddSlot().AutoHeight()[LabText(Tr(TEXT("MoveGroup")),15,TextPrimary,true)];
    auto Keys=SNew(SVerticalBox);
    SettingsPreview->AddSlot().AutoHeight().Padding(0,16)
        [SNew(SBox).HeightOverride(96)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
            .StretchDirection(EStretchDirection::DownOnly)[Keys]]];
    Keys->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,4)
        [Keycap(Chemist->Binding(TEXT("MoveForward")).GetDisplayName().ToString())];
    auto Lower=SNew(SHorizontalBox);
    Keys->AddSlot().AutoHeight().HAlign(HAlign_Center)[Lower];
    for (const TCHAR* Id : {TEXT("MoveLeft"),TEXT("MoveBack"),TEXT("MoveRight")})
        Lower->AddSlot().AutoWidth().Padding(2,0)[Keycap(Chemist->Binding(Id).GetDisplayName().ToString())];
    SettingsPreview->AddSlot().AutoHeight().Padding(0,8)[LabText(Tr(TEXT("LabActions")),15,TextPrimary,true)];
    for (const TCHAR* Id : LabActions)
        SettingsPreview->AddSlot().AutoHeight().Padding(0,4)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().VAlign(VAlign_Center)[LabText(Tr(Id),13,TextSecondary)]
                +SHorizontalBox::Slot().AutoWidth().Padding(6,0)[SNew(SBox).MaxDesiredWidth(102)
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFitX).StretchDirection(EStretchDirection::DownOnly)
                        [Keycap(Chemist->Binding(Id).GetDisplayName().ToString(),true)]]]];
}

#if WITH_EDITOR
// Exercise the Slate controls in a disposable user directory and verify both
// save formats in a second game process. No writes to the player's profile.
bool SLabMenuOverlay::TestSettings(bool ReadBack)
{
    auto* Settings=UGameUserSettings::GetGameUserSettings();
    if (!Settings || !FParse::Param(FCommandLine::Get(),TEXT("LabSettingsTest"))) return false;
    const auto& P=Sim->Profile;
#define LAB_SETTING(expr) if (!(expr)) { UE_LOG(LogTemp,Error,TEXT("Settings check failed at %d"),__LINE__); return false; }
    if (!ReadBack)
    {
        auto Find=[this](FName Type,int32 Index) -> TSharedPtr<SWidget> {
            TArray<TSharedRef<SWidget>> Nodes{Body.ToSharedRef()};
            while (Nodes.Num())
            {
                auto Node=Nodes.Pop();
                if (Node->GetType()==Type && Index--==0) return Node;
                auto* Children=Node->GetChildren();
                if (Children)
                    for (int32 I=Children->Num()-1; I>=0; --I) Nodes.Add(Children->GetChildAt(I));
            }
            return nullptr;
        };
        auto Click=[Find](int32 Index){
            auto Target=StaticCastSharedPtr<SLabRailButton>(Find(TEXT("SLabRailButton"),Index));
            if (!Target) return false;
            Target->SimulateClick();
            return true;
        };
        auto Slide=[Find](int32 Index,float V){
            auto Target=StaticCastSharedPtr<SLabSlider>(Find(TEXT("SLabSlider"),Index));
            if (!Target) return false;
            Target->TestCommit(V);
            return true;
        };
        Settings->SetFullscreenMode(EWindowMode::Windowed);
        Settings->SetScreenResolution(FIntPoint(1280,720));
        Settings->SetVSyncEnabled(false);
        Settings->SetFrameRateLimit(60);
        ApplyDisplay(Settings);
        ShowPage(ELabPage::Video);
        LAB_SETTING(Click(0) && P.DisplayMode==int32(EWindowMode::Fullscreen));
        LAB_SETTING(Click(0) && P.DisplayMode==int32(EWindowMode::WindowedFullscreen));
        LAB_SETTING(Click(0) && P.DisplayMode==int32(EWindowMode::Windowed));
        Settings->SetScreenResolution(FIntPoint(1280,720));
        ShowPage(ELabPage::Video);
        const auto UHD=LabDisplaySizes({3840,2160});
        LAB_SETTING(UHD.Num()==8 && UHD.Contains(FIntPoint(1280,800)) && UHD.Contains(FIntPoint(1920,1200)) &&
            UHD.Contains(FIntPoint(2560,1080)) && UHD.Contains(FIntPoint(3840,2160)));
        LAB_SETTING(UHD.Contains(FIntPoint(1600,900)) && UHD.Contains(FIntPoint(1920,1080)) && UHD.Contains(FIntPoint(2560,1440)));
        LAB_SETTING(LabDisplaySizes({1280,720}).Num()==1 && LabDisplaySizes({2560,1080}).Num()==5);
        const auto Available=LabDisplaySizes(Settings->GetDesktopResolution());
        for (int32 I=1;I<=Available.Num();++I)
        {
            const auto Expected=Available[I%Available.Num()];
            LAB_SETTING(Click(1) && P.DisplayWidth==Expected.X && P.DisplayHeight==Expected.Y);
        }
        Settings->SetScreenResolution(FIntPoint(1280,720));
        ApplyDisplay(Settings);
        ShowPage(ELabPage::Video);
        for (const int32 Limit : {90,120,0,30,60,90})
        {
            LAB_SETTING(Click(2) && P.FpsLimit==Limit);
        }
        for (int32 Level : {3,2,0,1})
        {
            auto Preset=StaticCastSharedPtr<SButton>(Find(TEXT("SButton"),3-Level));
            LAB_SETTING(Preset.IsValid());
            Preset->SimulateClick();
            LAB_SETTING(P.GraphicsTier==Level && P.ResolutionScale==Graphics->ResolutionPercent);
        }
        LAB_SETTING(Click(3) && P.bVSync);
        LAB_SETTING(Slide(0,.6f) && Slide(1,.8f));
        ShowPage(ELabPage::Audio);
        for (int32 I=0;I<5;++I)
        {
            LAB_SETTING(Slide(I,FMath::Min(1.f,.2f*(I+1))));
            LAB_SETTING(Click(I) && (P.MutedChannels & (1<<I)));
            if (I!=1) { LAB_SETTING(Click(I) && !(P.MutedChannels & (1<<I))); }
        }
        ShowPage(ELabPage::Controls);
        LAB_SETTING(Chemist->ApplyCustomKeybind(TEXT("MoveForward"),EKeys::S));
        LAB_SETTING(Chemist->Binding(TEXT("MoveBack"))==EKeys::W);
        LAB_SETTING(Click(1) && Chemist->Binding(TEXT("MoveForward"))==EKeys::W);
        LAB_SETTING(Slide(0,.5f) && Click(0));
        LAB_SETTING(Chemist->ApplyCustomKeybind(TEXT("MoveForward"),EKeys::Z));
        ShowPage(ELabPage::General);
        LAB_SETTING(Click(11));
        ShowPage(ELabPage::Access);
        LAB_SETTING(!P.bClassroom && !P.bHardcore);
        LAB_SETTING(Click(0) && P.bClassroom && !P.bHardcore);
        LAB_SETTING(Click(1) && !P.bClassroom && P.bHardcore);
        LAB_SETTING(Click(1) && !P.bClassroom && !P.bHardcore);
        LAB_SETTING(Click(2));
        Loc->Select(TEXT("vi"));
        LAB_SETTING(Sim->SaveProfile());
    }
    UE_LOG(LogTemp,Display,TEXT("LAB_SETTINGS_DATA read=%d mouse=%.8f scale=%.2f fov=%.1f mode=%d size=%dx%d limit=%d vsync=%d mute=%d engine=%dx%d"),
        int32(ReadBack),P.MouseSensitivity,P.ResolutionScale,P.FieldOfView,P.DisplayMode,P.DisplayWidth,P.DisplayHeight,
        P.FpsLimit,int32(P.bVSync),P.MutedChannels,Settings->GetScreenResolution().X,Settings->GetScreenResolution().Y);
    LAB_SETTING(P.bReducedMotion && Chemist->bReducedMotion && P.bInvertY && P.FieldOfView==98);
    LAB_SETTING(FMath::IsNearlyEqual(P.MouseSensitivity,1.55f,UE_KINDA_SMALL_NUMBER));
    LAB_SETTING(P.ResolutionScale==80);
    LAB_SETTING(P.Language==TEXT("vi") && Chemist->Binding(TEXT("MoveForward"))==EKeys::Z);
    LAB_SETTING(P.DisplayWidth==1280 && P.DisplayHeight==720 && P.DisplayMode==int32(EWindowMode::Windowed));
    LAB_SETTING(P.FpsLimit==90 && P.bVSync && P.MutedChannels==2);
    LAB_SETTING(FMath::IsNearlyEqual(P.MasterVolume,.2f) && FMath::IsNearlyEqual(P.SfxVolume,.4f));
    LAB_SETTING(FMath::IsNearlyEqual(P.AmbienceVolume,.6f) && FMath::IsNearlyEqual(P.UiVolume,.8f) && FMath::IsNearlyEqual(P.MusicVolume,1.f));
    LAB_SETTING(Sim->GetSfxVolume()==0 && Sim->GetMasterVolume()>0 && Sim->GetMusicVolume()>0);
    LAB_SETTING(Settings->IsVSyncEnabled() && Settings->GetFrameRateLimit()==90);
    LAB_SETTING(Settings->GetScreenResolution()==FIntPoint(1280,720) && Settings->GetFullscreenMode()==EWindowMode::Windowed);
#undef LAB_SETTING
    return true;
}
#endif
