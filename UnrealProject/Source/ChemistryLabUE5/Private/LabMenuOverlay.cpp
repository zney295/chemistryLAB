#include "LabMenuOverlay.h"
#include "LabLoadingScreen.h"
#include "Kismet/KismetSystemLibrary.h"
#include "LabSimSubsystem.h"
#include "LabUiStyles.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SBoxPanel.h"
#include "LabChemistCharacter.h"
#include "LabLocalizationSubsystem.h"
#include "LabScalabilitySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"

using namespace LabShell;

// A stationary highlight belongs to the pane, never the scrolling contents.
class SLabGlassHighlight final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLabGlassHighlight) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,
        FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
    {
        const float Height=G.GetLocalSize().Y;
        const auto White=FLinearColor::White;
        FSlateDrawElement::MakeGradient(Out,Layer,G.ToPaintGeometry(),
            {{FVector2f(0,0),White.CopyWithNewOpacity(.64f)},
             {FVector2f(0,Height*.18f),White.CopyWithNewOpacity(.21f)},
             {FVector2f(0,Height*.65f),White.CopyWithNewOpacity(.08f)},
             {FVector2f(0,Height),White.CopyWithNewOpacity(.24f)}},
             Orient_Horizontal,ESlateDrawEffect::None,FVector4f(18,18,18,18));
        return Layer;
    }
};

TSharedRef<SWidget> SLabMenuOverlay::GlassPanel(FLinearColor Tint,FMargin Insets,TSharedRef<SWidget> Content) const
{
    // Keep the blur inside each pane. The fallback also avoids any post-process
    // dependency on machines using the low-cost renderer.
    const bool Frosted=Graphics.IsValid() && Graphics->ActiveTier!=ELabGraphicsTier::PotatoDX11_iGPU
        && !Sim->Profile.bReducedMotion && FApp::CanEverRender();
    static const FSlateRoundedBoxBrush Lens(FLinearColor::White,18.f,
        FLinearColor::White.CopyWithNewOpacity(.94f),1.25f);
    if (!Frosted)
        return SNew(SBorder).BorderImage(&Lens).Padding(Insets)
            .BorderBackgroundColor(Tint.CopyWithNewOpacity(.98f))[Content];
    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBackgroundBlur).Padding(0).BlurStrength(11.f)
            .BlurRadius(TOptional<int32>(45)).CornerRadius(FVector4(18,18,18,18))
            .Visibility(EVisibility::HitTestInvisible)]
        +SOverlay::Slot()[SNew(SBorder).BorderImage(&Lens).Padding(0)
            .BorderBackgroundColor(Tint)[SNew(SLabGlassHighlight)]]
        +SOverlay::Slot().Padding(Insets)[Content];
}

void SLabMenuOverlay::Construct(const FArguments& Args)
{
    Chemist = Args._User;
    bLobby = Chemist->bInLobby;
    auto* Game = Chemist->GetGameInstance();
    Sim = Game->GetSubsystem<ULabSimSubsystem>();
    Loc = Game->GetSubsystem<ULabLocalizationSubsystem>();
    Graphics = Game->GetSubsystem<ULabScalabilitySubsystem>();
    Refresh();
}

FString SLabMenuOverlay::Tr(const TCHAR* Key) const
{
    return Loc->Text(Key);
}

TSharedPtr<SWidget> SLabMenuOverlay::InitialFocus()
{
    if (auto Action=PrimaryAction.Pin()) return Action;
    return SharedThis(this);
}

