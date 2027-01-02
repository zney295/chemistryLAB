#include "LabUiStyles.h"
#include "LabMenuOverlay.h"
#include "LabSimSubsystem.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "LabChemistCharacter.h"
#include "LabFont.h"
#include "LabAudio.h"
#include "Framework/Application/SlateApplication.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Engine/Texture2D.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Brushes/SlateNoResource.h"

namespace LabShell
{
const FScrollBoxStyle* GlassScrollBoxStyle()
{
    static const FScrollBoxStyle Style=[]{
        auto Result=FCoreStyle::Get().GetWidgetStyle<FScrollBoxStyle>("ScrollBox");
        Result.SetTopShadowBrush(FSlateNoResource()).SetBottomShadowBrush(FSlateNoResource());
        return Result;
    }();
    return &Style;
}

const FScrollBarStyle* ScrollStyle()
{
    static const FScrollBarStyle Style=[]{
        FScrollBarStyle Result=FCoreStyle::Get().GetWidgetStyle<FScrollBarStyle>("ScrollBar");
        Result.VerticalBackgroundImage=FSlateRoundedBoxBrush(SurfaceInput,3.f);
        Result.HorizontalBackgroundImage=Result.VerticalBackgroundImage;
        Result.NormalThumbImage=FSlateRoundedBoxBrush(Swatch(0x8194AE),3.f);
        Result.HoveredThumbImage=FSlateRoundedBoxBrush(AccentIce,3.f);
        Result.DraggedThumbImage=FSlateRoundedBoxBrush(AccentCyan,3.f);
        return Result;
    }();
    return &Style;
}

class SLabRailMark final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLabRailMark) : _Gear(false) {}
        SLATE_ARGUMENT(bool,Gear)
    SLATE_END_ARGS()
    bool Gear=false;
    void Construct(const FArguments& Args)
    {
        Gear=Args._Gear;
        SetVisibility(EVisibility::HitTestInvisible);
    }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
                  int32 Layer, const FWidgetStyle&, bool) const override
    {
        const FVector2f Size(G.GetLocalSize());
        if (Gear)
        {
            for (int Ring=0;Ring<2;++Ring)
            {
                TArray<FVector2f> Points;
                for (int N=0;N<=48;++N)
                {
                    const float T=N*(2.f*PI/48.f);
                    const float R=Ring ? .15f : (N%6>=2 && N%6<=4 ? .45f : .345f);
                    Points.Add(Size*.5f+FVector2f(FMath::Cos(T),FMath::Sin(T))*R*Size.X);
                }
                FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,AccentCyan,true,1.8f);
            }
            return Layer;
        }
        static const FSlateRoundedBoxBrush Selection(FLinearColor::White,9.f);
        static const FSlateRoundedBoxBrush Marker(FLinearColor::White,1.5f);
        FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(),
            &Selection,ESlateDrawEffect::None,SurfaceActive);
        if (Size.Y>16.f)
            FSlateDrawElement::MakeBox(Out,Layer+1,G.ToPaintGeometry(FVector2f(3,Size.Y-16.f),
                FSlateLayoutTransform(FVector2f(3,8))),&Marker,ESlateDrawEffect::None,AccentCyan);
        return Layer+1;
    }
};

void SLabAnimatedButton::EaseTo(float Offset)
{
    if (!Source.IsValid() || Source->Profile.bReducedMotion)
    {
        if (Position!=0) SetRenderTransform(FSlateRenderTransform());
        Position=0;
        return;
    }
    From=Position;
    To=Offset;
    Elapsed=0;
    if (Running) return;
    Running=true;
    RegisterActiveTimer(0.f,FWidgetActiveTimerDelegate::CreateSP(this,&SLabAnimatedButton::AdvanceMotion));
}

