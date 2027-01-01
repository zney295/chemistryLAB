#include "LabMenuOverlay.h"
#include "LabLocalizationSubsystem.h"
#include "LabSimSubsystem.h"
#include "LabUiStyles.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "LabChemistCharacter.h"
#include "LabScalabilitySubsystem.h"
#include "LabVesselActor.h"
#include "LabDirectToolActor.h"
#include "GameFramework/PlayerController.h"
#include "LabLiquidOpticalComponent.h"
#include "LabFont.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"

using namespace LabShell;

class SLabEntryBackdrop final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLabEntryBackdrop) {}

    SLATE_END_ARGS()
    void Construct(const FArguments&)
    {

        SetVisibility(EVisibility::HitTestInvisible);
    }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    int32 OnPaint(const FPaintArgs&,const FGeometry& Geometry,const FSlateRect&,
        FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
    {
        const FVector2f Size(Geometry.GetLocalSize());
        const float W=Size.X, H=Size.Y;
        if (W<1 || H<1) return Layer;
        // Anchor the wash to the navigation width, including ultrawide displays.
        const float End=FMath::Min(865.f,W*.53f);
        const auto Frost=SurfaceBase.CopyWithNewOpacity(.96f);
        FSlateDrawElement::MakeGradient(Out,Layer,Geometry.ToPaintGeometry(),
            {{FVector2f(0,0),Frost},{FVector2f(End*.37f,0),Frost.CopyWithNewOpacity(.9f)},
             {FVector2f(End*.68f,0),Frost.CopyWithNewOpacity(.53f)},
             {FVector2f(End,0),Frost.CopyWithNewOpacity(0.f)}},Orient_Vertical);
        return Layer;
    }
};

void SLabMenuOverlay::TitleScreen()
{
    const auto& P=Sim->Profile;
    const bool Ready=!Sim->bSpecialRoom && Sim->Today()>P.CheckinDay;
    auto Play=SNew(SLabRailButton).ButtonStyle(PrimaryStyle()).ContentPadding(0)
        .Cursor(EMouseCursor::Hand).OnClicked_Lambda([this]{
            PressSound();
            if (Sim->bSpecialRoom) Enter(); else Navigate(ELabPage::Modes);
            return FReply::Handled();
        })[SNew(SBox).HeightOverride(64).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("play"),24,FLinearColor::White)]
                +SHorizontalBox::Slot().AutoWidth().Padding(12,0,0,0)
                [LabText(Tr(Sim->bSpecialRoom ? TEXT("Resume") : TEXT("PlayNow")),20,FLinearColor::White,true,false)]]];
    Play->SetMotionSource(Sim);
    Play->UseLightFocusRing();
    const float Margin=bCompact ? 30 : 54;
    auto Right=SNew(SVerticalBox);
    auto Top=SNew(SHorizontalBox);
    auto Hints=SNew(SHorizontalBox);
    Hints->AddSlot().AutoWidth().Padding(0,0,10,0)[Keycap(TEXT("↑↓"))];
    Hints->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,18,0)[LabText(Tr(TEXT("Menu")),12,TextSecondary,false,false)];
    Hints->AddSlot().AutoWidth().Padding(0,0,8,0)[Keycap(TEXT("Enter"))];
    Hints->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,18,0)[LabText(Tr(TEXT("SelectAction")),12,TextSecondary,false,false)];
    if (!Sim->bSpecialRoom && !P.bNeedsShower)
    {
        Hints->AddSlot().AutoWidth().Padding(0,0,8,0)[Keycap(TEXT("F1"))];
        Hints->AddSlot().AutoWidth().VAlign(VAlign_Center)[LabText(Tr(TEXT("Tutorial")),12,TextSecondary,false,false)];
    }
    ChildSlot[SNew(SOverlay)
        +SOverlay::Slot()[SNew(SLabEntryBackdrop)]
        +SOverlay::Slot().HAlign(HAlign_Left).Padding(Margin,Margin,Margin,Margin)
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                [SNew(SBox).WidthOverride(390).HeightOverride(bCompact ? 652 : 820)[SAssignNew(Body,SVerticalBox)]]]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(Margin)
            [Top]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(Margin)
            [SNew(SBox).WidthOverride(bCompact ? 316 : 366)[Right]]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(Margin,0,0,Margin-12)
            [Hints]];
    auto Pill=[&](TSharedRef<SWidget> Inner){
        return SNew(SBox).HeightOverride(46)[SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceBase).Padding(14,0).VAlign(VAlign_Center)[Inner]];
    };
    Top->AddSlot().AutoWidth().Padding(0,0,8,0)[Pill(SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("award"),18,AccentIce)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,0,0)[LabText(FString::Printf(TEXT("%s %02d  ·  %d %s"),
            *Tr(TEXT("LevelBadge")),Sim->Rank(),P.RankXp,*Tr(TEXT("XpBadge"))),13,TextPrimary,true,false)])];
    Top->AddSlot().AutoWidth().Padding(0,0,8,0)[Pill(SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("coins"),18,GoldGlow)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,0,0)[LabText(FString::FromInt(P.Credits),13,GoldGlow,true,false)])];
    if (Sim->HasPendingContract() && !Sim->bSpecialRoom && !P.bNeedsShower)
        Top->AddSlot().AutoWidth().Padding(0,0,8,0)[SNew(SBox).HeightOverride(46)[Button(Tr(TEXT("Daily")),[this]{ Navigate(Sim->bSpecialRoom ? ELabPage::Special : ELabPage::Daily); },false,TEXT("gift"))]];
    Top->AddSlot().AutoWidth()[SNew(SBox).HeightOverride(46)[Button(Tr(TEXT("Settings")),[this]{ Navigate(ELabPage::General); },false,TEXT("settings_2"))]];
    auto Brand=LabFont::Get("Bold",24);
    Brand.LetterSpacing=95;
    Body->AddSlot().AutoHeight().Padding(4,0,0,4)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Icon(TEXT("atom"),28,AccentIce)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(Tr(TEXT("Brand"))+TEXT(" ")+Tr(TEXT("BrandLab")))).Font(Brand).ColorAndOpacity(TextPrimary)]];
    Body->AddSlot().FillHeight(.30f)[SNullWidget::NullWidget];
