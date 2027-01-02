#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "InputCoreTypes.h"
#include "LabSimSubsystem.generated.h"

struct ChemLabSim;
struct ChemContractGrade;

// Numeric values follow ChemApparatusMode and ChemAtmosphere in the C99 API.
USTRUCT(BlueprintType)
struct FLabVesselConditions
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lab|Chemistry") int32 ApparatusMode=0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lab|Chemistry") int32 Atmosphere=0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lab|Chemistry") double PressureAtm=1.0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lab|Chemistry") bool bUVLight=false;
};

struct FLabGasTrapState
{
    enum : int32 { Pop=1, Relight=2, Extinguish=3, ToxicCloud=4 };
    FString GasFormula;
    double MolarMass=0, CollectedMoles=0, CollectedMl=0, CapacityMl=0;
    FLinearColor GasRGB=FLinearColor::Black;
    float Purity=0;
    int32 Method=0;
    bool bSealed=false, bWaterAbsorbed=false, bWrongDensity=false;
};

struct FLabDispatch
{
    uint64 Seed=0;
    int32 Tier=1, Budget=0, Score=0, Mask=0, Accuracy=0, Economy=0, Safety=0, Credits=0, Xp=0, Expected=0;
    double Started=0;
    bool Exact=false, Graded=false;
    FString CaseId, Guess;
    TSet<FString> Used;
};

struct FLabCurve
{
    TArray<FVector2f> Points;
    float Peak=0, Height=0, Low=0, High=0, Endpoint=-1, Slope=0;
    int32 Indicator=0;
    bool Recording=false;
};

struct FLabSubmission
{
    FString Contract;
    TArray<FString> Unlocked;
    double Score=0, Safety=0, Purity=0;
    int32 Applicable=0, Passed=0, Credits=0, DebtPaid=0;
    double Errors[8]{};
    bool Record=false, Success=false;
};

enum class ELabUiSound : uint8 { Click, Back, Toggle, Purchase, Error, Discovery, Achievement };
enum class ELabNotice : uint8 { Success, Info, Warning, Error, Achievement, Safety };
struct FLabNotice
{
    FString Message;
    ELabNotice Kind;
    FLabNotice(FString Text=FString(),ELabNotice Type=ELabNotice::Info) : Message(MoveTemp(Text)), Kind(Type) {}
};

USTRUCT(BlueprintType)
struct FLabVisual
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) double LiquidVolumeLitres = 0;
    UPROPERTY(BlueprintReadOnly) double SolidVolumeLitres = 0;
    UPROPERTY(BlueprintReadOnly) double TemperatureC = 0;
    UPROPERTY(BlueprintReadOnly) double Ph = 0;
    UPROPERTY(BlueprintReadOnly) double IonicStrengthMolar = 0;
    UPROPERTY(BlueprintReadOnly) FLinearColor AbsorbanceRGB = FLinearColor::Black;
    UPROPERTY(BlueprintReadOnly) FLinearColor ScatterTintRGB = FLinearColor::Black;
    UPROPERTY(BlueprintReadOnly) float Turbidity = 0;
    UPROPERTY(BlueprintReadOnly) float ViscosityCp = 0;
    UPROPERTY(BlueprintReadOnly) float RefractiveIndex = 0;
    UPROPERTY(BlueprintReadOnly) float OrganicLayerFraction = 0;
    UPROPERTY(BlueprintReadOnly) FLinearColor OrganicAbsorbanceRGB = FLinearColor::Black;
    UPROPERTY(BlueprintReadOnly) float PrecipitateHeightM = 0;
    UPROPERTY(BlueprintReadOnly) FLinearColor PrecipitateRGB = FLinearColor::Black;
    UPROPERTY(BlueprintReadOnly) int32 PrecipitateMorphology = 0;
    UPROPERTY(BlueprintReadOnly) float MetalCoatingCoverage = 0;
    UPROPERTY(BlueprintReadOnly) FLinearColor MetalCoatingRGB = FLinearColor::Black;
    UPROPERTY(BlueprintReadOnly) float SilverMirrorCoverage = 0;
    UPROPERTY(BlueprintReadOnly) float BubbleRateHz = 0;
    UPROPERTY(BlueprintReadOnly) FLinearColor GasPlumeRGB = FLinearColor::Black;
    UPROPERTY(BlueprintReadOnly) float GasPlumeOpacity = 0;
    // Distinct from persistent hazard flags. Only rising milestone edges ignite.
    int32 AlkaliFlash = 0;
    double SodiumMol=0, PotassiumMol=0, HydrogenRate=0;
    bool bSurfaceBubbles=false, bNarrowRisk=false, bHydrogenBreak=false, bThermalBreak=false, bGasExposure=false;
    UPROPERTY(BlueprintReadOnly) int32 HazardFlags = 0;
};