EActiveTimerReturnType SLabAnimatedButton::AdvanceMotion(double Now,float Dt)
{
    Elapsed+=Dt;
    const bool Snap=!Source.IsValid() || Source->Profile.bReducedMotion || !GetVisibility().IsVisible();
    const float Alpha=Snap ? 1.f : FMath::Clamp(Elapsed/.09f,0.f,1.f);
    Position=Snap ? 0.f : FMath::InterpEaseOut(From,To,Alpha,2.f);
    SetRenderTransform(FSlateRenderTransform(FVector2f(0,Position)));
    Running=Alpha<1;
    return Running ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
}

void SLabAnimatedButton::OnMouseEnter(const FGeometry& G,const FPointerEvent& E)
{
    SButton::OnMouseEnter(G,E);
    if (IsEnabled()) EaseTo(-1.f);
}
void SLabAnimatedButton::OnMouseLeave(const FPointerEvent& E)
{
    SButton::OnMouseLeave(E);
    EaseTo(0.f);
}
FReply SLabAnimatedButton::OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)
{
    if (E.GetEffectingButton()==EKeys::LeftMouseButton) EaseTo(1.f);
    return SButton::OnMouseButtonDown(G,E);
}
FReply SLabAnimatedButton::OnMouseButtonUp(const FGeometry& G,const FPointerEvent& E)
{
    EaseTo(IsHovered() ? -1.f : 0.f);
    return SButton::OnMouseButtonUp(G,E);
}

TSharedRef<STextBlock> LabText(const FString& Caption,float Size,FLinearColor Color,bool Bold,bool Wrap)
{
    return SNew(STextBlock).Text(FText::FromString(Caption)).ColorAndOpacity(Color)
        .Font(LabFont::Get(Bold ? "Bold" : "Regular",Size)).AutoWrapText(Wrap);
}

const FButtonStyle* ActionStyle(bool Active,bool Quiet,bool OnRail)
{
    auto Make = [](FLinearColor Base,FLinearColor Over,FLinearColor Down,FLinearColor Border=FLinearColor::Transparent,float Thick=0.f)
    {
        FButtonStyle Style;
        Style.SetNormal(FSlateRoundedBoxBrush(Base,9.f,Border,Thick))
             .SetHovered(FSlateRoundedBoxBrush(Over,9.f,BorderFocus,Thick>0.f ? Thick : 1.f))
             .SetPressed(FSlateRoundedBoxBrush(Down,9.f,AccentCyan,1.5f))
             .SetDisabled(FSlateRoundedBoxBrush(SurfaceElevated.CopyWithNewOpacity(.65f),9.f,BorderSubtle.CopyWithNewOpacity(.5f),1.f))
             .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,-1));
        return Style;
    };
    static const FButtonStyle Calm = Make(SurfaceHover,SurfaceActive,SurfaceActiveAlt,BorderSubtle,1.f);
    static const FButtonStyle Focus = Make(SurfaceActive,Swatch(0xC8E0FF),Swatch(0xB6D4FC),BorderFocus,1.f);
    static const FButtonStyle LinkStyle = Make(FLinearColor::Transparent,SurfaceHover.CopyWithNewOpacity(.75f),SurfaceActive);
    static const FButtonStyle RailMain = Make(SurfaceLobbyRow,SurfaceHover,SurfaceActive,BorderFocus,1.5f);
    static const FButtonStyle RailLink = Make(SurfaceLobbyRow.CopyWithNewOpacity(.78f),SurfaceHover.CopyWithNewOpacity(.88f),SurfaceActive,BorderHairline.CopyWithNewOpacity(.4f),1.f);
    if (OnRail) return Active ? &RailMain : &RailLink;
    return Active ? &Focus : Quiet ? &LinkStyle : &Calm;
}
const FButtonStyle* PrimaryStyle()
{
    static const FButtonStyle Style=[]{
        FButtonStyle S;
        S.SetNormal(FSlateRoundedBoxBrush(AccentCyan,10.f))
         .SetHovered(FSlateRoundedBoxBrush(AccentPrimary,10.f))
         .SetPressed(FSlateRoundedBoxBrush(OnAccent,10.f))
         .SetDisabled(FSlateRoundedBoxBrush(TextMuted,10.f))
         .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,-1));
        return S;
    }();
    return &Style;
}

