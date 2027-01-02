#include "LabHudOverlay.h"
#include "LabNotificationOverlay.h"
#include "Styling/CoreStyle.h"
#include "LabFont.h"
#include "LabPalette.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Engine/Texture2D.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "LabUiComponents.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "LabChemistCharacter.h"
#include "LabDirectToolActor.h"
#include "LabGasCollectorActor.h"
#include "EngineUtils.h"
#include "LabEquationFormatter.h"
#include "LabStationActor.h"
#include "LabLocalizationSubsystem.h"
#include "Serialization/JsonSerializer.h"
#include "LabVesselActor.h"

using namespace LabPalette;

namespace
{
TSharedRef<SBorder> Panel(TSharedRef<SWidget> Content,bool AccentBar=false)
{
    static const FSlateRoundedBoxBrush Fill(SurfaceHud,11.f,BorderHud,1.f);
    static const FSlateRoundedBoxBrush Stripe(AccentCyan,1.5f);
    if (!AccentBar) return SNew(SBorder).BorderImage(&Fill).Padding(12,8)[Content];
    return SNew(SBorder).BorderImage(&Fill).Padding(0)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(4,9,0,9)
            [SNew(SBox).WidthOverride(3)[SNew(SBorder).Padding(0).BorderImage(&Stripe)]]
            +SHorizontalBox::Slot().FillWidth(1).Padding(9,8,12,8)[Content]];
}

bool UpdateLine(const TSharedPtr<STextBlock>& Line, const FString& Value)
{
    const bool Changed=Line->GetText().ToString()!=Value;
    if (Changed) Line->SetText(FText::FromString(Value));
    Line->SetVisibility(Value.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible);
    return Changed;
}
}

EVisibility SLabHudOverlay::HudVisibility() const
{
    const auto* Pawn = Controller.IsValid() ? Cast<ALabChemistCharacter>(Controller->GetPawn()) : nullptr;
    return IsValid(Pawn) && !Pawn->MenuOpen() && Sim.IsValid() && Loc.IsValid()
        ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

void SLabHudOverlay::Construct(const FArguments& Args)
{
    Controller = Args._Owner;
    if (!Controller.IsValid() || !Controller->GetGameInstance()) return;
    auto* Game = Controller->GetGameInstance();
    Sim = Game->GetSubsystem<ULabSimSubsystem>();
    Loc = Game->GetSubsystem<ULabLocalizationSubsystem>();
    SetVisibility(TAttribute<EVisibility>::CreateSP(this,&SLabHudOverlay::HudVisibility));
    auto Line = [](TSharedPtr<STextBlock>& Out,int Size,bool Bold = false)
    {
        return SAssignNew(Out,STextBlock).Font(LabFont::Get(Bold ? "Bold" : "Regular",Size))
            .ColorAndOpacity(TextPrimary).AutoWrapText(true);
    };
    static const FSlateRoundedBoxBrush Pill(FLinearColor::White);
    auto Reticle=SNew(SBorder).BorderImage(&Pill).Padding(0);
    Ticks.Add(Reticle);
    auto Chips=SNew(SHorizontalBox);
    auto Chip=[&](TSharedPtr<STextBlock>& Out,const FString& Icon,FLinearColor Tint){
        const FString Path=TEXT("/Game/Art/Catalog/Icon_")+Icon+TEXT(".Icon_")+Icon;
        auto Resource=FDeferredCleanupSlateBrush::CreateBrush(LoadObject<UTexture2D>(nullptr,*Path),FVector2f(18,18));
        StatusIcons.Add(Resource);
        auto Text=Line(Out,12,true);
        Text->SetAutoWrapText(false);
        auto Badge=SNew(SBorder).BorderImage(&Pill).BorderBackgroundColor(SurfaceElevated).Padding(12,8)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)
                [SNew(SImage).Image(FDeferredCleanupSlateBrush::TrySlateBrush(Resource)).ColorAndOpacity(Tint)]
                +SHorizontalBox::Slot().AutoWidth()[Text]];
        Chips->AddSlot().AutoWidth().Padding(4,0)[Badge];
        return Badge;
    };
    Chip(Protection,TEXT("shield_check"),AccentPrimary);
    Chip(Health,TEXT("list_checks"),StatusSafe);
    Chip(Hood,TEXT("beaker"),TextSecondary);
    CreditChip=Chip(Credits,TEXT("coins"),StatusWarn);
    CreditChip->SetVisibility(EVisibility::Collapsed);
    auto Risks = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4,4));
    for (int I=0; I<5; ++I)
    {
        TSharedPtr<STextBlock> Risk;
        auto Badge = SNew(SBorder).BorderImage(&Pill).BorderBackgroundColor(I==2 || I==3 ? StatusWarn : StatusDanger)
            .Padding(FMargin(7,2))[Line(Risk,10,true)];
        Risk->SetColorAndOpacity(FLinearColor::White);
        Risks->AddSlot()[Badge];
        RiskLabels.Add(Risk);
        Badges.Add(Badge);
    }
    Telemetry = Panel(SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[Line(Title,13,true)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,4)[Line(Reading,12)]
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
        [SAssignNew(PhTrack,SBox)[LabShell::PhScale(PhMarker)]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)[Risks]
        +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[Line(Inspector,12)]
        +SVerticalBox::Slot().AutoHeight()[SNew(SBox).MaxDesiredHeight(218)
            [SAssignNew(SpeciesScroll,SScrollBox).Style(LabShell::GlassScrollBoxStyle()).ScrollBarStyle(LabShell::ScrollStyle()).ScrollBarThickness(FVector2D(7,7)).Clipping(EWidgetClipping::ClipToBounds)
                +SScrollBox::Slot()[SAssignNew(SpeciesRows,SVerticalBox)]]]
        +SVerticalBox::Slot().AutoHeight()[SAssignNew(LivePlot,SBox).HeightOverride(162).Visibility(EVisibility::Collapsed)],true);
    auto Footer = SNew(SVerticalBox);
    auto Notice=[&](TSharedPtr<STextBlock>& Out,int Size,bool Bold)
    {
        auto Label=Line(Out,Size,Bold);
        Label->SetAutoWrapText(false);
        Label->SetWrapTextAt(560.f);
        Label->SetJustification(ETextJustify::Center);
        return SNew(SBox).MinDesiredWidth(320).MaxDesiredWidth(640)
            .Visibility(EVisibility::Collapsed)
            [Panel(Label)];
    };
    EquationCard=Notice(Equation,15,true);
    StatusCard=Notice(Status,12,true);
    Equation->SetColorAndOpacity(TextFormula);
    auto Callout = SNew(SVerticalBox);
    Callout->AddSlot().AutoHeight().HAlign(HAlign_Center)
    [
        Panel(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBorder).BorderImage(&Pill).BorderBackgroundColor(AccentPrimary).Padding(11,4)
                [Line(ActionKey,14,true)]]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10,0,0,0)[Line(ActionName,14,true)])
    ];
    ActionKey->SetAutoWrapText(false);
    ActionName->SetAutoWrapText(false);
    ActionKey->SetColorAndOpacity(FLinearColor::White);
    PrimaryAction=Callout;
    PrimaryAction->SetVisibility(EVisibility::Collapsed);
    // Keep the scale boxes laid out even as their labels disappear. Collapsing
    // a scale box in Tick leaves its first text prepass with zero allotted size.
    ToolCard=Panel(Line(ToolLabel,12,true));
    ToolCard->SetVisibility(EVisibility::Collapsed);
    Footer->AddSlot().AutoHeight().Padding(0,0,0,5)
    [
        SNew(SBox).HeightOverride(40)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFitX).StretchDirection(EStretchDirection::DownOnly)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)[ToolCard.ToSharedRef()]]
    ];
    auto Actions=SNew(SHorizontalBox).Visibility_Lambda([this]{
        return (!Sim.IsValid() || Sim->Profile.bShowKeyHints) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
    });
    ActionRow=Actions;
    Footer->AddSlot().AutoHeight()
    [
        SNew(SBox).HeightOverride(48)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFitX).StretchDirection(EStretchDirection::DownOnly)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)[Actions]]
    ];
    Actions->AddSlot().AutoWidth().VAlign(VAlign_Center)[Callout];
    auto Secondary=Panel(Line(PromptText,12));
    SecondaryAction=Secondary;
    SecondaryAction->SetVisibility(EVisibility::Collapsed);
    Actions->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,0,0)[Secondary];
    ToolLabel->SetAutoWrapText(false);
    PromptText->SetAutoWrapText(false);
    Tracker=SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[Line(TrackTitle,12,true)]
        +SVerticalBox::Slot().AutoHeight()[Line(TrackGoal,11)]
        +SVerticalBox::Slot().AutoHeight()[Line(TrackKit,11,true)];
    TrackTitle->SetColorAndOpacity(AccentPrimary);
    auto TrackPanel=Panel(Tracker.ToSharedRef());
    TrackPanel->SetVisibility(TAttribute<EVisibility>::CreateLambda([this]{
        return TrackedId.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
    }));
    auto PadMargin=[this](bool Top=true){
        const float M=Sim.IsValid() ? Sim->Profile.SafeMargin : .05f;
        const float X=FMath::Lerp(14.f,56.f,M/.08f);
        const float Y=FMath::Lerp(10.f,42.f,M/.08f);
        return FMargin(X,Top ? Y : 0.f,X,Top ? 0.f : Y);
    };
    ChildSlot
    [
        SNew(SOverlay)
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [ SNew(SBox).WidthOverride(5).HeightOverride(5)
            .Visibility_Lambda([this]{ return (!Sim.IsValid() || Sim->Profile.bShowCrosshair) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            [SNew(SBorder).BorderImage(&Pill).BorderBackgroundColor(FLinearColor::White).Padding(1)[Reticle]] ]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0,62,0,0)
        [SNew(SBox).MaxDesiredWidth(500).Visibility_Lambda([this]{
            return Objective->GetText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
        })[Panel(SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,3)
                [Line(PracticeControl,12,true)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                [Line(Objective,13,true)],true)]]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
        [SAssignNew(Beacon,SBox)[Panel(Line(Locator,12,true))]]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top)
            .Padding(TAttribute<FMargin>::CreateLambda([PadMargin]{ return PadMargin(true); }))
        [ SNew(SScaleBox).Stretch(EStretch::UserSpecified)
            .UserSpecifiedScale_Lambda([this]{ return Sim.IsValid() ? Sim->Profile.HudScale : 1.f; })[Chips] ]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top)
            .Padding(TAttribute<FMargin>::CreateLambda([this]{
                const float M=Sim.IsValid() ? Sim->Profile.SafeMargin : .05f;
                return FMargin(FMath::Lerp(14.f,56.f,M/.08f),FMath::Lerp(60.f,96.f,M/.08f));
            }))
        [ SNew(SBox).WidthOverride(332)[SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)[TrackPanel]
            +SVerticalBox::Slot().AutoHeight()[SAssignNew(Notifications,SLabNotificationOverlay)]] ]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
            .Padding(TAttribute<FMargin>::CreateLambda([PadMargin]{ return PadMargin(true); }))
        [ SNew(SScaleBox).Stretch(EStretch::UserSpecified)
            .UserSpecifiedScale_Lambda([this]{ return Sim.IsValid() ? Sim->Profile.HudScale : 1.f; })
            [SNew(SBox).WidthOverride_Lambda([this]() -> FOptionalSize { return SpeciesScroll->GetVisibility().IsVisible() ? 462.f : 338.f; })[Telemetry.ToSharedRef()]] ]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top)
            .Padding(TAttribute<FMargin>::CreateLambda([this]{
                return FMargin(0,Objective->GetText().IsEmpty() ? 24.f : 148.f,0,0);
            }))[StatusCard.ToSharedRef()]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,154)[EquationCard.ToSharedRef()]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom)
            .Padding(TAttribute<FMargin>::CreateLambda([PadMargin]{ return PadMargin(false); }))
        [ SNew(SScaleBox).Stretch(EStretch::UserSpecified)
            .UserSpecifiedScale_Lambda([this]{ return Sim.IsValid() ? Sim->Profile.HudScale : 1.f; })
            [SNew(SBox).WidthOverride(1280)[Footer]] ]
    ];
    Locator->SetAutoWrapText(false);
    // Measure translated text before centering it. A single unwrapped line
    // used to clip both the step number and the end of long instructions.
    PracticeControl->SetColorAndOpacity(AccentPrimary);
    PracticeControl->SetAutoWrapText(false);
    PracticeControl->SetWrapTextAt(464.f);
    PracticeControl->SetJustification(ETextJustify::Center);
    Objective->SetAutoWrapText(false);
    Objective->SetWrapTextAt(464.f);
    Locator->SetColorAndOpacity(AccentPrimary);
    Objective->SetJustification(ETextJustify::Center);
    Beacon->SetVisibility(EVisibility::Collapsed);
    Hood->SetAutoWrapText(false);
}