UENUM(BlueprintType)
enum class ELabMode : uint8 { ChaosSandbox, Forensic, Synthesis };
enum class ELabEquipment : uint8 { AnalyticalScale, Hotplate, Colorimeter, TransferPipette, Microscope, Distiller, Mortar };

USTRUCT()
struct FLabObservation
{
    GENERATED_BODY()
    UPROPERTY() int32 Count=0;
    UPROPERTY() double Temperature=0;
    UPROPERTY() double Ph=0;
    UPROPERTY() bool bLiquid=false;
    UPROPERTY() FLinearColor Liquid=FLinearColor::Black;
    UPROPERTY() FLinearColor Solid=FLinearColor::Black;
    UPROPERTY() FLinearColor Gas=FLinearColor::Black;
    UPROPERTY() float HeightMm=0;
    UPROPERTY() float BubbleHz=0;
    UPROPERTY() float PlumeOpacity=0;
};

USTRUCT()
struct FLabProfile
{
    GENERATED_BODY()
    UPROPERTY() ELabMode Mode = ELabMode::ChaosSandbox;
    UPROPERTY() TArray<FString> CompletedContracts;
    UPROPERTY() TMap<FString,float> BestScores;
    UPROPERTY() int32 SchemaVersion = 5;
    UPROPERTY() int32 CheckinDay = 0;
    UPROPERTY() int32 CheckinStreak = 0;
    UPROPERTY() int32 SpecialTickets = 0;
    UPROPERTY() double TimedPassSecondsRemaining = 0;
    UPROPERTY() bool bSpecialLabPermanent = false;
    UPROPERTY() bool bClassroom = false;
    UPROPERTY() bool bHardcore = false;
    UPROPERTY() bool bNeedsShower = false;
    UPROPERTY() bool bSafetyPenalty = false;
    UPROPERTY() int32 RankXp = 0;
    UPROPERTY() int32 DispatchStreak = 0;
    UPROPERTY() int32 DispatchBest = 0;
    UPROPERTY() int32 DispatchWins = 0;
    UPROPERTY() bool bStarted = false;
    UPROPERTY() TArray<FString> Journal;
    UPROPERTY() TMap<FString,FLabObservation> Observations;
    UPROPERTY() TArray<FString> Favorites;
    UPROPERTY() TArray<FString> Achievements;
    UPROPERTY() double BestPurity = 0;
    UPROPERTY() int32 SafeStreak = 0;
    UPROPERTY() int32 Health = 100;
    UPROPERTY() int32 FlameMask = 0;
    UPROPERTY() TMap<FString,double> Stock;
    UPROPERTY() int32 StockRevision = 1;
    UPROPERTY() bool bRespirator = false;
    UPROPERTY() bool bAnalyticalScale = false;
    UPROPERTY() bool bTransferPipette = false;
    UPROPERTY() bool bColorimeter = false;
    UPROPERTY() bool bMicroscope = false;
    UPROPERTY() bool bDistiller = false;
    UPROPERTY() bool bMortar = false;
    UPROPERTY() bool bHotplate = false;
    UPROPERTY() float UiVolume = .6f;
    UPROPERTY() int32 Credits = 200;
    UPROPERTY() int32 ProtectiveKit = 0;
    UPROPERTY() int32 EquippedKit = 0;
    UPROPERTY() bool bTrackerCollapsed = false;
    UPROPERTY() int32 FinishedLessons = 0;
    UPROPERTY() int32 Jobs = 0;
    UPROPERTY() int32 Outstanding = 0;
    UPROPERTY() FString Language = TEXT("en");
    UPROPERTY() int32 GraphicsTier = -1;
    UPROPERTY() float FieldOfView = 90;
    UPROPERTY() float MouseSensitivity = 1;
    UPROPERTY() bool bInvertY = false;
    UPROPERTY() int32 DisplayMode = -1;
    UPROPERTY() int32 DisplayWidth = 0;
    UPROPERTY() int32 DisplayHeight = 0;
    UPROPERTY() bool bVSync = false;
    UPROPERTY() int32 FpsLimit = 0;
    UPROPERTY() int32 MutedChannels = 0;
    UPROPERTY() float ResolutionScale = 100;
    UPROPERTY() float MasterVolume = 1;
    UPROPERTY() float MusicVolume = .65f;
    UPROPERTY() float SfxVolume = 1;
    UPROPERTY() float AmbienceVolume = .5f;
    UPROPERTY() bool bReducedMotion = false;
    UPROPERTY() float ShakeStrength = .72f;
    UPROPERTY() bool bReduceFlash = false;
    UPROPERTY() float Brightness = .75f;
    UPROPERTY() float HudScale = 1.f;
    UPROPERTY() float SafeMargin = .05f;
    UPROPERTY() bool bShowCrosshair = true;
    UPROPERTY() bool bShowKeyHints = true;
    UPROPERTY() TMap<FString,FString> Keys;
};