TSharedRef<SWidget> Keycap(const FString& Key,bool Hud)
{
    return SNew(SBorder).BorderImage(&KeycapBrush)
        .BorderBackgroundColor(SurfaceInput)
        .Padding(7,2).VAlign(VAlign_Center)
        [LabText(Key,11,Hud ? TextHud : TextPrimary,true,false)];
}
const FEditableTextBoxStyle* ResponseFieldStyle()
{
    static const FEditableTextBoxStyle Field = []{
        auto Style=FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
        Style.SetPadding(FMargin(14,9)).SetForegroundColor(TextPrimary).SetFocusedForegroundColor(TextPrimary)
             .SetBackgroundColor(FLinearColor::White)
             .SetBackgroundImageNormal(FSlateRoundedBoxBrush(SurfaceInput,9.f,BorderSubtle,1.f))
             .SetBackgroundImageHovered(FSlateRoundedBoxBrush(SurfaceInput,9.f,AccentPrimary,1.f))
             .SetBackgroundImageFocused(FSlateRoundedBoxBrush(SurfaceInput,9.f,AccentPrimary,2.f));
        return Style;
    }();
    return &Field;
}

TSharedRef<SBorder> Backdrop(FLinearColor Color)
{
    return SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
        .BorderBackgroundColor(Color);
}
}

using namespace LabShell;
TSharedRef<SWidget> SLabMenuOverlay::Art(const FString& Name,float Size,FLinearColor Tint)
{
    auto& Resource = Artwork.FindOrAdd(Name);
    if (!Resource)
    {
        const FString Path = TEXT("/Game/Art/Catalog/")+Name+TEXT(".")+Name;
        if (auto* Texture = LoadObject<UTexture2D>(nullptr,*Path))
            Resource = FDeferredCleanupSlateBrush::CreateBrush(Texture,FVector2f(Size,Size));
    }
    return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
        [ SNew(SImage).Image(FDeferredCleanupSlateBrush::TrySlateBrush(Resource)).ColorAndOpacity(Tint) ];
}

TSharedRef<SWidget> SLabMenuOverlay::Icon(const FString& Name,float Size,FLinearColor Tint)
{
    if (Name==TEXT("settings_2"))
        return SNew(SBox).WidthOverride(Size).HeightOverride(Size)[SNew(SLabRailMark).Gear(true)];
    return Art(TEXT("Icon_")+Name,Size,Tint);
}
void ULabSimSubsystem::InitUiAudio()
{
    if (IsRunningCommandlet() || !FApp::CanEverRender()) return;
    for (const TCHAR* Name : {TEXT("Click"),TEXT("Back"),TEXT("Toggle"),TEXT("Purchase"),
        TEXT("Error"),TEXT("Discovery"),TEXT("Achievement")})
    {
        const auto Path=FString::Printf(TEXT("/Game/Audio/UI_%s.UI_%s"),Name,Name);
        UiSounds.Add(LoadObject<USoundWave>(nullptr,*Path));
    }
}

void ULabSimSubsystem::UiSound(ELabUiSound Sound)
{
    const int32 Id=int32(Sound);
    if (!UiSounds.IsValidIndex(Id) || !UiSounds[Id] || (Profile.MutedChannels & 8)) return;
    const double Now=FPlatformTime::Seconds();
    if (Now-LastUiSound<.065 && Sound==ELabUiSound::Click) return;
    const float Master=GetMasterVolume();
    const float Ui=Profile.UiVolume;
    const float Gain=(Master*Master)*(Ui*Ui)*(ActiveHazards ? .18f : .76f);
    if (Gain<=0) return;
    LastUiSound=Now;
    UGameplayStatics::PlaySound2D(GetGameInstance(),UiSounds[Id],Gain,FMath::FRandRange(.985f,1.015f));
}

