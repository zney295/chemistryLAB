#include "LabMenuOverlay.h"
#include "LabUiStyles.h"
#include "LabChemistCharacter.h"
#include "LabLocalizationSubsystem.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/ConfigCacheIni.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

using namespace LabShell;

TSharedRef<SWidget> SLabMenuOverlay::Scene(const FString& Name)
{
    const FString Key=TEXT("Scene_")+Name;
    auto& Resource=Artwork.FindOrAdd(Key);
    if (!Resource)
    {
        const FString Path=TEXT("/Game/Art/Catalog/")+Key+TEXT(".")+Key;
        if (auto* Texture=LoadObject<UTexture2D>(nullptr,*Path))
            Resource=FDeferredCleanupSlateBrush::CreateBrush(Texture,FVector2f(1920,1080));
    }
    return SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
        [SNew(SImage).Image(FDeferredCleanupSlateBrush::TrySlateBrush(Resource))];
}

TSharedRef<SWidget> SLabMenuOverlay::ShellPanel(const FString& Caption,float Width,float Height)
{
    return SNew(SOverlay)
        +SOverlay::Slot()[Backdrop(Scrim)]
        +SOverlay::Slot().Padding(30,22).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [SNew(SBox).WidthOverride(Width).HeightOverride(Height)
                [GlassPanel(SurfaceBase,FMargin(30,26),
                    SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight().Padding(5,0,5,16)
                        [SNew(SVerticalBox)
                            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)
                            [SNew(SHorizontalBox)
                                +SHorizontalBox::Slot().VAlign(VAlign_Center)[LabText(Caption,24,TextPrimary,true)]
                                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Button(Tr(TEXT("Back")),[this]{ Back(); },false,TEXT("arrow_left"))]
                                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,0,0)[Keycap(TEXT("Esc"))]]
                            +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(1)[Backdrop(BorderHairline.CopyWithNewOpacity(.4f))]]]
                        +SVerticalBox::Slot().FillHeight(1)[SAssignNew(Body,SVerticalBox)])]]];
}

FString SLabMenuOverlay::AccessText() const
{
    if (Sim->HasPermanentAccess()) return Tr(TEXT("Permanent"));
    const double Time=Sim->Profile.TimedPassSecondsRemaining;
    if (Time>0) return Tr(TEXT("MinutesLeft"))+FString::Printf(TEXT("   %d"),FMath::CeilToInt32(Time/60));
    if (Sim->Profile.SpecialTickets>0) return Tr(TEXT("UseTicket"))+FString::Printf(TEXT("   × %d"),Sim->Profile.SpecialTickets);
    return Tr(TEXT("UseTicket"))+TEXT("   /   ")+Tr(TEXT("BuyPermanent"));
}

void SLabMenuOverlay::ModeSelect()
{
    ChildSlot[ShellPanel(Tr(TEXT("ChooseMode")),1580,742)];
    auto Row=SNew(SHorizontalBox);
    Body->AddSlot().FillHeight(1)[Row];
    const TCHAR* Titles[]={TEXT("ManageLab"),TEXT("SpecialLab"),TEXT("@dispatch"),TEXT("TrainingLab")};
    const TCHAR* Details[]={TEXT("ManageInfo"),TEXT("SpecialInfo"),TEXT("DispatchInfo"),TEXT("TrainingInfo")};
    const TCHAR* Images[]={TEXT("Career"),TEXT("Special"),TEXT("Endless"),TEXT("Training")};
    for (int32 I=0;I<4;++I)
    {
        const FString Status=I==1 ? AccessText() : Tr(TEXT("Start"));
        auto Description=LabText(Tr(Details[I]),15,TextSecondary,false,false);
        // Four equal columns in the scaled 1580-unit panel leave 324 units per text block.
        Description->SetWrapTextAt(316.f);
        auto Card=SNew(SLabProductCard).ButtonStyle(ActionStyle(false)).ContentPadding(0)
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill).Cursor(EMouseCursor::Hand)
            .OnClicked_Lambda([this,I]{
                PressSound();
                if (I==1) Navigate(ELabPage::Special);
                else if (I==3) { bQuickGuide=bProductGuide=false; Navigate(ELabPage::Tutorial); }
                else
                {
                    bDispatch=I==2;
                    CareerFilter=0;
                    Chapter=1;
                    bShowResult=false;
                    ChosenJob.Reset();
                    Navigate(ELabPage::Career);
                }
                return FReply::Handled();
            })
            [SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceElevated).Padding(2)
                [SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()
                    [SNew(SBox).HeightOverride(258)[SNew(SOverlay)
                        +SOverlay::Slot()[Scene(Images[I])]
                        +SOverlay::Slot().Padding(14).HAlign(HAlign_Left).VAlign(VAlign_Top)
                        [SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceBase).Padding(12,6)
                            [LabText(FString::Printf(TEXT("0%d"),I+1),16,GoldGlow,true)]]]]
                    +SVerticalBox::Slot().AutoHeight().Padding(20,22,20,8)[LabText(Tr(Titles[I]),20,TextPrimary,true)]
                    +SVerticalBox::Slot().FillHeight(1).Padding(20,4)[Description]
                    +SVerticalBox::Slot().AutoHeight()
                    [SNew(SBox).HeightOverride(64)[SNew(SBorder).BorderImage(&Tile).Padding(18,5)
                        .VAlign(VAlign_Center).HAlign(HAlign_Center)
                        .BorderBackgroundColor(SurfaceActiveAlt)
                        [SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().VAlign(VAlign_Center)
                            [SNew(SBox).HeightOverride(26)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                                .StretchDirection(EStretchDirection::DownOnly)[LabText(Status,14,OnAccent,true,false)]]]
                            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10,0,0,0)
                            [Icon(TEXT("arrow_right"),18,AccentPrimary)]]]]]];
        Card->SetMotionSource(Sim);
        Row->AddSlot().FillWidth(1).Padding(6,2)[Card];
        if (!I) PrimaryAction=Card;
    }
    if (!Sim->HasPendingContract())
        Body->AddSlot().AutoHeight().Padding(6,14,6,0).HAlign(HAlign_Center)
            [SNew(SBox).MinDesiredWidth(294).MinDesiredHeight(50)
                [PrimaryButton(Tr(TEXT("Sandbox")),[this]{ Sim->SetMode(ELabMode::ChaosSandbox); Enter(); },TEXT("beaker"))]];
}

