#include "LabMenuOverlay.h"
#include "LabChemistCharacter.h"
#include "LabVesselActor.h"
#include "LabLocalizationSubsystem.h"
#include "LabUiComponents.h"
#include "LabFont.h"
#include "LabTypography.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

using namespace LabShell;

TSharedRef<SWidget> SLabMenuOverlay::IonPicker()
{
    auto Field=SNew(SEditableTextBox).Style(ResponseFieldStyle()).Font(LabFont::Get("Regular",14))
        .HintText(FText::FromString(Tr(TEXT("IonHint")))).Text(FText::FromString(Guess))
        .OnTextChanged_Lambda([this](const FText& Value){ Guess=Value.ToString(); });
    auto Chips=SNew(SVerticalBox);
    TSharedPtr<SHorizontalBox> Line;
    int32 Column=0;
    for (const TCHAR* Symbol : {TEXT("H⁺"),TEXT("OH⁻"),TEXT("Na⁺"),TEXT("K⁺"),TEXT("Li⁺"),
        TEXT("Ag⁺"),TEXT("Ca²⁺"),TEXT("Sr²⁺"),TEXT("Ba²⁺"),TEXT("Cu²⁺"),TEXT("Fe³⁺"),
        TEXT("Ni²⁺"),TEXT("Co²⁺"),TEXT("Pb²⁺")})
    {
        const FString Ion(Symbol);
        if (Column++%(bDispatch ? 14 : 7)==0)
            Chips->AddSlot().AutoHeight()[SAssignNew(Line,SHorizontalBox)];
        auto Pick=StaticCastSharedRef<SButton>(Button(Ion,[this,Field,Ion]{
            TArray<FString> Values;
            Guess.ParseIntoArray(Values,TEXT(","),true);
            for (auto& Part:Values) Part.TrimStartAndEndInline();
            if (!Values.Remove(Ion) && Values.Num()<3) Values.Add(Ion);
            Guess=FString::Join(Values,TEXT(", "));
            Field->SetText(FText::FromString(Guess));
        }));
        Pick->SetContentPadding(FMargin(4,bDispatch ? 10 : 7));
        Pick->SetHAlign(HAlign_Center);
        Line->AddSlot().FillWidth(1).Padding(1.5f)[Pick];
    }
    return SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[Field]
        +SVerticalBox::Slot().AutoHeight()[Chips];
}

void SLabMenuOverlay::SubmitDispatch()
{
    if (!Sim->FinishDispatch(Guess)) Feedback=Tr(TEXT("IonHint"));
    else { Guess.Empty(); Feedback.Empty(); }
    Refresh();
}