UCLASS()
class CHEMISTRYLABUE5_API ULabSimSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
    int32 TitleSample = INDEX_NONE;
    // Immutable catalog and pre-parsed public metadata for this game instance.
    ChemLabSim* TemplateSim = nullptr;
    bool LoadTemplate();
    void CacheCatalog();
    FString CatalogJson, SupplyJson;
    TArray<FString> ContractIds;
    TSet<FString> ForensicContracts;
    TMap<FString,FLinearColor> StockTintCache;
    TMap<FString,FString> SupplyLabels;
    TSet<FString> SolidSupplies;
    TMap<int32,ChemLabSim*> Vessels;
    TSharedPtr<struct FLabPracticeState> PracticeState;
    TMap<int32,bool> HoodVessels;
    TMap<int32,FString> UnidentifiedSamples;
    int32 NextId = 1;
    TMap<int32,int32> TrapSources;
    TMap<int32,int32> DiscoveryIndex, PreviousRisks, Observed;
    bool Unlock(const FString& Key);
    bool bIncident = false;
    bool bSubmitted = false;
    bool bProtectSave = false;
    void AwardContract(const FString& Id,double Purity,int32 Safety);
    bool CommitGrade(const FString& Id,const ChemContractGrade& Grade);
    void Discover(const FString& Eq,const FLabVisual& Visual,bool Liquid,FLinearColor Color);
    TMap<int32,double> GasSeconds;
    void TrackRisks(int32 Id,bool Toxic,bool Hot,double Dt=0,int32 Flags=0,bool Heating=false);
    void RecordSpectrum(int32 Signature,bool Complete);
    void ChangeCredits(int32 Delta,const FString& Reason,bool ProfileReward=false);
    void CheckAchievements();
    void ClearTracking(int32 Id);
public:
#if WITH_EDITOR
    /** Map import builds once. Map reload and PIE must find the saved capture without rebuilding. */
    UFUNCTION(BlueprintCallable, Category="Lab|Editor")
    static bool BuildLabReflections(UWorld* World, bool bBuild);
#endif
    UPROPERTY(BlueprintReadWrite) double AmbientC = 22;
    UPROPERTY(BlueprintReadWrite) bool bHoodOn = false;
    FLabProfile Profile;
    bool bSpecialRoom=false;
    bool bStoreEntitled=false;
    bool HasPermanentAccess() const { return Profile.bSpecialLabPermanent || bStoreEntitled; }
    void SetStoreEntitlement(bool Verified) { bStoreEntitled=Verified; }
    static int32 Today();
    static int32 Reward(int32 Day) { return 25+5*Day; }
    bool ClaimDay(int32 Day);
    bool BuyAccess(bool Permanent);
    bool StartSpecial();
    void StopSpecial();
    bool ConsumePass(double Seconds);
    double LastPassTick=0;
    double PassCheckpoint=0;
    static bool IsNatural(const FString& Key);
    static constexpr int32 TicketPrice=90;
    static constexpr int32 PermanentPrice=900;
    static constexpr int32 MaskPrice = 150;
    static constexpr int32 FullKit = 31;
    static constexpr int32 LastChapter = LAB_DEMO_BUILD ? 2 : 5;
    static constexpr int32 LastDispatchTier = LAB_DEMO_BUILD ? 1 : 3;
    FLinearColor LastReading = FLinearColor::Black;
    double SolarHour = 9;
    int32 Worn = 0;
    int32 GuidedLesson=INDEX_NONE;
    bool bLessonVerified=false;
    bool BeginGuidance(int32 Lesson);
    void EndGuidance(bool CompletedLesson);
    void ConfirmLesson(int32 Lesson);
    bool ChangeGear(int32 Slot);
    bool ProtectedAction();
    bool Filter(int32 Source,int32 Destination,double Ml,bool Pipette=false);
    int32 DistillerFeed = INDEX_NONE, DistillerReceiver = INDEX_NONE;
    bool bDistilling = false;
    double CollectedMl = 0, CollectGoalMl = 25;
    bool RecoverWater(double Ml);
    bool AddMilled(int32 Id,const FString& Reagent,double Grams);
    int32 DishId = INDEX_NONE;
    double ResidueGrams = 0;
    FLabVisual Residue;
    bool Recover(int32 Source,int32 Destination);
    bool Ignite(int32 Id);
    bool Assay(double& G,double& Goal,double& M,double& Target,double& Impurities) const;
    bool Preview(double& Score,double& Purity) const;
    UPROPERTY(Transient) TArray<TObjectPtr<class USoundWave>> UiSounds;
    double LastUiSound=-1;
    void InitUiAudio();
    void UiSound(ELabUiSound Sound);
    TArray<FLabNotice> Notices;
    TMap<int32,int32> VesselHazards;
    int32 ActiveHazards = 0;
    void UpdateHazards(int32 Id,int32 Flags);
    bool bSaveFailed = false;
