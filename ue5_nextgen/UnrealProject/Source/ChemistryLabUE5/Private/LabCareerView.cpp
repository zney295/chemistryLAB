#include "LabMenuOverlay.h"
#include "LabSimSubsystem.h"
#include "LabUiComponents.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "LabChemistCharacter.h"
#include "LabLocalizationSubsystem.h"
#include "LabVesselActor.h"
#include "LabFont.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"

using namespace LabShell;


// Schematic, deterministic field of view. Magnification crops the same
// particle distribution. Colour and morphology come from the core snapshot.
namespace
{
class SLabMicroscopeField final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLabMicroscopeField) {}
        SLATE_ARGUMENT(FLinearColor, Colour)
        SLATE_ARGUMENT(int32, Form)
        SLATE_ARGUMENT(int32, Zoom)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Tint = Args._Colour;
        Morphology = Args._Form;
        Zoom = Args._Zoom;
    }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(560,260); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& Geometry,const FSlateRect&,
        FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
    {
        const auto Paint = Geometry.ToPaintGeometry();
        const FVector2f Half = FVector2f(Geometry.GetLocalSize())*.5f;
        FSlateDrawElement::MakeBox(Out,Layer,Paint,FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,FLinearColor(.003f,.012f,.022f));
        auto Stroke = [&](int32 Z,TArray<FVector2f> Points,FLinearColor StrokeColor,float Width)
        {
            FSlateDrawElement::MakeLines(Out,Layer+Z,Paint,MoveTemp(Points),ESlateDrawEffect::None,StrokeColor,true,Width);
        };
        const float R = FMath::Min(Half.X,Half.Y)-6;
        if (R<5) return Layer;
        const FLinearColor Grid(.13f,.4f,.45f,.54f);
        TArray<FVector2f> Rim;
        for (int32 J=0; J<=128; ++J)
        {
            const float A = UE_PI*J/64.f;
            const FVector2f D(FMath::Cos(A),FMath::Sin(A));
            Rim.Add(Half+D*R);
            if (J%4==0) Stroke(1,{Half+D*(R-(J%16==0 ? 9.f : 4.f)),Half+D*R},Grid,1);
        }
        Stroke(1,MoveTemp(Rim),Grid,1.2f);
        Stroke(1,{Half-FVector2f(R,0),Half+FVector2f(R,0)},Grid*.45f,1);
        Stroke(1,{Half-FVector2f(0,R),Half+FVector2f(0,R)},Grid*.45f,1);
        const float Scale = Zoom/40.f;
        FRandomStream Random(6421+Morphology);
        for (int32 I=0; I<280; ++I)
        {
            const float Angle = Random.FRand()*2*UE_PI;
            const float Distance = FMath::Pow(Random.FRand(),.79f)*R*3.4f*Scale;
            const float Size = Random.FRandRange(2.6f,10.f)*Scale;
            const float Orientation = Random.FRand()*UE_PI;
            const float Strength = Random.FRandRange(.46f,.96f);
            if (Distance+Size>R-3) continue;
            const FVector2f Centre = Half + FVector2f(FMath::Cos(Angle),FMath::Sin(Angle))*Distance;
            const FLinearColor Light = (Tint*.78f+FLinearColor(.17f,.24f,.27f))*Strength;
            const int32 Sides = Morphology==4 ? 6 : Morphology==3 ? 4 : 15;
            TArray<FVector2f> Facets;
            for (int32 J=0; J<=Sides; ++J)
            {
                const float A = (J%Sides)*2.f*UE_PI/Sides;
                const float Profile = Morphology==2 ? .76f+.22f*FMath::Sin(A*5) : 1.f;
                const FVector2f D(FMath::Cos(A)*Size,FMath::Sin(A)*Size*(Morphology==4?.43f:.73f));
                Facets.Add(Centre + D.GetRotated(FMath::RadiansToDegrees(Orientation))*Profile);
            }
            if (Sides<=6) Stroke(2,{Facets[0],Facets[Sides/2]},Light*.48f,Size*.17f);
            Stroke(3,MoveTemp(Facets),Light,FMath::Clamp(.19f*Size,.9f,3.f));
        }
        return Layer+3;
    }
private:
    FLinearColor Tint;
    int32 Morphology=0, Zoom=40;
};
}