void SLabHudOverlay::Tick(const FGeometry& Geometry,double Now,float Dt)
{
    SCompoundWidget::Tick(Geometry,Now,Dt);
    if (HudVisibility() == EVisibility::Collapsed) return;
    Chemist = Cast<ALabChemistCharacter>(Controller->GetPawn());
    auto* Pawn = Chemist.Get();
    if (!Pawn) return;
    auto Tr = [this](const TCHAR* Key){ return Loc->Text(Key); };
    bool ShowSpecies=false;
    SyncTracker();
    const float LayoutScale=Geometry.GetAccumulatedLayoutTransform().GetScale();
    Notifications->Advance(*Sim.Get(),*Loc.Get(),Dt,Pawn->PracticeStep>=0,LayoutScale);
    auto Prompt = [&](const TCHAR* Key,const TCHAR* Label)
    {
        return TEXT("[") + Pawn->Binding(Key).GetDisplayName().ToString() + TEXT("] ") + Tr(Label);
    };
    auto InspectPrompt=[&](){ return Prompt(TEXT("Inspect"),Pawn->InspectorOpen() ? TEXT("InspectHide") : TEXT("InspectShow")); };
    auto* Focus = Pawn->GetLookedAtActor();
    const auto* Station = Cast<ALabStationActor>(Focus);
    const auto* Scale = ALabStationActor::ScaleAt(Focus);
    const auto* Collector = Cast<ALabGasCollectorActor>(Focus);
    const auto* Vessel = Cast<ALabVesselActor>(Focus);
    if (Vessel && Vessel->FilterStand) Station = Vessel->FilterStand;
    if (Vessel && Vessel->Distiller) Station = Vessel->Distiller;
    const auto* Tool = Cast<ALabDirectToolActor>(Focus);
    const auto* Held = Pawn->GetHeldTool();
    auto ToolName = [&](const ALabDirectToolActor* Item)
    {
        FString Name = Item->DisplayLabel.IsEmpty() ? Item->Chemical : Loc->Text(Item->DisplayLabel);
        if (Item->Kind==ELabToolKind::MetalTongs || Item->Kind==ELabToolKind::GraduatedPipette ||
            Item->Kind==ELabToolKind::TitrationBurette)
        {
            if (!Item->SampleLabel.IsEmpty()) Name+=TEXT("   ·   ")+Item->SampleLabel;
            if (Item->FilterSource.IsValid()) Name+=TEXT("   ·   ")+Loc->Text(Item->FilterSource->VesselName);
        }
        // The shared seal message starts with the tool name in every locale.
        if (Item->Kind==ELabToolKind::GasStopper)
        {
            int32 Separator;
            if (Name.FindChar(TEXT('·'),Separator)) Name=Name.Left(Separator).TrimEnd();
        }
        return Name;
    };
    const bool Measuring=Held && Vessel && (Held->Kind==ELabToolKind::TitrationBurette ||
        Held->Kind==ELabToolKind::GraduatedPipette || Held->Kind==ELabToolKind::TransferPipette) && !Pawn->InspectorOpen();
    if (!Measuring)
    {
        if (PlotVessel!=INDEX_NONE) LivePlot->SetVisibility(EVisibility::Collapsed);
        PlotVessel=INDEX_NONE;
    }
    else if (PlotVessel!=Vessel->VesselId || PlotVolume!=Vessel->Visual.LiquidVolumeLitres ||
        PlotIndicator!=Vessel->ActiveIndicatorId || PlotEpoch!=Sim->RecordingEpoch)
    {
        PlotVessel=Vessel->VesselId;
        PlotVolume=Vessel->Visual.LiquidVolumeLitres;
        PlotIndicator=Vessel->ActiveIndicatorId;
        PlotEpoch=Sim->RecordingEpoch;
        FLabCurve Curve;
        const bool Recording=Sim->ReadCurve(PlotVessel,true,Curve) && Curve.Recording;
        LivePlot->SetVisibility(Recording ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
        if (Recording) LivePlot->SetContent(LabShell::TitrationInset(Curve));
    }
    const bool LabelAligned=Pawn->PracticeStep==0 && Sim->GuidedLesson==0 && Pawn->bPracticeLabelAimed;
    const FLinearColor Aim = LabelAligned ? AccentCyan : Station || Vessel || Tool || Collector ? AccentPrimary : TextPrimary;
    for (auto& Mark : Ticks) Mark->SetBorderBackgroundColor(Aim);
    const bool Practising=Pawn->PracticeStep>=0 && Pawn->PracticeStep<5;
    const bool Career = Sim->Mode != ELabMode::ChaosSandbox;
    UpdateLine(Protection,Sim->bSpecialRoom ? Tr(TEXT("SpecialLab")) :
        FString::Printf(TEXT("%d/5"),int32(FMath::CountBits(uint32(Sim->Worn)))));
    Protection->SetColorAndOpacity(Sim->bSpecialRoom ? GoldGlow : Sim->Worn==ULabSimSubsystem::FullKit ? StatusSafe : Career ? StatusDanger : TextSecondary);
    const int32 Seconds=FMath::CeilToInt32(Sim->Profile.TimedPassSecondsRemaining);
    UpdateLine(Health,Sim->bSpecialRoom ? (Sim->HasPermanentAccess() ? Tr(TEXT("Permanent")) :
        FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60)) : Tr(TEXT("Health"))+FString::Printf(TEXT("  %d"),Sim->Profile.Health));
    Health->SetColorAndOpacity(Sim->Profile.Health<40 ? StatusDanger : TextPrimary);
    UpdateLine(Credits,Career ? FString::FromInt(Sim->Profile.Credits) : FString());
    CreditChip->SetVisibility(Career ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    Credits->SetColorAndOpacity(StatusWarn);
    UpdateLine(Hood,Prompt(TEXT("Hood"),Sim->bHoodOn ? TEXT("On") : TEXT("Off")));
    Hood->SetColorAndOpacity(Sim->bHoodOn ? StatusSafe : TextSecondary);
    const bool QuietVessel=Practising && Vessel && !Pawn->InspectorOpen() &&
        !Vessel->Visual.HazardFlags && Vessel->Visual.LiquidVolumeLitres<=0;
    Telemetry->SetVisibility(Collector || (Vessel && !QuietVessel) ? EVisibility::Visible : EVisibility::Collapsed);
    FString Formula, Details, Label;
    if (Collector)
    {
        PhTrack->SetVisibility(EVisibility::Collapsed);
        for (const auto& Badge : Badges) Badge->SetVisibility(EVisibility::Collapsed);
        const FString RawGas = Collector->GetFormula();
        const auto Gas = ULabEquationFormatter::Format(RawGas,FText::GetEmpty(),FText::GetEmpty());
        UpdateLine(Title,Tr(TEXT("Gas")) + TEXT("   ·   ") + (RawGas.IsEmpty() ? Tr(TEXT("NoGas")) : Gas.Left));
        UpdateLine(Reading,FString::Printf(TEXT("%.1f\u00A0mL   ·   %s  %.1f%%"),Collector->GetCollectedMl(),
            *Tr(TEXT("Purity")),100. * Collector->GetPurity()));
        Details = Loc->Text(Collector->GetMethodLabelKey());
    }
    else if (Vessel)
    {
        const auto& V = Vessel->Visual;
        const bool Ready = Vessel->VesselId != INDEX_NONE && !Vessel->bBroken;
        FString Place = Loc->Text(Vessel->VesselName);
        if (Vessel->RackNumber > 0)
            Place += FString::Printf(TEXT(" %d   ·   %.0f\u00A0mL"),Vessel->RackNumber,Vessel->CapacityMl);
        if (!Vessel->bUnderHood && Sim->bHoodOn && (V.HazardFlags & 1))
            Place += TEXT("   ·   ") + Tr(TEXT("OutsideHood"));
        UpdateLine(Title,Place);
        UpdateLine(Reading,Ready ? FString::Printf(TEXT("%.2f\u00A0mL    ·    %.1f\u00A0°C    ·    pH %.2f"),
            V.LiquidVolumeLitres*1000.,V.TemperatureC,V.Ph) : Tr(TEXT("Unavailable")));
        PhTrack->SetVisibility(Ready ? EVisibility::Visible : EVisibility::Collapsed);
        LabShell::SetPh(PhMarker,V.Ph);
        const TCHAR* Risks[] = {TEXT("Toxic"),TEXT("Flammable"),TEXT("Oxidizer"),TEXT("Hot"),TEXT("Corrosive")};
        for (int Bit=0; Bit<5; ++Bit)
        {
            const bool Show = Ready && (V.HazardFlags & (1<<Bit));
            Badges[Bit]->SetVisibility(Show ? EVisibility::Visible : EVisibility::Collapsed);
            if (Show) UpdateLine(RiskLabels[Bit],Tr(Risks[Bit]));
        }
        if (Ready)
        {
            const FString Raw = Vessel->GetLastEquation();
            if (Raw != LastRaw)
            {
                const auto Eq = ULabEquationFormatter::Format(Raw,FText::GetEmpty(),FText::GetEmpty());
                LastRaw = Raw;
                Formatted = Eq.Left + Eq.Arrow + Eq.Right;
                Formatted.ReplaceInline(TEXT("<phase>"),TEXT(""));
                Formatted.ReplaceInline(TEXT("</>"),TEXT(""));
                Formatted.ReplaceInline(TEXT("</phase>"),TEXT(""));
            }
            const bool Blind=Sim->IsUnidentified(Vessel->VesselId);
            if (!Blind) Formula=Formatted;
            if (Pawn->InspectorOpen() && Blind) Details=Tr(TEXT("ForensicIntro"));
            if (Pawn->InspectorOpen() && !Blind)
            {
                if (CacheId != Vessel->VesselId || Now >= NextParse)
                {
                    NextParse = Now + .2;
                    CacheId = Vessel->VesselId;
                    int32 CellIndex=0;
                    SpeciesCount=0;
                    TSharedPtr<FJsonObject> Root;
                    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
                    if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Sim->GetCompositionJson(CacheId)),Root)
                        && Root && Root->TryGetArrayField(TEXT("species"),Items))
                    {
                        for (const auto& Value : *Items)
                        {
                            if (Value->Type != EJson::Object) continue;
                            const auto Item = Value->AsObject();
                            FString RawFormula;
                            double Amount;
                            if (!Item->TryGetStringField(TEXT("formula"),RawFormula) || RawFormula.IsEmpty() ||
                                !Item->TryGetNumberField(TEXT("moles"),Amount)) continue;
                            const auto FormattedSpecies = ULabEquationFormatter::Format(RawFormula,FText::GetEmpty(),FText::GetEmpty());
                            const FString Name = FormattedSpecies.Left.Replace(TEXT("<phase>"),TEXT("")).Replace(TEXT("</>"),TEXT(""));
                            TSharedPtr<SHorizontalBox> Row;
                            if (CellIndex==SpeciesCells.Num())
                            {
                                Row=SNew(SHorizontalBox);
                                SpeciesRows->AddSlot().AutoHeight()[Row.ToSharedRef()];
                            }
                            auto Cell=[&](const FString& Text,float Width,EHorizontalAlignment Align)
                            {
                                if (Row)
                                {
                                    auto Label=LabShell::LabText(Text,11,TextPrimary,false,false);
                                    SpeciesCells.Add(Label);
                                    Row->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(Width).HeightOverride(22)
                                        .HAlign(Align).VAlign(VAlign_Center).Clipping(EWidgetClipping::ClipToBounds)[Label]];
                                }
                                else UpdateLine(SpeciesCells[CellIndex],Text);
                                ++CellIndex;
                            };
                            Cell(Name,114,HAlign_Left);
                            Cell(LabShell::Quantity(Amount*1000.,TEXT("mmol")),118,HAlign_Right);
                            for (const TCHAR* Field:{TEXT("grams"),TEXT("molar")})
                            {
                                double Measure;
                                const bool Mass=Field[0]=='g';
                                Cell(Item->TryGetNumberField(Field,Measure) ?
                                    LabShell::Quantity(Measure,Mass ? TEXT("g") : TEXT("M")) : FString(TEXT("\u00a0")),89,HAlign_Right);
                            }
                            ++SpeciesCount;
                        }
                    }
                    while (SpeciesCells.Num()>CellIndex)
                    {
                        SpeciesRows->RemoveSlot(SpeciesRows->GetChildren()->GetChildAt(SpeciesCells.Num()/4-1));
                        SpeciesCells.SetNum(SpeciesCells.Num()-4);
                    }
                }
                ShowSpecies=SpeciesCount>0;
                Details=Tr(TEXT("Inspect"))+FString::Printf(TEXT("  ·  %d"),SpeciesCount);
                if (SpeciesCount>9) Details+=TEXT("    PgUp / PgDn");
            }
        }
    }
    FString Hint;
    if (Collector)
    {
        Hint = Prompt(Held ? TEXT("Uncap") : TEXT("Grab"),TEXT("ChooseMode"));
        if (Held && Held->IsHeatSource()) Hint += TEXT("   ·   [LMB] ") + Tr(TEXT("Use"));
        if (Collector->bSealedPlate) Hint += TEXT("   ·   ") + Tr(TEXT("GasVented"));
        else if (Collector->IsWaterAbsorbed()) Hint += TEXT("   ·   ") + Tr(TEXT("GasWaterAbsorbed"));
        else if (Collector->IsWrongDensity()) Hint += TEXT("   ·   ") + Tr(TEXT("GasWrongDensity"));
        else if (Collector->TrapState.bSealed) Hint += TEXT("   ·   ") + Tr(TEXT("GasStopperSealed"));
    }
    else if (Scale)
    {
        Label = Tr(TEXT("AnalyticalScale"));
        if (Scale->IsLocked()) Hint = TEXT("[Tab] ") + Tr(TEXT("Shop"));
        else
        {
            Label += FString::Printf(TEXT("   ·   %.3f\u00A0g"),Scale->ReadingGrams());
            if (Held && Held->Kind == ELabToolKind::PowderJar)
            {
                Label += FString::Printf(TEXT("   ·   %s  %.3f\u00A0g"),*Loc->Text(Held->DisplayLabel),Held->Grams);
                Hint = Held->bCapDetached
                    ? TEXT("[LMB] ") + Tr(TEXT("LoadSample")) + TEXT("   ·   ") + Tr(TEXT("FineMass"))
                    : Prompt(TEXT("Uncap"),TEXT("Uncap"));
            }
            else if (Held && Held->Kind == ELabToolKind::WeighingBoat)
                Hint = Prompt(TEXT("Grab"),TEXT("Drop"));
            else
            {
                Hint = Prompt(TEXT("Grab"),Tool ? (Held ? TEXT("Drop") : TEXT("Grab")) : TEXT("Tare"));
                if (Tool && Tool->Grams > 0)
                    Label += TEXT("   ·   ") + Loc->Text(Tool->SampleLabel);
            }
        }
    }
    else if (Station && Station->StationKind == ELabStationKind::SupplyCabinet)
        Hint = Prompt(TEXT("Grab"),Held && !Held->SlotType.IsEmpty() ? TEXT("ReturnStock") : TEXT("SupplyCabinet"));
    else if (Station && Station->StationKind == ELabStationKind::Mortar)
    {
        Label = Tr(TEXT("Mortar"));
        if (Station->IsLocked()) Hint = TEXT("[Tab] ") + Tr(TEXT("Shop"));
        else if (Held && Held->Grams>0 && (Held->Kind==ELabToolKind::PowderSpatula ||
            Held->Kind==ELabToolKind::WeighingBoat))
        {
            Label+=FString::Printf(TEXT("   %.3f\u00A0g"),Held->Grams);
            Hint = Held->bMilled ? Tr(TEXT("Ground")) : Prompt(TEXT("Grab"),TEXT("Grind"));
        }
        else Hint=Tr(TEXT("GrindHint"));
    }
    else if (Station && Station->StationKind == ELabStationKind::Distiller)
    {
        Label = Tr(TEXT("Distiller"));
        if (Station->IsLocked()) Hint = TEXT("[Tab] ") + Tr(TEXT("Shop"));
        else
        {
            Label += FString::Printf(TEXT("    H₂O    %.2f / %.0f\u00A0mL"),Sim->CollectedMl,Sim->CollectGoalMl);
            Hint = Prompt(TEXT("Grab"),Sim->bDistilling ? TEXT("StopDistill") : TEXT("RunDistill"));
            if (!Sim->bDistilling) Hint += TEXT("   ·   ↕ 5\u00A0mL");
            if (Vessel) Hint += TEXT("   ·   ") + Prompt(TEXT("Reset"),TEXT("Reset"));
        }
    }
    else if (Station && Station->StationKind == ELabStationKind::TerraceDoor)
    {
        Hint = Prompt(TEXT("Grab"),Station->IsOpen() ? TEXT("CloseTerrace") : TEXT("OpenTerrace"));
    }
    else if (Station && Station->StationKind == ELabStationKind::FilterStand)
    {
        Label = Tr(TEXT("FilterStand"));
        if (Sim->ResidueGrams > 0)
        {
            Label += TEXT("  ·  ") + Tr(TEXT("WatchGlass")) + FString::Printf(TEXT("   %.4f\u00A0g"),Sim->ResidueGrams);
            Hint = Held ? Prompt(TEXT("Grab"),TEXT("Drop")) : Prompt(TEXT("Uncap"),TEXT("ClearSample"));
        }
        else Hint = Held && Held->Kind==ELabToolKind::FilterFunnel && Held->FilterSource.IsValid() ?
            Prompt(TEXT("Grab"),TEXT("FilterStand")) : Tr(TEXT("FilterHint"));
        Hint += TEXT("   ·   ") + Prompt(TEXT("Reset"),TEXT("Reset"));
    }
    else if (Station && Station->StationKind == ELabStationKind::Microscope)
    {
        Label = Tr(TEXT("Microscope"));
        Hint = Station->IsLocked() ? TEXT("[Tab] ") + Tr(TEXT("Shop")) :
            Sim->ResidueGrams > 0 ? Prompt(TEXT("Grab"),TEXT("Microscope")) : Tr(TEXT("NeedResidue"));
    }
    else if (Station && Station->StationKind == ELabStationKind::Hotplate)
    {
        Label = Tr(TEXT("Hotplate"));
        if (Station->IsLocked()) Hint = TEXT("[Tab] ") + Tr(TEXT("Shop"));
        else
        {
            Label += FString::Printf(TEXT("   ·   %s %s   ·   %s %s   ·   %.0f\u00A0°C"),
                *Tr(TEXT("Heat")),*Tr(Station->IsHeating() ? TEXT("Enabled") : TEXT("Disabled")),
                *Tr(TEXT("Stir")),*Tr(Station->IsStirring() ? TEXT("Enabled") : TEXT("Disabled")),
                Station->SetpointC());
            Hint = Prompt(TEXT("Grab"),TEXT("Heat"));
            if (!Held) Hint += TEXT("   ·   [LMB] ") + Tr(TEXT("Stir")) + TEXT("   ·   ↕ ") + Tr(TEXT("Setpoint"));
        }
    }
    else if (Station)
    {
        const TCHAR* Names[] = {TEXT("SinkWash"),TEXT("Hood"),TEXT("ContractDesk"),TEXT("EmergencyShower"),TEXT("AnalyticalScale"),TEXT("Hotplate"),TEXT("Drawer"),TEXT("Equipment")};
        Hint = Prompt(TEXT("Grab"),Names[int32(Station->StationKind)]);
        if (Station->StationKind == ELabStationKind::Drawer)
        {
            Label = Tr(TEXT("Drawer")) + FString::Printf(TEXT("   ↕ %.0f%%"),Station->DrawerPercent());
            Hint = Station->IsOpen() ? Prompt(TEXT("Uncap"),TEXT("DrawerPush")) : Prompt(TEXT("Grab"),TEXT("DrawerPull"));
            if (Station->IsOpen() && Station->Contents() && !Held) Hint += TEXT("  ·  ") + Prompt(TEXT("Grab"),TEXT("PickUp"));
            if (Station->IsOpen() && !Station->Contents() && Held) Hint += TEXT("  ·  ") + Prompt(TEXT("Grab"),TEXT("Drop"));
        }
    }
    else if (const auto* Item = Held ? Held : Tool)
    {
        using K = ELabToolKind;
        Label = ToolName(Item);
        const double Remaining = Sim->Available(Item->Chemical);
        if (Remaining >= 0)
        {
            const FString Pack=ULabSimSubsystem::StockKey(Item->Chemical);
            const auto* Supply=ULabSimSubsystem::Supplies().FindByPredicate([&Pack](const auto& S){ return Pack==S.Chemical; });
            if (Supply)
                Label += FString::Printf(TEXT("   ·   %s  %.2f\u00A0%s"),*Tr(TEXT("Stock")),Remaining,Sim->IsSolidSupply(Item->Chemical) ? TEXT("g") : Supply->Unit);
        }
        if (Held && Item->Kind == K::Thermometer)
            Label += Item->Reading != -1 ? FString::Printf(TEXT("    %.2f\u00A0°C"),Item->Reading) : TEXT("    — °C");
        if (Held && Item->Kind == K::GlassRod) Label += TEXT("   ·   ") + Tr(TEXT("Stir"));
        if (Held && (Item->Kind == K::FilterFunnel || Item->Kind == K::TransferPipette))
            Label += FString::Printf(TEXT("  %.2f\u00A0mL   %s"),Item->Flow,
                *Tr(Item->FilterSource.IsValid() ? TEXT("Receiver") : TEXT("Source")));
        if (Sim->Mode != ELabMode::ChaosSandbox &&
            ((Item->Kind == K::TransferPipette && !Sim->Profile.bTransferPipette) ||
             (Item->Kind == K::Colorimeter && !Sim->Profile.bColorimeter)))
            Label += TEXT("   ·   ") + Tr(TEXT("EquipmentLocked"));
        if (Held && Item->Kind == K::Colorimeter)
            Label += FString::Printf(TEXT("   A   R %.3g   G %.3g   B %.3g"),
                Item->Absorbance.X,Item->Absorbance.Y,Item->Absorbance.Z);
        if (Held && Item->Kind == K::DigitalPhProbe && Vessel)
            Label += Item->Reading >= 0 ? FString::Printf(TEXT("   pH %.2f"),Item->Reading) : TEXT("   pH —");
        if (Item->Kind == K::BunsenBurner) Label += FString::Printf(TEXT("   %.0f\u00A0W"),Item->Watts);
        if (Item->Kind==K::PowderSpatula && !Item->Grams)
            Label += FString::Printf(TEXT("    ↕ %.2f\u00A0g"),Item->Flow);
        else if (Item->Kind == K::MetalTongs || Item->Kind == K::PowderSpatula || Item->IsJar() || Item->Kind == K::WeighingBoat)
            Label += FString::Printf(TEXT("   %s%.3f\u00A0g"),Held && Item->IsJar() ? TEXT("↕ ") : TEXT(""),Item->Grams);
        if (Item->bMilled) Label += TEXT("   ·   ") + Tr(TEXT("Ground"));
        if ((Item->Kind==K::WeighingBoat || Item->Kind==K::PowderSpatula) && Item->Grams>0)
            Label += TEXT("   ·   ") + Loc->Text(Item->SampleLabel);
        if (Held && (Item->Kind==K::ReagentBottle || Item->Kind==K::GraduatedPipette))
            Label += TEXT("    ↕ ") + Tr(TEXT("Flow")) + FString::Printf(TEXT(" %.2f\u00a0mL/s"),Item->Flow);
        if (!Held) Hint=Prompt(TEXT("Grab"),TEXT("Grab"));
        else if (Pawn->CanPlaceHeld()) Hint=Prompt(TEXT("Grab"),TEXT("Drop"));
        if (Held && Held->Kind==K::ReagentBottle && Tool && Tool->Kind==K::TitrationBurette)
            Hint=Prompt(TEXT("Grab"),TEXT("LoadBurette"));
        if (Held && Held->Kind==K::Colorimeter && Vessel)
            Hint+=TEXT("   ·   ")+Prompt(TEXT("Uncap"),TEXT("QuickScan"));
        if (Held && (Item->Kind==K::WeighingBoat || Item->Kind==K::PowderSpatula) && Item->Grams>0)
            Hint += TEXT("  ·  ") + Prompt(TEXT("Uncap"),TEXT("ClearSample"));
        if (Held && Held->HasCap())
            Hint += TEXT("  ·  ") + Prompt(TEXT("Uncap"),TEXT("Uncap"));
        const bool TargetVessel = Vessel && !Vessel->bBroken && !Vessel->MountedStopper.IsValid();
        if (Held && Item->Kind==K::TubeBrush)
        {
            if (TargetVessel && Vessel->RackNumber>0)
                Hint += TEXT("   ·   [LMB] ") + Tr(TEXT("TestTube"));
        }
        else if (Held && (!Held->HasCap() || Held->bCapDetached) &&
            (Item->Kind != K::WeighingBoat || (TargetVessel && Item->Grams > 0)) &&
            (TargetVessel || (Collector && Held->IsHeatSource())))
            Hint += TEXT("    [LMB] ") + Tr(TEXT("Use"));
    }
    else if (Vessel)
    {
        const int32 Dye=FMath::Clamp(Vessel->ActiveIndicatorId,0,4);
        const FString Name=Loc->Text(FString::Printf(TEXT("Dye%d"),Dye));
        if (!Practising && !Pawn->InspectorOpen() && !Vessel->bBroken && Dye==0 &&
            Vessel->Visual.LiquidVolumeLitres<=0 && Vessel->Visual.SolidVolumeLitres<=0)
            Hint=Prompt(TEXT("SupplyCabinet"),TEXT("SupplyCabinet"))+TEXT("  ·  ")+InspectPrompt()+
                TEXT("  ·  ")+Prompt(TEXT("Indicator"),TEXT("IndicatorChange"));
        else
            Hint=InspectPrompt()+TEXT("  ·  ")+Prompt(TEXT("Indicator"),TEXT("IndicatorChange"))+
                TEXT("  ")+Name+TEXT("  ·  ")+Prompt(TEXT("Reset"),TEXT("Reset"));
    }
    if (Vessel && (Held || Station || Scale)) Hint += TEXT("  ·  ") + InspectPrompt();
    SpeciesScroll->SetVisibility(ShowSpecies ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    if (ShowSpecies)
    {
        for (auto Key:{EKeys::PageUp,EKeys::PageDown})
            if (Controller->WasInputKeyJustPressed(Key))
                SpeciesScroll->SetScrollOffset(FMath::Clamp(SpeciesScroll->GetScrollOffset()+
                    (Key==EKeys::PageUp ? -176.f : 176.f),0.f,SpeciesScroll->GetScrollOffsetOfEnd()));
    }
    else if (SpeciesScroll->GetScrollOffset()>0) SpeciesScroll->ScrollToStart();
    UpdateLine(Inspector,Details);
    // Tick follows Slate's prepass. Measure newly visible text before this
    // paint so it never uses the collapsed card's zero-size background.
    auto UpdateNotice=[LayoutScale](const TSharedPtr<SWidget>& Card,const TSharedPtr<STextBlock>& Text,const FString& Value)
    {
        const bool Changed=UpdateLine(Text,Value);
        Card->SetVisibility(Value.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
        if (Changed && !Value.IsEmpty()) Card->SlatePrepass(LayoutScale);
    };
    UpdateNotice(EquationCard,Equation,Formula);
    const bool Pickup=Tool && !Held && !Station && !Scale && !Label.Contains(Tr(TEXT("EquipmentLocked")));
    if (Pickup)
    {
        const FString Name=ToolName(Tool);
        Hint=Prompt(TEXT("Grab"),TEXT("PickUp"))+TEXT(" ")+Name;
        if (Tool->Kind==ELabToolKind::AlcoholLamp)
            Hint+=TEXT("   ·   ")+Prompt(TEXT("Uncap"),Tool->bCapDetached ? TEXT("CapClose") : TEXT("CapOpen"));
        if (Label==Name) Label.Empty();
        else if (Label.StartsWith(Name+TEXT("   ·   "))) Label=Label.Mid(Name.Len()+7);
    }
    // The five guided steps already identify water. Preserve tool data for
    // a different selection, and keep hazard, volume and pH readings live.
    if (Practising && Held && Held->Chemical==TEXT("water") && !Station && !Scale) Label.Empty();
    const bool KitInHand=Held && !Station && !Scale && !Collector &&
        (Held->Kind==ELabToolKind::AlcoholLamp || Held->Kind==ELabToolKind::TestTubeClamp ||
         Held->Kind==ELabToolKind::GasStopper);
    const bool Spoon=Held && Held->Kind==ELabToolKind::PowderSpatula;
    const bool Valve=Held && Held->Kind==ELabToolKind::TitrationBurette;
    if (Spoon)
        Label=Tr(TEXT("Scoopula"))+FString::Printf(TEXT("  ·  %.2f\u00a0g  ·  "),Held->Grams>0 ? Held->Grams : Held->Flow)
            +(Held->Grams>0 ? Loc->Text(Held->SampleLabel) : Tr(TEXT("SpoonEmpty")));
    const bool Measure=Valve || (Held && Held->Kind==ELabToolKind::GraduatedPipette);
    const bool NeedsSource=Measure && Held->Chemical.IsEmpty() && !Held->FilterSource.IsValid();
    if (Valve)
        Label=ToolName(Held)+TEXT("  ·  ")+Tr(NeedsSource ? TEXT("ChooseSource") : TEXT("BuretteDose"));
    UpdateNotice(ToolCard,ToolLabel,KitInHand ? FString() : Label);
    FString Banner = Pawn->GetLastStatusBanner();
    if (Held && Sim->Available(Held->Chemical)==0)
        Banner = Tr(TEXT("Stock")) + TEXT(" 0   ·   [Tab] ") + Tr(TEXT("Shop"));
    if (Career && Sim->Worn!=ULabSimSubsystem::FullKit && (Vessel || Held || Scale))
        Banner = Tr(TEXT("GearWarning"));
    if (Sim->bSaveFailed) Banner = Tr(TEXT("SaveError"));
    else if (Banner.IsEmpty() && !Scale && Sim->Profile.Journal.IsEmpty() && Pawn->GetGameTimeSinceCreation()<180.f)
    {
        if (!Held && !Station && !Vessel && !Tool && !Collector && !Practising) Banner = Tr(TEXT("Guide"));
        else if (Held && Held->HasCap() && Held->bCapDetached && !Vessel && !Collector &&
                 Held->Kind!=ELabToolKind::AlcoholLamp) Banner = Tr(TEXT("AimVessel"));
    }
    // The primary action follows the trace under the reticle. Keep only
    // secondary controls in the footer, using the player's current bindings.
    FString Main, Other, Key;
    if (KitInHand && Held->Kind==ELabToolKind::AlcoholLamp)
    {
        Main=Prompt(TEXT("Uncap"),Held->bCapDetached ? TEXT("CapClose") : TEXT("CapOpen"));
        Other=Tr(TEXT("AlcoholLamp"))+TEXT("   ·   ")+Tr(Held->IsHeatSource() ? TEXT("LampLit") : TEXT("LampSnuffed"));
        if (Vessel && Held->IsHeatSource()) Other+=TEXT("   ·   [LMB] ")+Tr(TEXT("Heat"));
        Other+=TEXT("   ·   ")+Prompt(TEXT("Grab"),TEXT("Drop"));
    }
    else if (KitInHand && Held->Kind==ELabToolKind::TestTubeClamp)
    {
        const bool Clamped=Held->ClampedTube.IsValid();
        const bool CanClamp=!Clamped && Vessel && Vessel->RackNumber>0;
        Main=Prompt(TEXT("Grab"),CanClamp ? TEXT("TestTubeClamp") : TEXT("Drop"));
        Other=Tr(Clamped ? TEXT("TubeClamped") : CanClamp ? TEXT("TestTube") : TEXT("TestTubeClamp"));
        if (Clamped && Tool && Tool->IsHeatSource()) Other+=TEXT("   ·   [LMB] ")+Tr(TEXT("Heat"));
        else if (Tool && Tool->Kind==ELabToolKind::AlcoholLamp && !Tool->bCapDetached)
            Other+=TEXT("   ·   ")+Prompt(TEXT("Uncap"),TEXT("CapOpen"));
    }
    else if (KitInHand)
    {
        Main=Prompt(TEXT("Grab"),Vessel ? TEXT("CapClose") : TEXT("Drop"));
        Other=ToolName(Held);
    }
    else if (!Held && Vessel && (Vessel->MountedFunnel.IsValid() || Vessel->MountedStopper.IsValid()))
    {
        Main=Prompt(TEXT("Grab"),TEXT("PickUp"));
        Other=InspectPrompt();
        if (Vessel->MountedStopper.IsValid())
            Other=Tr(Vessel->MountedStopper->IsVented() ? TEXT("GasVented") : TEXT("GasStopperSealed"))+TEXT("   ·   ")+Other;
    }
    else if (Held && Held->Kind==ELabToolKind::FilterFunnel && !Held->FilterSource.IsValid() &&
             Vessel && Vessel->HasNarrowOpening() && !Vessel->MountedFunnel.IsValid() && !Vessel->MountedStopper.IsValid())
    {
        Main=Prompt(TEXT("Grab"),TEXT("FilterFunnel"));
        Other=InspectPrompt();
    }
    else if (Held && !Held->SlotType.IsEmpty() && (Vessel || (!Station && !Scale && !Collector)))
    {
        const bool CanPour=Held->CapClear() && Vessel && !Vessel->bBroken && !Vessel->MountedStopper.IsValid();
        const bool CanLoad=Held->CapClear() && Held->Kind==ELabToolKind::ReagentBottle && Tool &&
            (Tool->Kind==ELabToolKind::TitrationBurette || Tool->Kind==ELabToolKind::GraduatedPipette);
        const FString Cap=Prompt(TEXT("Uncap"),Held->bCapDetached ? TEXT("CapClose") : TEXT("CapOpen"));
        Main=CanPour ? TEXT("[LMB] ")+Tr(Held->IsJar() ? TEXT("SpoonPour") : TEXT("Pour")) :
            CanLoad ? Prompt(TEXT("Grab"),TEXT("LoadBurette")) : Cap;
        if (CanPour || CanLoad) Other=Cap;
        if (Vessel) Other+=(Other.IsEmpty() ? FString() : TEXT("   ·   "))+InspectPrompt();
        else if (Pawn->CanPlaceHeld()) Other=Prompt(TEXT("Grab"),TEXT("Drop"));
        else if (!CanLoad) Other=Prompt(TEXT("SupplyCabinet"),TEXT("SupplyCabinet"));
    }
    else if (Focus && Hint.StartsWith(TEXT("[")))
    {
        int32 Split = Hint.Find(TEXT("  "));
        if (Split==INDEX_NONE) Main=Hint;
        else
        {
            Main=Hint.Left(Split);
            Other=Hint.Mid(Split).TrimStart();
            Other.RemoveFromStart(TEXT("·"));
            Other.TrimStartInline();
        }
    }
    else Other=Hint;
    if (Vessel && Vessel->MountedFunnel.IsValid())
        Other=Tr(TEXT("FunnelMounted")) + (Other.IsEmpty() ? FString() : TEXT("   ·   ")+Other);
    if ((Pawn->PracticeStep>=0 && Pawn->PracticeStep<=2 && Held &&
         (Held->Chemical!=TEXT("water") || Sim->GuidedLesson==0)) ||
        (Pawn->PracticeStep==4 && Held && !Station))
    {
        Main=Pawn->CanPlaceHeld() ? Prompt(TEXT("Grab"),TEXT("Drop")) : FString();
        Other=Main.IsEmpty() ? Tr(TEXT("ClearWorktop")) : FString();
    }
    else if (Pawn->PracticeStep==3 && Vessel==Pawn->PracticeVessel.Get() && Vessel)
    {
        Main=InspectPrompt();
        Other.Empty();
    }
    const bool MissingWater=Practising && (Pawn->PracticeStep==0 || Pawn->PracticeStep==4)
        && (!Pawn->PracticeBottle.IsValid() || Pawn->PracticeBottle->Chemical!=TEXT("water"));
    if (MissingWater)
    {
        Main=Prompt(TEXT("SupplyCabinet"),TEXT("SupplyCabinet"));
        Other=TEXT("H₂O");
    }
    else if (Pawn->PracticeStep==0 && !Held)
    {
        if (Sim->GuidedLesson==0 || !Tool || Tool->Chemical!=TEXT("water")) Main.Empty();
        Other=Sim->GuidedLesson==0 && !Pawn->bWalkedToBench ? FString() : Tr(TEXT("ZoomHint"));
    }
    const bool Tongs=Held && Held->Kind==ELabToolKind::MetalTongs;
    if ((Spoon || Measure || Tongs) && (!Station || Vessel) && !Scale && !Collector && !Practising)
    {
        const bool Empty=(Spoon || Tongs) && Held->Grams<=0;
        const bool CanScoop=Tool && Tool->Kind==ELabToolKind::PowderJar && Tool->CapClear() &&
            (!Tongs || Tool->Chemical==TEXT("copper"));
        const bool CanDose=Vessel && !Vessel->bBroken && !Vessel->MountedStopper.IsValid() &&
            Held->FilterSource.Get()!=Vessel && (!NeedsSource || ALabDirectToolActor::CanSelectSource(Vessel));
        const bool CanUse=Empty ? CanScoop && Pawn->CanReachSample(Tool) : CanDose &&
            (Measure || Tongs || Pawn->CanReachSample(Vessel));
        const FString Place=Valve ? Prompt(TEXT("Grab"),TEXT("ReturnTool")) :
            Pawn->CanPlaceHeld() ? Prompt(TEXT("Grab"),TEXT("Drop")) : FString();
        Main=CanUse ? TEXT("[LMB] ")+Tr(NeedsSource ? TEXT("Source") : Valve ? TEXT("DropAction") :
            Empty ? TEXT("ScoopAction") : TEXT("SpoonPour")) : Place;
        Other=CanUse ? Place : FString();
        auto AddHint=[&Other](const FString& Value)
        {
            if (!Other.IsEmpty()) Other+=TEXT("  ·  ");
            Other+=Value;
        };
        if (Tongs && Empty && !CanScoop) AddHint(Tr(TEXT("LoadTongs")));
        if (NeedsSource && !CanUse) AddHint(Tr(TEXT("ChooseSource")));
        if (Measure && !NeedsSource) AddHint(Prompt(TEXT("Uncap"),TEXT("ClearSource")));
        if ((Spoon || Tongs) && Held->Grams>0) AddHint(Prompt(TEXT("Uncap"),TEXT("ClearSample")));
        if (Vessel) AddHint(InspectPrompt());
        if (Spoon && Held->Grams<=0 && Tool && Tool->Kind==ELabToolKind::PowderJar && !Tool->CapClear() && Banner.IsEmpty())
            Banner=Tr(TEXT("OpenPowderJarNeeded"));
    }
    if (!Practising && !Sim->Profile.bNeedsShower)
    {
        const bool Carrying=Pawn->CarryingBeaker();
        const bool Tube=Held && Held->ClampedTube.IsValid() && Held->ClampedTube->CanDropGlass();
        const bool EmptyCup=!Held && Vessel && Vessel->RackNumber==0 && Vessel->CanDropGlass() && Pawn->CanReachSample(Vessel);
        const bool FreeSurface=!Vessel && !Station && !Collector && !Tool && !Scale &&
            (!Held || Held->SlotType.IsEmpty() || Pawn->CanPlaceHeld());
        if (Carrying)
        {
            Main=Prompt(TEXT("Grab"),TEXT("Drop"));
            Other.Empty();
        }
        if (EmptyCup || (FreeSurface && (Carrying || Tube || (Held && Held->CanFreeDrop()))))
        {
            const FString KeyName=Pawn->Binding(TEXT("Grab")).GetDisplayName().ToString();
            if (!Other.IsEmpty()) Other+=TEXT("   ·   ");
            Other+=TEXT("[Shift+")+KeyName+TEXT("] ")+Tr(EmptyCup ? TEXT("LiftEmpty") : TEXT("FreeDrop"));
        }
    }
    if (Held && !Held->SlotType.IsEmpty() && !Vessel && Station &&
        Station->StationKind!=ELabStationKind::SupplyCabinet && Station->StationKind!=ELabStationKind::Drawer &&
        Main==Prompt(TEXT("Grab"),TEXT("Drop"))) Main.Empty();
    if (!Held && !Practising && !Station && !Collector && !Tool && !Pawn->CarryingBeaker() &&
        !Sim->Profile.bNeedsShower && Other.IsEmpty()) Other=Prompt(TEXT("SupplyCabinet"),TEXT("SupplyCabinet"));
    FString Action;
    if (Main.Split(TEXT("] "),&Key,&Action)) Key.RemoveFromStart(TEXT("["));
    if (Key==TEXT("LMB")) Key=Tr(TEXT("MouseLeft"));
    Other.ReplaceInline(TEXT("[LMB]"),*(TEXT("[")+Tr(TEXT("MouseLeft"))+TEXT("]")));
    const bool KeyChanged=UpdateLine(ActionKey,Key);
    const bool ActionChanged=UpdateLine(ActionName,Action);
    PrimaryAction->SetVisibility(ActionName->GetVisibility().IsVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    if (Practising && Pawn->PracticeStep>0 && !Station && !Scale && !Action.IsEmpty()) Other.Empty();
    const bool PromptChanged=UpdateLine(PromptText,Other);
    SecondaryAction->SetVisibility(PromptText->GetVisibility().IsVisible() ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    if (KeyChanged || ActionChanged || PromptChanged) ActionRow->SlatePrepass(LayoutScale);
    if (!Banner.IsEmpty() && (Collector || KitInHand || (Vessel && Vessel->MountedFunnel.IsValid())) &&
        (Banner==Details || Other.Contains(Banner))) Banner.Empty();
    FString Goal, StepControl;
    Beacon->SetVisibility(EVisibility::Collapsed);
    if (Practising)
    {
        const int32 Step=Pawn->PracticeStep;
        const TCHAR* Steps[]={TEXT("Grab"),TEXT("Uncap"),TEXT("Use"),TEXT("Inspect"),TEXT("Drop")};
        const FString Control=Step==2 ? Tr(TEXT("MouseLeft")) : Pawn->Binding(Step==4 ? TEXT("Grab") : Steps[Step]).GetDisplayName().ToString();
        StepControl=FString::Printf(TEXT("%d / 5"),Step+1);
        if (Key!=Control) StepControl+=FString::Printf(TEXT("    ·    [%s]"),*Control);
        Goal=Loc->Text(FString::Printf(TEXT("Goal%d"),Step));
        if (Sim->GuidedLesson==0)
        {
            const bool Walked=Pawn->bWalkedToBench;
            StepControl=LabelAligned ? TEXT("3 / 3    ·    [")+Tr(TEXT("MouseRight"))+TEXT("]") :
                Walked ? FString(TEXT("2 / 3")) :
                TEXT("1 / 3    ·    [")+Pawn->Binding(TEXT("MoveForward")).GetDisplayName().ToString()+TEXT("]");
            Goal=Tr(LabelAligned ? TEXT("ZoomHint") : Walked ? TEXT("AimLabel") : TEXT("ApproachBench"));
            if (Held)
            {
                Goal=Tr(TEXT("ClearWorktop"));
                StepControl=Pawn->Binding(TEXT("Grab")).GetDisplayName().ToString();
            }
        }
        if (MissingWater)
        {
            StepControl=Prompt(TEXT("SupplyCabinet"),TEXT("SupplyCabinet"));
            Goal=Tr(TEXT("Goal0"));
        }
        else if (Step==4 && !Held) Goal=Tr(TEXT("Goal0"));
        const bool FindBottle=(Step==0 || Step==4) && !Held && !MissingWater;
        AActor* Target=nullptr;
        if (FindBottle) Target=Pawn->PracticeBottle.Get();
        if (Step==2 && !Vessel) Target=Pawn->NearestVessel(FVector(0,0,95));
        if (Step==3) Target=Pawn->PracticeVessel.Get();
        if (Target && Target!=Focus)
        {
            FVector2D Screen;
            int32 X=0,Y=0;
            Controller->GetViewportSize(X,Y);
            if (X>0 && Y>0)
            {
                const FVector Point=Target->GetActorLocation()+FVector(0,0,17);
                const FVector2D Size=Geometry.GetLocalSize();
                if (Controller->ProjectWorldLocationToScreen(Point,Screen,true))
                    Screen*=Size/FVector2D(X,Y);
                else
                {
                    const bool Left=Controller->GetControlRotation().UnrotateVector(Point-Pawn->GetActorLocation()).Y<0;
                    Screen=FVector2D(Left ? -1 : Size.X+1,Size.Y*.5);
                }
                FString Destination=FindBottle ? FString(TEXT("H₂O")) : Loc->Text(CastChecked<ALabVesselActor>(Target)->VesselName);
                if (Screen.X<0) Destination=TEXT("←  ")+Destination;
                else if (Screen.X>Size.X) Destination+=TEXT("  →");
                UpdateLine(Locator,Destination);
                Beacon->SetVisibility(EVisibility::HitTestInvisible);
                Beacon->SetRenderTransform(FSlateRenderTransform(FVector2f(
                    FMath::Clamp(float(Screen.X-Beacon->GetDesiredSize().X*.5),10.f,float(Size.X-160)),
                    FMath::Clamp(float(Screen.Y-45),145.f,float(Size.Y-165)))));
            }
        }
    }
    else if (Pawn->PracticeStep==5 && Sim->GuidedLesson>=0)
    {
        const int32 Lesson=Sim->GuidedLesson;
        const auto Binding=[Pawn](const TCHAR* ActionId){return Pawn->Binding(ActionId).GetDisplayName().ToString();};
        FString Keycap=Binding(TEXT("Grab"));
        if (Lesson==0) Keycap=Binding(TEXT("MoveForward"))+TEXT("  ")+Binding(TEXT("MoveLeft"))+TEXT("  ")+Binding(TEXT("MoveBack"))+TEXT("  ")+Binding(TEXT("MoveRight"));
        if (Lesson==4) Keycap=Binding(TEXT("Hood"));
        if (Lesson==7 || Lesson==11 || Lesson>=15) Keycap=Tr(TEXT("MouseLeft"));
        if (Lesson==10) Keycap=Tr(TEXT("Wheel"));
        if (Lesson==14) Keycap=TEXT("Tab");
        Goal=Loc->LessonGoal(Lesson);
        StepControl=Tr(TEXT("TryLesson"))+FString::Printf(TEXT("  %02d   ·   [%s]"),Lesson+1,*Keycap);
    }
    if (!Goal.IsEmpty()) StepControl+=TEXT("    ·    [")+Pawn->Binding(TEXT("Tutorial")).GetDisplayName().ToString()+TEXT("] ")+Tr(TEXT("Pause"));
    UpdateLine(PracticeControl,StepControl);
    UpdateLine(Objective,Goal);
    if (!Goal.IsEmpty() && Banner.Contains(Tr(TEXT("Guide")))) Banner.Empty();
    const double ToxicTime=Sim->ExposureSeconds();
    const bool Narrow=Vessel && Vessel->Visual.bNarrowRisk;
    if (Sim->Profile.bNeedsShower)
        Banner=Prompt(TEXT("Grab"),TEXT("Evacuate5"));
    else if (Vessel && Vessel->bBroken)
        Banner=Prompt(TEXT("Reset"),TEXT("RestoreGlass"))+TEXT("   ·   ")+
            Tr(Vessel->bMechanicalBreak ? TEXT("GlassImpact") : TEXT("Break5"));
    else if (Narrow) Banner=Tr(TEXT("NarrowRisk"));
    else if (ToxicTime>0)
        Banner=Tr(Sim->bHoodOn ? TEXT("GasOutside5") : TEXT("Exposure5"))+FString::Printf(TEXT("   %.1f\u00a0s"),ToxicTime);
    Status->SetColorAndOpacity(Sim->bSaveFailed || Sim->Profile.bNeedsShower || (Vessel && Vessel->bBroken) ||
        Narrow || ToxicTime>0 || (Career && Sim->Worn!=ULabSimSubsystem::FullKit) ? StatusDanger :
        (!Banner.IsEmpty() && Banner==Tr(TEXT("FunnelSpillWarn")) ? StatusWarn : TextPrimary));
    UpdateNotice(StatusCard,Status,Banner);
}

void SLabHudOverlay::SyncTracker()
{
    if (Sim->Mode==ELabMode::ChaosSandbox || !Sim->HasPendingContract())
    {
        if (!TrackedId.IsEmpty()) TrackedId.Reset();
        return;
    }
    const int32 Kit=(Sim->IsDispatch() ? Sim->Dispatch.Used.Num()<<8 : 0) | Sim->Worn | (Sim->Profile.bMortar ? 32 : 0) | (Sim->Profile.bDistiller ? 64 : 0);
    if (TrackedId==Sim->ActiveContract && TrackedKit==Kit && TrackedLanguage==Sim->Profile.Language &&
        bTrackerSmall==Sim->Profile.bTrackerCollapsed) return;
    TrackedId=Sim->ActiveContract;
    TrackedLanguage=Sim->Profile.Language;
    TrackedKit=Kit;
    bTrackerSmall=Sim->Profile.bTrackerCollapsed;
    UpdateLine(TrackTitle,Loc->Text(TrackedId));
    FString Goal,KitText;
    bool Ready=Sim->Worn==ULabSimSubsystem::FullKit;
    if (!bTrackerSmall)
    {
        KitText=Loc->Text(TEXT("Protection"))+FString::Printf(TEXT("   %d / 5"),int32(FMath::CountBits(uint32(Sim->Worn))));
        if (Sim->IsDispatch())
            Goal=TEXT("#")+Sim->Dispatch.CaseId+TEXT("   ·   ")+Loc->Text(TEXT("Reagents"))+
                FString::Printf(TEXT("  %d/%d"),Sim->Dispatch.Used.Num(),Sim->Dispatch.Budget);
        else if (Sim->Mode==ELabMode::Forensic) Goal=Loc->Text(TEXT("Identification"));
        else
        {
            TArray<TSharedPtr<FJsonValue>> Jobs;
            if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Sim->GetContractsJson()),Jobs))
                for (const auto& Value : Jobs)
                {
                    const auto Obj=Value->AsObject();
                    if (Obj->GetStringField(TEXT("id"))!=TrackedId) continue;
                    Goal=FString::Printf(TEXT("%.4g mmol   ·   ≥ %.5g%%"),Obj->GetNumberField(TEXT("target_moles"))*1000.,
                        Obj->GetNumberField(TEXT("min_purity"))*100.);
                    double M=0;
                    if (Obj->TryGetNumberField(TEXT("target_molar"),M)) Goal+=FString::Printf(TEXT("   ·   %.4g mol/L"),M);
                    const bool Mill=Obj->HasField(TEXT("requires_milling"));
                    if (Mill || Obj->HasField(TEXT("target_distillate_ml")))
                    {
                        const auto Device=Mill ? ELabEquipment::Mortar : ELabEquipment::Distiller;
                        KitText+=TEXT("   ·   ")+Loc->Text(Sim->EquipmentLabel(Device))+TEXT("  ")+
                            Loc->Text(Sim->HasEquipment(Device) ? TEXT("Owned") : TEXT("Locked"));
                        Ready &= Sim->HasEquipment(Device);
                    }
                    if (Obj->HasField(TEXT("requires_collection"))) KitText+=TEXT("   ·   ")+Loc->Text(TEXT("FilterStand"));
                    break;
                }
        }
    }
    UpdateLine(TrackGoal,Goal);
    UpdateLine(TrackKit,KitText);
    TrackKit->SetColorAndOpacity(Ready ? StatusSafe : StatusWarn);
}
