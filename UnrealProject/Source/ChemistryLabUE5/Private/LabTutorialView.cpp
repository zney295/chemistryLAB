#include "LabMenuOverlay.h"
#include "LabSimSubsystem.h"
#include "LabUiComponents.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "LabChemistCharacter.h"
#include "LabLocalizationSubsystem.h"
#include "LabVesselActor.h"
#include "LabDirectToolActor.h"
#include "LabStationActor.h"

using namespace LabShell;

void SLabMenuOverlay::ShowContextLesson()
{
    // Prioritize the control the player can operate, then the tool in hand.
    using K=ELabToolKind;
    using S=ELabStationKind;
    const AActor* Focus=Chemist->GetLookedAtActor();
    const auto* Tool=Chemist->GetHeldTool();
    if (!Tool) Tool=Cast<ALabDirectToolActor>(Focus);
    int32 Id=0;
    if (const auto* Station=Cast<ALabStationActor>(Focus))
    {
        switch (Station->StationKind)
        {
            case S::SinkWash: Id=3; break;
            case S::EmergencyShower: case S::FumeHoodSwitch: Id=4; break;
            case S::AnalyticalScale: Id=5; break;
            case S::Hotplate: Id=6; break;
            case S::FilterStand: case S::Microscope: Id=8; break;
            case S::Mortar: Id=9; break;
            case S::Distiller: Id=10; break;
            case S::Drawer: Id=12; break;
            case S::ContractDesk: case S::TerraceDoor: Id=13; break;
            case S::Locker: Id=14; break;
        }
    }
    else if (Tool)
    {
        switch (Tool->Kind)
        {
            case K::ReagentBottle: Id=Tool->bCapDetached ? 2 : 1; break;
            case K::GraduatedPipette: Id=2; break;
            case K::PowderJar: case K::AlkaliJar: Id=Tool->bCapDetached ? 5 : 1; break;
            case K::WeighingBoat: Id=5; break;
            case K::TransferPipette: Id=7; break;
            case K::FilterFunnel: Id=8; break;
            case K::PowderSpatula: Id=9; break;
            case K::TitrationBurette: Id=11; break;
            case K::TubeBrush: Id=15; break;
            case K::DigitalPhProbe: Id=16; break;
            case K::Colorimeter: Id=17; break;
            case K::Thermometer: case K::GlassRod: Id=18; break;
            case K::MetalTongs: case K::BunsenBurner: Id=19; break;
        }
    }
    else if (const auto* Vessel=Cast<ALabVesselActor>(Focus))
    {
        Id=Vessel->RackNumber ? 15 : Vessel->Distiller ? 10 : Vessel->FilterStand ? 8 :
            Vessel->Hotplate ? 6 : Vessel->bUnderHood ? 4 : 3;
    }
    if (Chemist->PracticeStep>=0)
    {
        const int32 Steps[]={1,1,2,3,1};
        Id=Steps[FMath::Clamp(Chemist->PracticeStep,0,4)];
    }
    if ((Chemist->PracticeStep==5 || Sim->GuidedLesson==0) && Sim->GuidedLesson>=0) Id=Sim->GuidedLesson;
    bQuickGuide=true;
    ShowLesson(Id);
}

FString SLabMenuOverlay::LessonTitle(int32 Id) const
{
    const TCHAR* Titles[] = {TEXT("Movement"),TEXT("Grab"),TEXT("Flow"),TEXT("Inspect"),TEXT("Hood"),
        TEXT("AnalyticalScale"),TEXT("Hotplate"),TEXT("TransferPipette"),TEXT("FilterStand"),TEXT("Mortar"),
        TEXT("Distiller"),TEXT("BuretteTool"),TEXT("Drawer"),TEXT("ContractDesk"),TEXT("Career"),
        TEXT("TestTube"),TEXT("Digital pH Probe"),TEXT("Colorimeter"),TEXT("Thermometer"),TEXT("Bunsen Burner")};
    static_assert(UE_ARRAY_COUNT(Titles)==LessonCount);
    return Tr(Titles[Id]);
}