void SLabMenuOverlay::Assay()
{
    double Score=0, Quality=0;
    if (!Sim->Preview(Score,Quality)) return;
    Label((CurrentPage==ELabPage::Career ? FString() : Tr(*Sim->ActiveContract)+TEXT("    ")) + FString::Printf(TEXT("%.2f / 100"),Score));
    if (Sim->ContractVessel==Sim->DistillerFeed)
        Label(Tr(TEXT("Distiller")) + FString::Printf(TEXT("    H₂O   %.2f mL"),Sim->CollectedMl));
    if (Sim->ActiveContract==TEXT("fine-glucose") && Score<100)
        Label(Tr(TEXT("GrindHint")));
    if (Sim->ActiveContract==TEXT("chalk-filter") && Sim->ContractVessel!=Sim->DishId)
        Label(Tr(TEXT("FilterHint")));
    double G, Goal, M, Target, Impurities;
    if (Sim->Assay(G,Goal,M,Target,Impurities))
    {
        FString Readout = FString::Printf(TEXT("%.4f / %.4f g"),G,Goal);
        if (M >= 0) Readout += Target > 0 ? FString::Printf(TEXT("    ·    %.5f / %.5f mol/L"),M,Target)
                                         : FString::Printf(TEXT("    ·    %.5f mol/L"),M);
        if (Score<100 && (FMath::Abs(G-Goal)>=.00005 || (M>=0 && Target>0 && FMath::Abs(M-Target)>=.000005)))
        {
            Readout += TEXT("\n") + Tr(TEXT("TargetDelta")) + FString::Printf(TEXT("    %+.4f g"),
                FMath::Abs(G-Goal)<.00005 ? 0. : G-Goal);
            if (M>=0 && Target>0)
                Readout += FString::Printf(TEXT("    ·    %+.5f mol/L"),FMath::Abs(M-Target)<.000005 ? 0. : M-Target);
        }
        if (G > 0 || Impurities > 0)
            Readout += FString::Printf(TEXT("\n%s %.2f%%    ·    %s %.2f%% (%.4g mmol)"),
                *Tr(TEXT("Purity")),Quality*100,*Tr(TEXT("Impurities")),(1-Quality)*100,Impurities);
        Label(Readout);
    }
}

void SLabMenuOverlay::Microscope()
{
    Label(Tr(TEXT("Microscope")) + TEXT("   ·   ") + Tr(TEXT("WatchGlass")) +
        FString::Printf(TEXT("    %.4f g"),Sim->ResidueGrams));
    if (Sim->ResidueGrams<=0) { Label(Tr(TEXT("NeedResidue"))); return; }
    Body->AddSlot().AutoHeight().Padding(0,4)
        [SNew(SLabMicroscopeField).Colour(Sim->Residue.PrecipitateRGB)
            .Form(Sim->Residue.PrecipitateMorphology).Zoom(Magnification)];
    TSharedPtr<SHorizontalBox> ControlsRow;
    Body->AddSlot().AutoHeight()[SAssignNew(ControlsRow,SHorizontalBox)];
    for (const int32 Zoom : {10,40,100})
        ControlsRow->AddSlot().Padding(2)[Button(FString::Printf(TEXT("%d×"),Zoom),
            [this,Zoom]{ Magnification=Zoom; Refresh(); },Magnification==Zoom)];
    Label(Tr(TEXT("MicroscopePlot")));
}

void SLabMenuOverlay::CareerRail(TSharedRef<SVerticalBox> Rail)
{
    const TCHAR* Groups[]={TEXT("All"),TEXT("Forensic"),TEXT("Synthesis"),TEXT("Active"),TEXT("Completed")};
    for (int32 I=0;I<UE_ARRAY_COUNT(Groups);++I)
        Rail->AddSlot().AutoHeight().Padding(0,3)[Button(Tr(Groups[I]),[this,I]{
            Chapter=0;
            bDispatch=false;
            CareerFilter=I;
            ChosenJob.Empty();
            Feedback.Empty();
            bShowResult=bConfirmCancel=false;
            Refresh();
        },!bDispatch && !bShowResult && I==CareerFilter,FString(),INDEX_NONE,EButtonRole::Tab)];
    Rail->AddSlot().AutoHeight().Padding(0,7)[Button(Tr(TEXT("@dispatch")),[this]{
        bDispatch=true;
        bConfirmCancel=bShowResult=false;
        Feedback.Reset();
        Refresh();
    },bDispatch,FString(),INDEX_NONE,EButtonRole::Tab)];
    Rail->AddSlot().AutoHeight().Padding(12,22,12,12)[SNew(SBox).HeightOverride(1)[Backdrop(BorderSubtle)]];
}

void SLabMenuOverlay::StartJob(const FString& Id,bool Forensic,bool Distill)
{
    if (Sim->HasPendingContract() && Sim->ActiveContract!=Id) return;
    Sim->SetMode(Forensic ? ELabMode::Forensic : ELabMode::Synthesis);
    auto* Vessel=Cast<ALabVesselActor>(Chemist->GetLookedAtActor());
    if (!Vessel || !Vessel->IsContractVessel())
        Vessel=Chemist->NearestVessel(Chemist->GetActorLocation(),true);
    const int32 Destination=Distill ? Sim->DistillerFeed : Vessel ? Vessel->VesselId : INDEX_NONE;
    Guess.Empty();
    bConfirmCancel=false;
    if (Destination!=INDEX_NONE && Sim->StartContractOnVessel(Destination,Id))
    {
        if (!Distill)
        {
            FLabCurve Chart;
            Vessel->ActiveIndicatorId=Sim->ReadCurve(Destination,true,Chart) ? Chart.Indicator : 0;
        }
        Feedback=Distill ? Tr(TEXT("RoundFlask")) : Loc->Text(Vessel->VesselName);
        ChosenJob=Id;
        bShowResult=false;
        CareerFilter=0;
        if (bLobby) { Enter(); return; }
    }
    else Feedback=Tr(TEXT("Unavailable"));
    Refresh();
}

