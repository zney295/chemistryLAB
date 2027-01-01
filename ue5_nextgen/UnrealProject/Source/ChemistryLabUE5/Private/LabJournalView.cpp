#include "LabMenuOverlay.h"
#include "LabSimSubsystem.h"
#include "LabLocalizationSubsystem.h"
#include "LabUiComponents.h"
#include "LabEquationFormatter.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"

using namespace LabShell;

namespace
{
const TCHAR* const BookGroups[]={TEXT("All"),TEXT("Precipitate"),TEXT("AcidBase"),TEXT("GasGroup"),TEXT("Redox"),TEXT("Other")};
const TCHAR* const AwardGroups[]={TEXT("All"),TEXT("FirstSteps"),TEXT("Reactions"),TEXT("Equipment"),TEXT("Career"),TEXT("Safety"),TEXT("Challenge")};
const TCHAR* const AwardIcons[]={TEXT("award"),TEXT("graduation_cap"),TEXT("flask_conical"),TEXT("microscope"),TEXT("briefcase_business"),TEXT("shield_check"),TEXT("award")};

FString EquationText(const FString& Raw)
{
    const auto Eq=ULabEquationFormatter::Format(Raw,FText::GetEmpty(),FText::GetEmpty());
    return (Eq.Left+Eq.Arrow+Eq.Right).Replace(TEXT("<phase>"),TEXT("")).Replace(TEXT("</>"),TEXT("")).Replace(TEXT("</phase>"),TEXT(""));
}

int32 AwardGroup(const FString& Key,bool Contract)
{
    if (Key==TEXT("Journal:1") || Key==TEXT("Journal:3") || Key==TEXT("Safe:1")) return 1;
    if (Key==TEXT("Rainbow") || Key==TEXT("Precision")) return 3;
    if (Key==TEXT("Respirator") || Key.StartsWith(TEXT("Safe:"))) return 5;
    if (Key.StartsWith(TEXT("Purity:")) || Key.StartsWith(TEXT("Play:")) || Key==TEXT("Journal:15")) return 6;
    if (Contract || Key.StartsWith(TEXT("Forensic:")) || Key.StartsWith(TEXT("Synthesis:"))) return 4;
    return 2;
}
}

void SLabMenuOverlay::NotebookRail(TSharedRef<SVerticalBox> Rail)
{
    const bool Awards=CurrentPage==ELabPage::Achievements;
    Rail->AddSlot().AutoHeight().Padding(12,18)[SNew(SBox).HeightOverride(1)[Backdrop(BorderSubtle)]];
    const int32 Count=Awards ? UE_ARRAY_COUNT(AwardGroups) : UE_ARRAY_COUNT(BookGroups);
    for (int32 I=0;I<Count;++I)
        Rail->AddSlot().AutoHeight().Padding(0,3)
            [Button(Tr(Awards ? AwardGroups[I] : BookGroups[I]),[this,Awards,I]{
                (Awards ? AwardFilter : ReactionFilter)=I;
                Refresh();
            },I==(Awards ? AwardFilter : ReactionFilter),Awards ? AwardIcons[I] : TEXT(""),INDEX_NONE,EButtonRole::Tab)];
}

void SLabMenuOverlay::Notebook()
{
    if (CurrentPage==ELabPage::Achievements) { Achievements(); return; }
    const auto& Entries=Sim->Profile.Journal;
    if (Entries.IsEmpty())
    {
        Body->AddSlot().AutoHeight().Padding(0,24,0,18).HAlign(HAlign_Center)[Art(TEXT("Product_Flask"),210)];
        Label(Tr(TEXT("Guide")));
        Body->AddSlot().AutoHeight().Padding(0,8)[PrimaryButton(Tr(TEXT("Tutorial")),[this]{ Navigate(ELabPage::Tutorial); },TEXT("graduation_cap"))];
        return;
    }
    Body->AddSlot().AutoHeight().Padding(0,0,0,16)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1)[SearchField(Tr(TEXT("Search")),JournalQuery,[this](FString Value){
            JournalQuery=MoveTemp(Value);
            JournalRows();
        })]
        +SHorizontalBox::Slot().AutoWidth().Padding(8,0)[Button(Tr(TEXT("Favorites")),[this]{ bFavorites=!bFavorites; Refresh(); },bFavorites,TEXT("book_open"))]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [LabText(Tr(TEXT("Reactions"))+TEXT("   ")+FString::FromInt(Entries.Num()),13,TextSecondary,true,false)]];
    Body->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(bCompact ? 514 : 660)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,14,0)[SAssignNew(JournalList,SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7))]
        +SHorizontalBox::Slot().FillWidth(1.08f)[LightCard(SNew(SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7))
            +SScrollBox::Slot().Padding(0,0,6,0)[SAssignNew(ObservationPanel,SVerticalBox)],FMargin(24,20),false)]]];
    JournalRows();
}