#if WITH_EDITOR
    bool bReviewReadOnly = false;
    void ProtectReviewProfile() { bProtectSave=true; bReviewReadOnly=true; }
    bool ProgressTest();
    static FString Phase3TestProfile();
#endif
    struct FSupply
    {
        const TCHAR* Chemical;
        const TCHAR* Label;
        const TCHAR* Unit;
        double Quantity;
        int32 Price;
        bool bStarter = true;
    };
    static const TArray<FSupply>& Supplies();
    double Available(const FString& Chemical) const;
    bool BuySupply(const FString& Chemical,int32 Packs=1);
    FString LastOrder;
    double LastOrderTime=-1;
    bool Dispense(int32 Id,const FString& Chemical,double Amount,bool Solid,bool Milled=false,bool Instrument=false);
    bool BuyRespirator();
    bool HasEquipment(ELabEquipment Equipment) const;
    bool BuyEquipment(ELabEquipment Equipment);
    static int32 EquipmentPrice(ELabEquipment Equipment);
    static const TCHAR* EquipmentLabel(ELabEquipment Equipment);
    void RegisterHoodVessel(int32 Id) { HoodVessels.Add(Id,true); }
    void Shower();
    int32 AllocateGasTrap() { return NextId++; }
    void ResetCollectors();
    void ResetGasTrap(int32 TrapId);
    bool SetVesselSealed(int32 Id,bool Sealed);
    bool CollectGasStep(int32 SourceId,int32 TrapId,int32 Method,double Dt,FLabGasTrapState& Out);
    bool TestGasSplint(int32 TrapId,bool Glowing,int32& OutResult);
    void GasExposure(int32 TrapId,bool Active,double Dt);
    bool ConfigureShape(int32 Id,bool Narrow);
    UFUNCTION(BlueprintCallable, Category="Lab|Chemistry")
    bool SetVesselConditions(int32 Id, const FLabVesselConditions& Conditions);
    UFUNCTION(BlueprintPure, Category="Lab|Chemistry")
    bool GetVesselConditions(int32 Id, FLabVesselConditions& OutConditions) const;
    UFUNCTION(BlueprintCallable, Category="Lab|Chemistry")
    bool GetIRSpectrum(int32 Id, int32 NumBins, TArray<float>& OutTransmittancePct, FString& OutPeaksJson) const;
    UFUNCTION(BlueprintCallable, Category="Lab|Chemistry")
    FString RunTLC(int32 Id, double EthylAcetateFraction, int32 Modifier) const;
    UFUNCTION(BlueprintCallable, Category="Lab|Chemistry")
    bool ExtractLLE(int32 FunnelId, int32 OrganicId, int32 AqueousId, bool& bOutOrganicOnBottom);
    UFUNCTION(BlueprintCallable, Category="Lab|Chemistry")
    bool DistillStep(int32 PotId, int32 ReceiverId, double Watts, double Dt, double& OutHeadTempC, double& OutDistilledMl);
    UFUNCTION(BlueprintCallable, Category="Lab|Chemistry")
    FString PerceiveSmilesJson(const FString& Smiles) const;

    FString SupplyLabel(const FString& Key) const { return SupplyLabels.FindRef(Key); }
    bool IsSolidSupply(const FString& Key) const { return SolidSupplies.Contains(Key); }
    FLinearColor GetStockTint(const FString& Key) const;
    double ExposureSeconds() const;
    void GlassIncident();
    float KickSeconds=0;
    bool EvacuateIfNeeded();
    bool TestFlame(int32 Id,FLinearColor& OutRGB,float& OutIntensity);
    void SetMode(ELabMode NewMode);
    static int32 ReactionGroups(const FString& Equation);
    bool ToggleFavorite(const FString& Equation);
    TArray<FString> Milestones() const;
    bool IsCatalogContract(const FString& Id) const;
    TPair<int32,int32> MilestoneProgress(const FString& Id) const;
    FString MilestoneLabel(const FString& Key) const;
    TMap<FName,FKey> CustomKeybinds;
    FLabDispatch Dispatch;
    bool StartDispatch(int32 Id,uint64 Seed,int32 Tier);
    bool FinishDispatch(const FString& Guess);
    bool IsDispatch() const { return ActiveContract==TEXT("@dispatch"); }
    int32 Rank() const { return 1+Profile.RankXp/500; }
    int32 AnalysisVessel=INDEX_NONE;
    FString SupplyCatalog() const;
    TArray<FString> ReferenceBands() const;
    bool ReadCurve(int32 Id,bool Titration,FLabCurve& Out,bool Observe=false);
    uint32 RecordingEpoch=0;
    bool RecordCurve(int32 Id,bool Start);
    int32 Evidence() const;
    static FString StockKey(const FString& Chemical);
    FString ActiveContract;
    FLabSubmission LastSubmission;
    int32 BaseReward(const FString& Id) const;
    void CancelContract();
    bool IsUnidentified(int32 Id) const { return UnidentifiedSamples.Contains(Id); }
    bool HasPendingContract() const { return !ActiveContract.IsEmpty() && !bSubmitted; }
    int32 ContractVessel = INDEX_NONE;
    void Initialize(FSubsystemCollectionBase& Collection) override;
    UFUNCTION(BlueprintCallable) bool SaveProfile();
    UFUNCTION(BlueprintCallable) bool LoadProfile();
    UFUNCTION(BlueprintPure) float GetMasterVolume() const { return (Profile.MutedChannels & 1) ? 0.f : Profile.MasterVolume; }
    UFUNCTION(BlueprintPure) float GetSfxVolume() const { return (Profile.MutedChannels & 2) ? 0.f : Profile.SfxVolume; }
    UFUNCTION(BlueprintPure) float GetAmbienceVolume() const { return (Profile.MutedChannels & 4) ? 0.f : Profile.AmbienceVolume; }
    UFUNCTION(BlueprintPure) float GetMusicVolume() const { return (Profile.MutedChannels & 16) ? 0.f : Profile.MusicVolume; }
    UFUNCTION(BlueprintCallable) bool GetFlameColor(int32 Id,FLinearColor& OutRGB,float& OutIntensity) const;
    UFUNCTION(BlueprintCallable) FString GetCompositionJson(int32 Id) const;
    UFUNCTION(BlueprintCallable) FString GetContractsJson() const;
    UFUNCTION(BlueprintCallable) bool StartContractOnVessel(int32 Id,FString ContractId);
    UFUNCTION(BlueprintCallable) bool EvaluateContractOnVessel(int32 Id,FString ContractId,FString Guess,float& OutScore,FString& OutFeedback);
    void Deinitialize() override;
    UFUNCTION(BlueprintCallable) int32 CreateVessel(double CapacityMl = 0.0, bool bGradualGlucose = false);
    bool PreviewTitleSample(float DeltaSeconds,FLabVisual& Out);
    void CloseTitleSample();
    UFUNCTION(BlueprintCallable) void ReleaseVessel(int32 Id);
    UFUNCTION(BlueprintCallable) bool Reset(int32 Id);
    UFUNCTION(BlueprintCallable) bool AddReagent(int32 Id, FString Formula, double Grams);
    UFUNCTION(BlueprintCallable) bool Dose(int32 Id, FString Formula, double Ml);
    UFUNCTION(BlueprintCallable) bool Heat(int32 Id, double Watts, double Dt);
    UFUNCTION(BlueprintCallable) bool Indicator(int32 Id, int32 Index);
    UFUNCTION(BlueprintCallable) FString Equation(int32 Id) const;
    bool Step(int32 Id, double Dt, FLabVisual& Out, double TargetC = 0,
        double Watts = 0, double StirFraction = 0, bool ExternalHeat = false);
    UFUNCTION(BlueprintCallable) void BeginContract(ELabMode Kind, FString Expected);
    UFUNCTION(BlueprintCallable) bool Submit(int32 Id, FString Identification);
    UPROPERTY(BlueprintReadOnly) ELabMode Mode = ELabMode::ChaosSandbox;
    UPROPERTY(BlueprintReadOnly) int32 Completed = 0;
};