void SLabMenuOverlay::SubmitSample()
{
    if (!Sim->HasPendingContract()) return;
    float Score=0;
    FString Message;
    bShowResult=Sim->EvaluateContractOnVessel(Sim->ContractVessel,Sim->ActiveContract,Guess,Score,Message);
    Feedback=bShowResult ? FString() : Tr(TEXT("Unavailable"));
    Refresh();
}

// Only the public catalog provided by ChemSimCore is available here.
// Indexes match the grade mask. Never construct a target for an unknown.
namespace
{
FString PublicTarget(const TSharedPtr<FJsonObject>& Job,int32 Criterion)
{
    if (!Job || Job->GetStringField(TEXT("type"))!=TEXT("synthesis")) return TEXT("—");
    double Value=0;
    const TArray<TSharedPtr<FJsonValue>>* Range=nullptr;
    if (Criterion==1 && Job->TryGetNumberField(TEXT("target_moles"),Value))
        return FString::Printf(TEXT("%.5g mmol"),Value*1000.);
    if (Criterion==2 && Job->TryGetNumberField(TEXT("min_purity"),Value))
        return FString::Printf(TEXT("≥ %.5g%%"),Value*100.);
    if (Criterion==3 && Job->TryGetNumberField(TEXT("target_molar"),Value))
        return FString::Printf(TEXT("%.5g mol/L"),Value);
    if (Criterion==4 && Job->TryGetArrayField(TEXT("ph_range"),Range) && Range->Num()==2)
        return FString::Printf(TEXT("%.1f–%.1f"),(*Range)[0]->AsNumber(),(*Range)[1]->AsNumber());
    if (Criterion==6 && Job->TryGetNumberField(TEXT("target_distillate_ml"),Value))
        return FString::Printf(TEXT("H₂O   %.2f mL"),Value);
    return TEXT("—");
}

const TCHAR* const CriterionNames[]={TEXT("Identification"),TEXT("Amount"),TEXT("Purity"),TEXT("Molarity"),
    TEXT("pH"),TEXT("Mortar"),TEXT("Distiller"),TEXT("FilterStand")};
}