void SLabMenuOverlay::Special()
{
    ChildSlot[ShellPanel(Tr(TEXT("SpecialLab")),1050,532)];
    auto Side=SNew(SVerticalBox);
    Body->AddSlot().FillHeight(1)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1)[Scene(TEXT("Special"))]
        +SHorizontalBox::Slot().FillWidth(1).Padding(28,0,0,0)[Side]];
    Side->AddSlot().AutoHeight()[LabText(AccessText(),18,GoldGlow,true)];
    Side->AddSlot().AutoHeight().Padding(0,16)[LabText(Tr(TEXT("SpecialInfo")),15)];
    Side->AddSlot().AutoHeight()[LabText(Tr(TEXT("Tickets"))+FString::Printf(TEXT("   %d"),Sim->Profile.SpecialTickets),15,AccentCyan,true)];
    if (Sim->HasPendingContract() || Sim->Profile.Health<=0 || Sim->GuidedLesson!=INDEX_NONE)
    {
        Side->AddSlot().AutoHeight().Padding(0,15)[LabText(Tr(Sim->HasPendingContract() ? TEXT("ActiveJobHint") : TEXT("Unavailable")),15,StatusWarn)];
        return;
    }
    if (Sim->bSpecialRoom || Sim->HasPermanentAccess() || Sim->Profile.TimedPassSecondsRemaining>0 || Sim->Profile.SpecialTickets>0)
    {
        auto Action=PrimaryButton(Tr(Sim->bSpecialRoom || Sim->HasPermanentAccess() || Sim->Profile.TimedPassSecondsRemaining>0 ? TEXT("Minerals") : TEXT("UseTicket")),[this]{
            if (Sim->bSpecialRoom || Sim->StartSpecial())
            {
                CabinetQuery.Reset();
                CabinetNotice.Reset();
                CabinetType=4;
                Navigate(ELabPage::Cabinet);
            }
            else Refresh();
        });
        Side->AddSlot().AutoHeight().Padding(0,18,0,6)[Action];
        PrimaryAction=Action;
    }
    if (!Sim->bSpecialRoom && !Sim->HasPermanentAccess())
        Side->AddSlot().AutoHeight().Padding(0,7)[Button(Tr(TEXT("AccessShop")),[this]{
            if (Sim->Mode==ELabMode::ChaosSandbox) Sim->SetMode(ELabMode::Synthesis);
            ShowCategory(6);
        },false,TEXT("shopping_bag"))];
    if (Sim->bSpecialRoom)
        Side->AddSlot().AutoHeight().Padding(0,7)[Button(Tr(TEXT("ExitSpecial")),[this]{
            Chemist->RestartLab(); Sim->StopSpecial(); History.Reset(); ShowPage(ELabPage::Home);
        })];
    if (Sim->bSaveFailed) Side->AddSlot().AutoHeight()[LabText(Tr(TEXT("SaveError")),14,StatusDanger)];
}