void SLabMenuOverlay::Refresh()
{
    auto* View=GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
    bCompact=View && View->GetSizeXY().Y>0 && View->GetSizeXY().Y<=800 && FApp::CanEverRender();
    const bool RestoreFocus=Body.IsValid() || Catalog.IsValid();
    const float Offset=PageScroll ? PageScroll->GetScrollOffset() : 0;
    PrimaryAction.Reset();
    if (Body.IsValid() || Catalog.IsValid()) FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
    JournalList.Reset();
    ObservationPanel.Reset();
    Drawer.Reset();
    ShopDetail.Reset();
    DetailScroll.Reset();
    GridBody.Reset();
    Cards.Reset();
#if WITH_EDITOR
    PurchaseButton.Reset();
    TaskToggles.Reset();
    TaskActions.Reset();
    ExpandedJob.Reset();
#endif
    Catalog.Reset();
    CatalogScroll.Reset();
    PageScroll.Reset();
    Body.Reset();
    SettingsPreview.Reset();
    HomeRows.Reset();
    if (CurrentPage==ELabPage::Shop)
    {
        ShopGrid();
        return;
    }
    if (CurrentPage==ELabPage::Loading)
    {
        ChildSlot[LabLoadingScreen(Loc->LoadingTip(),Sim->Profile.bReducedMotion,
            MakeShared<std::atomic<float>,ESPMode::ThreadSafe>(.68f))];
        return;
    }
    if (CurrentPage==ELabPage::Modes || CurrentPage==ELabPage::Daily ||
        CurrentPage==ELabPage::Special || CurrentPage==ELabPage::DemoEnd)
    {
        if (CurrentPage==ELabPage::Modes) ModeSelect();
        if (CurrentPage==ELabPage::Daily) Checkin();
        if (CurrentPage==ELabPage::Special) Special();
        if (CurrentPage==ELabPage::DemoEnd) DemoEnd();
        FSlateApplication::Get().SetKeyboardFocus(InitialFocus());
        return;
    }
    const bool Root = CurrentPage==ELabPage::Home;
    if (Root)
    {
        TitleScreen();
        if (RestoreFocus) FSlateApplication::Get().SetKeyboardFocus(InitialFocus());
        return;
    }
    const bool Preview=CurrentPage==ELabPage::Video || CurrentPage==ELabPage::Audio ||
        CurrentPage==ELabPage::Controls || CurrentPage==ELabPage::Access;
    const bool Split=Preview || CurrentPage==ELabPage::Career || CurrentPage==ELabPage::Achievements ||
        CurrentPage==ELabPage::Journal || CurrentPage==ELabPage::Tutorial;
    const float PanelHeight=Split ? (bCompact ? 700.f : CurrentPage==ELabPage::Tutorial ? 760.f : 856.f) : 736.f;
    TSharedPtr<SVerticalBox> Rail;
    auto Page = SNew(SHorizontalBox);
    ChildSlot
    [
        SNew(SOverlay)
        +SOverlay::Slot()[Backdrop(Scrim)]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(52,20)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [ SNew(SBox).WidthOverride(Split ? (bCompact ? 1296.f : 1416.f) : 1150.f).HeightOverride(PanelHeight)[Page] ]
        ]
    ];
    const TCHAR* Names[] = {TEXT("Career"),TEXT("Graphics"),TEXT("Audio"),TEXT("Keys"),
        TEXT("Journal"),TEXT("Shop"),TEXT("Achievements"),TEXT("ContractDesk"),TEXT("Microscope"),TEXT("Tutorial"),TEXT("Gameplay5"),TEXT("SupplyCabinet"),TEXT("Menu"),TEXT("General5")};
    const TCHAR* Icons[] = {TEXT("briefcase_business"),TEXT("monitor"),TEXT("volume_2"),TEXT("keyboard"),
        TEXT("book_open"),TEXT("shopping_bag"),TEXT("award"),TEXT("monitor"),TEXT("microscope"),TEXT("graduation_cap"),TEXT("settings_2"),TEXT("beaker"),TEXT("play"),TEXT("settings_2")};
    const bool Settings = CurrentPage==ELabPage::General || CurrentPage==ELabPage::Video || CurrentPage==ELabPage::Audio || CurrentPage==ELabPage::Controls || CurrentPage==ELabPage::Access;
    Page->AddSlot().AutoWidth().Padding(0,0,16,0)
        [
            GlassPanel(SurfaceSidebar,FMargin(10,22,10,0),
                SNew(SBox).WidthOverride(Split && bCompact ? 218 : 236)[SAssignNew(Rail,SVerticalBox)])
        ];
    Rail->AddSlot().AutoHeight().Padding(0,0,0,22)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Button(Tr(TEXT("Back")),[this]{ Back(); },false,TEXT("arrow_left"))]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6,0,0,0)[Keycap(TEXT("Esc"))]];
    auto Link = [&](ELabPage Id)
    {
        Rail->AddSlot().AutoHeight().Padding(0,3)
            [Button(Tr(Names[int32(Id)]),[this,Id]{ if (CurrentPage==ELabPage::Career) Navigate(Id); else ShowPage(Id); },Id==CurrentPage,Icons[int32(Id)],INDEX_NONE,EButtonRole::Tab)];
    };
    if (Settings)
    {
        Link(ELabPage::General); Link(ELabPage::Audio); Link(ELabPage::Video);
        Link(ELabPage::Controls); Link(ELabPage::Access);
    }
    else if (CurrentPage==ELabPage::Journal || CurrentPage==ELabPage::Achievements) { Link(ELabPage::Journal); Link(ELabPage::Achievements); NotebookRail(Rail.ToSharedRef()); }
    else if (CurrentPage==ELabPage::Shop) ShopCategories(Rail.ToSharedRef());
    else if (CurrentPage==ELabPage::Tutorial)
    {
        const TCHAR* GroupName[]={TEXT("Basics"),TEXT("Equipment"),TEXT("LabTour"),TEXT("Measurements")};
        const TCHAR* GroupIcon[]={TEXT("move"),TEXT("beaker"),TEXT("monitor"),TEXT("scan")};
        static_assert(UE_ARRAY_COUNT(GroupName)*LessonsPerGroup==LessonCount);
        TSharedPtr<SScrollBox> Lessons;
        Rail->AddSlot().FillHeight(1).Padding(0,bCompact || bLobby ? 0.f : 12.f,0,12)
            [SAssignNew(Lessons,SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7)).ScrollBarAlwaysVisible(true)];
        for (int32 Group=0; Group<UE_ARRAY_COUNT(GroupName); ++Group)
        {
            const int32 First=Group*LessonsPerGroup;
            Lessons->AddSlot().Padding(0,4)
                [Button(Tr(GroupName[Group]),[this,First]{ ShowLesson(First); },false,GroupIcon[Group],INDEX_NONE,EButtonRole::Tab)];
            for (int32 I=First; I<First+LessonsPerGroup; ++I)
            {
                auto Entry=Button(LessonTitle(I),[this,I]{ ShowLesson(I); },Lesson==I,
                    (Sim->Profile.FinishedLessons & (1<<I)) ? TEXT("check") : TEXT(""),INDEX_NONE,EButtonRole::Tab);
                Lessons->AddSlot().Padding(10,2,6,2)[Entry];
                if (I==Lesson && I>0) Lessons->ScrollDescendantIntoView(Entry,false,EDescendantScrollDestination::IntoView,6.f);
            }
        }
    }
    else if (CurrentPage==ELabPage::Cabinet || CurrentPage==ELabPage::Desk)
    {
        Link(ELabPage::Desk);
        Link(ELabPage::Cabinet);
        if (Sim->bSpecialRoom)
        {
            Rail->AddSlot().AutoHeight().Padding(12,18)[LabText(Tr(TEXT("SpecialLab")),15,GoldGlow,true)];
            Rail->AddSlot().AutoHeight().Padding(12,0,0,16)[LabText(AccessText(),14,AccentCyan,true)];
            Rail->AddSlot().AutoHeight()[Button(Tr(TEXT("ExitSpecial")),[this]{
                Chemist->RestartLab();
                Sim->StopSpecial();
                History.Reset();
                ShowPage(ELabPage::Home);
            },false,TEXT("arrow_left"))];
        }
        else
        {
            Link(ELabPage::Career);
            Link(ELabPage::Shop);
            Rail->AddSlot().AutoHeight().Padding(0,3)[Button(Tr(TEXT("Equipment")),[this]{ ShowShop(true); },false,TEXT("microscope"))];
        }
    }
    else if (CurrentPage==ELabPage::Career)
    {
        CareerRail(Rail.ToSharedRef());
        Link(ELabPage::Shop);
        Link(ELabPage::Tutorial);
        Link(ELabPage::Desk);
    }
    if (!bLobby && CurrentPage==ELabPage::Tutorial)
        Rail->AddSlot().AutoHeight().Padding(0,8,0,20)
            [Button(Tr(TEXT("Resume")),[this]{ Enter(); },false,TEXT("play"))];
    else if (!bLobby)
        Rail->AddSlot().FillHeight(1).VAlign(VAlign_Bottom).Padding(0,8,0,20)
            [Button(Tr(TEXT("Resume")),[this]{ Enter(); },false,TEXT("play"))];
    Page->AddSlot().FillWidth(1)
    [
        GlassPanel(Settings ? SurfaceSettings : SurfaceBase,FMargin(30,24),
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,18)
            [
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(Icons[int32(CurrentPage)],28,AccentPrimary)]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(14,0).VAlign(VAlign_Center)
                    [LabText(Tr(Names[int32(CurrentPage)]),24,TextPrimary,true)]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [LabText(CurrentPage==ELabPage::Career || CurrentPage==ELabPage::Shop ? Tr(TEXT("Credits"))+FString::Printf(TEXT("    %d"),Sim->Profile.Credits) :
                        CurrentPage==ELabPage::Tutorial ? FString::Printf(TEXT("%02d  /  %02d"),Lesson+1,LessonCount) : FString(),15,CurrentPage==ELabPage::Tutorial ? TextFormula : GoldGlow,true,false)]]
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(1)[Backdrop(BorderHairline.CopyWithNewOpacity(.38f))]]
            ]
            +SVerticalBox::Slot().FillHeight(1)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)
                [SAssignNew(PageScroll,SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7))+SScrollBox::Slot().Padding(0,0,12,0)[SAssignNew(Body,SVerticalBox)]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
                [SNew(SBox).WidthOverride(330).Padding(22,0,0,0)
                    .Visibility(Preview ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
                    [SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceCardHead).Padding(18,20)
                        [SAssignNew(SettingsPreview,SVerticalBox)]]]]
        )
    ];
    if (Settings)
    {
        Rail->AddSlot().FillHeight(1).VAlign(VAlign_Bottom).Padding(0,10,0,20)
        [SNew(SVerticalBox)
          +SVerticalBox::Slot().AutoHeight()[Button(Tr(TEXT("Defaults5")),[this]{ ResetSettings(); },false,TEXT("rotate_ccw"))]
          +SVerticalBox::Slot().AutoHeight().Padding(0,6)[PrimaryButton(Tr(TEXT("Apply")),[this]{ Sim->SaveProfile(); Back(); },TEXT("check"))]
          +SVerticalBox::Slot().AutoHeight().Padding(14,3)[LabText(TEXT("UE 5.9   ·   Win64"),11,TextMuted,true)]];
    }
    if (Sim->bSaveFailed) Label(Tr(TEXT("SaveError")));
    switch (CurrentPage)
    {
        case ELabPage::General: General(); break;
        case ELabPage::Access: Access(); break;
        case ELabPage::Home: break;
        case ELabPage::Tutorial: Tutorial(); break;
        case ELabPage::Microscope: Microscope(); break;
        case ELabPage::Cabinet: Cabinet(); break;
        case ELabPage::Desk: Desk(); break;
        case ELabPage::Career: Career(); break;
        case ELabPage::Video: Video(); break;
        case ELabPage::Audio: Audio(); break;
        case ELabPage::Controls: Controls(); break;
        case ELabPage::Journal: case ELabPage::Achievements: Notebook(); break;
        case ELabPage::Shop: break;
        default: break;
    }
    if (Preview && PageScroll) PageScroll->SetScrollOffset(Offset);
}