void SLabMenuOverlay::SubmissionPanel()
{
    const auto& R=Sim->LastSubmission;
    const auto Color=R.Success ? StatusSafe : StatusWarn;
    auto Panel=SNew(SVerticalBox);
    Body->AddSlot().AutoHeight()[Card(Panel,false,FMargin(22,18))];
    Panel->AddSlot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(R.Success ? TEXT("check") : TEXT("scan"),34,Color)]
        +SHorizontalBox::Slot().FillWidth(1).Padding(12,0).VAlign(VAlign_Center)
            [LabText(Tr(R.Success ? TEXT("Passed") : TEXT("Failed"))+TEXT("   ·   ")+Loc->Text(R.Contract),19,TextPrimary,true)]
        +SHorizontalBox::Slot().AutoWidth()[LabText(FString::Printf(TEXT("%.2f / 100"),R.Score),20,Color,true,false)]];
    Panel->AddSlot().AutoHeight().Padding(0,16)[Meter(float(R.Score*.01),Color)];
    if (R.Record) Panel->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,10)[Badge(Tr(TEXT("NewBest")),AccentPrimary)];
    TSharedPtr<FJsonObject> Job;
    TArray<TSharedPtr<FJsonValue>> CatalogJobs;
    if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Sim->GetContractsJson()),CatalogJobs))
        for (const auto& Value : CatalogJobs)
            if (Value->AsObject()->GetStringField(TEXT("id"))==R.Contract) { Job=Value->AsObject(); break; }
    auto Header=SNew(SHorizontalBox);
    Panel->AddSlot().AutoHeight().Padding(14,8)[Header];
    Header->AddSlot().FillWidth(1.f)[LabText(Tr(TEXT("Criterion")),12,TextSecondary,true)];
    Header->AddSlot().FillWidth(.95f)[LabText(Tr(TEXT("Target")),12,TextSecondary,true)];
    Header->AddSlot().FillWidth(1.35f)[LabText(Tr(TEXT("TargetDelta")),12,TextSecondary,true)];
    Header->AddSlot().FillWidth(.8f).HAlign(HAlign_Right)[LabText(Tr(TEXT("Outcome")),12,TextSecondary,true,false)];
    const TCHAR* Units[]={TEXT(""),TEXT("mmol"),TEXT("%"),TEXT("mol/L"),TEXT("pH"),TEXT(""),TEXT("mL"),TEXT("")};
    for (int32 I=0;I<UE_ARRAY_COUNT(CriterionNames);++I)
    {
        if (!(R.Applicable & (1<<I))) continue;
        const bool Pass=!!(R.Passed & (1<<I));
        FString Delta=*Units[I] ? FString::Printf(TEXT("%+.5g %s"),R.Errors[I],Units[I]) :
            Pass ? Tr(TEXT("Verified")) : FString(TEXT("—"));
        if (I==2) Delta=FString::Printf(TEXT("%.2f%%    (Δ %+.3g)"),R.Purity*100,R.Errors[I]);
        if (I==4 && Pass) Delta=Tr(TEXT("WithinRange"));
        Panel->AddSlot().AutoHeight().Padding(0,3)[SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceBase)
            .Padding(14,bCompact ? 7 : 13)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0,0,12,0)[LabText(Tr(CriterionNames[I]),13,TextPrimary,true)]
                +SHorizontalBox::Slot().FillWidth(.95f).VAlign(VAlign_Center)[LabText(PublicTarget(Job,I),13,TextFormula)]
                +SHorizontalBox::Slot().FillWidth(1.35f).VAlign(VAlign_Center)[LabText(Delta,13,TextPrimary)]
                +SHorizontalBox::Slot().FillWidth(.8f).VAlign(VAlign_Center).HAlign(HAlign_Right)
                    [Badge(Tr(Pass ? TEXT("Passed") : TEXT("Failed")),Pass ? StatusSafe : StatusWarn)]]];
    }
    FString Reward=Tr(TEXT("Credits"))+FString::Printf(TEXT("   %+d"),R.Credits);
    if (R.DebtPaid) Reward+=TEXT("   ·   ")+Tr(TEXT("Outstanding"))+FString::Printf(TEXT("   %+d"),-R.DebtPaid);
    const auto SafeColor=R.Safety ? StatusSafe : StatusDanger;
    Panel->AddSlot().AutoHeight().Padding(0,18,0,4)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth()[Icon(TEXT("shield_check"),24,SafeColor)]
        +SHorizontalBox::Slot().FillWidth(1).Padding(10,0)[LabText(Tr(TEXT("Safety"))+FString::Printf(TEXT("   %.0f / 25"),R.Safety),15,SafeColor,true)]
        +SHorizontalBox::Slot().AutoWidth()[Icon(TEXT("coins"),24,StatusWarn)]
        +SHorizontalBox::Slot().AutoWidth().Padding(10,0)[LabText(Reward,16,StatusWarn,true,false)]];
    if (!R.Unlocked.IsEmpty())
    {
        TArray<FString> Names;
        for (const auto& Key : R.Unlocked) Names.Add(Sim->MilestoneLabel(Key));
        Panel->AddSlot().AutoHeight().Padding(0,12,0,0)[LabText(Tr(TEXT("Achievements"))+TEXT("   ·   ")+FString::Join(Names,TEXT("   /   ")),14,AccentPrimary,true)];
    }
    auto Actions=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,18)[Actions];
    Actions->AddSlot().Padding(3)[PrimaryButton(Tr(TEXT("Continue")),[this]{ bShowResult=false; Enter(); },TEXT("play"))];
    Actions->AddSlot().Padding(3)[Button(Tr(TEXT("RetryTask")),[this]{
        bShowResult=false;
        StartJob(Sim->LastSubmission.Contract,Sim->Mode==ELabMode::Forensic,Sim->ContractVessel==Sim->DistillerFeed);
    })];
    Actions->AddSlot().Padding(3)[Button(Tr(TEXT("Journal")),[this]{ Navigate(ELabPage::Journal); },false,TEXT("book_open"))];
    if (R.Success)
        Actions->AddSlot().Padding(3)[Button(Tr(TEXT("NextJob")),[this]{
            TArray<TSharedPtr<FJsonValue>> Jobs;
            if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Sim->GetContractsJson()),Jobs) || Jobs.IsEmpty()) return;
            const int32 Index=Jobs.IndexOfByPredicate([this](const TSharedPtr<FJsonValue>& Value){
                return Value->AsObject()->GetStringField(TEXT("id"))==Sim->LastSubmission.Contract;
            });
#if LAB_DEMO_BUILD
            if (Sim->Completed>=Jobs.Num())
            {
                bShowResult=false;
                Navigate(ELabPage::DemoEnd);
                return;
            }
#endif
            // ChemSimCore supplies chapter, prerequisite and catalog order. Wrap only
            // after considering every later row. Prefer unfinished, available work.
            int32 Next=(Index+1)%Jobs.Num();
            for (int32 Offset=1;Offset<=Jobs.Num();++Offset)
            {
                const int32 Candidate=(Index+Offset)%Jobs.Num();
                const auto Row=Jobs[Candidate]->AsObject();
                if (Row->GetIntegerField(TEXT("unlock"))<=Sim->Completed &&
                    !Sim->Profile.CompletedContracts.Contains(Row->GetStringField(TEXT("id"))))
                {
                    Next=Candidate;
                    break;
                }
            }
            const auto NextRow=Jobs[Next]->AsObject();
            Chapter=NextRow->GetIntegerField(TEXT("chapter"));
            ChosenJob=NextRow->GetStringField(TEXT("id"));
            bDispatch=false;
            bShowResult=false;
            CareerFilter=0;
            Refresh();
        },false,TEXT("arrow_right"))];
}

void SLabMenuOverlay::Career()
{
#if WITH_EDITOR
    TaskActions.Reset();
    TaskToggles.Reset();
#endif
    if (bDispatch) { DispatchView(); return; }
    if (bShowResult && !Sim->LastSubmission.Contract.IsEmpty()) { SubmissionPanel(); return; }
    TArray<TSharedPtr<FJsonValue>> Contracts;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Sim->GetContractsJson()),Contracts) || Contracts.IsEmpty())
    {
        Label(Tr(TEXT("Unavailable")));
        return;
    }
    const bool PendingTask=Sim->HasPendingContract();
    const bool Ready=Sim->Worn==Sim->FullKit;
    const auto Expanded=MakeShared<FString>(ChosenJob);
