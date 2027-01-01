#include "LabUiComponents.h"
#include "LabMenuOverlay.h"
#include "LabFont.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

namespace LabShell
{
FString Quantity(double Value,const TCHAR* Unit)
{
    // Use three significant digits, switching to scientific notation for trace amounts.
    const double Magnitude=FMath::Abs(Value);
    if (Magnitude>=1000. || (Magnitude>0 && Magnitude<.01)) return FString::Printf(TEXT("%.2e\u00a0%s"),Value,Unit);
    const int32 Precision=
        Magnitude>=100 ? 0 : Magnitude>=10 ? 1 :
        Magnitude>=1 || Magnitude==0 ? 2 : Magnitude>=.1 ? 3 : 4;
    return FString::Printf(TEXT("%.*f"),Precision,Value)+TEXT("\u00a0")+Unit;
}

class SLabPhSpectrum final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLabPhSpectrum) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) {}
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(280,6); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Layer,const FWidgetStyle&,bool) const override
    {
        TArray<FSlateGradientStop> Stops;
        for (int32 I=0;I<7;++I) Stops.Emplace(FVector2f(Geo.GetLocalSize().X*I/6.f,0),PhGradient[I]);
        FSlateDrawElement::MakeGradient(Out,Layer,Geo.ToPaintGeometry(),MoveTemp(Stops),Orient_Vertical,ESlateDrawEffect::None,FVector4f(3));
        return Layer;
    }
};

TSharedRef<SWidget> PhScale(TSharedPtr<SBox>& Marker)
{
    return SNew(SBox).WidthOverride(280).HeightOverride(12)[SNew(SOverlay)
        +SOverlay::Slot().VAlign(VAlign_Center)[SNew(SBox).HeightOverride(6)[SNew(SLabPhSpectrum)]]
        +SOverlay::Slot().HAlign(HAlign_Left)[SAssignNew(Marker,SBox).HAlign(HAlign_Right)
            [SNew(SBox).WidthOverride(2)[Backdrop(TextPrimary)]]]];
}

void SetPh(const TSharedPtr<SBox>& Marker,double Value)
{
    Marker->SetWidthOverride(2.f+278.f*FMath::Clamp(float(Value)/14.f,0.f,1.f));
}

// Compare each laid-out label to its own allocation. Text inside scroll boxes
// can be off-screen by design, so record candidates for visual review.
void MeasureLabText(const TSharedRef<SWidget>& W,int32& Labels,FString& Findings)
{
    if (!W->GetVisibility().IsVisible()) return;
    if (W->GetType()==FName("STextBlock"))
    {
        const auto Size=W->GetCachedGeometry().GetLocalSize();
        const auto Desired=W->GetDesiredSize();
        const FString Value=StaticCastSharedRef<STextBlock>(W)->GetText().ToString();
        if (!Value.IsEmpty() && Size.X>0 && Size.Y>0)
        {
            ++Labels;
            if (Desired.X>Size.X+3 || Desired.Y>Size.Y+3 || Value.Contains(TEXT("\ufffd")) || Value.Contains(TEXT("\u25a1")))
                Findings+=FString::Printf(TEXT("\t%.0fx%.0f/%.0fx%.0f %s"),Desired.X,Desired.Y,Size.X,Size.Y,
                    *Value.Left(80).Replace(TEXT("\n"),TEXT(" ")).Replace(TEXT("\t"),TEXT(" ")));
        }
    }
    if (auto* Children=W->GetChildren())
        for (int32 I=0;I<Children->Num();++I) MeasureLabText(Children->GetChildAt(I),Labels,Findings);
}

FString SearchKey(const FString& Value)
{
    FString Result;
    const FString Subscripts(TEXT("₀₁₂₃₄₅₆₇₈₉"));
    const FString Superscripts(TEXT("⁰¹²³⁴⁵⁶⁷⁸⁹"));
    for (TCHAR C : Value)
    {
        int32 Index;
        if (Subscripts.FindChar(C,Index) || Superscripts.FindChar(C,Index)) C=TCHAR('0'+Index);
        if (!FChar::IsWhitespace(C)) Result.AppendChar(FChar::ToLower(C));
    }
    return Result;
}