void SLabMenuOverlay::PressSound() const
{
    if (Sim.IsValid()) Sim->UiSound(ELabUiSound::Click);
}

TSharedRef<SWidget> SLabMenuOverlay::PrimaryButton(const FString& Caption,TFunction<void()> Click,const FString& Glyph)
{
    return Button(Caption,MoveTemp(Click),true,Glyph,INDEX_NONE,EButtonRole::Primary);
}

TSharedRef<SWidget> SLabMenuOverlay::Button(const FString& Caption,TFunction<void()> Click,bool Selected,
    const FString& Glyph,int32 Count,EButtonRole Role)
{
    const bool AsTab=Role==EButtonRole::Tab;
    const bool Destructive=Role==EButtonRole::Destructive;
    const bool Primary=Role==EButtonRole::Primary;
    const bool OnRail = CurrentPage==ELabPage::Home;
    const bool ActiveTab=Selected && !OnRail && (AsTab || Count!=INDEX_NONE);
    const bool Emphasized=Primary || Destructive;
    const bool Highlighted=Selected && !OnRail && !ActiveTab;
    const auto Color=Emphasized ? FLinearColor::White : Highlighted ? OnAccent : TextPrimary;
    const auto GlyphColor=Emphasized ? FLinearColor::White : Highlighted ? OnAccent :
        ActiveTab ? AccentCyan : OnRail ? AccentIce : AccentPrimary;
    auto Content = SNew(SHorizontalBox);
    const bool Link = CurrentPage==ELabPage::Home || Count!=INDEX_NONE || (Glyph.Len()>0 && Glyph!=TEXT("shopping_bag") && Glyph!=TEXT("shield_check"));
    if (!Glyph.IsEmpty())
        Content->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,13,0)[Icon(Glyph,CurrentPage==ELabPage::Home ? 22 : 20,GlyphColor)];
    const bool FixedTab=AsTab && (CurrentPage==ELabPage::Tutorial || CurrentPage==ELabPage::Achievements);
    if (Count!=INDEX_NONE || FixedTab || Emphasized)
    {
        // A stable height lets Slate scroll the selected lesson into view before
        // text layout, even when a translated name is one long word.
        Content->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,3,0)
            [SNew(SBox).HeightOverride(22)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                .StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)
                [LabText(Caption,13,Color,Selected,false)]]];
        if (Count!=INDEX_NONE)
            Content->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,0,0)
                [LabText(FString::FromInt(Count),13,ActiveTab ? AccentCyan : TextSecondary,true,false)];
    }
    else
    {
        // The auto-sized career header must keep the equipment fraction together
        // even when fractional DPI rounds the available width down by a pixel.
        const bool HeaderGear = CurrentPage==ELabPage::Career && Glyph==TEXT("shield_check")
            && Caption.EndsWith(TEXT(" / 5"));
        const bool Wrap=Glyph!=TEXT("arrow_left") && !HeaderGear &&
            !Caption.EndsWith(TEXT("   Esc")) && Glyph!=TEXT("book_open");
        Content->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,3,0)
            [LabText(Caption,OnRail ? 15 : 13,Color,Selected,Wrap)];
    }
    if (CurrentPage==ELabPage::Home && Selected)
        Content->AddSlot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("chevron_right"),18,AccentIce)];
    static const FButtonStyle BindingStyle=[]{
        FButtonStyle Style;
        Style.SetNormal(FSlateRoundedBoxBrush(SurfaceInput,9.f,BorderSubtle,1.f))
            .SetHovered(FSlateRoundedBoxBrush(SurfaceHover,6.f,BorderFocus,1.f))
            .SetPressed(FSlateRoundedBoxBrush(SurfaceElevated,6.f,AccentPrimary,2.f));
        return Style;
    }();
    static const FButtonStyle Danger=[]{
        FButtonStyle Style;
        Style.SetNormal(FSlateRoundedBoxBrush(StatusDanger,9.f))
            .SetHovered(FSlateRoundedBoxBrush(Swatch(0x8C1C32),9.f))
            .SetPressed(FSlateRoundedBoxBrush(StatusDanger,9.f,TextPrimary,2.f));
        return Style;
    }();
    const bool Binding=CurrentPage==ELabPage::Controls && !Selected && Glyph.IsEmpty();
    TSharedRef<SWidget> Face=Content;
    if (ActiveTab)
        Face=SNew(SOverlay)
            +SOverlay::Slot()[SNew(SLabRailMark)]
            +SOverlay::Slot().Padding(15,10)[Content];
    SButton::FArguments Args;
    Args.ContentPadding(ActiveTab ? FMargin(0) : FMargin(CurrentPage==ELabPage::Home ? 18 : 15,10))
        .HAlign(Emphasized ? HAlign_Center : HAlign_Fill)
        .ButtonStyle(Primary ? PrimaryStyle() : Destructive ? &Danger : Binding ? &BindingStyle :
            ActionStyle(Selected && !ActiveTab,Link || ActiveTab || AsTab,OnRail)).Cursor(EMouseCursor::Hand)
        .OnClicked_Lambda([this,Click]()
        {
            if (Chemist.IsValid() && Sim.IsValid())
            {
                PressSound();
                Click();
            }
            return FReply::Handled();
        })
        [Face];
    auto Result=SArgumentNew(MoveTemp(Args),SLabRailButton);
    Result->SetMotionSource(Sim);
    if (Emphasized) Result->UseLightFocusRing();
    if (OnRail && Selected) PrimaryAction=Result;
    return Result;
}

