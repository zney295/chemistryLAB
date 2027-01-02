#include "LabSimSubsystem.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_EDITOR
FString ULabSimSubsystem::Phase3TestProfile()
{
    FString Run;
    if (!FParse::Value(FCommandLine::Get(),TEXT("LabPhase3Run="),Run) ||
        !Run.StartsWith(TEXT("P3Game-")) || Run!=FPaths::MakeValidFileName(Run)) return FString();
    return FPaths::ProjectSavedDir() / TEXT("Automation") / Run / TEXT("Phase3Profile.json");
}
#endif

static FString LabProfilePath()
{
    if (!GIsEditor && FParse::Param(FCommandLine::Get(),TEXT("LabRCReview")))
        return FPaths::ProjectSavedDir()/TEXT("LabRC/ReviewProfile.json");
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(),TEXT("LabPhase3Test")) || FParse::Param(FCommandLine::Get(),TEXT("LabPhase4Test")))
        return ULabSimSubsystem::Phase3TestProfile();
    if (FParse::Param(FCommandLine::Get(),TEXT("LabSettingsTest")))
        return FPaths::ProjectSavedDir() / TEXT("Automation/SettingsProfile.json");
    if (FParse::Param(FCommandLine::Get(), TEXT("LabVisualReview")) ||
        FParse::Param(FCommandLine::Get(), TEXT("LabHighBenchmark")) ||
        FParse::Param(FCommandLine::Get(), TEXT("LabProgressTest")))
        return FPaths::ProjectSavedDir() / TEXT("Automation/LabUserProfile.json");
#endif
#if LAB_DEMO_BUILD
    return FPaths::ProjectSavedDir() / TEXT("Demo/LabUserProfile.json");
#else
    return FPaths::ProjectSavedDir() / TEXT("LabUserProfile.json");
#endif
}

void ULabSimSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    LoadTemplate();
    InitUiAudio();
    if (!GIsEditor && FParse::Param(FCommandLine::Get(),TEXT("LabRCReview"))) return;
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("LabVisualReview")) ||
        FParse::Param(FCommandLine::Get(), TEXT("LabProgressTest"))) return;
#endif
    if (!FPaths::FileExists(LabProfilePath()) && !GIsEditor)
    {
        Mode=Profile.Mode=ELabMode::Synthesis;
#if LAB_DEMO_BUILD
        Profile.SpecialTickets=1;
#endif
    }
    if (LoadProfile())
    {
        CheckAchievements();
        Notices.Reset();
    }
}

