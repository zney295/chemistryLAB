#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SLabNotificationOverlay final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SLabNotificationOverlay) {}
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    // Headless queue tests have no viewport to lay out.
    void Advance(class ULabSimSubsystem& Sim,class ULabLocalizationSubsystem& Loc,float Dt,bool Practice,float LayoutScale=0.f);
private:
#if WITH_EDITOR
    friend class ALabChemistCharacter;
#endif
    TSharedPtr<class SVerticalBox> Stack;
    TSharedPtr<class SBorder> SafetyCard;
    TSharedPtr<class STextBlock> Safety;
    float SafetyAge=0;
    struct FToast
    {
        FString Message;
        TSharedPtr<SWidget> Widget;
        float Age=0;
    };
    TArray<FToast> VisibleToasts;
    int32 Flags=INDEX_NONE;
    FString Language;
};