#if LAB_DEMO_BUILD
    if (!P.bNeedsShower) Body->AddSlot().AutoHeight().Padding(4,0,0,10)[Button(TEXT("DEMO"),[this]{ Navigate(ELabPage::DemoEnd); },false,TEXT("award"))];
#endif
    if (Chemist->bEvacuated) Label(Tr(TEXT("GameOver5")));
    if (Sim->bSaveFailed) Label(Tr(TEXT("SaveError")));
    Home();
    Body->AddSlot().FillHeight(1)[SNullWidget::NullWidget];
    Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,30)[Button(Tr(TEXT("Quit")),[this]{
        Sim->SaveProfile(); UKismetSystemLibrary::QuitGame(Chemist.Get(),nullptr,EQuitPreference::Quit,false);
    },false,TEXT("log_out"))];
    if (P.bNeedsShower)
    {
        PrimaryAction=HomeRows[0];
        return;
    }
    const bool Job=Sim->HasPendingContract();
    const FString Feature=Sim->bSpecialRoom ? AccessText() : Job ? (Sim->IsDispatch() ? Tr(TEXT("@dispatch")) : Loc->Text(Sim->ActiveContract)) :
        (Ready ? Tr(TEXT("ClaimDaily")) : Tr(TEXT("Claimed")));
    Right->AddSlot().AutoHeight().Padding(0,0,0,14)
        [GlassPanel(SurfaceBase,FMargin(8,12,8,8),SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(14,0,14,6)
                [LabText(Tr(Sim->bSpecialRoom ? TEXT("SpecialLab") : Job ? TEXT("Partner5") : TEXT("Daily")),12,AccentIce,true)]
                +SVerticalBox::Slot().AutoHeight()[Button(Feature,[this,Job]{Navigate(Sim->bSpecialRoom ? ELabPage::Special : Job ? ELabPage::Career : ELabPage::Daily);},false,Job ? TEXT("briefcase_business") : TEXT("gift"))])];
    Right->AddSlot().AutoHeight()[Play];
    PrimaryAction=HomeRows.IsEmpty() ? TWeakPtr<SWidget>(Play) : HomeRows[0];
}