bool ULabSimSubsystem::SaveProfile()
{
    if (!bSpecialRoom && GuidedLesson==INDEX_NONE) Profile.Mode = Mode;
    Profile.EquippedKit = Worn & (Profile.ProtectiveKit | (Profile.bRespirator ? 16 : 0));
    Profile.Keys.Reset();
    for (const auto& Pair : CustomKeybinds)
        Profile.Keys.Add(Pair.Key.ToString(),Pair.Value.GetFName().ToString());
    FString Json;
    const FString Path = LabProfilePath();
    if (!Path.IsEmpty()) IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    const FString Temp = Path + TEXT(".tmp");
    if (bProtectSave)
    {
#if WITH_EDITOR
        if (!bReviewReadOnly) bSaveFailed = true;
#else
        bSaveFailed = true;
#endif
        return false;
    }
    bSaveFailed = !FJsonObjectConverter::UStructToJsonObjectString(Profile,Json) ||
        !FFileHelper::SaveStringToFile(Json,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ||
        !IFileManager::Get().Move(*Path,*Temp,true);
    return !bSaveFailed;
}

bool ULabSimSubsystem::LoadProfile()
{
    FString Json;
    FLabProfile Loaded;
    if (!FPaths::FileExists(LabProfilePath())) return false;
    bProtectSave = bSaveFailed = true;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Json,*LabProfilePath()) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root) || !Root ||
        !Root->HasTypedField<EJson::Number>(TEXT("credits")) ||
        !Root->HasField(TEXT("mode")) ||
        !FJsonObjectConverter::JsonObjectToUStruct(Root.ToSharedRef(),&Loaded) ||
        Loaded.SchemaVersion > 5 || Loaded.SchemaVersion < 1 ||
        uint8(Loaded.Mode) > uint8(ELabMode::Synthesis)) return false;
    bProtectSave = bSaveFailed = false;
    if (!Root->HasField(TEXT("schemaVersion")) || Loaded.SchemaVersion == 1) Loaded.bStarted = true;
    Loaded.SchemaVersion = 5;
    Loaded.CheckinStreak=FMath::Clamp(Loaded.CheckinStreak,0,7);
    Loaded.SpecialTickets=FMath::Clamp(Loaded.SpecialTickets,0,999);
    Loaded.TimedPassSecondsRemaining=FMath::Clamp(Loaded.TimedPassSecondsRemaining,0.,1800.);
    if (Loaded.bClassroom) Loaded.bHardcore=false;
    Loaded.RankXp=FMath::Clamp(Loaded.RankXp,0,1000000000);
    Loaded.DispatchWins=FMath::Clamp(Loaded.DispatchWins,0,100000000);
    Loaded.DispatchStreak=FMath::Clamp(Loaded.DispatchStreak,0,Loaded.DispatchWins);
    Loaded.DispatchBest=FMath::Clamp(Loaded.DispatchBest,0,100);
    Loaded.ProtectiveKit &= 15;
    Loaded.FinishedLessons &= (1<<20)-1;
    Loaded.Outstanding = FMath::Clamp(Loaded.Outstanding,0,1000000);
    Loaded.Jobs = FMath::Clamp(Loaded.Jobs,0,100000000);
    Loaded.Credits = FMath::Clamp(Loaded.Credits,0,1000000);
    Loaded.BestPurity = FMath::Clamp(Loaded.BestPurity,0.,1.);
    Loaded.SafeStreak = FMath::Clamp(Loaded.SafeStreak,0,10);
    Loaded.Health = FMath::Clamp(Loaded.Health,0,100);
    if (Loaded.FlameMask < 0 || Loaded.FlameMask > 127) Loaded.FlameMask = 0;
    auto Unique = [](TArray<FString>& Items)
    {
        TSet<FString> Seen;
        Items.RemoveAll([&](const FString& Item) {
            if (Item.IsEmpty() || Item.Len()>512 || Seen.Contains(Item)) return true;
            Seen.Add(Item);
            return false;
        });
    };
    Unique(Loaded.CompletedContracts);
    Unique(Loaded.Journal);
    Unique(Loaded.Favorites);
    Loaded.Favorites.RemoveAll([&](const FString& Id){ return !Loaded.Journal.Contains(Id); });
    for (auto It=Loaded.Observations.CreateIterator();It;++It)
        if (It.Value().Count<=0 || !Loaded.Journal.Contains(It.Key())) It.RemoveCurrent();
    Unique(Loaded.Achievements);
    // Keep legacy IDs intact. The achievement grid counts only registered milestones.
    for (auto& Pair : Loaded.Stock) Pair.Value = FMath::Clamp(Pair.Value,0.,10000.);
    // Older saves stored even crystalline stock in millilitres. Preserve the
    // fraction of a pack left, including both parts of the mixed organic kit.
    if (!Root->HasField(TEXT("stockRevision")) || Loaded.StockRevision<1)
    {
        for (const auto& Item : Supplies())
        {
            const FString Key=Item.Chemical;
            if (Key==TEXT("sodium-hydroxide") || Key==TEXT("redox-kit") || Key==TEXT("complex-kit"))
                if (auto* Quantity=Loaded.Stock.Find(Key)) *Quantity*=Item.Quantity/100.;
        }
        if (Loaded.Stock.Contains(TEXT("organic-kit")))
            Loaded.Stock.Add(TEXT("organic-solids"),Loaded.Stock.FindRef(TEXT("organic-kit"))/30.);
        Loaded.StockRevision=1;
    }
    for (auto& Pair : Loaded.BestScores) Pair.Value = FMath::Clamp(Pair.Value,0.f,100.f);
    Loaded.FieldOfView=FMath::Clamp(Loaded.FieldOfView,70.f,105.f);
    Loaded.MouseSensitivity=FMath::Clamp(Loaded.MouseSensitivity,.1f,3.f);
    Loaded.ShakeStrength=FMath::Clamp(Loaded.ShakeStrength,0.f,1.f);
    Loaded.Brightness=FMath::Clamp(Loaded.Brightness,0.f,1.f);
    Loaded.HudScale=FMath::Clamp(Loaded.HudScale,.85f,1.25f);
    Loaded.SafeMargin=FMath::Clamp(Loaded.SafeMargin,0.f,.08f);
    Loaded.MutedChannels &= 31;
    if (Loaded.DisplayMode<0 || Loaded.DisplayMode>2 || Loaded.DisplayWidth<640 || Loaded.DisplayWidth>16384 ||
        Loaded.DisplayHeight<480 || Loaded.DisplayHeight>8640) Loaded.DisplayMode=-1;
    if (Loaded.FpsLimit!=30 && Loaded.FpsLimit!=60 && Loaded.FpsLimit!=90 && Loaded.FpsLimit!=120) Loaded.FpsLimit=0;
    Profile = Loaded;
    Worn = Loaded.EquippedKit & (Loaded.ProtectiveKit | (Loaded.bRespirator ? 16 : 0));
    LastOrder.Reset();
    Profile.GraphicsTier = FMath::Clamp(Profile.GraphicsTier,-1,3);
    Profile.ResolutionScale = FMath::Clamp(Profile.ResolutionScale,50.f,100.f);
    for (float* Gain : {&Profile.MasterVolume,&Profile.MusicVolume,&Profile.SfxVolume,&Profile.AmbienceVolume,&Profile.UiVolume})
        *Gain = FMath::Clamp(*Gain,0.f,1.f);
    Mode = Profile.Mode;
    Completed = Profile.CompletedContracts.Num();
    CustomKeybinds.Reset();
    for (const auto& Pair : Profile.Keys)
    {
        const FKey Key(FName(*Pair.Value));
        if (Key.IsValid()) CustomKeybinds.Add(FName(*Pair.Key),Key);
    }
    return true;
}
