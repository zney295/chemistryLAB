#include "LabSimSubsystem.h"
#include "LabLocalizationSubsystem.h"
#include "LabVesselActor.h"
#include "LabDirectToolActor.h"
#include "LabGasCollectorActor.h"
#include "LabStationActor.h"
#include "EngineUtils.h"
#if LAB_NATIVE
#include <chemsim/chemsim_c_api.h>
#endif
#include "Engine/GameInstance.h"
#include "Misc/FileHelper.h"

namespace
{
constexpr int32 Goals[] = {1,3,8,15};
// Retain the original profile keys, including the intermediate 7, 9, 10 and 11 awards.
constexpr int32 JobGoals[] = {6,7,9,10,11,12,18,24,30};
}

bool ULabSimSubsystem::IsCatalogContract(const FString& Id) const
{
    return ContractIds.Contains(Id);
}

TArray<FString> ULabSimSubsystem::Milestones() const
{
    TArray<FString> Result = {TEXT("Rain"),TEXT("Cold"),TEXT("Foam"),TEXT("Sodium"),TEXT("Potassium"),TEXT("Precision"),
        TEXT("Mirror"),TEXT("Rainbow")};
    for (int32 N : Goals) Result.Add(FString::Printf(TEXT("Journal:%d"),N));
    Result.Append(ContractIds);
    Result.Add(TEXT("Forensic:3"));
    Result.Add(TEXT("Synthesis:3"));
    for (int32 N : JobGoals)
        if (N<=ContractIds.Num()) Result.Add(FString::Printf(TEXT("Play:%d"),N));
    for (const TCHAR* Key : {TEXT("Safe:1"), TEXT("Safe:3"), TEXT("Safe:10"), TEXT("Purity:95%"),
        TEXT("Purity:99%"), TEXT("Respirator")}) Result.Add(Key);
    return Result;
}

FString ULabSimSubsystem::MilestoneLabel(const FString& Key) const
{
    FString Name, Amount;
    auto* Loc = GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>();
    if (Key == TEXT("Rainbow"))
        return Loc->Text(Key) + FString::Printf(TEXT("    %d / 7"),int32(FMath::CountBits(uint32(Profile.FlameMask))));
    if (Key.Split(TEXT(":"),&Name,&Amount)) return Loc->Text(Name) + TEXT("   ") + Amount;
    return Loc->Text(Key);
}

bool ULabSimSubsystem::Unlock(const FString& Key)
{
    if (Profile.Achievements.Contains(Key)) return false;
    Profile.Achievements.Add(Key);
    if (auto* Loc = GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>())
        Notices.Emplace(Loc->Text(TEXT("Achievements")) + TEXT("   ·   ") + MilestoneLabel(Key),ELabNotice::Achievement);
    return true;
}

void ULabSimSubsystem::RecordSpectrum(int32 Signature,bool Complete)
{
    Profile.FlameMask |= Signature;
    if (Complete) Unlock(TEXT("Rainbow"));
    else Notices.Add(MilestoneLabel(TEXT("Rainbow")));
    SaveProfile();
}

void ULabSimSubsystem::CheckAchievements()
{
    for (int32 N : Goals)
        if (Profile.Journal.Num() >= N) Unlock(FString::Printf(TEXT("Journal:%d"),N));
    int32 Counts[2] = {};
    for (const FString& Id : ContractIds)
        if (Profile.CompletedContracts.Contains(Id))
        {
            ++Counts[ForensicContracts.Contains(Id) ? 0 : 1];
            Unlock(Id);
        }
    if (Counts[0]>=3) Unlock(TEXT("Forensic:3"));
    if (Counts[1]>=3) Unlock(TEXT("Synthesis:3"));
    for (int32 N : JobGoals)
        if (Counts[0]+Counts[1]>=N) Unlock(FString::Printf(TEXT("Play:%d"),N));
    for (int32 N : {1,3,10})
        if (Profile.SafeStreak >= N) Unlock(FString::Printf(TEXT("Safe:%d"),N));
    if (Profile.BestPurity >= .95) Unlock(TEXT("Purity:95%"));
    if (Profile.BestPurity >= .99) Unlock(TEXT("Purity:99%"));
    if (Profile.bRespirator) Unlock(TEXT("Respirator"));
}

bool ULabSimSubsystem::ChangeGear(int32 Slot)
{
    if (Slot < 0 || Slot > 4 || Profile.Health <= 0 || Mode == ELabMode::ChaosSandbox) return false;
    const int32 Bit = 1 << Slot;
    if (Slot == 4 ? Profile.bRespirator : (Profile.ProtectiveKit & Bit) != 0)
    {
        Worn ^= Bit;
        if (SaveProfile()) return true;
        Worn ^= Bit;
        Profile.EquippedKit=Worn;
        return false;
    }

    // Mandatory safety equipment can be charged to the next reward, including
    // on migrated profiles that could not budget for the new uniform.
    const int32 Price = Slot == 4 ? MaskPrice : 10;
    if (Profile.Outstanding + FMath::Max(0,Price - Profile.Credits) > 1000000) return false;
    const FLabProfile Before = Profile;
    const int32 NoticeCount = Notices.Num();
    static const TCHAR* Labels[] = {TEXT("Coat"),TEXT("Gloves"),TEXT("Goggles"),TEXT("Boots"),TEXT("Respirator")};
    ChangeCredits(-Price,Labels[Slot]);
    if (Slot == 4)
    {
        Profile.bRespirator = true;
        CheckAchievements();
    }
    else Profile.ProtectiveKit |= Bit;
    if (SaveProfile()) return true;
    Profile = Before;
    Notices.SetNum(NoticeCount);
    return false;
}

bool ULabSimSubsystem::ProtectedAction()
{
    if (Profile.Health <= 0 || Profile.bNeedsShower) return false;
    if (Mode == ELabMode::ChaosSandbox) return true;
    // A blocked input alone is not an accident. Actual exposure is tracked below.
    return Worn==FullKit;
}

// A delayed reaction, ongoing distillation or sample on a spatula must not
// carry over into a career. Only entering and leaving practice visit the actors.
struct FLabPracticeState
{
    TMap<int32,ChemLabSim*> Samples;
    TMap<int32,int32> DiscoveryIndex, PreviousRisks, Observed, Hazards, TrapSources;
    TMap<TWeakObjectPtr<ALabGasCollectorActor>,FLabCollectorSnapshot> Collectors;
    TMap<int32,double> GasSeconds;
    TMap<int32,FString> Unknowns;
    FLabVisual Residue;
    FLinearColor Reading;
    double ResidueGrams, Collected, Goal;
    bool Hood, Distilling;
    struct FGlass
    {
        TWeakObjectPtr<ALabVesselActor> Actor;
        FLabVisual Visual;
        int32 Indicator;
    };
    struct FTool
    {
        TWeakObjectPtr<ALabDirectToolActor> Actor;
        TWeakObjectPtr<ALabVesselActor> Source;
        FString Chemical, Label;
        double Grams;
        bool Milled;
    };
    TArray<FGlass> Glass;
    TArray<FTool> Tools;

    ~FLabPracticeState()
    {
#if LAB_NATIVE
        for (const auto& Pair : Samples) chemsim_destroy(Pair.Value);
#endif
    }
};