void SLabMenuOverlay::DispatchView()
{
    const auto& P=Sim->Profile;
    const auto& D=Sim->Dispatch;
    auto Stats=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,0,0,18)[Stats];
    auto Metric=[Stats](const FString& Name,const FString& Value,FLinearColor Color,bool Hex=false){
        Stats->AddSlot().Padding(0,0,10,0)[Card(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,Hex ? 12 : 0,0)
            [Hex ? StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(36).HeightOverride(36)
                [SNew(SBorder).BorderImage(&KeycapBrush).BorderBackgroundColor(SurfaceInput).HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [LabText(Value.Left(2),13,GoldGlow,true,false)]]) : StaticCastSharedRef<SWidget>(SNullWidget::NullWidget)]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[LabText(Name,12,TextSecondary,true)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,4)[LabText(Value,17,Color,true)]])];
    };
    Metric(Tr(TEXT("LabRank")),FString::Printf(TEXT("%02d    ·    %d XP"),Sim->Rank(),P.RankXp),GoldGlow,true);
    Metric(Tr(TEXT("Streak")),FString::FromInt(P.DispatchStreak),StatusSafe);
    Metric(Tr(TEXT("BestScore")),FString::Printf(TEXT("%d / 100"),P.DispatchBest),AccentCyan);
    Body->AddSlot().AutoHeight().Padding(0,0,8,15)[Meter(float(P.RankXp%500)/500.f)];
    if (!Feedback.IsEmpty()) Label(Feedback);
    if (Sim->HasPendingContract() && !Sim->IsDispatch())
    {
        Body->AddSlot().AutoHeight()[Button(Tr(TEXT("ActiveTask"))+TEXT("   ·   ")+Loc->Text(Sim->ActiveContract),
            [this]{bDispatch=false; CareerFilter=Chapter=0; ChosenJob=Sim->ActiveContract; Refresh();})];
        return;
    }
    const TCHAR* Levels[]={TEXT("TierOne"),TEXT("TierTwo"),TEXT("TierThree")};
    if (Sim->IsDispatch() && (Sim->HasPendingContract() || D.Graded))
    {
        const FString Brief=TEXT("#")+D.CaseId+TEXT("    /    ")+Tr(Levels[D.Tier-1])+TEXT("    ·    ")+
            Tr(TEXT("Reagents"))+FString::Printf(TEXT("    %d / %d"),D.Used.Num(),D.Budget);
        Body->AddSlot().AutoHeight().Padding(0,0,0,12)[LabText(Brief,15,TextFormula,true)];
        if (D.Graded)
        {
            auto Result=SNew(SVerticalBox);
            Body->AddSlot().AutoHeight().Padding(0,0,0,12)[Card(Result)];
            Result->AddSlot().AutoHeight()[LabText(FString::Printf(TEXT("%d / 100    ·    "),D.Score)+
                Tr(D.Exact ? TEXT("Completed") : TEXT("Incorrect")),22,D.Exact ? StatusSafe : StatusDanger,true)];
            TArray<FString> Answers;
            D.Guess.ParseIntoArray(Answers,TEXT(","),true);
            auto Review=SNew(SHorizontalBox);
            Result->AddSlot().AutoHeight().Padding(0,12)[Review];
            for (int32 I=0;I<Answers.Num();++I)
            {
                const bool Correct=(D.Mask & (1<<I))!=0;
                const FString Raw=Answers[I].TrimStartAndEnd();
                const auto Symbol=LabTypography::Format(TCHAR_TO_UTF8(*Raw));
                Review->AddSlot().AutoWidth().Padding(0,0,8,0)[Badge(FString(UTF8_TO_TCHAR(Symbol.c_str()))+TEXT("   ·   ")+
                    Tr(Correct ? TEXT("Correct") : TEXT("Incorrect")),Correct ? StatusSafe : StatusDanger)];
            }
            Review->AddSlot().AutoWidth()[Badge(FString::Printf(TEXT("Σ   %d"),D.Expected),TextSecondary)];
            auto Row=[Result](FString Name,int32 Value,int32 Max){
                Result->AddSlot().AutoHeight().Padding(0,6)[SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[LabText(Name,14,TextSecondary)]
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Meter(float(Value)/Max)]
                    +SHorizontalBox::Slot().AutoWidth().Padding(18,0)[LabText(FString::Printf(TEXT("%02d / %d"),Value,Max),14,TextPrimary,true)]];
            };
            Row(Tr(TEXT("Accuracy")),D.Accuracy,70);
            Row(Tr(TEXT("Economy")),D.Economy,15);
            Row(Tr(TEXT("Safety")),D.Safety,15);
            Result->AddSlot().AutoHeight().Padding(0,14,0,0)[LabText(Tr(TEXT("Credits"))+
                FString::Printf(TEXT("   +%d    ·    +%d XP"),D.Credits,D.Xp),16,StatusWarn,true)];
            Body->AddSlot().AutoHeight()[PrimaryButton(Tr(TEXT("NewCase")),[this]{ Sim->Dispatch.Graded=false; Refresh(); })];
            return;
        }
        if (bConfirmCancel)
        {
            Body->AddSlot().AutoHeight()[Confirm(Tr(TEXT("ConfirmCancel")),Button(Tr(TEXT("Back")),[this]{Back();}),
                Button(Tr(TEXT("Cancel")),[this]{ Sim->CancelContract(); Guess.Reset(); bConfirmCancel=false; Refresh(); },
                    true,FString(),INDEX_NONE,EButtonRole::Destructive))];
            return;
        }
        Label(Tr(TEXT("DispatchHelp")));
        Body->AddSlot().AutoHeight().Padding(0,12)[IonPicker()];
        Body->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().Padding(3)[PrimaryButton(Tr(TEXT("Evaluate")),[this]{ SubmitDispatch(); })]
            +SHorizontalBox::Slot().Padding(3)[Button(TEXT("UV–Vis"),[this]{AnalysisTab=0; Navigate(ELabPage::Desk);})]
            +SHorizontalBox::Slot().Padding(3)[Button(Tr(TEXT("Cancel")),[this]{ bConfirmCancel=true; Refresh(); })]];
        return;
    }
    Label(Tr(TEXT("DispatchHelp")));
    auto Choices=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,18)[Choices];
    const TCHAR* Methods[]={TEXT("1    ·    pH"),TEXT("1–2    ·    UV–Vis"),TEXT("2–3    ·    UV–Vis")};
    for (int32 I=0;I<ULabSimSubsystem::LastDispatchTier;++I)
        Choices->AddSlot().Padding(0,0,8,0)[Card(SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,14)[LabText(Methods[I],14,TextFormula,true)]
            +SVerticalBox::Slot().AutoHeight()[Button(Tr(Levels[I]),[this,I]{ DispatchTier=I+1; Refresh(); },DispatchTier==I+1)],
            DispatchTier==I+1)];
    if (Sim->Worn!=Sim->FullKit)
    {
        Body->AddSlot().AutoHeight()[PrimaryButton(Tr(TEXT("RequiredGear")),[this]{ Sim->SetMode(ELabMode::Forensic); ShowProtection(); })];
        return;
    }
    Body->AddSlot().AutoHeight()[PrimaryButton(Tr(TEXT("NewCase")),[this]{
        auto* V=Cast<ALabVesselActor>(Chemist->GetLookedAtActor());
        if (!V || !V->IsContractVessel()) V=Chemist->NearestVessel(Chemist->GetActorLocation(),true);
        if (V && Sim->StartDispatch(V->VesselId,FMath::RandRange(100000,999999999),DispatchTier))
        {
            V->ActiveIndicatorId=0;
            Guess.Reset();
            Feedback=Loc->Text(V->VesselName)+FString::Printf(TEXT("   #%d"),V->VesselId);
            if (bLobby) { Enter(); return; }
        }
        else Feedback=Tr(TEXT("Unavailable"));
        Refresh();
    },TEXT("play"))];
}