void SLabMenuOverlay::Home()
{
    auto Navigation=SNew(SVerticalBox);
    Body->AddSlot().AutoHeight()[GlassPanel(SurfaceBase,FMargin(9,7),Navigation)];
    auto Row=[this,&Navigation](FString Caption,const TCHAR* Glyph,TFunction<void()> Fn,FString Count=FString()){
        static const FSlateRoundedBoxBrush Selection(FLinearColor::White,9.f);
        static const FSlateRoundedBoxBrush Bar(AccentCyan,1.5f);
        const int32 Index=HomeRows.Num();
        auto Focused=[this,Index]{
            auto Item=HomeRows.IsValidIndex(Index) ? HomeRows[Index].Pin() : nullptr;
            return Item && (Item->HasKeyboardFocus() || (Index==0 && HasKeyboardFocus()));
        };
        auto LabelWidget=LabText(Caption,15,TextPrimary,true);
        LabelWidget->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([Focused]{
            return FSlateColor(Focused() ? AccentPrimary : TextSecondary);
        }));
        auto Action=SNew(SLabRailButton).ButtonStyle(ActionStyle(false,true)).ContentPadding(0)
            .Cursor(EMouseCursor::Hand).OnClicked_Lambda([this,Fn]{
                if (Sim.IsValid() && Chemist.IsValid()) { PressSound(); Fn(); }
                return FReply::Handled();
            })
            [SNew(SBorder).BorderImage(&Selection).Padding(0)
                .BorderBackgroundColor_Lambda([Focused]{ return Focused() ? SurfaceActiveAlt : FLinearColor::Transparent; })
             [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().Padding(3,12,15,12)
                [SNew(SBox).WidthOverride(3)
                    .Visibility_Lambda([Focused]{return Focused() ? EVisibility::HitTestInvisible : EVisibility::Hidden;})
                    [SNew(SBorder).BorderImage(&Bar).Padding(0)]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(Glyph,22,AccentIce)]
                +SHorizontalBox::Slot().FillWidth(1).Padding(13,14).VAlign(VAlign_Center)[LabelWidget]
                +SHorizontalBox::Slot().AutoWidth().Padding(0,0,8,0).VAlign(VAlign_Center)
                [LabText(Count,12,TextSecondary,false,false)]
                +SHorizontalBox::Slot().AutoWidth().Padding(0,0,12,0).VAlign(VAlign_Center)
                [SNew(SBox).Visibility_Lambda([Focused]{return Focused() ? EVisibility::HitTestInvisible : EVisibility::Hidden;})
                    [Icon(TEXT("chevron_right"),18,AccentIce)]]]];
        Action->SetMotionSource(Sim);
        HomeRows.Add(Action);
        Navigation->AddSlot().AutoHeight().Padding(0,2)[Action];
    };
    if (Sim->Profile.bNeedsShower)
    {
        Row(Tr(TEXT("Resume")),TEXT("play"),[this]{ Enter(); });
        Label(Tr(TEXT("EmergencyShower")));
        return;
    }
    if (Sim->bSpecialRoom)
    {
        Row(Tr(TEXT("SpecialLab")),TEXT("flask_conical"),[this]{ Navigate(ELabPage::Special); });
        Row(Tr(TEXT("ExitSpecial")),TEXT("arrow_left"),[this]{ Chemist->RestartLab(); Sim->StopSpecial(); Refresh(); });
    }
    else
    {
        if (!bLobby || Sim->Profile.bStarted)
            Row(Tr(bLobby ? TEXT("Continue") : TEXT("Resume")),TEXT("play"),[this]{ Enter(); });
        Row(Tr(TEXT("Shop")),TEXT("shopping_bag"),[this]{ ShowCategory(3); });
    }
    const int32 Discoveries=Sim->Profile.Journal.Num();
    Row(Tr(TEXT("Journal")),TEXT("book_open"),[this]{ Navigate(ELabPage::Journal); },
        FString::FromInt(Discoveries));
    Row(Tr(TEXT("Cabinet5")),TEXT("beaker"),[this]{ Navigate(ELabPage::Cabinet); });
    Row(Tr(TEXT("Achievements")),TEXT("award"),[this]{ Navigate(ELabPage::Achievements); });
    if (!Sim->bSpecialRoom) Row(Tr(TEXT("Tutorial")),TEXT("graduation_cap"),[this]{ Navigate(ELabPage::Tutorial); });
}