void ULabSimSubsystem::ResetCollectors()
{
    for (TActorIterator<ALabGasCollectorActor> It(GetWorld());It;++It) It->ResetCollector();
    // Also release any native pair whose source actor vanished during travel.
    TArray<int32> Remaining;
    TrapSources.GetKeys(Remaining);
    for (const int32 Trap : Remaining)
    {
        SetVesselSealed(TrapSources.FindRef(Trap),false);
        ResetGasTrap(Trap);
    }
}

bool ULabSimSubsystem::BeginGuidance(int32 Lesson)
{
    if (Profile.bNeedsShower || bSpecialRoom || Lesson<0 || Lesson>=20 || HasPendingContract() || Profile.Health<=0) return false;
    if (GuidedLesson!=INDEX_NONE) EndGuidance(false);
    auto Snapshot=MakeShared<FLabPracticeState>();
#if LAB_NATIVE
    for (const auto& Pair : Vessels)
    {
        if (Pair.Key==TitleSample) continue;
        auto* Copy=chemsim_clone(Pair.Value);
        if (!Copy) return false;
        Snapshot->Samples.Add(Pair.Key,Copy);
    }
#endif
    Snapshot->DiscoveryIndex=DiscoveryIndex;
    Snapshot->PreviousRisks=PreviousRisks;
    Snapshot->GasSeconds=GasSeconds;
    Snapshot->TrapSources=TrapSources;
    for (TActorIterator<ALabGasCollectorActor> It(GetWorld());It;++It)
        Snapshot->Collectors.Add(*It,It->CaptureState());
    Snapshot->Observed=Observed;
    Snapshot->Unknowns=UnidentifiedSamples;
    Snapshot->Hazards=VesselHazards;
    Snapshot->Hood=bHoodOn;
    Snapshot->Distilling=bDistilling;
    Snapshot->Goal=CollectGoalMl;
    Snapshot->Collected=CollectedMl;
    Snapshot->Residue=Residue;
    Snapshot->ResidueGrams=ResidueGrams;
    Snapshot->Reading=LastReading;
    for (TActorIterator<ALabVesselActor> It(GetWorld());It;++It)
        Snapshot->Glass.Add({*It,It->Visual,It->ActiveIndicatorId});
    for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
        if (It->Kind==ELabToolKind::PowderSpatula || It->Kind==ELabToolKind::WeighingBoat ||
            It->Kind==ELabToolKind::FilterFunnel || It->IsPipette() ||
            It->Kind==ELabToolKind::MetalTongs || It->Kind==ELabToolKind::TitrationBurette)
            Snapshot->Tools.Add({*It,It->FilterSource,It->Chemical,It->SampleLabel,It->Grams,It->bMilled});
    PracticeState=MoveTemp(Snapshot);
    ResetCollectors();
    Profile.Mode=Mode;
    GuidedLesson=Lesson;
    bLessonVerified=false;
    Mode=ELabMode::ChaosSandbox;
    return true;
}

void ULabSimSubsystem::ConfirmLesson(int32 Lesson)
{
    if (GuidedLesson==Lesson && Lesson!=INDEX_NONE) bLessonVerified=true;
}

void ULabSimSubsystem::EndGuidance(bool CompletedLesson)
{
    if (GuidedLesson==INDEX_NONE) return;
    if (CompletedLesson && bLessonVerified) Profile.FinishedLessons |= 1<<GuidedLesson;
    if (PracticeState)
    {
        auto& Saved=*PracticeState;
        ResetCollectors();
        if (DishId!=INDEX_NONE && !Saved.Samples.Contains(DishId)) ReleaseVessel(DishId);
        for (auto& Pair : Saved.Samples)
            if (auto** Current=Vessels.Find(Pair.Key)) Swap(*Current,Pair.Value);
        DiscoveryIndex=MoveTemp(Saved.DiscoveryIndex);
        PreviousRisks=MoveTemp(Saved.PreviousRisks);
        GasSeconds=MoveTemp(Saved.GasSeconds);
        Observed=MoveTemp(Saved.Observed);
        UnidentifiedSamples=MoveTemp(Saved.Unknowns);
        TrapSources=MoveTemp(Saved.TrapSources);
        VesselHazards=MoveTemp(Saved.Hazards);
        ActiveHazards=0;
        for (auto It=VesselHazards.CreateIterator();It;++It)
            if (Vessels.Contains(It.Key()) || TrapSources.Contains(It.Key())) ActiveHazards|=It.Value();
            else It.RemoveCurrent();
        bHoodOn=Saved.Hood;
        bDistilling=Saved.Distilling;
        CollectGoalMl=Saved.Goal;
        CollectedMl=Saved.Collected;
        Residue=Saved.Residue;
        ResidueGrams=Saved.ResidueGrams;
        LastReading=Saved.Reading;
        for (const auto& Item : Saved.Glass)
            if (auto* Actor=Item.Actor.Get())
            {
                Actor->RestoreGlass();
                Actor->StopEquipment();
                Actor->ActiveIndicatorId=Item.Indicator;
                Actor->Visual=Item.Visual;
                if (Actor->Distiller && bDistilling) Actor->Distiller->SetActorTickEnabled(true);
            }
        for (const auto& Item : Saved.Tools)
            if (auto* Actor=Item.Actor.Get())
            {
                Actor->FilterSource=Item.Source;
                if (Actor->Kind==ELabToolKind::TitrationBurette || Actor->Kind==ELabToolKind::GraduatedPipette)
                {
                    Actor->Chemical=Item.Chemical;
                    Actor->SampleLabel=Item.Label;
                    Actor->StockTint=GetStockTint(Item.Chemical);
                }
                else Actor->SetSample(Item.Chemical,Item.Label,Item.Grams);
                Actor->bMilled=Item.Milled;
            }
        for (const auto& Pair : Saved.Collectors)
            if (auto* Collector=Pair.Key.Get()) Collector->RestoreState(Pair.Value);
        PracticeState.Reset();
    }
    Mode=Profile.Mode;
    GuidedLesson=INDEX_NONE;
    bLessonVerified=false;
    SaveProfile();
}

void ULabSimSubsystem::SetMode(ELabMode NewMode)
{
    if (bSpecialRoom) StopSpecial();
    EndGuidance(false);
    if (Mode == NewMode || Profile.Health <= 0 || Profile.bNeedsShower) return;
    Mode = NewMode;
    bDistilling = false;
    ActiveContract.Empty();
    ContractVessel = INDEX_NONE;
    SaveProfile();
}

void ULabSimSubsystem::ChangeCredits(int32 Delta,const FString& Reason,bool ProfileReward)
{
    if (Mode == ELabMode::ChaosSandbox && !ProfileReward) return;
    const int32 Old = Profile.Credits;
    // Unpaid treatment and maintenance are settled from subsequent earnings.
    const int32 Debt = Profile.Outstanding;
    if (Delta > 0)
    {
        const int32 Payment = FMath::Min(Delta,Debt);
        Profile.Outstanding -= Payment;
        Delta -= Payment;
    }
    else if (Old + Delta < 0)
        Profile.Outstanding = FMath::Min(1000000,Debt - (Old+Delta));
    Profile.Credits = FMath::Clamp(Old+Delta,0,1000000);
    auto* Loc = GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>();
    if (Debt != Profile.Outstanding)
        Notices.Add(Loc->Text(TEXT("Outstanding")) + FString::Printf(TEXT("   %d"),Profile.Outstanding));
    Notices.Emplace(Loc->Text(Reason) + FString::Printf(TEXT("   %+d   "),Profile.Credits-Old) + Loc->Text(TEXT("Credits")),
        Delta < 0 ? ELabNotice::Warning : ELabNotice::Success);
}

