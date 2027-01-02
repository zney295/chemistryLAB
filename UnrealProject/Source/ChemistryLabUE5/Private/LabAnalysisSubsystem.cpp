#include "LabSimSubsystem.h"
#include "Serialization/JsonSerializer.h"
#if LAB_NATIVE
#include <chemsim/chemsim_c_api.h>
#endif

TArray<FString> ULabSimSubsystem::ReferenceBands() const
{
    TArray<FString> Lines;
#if LAB_NATIVE
    char Buffer[2048]{};
    if (TemplateSim && !chemsim_uvvis_reference_json_utf8(TemplateSim,Buffer,sizeof Buffer))
    {
        const FString Json=UTF8_TO_TCHAR(Buffer);
        TArray<TSharedPtr<FJsonValue>> Values;
        if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Values))
            for (const auto& Entry:Values) Lines.Add(Entry->AsString());
    }
#endif
    return Lines;
}

FString ULabSimSubsystem::SupplyCatalog() const
{
    return SupplyJson;
}

void ULabSimSubsystem::CacheCatalog()
{
    TArray<TSharedPtr<FJsonValue>> Items;
    if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(CatalogJson),Items))
        for (const auto& Item : Items)
        {
            const auto Row=Item->AsObject();
            const FString Id=Row->GetStringField(TEXT("id"));
            ContractIds.Add(Id);
            if (Row->GetStringField(TEXT("type"))==TEXT("forensic")) ForensicContracts.Add(Id);
        }
    Items.Reset();
    if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(SupplyJson),Items))
        for (const auto& Item : Items)
        {
            FString Id, Color;
            auto Row=Item->AsObject();
            if (!Row || !Row->TryGetStringField(TEXT("id"),Id)) continue;
            FString Formula=Row->GetStringField(TEXT("formula"));
            for (TCHAR& Ch : Formula)
                if (Ch>='0' && Ch<='9') Ch=TCHAR(0x2080+Ch-'0');
            if (Row->GetStringField(TEXT("phase"))==TEXT("solid"))
            {
                SolidSupplies.Add(Id);
                Formula+=TEXT(" (s)");
            }
            SupplyLabels.Add(Id,Formula);
            if (Row->TryGetStringField(TEXT("stock_rgb"),Color) && Color.Len()==6)
                StockTintCache.Add(Id,FLinearColor::FromSRGBColor(FColor::FromHex(Color)));
        }
}

FLinearColor ULabSimSubsystem::GetStockTint(const FString& Key) const
{
    if (const auto* Color=StockTintCache.Find(Key)) return *Color;
    return FLinearColor::White;
}

int32 ULabSimSubsystem::Evidence() const
{
#if LAB_NATIVE
    return int32(chemsim_evidence(Vessels.FindRef(ContractVessel),0));
#else
    return 0;
#endif
}

bool ULabSimSubsystem::ReadCurve(int32 Id,bool Titration,FLabCurve& Out,bool Observe)
{
    Out={};
#if LAB_NATIVE
    auto* S=Vessels.FindRef(Id);
    if (!S) return false;
    if (Titration)
    {
        ChemTitrationSummary Summary{};
        if (chemsim_titration_read(S,0,&Summary,nullptr,0)) return false;
        TArray<ChemTitrationPoint> Data;
        Data.SetNumUninitialized(Summary.count);
        if (chemsim_titration_read(S,0,&Summary,Data.GetData(),Data.Num())) return false;
        Out.Recording=Summary.recording!=0;
        Out.Indicator=Summary.indicator;
        Out.Low=float(Summary.low_ph);
        Out.High=float(Summary.high_ph);
        Out.Endpoint=float(Summary.endpoint_ml);
        Out.Slope=float(Summary.slope);
        Out.Points.Reserve(Data.Num());
        for (const auto& Point : Data) Out.Points.Emplace(float(Point.ml),float(Point.ph));
    }
    else
    {
        float Bins[371]{};
        if (chemsim_vessel_get_uvvis_spectrum(S,0,UE_ARRAY_COUNT(Bins),Bins,&Out.Peak,&Out.Height)) return false;
        Out.Points.Reserve(UE_ARRAY_COUNT(Bins));
        for (int32 I=0;I<UE_ARRAY_COUNT(Bins);++I) Out.Points.Emplace(380.f+I,Bins[I]);
        if (Observe) chemsim_observe(S,0,CHEM_SCAN);
    }
    return true;
#else
    return false;
#endif
}