void SLabMenuOverlay::Label(const FString& Value)
{
    // Reserve the full hit area for the last toggle at 720p. Only trim
    // whitespace around the three explanatory notes, never the font size.
    const bool CompactNote=bCompact && CurrentPage==ELabPage::Access;
    Body->AddSlot().AutoHeight().Padding(4,CompactNote ? 4.f : 9.f)
    [ SNew(STextBlock).Font(LabFont::Get("Bold",13)).Text(FText::FromString(Value)).AutoWrapText(true)
        .ColorAndOpacity(CurrentPage==ELabPage::Home ? TextFormula : TextSecondary) ];
}


void SLabMenuOverlay::Toggle(const FString& Name,bool Enabled,TFunction<void(bool)> Change)
{
    static const FSlateRoundedBoxBrush Pill(FLinearColor::White);
    Body->AddSlot().AutoHeight().Padding(0,4)[SNew(SLabRailButton).ButtonStyle(ActionStyle(false)).ContentPadding(FMargin(16,10))
        .OnClicked_Lambda([this,Enabled,Change]{
            Sim->UiSound(ELabUiSound::Toggle);
            Change(!Enabled);
            Sim->SaveProfile();
            Refresh();
            return FReply::Handled();
        })[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().VAlign(VAlign_Center)[LabText(Name,13)]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(44).HeightOverride(24)
                [SNew(SBorder).BorderImage(&Pill).Padding(4).BorderBackgroundColor(Enabled ? ToggleTrackOn : BorderSubtle)
                    .HAlign(Enabled ? HAlign_Right : HAlign_Left)
                    [SNew(SBox).WidthOverride(16)[SNew(SBorder).Padding(0).BorderImage(&Pill)
                        .BorderBackgroundColor(Enabled ? ToggleKnobOn : TextPrimary)]]]]]];
}