bool ULabSimSubsystem::ToggleFavorite(const FString& Equation)
{
    if (!Profile.Journal.Contains(Equation)) return false;
    const auto Before=Profile.Favorites;
    if (!Profile.Favorites.Remove(Equation)) Profile.Favorites.Add(Equation);
    if (SaveProfile()) return true;
    Profile.Favorites=Before;
    return false;
}

void ULabSimSubsystem::Discover(const FString& Eq,const FLabVisual& Visual,bool Liquid,FLinearColor Color)
{
    if (Eq.IsEmpty()) return;
    // One discovery event per equation per vessel setup. A running reaction
    // never increments its counter on subsequent simulation ticks.
    auto& Observation=Profile.Observations.FindOrAdd(Eq);
    Observation.Count=FMath::Min(Observation.Count,1000000000)+1;
    Observation.Ph=Visual.Ph;
    Observation.Temperature=Visual.TemperatureC;
    Observation.bLiquid=Liquid;
    Observation.Liquid=Color;
    Observation.Solid=Visual.PrecipitateRGB;
    Observation.HeightMm=float(Visual.PrecipitateHeightM*1000.);
    Observation.Gas=Visual.GasPlumeRGB;
    Observation.BubbleHz=Visual.BubbleRateHz;
    Observation.PlumeOpacity=Visual.GasPlumeOpacity;
    if (!Profile.Journal.Contains(Eq))
    {
        Profile.Journal.Add(Eq);
        UiSound(ELabUiSound::Discovery);
        ChangeCredits(10,TEXT("Journal"));
        CheckAchievements();
    }
    SaveProfile();
}

TPair<int32,int32> ULabSimSubsystem::MilestoneProgress(const FString& Id) const
{
    if (Id==TEXT("Rainbow")) return {int32(FMath::CountBits(uint32(Profile.FlameMask))),7};
    FString Name,Amount;
    if (!Id.Split(TEXT(":"),&Name,&Amount)) return {0,0};
    const int32 Goal=FCString::Atoi(*Amount);
    int32 Count=0;
    if (Name==TEXT("Journal")) Count=Profile.Journal.Num();
    else if (Name==TEXT("Safe")) Count=Profile.SafeStreak;
    else if (Name==TEXT("Purity")) Count=FMath::FloorToInt(Profile.BestPurity*100.);
    else
        for (const FString& Key : ContractIds)
            if ((Name==TEXT("Play") || Name==(ForensicContracts.Contains(Key) ? TEXT("Forensic") : TEXT("Synthesis"))) &&
                Profile.CompletedContracts.Contains(Key)) ++Count;
    return {Profile.Achievements.Contains(Id) ? Goal : FMath::Min(Count,Goal),Goal};
}

void ULabSimSubsystem::CancelContract()
{
    if (!HasPendingContract()) return;
    ActiveContract.Empty();
    ContractVessel=INDEX_NONE;
    bDistilling=false;
}

int32 ULabSimSubsystem::BaseReward(const FString& Id) const
{
    if (!Profile.CompletedContracts.Contains(Id)) return 100;
    return Profile.Credits<50 && Id==TEXT("unknown-acid") ? 50 : 45;
}

bool ULabSimSubsystem::CommitGrade(const FString& Id,const ChemContractGrade& Grade)
{
#if LAB_NATIVE
    if (bSubmitted || Id!=ActiveContract) return false;
    const auto Before=Profile;
    const int32 Count=Notices.Num();
    Profile.bSafetyPenalty=false;
    FLabSubmission Result;
    Result.Contract=Id;
    Result.Applicable=Grade.applicable;
    Result.Passed=Grade.passed;
    Result.Score=Grade.score;
    Result.Purity=Grade.purity;
    Result.Safety=Grade.safety_points;
    Result.Errors[1]=Grade.delta_mmol;
    Result.Errors[2]=Grade.delta_purity_pct;
    Result.Errors[3]=Grade.delta_molar;
    Result.Errors[4]=Grade.delta_ph;
    Result.Errors[6]=Grade.delta_ml;
    Result.Success=Grade.score>=100;
    auto& Best=Profile.BestScores.FindOrAdd(Id);
    Result.Record=Grade.score>Best;
    if (Result.Record) Best=float(Grade.score);
    if (Result.Success) AwardContract(Id,Grade.purity,int32(Grade.safety_points));
    if (!SaveProfile())
    {
        Profile=Before;
        Completed=Before.CompletedContracts.Num();
        Notices.SetNum(Count);
        return false;
    }
    bSubmitted=Result.Success;
    if (Result.Success && Mode==ELabMode::Forensic)
        for (auto It=UnidentifiedSamples.CreateIterator();It;++It)
            if (It.Value()==Id) It.RemoveCurrent();
    Result.Credits=Profile.Credits-Before.Credits;
    Result.DebtPaid=Before.Outstanding-Profile.Outstanding;
    for (const auto& Key : Profile.Achievements)
        if (!Before.Achievements.Contains(Key)) Result.Unlocked.Add(Key);
    LastSubmission=MoveTemp(Result);
    return true;
#else
    return false;
#endif
}

void ULabSimSubsystem::AwardContract(const FString& Id,double Purity,int32 Safety)
{
    const int32 Reward=BaseReward(Id);
    if (!Profile.CompletedContracts.Contains(Id))
    {
        Profile.CompletedContracts.Add(Id);
        Completed = Profile.CompletedContracts.Num();
        ChangeCredits(Reward + Safety + (Purity >= .95 ? 25 : 0),Id);
    }
    else ChangeCredits(Reward,Id);
    if (++Profile.Jobs % 3 == 0) ChangeCredits(-15,TEXT("Upkeep"));
    Profile.BestPurity = FMath::Max(Profile.BestPurity,Purity);
    if (!bIncident) Profile.SafeStreak = FMath::Min(Profile.SafeStreak+1,10);
    CheckAchievements();
}

const TArray<ULabSimSubsystem::FSupply>& ULabSimSubsystem::Supplies()
{
    static const TArray<FSupply> Items = {
        {TEXT("potassium-iodide"),TEXT("KI"),TEXT("g"),10,20},
        {TEXT("sodium-hydroxide"),TEXT("NaOH"),TEXT("g"),4,25},
        {TEXT("ammonia"),TEXT("NH₃"),TEXT("mL"),25,30},
        {TEXT("lithium-chloride"),TEXT("LiCl"),TEXT("g"),5,25,false},
        {TEXT("calcium-chloride"),TEXT("CaCl₂"),TEXT("g"),5,20,false},
        {TEXT("glucose"),TEXT("C₆H₁₂O₆"),TEXT("g"),5,15,false},
        {TEXT("redox-kit"),TEXT("Mn / Cr"),TEXT("g"),5,35,false},
        {TEXT("complex-kit"),TEXT("Fe / Co"),TEXT("g"),5,40,false},
        {TEXT("organic-kit"),TEXT("I₂ / C₆H₁₄"),TEXT("mL"),150,45,false},
        {TEXT("calcite"),TEXT("CaCO₃"),TEXT("g"),10,12,false},
        {TEXT("quartz"),TEXT("SiO₂"),TEXT("g"),10,14,false},
#if !LAB_DEMO_BUILD
        {TEXT("pyrite"),TEXT("FeS₂"),TEXT("g"),10,26,false},
#endif
        {TEXT("malachite"),TEXT("Cu₂(OH)₂CO₃"),TEXT("g"),10,28,false},
#if !LAB_DEMO_BUILD
        {TEXT("hematite"),TEXT("Fe₂O₃"),TEXT("g"),10,17,false},
        {TEXT("native-sulfur"),TEXT("S"),TEXT("g"),10,16,false},
        {TEXT("activated-carbon"),TEXT("C"),TEXT("g"),10,15,false},
        {TEXT("halite"),TEXT("NaCl"),TEXT("g"),10,8,false},
#endif
        {TEXT("baking-soda"),TEXT("NaHCO₃"),TEXT("g"),10,10,false},
        {TEXT("vinegar"),TEXT("CH₃COOH"),TEXT("mL"),50,12,false},
        {TEXT("eggshell"),TEXT("CaCO₃"),TEXT("g"),10,8,false}
    };
    return Items;
}