#if WITH_EDITOR
    ExpandedJob=Expanded;
#endif
    FString Fees=Tr(TEXT("Upkeep"))+FString::Printf(TEXT("   %d / 3   ·   −15"),Sim->Profile.Jobs%3);
    if (Sim->Profile.Outstanding) Fees+=TEXT("    ·    ")+Tr(TEXT("Outstanding"))+FString::Printf(TEXT("   %d"),Sim->Profile.Outstanding);
    auto Bar=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,0,0,18)[Bar];
    Bar->AddSlot().AutoWidth().VAlign(VAlign_Center)[LabText(Tr(TEXT("Contracts"))+FString::Printf(TEXT("   %d / %d"),Sim->Completed,Contracts.Num()),13,TextSecondary,true,false)];
    Bar->AddSlot().FillWidth(1).Padding(18,0).VAlign(VAlign_Center)[LabText(Fees,12,StatusWarn)];
    Bar->AddSlot().AutoWidth()[Button(Tr(TEXT("Protection"))+FString::Printf(TEXT("   %d / 5"),int32(FMath::CountBits(uint32(Sim->Worn)))),
        [this]{
            if (Sim->Mode==ELabMode::ChaosSandbox) Sim->SetMode(ELabMode::Forensic);
            ShowProtection();
        },false,TEXT("shield_check"))];
    auto Chapters=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,0,0,12)[Chapters];
    for (int32 N=1;N<=5;++N)
    {
#if LAB_DEMO_BUILD
        if (N>ULabSimSubsystem::LastChapter)
        {
            Chapters->AddSlot().Padding(3,0)[Button(FString::FromInt(N)+TEXT("   ·   ")+Tr(TEXT("Locked")),
                [this]{ Navigate(ELabPage::DemoEnd); })];
            continue;
        }
#endif
        int32 Finished=0, Total=0;
        for (const auto& Entry:Contracts)
        {
            const auto Job=Entry->AsObject();
            if (Job->GetIntegerField(TEXT("chapter"))!=N) continue;
            ++Total;
            Finished+=Sim->Profile.CompletedContracts.Contains(Job->GetStringField(TEXT("id")));
        }
        const FString Caption=Tr(TEXT("Chapter"))+FString::Printf(TEXT(" %d   ·   %d/%d"),N,Finished,Total);
        Chapters->AddSlot().Padding(3,0)[SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Button(Caption,[this,N]{
                Chapter=Chapter==N ? 0 : N;
                CareerFilter=0;
                bConfirmCancel=false;
                ChosenJob.Empty();
                Refresh();
            },Chapter==N)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[Meter(float(Finished)/FMath::Max(1,Total),StatusSafe)]];
    }
    auto List=SNew(SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7));
    auto Details=SNew(SVerticalBox);
    auto DetailView=SNew(SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7))+SScrollBox::Slot().Padding(0,0,6,0)[Details];
    Body->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(bCompact ? 446 : 596)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(.94f).Padding(0,0,14,0)[List]
            +SHorizontalBox::Slot().FillWidth(1.06f)[Card(DetailView,false,FMargin(18))]]];
    Details->AddSlot().AutoHeight()[SNew(SBox).Visibility_Lambda([Expanded]{
        return Expanded->IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
    })[EmptyState(Tr(TEXT("Contracts")))]];
    TArray<FString> VisibleIds;
    TSharedPtr<SWidget> SelectedRow;
    for (const auto& Value : Contracts)
    {
        const auto Obj=Value->AsObject();
        const FString Id=Obj->GetStringField(TEXT("id"));
        const bool Forensic=Obj->GetStringField(TEXT("type"))==TEXT("forensic");
        const int32 Number=Obj->GetIntegerField(TEXT("chapter"));
        if (Chapter && Chapter!=Number) continue;
        const int32 Required=Obj->GetIntegerField(TEXT("required"));
        const int32 UnlockAt=Obj->GetIntegerField(TEXT("unlock"));
        const bool Active=PendingTask && Sim->ActiveContract==Id;
        const bool Done=Sim->Profile.CompletedContracts.Contains(Id);
        if ((CareerFilter==1 && !Forensic) || (CareerFilter==2 && Forensic) ||
            (CareerFilter==3 && !Active) || (CareerFilter==4 && !Done)) continue;
        VisibleIds.Add(Id);
        const FString Name=Loc->Text(Id);
        const FString Type=FString::FromInt(Number)+TEXT("   /   ")+Tr(*FString::Printf(TEXT("Chapter%d"),Number));
        const int32 Reward=Sim->BaseReward(Id);
        double DistillMl=0;
        const bool Distill=Obj->TryGetNumberField(TEXT("target_distillate_ml"),DistillMl);
        bool Mill=false,Collect=false;
        Obj->TryGetBoolField(TEXT("requires_milling"),Mill);
        Obj->TryGetBoolField(TEXT("requires_collection"),Collect);
        const auto Device=Mill ? ELabEquipment::Mortar : ELabEquipment::Distiller;
        const bool Locked=!Active && !Done && Sim->Completed<UnlockAt;
        const bool Missing=Locked || ((Mill || Distill) && !Sim->HasEquipment(Device));
        const auto State=Tr(Active ? TEXT("Active") : Done ? TEXT("Completed") : Missing ? TEXT("Locked") : TEXT("Available"));
        const auto Tint=Active ? AccentPrimary : Done ? StatusSafe : Missing ? TextSecondary : TextFormula;
        const auto* Record=Sim->Profile.BestScores.Find(Id);
        const auto Best=Tr(TEXT("BestScore"))+(Record ? FString::Printf(TEXT("   %.2f"),*Record) : FString(TEXT("   —")));
        const auto Prize=FString::Printf(TEXT("+%d"),Reward);
        auto Row=SNew(SLabProductCard).ButtonStyle(ActionStyle(false,true)).ContentPadding(0).HAlign(HAlign_Fill)
            [SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor_Lambda([Expanded,Id]{
                return *Expanded==Id ? BorderFocus : BorderSubtle.CopyWithNewOpacity(.55f);
            }).Padding(1)[SNew(SBorder).BorderImage(&Tile).Padding(0).BorderBackgroundColor_Lambda([Expanded,Id]{
                return *Expanded==Id ? SurfaceActive : SurfaceElevated;
            })
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(3)
                        [SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                            .BorderBackgroundColor_Lambda([Expanded,Id]{ return *Expanded==Id ? AccentCyan : FLinearColor::Transparent; })]]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(13,10)
                    [SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().FillWidth(1)[LabText(Type,11,TextSecondary,true)]
                            +SHorizontalBox::Slot().AutoWidth()[LabText(State,11,Tint,true,false)]]
                        +SVerticalBox::Slot().AutoHeight().Padding(0,7)[LabText(Name,14,TextPrimary,true)]
                        +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().FillWidth(1)[LabText(Best,11,TextSecondary)]
                            +SHorizontalBox::Slot().AutoWidth()[Icon(TEXT("coins"),16,GoldGlow)]
                            +SHorizontalBox::Slot().AutoWidth().Padding(4,0)[LabText(Prize,12,GoldGlow,true,false)]]]]]];
        Row->SetMotionSource(Sim);
        Row->SetOnClicked(FOnClicked::CreateLambda([this,Expanded,Id,Scroll=TWeakPtr<SScrollBox>(DetailView),
            Rows=TWeakPtr<SScrollBox>(List),Selection=TWeakPtr<SWidget>(Row)]{
            PressSound();
            ChosenJob=*Expanded=(*Expanded==Id) ? FString() : Id;
            if (!ChosenJob.IsEmpty()) Sim->ConfirmLesson(14);
            if (bConfirmCancel)
            {
                bConfirmCancel=false;
                Refresh();
                return FReply::Handled();
            }
            if (auto Box=Scroll.Pin()) Box->ScrollToStart();
            if (auto Items=Rows.Pin())
                Items->ScrollDescendantIntoView(Selection.Pin(),false,EDescendantScrollDestination::IntoView);
            return FReply::Handled();
        }));
        List->AddSlot().Padding(0,0,8,8)[Row];
        if (Id==ChosenJob) SelectedRow=Row;