void SLabMenuOverlay::Slider(const FString& Name,float Initial,TFunction<void(float)> Change,float Min,float Max,FString Unit,int32 Channel)
{
    static const FSliderStyle Style=[]{
        FSliderStyle Result;
        FSlateRoundedBoxBrush Handle(TextPrimary,8.f);
        Handle.SetImageSize(FVector2f(16,16));
        Result.SetNormalBarImage(FSlateNoResource()).SetHoveredBarImage(FSlateNoResource())
            .SetNormalThumbImage(Handle).SetHoveredThumbImage(Handle).SetBarThickness(6);
        return Result;
    }();
    static const FSlateRoundedBoxBrush Track(FLinearColor::White);
    auto Value=MakeShared<float>(Initial);
    auto Row=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,6)[SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceElevated).Padding(16,12)[Row]];
    Row->AddSlot().FillWidth(.9f).VAlign(VAlign_Center)[LabText(Name,13)];
    Row->AddSlot().FillWidth(1.5f).VAlign(VAlign_Center)
    [SNew(SOverlay)
        +SOverlay::Slot().VAlign(VAlign_Center).Padding(8,0)[SNew(SBox).HeightOverride(4)
            [SNew(SBorder).BorderImage(&Track).BorderBackgroundColor(BorderSubtle).Padding(0)
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda([Value]{ return *Value; }))
                    [SNew(SBorder).Padding(0).BorderImage(&Track).BorderBackgroundColor(ToggleTrackOn)]
                    +SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda([Value]{ return 1.f-*Value; }))[SNullWidget::NullWidget]]]]
        +SOverlay::Slot()[SNew(SLabSlider).Style(&Style).Value(Initial).IndentHandle(false).StepSize(.01f)
            .OnValueChanged_Lambda([this,Value,Change](float V){
                *Value=V;
                Change(V);
                if (!FSlateApplication::Get().GetPressedMouseButtons().Num()) Sim->SaveProfile();
            })
            .OnMouseCaptureEnd_Lambda([this]{ Sim->SaveProfile(); })
            .OnControllerCaptureEnd_Lambda([this]{ Sim->SaveProfile(); })]];
    Row->AddSlot().AutoWidth().Padding(12,0).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(56)
        [SNew(STextBlock).Font(LabFont::Get("Bold",13)).ColorAndOpacity(AccentCyan)
            .Text_Lambda([Value,Min,Max,Unit]{ return FText::FromString(FString::FromInt(FMath::RoundToInt(FMath::Lerp(Min,Max,*Value)))+Unit); })]];
    if (Channel!=INDEX_NONE)
    {
        int32 Bit=1<<Channel;
        bool Muted=(Sim->Profile.MutedChannels & Bit)!=0;
        Row->AddSlot().AutoWidth()[Button(Tr(Muted ? TEXT("Unmute") : TEXT("Mute")),[this,Bit]{
            Sim->Profile.MutedChannels^=Bit;
            Sim->SaveProfile();
            Refresh();
        },Muted)];
    }
}

TSharedRef<SWidget> SLabMenuOverlay::SettingsButton(const FString& Caption,TFunction<void()> Click,bool Cycle)
{
    static const FButtonStyle Framed=[]{
        FButtonStyle Style;
        Style.SetNormal(FSlateRoundedBoxBrush(SurfaceElevated,6.f,BorderSubtle,1.f))
            .SetHovered(FSlateRoundedBoxBrush(SurfaceHover,6.f,BorderFocus,1.f))
            .SetPressed(FSlateRoundedBoxBrush(SurfaceInput,9.f,AccentPrimary,2.f))
            .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,-1));
        return Style;
    }();
    auto Row=SNew(SHorizontalBox);
    if (Cycle)
    {
        Row->AddSlot().FillWidth(1).VAlign(VAlign_Center)[LabText(Caption,13)];
        Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(12,0,0,0)
            [Icon(TEXT("arrow_right"),16,AccentPrimary)];
    }
    else Row->AddSlot().AutoWidth()[LabText(Caption,13,TextPrimary,false,false)];
    return SNew(SLabRailButton).ButtonStyle(&Framed).ContentPadding(FMargin(16,8))
        .Cursor(EMouseCursor::Hand).OnClicked_Lambda([this,Click]{
            if (Chemist.IsValid() && Sim.IsValid()) { PressSound(); Click(); }
            return FReply::Handled();
        })[Row];
}