// Negative means unrestricted. Starter chemicals include one free pack.
FString ULabSimSubsystem::StockKey(const FString& Chemical)
{
    if (Chemical==TEXT("potassium-permanganate") || Chemical==TEXT("potassium-dichromate") ||
        Chemical==TEXT("sodium-thiosulfate") || Chemical==TEXT("iron-ii-sulfate")) return TEXT("redox-kit");
    if (Chemical==TEXT("potassium-thiocyanate") || Chemical==TEXT("potassium-ferrocyanide") ||
        Chemical==TEXT("iron-iii-chloride") || Chemical==TEXT("cobalt-chloride") ||
        Chemical==TEXT("nickel-sulfate")) return TEXT("complex-kit");
    if (Chemical==TEXT("hexane") || Chemical==TEXT("phenol") || Chemical==TEXT("iodine") ||
        Chemical==TEXT("toluene")) return TEXT("organic-kit");
    return Chemical;
}

double ULabSimSubsystem::Available(const FString& Id) const
{
    const FString Chemical=StockKey(Id);
    if (Mode != ELabMode::ChaosSandbox)
        for (const auto& Item : Supplies())
            if (Chemical == Item.Chemical)
            {
                const FString Pool=Chemical==TEXT("organic-kit") && IsSolidSupply(Id) ? TEXT("organic-solids") : Chemical;
                const double* Amount = Profile.Stock.Find(Pool);
                if (!Amount) return Item.bStarter ? Item.Quantity : 0.;
                // Exhausted stock and shop links use the same tolerance as dispensing.
                return *Amount<=1.e-8 ? 0. : FMath::Min(*Amount,10000.);
            }
    return -1;
}

bool ULabSimSubsystem::BuySupply(const FString& Chemical,int32 Packs)
{
    if (Mode==ELabMode::ChaosSandbox || Packs<1 || Packs>99 || Profile.Health<=0) return false;
    const double Now=FPlatformTime::Seconds();
    if (LastOrder==Chemical && Now-LastOrderTime<.45) return false;
    const double Old=Available(Chemical);
    if (Old<0) return false;
    for (const auto& Item : Supplies())
    {
        if (Chemical!=Item.Chemical) continue;
        const int32 Cost=Packs*Item.Price;
        const double Total=Old+Packs*Item.Quantity;
        if (Total>10000 || Profile.Credits<Cost) return false;
        const FLabProfile Before=Profile;
        const int32 Count=Notices.Num();
        Profile.Stock.Add(Chemical,Total);
        if (Chemical==TEXT("organic-kit"))
            Profile.Stock.FindOrAdd(TEXT("organic-solids"))+=5.*Packs;
        ChangeCredits(-Cost,Item.Label);
        if (!SaveProfile())
        {
            Profile=Before;
            Notices.SetNum(Count);
            return false;
        }
        LastOrder=Chemical;
        LastOrderTime=FPlatformTime::Seconds();
        return true;
    }
    return false;
}

bool ULabSimSubsystem::Dispense(int32 Id,const FString& Chemical,double Amount,bool Solid,bool Milled,bool Instrument)
{
    if (!SupplyLabels.Contains(Chemical) || Solid!=IsSolidSupply(Chemical) || (Instrument && Solid)) return false;
    const double Old = Available(Chemical);
    if (Old >= 0)
    {
        if (Old <= 1e-8 || (Solid && Old + 1e-6 < Amount)) return false;
        Amount = FMath::Min(Old,Amount);
    }
    if (Amount <= 0) return false;
    if (Milled)
    {
        if (!Solid || !AddMilled(Id,Chemical,Amount)) return false;
    }
    else if (Instrument)
    {
#if LAB_NATIVE
        const FString Stock=Chemical+TEXT("-supply");
        if (chemsim_instrument_dose_ml(Vessels.FindRef(Id),0,TCHAR_TO_UTF8(*Stock),Amount)) return false;
#else
        return false;
#endif
    }
    else if (!(Solid ? AddReagent(Id,Chemical,Amount) : Dose(Id,Chemical,Amount))) return false;
    if (HasPendingContract() && IsDispatch() && UnidentifiedSamples.FindRef(Id)==ActiveContract)
        Dispatch.Used.Add(Chemical);
    if (Old >= 0)
    {
        const FString Pack=StockKey(Chemical);
        const FString Pool=Solid && Pack==TEXT("organic-kit") ? TEXT("organic-solids") : Pack;
        Profile.Stock.Add(Pool,FMath::Max(0.,Old-Amount));
    }
    return true;
}

bool ULabSimSubsystem::BuyRespirator()
{
    // Existing cash-only callers never toggle an owned mask.
    return !Profile.bRespirator && Profile.Credits >= MaskPrice && ChangeGear(4);
}

namespace
{
struct FLabDevice
{
    const TCHAR* Key;
    int32 Price;
    bool FLabProfile::* Flag;
};

const FLabDevice& Device(ELabEquipment Equipment)
{
    static const FLabDevice Devices[] = {
        {TEXT("AnalyticalScale"),60,&FLabProfile::bAnalyticalScale},
        {TEXT("Hotplate"),90,&FLabProfile::bHotplate},
        {TEXT("Colorimeter"),75,&FLabProfile::bColorimeter},
        {TEXT("TransferPipette"),45,&FLabProfile::bTransferPipette},
        {TEXT("Microscope"),65,&FLabProfile::bMicroscope},
        {TEXT("Distiller"),115,&FLabProfile::bDistiller},
        {TEXT("Mortar"),35,&FLabProfile::bMortar}
    };
    static_assert(UE_ARRAY_COUNT(Devices)==int32(ELabEquipment::Mortar)+1);
    return Devices[int32(Equipment)];
}
}

bool ULabSimSubsystem::HasEquipment(ELabEquipment Equipment) const
{
    return Profile.*Device(Equipment).Flag;
}

int32 ULabSimSubsystem::EquipmentPrice(ELabEquipment Equipment)
{
    return Device(Equipment).Price;
}

const TCHAR* ULabSimSubsystem::EquipmentLabel(ELabEquipment Equipment)
{
    return Device(Equipment).Key;
}