void SLabMenuOverlay::JournalRows()
{
    JournalList->ClearChildren();
    const FString Query=SearchKey(JournalQuery);
    const auto& Entries=Sim->Profile.Journal;
    FString First;
    bool Selected=false;
    for (int32 I=Entries.Num()-1;I>=0;--I)
    {
        const FString Raw=Entries[I];
        const bool Fav=Sim->Profile.Favorites.Contains(Raw);
        if (bFavorites && !Fav) continue;
        const int32 Flags=Sim->ReactionGroups(Raw);
        if (ReactionFilter && !(Flags & (1<<(ReactionFilter-1)))) continue;
        const auto Formula=EquationText(Raw);
        if (!Query.IsEmpty() && !SearchKey(Raw).Contains(Query) && !SearchKey(Formula).Contains(Query)) continue;
        if (First.IsEmpty()) First=Raw;
        Selected |= SelectedReaction==Raw;
        auto Line=SNew(SHorizontalBox);
        Line->AddSlot().AutoWidth().Padding(0,0,12,0).VAlign(VAlign_Center)
            [LabText(FString::Printf(TEXT("%02d"),I+1),12,AccentPrimary,true)];
        Line->AddSlot().FillWidth(1).VAlign(VAlign_Center)[LabText(Formula,14,TextFormula,true)];
        if (Fav) Line->AddSlot().AutoWidth().Padding(10,0).VAlign(VAlign_Center)[Icon(TEXT("book_open"),18,StatusWarn)];
        auto Entry=SNew(SLabProductCard).ButtonStyle(ActionStyle(false)).ContentPadding(0).HAlign(HAlign_Fill)
                .OnClicked_Lambda([this,Raw]{ PressSound(); SelectedReaction=Raw; Observation(); return FReply::Handled(); })
                [SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor_Lambda([this,Raw]{return SelectedReaction==Raw ? BorderFocus : BorderSubtle.CopyWithNewOpacity(.5f);})
                    .Padding(2)[SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor_Lambda([this,Raw]{return SelectedReaction==Raw ? SurfaceActiveAlt : SurfaceBase;}).Padding(16,16)[Line]]];
        Entry->SetMotionSource(Sim);
        JournalList->AddSlot().Padding(0,0,8,8)[Entry];
    }
    if (!Selected) SelectedReaction=First;
    if (First.IsEmpty()) JournalList->AddSlot()[EmptyState(Tr(TEXT("NoResults")))];
    Observation();
}