void SLabMenuOverlay::Tutorial()
{
    const TCHAR* Images[] = {TEXT("Flask"),TEXT("water"),TEXT("water"),TEXT("Colorimeter"),TEXT("Respirator"),
        TEXT("AnalyticalScale"),TEXT("Hotplate"),TEXT("TransferPipette"),TEXT("FilterFunnel"),TEXT("Mortar"),
        TEXT("Distiller"),TEXT("Burette"),TEXT("Drawer"),TEXT("Terminal"),TEXT("Coat"),
        TEXT("Rack"),TEXT("PhProbe"),TEXT("Colorimeter"),TEXT("Thermometer"),TEXT("Burner")};
    static_assert(UE_ARRAY_COUNT(Images)==LessonCount);
    // A completed lesson is recorded only by the corresponding gameplay event.
    static const FSlateRoundedBoxBrush Segment(FLinearColor::White,2.f);
    static const FSlateRoundedBoxBrush Illustration(FLinearColor::White,16.f);
    auto Position=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,0,0,16)[Position];
    for (int32 I=0; I<LessonCount; ++I)
    {
        const bool SameChapter=I/LessonsPerGroup==Lesson/LessonsPerGroup;
        Position->AddSlot().FillWidth(1).Padding(I && I%LessonsPerGroup==0 ? 12.f : 0.f,0,3,0)
        [
            SNew(SBox).HeightOverride(4)
            [SNew(SBorder).BorderImage(&Segment).Padding(0)
                .BorderBackgroundColor(I==Lesson ? AccentPrimary : (Sim->Profile.FinishedLessons & (1<<I)) ? StatusSafe : SameChapter ? BorderHairline : BorderSubtle)]
        ];
    }
    const FString LessonName=LessonTitle(Lesson);
    const FString Goal=Loc->LessonGoal(Lesson);
    Body->AddSlot().AutoHeight().Padding(0,2,0,18)
    [
        SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth()
        [SNew(SBorder).BorderImage(&Illustration).BorderBackgroundColor(SurfaceInput).Padding(14)[Art(FString(TEXT("Product_"))+Images[Lesson],238)]]
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(28,0,0,0)
        [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)[LabText(LessonName,23,TextPrimary,true)]
            +SVerticalBox::Slot().AutoHeight()
            [SNew(SBox).Visibility(Goal==LessonName ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
                .Padding(0,0,0,14)[LabText(Tr(TEXT("Target"))+TEXT("   ·   ")+Goal,14,AccentPrimary,true)]]
            +SVerticalBox::Slot().AutoHeight()[LabText(Loc->Text(FString::Printf(TEXT("Lesson%d"),Lesson)),15)]
        ]
    ];
    auto Steps=SNew(SVerticalBox);
    Body->AddSlot().AutoHeight()
        [SNew(SBorder).BorderImage(&Illustration).BorderBackgroundColor(SurfaceElevated.CopyWithNewOpacity(.82f))
            .Padding(18,4)[Steps]];
    auto Instruction = [&Steps](const FString& Key,const FString& Description)
    {
        if (Steps->GetChildren()->Num())
            Steps->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(1)[Backdrop(BorderSubtle)]];
        Steps->AddSlot().AutoHeight().Padding(0,10)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,16,0)
                [SNew(SBox).WidthOverride(164).HeightOverride(28)
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                        .HAlign(HAlign_Left)[Badge(Key,TextFormula)]]]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[LabText(Description,13)]
        ];
    };
    auto Key = [this](const TCHAR* Id){ return Chemist->Binding(Id).GetDisplayName().ToString(); };
    auto Action = [&](const TCHAR* Id){ Instruction(Key(Id),Tr(Id)); };
    switch (Lesson)
    {
        case 0:
            Instruction(Key(TEXT("MoveForward"))+TEXT("   ")+Key(TEXT("MoveLeft"))+TEXT("   ")+Key(TEXT("MoveBack"))+TEXT("   ")+Key(TEXT("MoveRight")),Tr(TEXT("Movement")));
            Instruction(Tr(TEXT("MouseRight")),Tr(TEXT("Zoom")));
            Instruction(TEXT("Tab   /   Esc"),Tr(TEXT("Menu")));
            Action(TEXT("Tutorial"));
            break;
        case 1:
            Action(TEXT("SupplyCabinet")); Action(TEXT("Grab")); Action(TEXT("Uncap"));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("Drop"))); break;
        case 2:
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Use"))); Instruction(Tr(TEXT("Wheel")),Tr(TEXT("Flow")));
            Action(TEXT("Hood")); break;
        case 3:
            Action(TEXT("Inspect")); Action(TEXT("Indicator")); Action(TEXT("Reset"));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("SinkWash"))); break;
        case 4:
            Action(TEXT("Hood"));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("EmergencyShower")));
            Instruction(TEXT("Tab"),Tr(TEXT("Shop"))+TEXT("   →   ")+Tr(TEXT("Protection"))); break;
        case 5:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("Tare")));
            Instruction(Tr(TEXT("MouseRight"))+TEXT(" + ↕"),Tr(TEXT("FineMass")));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("LoadSample"))); break;
        case 6:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("Heat")));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Stir"))); Instruction(Tr(TEXT("Wheel")),Tr(TEXT("Setpoint"))); break;
        case 7:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("TransferPipette")));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Source"))+TEXT("   →   ")+Tr(TEXT("Receiver"))+TEXT("   ·   5\u00A0mL"));
            Instruction(Key(TEXT("Inspect")),Tr(TEXT("Inspect"))); break;
        case 8:
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Source")));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("FilterStand"))+TEXT("   /   ")+Tr(TEXT("Microscope")));
            Instruction(Key(TEXT("Uncap")),Tr(TEXT("ClearSample"))); break;
        case 9:
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Scoopula"))+TEXT("   ·   ")+Tr(TEXT("LoadSample")));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("Grind")));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Receiver"))); break;
        case 10:
            Instruction(Tr(TEXT("Wheel")),Tr(TEXT("Target"))+TEXT("   ·   5–100\u00A0mL   ·   ±5\u00A0mL"));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("RunDistill"))+TEXT("   /   ")+Tr(TEXT("StopDistill"))); break;
        case 11:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("BuretteTool")));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Source"))+TEXT("   →   ")+Tr(TEXT("Receiver")));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Pour"))+TEXT("   ·   0.05\u00A0mL"));
            Instruction(Tr(TEXT("Wheel")),Tr(TEXT("Flow"))); break;
        case 12:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("Drawer"))+TEXT("   /   ")+Tr(TEXT("Drop"))+TEXT("   /   ")+Tr(TEXT("PickUp")));
            Instruction(Tr(TEXT("Wheel")),Tr(TEXT("Drawer"))+TEXT("   ·   0–100%"));
            Instruction(Key(TEXT("Uncap")),Tr(TEXT("Drawer"))+TEXT("   →   0%")); break;
        case 13:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("ContractDesk")));
            Instruction(Tr(TEXT("MouseLeft")),TEXT("07:00    /    12:00    /    17:00    /    22:00"));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("OpenTerrace"))+TEXT("  /  ")+Tr(TEXT("CloseTerrace")));
            Instruction(TEXT("Esc"),Tr(TEXT("Back"))); break;
        case 14:
            Instruction(Tr(TEXT("Shop")),Tr(TEXT("GearWarning")));
            Instruction(Tr(TEXT("Career")),Tr(TEXT("Load"))+TEXT("   →   ")+Tr(TEXT("Evaluate")));
            Instruction(Tr(TEXT("Journal")),Tr(TEXT("Achievements"))); break;
        case 15:
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("TestTube"))+TEXT("    ·    4 × 20\u00A0mL"));
            Action(TEXT("Inspect"));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("TubeBrush"))); break;
        case 16:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("Digital pH Probe")));
            Instruction(Tr(TEXT("MouseLeft")),TEXT("pH"));
            Action(TEXT("Indicator")); break;
        case 17:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("Colorimeter")));
            Instruction(Tr(TEXT("MouseLeft")),TEXT("A    ·    R   /   G   /   B"));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("ContractDesk"))); break;
        case 18:
            Instruction(Key(TEXT("Grab")),Tr(TEXT("Thermometer"))+TEXT("    /    ")+Tr(TEXT("GlassRod")));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Thermometer"))+TEXT("    ·    °C"));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Stir"))); break;
        case 19:
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("LoadTongs")));
            Instruction(Tr(TEXT("MouseLeft")),Tr(TEXT("Bunsen Burner"))+TEXT("    ·    ")+Tr(TEXT("Heat")));
            Instruction(Key(TEXT("Grab")),Tr(TEXT("EmergencyShower"))); break;
    }
    auto Pager=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,20,0,0)[Pager];
    if (Lesson>0)
        Pager->AddSlot().Padding(0,0,8,0)[Button(Tr(TEXT("Previous")),[this]{ ShowLesson(Lesson-1); },false,TEXT("arrow_left"))];
    const bool Active=Chemist->PracticeStep>=0;
    if (!Sim->HasPendingContract())
    {
        Pager->AddSlot().Padding(0,0,8,0)[PrimaryButton(Tr(Active ? TEXT("Again") : Lesson>=1 && Lesson<=3 ? TEXT("Practice") : TEXT("TryLesson")),[this]{
            if (Chemist->StartPractice(Lesson)) Enter();
        },TEXT("flask_conical"))];
        if (Active)
        {
            Pager->AddSlot().Padding(0,0,8,0)[Button(Tr(TEXT("Skip")),[this]{
                Chemist->PracticeStep=INDEX_NONE;
                Chemist->PracticeVessel.Reset();
                Sim->EndGuidance(false);
                ShowLesson(FMath::Min(Lesson+1,LessonCount-1));
            })];
            Pager->AddSlot().Padding(0,0,8,0)[Button(Tr(TEXT("Resume")),[this]{ Enter(); },false,TEXT("play"))];
        }
    }
    else
    {
        Label(Tr(TEXT("PracticeLater")));
        Pager->AddSlot().Padding(0,0,8,0)[PrimaryButton(Tr(TEXT("Career")),[this]{ Navigate(ELabPage::Career); },TEXT("briefcase_business"))];
    }
    if (Lesson<LessonCount-1)
        Pager->AddSlot()[Button(Tr(TEXT("Next")),[this]{ ShowLesson(Lesson+1); },false,TEXT("arrow_right"))];
}