bool ULabSimSubsystem::RecordCurve(int32 Id,bool Start)
{
#if LAB_NATIVE
    if (chemsim_titration_start(Vessels.FindRef(Id),0,Start)) return false;
    ++RecordingEpoch;
    return true;
#else
    return false;
#endif
}

bool ULabSimSubsystem::StartDispatch(int32 Id,uint64 Seed,int32 Tier)
{
#if LAB_NATIVE
    auto* S=Vessels.FindRef(Id);
    if (!S || Profile.bNeedsShower || HasPendingContract() || GuidedLesson!=INDEX_NONE || Profile.Health<=0 ||
        Worn!=FullKit || Tier<1 || Tier>LastDispatchTier) return false;
    SetMode(ELabMode::Forensic);
    char Brief[1024]{};
    if (chemsim_endless_generate(S,Seed,Tier,0,Brief,sizeof Brief)) return false;
    TSharedPtr<FJsonObject> Public;
    const FString Json=UTF8_TO_TCHAR(Brief);
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Public) || !Public) return false;
    ClearTracking(Id);
    Dispatch={};
    Dispatch.CaseId=Public->GetStringField(TEXT("case"));
    Dispatch.Seed=Seed;
    Dispatch.Budget=Public->GetIntegerField(TEXT("budget"));
    Dispatch.Tier=Tier;
    Dispatch.Started=FPlatformTime::Seconds();
    ActiveContract=TEXT("@dispatch");
    ContractVessel=AnalysisVessel=Id;
    UnidentifiedSamples.Add(Id,ActiveContract);
    bIncident=Profile.bSafetyPenalty;
    bSubmitted=false;
    return true;
#else
    return false;
#endif
}

bool ULabSimSubsystem::FinishDispatch(const FString& Answer)
{
#if LAB_NATIVE
    if (!IsDispatch() || !HasPendingContract() || Dispatch.Graded || Mode!=ELabMode::Forensic ||
        Answer.IsEmpty() || Answer.Len()>128 || Worn!=FullKit) return false;
    ChemEndlessGrade Grade{};
    if (chemsim_endless_evaluate(Vessels.FindRef(ContractVessel),Dispatch.Seed,Dispatch.Tier,
        TCHAR_TO_UTF8(*Answer),Dispatch.Used.Num(),FPlatformTime::Seconds()-Dispatch.Started,bIncident,&Grade)) return false;
    const auto Before=Profile;
    const int32 OldNotices=Notices.Num();
    Profile.bSafetyPenalty=false;
    Profile.DispatchStreak=Grade.exact ? Profile.DispatchStreak+1 : 0;
    Profile.DispatchWins+=Grade.exact;
    Profile.DispatchBest=FMath::Max(Profile.DispatchBest,Grade.score);
    Profile.RankXp=FMath::Min(1000000000,Profile.RankXp+Grade.rank_xp);
    if (Grade.credits) ChangeCredits(Grade.credits,ActiveContract);
    if (!SaveProfile())
    {
        Profile=Before;
        Notices.SetNum(OldNotices);
        return false;
    }
    Dispatch.Graded=bSubmitted=true;
    if (!chemsim_endless_reveal(Vessels.FindRef(ContractVessel),0))
        UnidentifiedSamples.Remove(ContractVessel);
    Dispatch.Guess=Answer;
    Dispatch.Exact=Grade.exact!=0;
    Dispatch.Score=Grade.score;
    Dispatch.Mask=Grade.correct_mask;
    Dispatch.Expected=Grade.expected_count;
    Dispatch.Accuracy=Grade.accuracy;
    Dispatch.Economy=Grade.economy;
    Dispatch.Safety=Grade.safety;
    Dispatch.Xp=Grade.rank_xp;
    Dispatch.Credits=Profile.Credits-Before.Credits;
    return true;
#else
    return false;
#endif
}