void SLabMenuOverlay::Observation()
{
    ObservationPanel->ClearChildren();
    if (SelectedReaction.IsEmpty()) return;
    // Light ivory notebook observation page matching Figma 10.
    auto Add=[this](TSharedRef<SWidget> Widget){ ObservationPanel->AddSlot().AutoHeight().Padding(0,0,0,14)[Widget]; };
    const auto Flags=Sim->ReactionGroups(SelectedReaction);
    TArray<FString> Names;
    for (int32 I=1;I<UE_ARRAY_COUNT(BookGroups);++I)
        if (Flags & (1<<(I-1))) Names.Add(Tr(BookGroups[I]));
    Add(SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[LabText(FString::Join(Names,TEXT("   ·   ")),12,PaperIndex,true)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("book_marked"),18,AccentPrimary)]);
    Add(LabText(EquationText(SelectedReaction),21,InkDark,true));
    Add(SNew(SBox).HeightOverride(1)[Backdrop(PaperRule)]);
    if (const auto* Data=Sim->Profile.Observations.Find(SelectedReaction))
    {
        Add(LabText(Tr(TEXT("Latest"))+TEXT("   ·   ")+Tr(TEXT("Observations"))+TEXT("  ")+FString::FromInt(Data->Count),12,GraphMuted,true));
        FString Reading=FString::Printf(TEXT("%.2f\u00A0°C"),Data->Temperature);
        if (Data->bLiquid) Reading+=FString::Printf(TEXT("    ·    pH %.3f"),Data->Ph);
        Add(LabText(Reading,18,InkDark,true));
        if (Data->bLiquid)
        {
            TSharedPtr<SBox> Marker;
            ObservationPanel->AddSlot().AutoHeight().Padding(0,0,0,14).HAlign(HAlign_Left)[PhScale(Marker)];
            SetPh(Marker,Data->Ph);
        }
        Add(SNew(SBox).HeightOverride(1)[Backdrop(PaperRule)]);
        auto SwatchRow=[&](const TCHAR* Key,FLinearColor Color,bool Present,FString Value){
            auto Row=SNew(SHorizontalBox);
            Row->AddSlot().AutoWidth().Padding(0,0,14,0)[SNew(SBox).WidthOverride(44).HeightOverride(32)
                [SNew(SBorder).BorderImage(&Tile).Padding(3).BorderBackgroundColor(PaperRule)
                    [Backdrop(Present ? Color : SurfaceInput)]]];
            Row->AddSlot().FillWidth(1).VAlign(VAlign_Center)[LabText(Tr(Key),13,InkDark)];
            Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[LabText(Value,13,GraphCurve,true,false)];
            Add(Row);
        };
        SwatchRow(TEXT("Liquid"),Data->Liquid,Data->bLiquid,Data->bLiquid ? TEXT("#")+Data->Liquid.ToFColorSRGB().ToHex().Left(6) : TEXT("—"));
        SwatchRow(TEXT("Precipitate"),Data->Solid,Data->HeightMm>0,FString::Printf(TEXT("%.3g\u00A0mm"),Data->HeightMm));
        SwatchRow(TEXT("Gas"),Data->Gas,Data->PlumeOpacity>0,
            Data->BubbleHz<=0 && Data->PlumeOpacity<=0 ? Tr(TEXT("NoGas")) : FString::Printf(TEXT("%.3g\u00A0Hz"),Data->BubbleHz));
    }
    else Add(SNew(SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceInput).Padding(14,18)[LabText(Tr(TEXT("Unrecorded")),13,GraphMuted)]);
    const bool Fav=Sim->Profile.Favorites.Contains(SelectedReaction);
    auto FavBtn=SNew(SLabRailButton).ButtonStyle(ActionStyle(false)).ContentPadding(FMargin(16,10))
        .Cursor(EMouseCursor::Hand).OnClicked_Lambda([this]{
            PressSound();
            if (!Sim->ToggleFavorite(SelectedReaction)) { Refresh(); return FReply::Handled(); }
            const float Offset=JournalList->GetScrollOffset();
            JournalRows();
            JournalList->SetScrollOffset(Offset);
            return FReply::Handled();
        })
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Icon(TEXT("book_marked"),18,Fav ? GoldGlow : AccentCyan)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[LabText(Tr(Fav ? TEXT("FavoriteDrop") : TEXT("FavoriteAdd")),13,TextPrimary,true,false)]];
    FavBtn->SetMotionSource(Sim);
    Add(FavBtn);
}