bool ULabSimSubsystem::BuyEquipment(ELabEquipment Equipment)
{
    if (Equipment>ELabEquipment::Mortar || Profile.Health<=0) return false;
    const int32 Price = EquipmentPrice(Equipment);
    if (Mode == ELabMode::ChaosSandbox || HasEquipment(Equipment) || Profile.Credits < Price)
        return false;
    const auto Before=Profile;
    const int32 Count=Notices.Num();
    ChangeCredits(-Price,EquipmentLabel(Equipment));
    Profile.*Device(Equipment).Flag = true;
    if (SaveProfile()) return true;
    Profile=Before;
    Notices.SetNum(Count);
    return false;
}

void ULabSimSubsystem::UpdateHazards(int32 Id,int32 Flags)
{
    if (VesselHazards.FindRef(Id)==Flags) return;
    if (Flags) VesselHazards.Add(Id,Flags);
    else VesselHazards.Remove(Id);
    ActiveHazards=0;
    for (const auto& Pair : VesselHazards) ActiveHazards |= Pair.Value;
}

void ULabSimSubsystem::ClearTracking(int32 Id)
{
    UnidentifiedSamples.Remove(Id);
    UpdateHazards(Id,0);
    Observed.Remove(Id);
    DiscoveryIndex.Remove(Id);
    PreviousRisks.Remove(Id);
    GasSeconds.Remove(Id);
}

double ULabSimSubsystem::ExposureSeconds() const
{
    double Worst=0;
    for (const auto& Pair : GasSeconds) Worst=FMath::Max(Worst,Pair.Value);
    return Worst;
}

void ULabSimSubsystem::GlassIncident()
{
    if (Profile.bClassroom) return;
    KickSeconds=Profile.bReducedMotion ? 0.f : .22f;
    if (Mode==ELabMode::ChaosSandbox || Profile.bNeedsShower) return;
    Profile.SafeStreak=0;
    bIncident=Profile.bSafetyPenalty=true;
    if (Profile.bHardcore) Profile.Health=0;
    else
    {
        Profile.Health=FMath::Max(1,Profile.Health-45);
        Profile.bNeedsShower=true;
        ChangeCredits(-35,TEXT("Break5"));
        ChangeCredits(-20,TEXT("EmergencyShower"));
    }
    SaveProfile();
}

void ULabSimSubsystem::TrackRisks(int32 Id,bool Toxic,bool Hot,double Dt,int32 Flags,bool Heating)
{
    if (Mode==ELabMode::ChaosSandbox || Profile.bClassroom)
    {
        GasSeconds.Remove(Id);
        PreviousRisks.Remove(Id);
        return;
    }
    // Exposure time is per source. Ventilation ends that particular exposure.
    if (!Toxic) GasSeconds.Remove(Id);
    else if (Dt>0)
    {
        double& Seconds=GasSeconds.FindOrAdd(Id);
        Seconds+=Dt;
        if (Seconds>=12 && !Profile.bNeedsShower && Profile.Health>0)
        {
            bIncident=Profile.bSafetyPenalty=true;
            Profile.SafeStreak=0;
            Profile.Health=0;
            SaveProfile();
        }
    }
    // Apply the immediate game penalty only once per exposure.
    constexpr int32 GasExposure=1, HeatExposure=2, CorrosiveExposure=4, OxidizerConflict=8;
    int32 Risks=(Toxic ? GasExposure : 0) | (Hot ? HeatExposure : 0);
#if LAB_NATIVE
    if ((Flags & CHEM_CORROSIVE) && Worn!=FullKit) Risks|=CorrosiveExposure;
    if ((Flags & CHEM_OXIDIZER) && (Heating || Hot || (Flags & CHEM_FLAMMABLE))) Risks|=OxidizerConflict;
#endif
    if (!Risks) { PreviousRisks.Remove(Id); return; }
    int32& Last = PreviousRisks.FindOrAdd(Id);
    const int32 New = Risks & ~Last;
    Last = Risks;
    if (!New || Profile.Health == 0 || Profile.bNeedsShower) return;
    bIncident = Profile.bSafetyPenalty = true;
    Profile.SafeStreak = 0;
    if (New & GasExposure)
    {
        Profile.Health -= Worn==FullKit ? 15 : 35;
        ChangeCredits(-10,TEXT("Toxic"));
    }
    if (New & HeatExposure)
    {
        Profile.Health -= Worn==FullKit ? 20 : 40;
        ChangeCredits(-15,TEXT("Hot"));
    }
    if (New & CorrosiveExposure)
    {
        Profile.Health -= 15;
        ChangeCredits(-10,TEXT("Corrosive"));
    }
    if (New & OxidizerConflict)
    {
        Profile.Health -= Worn==FullKit ? 10 : 25;
        ChangeCredits(-15,TEXT("Oxidizer"));
    }
    Profile.Health = FMath::Max(0,Profile.Health);
    SaveProfile();
}

// Called from the player tick, outside the vessel iteration in Step.
bool ULabSimSubsystem::EvacuateIfNeeded()
{
    if (Mode == ELabMode::ChaosSandbox || Profile.Health > 0) return false;
    if (!Profile.bHardcore || Profile.bClassroom)
    {
        Profile.Health=1;
        Profile.bNeedsShower=true;
        Profile.bSafetyPenalty=bIncident=true;
        Profile.SafeStreak=0;
        ChangeCredits(-20,TEXT("EmergencyShower"));
        SaveProfile();
        return false;
    }
    TArray<int32> Ids;
    Vessels.GetKeys(Ids);
    for (const int32 Id : Ids) Reset(Id);
    bHoodOn = true;
    LastReading = FLinearColor::Black;
    Worn = Completed = 0;
    Profile.bNeedsShower=Profile.bSafetyPenalty=false;
    Dispatch={};
    LastOrder.Reset();
    Profile.Health = 100;
    Profile.SafeStreak = Profile.FlameMask = Profile.ProtectiveKit = Profile.Jobs = 0;
    Profile.Outstanding = 0;
    Profile.Credits = FLabProfile().Credits;
    CollectGoalMl = 25;
    for (int32 I=0; I<=int32(ELabEquipment::Mortar); ++I) Profile.*Device(ELabEquipment(I)).Flag = false;
    Profile.bRespirator = false;
    Profile.BestPurity = 0;
    Profile.Stock.Reset();
    Profile.DispatchStreak=Profile.DispatchBest=Profile.DispatchWins=Profile.RankXp=0;
    Profile.CompletedContracts.Reset();
    Profile.BestScores.Reset();
    Profile.Achievements.Reset();
    Profile.Journal.Reset();
    Profile.Observations.Reset();
    Profile.Favorites.Reset();
    LastSubmission={};
    Notices.Reset();
    ActiveContract.Empty();
    ContractVessel = INDEX_NONE;
    bIncident = bSubmitted = false;
    SaveProfile();
    return true;
}

void ULabSimSubsystem::Shower()
{
    if (!Profile.Health) return;
    if (Mode == ELabMode::ChaosSandbox) return;
    bIncident = true;
    Profile.SafeStreak = 0;
    Profile.Health = 100;
    if (DishId != INDEX_NONE) Reset(DishId);
    if (!Profile.bNeedsShower) ChangeCredits(-20,TEXT("EmergencyShower"));
    Profile.bNeedsShower=false;
    GasSeconds.Reset();
    SaveProfile();
}

