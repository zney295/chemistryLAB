#include "LabNotificationOverlay.h"
#include "LabGameFeel.h"
#include "LabUiComponents.h"
#include "LabLocalizationSubsystem.h"
#include "LabSimSubsystem.h"
#include "Widgets/SBoxPanel.h"

using namespace LabShell;

void SLabNotificationOverlay::Construct(const FArguments& Args)
{
    SetVisibility(EVisibility::HitTestInvisible);
    Safety=LabText(FString(),12,StatusDanger,true);
    Safety->SetWrapTextAt(300.f);
    Safety->SetVisibility(EVisibility::Collapsed);
    ChildSlot[SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()
        [SAssignNew(SafetyCard,SBorder).BorderImage(&Tile).BorderBackgroundColor(SurfaceBase).Padding(14,10)
            .Visibility(EVisibility::Collapsed)
            [Safety.ToSharedRef()]]
        +SVerticalBox::Slot().AutoHeight()[SAssignNew(Stack,SVerticalBox)]];
}

void SLabNotificationOverlay::Advance(ULabSimSubsystem& Sim,ULabLocalizationSubsystem& Loc,float Dt,bool Practice,float LayoutScale)
{
    // Live risks never enter the timed queue. Keep them visible even after turning away.
    if (Flags!=Sim.ActiveHazards || Language!=Sim.Profile.Language)
    {
        if (Flags!=Sim.ActiveHazards && Sim.ActiveHazards!=0) SafetyAge=0.f;
        Flags=Sim.ActiveHazards;
        Language=Sim.Profile.Language;
        const TCHAR* Keys[]={TEXT("Toxic"),TEXT("Flammable"),TEXT("Oxidizer"),TEXT("Hot"),TEXT("Corrosive")};
        TArray<FString> Risks;
        for (int32 Bit=0;Bit<UE_ARRAY_COUNT(Keys);++Bit)
            if (Flags & (1<<Bit)) Risks.Add(Loc.Text(Keys[Bit]));
        Safety->SetText(FText::FromString(FString::Join(Risks,TEXT("   ·   "))));
        Safety->SetVisibility(Risks.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
        SafetyCard->SetVisibility(Safety->GetVisibility());
        if (LayoutScale>0.f) SlatePrepass(LayoutScale);
    }
    if (Flags!=0)
    {
        SafetyAge=FMath::Min(1.f,SafetyAge+Dt);
        const float Pop=Sim.Profile.bReducedMotion ? 1.f : LabFeelMath::EaseOutBack(SafetyAge/.20f,1.35f);
        SafetyCard->SetRenderTransformPivot(FVector2D(.5f,.5f));
        SafetyCard->SetRenderTransform(FSlateRenderTransform(FScale2D(FMath::Lerp(.92f,1.f,Pop))));
    }
    const auto Visibility=Practice ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
    if (Stack->GetVisibility()!=Visibility) Stack->SetVisibility(Visibility);
    if (Practice) return;
    for (int32 I=VisibleToasts.Num()-1;I>=0;--I)
    {
        auto& Item=VisibleToasts[I];
        Item.Age+=Dt;
        if (Item.Age>=3.6f)
        {
            Stack->RemoveSlot(Item.Widget.ToSharedRef());
            VisibleToasts.RemoveAt(I);
        }
        else
        {
            const bool Quiet=Sim.Profile.bReducedMotion;
            Item.Widget->SetRenderOpacity(Quiet ? 1.f : FMath::Min3(1.f,Item.Age/.16f,(3.6f-Item.Age)/.16f));
            Item.Widget->SetRenderTransformPivot(FVector2D(1.f,.5f));
            if (Quiet) Item.Widget->SetRenderTransform(FSlateRenderTransform());
            else
            {
                const float Pop=LabFeelMath::EaseOutBack(Item.Age/.22f,1.35f);
                const float Slide=(1.f-LabFeelMath::EaseOutCubic(Item.Age/.20f))*16.f;
                Item.Widget->SetRenderTransform(FSlateRenderTransform(FScale2D(FMath::Lerp(.94f,1.f,Pop)),FVector2D(Slide,0.f)));
            }
        }
    }
    while (VisibleToasts.Num()<2 && !Sim.Notices.IsEmpty())
    {
        const auto Next=MoveTemp(Sim.Notices[0]);
        Sim.Notices.RemoveAt(0);
        Sim.Notices.RemoveAll([&](const FLabNotice& N){ return N.Message==Next.Message; });
        if (VisibleToasts.ContainsByPredicate([&](const FToast& N){ return N.Message==Next.Message; })) continue;
        const FLinearColor Colors[]={StatusSafe,TextPrimary,StatusWarn,StatusDanger,AccentPrimary,StatusDanger};
        if (Next.Kind==ELabNotice::Achievement) Sim.UiSound(ELabUiSound::Achievement);
        auto Toast=Card(LabText(Next.Message,12,Colors[int32(Next.Kind)],true),false,FMargin(14,10));
        Toast->SetRenderOpacity(Sim.Profile.bReducedMotion ? 1.f : 0.f);
        VisibleToasts.Add(FToast{Next.Message,Toast});
        Stack->AddSlot().AutoHeight().Padding(0,6,0,0)[Toast];
    }
}