void SLabMenuOverlay::Achievements()
{
    const auto All=Sim->Milestones();
    int32 Earned=0;
    for (const auto& Id : All) if (Sim->Profile.Achievements.Contains(Id)) ++Earned;
    const float Fraction=All.IsEmpty() ? 0.f : float(Earned)/All.Num();
    Body->AddSlot().AutoHeight().Padding(0,0,0,16)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth()[LabText(FString::Printf(TEXT("%d / %d"),Earned,All.Num()),18,TextPrimary,true,false)]
        +SHorizontalBox::Slot().FillWidth(1).Padding(18,0).VAlign(VAlign_Center)[Meter(Fraction)]
        +SHorizontalBox::Slot().AutoWidth()[LabText(FString::Printf(TEXT("%.1f%%"),Fraction*100),17,AccentPrimary,true,false)]];
    auto Grid=SNew(SUniformGridPanel).SlotPadding(FMargin(5)).MinDesiredSlotHeight(bCompact ? 160.f : 155.f);
    Body->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(bCompact ? 512 : 662)[SNew(SScrollBox).Style(GlassScrollBoxStyle()).ScrollBarStyle(ScrollStyle()).ScrollBarThickness(FVector2D(7,7))+SScrollBox::Slot().Padding(0,0,6,0)[Grid]]];
    int32 Index=0;
    for (const auto& Id : All)
    {
        const bool Contract=Sim->IsCatalogContract(Id);
        const int32 Group=AwardGroup(Id,Contract);
        if (AwardFilter && AwardFilter!=Group) continue;
        const bool Open=Sim->Profile.Achievements.Contains(Id);
        const auto Progress=Sim->MilestoneProgress(Id);
        auto Content=SNew(SVerticalBox);
        const int32 Cols=AwardFilter || bCompact ? 2 : 3;
        Grid->AddSlot(Index%Cols,Index/Cols)[Card(Content,false,FMargin(14,13))];
        ++Index;
        const auto Color=Open ? StatusSafe : TextSecondary;
        Content->AddSlot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Icon(AwardIcons[Group],23,Open ? AccentPrimary : TextSecondary)]
            +SHorizontalBox::Slot().FillWidth(1).Padding(8,0).VAlign(VAlign_Center)
                [LabText(Tr(Open ? TEXT("Unlocked") : TEXT("Locked")),11,Color,true)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(Open ? TEXT("check") : TEXT("lock_keyhole"),16,Color)]];
        const bool Rainbow=Id==TEXT("Rainbow");
        const FString Title=Rainbow ? Tr(TEXT("Rainbow")) : Sim->MilestoneLabel(Id);
        // The second part is a scientific condition, often a value range.
        // Keep it together on its own line instead of splitting at an en dash.
        FString Name,Condition;
        if (Title.Split(TEXT("   ·   "),&Name,&Condition))
        {
            Content->AddSlot().AutoHeight().Padding(0,6,0,2)[LabText(Name,14,TextPrimary,true)];
            Content->AddSlot().AutoHeight().Padding(0,0,0,5)[LabText(Condition,12,TextFormula,true)];
        }
        else Content->AddSlot().AutoHeight().Padding(0,8,0,6)[LabText(Title,14,TextPrimary,true)];
        FString Hint;
        if (Rainbow) Hint=Tr(TEXT("Flames"));
        else if (Id==TEXT("Respirator")) Hint=Tr(TEXT("HintKit"));
        else if (Id==TEXT("Sodium") || Id==TEXT("Potassium")) Hint=Tr(TEXT("HintMetal"));
        else if (Id.StartsWith(TEXT("Safe:"))) Hint=Tr(TEXT("HintSafe"));
        else if (Id.StartsWith(TEXT("Purity:"))) Hint=Tr(TEXT("HintPurity"));
        else if (Id.StartsWith(TEXT("Journal:"))) Hint=Tr(TEXT("HintJournal"));
        else if (Id.Contains(TEXT(":"))) Hint=Tr(TEXT("HintJobs"));
        else if (Contract) Hint=Tr(TEXT("CompleteJob"));
        else Hint=Loc->Text(TEXT("Hint")+Id);
        Content->AddSlot().FillHeight(1).Padding(0,0,0,8)[LabText(Hint,12,TextSecondary)];
        if (Progress.Value)
            Content->AddSlot().AutoHeight()[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,12,0).VAlign(VAlign_Center)
                    [Meter(float(Progress.Key)/Progress.Value,Open ? StatusSafe : AccentPrimary)]
                +SHorizontalBox::Slot().AutoWidth()[LabText(FString::Printf(TEXT("%d / %d"),Progress.Key,Progress.Value),11,Color,true,false)]];
    }
}