void SLabMenuOverlay::Checkin()
{
    ChildSlot[ShellPanel(Tr(TEXT("Daily")),1450,530)];
    const int32 Today=Sim->Today();
    const auto& P=Sim->Profile;
    const bool Ready=Today>P.CheckinDay && !Sim->bSpecialRoom && Sim->GuidedLesson==INDEX_NONE;
    const int32 Earned=Today>P.CheckinDay+1 || (Ready && P.CheckinStreak==7) ? 0 : P.CheckinStreak;
    Body->AddSlot().AutoHeight().Padding(6,0,6,20)[LabText(Tr(TEXT("Credits"))+FString::Printf(TEXT("   %d       ·       "),P.Credits)+
        Tr(TEXT("Tickets"))+FString::Printf(TEXT("   %d"),P.SpecialTickets),15,GoldGlow,true)];
    static const FSlateRoundedBoxBrush TodayFrame(FLinearColor::White,10.f,AccentCyan,2.f);
    auto Week=SNew(SHorizontalBox);
    Body->AddSlot().FillHeight(1)[Week];
    for (int32 Day=1;Day<=7;++Day)
    {
        const auto& Supply=Sim->Supplies()[(Day-1)%3];
        const bool Ticket=Day==3 || Day==7;
        const bool Next=Ready && Day==Earned+1;
        auto Card=SNew(SVerticalBox);
        Week->AddSlot().FillWidth(1).Padding(5,0)
            [SNew(SBorder).BorderImage(Next ? &TodayFrame : &Tile).Padding(14,16)
                .BorderBackgroundColor(Next ? SurfaceActiveAlt : SurfaceElevated)[Card]];
        Card->AddSlot().AutoHeight()[LabText(Tr(TEXT("DayNo"))+FString::Printf(TEXT("   %02d"),Day),14,Next ? InkDark : TextSecondary,true)];
        Card->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [Ticket ? Art(TEXT("Product_ticket"),84) :
                SNew(SBorder).BorderImage(&KeycapBrush).BorderBackgroundColor(Next ? Swatch(0xE8D7AF) : SurfaceInput).Padding(14)
                    [Icon(TEXT("coins"),40,Next ? Swatch(0x755624) : (Day<=Earned ? StatusSafe : GoldGlow))]];
        Card->AddSlot().AutoHeight()[LabText(FString::Printf(TEXT("+%d"),Sim->Reward(Day)),22,Next ? InkDark : GoldGlow,true)];
        Card->AddSlot().AutoHeight().Padding(0,6)[LabText(FString::Printf(TEXT("%s   %g\u00A0%s"),Supply.Label,Supply.Quantity,Supply.Unit),13,Next ? InkDark : TextPrimary,true)];
        Card->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(44)
            [LabText(Ticket ? Tr(TEXT("Ticket30")) : FString(),12,Next ? OwnedInk : AccentCyan,true)]];
        Card->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(3)[Backdrop(Day<=Earned ? StatusSafe : (Next ? AccentCyan : BorderSubtle))]];
    }
    if (Sim->bSaveFailed) Label(Tr(TEXT("SaveError")));
    auto Action=Ready ? PrimaryButton(Tr(TEXT("ClaimDaily")),[this]{ Sim->ClaimDay(Sim->Today()); Refresh(); },TEXT("gift"))
        : Button(Tr(Today<=P.CheckinDay ? TEXT("Claimed") : TEXT("Unavailable")),[]{ });
    Action->SetEnabled(Ready);
    Body->AddSlot().AutoHeight().Padding(4,22,4,0).HAlign(HAlign_Right)[SNew(SBox).MinDesiredWidth(245)[Action]];
    if (Ready) PrimaryAction=Action;
}

void SLabMenuOverlay::DemoEnd()
{
    ChildSlot[ShellPanel(Tr(TEXT("DemoEnd")),1050,610)];
    Body->AddSlot().FillHeight(1)[Scene(TEXT("DemoEnd"))];
    Body->AddSlot().AutoHeight().Padding(0,18)[LabText(Tr(TEXT("DemoIntro")),18,GoldGlow,true)];
    // No public app ID is bundled. A publisher may configure a real Steam product or discussion link.
    for (int I=0;I<2;++I)
    {
        FString Url;
        const FString Origin=I ? TEXT("https://steamcommunity.com/") : TEXT("https://store.steampowered.com/");
        GConfig->GetString(TEXT("Lab.PublicLinks"),I ? TEXT("FeedbackUrl") : TEXT("StoreUrl"),Url,GGameIni);
        if (!Url.StartsWith(Origin) || Url.Contains(TEXT("\"")) || Url.Contains(TEXT(" ")) || Url.Contains(TEXT("\n")) || Url.Contains(TEXT("\r")))
            Url=Origin+(I ? TEXT("discussions/search/?q=Chemistry%20Lab%203D") : TEXT("search/?term=Chemistry%20Lab%203D"));
        Body->AddSlot().AutoHeight().Padding(0,3)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Button(Tr(I ? TEXT("Feedback5") : TEXT("Wishlist")),[Url]{
                FPlatformProcess::LaunchURL(*Url,nullptr,nullptr);
            },I==0)]
            +SHorizontalBox::Slot().FillWidth(1).Padding(10,0,0,0)[Button(Tr(TEXT("CopyLink")),[this,Url]{
                FPlatformApplicationMisc::ClipboardCopy(*Url);
                BindNotice=Tr(TEXT("Copied5"));
                Refresh();
            })]];
    }
    Body->AddSlot().AutoHeight().Padding(0,8)[LabText(BindNotice,13,StatusSafe)];
}