#if WITH_EDITOR
        TaskToggles.Add(Id,Row);
#endif
        auto Panel=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight()[SNew(SBox).Visibility_Lambda([Expanded,Id]{
            return *Expanded==Id ? EVisibility::Visible : EVisibility::Collapsed;
        })[Panel]];
        auto Add=[Panel](TSharedRef<SWidget> Widget,float Gap=12.f){ Panel->AddSlot().AutoHeight().Padding(0,0,0,Gap)[Widget]; };
        const bool IonTask=Active && Obj->GetBoolField(TEXT("multi"));
        Add(LabText(Type+TEXT("    /    ")+State+
            (IonTask && !Feedback.IsEmpty() ? TEXT("    ·    ")+Feedback : FString()),12,Tint,true));
        Add(LabText(Name,20,TextPrimary,true));
        // Keep both choices above the fold even when the assay is long at 720p.
        if (Active && bConfirmCancel)
        {
            auto Discard=Button(Tr(TEXT("Cancel")),[this]{
                Sim->CancelContract();
                Guess.Reset();
                Feedback.Reset();
                bConfirmCancel=false;
                Refresh();
            },true,FString(),INDEX_NONE,EButtonRole::Destructive);
            Add(Confirm(Tr(TEXT("ConfirmCancel")),Button(Tr(TEXT("Back")),[this]{ Back(); }),Discard));
#if WITH_EDITOR
            TaskActions.Add(Id,StaticCastSharedRef<SButton>(Discard));
#endif
            continue;
        }
        FString Stock;
        if (Obj->TryGetStringField(TEXT("reagents"),Stock))
            Add(LabText(Tr(TEXT("Reagents"))+TEXT("   ·   ")+Stock,13,TextFormula));
        if (Obj->HasField(TEXT("indicator"))) Add(LabText(Tr(TEXT("TitrationJob")),12,TextSecondary));
        if (Required)
        {
            const TCHAR* Steps[]={TEXT("UV–Vis"),TEXT("FlameTest"),TEXT("FilterStand"),TEXT("SpecificTest")};
            const int32 Evidence=Active ? Sim->Evidence() : 0;
            auto Checks=SNew(SWrapBox).UseAllottedSize(true);
            for (int32 I=0;I<4;++I)
                if (Required & (1<<I))
                    Checks->AddSlot().Padding(2)[Badge(I ? Tr(Steps[I]) : FString(Steps[I]),
                        Evidence & (1<<I) ? StatusSafe : StatusWarn)];
            Add(Checks);
            if (Number==5) Add(LabText(Tr(TEXT("MultiHelp")),12,TextSecondary));
            if (Number==4) Add(LabText(TEXT("C₇H₆O₃   /   C₆H₅OH   /   C₆H₈O₇"),13,TextFormula));
        }
        if (Locked)
        {
            Add(LabText(Tr(TEXT("Locked"))+TEXT("   ·   ")+Tr(TEXT("Contracts"))+
                FString::Printf(TEXT("   %d / %d"),Sim->Completed,UnlockAt),13,StatusWarn,true));
            Add(Meter(float(Sim->Completed)/UnlockAt));
            continue;
        }
        if (!Active)
        {
            Add(LabText(Tr(TEXT("Partner5"))+TEXT("   ·   ")+Loc->Text(FString::Printf(TEXT("Group%d"),Number)),13,GoldGlow,true));
            Add(LabText(Loc->Text(FString::Printf(TEXT("Brief%d"),Number)),13,TextPrimary));
            Add(LabText(Tr(Forensic ? TEXT("SampleBrief") : TEXT("SynthesisIntro")),14,TextSecondary));
            if (!Forensic)
            {
                Add(SNew(SBox).HeightOverride(1)[Backdrop(BorderSubtle)]);
                for (int32 Metric : {1,2,3,4,6})
                {
                    const FString Target=PublicTarget(Obj,Metric);
                    if (Target==TEXT("—")) continue;
                    Add(SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[LabText(Tr(CriterionNames[Metric]),13,TextSecondary)]
                        +SHorizontalBox::Slot().AutoWidth()[LabText(Target,15,TextFormula,true,false)],8);
                }
            }
            Add(SNew(SBox).HeightOverride(1)[Backdrop(BorderSubtle)]);
        }
        else if (!Forensic)
        {
            FString Target=PublicTarget(Obj,1)+TEXT("   ·   ")+Tr(TEXT("Purity"))+TEXT(" ")+PublicTarget(Obj,2);
            for (int32 Metric : {3,4,6})
            {
                const auto GoalValue=PublicTarget(Obj,Metric);
                if (GoalValue!=TEXT("—")) Target+=TEXT("   ·   ")+(Metric==4 ? FString(TEXT("pH ")) : FString())+GoalValue;
            }
            Add(LabText(Target,14,TextFormula,true),8);
        }
        if (Collect) Add(LabText(Tr(TEXT("FilterHint")),12,TextSecondary));
        if (Mill || Distill) Add(LabText(Tr(Sim->EquipmentLabel(Device))+TEXT("   ·   ")+Tr(Missing ? TEXT("Locked") : TEXT("Owned")),13,Missing ? StatusWarn : StatusSafe));
        if (!Ready)
        {
            const TCHAR* Gear[]={TEXT("Coat"),TEXT("Gloves"),TEXT("Goggles"),TEXT("Boots"),TEXT("Respirator")};
            TArray<FString> MissingKit;
            int32 First=INDEX_NONE;
            for (int32 I=0;I<UE_ARRAY_COUNT(Gear);++I)
                if (!(Sim->Worn & (1<<I)))
                {
                    if (First==INDEX_NONE) First=I;
                    MissingKit.Add(Tr(Gear[I]));
                }
            Add(LabText(Tr(TEXT("GearWarning")),12,StatusWarn,true),6);
            Add(LabText(FString::Join(MissingKit,TEXT(", ")),12,TextSecondary),4);
            Add(Button(Tr(TEXT("RequiredGear")),[this,First]{
                if (Sim->Mode==ELabMode::ChaosSandbox) Sim->SetMode(ELabMode::Synthesis);
                ShowCategory(2,First);
            },false,TEXT("shield_check")));
        }
        else if (!IonTask) Add(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Icon(TEXT("shield_check"),20,StatusSafe)]
            +SHorizontalBox::Slot().FillWidth(1).Padding(8,0)[LabText(Tr(TEXT("KitReady")),13,StatusSafe,true)],8);
        Add(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[LabText(Tr(TEXT("Reward"))+TEXT("   ")+Prize,14,StatusWarn,true)]
            +SHorizontalBox::Slot().AutoWidth()[LabText(Best,13,TextSecondary,true,false)]);
        if (Reward==50) Add(LabText(Tr(TEXT("Grant")),12,TextSecondary));
        if (Active)
        {
            if (!IonTask && !Feedback.IsEmpty()) Add(LabText(Feedback,12,AccentPrimary));
            auto Outer=Body;
            Body=Panel;
            Assay();
            Body=Outer;
            if (IonTask) Add(IonPicker(),6);
            else if (Forensic)
                Add(SNew(SEditableTextBox).Style(ResponseFieldStyle()).Font(LabFont::Get("Regular",14))
                    .HintText(FText::FromString(Tr(TEXT("Guess")))).Text(FText::FromString(Guess))
                    .OnTextChanged_Lambda([this](const FText& Text){Guess=Text.ToString();})
                    .OnTextCommitted_Lambda([this](const FText& Text,ETextCommit::Type How){
                        if (How==ETextCommit::OnEnter) { Guess=Text.ToString(); SubmitSample(); }
                    }));
            Add(PrimaryButton(Tr(TEXT("Evaluate")),[this]{ SubmitSample(); },TEXT("list_checks")));
            Add(Button(Tr(TEXT("Tracker"))+TEXT("   ·   ")+Tr(Sim->Profile.bTrackerCollapsed ? TEXT("Expand") : TEXT("Collapse")),
                [this]{ Sim->Profile.bTrackerCollapsed=!Sim->Profile.bTrackerCollapsed; Sim->SaveProfile(); Refresh(); }));
            auto Cancel=Button(Tr(TEXT("Cancel")),[this]{ bConfirmCancel=true; Refresh(); });
            Add(Cancel);
#if WITH_EDITOR
            TaskActions.Add(Id,StaticCastSharedRef<SButton>(Cancel));
#endif
            continue;
        }
        if (PendingTask)
        {
            Add(Button(Tr(TEXT("ActiveTask"))+TEXT("   ·   ")+Loc->Text(Sim->ActiveContract),
                [this]{ bDispatch=Sim->IsDispatch(); Chapter=0; ChosenJob=Sim->ActiveContract; CareerFilter=0; Refresh(); }));
            continue;
        }
        auto Action=PrimaryButton(Tr(Missing ? Sim->EquipmentLabel(Device) : TEXT("Accept")),[this,Id,Missing,Forensic,Distill,Device]{
            if (Missing)
            {
                if (Sim->Mode==ELabMode::ChaosSandbox) Sim->SetMode(ELabMode::Synthesis);
                ShowCategory(1,int32(Device));
            }
            else StartJob(Id,Forensic,Distill);
        },Missing ? TEXT("shopping_bag") : TEXT("play"));
        Add(Action);