#if WITH_EDITOR
bool ULabSimSubsystem::ProgressTest()
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("LabProgressTest"))) return false;
#define LAB_VERIFY(expr) if (!(expr)) { UE_LOG(LogTemp,Error,TEXT("Progress check failed at %d"),__LINE__); return false; }
    const int32 Id = CreateVessel();
    const auto All=Milestones();
    LAB_VERIFY(Id != INDEX_NONE && ContractIds.Num()==30 && ForensicContracts.Num()==10 && All.Num()==59);
#if LAB_NATIVE
    // Exercise all seven v3 exports through real game-instance handles.
    // Keep the profile, cabinet inventory and the existing test vessel pristine.
    {
        const int32 Funnel=CreateVessel(100);
        const int32 Organic=CreateVessel(100);
        const int32 Aqueous=CreateVessel(100);
        LAB_VERIFY(Funnel!=INDEX_NONE && Organic!=INDEX_NONE && Aqueous!=INDEX_NONE);
        FLabVesselConditions Settings;
        Settings.ApparatusMode=CHEM_APPARATUS_REFLUX;
        Settings.Atmosphere=CHEM_ATMOSPHERE_NITROGEN;
        Settings.PressureAtm=.8;
        Settings.bUVLight=true;
        LAB_VERIFY(SetVesselConditions(Funnel,Settings));
        FLabVesselConditions ReadBack;
        LAB_VERIFY(GetVesselConditions(Funnel,ReadBack) && ReadBack.ApparatusMode==Settings.ApparatusMode &&
            ReadBack.Atmosphere==Settings.Atmosphere && ReadBack.PressureAtm==.8 && ReadBack.bUVLight);
        LAB_VERIFY(PerceiveSmilesJson(TEXT("N[C@@H](C)C(=O)O")).Contains(TEXT("C3H7NO2")));
        LAB_VERIFY(Dose(Funnel,TEXT("ethanol"),12) && Dose(Funnel,TEXT("water"),4));
        TArray<float> Spectrum;
        FString Peaks;
        LAB_VERIFY(GetIRSpectrum(Funnel,361,Spectrum,Peaks) && Spectrum.Num()==361 &&
            Spectrum[65]<Spectrum[0] && Peaks.Contains(TEXT("O-H")));
        LAB_VERIFY(RunTLC(Funnel,.3,CHEM_TLC_NONE).Contains(TEXT("EtOH")));
        double Head=0,Volume=0;
        LAB_VERIFY(DistillStep(Funnel,Aqueous,200,40,Head,Volume) && Volume==0 && Head>0);
        Settings.ApparatusMode=CHEM_APPARATUS_DISTILL_FRAC;
        LAB_VERIFY(SetVesselConditions(Funnel,Settings) && DistillStep(Funnel,Aqueous,100,10,Head,Volume));
        LAB_VERIFY(Volume>0 && GetCompositionJson(Aqueous).Contains(TEXT("EtOH")));
        LAB_VERIFY(Reset(Funnel) && Reset(Aqueous));
        LAB_VERIFY(Dose(Funnel,TEXT("water"),10) && Dose(Funnel,TEXT("DCM"),5) &&
            AddReagent(Funnel,TEXT("naphthalene"),.01));
        bool bBottom=false;
        LAB_VERIFY(!ExtractLLE(Funnel,Organic,Organic,bBottom));
        LAB_VERIFY(ExtractLLE(Funnel,Organic,Aqueous,bBottom) && bBottom);
        LAB_VERIFY(GetCompositionJson(Organic).Contains(TEXT("naphthalene")) &&
            GetCompositionJson(Aqueous).Contains(TEXT("H2O")) && !GetCompositionJson(Funnel).Contains(TEXT("DCM")));
        ReleaseVessel(Funnel);
        ReleaseVessel(Organic);
        ReleaseVessel(Aqueous);
        UE_LOG(LogTemp,Display,TEXT("LAB_CHEMSIM_V3_PASS"));
    }