// While the world is paused, update only the display material. Never replace
// the vessel ID, change the player's sample or run actor-side hazard effects.
void SLabMenuOverlay::Tick(const FGeometry& Geometry,double Now,float Dt)
{
    SCompoundWidget::Tick(Geometry,Now,Dt);
    if (CurrentPage==ELabPage::Video && Dt>0.f)
    {
        const double Sample=FMath::Clamp(double(Dt),.001,.25);
        const double Alpha=1.-FMath::Exp(-Sample/.6);
        VideoFrameSeconds=VideoFrameSeconds>0. ? FMath::Lerp(VideoFrameSeconds,Sample,Alpha) : Sample;
    }
    else VideoFrameSeconds=0.;
    if (PageFade>0)
    {
        PageFade=Sim.IsValid() && !Sim->Profile.bReducedMotion ? FMath::Max(0.f,PageFade-Dt) : 0.f;
        SetRenderOpacity(1.f-.18f*FMath::Square(PageFade/.16f));
    }
    if (!bLobby || CurrentPage!=ELabPage::Home || !Sim.IsValid() || !Chemist.IsValid() ||
        !Graphics.IsValid() || Now-LastSampleUpdate<1./30.) return;
    if (!DisplayFlask.IsValid())
    {
        for (TActorIterator<ALabVesselActor> It(Chemist->GetWorld());It;++It)
        {
            if (FVector::DistSquared(It->GetActorLocation(),FVector(0,0,95))>4) continue;
            DisplayFlask=*It;
            // Preserve the silhouette of the open flask in this camera alone.
            // Do not move the bottle or disturb collision, stock or pre-existing hidden actors.
            if (auto* PC=Cast<APlayerController>(Chemist->GetController()))
            {
                for (TActorIterator<ALabDirectToolActor> Tool(Chemist->GetWorld()); Tool; ++Tool)
                {
                    const FVector Offset=Tool->GetActorLocation()-DisplayFlask->GetActorLocation();
                    if (Tool->Kind!=ELabToolKind::ReagentBottle || Offset.X<=0 || Offset.X>55 ||
                        FMath::Abs(Offset.Y)>5 || FMath::Abs(Offset.Z)>20 || PC->HiddenActors.Contains(*Tool)) continue;
                    PC->HiddenActors.Add(*Tool);
                    BackgroundBottle=*Tool;
                    break;
                }
            }
#if WITH_EDITOR
            // Capture runs unpaused for screenshot callbacks. Match the paused title world.
            if (FParse::Param(FCommandLine::Get(),TEXT("LabVisualReview"))) DisplayFlask->SetActorTickEnabled(false);
#endif
            break;
        }
    }
    if (!DisplayFlask.IsValid()) return;
    FLabVisual Snapshot;
    const float Step=FMath::Clamp(float(Now-LastSampleUpdate),.001f,.1f);
    LastSampleUpdate=Now;
    if (!Sim->PreviewTitleSample(Step,Snapshot)) return;
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(),TEXT("LabVisualReview")) && !DisplayFlask->Fluid->IsVisible())
        UE_LOG(LogTemp,Display,TEXT("LAB_TITLE_PREVIEW %.3f L"),Snapshot.LiquidVolumeLitres);
#endif
    Chemist->bTitleSampleReady=DisplayFlask->Glass->GetStaticMesh() && DisplayFlask->Glass->GetMaterial(0) &&
        DisplayFlask->Fluid->GetStaticMesh() && DisplayFlask->Optics->Liquid && Snapshot.LiquidVolumeLitres>0;
    DisplayFlask->InvalidatePresentation();
    DisplayFlask->Fluid->SetVisibility(Snapshot.LiquidVolumeLitres>0);
    DisplayFlask->Precipitate->SetVisibility(Snapshot.PrecipitateHeightM>1.e-5);
    DisplayFlask->Optics->Push(Snapshot,nullptr,Graphics->ActiveTier<=ELabGraphicsTier::Balanced_BakedSSR,DisplayFlask->CapacityMl);
    if (auto* Material=DisplayFlask->Optics->Liquid.Get())
        Material->SetScalarParameterValue(TEXT("TimeSec"),Chemist->bReducedMotion ? 0.f : float(FMath::Fmod(Now,4096.)));
}

void SLabMenuOverlay::ClosePreview()
{
    if (DisplayFlask.IsValid() && Graphics.IsValid())
    {
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(),TEXT("LabVisualReview"))) DisplayFlask->SetActorTickEnabled(true);
#endif
        const auto& Original=DisplayFlask->Visual;
        DisplayFlask->Fluid->SetVisibility(Original.LiquidVolumeLitres>0);
        DisplayFlask->Precipitate->SetVisibility(Original.PrecipitateHeightM>1.e-5);
        DisplayFlask->Optics->Push(Original,nullptr,Graphics->ActiveTier<=ELabGraphicsTier::Balanced_BakedSSR,DisplayFlask->CapacityMl);
    }
    if (BackgroundBottle.IsValid() && Chemist.IsValid())
        if (auto* PC=Cast<APlayerController>(Chemist->GetController()))
            PC->HiddenActors.Remove(BackgroundBottle.Get());
    BackgroundBottle.Reset();
    DisplayFlask.Reset();
    if (Sim.IsValid()) Sim->CloseTitleSample();
}