FReply SLabMenuOverlay::OnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if (!Chemist.IsValid()) return FReply::Unhandled();
    const FKey Key = Event.GetKey()==EKeys::Gamepad_FaceButton_Right ? EKeys::Escape : Event.GetKey();
    // SEditableTextBox forwards keyboard focus to its inner SEditableText.
    const auto Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
    if (Key != EKeys::Escape && Focused &&
        (Focused->GetType() == TEXT("SEditableText") || Focused->GetType() == TEXT("SEditableTextBox")))
        return FReply::Unhandled();
    if (!Pending.IsNone())
    {
        if (!Event.IsRepeat())
        {
            BindNotice.Reset();
            for (const auto& Pair : ALabChemistCharacter::Defaults())
                if (Pair.Key!=Pending && Chemist->Binding(Pair.Key)==Key)
                    BindNotice=Tr(TEXT("Swapped"))+TEXT("  ·  ")+Loc->Text(Pair.Key.ToString());
            if (Key==EKeys::Escape || Chemist->ApplyCustomKeybind(Pending,Key)) Pending = NAME_None;
            else BindNotice=Tr(TEXT("Reserved"));
            Refresh();
        }
        return FReply::Handled();
    }
    if (CurrentPage==ELabPage::Home && HomeRows.Num())
    {
        if (Key==EKeys::F1 && !Sim->bSpecialRoom && !Sim->Profile.bNeedsShower)
        {
            if (!Event.IsRepeat()) Navigate(ELabPage::Tutorial);
            return FReply::Handled();
        }
        const bool Up=Key==EKeys::Up || Key==EKeys::Gamepad_DPad_Up;
        const bool Down=Key==EKeys::Down || Key==EKeys::Gamepad_DPad_Down;
        const int32 Index=HomeRows.IndexOfByPredicate([&](const auto& Row){ return Row.Pin()==Focused; });
        if ((Up || Down) && (Index>=0 || Focused.Get()==this))
        {
            const int32 Next=(FMath::Max(0,Index)+(Up ? -1 : 1)+HomeRows.Num())%HomeRows.Num();
            return FReply::Handled().SetUserFocus(HomeRows[Next].Pin().ToSharedRef(),EFocusCause::Navigation);
        }
    }
    if (CurrentPage==ELabPage::Shop && !bInspectingProduct)
    {
        if (Key==EKeys::PageUp || Key==EKeys::PageDown)
        {
            if (!Event.IsRepeat())
            {
                ShopGroup=(ShopGroup+(Key==EKeys::PageDown ? 1 : 6))%7;
                Product=0;
                Refresh();
            }
            return FReply::Handled();
        }
        const int32 Current=Cards.IndexOfByPredicate([&](const TWeakPtr<SButton>& Card){ return Card.Pin()==Focused; });
        if (Current!=INDEX_NONE)
        {
            if (Key==EKeys::Enter || Key==EKeys::SpaceBar)
            {
                if (!Event.IsRepeat()) InspectProduct(Current);
                return FReply::Handled();
            }
            int32 Next=Current;
            if (Key==EKeys::Left && Current%Columns!=0) --Next;
            else if (Key==EKeys::Right) Next=FMath::Min(Current+1,Cards.Num()-1);
            else if (Key==EKeys::Down && Current/Columns<(Cards.Num()-1)/Columns)
                Next=FMath::Min(Current+Columns,Cards.Num()-1);
            else if (Key==EKeys::Up) Next=FMath::Max(0,Current-Columns);
            else if (Key==EKeys::End) Next=Cards.Num()-1;
            else if (Key==EKeys::Home) Next=0;
            else if (Key==EKeys::Down) return FReply::Handled();
            if (Next!=Current)
            {
                FocusCard(Next);
                return FReply::Handled();
            }
        }
    }
    if (CurrentPage==ELabPage::Tutorial && (Key==EKeys::Left || Key==EKeys::Right) &&
        !(bQuickGuide && Key==Chemist->Binding(TEXT("Tutorial"))))
    {
        if (!Event.IsRepeat())
        {
            const int32 NextLesson=Lesson+(Key==EKeys::Left ? -1 : 1);
            if (NextLesson>=0 && NextLesson<LessonCount) ShowLesson(NextLesson);
        }
        return FReply::Handled();
    }
    if (CurrentPage==ELabPage::Shop && bInspectingProduct && (Key==EKeys::Left || Key==EKeys::Right))
    {
        if (!Event.IsRepeat()) InspectProduct(Product+(Key==EKeys::Left ? -1 : 1));
        return FReply::Handled();
    }
    if (Key==EKeys::Escape || (bQuickGuide && CurrentPage==ELabPage::Tutorial && Key==Chemist->Binding(TEXT("Tutorial"))))
    {
        if (!Event.IsRepeat())
        {
            if (Focused && (Focused->GetType()==TEXT("SEditableText") || Focused->GetType()==TEXT("SEditableTextBox")))
                FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
            else Back();
        }
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

void SLabMenuOverlay::ShowPage(ELabPage Page)
{
    if (Sim->Profile.bNeedsShower && Page!=ELabPage::Home && Page!=ELabPage::General &&
        Page!=ELabPage::Video && Page!=ELabPage::Audio && Page!=ELabPage::Access && Page!=ELabPage::Controls)
    {
        History.Reset();
        Page=ELabPage::Home;
    }
    if (Sim->bSpecialRoom && (Page==ELabPage::Career || Page==ELabPage::Shop || Page==ELabPage::Tutorial))
        Page=ELabPage::Special;
    Pending = NAME_None;
    bInspectingProduct=false;
    if (Page==ELabPage::Shop && CurrentPage!=Page)
    {
        ShopQuery.Reset();
        Receipt.Reset();
        bAffordable=bNotOwned=bDebtPrompt=false;
        SortOrder=0;
        Packs=1;
    }
    if (CurrentPage==ELabPage::Home && Page!=ELabPage::Home) ClosePreview();
    if (CurrentPage!=Page)
    {
        PageFade=Sim->Profile.bReducedMotion ? 0.f : .16f;
        BindNotice.Reset();
        PageScroll.Reset();
        if (Page==ELabPage::Career && Sim->HasPendingContract())
        {
            Chapter=0;
            bDispatch=Sim->IsDispatch();
            ChosenJob=Sim->ActiveContract;
            CareerFilter=0;
        }
        if (Page==ELabPage::Career && Sim->LastSubmission.Contract.IsEmpty()) bShowResult=false;
    }
    CurrentPage = Page;
    Refresh();
}

void SLabMenuOverlay::Enter()
{
    if (Sim->GuidedLesson==INDEX_NONE) Chemist->PracticeStep=INDEX_NONE;
    Chemist->bEvacuated = false;
    Chemist->bInLobby = false;
    Sim->Profile.bStarted = true;
    Chemist->ToggleMenu();
}

void SLabMenuOverlay::Back()
{
    Sim->UiSound(ELabUiSound::Back);
    if (CurrentPage==ELabPage::Career && (bConfirmCancel || bShowResult))
    {
        bConfirmCancel=bShowResult=false;
        Refresh();
        return;
    }
    if (CurrentPage==ELabPage::Tutorial && bQuickGuide)
    {
        Chemist->ToggleMenu();
        return;
    }
    if (CurrentPage==ELabPage::Tutorial && bProductGuide)
    {
        CurrentPage=ELabPage::Shop;
        bProductGuide=false;
        Refresh();
        bInspectingProduct=true;
        return;
    }
    if (bInspectingProduct)
    {
        bInspectingProduct=false;
        bDebtPrompt=false;
        ShowDetail();
        FocusCard(Product);
    }
    else if (CurrentPage!=ELabPage::Home) ShowPage(History.IsEmpty() ? ELabPage::Home : History.Pop());
    else if (!bLobby) Enter();
}

void SLabMenuOverlay::Navigate(ELabPage Page)
{
    const int32 Parent=History.Find(Page);
    if (Parent!=INDEX_NONE) History.SetNum(Parent);
    else if (CurrentPage!=Page) History.Add(CurrentPage);
    ShowPage(Page);
}
