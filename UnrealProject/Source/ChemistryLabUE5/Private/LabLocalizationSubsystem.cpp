#include "LabLocalizationSubsystem.h"
#include "LabLoadingScreen.h"
#include "LabSimSubsystem.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "MoviePlayer.h"
#include <atomic>
#include "ShaderPipelineCache.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "LabFont.h"
#include "LabPalette.h"
#include "Engine/GameInstance.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

void ULabLocalizationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    TipIndex=FMath::RandRange(0,7);
    Collection.InitializeDependency<ULabSimSubsystem>();
    for (const FString& Dir : {FPaths::ProjectContentDir()/TEXT("Data"), FPaths::ProjectDir()/TEXT("Data"),
                               FPaths::LaunchDir()/TEXT("ChemistryLabUE5/Content/Data")})
    {
        FString Json;
        TSharedPtr<FJsonObject> Root;
        if (!FFileHelper::LoadFileToString(Json,*(Dir/TEXT("localization.json"))) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root) || !Root ||
            !Root->HasTypedField<EJson::Object>(TEXT("en"))) continue;
        for (const auto& Lang : Root->Values)
            if (Lang.Value->Type == EJson::Object)
                for (const auto& Entry : Lang.Value->AsObject()->Values)
                    Tables.FindOrAdd(FString(*Lang.Key)).Add(FString(*Entry.Key),Entry.Value->AsString());
        break;
    }
    const FString Saved = GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.Language;
    if (Tables.Contains(Saved)) Current = Saved;
#if WITH_EDITOR
    // The review uses a disposable profile. Match the loading tip to the review locale.
    if (!GIsEditor && FParse::Param(FCommandLine::Get(),TEXT("LabNeonReview")) && Tables.Contains(TEXT("vi")))
        Current=TEXT("vi");
#endif
    if (!GIsEditor && !IsRunningCommandlet() && FApp::CanEverRender() && IsMoviePlayerEnabled())
    {
        FCoreUObjectDelegates::PreLoadMap.AddUObject(this,&ULabLocalizationSubsystem::BeginLoading);
        FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this,&ULabLocalizationSubsystem::EndLoading);
    }
}

FString ULabLocalizationSubsystem::Text(const FString& Key) const
{
    if (const auto* Table = Tables.Find(Current))
        if (const auto* Value = Table->Find(Key)) return *Value;
    if (const auto* Table = Tables.Find(TEXT("en")))
        if (const auto* Value = Table->Find(Key)) return *Value;
    return Key;
}

void ULabLocalizationSubsystem::Select(const FString& Code)
{
    Current = Tables.Contains(Code) ? Code : TEXT("en");
    auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    Sim->Profile.Language = Current;
    Sim->SaveProfile();
}

void ULabLocalizationSubsystem::Deinitialize()
{
    FCoreUObjectDelegates::PreLoadMap.RemoveAll(this);
    FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
    Preload.Reset();
    Super::Deinitialize();
}

FString ULabLocalizationSubsystem::LoadingTip() const
{
    return Text(FString::Printf(TEXT("Tip%d"),TipIndex+1));
}

void ULabLocalizationSubsystem::BeginLoading(const FString& Map)
{
    if (!GetMoviePlayer() || !UAssetManager::IsInitialized() || !Map.Contains(TEXT("L_ChemistryLab"))) return;
    // Keep the same localized tip through the movie player and first rendered frame.
    TipIndex=(TipIndex+1)%8;
    FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Fast);
    TArray<FSoftObjectPath> Paths;
    Paths.Emplace(TEXT("/Game/Art/Arms/SK_ChemistArms_UE5.SK_ChemistArms_UE5"));
    for (const TCHAR* Clip : {TEXT("AMB_LabHum"),TEXT("SFX_PhBeep"),TEXT("SFX_GlassClink"),
        TEXT("SFX_CapUnscrew"),TEXT("SFX_DropDrip"),TEXT("SFX_HazardAlarm"),TEXT("SFX_PourLiquid")})
        Paths.Emplace(FString::Printf(TEXT("/Game/Audio/%s.%s"),Clip,Clip));
    Preload = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
    // The loading thread only reads immutable text and atomic progress.
    auto Progress = MakeShared<std::atomic<float>,ESPMode::ThreadSafe>(0.f);
    if (Preload)
    {
        Preload->BindUpdateDelegate(FStreamableUpdateDelegate::CreateLambda(
            [Progress](TSharedRef<FStreamableHandle> Handle){ Progress->store(Handle->GetProgress()); }));
        Preload->BindCompleteDelegate(FStreamableDelegate::CreateLambda([Progress]{ Progress->store(1.f); }));
    }
    FLoadingScreenAttributes Screen;
    Screen.bMoviesAreSkippable = false;
    Screen.MinimumLoadingScreenDisplayTime=1.2f;
    Screen.WidgetLoadingScreen=LabLoadingScreen(LoadingTip(),
        GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion,Progress);
    GetMoviePlayer()->SetupLoadingScreen(Screen);
    UE_LOG(LogTemp,Display,TEXT("Lab loading screen prepared for %s"),*Map);
}

void ULabLocalizationSubsystem::EndLoading(UWorld* World)
{
    if (!Preload) return;
    FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Background);
    Preload.Reset();
}

FString ULabLocalizationSubsystem::LessonGoal(int32 Lesson) const
{
    static const TCHAR* Goals[]={TEXT("Movement"),TEXT("Goal1"),TEXT("Goal2"),TEXT("Goal3"),TEXT("Hood"),
        TEXT("Tare"),TEXT("Heat"),TEXT("TransferPipette"),TEXT("FilterHint"),TEXT("Grind"),
        TEXT("Distiller"),TEXT("Burette NaOH"),TEXT("Drawer"),TEXT("ContractDesk"),TEXT("ViewJob"),
        TEXT("TubeBrush"),TEXT("Digital pH Probe"),TEXT("Colorimeter"),TEXT("Thermometer"),TEXT("Heat")};
    FString Goal=Text(Goals[FMath::Clamp(Lesson,0,19)]);
    if (Lesson==7) Goal+=TEXT("   ·   5\u00A0mL");
    if (Lesson==10) Goal+=TEXT("   ·   ")+Text(TEXT("Target"))+TEXT("   ±5\u00A0mL");
    if (Lesson==11) Goal+=TEXT("   ·   0.05\u00A0mL");
    if (Lesson==15) Goal+=TEXT("   →   ")+Text(TEXT("TestTube"));
    if (Lesson>=16 && Lesson<=18) Goal+=TEXT("   ·   H₂O");
    if (Lesson==19) Goal+=TEXT("   ·   ")+Text(TEXT("FlameTest"));
    return Goal;
}
