#include "LabMenuOverlay.h"
#include "LabChemistCharacter.h"
#include "LabDirectToolActor.h"
#include "LabLocalizationSubsystem.h"
#include "LabUiComponents.h"
#include "EngineUtils.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Serialization/JsonSerializer.h"

using namespace LabShell;

void SLabMenuOverlay::Cabinet()
{
    auto Tabs=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,0,0,12)[Tabs];
    const TCHAR* Categories[]={TEXT("All"),TEXT("ClearBottle"),TEXT("AmberBottle"),TEXT("PowderJar"),TEXT("Minerals")};
    for (int32 I=0;I<5;++I)
    {
        const bool Active=CabinetType==I;
        const float RelativeWidth=I==0 ? .7f : I==4 ? 1.25f : 1.f;
        Tabs->AddSlot().FillWidth(RelativeWidth).Padding(3,0)
        [SNew(SLabRailButton).ButtonStyle(ActionStyle(Active)).ContentPadding(FMargin(8,9))
            .Cursor(EMouseCursor::Hand).OnClicked_Lambda([this,I]{ PressSound(); CabinetType=I; Refresh(); return FReply::Handled(); })
            [SNew(SBox).HeightOverride(22)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                .StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center)
                [LabText(Tr(Categories[I]),13,Active ? OnAccent : TextSecondary,Active,false)]]]];
    }
    Label(Tr(TEXT("TrayHelp")));
    if (!CabinetNotice.IsEmpty()) Label(CabinetNotice);
    Body->AddSlot().AutoHeight().Padding(0,8,0,14)[SearchField(TEXT("KSCN   ·   FeCl₃   ·   C₆H₁₄"),CabinetQuery,
        [this](FString Value){CabinetQuery=Value; FillCabinet();})];
    Body->AddSlot().AutoHeight()[SAssignNew(CabinetRows,SWrapBox).UseAllottedSize(true)];
    FillCabinet();
}

