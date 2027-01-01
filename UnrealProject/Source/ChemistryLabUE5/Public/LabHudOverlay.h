#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SLabHudOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SLabHudOverlay) {}
        SLATE_ARGUMENT(class APlayerController*, Owner)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    void Tick(const FGeometry& Geometry, double Now, float Dt) override;
private:
#if WITH_EDITOR
    friend class ALabChemistCharacter;
#endif
    EVisibility HudVisibility() const;
    TWeakObjectPtr<class APlayerController> Controller;
    TWeakObjectPtr<class ALabChemistCharacter> Chemist;
    TWeakObjectPtr<class ULabSimSubsystem> Sim;
    TWeakObjectPtr<class ULabLocalizationSubsystem> Loc;
    TSharedPtr<class SBorder> Telemetry;
    TSharedPtr<class SBox> LivePlot;
    int32 PlotVessel=INDEX_NONE, PlotIndicator=0;
    double PlotVolume=-1;
    uint32 PlotEpoch=0;
    TSharedPtr<SWidget> EquationCard, StatusCard, ActionRow, PrimaryAction, SecondaryAction, ToolCard, CreditChip;
    TSharedPtr<class STextBlock> Title, Reading, Inspector, Hood, Equation, ToolLabel, Status, PromptText;
    TArray<TSharedPtr<class FDeferredCleanupSlateBrush>> StatusIcons;
    TSharedPtr<class STextBlock> Protection,Health,Credits;
    TSharedPtr<class SBox> PhTrack, PhMarker, Beacon;
    TSharedPtr<class STextBlock> ActionKey, ActionName, Objective, PracticeControl, Locator;
    TWeakObjectPtr<class ALabDirectToolActor> WaterBottle;
    TArray<TSharedPtr<class SBorder>> Ticks, Badges;
    TArray<TSharedPtr<class STextBlock>> RiskLabels;
    FString LastRaw, Formatted;
    FString TrackedId, TrackedLanguage;
    int32 TrackedKit=INDEX_NONE;
    bool bTrackerSmall=false;
    TSharedPtr<class SVerticalBox> Tracker;
    TSharedPtr<class STextBlock> TrackTitle, TrackGoal, TrackKit;
    void SyncTracker();
    int32 CacheId = INDEX_NONE;
    TSharedPtr<class SLabNotificationOverlay> Notifications;
    double NextParse = 0;
    TSharedPtr<class SScrollBox> SpeciesScroll;
    TSharedPtr<class SVerticalBox> SpeciesRows;
    TArray<TSharedPtr<class STextBlock>> SpeciesCells;
    int32 SpeciesCount=0;
};