#if WITH_EDITOR
        TaskActions.Add(Id,StaticCastSharedRef<SButton>(Action));
#endif
    }
    if (VisibleIds.IsEmpty()) List->AddSlot()[EmptyState(Tr(TEXT("NoResults")))];
    if (!VisibleIds.Contains(*Expanded)) ChosenJob=*Expanded=VisibleIds.IsEmpty() ? FString() : VisibleIds[0];
    if (SelectedRow) List->ScrollDescendantIntoView(SelectedRow,false,EDescendantScrollDestination::Center);
}

void SLabMenuOverlay::SampleReport()
{
    const auto& RGB = Sim->LastReading;
    Label(Tr(TEXT("ContractDesk")) + FString::Printf(TEXT("      %02d:%02d"),
        int32(Sim->SolarHour),int32(Sim->SolarHour*60)%60));
    if (Sim->ResidueGrams > 0)
        Label(Tr(TEXT("WatchGlass")) + FString::Printf(TEXT("   %.4f g"),Sim->ResidueGrams));
    Label(Tr(TEXT("Colorimeter")) + FString::Printf(TEXT("    A    R %.4g    G %.4g    B %.4g"),RGB.R,RGB.G,RGB.B));
    Label(Tr(TEXT("Credits")) + FString::Printf(TEXT("    %d    ·    %s   %d / 3    −15"),
        Sim->Profile.Credits,*Tr(TEXT("Upkeep")),Sim->Profile.Jobs%3));
    Label(Tr(TEXT("Health")) + FString::Printf(TEXT("    %d / 100    ·    %s    %d"),
        Sim->Profile.Health,*Tr(TEXT("Outstanding")),Sim->Profile.Outstanding));
    Assay();
    TSharedPtr<SWrapBox> Clock;
    Body->AddSlot().AutoHeight()[SAssignNew(Clock,SWrapBox).UseAllottedSize(true)];
    for (const int32 Hour : {7,12,17,22})
        Clock->AddSlot().Padding(3)[Button(FString::Printf(TEXT("%02d:00"),Hour),
            [this,Hour]{ Sim->SolarHour=Hour; Refresh(); })];
    TSharedPtr<SHorizontalBox> Links;
    Body->AddSlot().AutoHeight().Padding(0,5)[SAssignNew(Links,SHorizontalBox)];
    Links->AddSlot().Padding(2)[PrimaryButton(Tr(TEXT("Career")),[this]{ Navigate(ELabPage::Career); })];
    Links->AddSlot().Padding(2)[Button(Tr(TEXT("Shop")),[this]{ ShowShop(true); })];
    Links->AddSlot().Padding(2)[Button(Tr(TEXT("Journal")),[this]{ Navigate(ELabPage::Journal); })];
}
