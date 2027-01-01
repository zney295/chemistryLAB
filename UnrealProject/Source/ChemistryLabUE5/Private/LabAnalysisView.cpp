#include "LabMenuOverlay.h"
#include "LabChemistCharacter.h"
#include "LabVesselActor.h"
#include "LabSimSubsystem.h"
#include "LabLocalizationSubsystem.h"
#include "LabUiComponents.h"
#include "LabFont.h"
#include "LabTypography.h"
#include "EngineUtils.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Rendering/DrawElements.h"

using namespace LabShell;

namespace
{
class SLabPlot final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLabPlot) {}
        SLATE_ARGUMENT(FLabCurve, Curve)
        SLATE_ARGUMENT(bool, Titration)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Data=Args._Curve;
        Titration=Args._Titration;
    }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(640,296); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Layer,const FWidgetStyle&,bool) const override
    {
        const FVector2f Size(Geo.GetLocalSize());
        const float X=48,Y=20,W=Size.X-82,H=Size.Y-68;
        if (W<50 || H<40) return Layer;
        // Scientific light graph paper background matching Figma 11 & 12.
        FSlateDrawElement::MakeBox(Out,Layer,Geo.ToPaintGeometry(),FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,GraphPaper);
        const float Min=Titration ? 0 : 380;
        const float Max=Titration ? FMath::Max(1.f,Data.Points.IsEmpty() ? 1.f : Data.Points.Last().X) : 750;
        const float Top=Titration ? 14.f : 2.5f;
        auto Point=[&](float A,float B){ return FVector2f(X+W*(A-Min)/(Max-Min),Y+H*(1-FMath::Clamp(B/Top,0.f,1.f))); };
        auto Line=[&](FVector2f A,FVector2f B,FLinearColor Tint,float Width=1.f){
            FSlateDrawElement::MakeLines(Out,Layer+2,Geo.ToPaintGeometry(),TArray<FVector2f>{A,B},ESlateDrawEffect::None,Tint,true,Width);
        };
        auto Tick=[&](FVector2f At,const FString& Text,FLinearColor Color=GraphMuted) {
            FSlateDrawElement::MakeText(Out,Layer+5,Geo.ToPaintGeometry(FVector2f(90,18),FSlateLayoutTransform(At)),
                Text,LabFont::Get("Regular",10),ESlateDrawEffect::None,Color);
        };
        if (Titration && Data.High>Data.Low)
        {
            const FVector2f Start=Point(Min,Data.High);
            FSlateDrawElement::MakeBox(Out,Layer+1,Geo.ToPaintGeometry(FVector2f(W,H*(Data.High-Data.Low)/Top),
                FSlateLayoutTransform(Start)),FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
                ESlateDrawEffect::None,GraphBadge.CopyWithNewOpacity(.65f));
        }
        const int32 Rows=Titration ? 7 : 5;
        for (int32 I=0;I<=Rows;++I)
        {
            const float Value=Top*I/Rows;
            Line(Point(Min,Value),Point(Max,Value),I==0 ? GraphAxis : GraphGrid,I==0 ? 1.4f : 1.f);
            Tick(Point(Min,Value)-FVector2f(33,8),Titration ? FString::FromInt(int32(Value)) : FString::Printf(TEXT("%.1f"),Value));
        }
        for (int32 I=0;I<=5;++I)
        {
            const float Value=Min+(Max-Min)*I/5;
            Line(Point(Value,0),Point(Value,Top),I==0 ? GraphAxis : GraphGrid,I==0 ? 1.4f : 1.f);
            Tick(Point(Value,0)+FVector2f(-13,12),Titration ? FString::Printf(TEXT("%.2f"),Value) : FString::FromInt(int32(Value)));
        }
        Tick({4,-5},Titration ? TEXT("pH") : TEXT("AU"),GraphInk);
        Tick({Size.X-28,Size.Y-17},Titration ? TEXT("mL") : TEXT("nm"),GraphInk);
        if (!Titration)
        {
            const uint32 Colors[]={0x6523B5,0x4842E8,0x1689F0,0x09B7A1,0x5AC954,0xF5DC3B,0xF57A22,0xE33834,0x84223B};
            TArray<FSlateGradientStop> Stops;
            for (int32 I=0;I<9;++I) Stops.Emplace(FVector2f(W*I/8.f,0),Swatch(Colors[I]));
            FSlateDrawElement::MakeGradient(Out,Layer+3,Geo.ToPaintGeometry(FVector2f(W,5),
                FSlateLayoutTransform(FVector2f(X,Y+H+3))),MoveTemp(Stops),Orient_Vertical,ESlateDrawEffect::None,FVector4f(2));
        }
        TArray<FVector2f> Series;
        for (const auto& P : Data.Points) Series.Add(Point(P.X,P.Y));
        if (Series.Num()==1) Line(Series[0]-FVector2f(2,0),Series[0]+FVector2f(2,0),GraphCurve,4);
        if (Series.Num()>1)
            FSlateDrawElement::MakeLines(Out,Layer+4,Geo.ToPaintGeometry(),MoveTemp(Series),ESlateDrawEffect::None,GraphCurve,true,2.6f);
        const float Marker=Titration ? Data.Endpoint : Data.Peak;
        if (Marker>=Min && Marker<=Max)
        {
            const auto Mark=Point(Marker,Titration ? Top : Data.Height);
            Line(Mark,Point(Marker,0),AccentSecondary,1.6f);
            Line(Mark-FVector2f(3.5f,0),Mark+FVector2f(3.5f,0),GraphCurve,7);
            Tick({Mark.X+(Mark.X>X+W-85 ? -70 : 8),FMath::Max(0.f,Mark.Y-18)},
                Titration ? FString::Printf(TEXT("%.3f\u00A0mL"),Marker) : FString::Printf(TEXT("%.0f\u00A0nm"),Marker),GraphInk);
        }
        return Layer+5;
    }