#endif
    // v1–v5 profile keys are stable even though the catalog now spans five chapters.
    const TArray<FString> LegacyKeys={TEXT("Rain"),TEXT("Cold"),TEXT("Foam"),TEXT("Sodium"),TEXT("Potassium"),
        TEXT("Precision"),TEXT("Mirror"),TEXT("Rainbow"),TEXT("Journal:1"),TEXT("Journal:3"),TEXT("Journal:8"),
        TEXT("Journal:15"),TEXT("unknown-acid"),TEXT("unknown-silver"),TEXT("unknown-iron"),TEXT("golden-rain"),
        TEXT("schweizer"),TEXT("neutral-salt"),TEXT("glucose-standard"),TEXT("glucose-dilution"),TEXT("salt-standard"),
        TEXT("chalk-filter"),TEXT("brine-recovery"),TEXT("fine-glucose"),TEXT("Forensic:3"),TEXT("Synthesis:3"),
        TEXT("Play:6"),TEXT("Play:7"),TEXT("Play:9"),TEXT("Play:10"),TEXT("Play:11"),TEXT("Play:12"),
        TEXT("Safe:1"),TEXT("Safe:3"),TEXT("Safe:10"),TEXT("Purity:95%"),TEXT("Purity:99%"),TEXT("Respirator")};
    LAB_VERIFY(LegacyKeys.Num()==38);
    for (const auto& Key : LegacyKeys) { LAB_VERIFY(All.Contains(Key)); }
    const FString File = FPaths::ProjectSavedDir() / TEXT("Automation/LabUserProfile.json");
    const FString Future = TEXT("{\"schemaVersion\":99,\"mode\":\"Forensic\",\"credits\":40}");
    LAB_VERIFY(FFileHelper::SaveStringToFile(Future,*File) && !LoadProfile() && !SaveProfile());
    FString Unchanged;
    LAB_VERIFY(FFileHelper::LoadFileToString(Unchanged,*File) && Unchanged == Future);
    const FString Legacy = TEXT("{\"mode\":\"ChaosSandbox\",\"credits\":-1,\"masterVolume\":3}");
    LAB_VERIFY(FFileHelper::SaveStringToFile(Legacy,*File) && LoadProfile());
    LAB_VERIFY(Profile.SchemaVersion==5 && Profile.bStarted && Profile.Credits==0 && Profile.MasterVolume==1);
    LAB_VERIFY(Profile.FieldOfView==90 && Profile.MouseSensitivity==1 && !Profile.bInvertY &&
        Profile.DisplayMode==-1 && !Profile.MutedChannels);
    FLabVisual Visual;
    const int32 VesselCountBeforePreview=Vessels.Num();
    LAB_VERIFY(PreviewTitleSample(.03f,Visual) && Visual.LiquidVolumeLitres>0);
    CloseTitleSample();
    LAB_VERIFY(Vessels.Num()==VesselCountBeforePreview && Profile.Journal.IsEmpty() && Profile.Health==100 && Profile.Credits==0);
    LAB_VERIFY(Dose(Id,TEXT("water"),50) && AddReagent(Id,TEXT("CaO"),1));
    LAB_VERIFY(Step(Id,.05,Visual) && Profile.Journal.Num()==2 && !Profile.Credits);
    LAB_VERIFY(Reset(Id) && !BuyRespirator());
    SetMode(ELabMode::Forensic);
    LAB_VERIFY(StartContractOnVessel(Id,TEXT("unknown-acid")));
    LAB_VERIFY(IsUnidentified(Id) && GetCompositionJson(Id).IsEmpty() && RunTLC(Id,.5,0).IsEmpty());
    LAB_VERIFY(!Submit(Id,TEXT("wrong")) && Submit(Id,TEXT("HCl")));
    LAB_VERIFY(!IsUnidentified(Id) && !GetCompositionJson(Id).IsEmpty());
    LAB_VERIFY(Profile.Credits == 125 && !BuyRespirator());
    LAB_VERIFY(Submit(Id,TEXT("HCl")) && Profile.Credits == 125 && Profile.SafeStreak == 1);
    SetMode(ELabMode::Synthesis);
    LAB_VERIFY(StartContractOnVessel(Id,TEXT("golden-rain")) && AddReagent(Id,TEXT("KI"),3.32));
    LAB_VERIFY(Step(Id,.05,Visual) && Profile.Journal.Num()==3 && Profile.Credits==135);
    LAB_VERIFY(Profile.Achievements.Contains(TEXT("Rain")));
    const int32 Notifications = Notices.Num();
    LAB_VERIFY(Step(Id,.05,Visual) && Notifications==Notices.Num());
    LAB_VERIFY(Submit(Id,TEXT("")) && Profile.Credits==285 && Profile.BestPurity>=.95);
    LAB_VERIFY(BuyRespirator() && !BuyRespirator() && Profile.Credits==135);
    Profile.ProtectiveKit=15; // The test kit must also be owned after a profile reload.
    Worn = FullKit;
    TrackRisks(Id,true,false);
    TrackRisks(Id,true,false);
    LAB_VERIFY(Profile.Credits==125 && Profile.SafeStreak==0 && Profile.Health==85);
    Shower();
    LAB_VERIFY(Profile.Credits==105 && Profile.Health==100);
    const auto Before = Profile.Achievements;
    Notices.Reset();
    Profile = FLabProfile();
    LAB_VERIFY(LoadProfile() && Worn==FullKit && Profile.Credits==105 && Profile.bRespirator && Profile.Journal.Num()==3);
    CheckAchievements();
    LAB_VERIFY(Profile.Achievements==Before && Notices.IsEmpty());
    SetMode(ELabMode::ChaosSandbox);
    Shower();
    LAB_VERIFY(Profile.Credits==105);
    SetMode(ELabMode::Forensic);
    Profile.Credits=0;
    LAB_VERIFY(StartContractOnVessel(Id,TEXT("unknown-acid")) && Submit(Id,TEXT("acid")));
    LAB_VERIFY(Profile.Credits==35 && Submit(Id,TEXT("acid")) && Profile.Credits==35);
    Profile.Credits = 50;
    const FString StockId = TEXT("potassium-iodide");
    LAB_VERIFY(!BuySupply(TEXT("missing")) && Available(StockId)==10);
    LAB_VERIFY(!Dispense(Id,StockId,11,true) && Available(StockId)==10);
    LAB_VERIFY(Dispense(Id,StockId,10,true) && Available(StockId)==0);
    LAB_VERIFY(BuySupply(StockId) && Profile.Credits==30 && Available(StockId)==10);
    LAB_VERIFY(LoadProfile() && Available(StockId)==10 && Profile.Credits==30);
    LAB_VERIFY(BuySupply(StockId) && !BuySupply(StockId) && Profile.Credits==10);
    SetMode(ELabMode::ChaosSandbox);
    LAB_VERIFY(!BuySupply(StockId) && Available(StockId)<0);
    LAB_VERIFY(!StartContractOnVessel(Id,TEXT("unknown-acid")));
    LAB_VERIFY(Reset(Id));
    FLinearColor Color;
    float Power;
    for (const TCHAR* Reagent : {TEXT("NaOH"), TEXT("KI"), TEXT("CuSO4"), TEXT("SrCl2"),
                                  TEXT("BaCl2"), TEXT("LiCl"), TEXT("CaCl2")})
    {
        LAB_VERIFY(Reset(Id) && Dose(Id,TEXT("water"),10) && AddReagent(Id,Reagent,.25));
        const int32 Mask = Profile.FlameMask;
        LAB_VERIFY(GetFlameColor(Id,Color,Power) && Profile.FlameMask==Mask);
        LAB_VERIFY(TestFlame(Id,Color,Power) && Profile.FlameMask!=Mask);
        const int32 Count = Notices.Num();
        LAB_VERIFY(TestFlame(Id,Color,Power) && Notices.Num()==Count);
    }
    LAB_VERIFY(LoadProfile() && Profile.Achievements.Contains(TEXT("Rainbow")));
    LAB_VERIFY(Reset(Id) && Dose(Id,TEXT("water"),10) &&
        AddReagent(Id,TEXT("silver-nitrate"),1.699) && AddReagent(Id,TEXT("glucose"),2));
    LAB_VERIFY(!Profile.Achievements.Contains(TEXT("Mirror")));
    LAB_VERIFY(Dose(Id,TEXT("ammonia"),5) && Step(Id,.01,Visual) && Profile.Achievements.Contains(TEXT("Mirror")));
    TrackRisks(Id,true,true);
    LAB_VERIFY(Profile.Health==100 && Profile.Credits==10);
    SetMode(ELabMode::Forensic);
    LAB_VERIFY(Available(TEXT("glucose"))==0 && !BuySupply(TEXT("glucose")));
    LAB_VERIFY(StartContractOnVessel(Id,TEXT("unknown-acid")));
    const auto Fixture = Profile;
    Profile.bClassroom=true;
    GlassIncident();
    LAB_VERIFY(!Profile.bNeedsShower && Profile.Health==100 && Profile.Credits==10 && !KickSeconds);
    Profile.bClassroom=false;
    Profile.Credits=110;
    GlassIncident();
    GlassIncident();
    LAB_VERIFY(Profile.bNeedsShower && Profile.bSafetyPenalty && Profile.Credits==55 &&
        Profile.Health==55 && !EvacuateIfNeeded() && !Profile.CompletedContracts.IsEmpty() && !ProtectedAction());
    LAB_VERIFY(LoadProfile() && Profile.bNeedsShower && Profile.bSafetyPenalty);
    Shower();
    LAB_VERIFY(!Profile.bNeedsShower && Profile.Credits==55 && Profile.Health==100 && Profile.bSafetyPenalty);
    TrackRisks(Id,true,false,6.);
    LAB_VERIFY(ExposureSeconds()==6. && Profile.Health==85);
    TrackRisks(Id,false,false);
    LAB_VERIFY(!ExposureSeconds());
    TrackRisks(Id,true,false,12.);
    LAB_VERIFY(Profile.Health==0 && !EvacuateIfNeeded() && Profile.bNeedsShower && !Profile.Journal.IsEmpty());
    Shower();
    Profile=Fixture;
    Profile.bHardcore=true;
    Worn = 0;
    LAB_VERIFY(!ProtectedAction() && Profile.Health==100);
    Profile.bReducedMotion=true;
    GlassIncident();
    LAB_VERIFY(!KickSeconds && !Profile.Health && !Profile.bNeedsShower);
    Profile.bReducedMotion=false;
    Profile.bRespirator = false;
    for (int32 N=0; N<2; ++N)
    {
        TrackRisks(Id,false,false);
        TrackRisks(Id,true,true);
        TrackRisks(Id,true,true);
    }
    LAB_VERIFY(Profile.Health==0 && Profile.Credits==10 && EvacuateIfNeeded());
    LAB_VERIFY(Profile.Observations.IsEmpty() && Profile.Favorites.IsEmpty());
    Profile.bHardcore=false;
    LAB_VERIFY(!EvacuateIfNeeded() && ActiveContract.IsEmpty() && bHoodOn && Profile.Health==100);
    LAB_VERIFY(Step(Id,.01,Visual) && Visual.LiquidVolumeLitres==0);
    LAB_VERIFY(!Worn && !Profile.bRespirator && Profile.Journal.IsEmpty() && !Completed && Profile.Credits==200);
    // A player can spend the starting balance on a device before opening the locker.
    const auto StartingProfile = Profile;
    LAB_VERIFY(BuyEquipment(ELabEquipment::AnalyticalScale) && Profile.Credits==140);
    for (int32 Slot=4; Slot>=0; --Slot) LAB_VERIFY(ChangeGear(Slot) && !Worn);
    LAB_VERIFY(LoadProfile() && !Profile.Credits && Profile.Outstanding==50 &&
        Profile.bRespirator && Profile.ProtectiveKit==15 && !Worn && !BuyEquipment(ELabEquipment::Hotplate));
    for (int32 Slot=0; Slot<5; ++Slot) LAB_VERIFY(ChangeGear(Slot));
    LAB_VERIFY(ProtectedAction() && Profile.Outstanding==50);
    ChangeCredits(60,TEXT("Journal"));
    LAB_VERIFY(!Profile.Outstanding && Profile.Credits==10);
    Profile = StartingProfile;
    Worn = 0;
    for (int32 Slot=0; Slot<5; ++Slot) LAB_VERIFY(ChangeGear(Slot) && !Worn);
    for (int32 Slot=0; Slot<5; ++Slot) LAB_VERIFY(ChangeGear(Slot));
    LAB_VERIFY(ProtectedAction() && Profile.Credits==10);
    SetMode(ELabMode::Synthesis);
    LAB_VERIFY(StartContractOnVessel(Id,TEXT("glucose-standard")));
    double Estimate,Quality;
    LAB_VERIFY(Preview(Estimate,Quality) && Estimate==0 && !Completed);
    double G,Goal,M,Target,Impurities;
    LAB_VERIFY(Assay(G,Goal,M,Target,Impurities) && G==0 && Impurities==0 && Target==.05);
    LAB_VERIFY(AddReagent(Id,TEXT("glucose"),.901) && Preview(Estimate,Quality) && Estimate==100 && !Completed);
    LAB_VERIFY(Assay(G,Goal,M,Target,Impurities) && FMath::IsNearlyEqual(G,.901,1.e-8) && M>0);
    LAB_VERIFY(!Ignite(Id));
    ChangeCredits(-30,TEXT("Blast"));
    LAB_VERIFY(Profile.Outstanding==20 && !Profile.Credits && SaveProfile() && LoadProfile() && Profile.Outstanding==20);
    ChangeCredits(35,TEXT("Journal"));
    LAB_VERIFY(!Profile.Outstanding && Profile.Credits==15);
    Profile.Credits = 100;
    LAB_VERIFY(Reset(Id) && Dose(Id,TEXT("water"),50) && AddReagent(Id,TEXT("sodium"),.01));
    LAB_VERIFY(Step(Id,.05,Visual) && Ignite(Id) && !Ignite(Id));
    LAB_VERIFY(Profile.Health==25 && Profile.Credits>=20 && Profile.Credits<=30);
    Shower();
    LAB_VERIFY(Profile.Health==100);
    SetMode(ELabMode::Forensic);
    Profile = Fixture;
    Completed = Profile.CompletedContracts.Num();
    Profile.Credits = 0;
    LAB_VERIFY(StartContractOnVessel(Id,TEXT("unknown-acid")) && Submit(Id,TEXT("axit")));
    LAB_VERIFY(BuySupply(TEXT("glucose")) && Available(TEXT("glucose"))==5);
    LAB_VERIFY(LoadProfile() && Profile.Credits==35 && Profile.Health==100 && Profile.Journal.Num()==4);
    const auto FinalProfile=Profile;
    Profile.CompletedContracts.Reset();
    Profile.Achievements.Reset();
    for (int32 I=0;I<ContractIds.Num();++I)
    {
        Profile.CompletedContracts.Add(ContractIds[I]);
        CheckAchievements();
        LAB_VERIFY(Profile.Achievements.Contains(ContractIds[I]) && MilestoneProgress(TEXT("Play:30")).Key==I+1);
        LAB_VERIFY(Profile.Achievements.Contains(TEXT("Play:12"))==(I>=11));
    }
    LAB_VERIFY(Profile.Achievements.Contains(TEXT("Play:30")) && Profile.Achievements.Contains(TEXT("Forensic:3")) &&
        Profile.Achievements.Contains(TEXT("Synthesis:3")) && Profile.Achievements.Contains(TEXT("barite")));
    Notices.Reset();
    CheckAchievements();
    LAB_VERIFY(Notices.IsEmpty());
    Profile=FinalProfile;
    Profile.Credits=100;
    Profile.SafeStreak=3;
    Profile.bSafetyPenalty=false;
    Worn=FullKit;
    TrackRisks(Id,false,false,0,CHEM_CORROSIVE|CHEM_OXIDIZER);
    LAB_VERIFY(Profile.Credits==100 && Profile.Health==100 && Profile.SafeStreak==3);
    Worn=0;
    TrackRisks(Id,false,false,0,CHEM_CORROSIVE);
    TrackRisks(Id,false,false,0,CHEM_CORROSIVE);
    LAB_VERIFY(Profile.Credits==90 && Profile.Health==85 && !Profile.SafeStreak && Profile.bSafetyPenalty);
    TrackRisks(Id,false,false,0,CHEM_OXIDIZER|CHEM_FLAMMABLE);
    TrackRisks(Id,false,false,0,CHEM_OXIDIZER,true);
    LAB_VERIFY(Profile.Credits==75 && Profile.Health==60);
    TrackRisks(Id,false,false);
    Worn=FullKit;
    TrackRisks(Id,false,false,0,CHEM_OXIDIZER,true);
    LAB_VERIFY(Profile.Credits==60 && Profile.Health==50);
    Worn=0;
    Profile.bClassroom=true;
    Profile.SafeStreak=2;
    Profile.bSafetyPenalty=false;
    TrackRisks(Id,true,true,15,CHEM_CORROSIVE|CHEM_OXIDIZER,true);
    LAB_VERIFY(Profile.Credits==60 && Profile.Health==50 && Profile.SafeStreak==2 && !Profile.bSafetyPenalty);
    Profile.bClassroom=false;
    Mode=ELabMode::ChaosSandbox;
    TrackRisks(Id,true,true,15,CHEM_CORROSIVE|CHEM_OXIDIZER|CHEM_FLAMMABLE);
    LAB_VERIFY(Profile.Credits==60 && Profile.Health==50 && !ExposureSeconds() && !Profile.bSafetyPenalty);
    Profile.Outstanding=20;
    Notices.Reset();
    LAB_VERIFY(ClaimDay(100) && !ClaimDay(100) && Profile.Outstanding==0 && Profile.Credits==70 &&
        Notices.Num()==2 && Notices.Last().Kind==ELabNotice::Success);
    Profile=FinalProfile;
    Mode=Profile.Mode;
    Worn=Profile.EquippedKit;
    LAB_VERIFY(SaveProfile());
    ReleaseVessel(Id);
    return true;
#undef LAB_VERIFY
}
#endif