TSharedRef<SWidget> Badge(const FString& Text,FLinearColor Color)
{
    static const FSlateRoundedBoxBrush Pill(FLinearColor::White,5.f);
    return SNew(SBorder).BorderImage(&Pill).BorderBackgroundColor(SurfaceInput)
        .Padding(9,4)[LabText(Text,11,Color,true,false)];
}

TSharedRef<SWidget> Meter(float Fraction,FLinearColor Color)
{
    const float Value=FMath::Clamp(Fraction,0.f,1.f);
    return SNew(SBox).HeightOverride(5)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(Value)[Backdrop(Color)]
        +SHorizontalBox::Slot().FillWidth(1.f-Value)[Backdrop(BorderSubtle)]];
}

TSharedRef<SWidget> Card(TSharedRef<SWidget> Content,bool Selected,FMargin Padding)
{
    static const FSlateRoundedBoxBrush Active(FLinearColor::White,8.f,BorderFocus,1.5f);
    return SNew(SBorder).BorderImage(Selected ? &Active : &CardFace)
        .BorderBackgroundColor(Selected ? SurfaceActiveAlt : SurfaceElevated).Padding(Padding)[Content];
}

TSharedRef<SWidget> LightCard(TSharedRef<SWidget> Content,FMargin Padding,bool Paper)
{
    static const FSlateRoundedBoxBrush IvoryBrush(FLinearColor::White,8.f,PaperRule,1.f);
    static const FSlateRoundedBoxBrush GraphBrush(FLinearColor::White,8.f,GraphAxis,1.f);
    return SNew(SBorder).BorderImage(Paper ? &GraphBrush : &IvoryBrush)
        .BorderBackgroundColor(Paper ? GraphPaper : LightPaper).Padding(Padding)[Content];
}

TSharedRef<SWidget> EmptyState(const FString& Message)
{
    return Card(LabText(Message,13,TextSecondary),false,FMargin(20,30));
}

TSharedRef<SWidget> Confirm(const FString& Message,TSharedRef<SWidget> Cancel,TSharedRef<SWidget> Accept)
{
    return Card(SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)[LabText(Message,13,StatusWarn,true)]
        +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().Padding(0,0,6,0)[Cancel]
            +SHorizontalBox::Slot()[Accept]]);
}
}

TSharedRef<SWidget> SLabMenuOverlay::SearchField(const FString& Hint,const FString& Query,TFunction<void(FString)> Change)
{
    using namespace LabShell;
    auto Field=SNew(SEditableTextBox).Style(ResponseFieldStyle()).Font(LabFont::Get("Regular",13))
        .Padding(FMargin(42,10,44,10)).Text(FText::FromString(Query)).AccessibleText(FText::FromString(Hint))
        .OnTextChanged_Lambda([Change](const FText& Value){ Change(Value.ToString()); });
    return SNew(SOverlay)
        +SOverlay::Slot()[Field]
        +SOverlay::Slot().VAlign(VAlign_Center).Padding(42,0,44,0)
            [SNew(SBox).Clipping(EWidgetClipping::ClipToBounds)
                .Visibility_Lambda([Field]{
                    return Field->GetText().IsEmpty() && !Field->HasFocusedDescendants() && !Field->HasKeyboardFocus()
                        ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
                })[LabText(Hint,13,TextMuted,false,false)]]
        +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(14,0)
            [SNew(SBox).Visibility(EVisibility::HitTestInvisible)[Icon(TEXT("search"),18,TextSecondary)]]
        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(5,0)
            [SNew(SLabRailButton).ButtonStyle(ActionStyle(false,true)).ContentPadding(FMargin(8))
                .Cursor(EMouseCursor::Hand)
                .Visibility_Lambda([Field]{ return Field->GetText().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
                .OnClicked_Lambda([Field]{ Field->SetText(FText::GetEmpty()); return FReply::Handled().SetUserFocus(Field); })
                [Icon(TEXT("x"),16,TextSecondary)]];
}