void SLabMenuOverlay::FillCabinet()
{
    if (!CabinetRows || !Sim.IsValid() || !Chemist.IsValid()) return;
    CabinetRows->ClearChildren();
    static const FSlateRoundedBoxBrush Marker(FLinearColor::White,1.5f);
    TArray<TSharedPtr<FJsonValue>> CatalogRows;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Sim->SupplyCatalog()),CatalogRows)) return;
    TArray<ALabDirectToolActor*> Slots;
    for (TActorIterator<ALabDirectToolActor> It(Chemist->GetWorld());It;++It)
        if (!It->SlotType.IsEmpty()) Slots.Add(*It);
    const TCHAR* Types[]={TEXT(""),TEXT("clear"),TEXT("amber"),TEXT("powder")};
    const FString Key=SearchKey(CabinetQuery);
    int32 Count=0;
    for (const auto& Value : CatalogRows)
    {
        const auto Row=Value->AsObject();
        const FString Id=Row->GetStringField(TEXT("id"));
        const FString Type=Row->GetStringField(TEXT("container"));
        if (CabinetType==4 ? !Sim->IsNatural(Id) : (CabinetType && Type!=Types[CabinetType])) continue;
        bool Supported=false,Loaded=false;
        TWeakObjectPtr<ALabDirectToolActor> Slot;
        for (auto* Candidate : Slots)
        {
            if (Candidate->SlotType!=Type || !Candidate->CabinetLabels.Contains(Id)) continue;
            Supported=true;
            Loaded |= Candidate->Chemical==Id;
            if (Candidate->GetAttachParentActor()) continue;
            if (!Slot.IsValid() || Candidate->Chemical==Id || Candidate->LastRestockTime<Slot->LastRestockTime)
                Slot=Candidate;
            if (Candidate->Chemical==Id) break;
        }
        if (!Supported) continue;
        FString LabelText=Row->GetStringField(TEXT("formula"));
        for (auto& Ch : LabelText) if (Ch>='0' && Ch<='9') Ch=TCHAR(0x2080+Ch-'0');
        if (Sim->IsNatural(Id)) LabelText=Loc->Text(TEXT("Supply.")+Id)+TEXT("  ·  ")+LabelText;
        if (Id==TEXT("fructose")) LabelText+=TEXT("  ·  ")+Tr(TEXT("Fructose"));
        const double Molar=Row->GetNumberField(TEXT("molar"));
        if (Molar>0) LabelText+=FString::Printf(TEXT("   %.3g\u00A0M"),Molar);
        if (!Key.IsEmpty() && !SearchKey(Id).Contains(Key) && !SearchKey(LabelText).Contains(Key)) continue;
        const bool Locked=Sim->Available(Id)==0;
        const FString Caption=LabelText+(Locked ? TEXT("   ·   ")+Tr(TEXT("Shop")) : FString());
        auto Select=[this,Id,LabelText,Slot]{
            if (Sim->Available(Id)==0)
            {
                const FString Pack=ULabSimSubsystem::StockKey(Id);
                const int32 I=Sim->Supplies().IndexOfByPredicate([&](const auto& Item){return Pack==Item.Chemical;});
                ShowCategory(Sim->IsNatural(Id) ? 5 : 0,FMath::Max(0,I));
                return;
            }
            if (Slot.IsValid() && Slot->Restock(Id,LabelText))
            {
                CabinetNotice=Tr(TEXT("SupplyCabinet"))+TEXT("   ·   ")+LabelText;
                Chemist->Status(CabinetNotice);
                Enter();
            }
            else { CabinetNotice=Tr(TEXT("TrayBusy")); Refresh(); }
        };
        if (CabinetType==4)
        {
            auto ArtName=TEXT("Product_")+Id.Replace(TEXT("-"),TEXT("_"));
            const FString Name=Loc->Text(TEXT("Supply.")+Id);
            const FString Info=LabelText.RightChop(Name.Len()+5);
            CabinetRows->AddSlot().Padding(3)[SNew(SBox).WidthOverride(249).HeightOverride(87)
                [SNew(SButton).ButtonStyle(ActionStyle(false)).Cursor(EMouseCursor::Hand)
                    .ContentPadding(0).OnClicked_Lambda([this,Select]{ PressSound(); Select(); return FReply::Handled(); })
                [SNew(SBorder).BorderImage(&Tile).Padding(0)
                    .BorderBackgroundColor(Loaded ? SurfaceActive : FLinearColor::Transparent)
                [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().Padding(3,10,0,10)[SNew(SBox).WidthOverride(3)
                    [SNew(SBorder).BorderImage(&Marker).Padding(0)
                        .BorderBackgroundColor(Loaded ? AccentCyan : FLinearColor::Transparent)]]
                +SHorizontalBox::Slot().AutoWidth().Padding(5,0).VAlign(VAlign_Center)[Art(ArtName,69)]
                        +SHorizontalBox::Slot().Padding(9,0,0,0).VAlign(VAlign_Center)
                        [SNew(SVerticalBox)
                            +SVerticalBox::Slot().AutoHeight()[LabText(Name,13,TextPrimary,true)]
                            +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)
                            [LabText(Locked ? Tr(TEXT("Shop")) : Info,12,
                                Locked ? GoldGlow : AccentCyan,true)]]]]]];
        }
        else
        {
            // Keep the formula and concentration readable even when the translated
            // store name is long. Only unavailable supplies open the shop.
            auto Line=SNew(SHorizontalBox);
            Line->AddSlot().AutoWidth().Padding(3,8,0,8)
                [SNew(SBox).WidthOverride(3)[SNew(SBorder).BorderImage(&Marker).Padding(0)
                    .BorderBackgroundColor(Loaded ? AccentCyan : FLinearColor::Transparent)]];
            Line->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(10,9)
                [SNew(SBox).HeightOverride(22)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                    .StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)
                    [LabText(LabelText,13,Loaded ? OnAccent : TextPrimary,Loaded,false)]]];
            if (Locked) Line->AddSlot().AutoWidth().Padding(0,0,12,0).VAlign(VAlign_Center)
                [Icon(TEXT("shopping_bag"),17,GoldGlow)];
            auto Entry=SNew(SLabRailButton).ButtonStyle(ActionStyle(Loaded)).ContentPadding(0)
                .HAlign(HAlign_Fill).Cursor(EMouseCursor::Hand).AccessibleText(FText::FromString(Caption))
                .ToolTipText(FText::FromString(Caption))
                .OnClicked_Lambda([this,Select]{ PressSound(); Select(); return FReply::Handled(); })[Line];
            Entry->SetMotionSource(Sim);
            CabinetRows->AddSlot().Padding(3)[SNew(SBox).WidthOverride(242)[Entry]];
        }
        ++Count;
    }
    if (!Count) CabinetRows->AddSlot()[EmptyState(Tr(TEXT("NoResults")))];
}