private:
    FLabCurve Data;
    bool Titration=false;
};
}

TSharedRef<SWidget> LabShell::TitrationInset(const FLabCurve& Curve)
{
    return SNew(SLabPlot).Curve(Curve).Titration(true);
}

void SLabMenuOverlay::Desk()
{
    auto Tabs=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,0,0,14)[Tabs];
    const FString Titles[]={TEXT("UV–Vis"),Tr(TEXT("Titration")),Tr(TEXT("SampleReport"))};
    for (int32 I=0;I<3;++I)
        Tabs->AddSlot().Padding(2,0)[Button(Titles[I],[this,I]{ AnalysisTab=I; Refresh(); },AnalysisTab==I,FString(),INDEX_NONE,EButtonRole::Tab)];
    if (AnalysisTab==2)
    {
        if (Sim->HasPendingContract())
            Body->AddSlot().AutoHeight()[PrimaryButton(Tr(TEXT("Evaluate"))+TEXT("   ·   ")+Loc->Text(Sim->ActiveContract),
                [this]{ Navigate(ELabPage::Career); })];
        SampleReport();
        return;
    }
    TArray<ALabVesselActor*> Samples;
    for (TActorIterator<ALabVesselActor> It(Chemist->GetWorld());It;++It)
        if (It->VesselId!=INDEX_NONE && It->Visual.LiquidVolumeLitres>0) Samples.Add(*It);
    Samples.Sort([](const ALabVesselActor& A,const ALabVesselActor& B){return A.VesselId<B.VesselId;});
    if (Samples.IsEmpty()) { Label(Tr(TEXT("NoSample"))); return; }
    int32 Index=Samples.IndexOfByPredicate([this](const auto* V){return V->VesselId==Sim->AnalysisVessel;});
    if (Index==INDEX_NONE) Index=0;
    const auto* V=Samples[Index];
    Sim->AnalysisVessel=V->VesselId;
    auto Select=SNew(SHorizontalBox);
    Body->AddSlot().AutoHeight().Padding(0,0,0,12)[Select];
    const auto Step=[this,Select](int32 Id,const FString& Arrow){
        Select->AddSlot().AutoWidth()[Button(Arrow,[this,Id]{Sim->AnalysisVessel=Id; Refresh();})];
    };
    Step(Samples[(Index+Samples.Num()-1)%Samples.Num()]->VesselId,TEXT("‹"));
    const FString Name=Loc->Text(V->VesselName)+FString::Printf(TEXT("   #%d    ·    %.2f\u00A0mL    ·    pH %.3f"),
        V->VesselId,V->Visual.LiquidVolumeLitres*1000.,V->Visual.Ph);
    Select->AddSlot().FillWidth(1).Padding(14,0).VAlign(VAlign_Center)[LabText(Name,14,TextFormula,true)];
    Step(Samples[(Index+1)%Samples.Num()]->VesselId,TEXT("›"));
    FLabCurve Curve;
    const bool Ph=AnalysisTab==1;
    if (!Sim->ReadCurve(V->VesselId,Ph,Curve,true)) { Label(Tr(TEXT("Unavailable"))); return; }
    auto Plot=SNew(SVerticalBox);
    Body->AddSlot().AutoHeight()[Card(Plot)];
    auto Header=SNew(SHorizontalBox);
    Plot->AddSlot().AutoHeight()[Header];
    if (Ph)
    {
        FString Result=FString::Printf(TEXT("%d    ·    mL / pH"),Curve.Points.Num());
        if (Curve.Endpoint>=0) Result+=FString::Printf(TEXT("    ·    ΔpH/ΔV  %.3g    ·    %.3f\u00A0mL"),Curve.Slope,Curve.Endpoint);
        Header->AddSlot().FillWidth(1).VAlign(VAlign_Center)[LabText(Result,14,TextPrimary,true)];
        Header->AddSlot().AutoWidth()[Button(Tr(Curve.Recording ? TEXT("ClearPlot") : TEXT("StartPlot")),
            [this,Start=!Curve.Recording]{Sim->RecordCurve(Sim->AnalysisVessel,Start); Refresh();},!Curve.Recording)];
    }
    else
    {
        FString Peak=TEXT("A   0.000 AU");
        if (Curve.Height>0)
        {
            if (Curve.Peak<=380 || Curve.Peak>=750)
                Peak=FString::Printf(TEXT("λmax %s %.0f\u00A0nm    ·    A(%.0f)   %.4g\u00A0AU"),
                    Curve.Peak<=380 ? TEXT("≤") : TEXT("≥"),Curve.Peak,Curve.Peak,Curve.Height);
            else Peak=FString::Printf(TEXT("λmax   %.0f\u00A0nm      ·      Amax   %.4g\u00A0AU"),Curve.Peak,Curve.Height);
        }
        Header->AddSlot().FillWidth(1)[LabText(Peak,15,TextPrimary,true)];
        if (Curve.Height>2.5f) Header->AddSlot().AutoWidth().Padding(0,0,8,0)[Badge(TEXT("> 2.5 AU"),StatusWarn)];
        Header->AddSlot().AutoWidth()[Badge(TEXT("380 – 750 nm"),AccentPrimary)];
    }
    Plot->AddSlot().AutoHeight().Padding(0,10,0,0)[LightCard(SNew(SLabPlot).Curve(Curve).Titration(Ph),FMargin(10),true)];
    if (!Ph)
    {
        Label(Tr(TEXT("ReferenceBands"))+TEXT("    ·    nm"));
        TArray<FString> Row;
        for (const FString& Line : Sim->ReferenceBands())
        {
            FString Formula,Bands;
            if (!Line.Split(TEXT("   "),&Formula,&Bands)) continue;
            const auto Pretty=LabTypography::Format(TCHAR_TO_UTF8(*Formula));
            Row.Add(FString(UTF8_TO_TCHAR(Pretty.c_str()))+TEXT("   ")+Bands);
            if (Row.Num()==4) { Label(FString::Join(Row,TEXT("      ·      "))); Row.Reset(); }
        }
        if (Row.Num()) Label(FString::Join(Row,TEXT("      ·      ")));
    }
    else
    {
        if (Curve.Indicator)
            Label(Tr(*FString::Printf(TEXT("Dye%d"),Curve.Indicator))+
                FString::Printf(TEXT("    ·    pH %.1f – %.1f"),Curve.Low,Curve.High));
        auto Help=LabText(Tr(TEXT("PlotHelp")),13,TextSecondary,false,false);
        Help->SetWrapTextAt(764.f);
        Body->AddSlot().AutoHeight().Padding(4,9)[Help];
    }
}
