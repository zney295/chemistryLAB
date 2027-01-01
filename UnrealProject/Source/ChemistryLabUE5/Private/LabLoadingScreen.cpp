#include "LabLoadingScreen.h"
#include "LabUiStyles.h"
#include "LabFont.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Engine/Texture2D.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"

using namespace LabShell;
class SLoadingMeter final : public SLeafWidget
{
    TSharedPtr<std::atomic<float>,ESPMode::ThreadSafe> Value;
    bool Still=false;
public:
    SLATE_BEGIN_ARGS(SLoadingMeter) {}
        SLATE_ARGUMENT(bool,Still)
        SLATE_ARGUMENT(TSharedPtr<std::atomic<float>>,Progress)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args) { Value=Args._Progress; Still=Args._Still; }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(100,32); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Z,const FWidgetStyle&,bool) const override
    {
        const float P=FMath::Clamp(Value->load(),0.f,1.f);
        const float W=FMath::Max(1.f,float(G.GetLocalSize().X)-126.f);
        auto Rect=[&](float Width){ return G.ToPaintGeometry(FVector2f(Width,4),FSlateLayoutTransform(FVector2f(0,14))); };
        FSlateDrawElement::MakeBox(Out,Z,Rect(W),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,BorderSubtle);
        if (P>0) FSlateDrawElement::MakeGradient(Out,Z+1,Rect(W*P),
            {{FVector2f(0,0),AccentSecondary},{FVector2f(W*P,0),AccentCyan}},Orient_Vertical);
        FSlateDrawElement::MakeText(Out,Z+1,G.ToPaintGeometry(FVector2f(80,32),FSlateLayoutTransform(FVector2f(W+16,2))),
            FString::Printf(TEXT("%d%%"),FMath::RoundToInt(P*100)),LabFont::Get("Bold",16),ESlateDrawEffect::None,TextPrimary);
        const float Angle=Still ? 0.f : float(FMath::Fmod(FPlatformTime::Seconds(),2.))*PI;
        TArray<FVector2f> Arc;
        for (int I=0;I<=24;++I)
            Arc.Emplace(W+107+11*FMath::Cos(Angle+I*.2f),16+11*FMath::Sin(Angle+I*.2f));
        FSlateDrawElement::MakeLines(Out,Z+1,G.ToPaintGeometry(),Arc,ESlateDrawEffect::None,AccentIce,true,2.f);
        return Z+1;
    }
};

TSharedRef<SWidget> LabLoadingScreen(const FString& Tip,bool Reduced,TSharedRef<std::atomic<float>,ESPMode::ThreadSafe> Progress)
{
    static const FSlateRoundedBoxBrush Frost(FLinearColor::White,18.f,FLinearColor::White,.95f);
    auto* Art=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Catalog/Scene_Loading.Scene_Loading"));
    TSharedPtr<FDeferredCleanupSlateBrush> Resource;
    if (Art) Resource=FDeferredCleanupSlateBrush::CreateBrush(Art,FVector2f(1920,1080));
    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(SurfaceBase.CopyWithNewOpacity(1.f))]
        +SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
            [SNew(SImage).Image_Lambda([Resource]{ return FDeferredCleanupSlateBrush::TrySlateBrush(Resource); })]]
        +SOverlay::Slot().VAlign(VAlign_Bottom).Padding(42,30)
        [SNew(SBorder).BorderImage(&Frost).BorderBackgroundColor(SurfaceHud).Padding(30,20)
            [SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[LabText(TEXT("CHEMISTRY LAB 3D"),20,TextPrimary,true,false)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,8,0,10)[LabText(Tip,14,TextSecondary)]
                +SVerticalBox::Slot().AutoHeight()[SNew(SLoadingMeter).Progress(Progress).Still(Reduced)]]];
}
