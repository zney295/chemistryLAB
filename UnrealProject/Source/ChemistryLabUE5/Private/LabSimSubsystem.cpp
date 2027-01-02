#include "LabSimSubsystem.h"
#include "Misc/FileHelper.h"
#include <cmath>
#if LAB_NATIVE
#include <chemsim/chemsim_c_api.h>
#include <chemsim/vessel_batch.hpp>
#endif

bool ULabSimSubsystem::LoadTemplate()
{
#if LAB_NATIVE
    if (TemplateSim) return true;
    ChemLabSim* Sim = nullptr;
#if !UE_BUILD_SHIPPING
    for (const FString& Dir : {FPaths::ProjectDir()/TEXT("ChemSimData"),
                               FPaths::ProjectDir()/TEXT("../ChemSimCore/data")})
    {
        if (!FPaths::FileExists(Dir/TEXT("contracts.json"))) continue;
        Sim = chemsim_create(TCHAR_TO_UTF8(*FPaths::ConvertRelativePathToFull(Dir)));
        if (Sim) break;
    }
#endif
    if (!Sim)
    {
        const FString Dir = FPaths::ProjectContentDir()/TEXT("Data");
        FString Reagents, Contracts;
        if (FFileHelper::LoadFileToString(Reagents, *(Dir/TEXT("reagents.json"))) &&
            FFileHelper::LoadFileToString(Contracts, *(Dir/TEXT("contracts.json"))))
            Sim = chemsim_create_from_memory(TCHAR_TO_UTF8(*Reagents), TCHAR_TO_UTF8(*Contracts));
    }
    if (!Sim) return false;
    TemplateSim=Sim;
    TArray<char> Buffer;
    Buffer.SetNumZeroed(262144);
    if (!chemsim_contract_list_json_utf8(TemplateSim,Buffer.GetData(),Buffer.Num()))
        CatalogJson=UTF8_TO_TCHAR(Buffer.GetData());
    if (!chemsim_supply_list_json_utf8(TemplateSim,Buffer.GetData(),Buffer.Num()))
        SupplyJson=UTF8_TO_TCHAR(Buffer.GetData());
    CacheCatalog();
    return true;
#else
    return false;
#endif
}

int32 ULabSimSubsystem::CreateVessel(double CapacityMl, bool bGradualGlucose)
{
#if LAB_NATIVE
    if (auto* Sim = LoadTemplate() ? chemsim_clone(TemplateSim) : nullptr)
    {
        if (!chemsim_vessel_reset(Sim, 0, AmbientC) ||
            !chemsim_vessel_configure(Sim, 0, CapacityMl, bGradualGlucose))
        {
            chemsim_destroy(Sim);
            return INDEX_NONE;
        }
        Vessels.Add(NextId, Sim);
        return NextId++;
    }
#endif
    UE_LOG(LogTemp, Warning, TEXT("Lab vessel unavailable. Check ChemSimCore and staged data."));
    return INDEX_NONE;
}

bool ULabSimSubsystem::PreviewTitleSample(float DeltaSeconds,FLabVisual& Out)
{
    if (TitleSample==INDEX_NONE)
    {
        TitleSample=CreateVessel(250);
        if (TitleSample==INDEX_NONE) return false;
        if (!Dose(TitleSample,TEXT("water"),115) || !AddReagent(TitleSample,TEXT("CuSO4"),2.5) ||
            !Dose(TitleSample,TEXT("ammonia"),8))
        {
            CloseTitleSample();
            return false;
        }
    }
    return Step(TitleSample,DeltaSeconds,Out);
}

void ULabSimSubsystem::CloseTitleSample()
{
    if (TitleSample!=INDEX_NONE) ReleaseVessel(TitleSample);
    TitleSample=INDEX_NONE;
}

void ULabSimSubsystem::ReleaseVessel(int32 Id)
{
#if LAB_NATIVE
    if (auto* S = Vessels.FindRef(Id)) chemsim_destroy(S);
#endif
    ClearTracking(Id);
    if (ContractVessel == Id) { ActiveContract.Empty(); ContractVessel = INDEX_NONE; }
    HoodVessels.Remove(Id);
    Vessels.Remove(Id);
    if (Id == DistillerFeed || Id == DistillerReceiver)
    {
        bDistilling = false;
        if (Id==DistillerFeed) { DistillerFeed = INDEX_NONE; CollectedMl = 0; }
        if (Id==DistillerReceiver) DistillerReceiver = INDEX_NONE;
    }
    if (Id==DishId)
    {
        DishId = INDEX_NONE;
        ResidueGrams = 0;
        Residue = {};
    }
}

void ULabSimSubsystem::Deinitialize()
{
    if (Profile.bStarted && !bProtectSave) SaveProfile();
    PracticeState.Reset();
    TArray<int32> Keys;
    Vessels.GetKeys(Keys);
    for (int32 Id : Keys) ReleaseVessel(Id);
#if LAB_NATIVE
    chemsim_destroy(TemplateSim);
    TemplateSim=nullptr;
#endif
    Super::Deinitialize();
}

bool ULabSimSubsystem::SetVesselSealed(int32 Id,bool Sealed)
{
#if LAB_NATIVE
    auto* S=Vessels.FindRef(Id);
    return S && chemsim_vessel_set_sealed(S,0,Sealed)==0;
#else
    return false;
#endif
}

void ULabSimSubsystem::ResetGasTrap(int32 TrapId)
{
#if LAB_NATIVE
    if (auto* S=Vessels.FindRef(TrapSources.FindRef(TrapId)))
        chemsim_vessel_reset(S,TrapId,AmbientC);
#endif
    ClearTracking(TrapId);
    TrapSources.Remove(TrapId);
}

#if LAB_NATIVE
namespace
{
    float SrgbChannelToLinear(float C)
    {
        C = C < 0.f ? 0.f : (C > 1.f ? 1.f : C);
        return C <= 0.04045f ? C / 12.92f : std::pow((C + 0.055f) / 1.055f, 2.4f);
    }

    FLinearColor GasSrgbToLinear(const float Rgb[3])
    {
        return FLinearColor(
            SrgbChannelToLinear(Rgb[0]),
            SrgbChannelToLinear(Rgb[1]),
            SrgbChannelToLinear(Rgb[2]));
    }
}
#endif

bool ULabSimSubsystem::CollectGasStep(int32 SourceId,int32 TrapId,int32 Method,double Dt,FLabGasTrapState& Out)
{
#if LAB_NATIVE
    // Each UE vessel owns a separate simulator with its sample at index 0.
    // The collection ABI needs both samples in that same simulator.
    auto* S=Vessels.FindRef(SourceId);
    if (!S || TrapId<=0 || TrapId==SourceId || Method<0 || Method>3 || Dt<0) return false;
    if (TrapSources.FindRef(TrapId)!=SourceId)
    {
        if (!chemsim_vessel_reset(S,TrapId,AmbientC)) return false;
        TrapSources.Add(TrapId,SourceId);
    }
    ChemGasTrapState Gas{};
    if (chemsim_gas_collect_step(S,0,TrapId,Method,Dt,&Gas)!=0) return false;
    Out.GasFormula=UTF8_TO_TCHAR(Gas.gas_formula);
    Out.MolarMass=Gas.molar_mass;
    Out.CollectedMoles=Gas.collected_moles;
    Out.CollectedMl=Gas.collected_ml;
    Out.CapacityMl=Gas.capacity_ml;
    Out.GasRGB=GasSrgbToLinear(Gas.gas_rgb);
    Out.Purity=Gas.purity;
    Out.Method=Gas.method;
    Out.bSealed=Gas.sealed!=0;
    Out.bWaterAbsorbed=Gas.water_absorbed!=0;
    Out.bWrongDensity=Gas.wrong_density!=0;
    return true;
#else
    return false;
#endif
}

void ULabSimSubsystem::GasExposure(int32 TrapId,bool Active,double Dt)
{
#if LAB_NATIVE
    UpdateHazards(TrapId,Active ? int32(CHEM_TOXIC) : 0);
    const bool Ventilated=bHoodOn && HoodVessels.FindRef(TrapSources.FindRef(TrapId));
    TrackRisks(TrapId,Active && !Ventilated,false,Dt);
#endif
}

bool ULabSimSubsystem::TestGasSplint(int32 TrapId,bool Glowing,int32& OutResult)
{
    OutResult=0;
#if LAB_NATIVE
    static_assert(int32(CHEM_SPLINT_POP)==FLabGasTrapState::Pop && int32(CHEM_SPLINT_RELIGHT)==FLabGasTrapState::Relight &&
        int32(CHEM_SPLINT_EXTINGUISH)==FLabGasTrapState::Extinguish && int32(CHEM_SPLINT_TOXIC_CLOUD)==FLabGasTrapState::ToxicCloud);
    const auto* S=Vessels.FindRef(TrapSources.FindRef(TrapId));
    return S && chemsim_gas_test_splint(S,TrapId,Glowing,&OutResult)==0;
#else
    return false;
#endif
}

bool ULabSimSubsystem::ConfigureShape(int32 Id,bool Narrow)
{
#if LAB_NATIVE
    return chemsim_vessel_set_shape(Vessels.FindRef(Id),0,Narrow ? CHEM_SHAPE_NARROW : CHEM_SHAPE_OPEN)!=0;
#else
    return false;
#endif
}

bool ULabSimSubsystem::Reset(int32 Id)
{
    ClearTracking(Id);
    if (ContractVessel == Id) { ActiveContract.Empty(); ContractVessel = INDEX_NONE; }
#if LAB_NATIVE
    if (auto* S = Vessels.FindRef(Id))
    {
        if (Id==DistillerFeed || Id==DistillerReceiver) bDistilling = false;
        if (Id==DistillerFeed) CollectedMl = 0;
        if (Id==DishId) { Residue = {}; ResidueGrams = 0; }
        return chemsim_vessel_reset(S, 0, AmbientC) != 0;
    }
#endif
    return false;
}

bool ULabSimSubsystem::AddReagent(int32 Id, FString Formula, double Grams)
{
#if LAB_NATIVE
    if (auto* S = Vessels.FindRef(Id))
        return chemsim_vessel_add_reagent(S, 0, TCHAR_TO_UTF8(*Formula), Grams) != 0;
#endif
    return false;
}

bool ULabSimSubsystem::Dose(int32 Id, FString Formula, double Ml)
{
#if LAB_NATIVE
    // Bare IDs and formula aliases in Unreal always refer to physical stock.
    // The compatibility ABI also accepts explicit prepared 1 M standards.
    if (!Formula.EndsWith(TEXT("-1M")) && !Formula.EndsWith(TEXT("-supply")))
        Formula+=TEXT("-supply");
    if (auto* S = Vessels.FindRef(Id))
        return chemsim_vessel_dose_volume_ml(S, 0, TCHAR_TO_UTF8(*Formula), Ml) != 0;
#endif
    return false;
}

bool ULabSimSubsystem::Heat(int32 Id, double Watts, double Dt)
{
#if LAB_NATIVE
    if (auto* S = Vessels.FindRef(Id))
        return chemsim_vessel_apply_heat_watts(S, 0, Watts, Dt) != 0;
#endif
    return false;
}

bool ULabSimSubsystem::Indicator(int32 Id, int32 Index)
{
#if LAB_NATIVE
    if (auto* S = Vessels.FindRef(Id))
        return chemsim_vessel_set_indicator(S, 0, Index) != 0;
#endif
    return false;
}

FString ULabSimSubsystem::Equation(int32 Id) const
{
    if (IsUnidentified(Id)) return {};
#if LAB_NATIVE
    if (auto* S = Vessels.FindRef(Id))
    {
        char Eq[4096]{};
        if (chemsim_vessel_get_last_equation_utf8(S, 0, Eq, sizeof(Eq)-1) != 0)
            return UTF8_TO_TCHAR(Eq);
    }
#endif
    return {};
}

bool ULabSimSubsystem::Step(int32 Id, double Dt, FLabVisual& Out, double TargetC,
    double Watts, double StirFraction, bool ExternalHeat)
{
#if LAB_NATIVE
    if (auto* S = Vessels.FindRef(Id))
    {
        const bool Ventilated = bHoodOn && HoodVessels.FindRef(Id);
        const int32 Advanced = Watts > 0 || StirFraction > 0
            ? chemsim_vessel_tick_controlled(S, 0, Dt, AmbientC, Ventilated, TargetC, Watts, StirFraction)
            : chemsim_vessel_tick(S, 0, Dt, AmbientC, Ventilated);
        if (!Advanced)
            return false;
        ChemVesselVisualSnapshot V{};
        if (chemsim_vessel_get_visual_snapshot(S, 0, &V) == 0)
            return false;
        Out.LiquidVolumeLitres = V.liquid_volume_litres;
        Out.SolidVolumeLitres = V.solid_volume_litres;
        Out.TemperatureC = V.temperature_c;
        Out.Ph = V.ph;
        Out.IonicStrengthMolar = V.ionic_strength_molar;
        Out.AbsorbanceRGB = FLinearColor(V.absorbance_rgb[0], V.absorbance_rgb[1], V.absorbance_rgb[2]);
        Out.ScatterTintRGB = FLinearColor(V.scatter_tint_rgb[0], V.scatter_tint_rgb[1], V.scatter_tint_rgb[2]);
        Out.Turbidity = V.turbidity;
        Out.ViscosityCp = V.viscosity_cp;
        Out.RefractiveIndex = V.refractive_index;
        Out.OrganicLayerFraction = V.organic_layer_fraction;
        Out.OrganicAbsorbanceRGB = FLinearColor(V.organic_absorbance_rgb[0], V.organic_absorbance_rgb[1], V.organic_absorbance_rgb[2]);
        Out.PrecipitateHeightM = V.precipitate_height_m;
        Out.PrecipitateRGB = FLinearColor(V.precipitate_rgb[0], V.precipitate_rgb[1], V.precipitate_rgb[2]);
        Out.PrecipitateMorphology = V.precipitate_morphology;
        Out.MetalCoatingCoverage = V.metal_coating_coverage;
        Out.MetalCoatingRGB = FLinearColor(V.metal_coating_rgb[0], V.metal_coating_rgb[1], V.metal_coating_rgb[2]);
        Out.SilverMirrorCoverage = V.silver_mirror_coverage;
        Out.BubbleRateHz = V.bubble_rate_hz;
        Out.GasPlumeRGB = GasSrgbToLinear(V.gas_plume_rgb);
        Out.GasPlumeOpacity = V.gas_plume_opacity;
        Out.HazardFlags = V.hazard_flags;
        Out.AlkaliFlash = 0;
        ChemSurfaceState Surface{};
        if (!chemsim_vessel_get_surface_state(S,0,&Surface)) return false;
        Out.SodiumMol=Surface.sodium_moles;
        Out.PotassiumMol=Surface.potassium_moles;
        Out.HydrogenRate=Surface.hydrogen_moles_per_second;
        Out.bSurfaceBubbles=(Surface.flags & CHEM_SURFACE_BUBBLES)!=0;
        Out.bNarrowRisk=(Surface.flags & CHEM_NARROW_WARNING)!=0;
        Out.bHydrogenBreak=(Surface.flags & CHEM_HYDROGEN_BREAK)!=0;
        Out.bThermalBreak=(Surface.flags & CHEM_THERMAL_BREAK)!=0;
        Out.bGasExposure=!Ventilated && (Surface.flags & CHEM_TOXIC_VAPOUR)!=0;
        // A presentation-only vessel cannot earn discoveries, consume career stock or affect health.
        if (Id==TitleSample) return true;
        UpdateHazards(Id,Out.HazardFlags);
        TrackRisks(Id,Out.bGasExposure,(V.hazard_flags & CHEM_HOT)!=0,Dt,V.hazard_flags,Watts>0 || ExternalHeat);
        // Keep colors, measurements and safety live. Read the discovery stream only
        // after identification so the journal cannot disclose an unknown species.
        const uint32 Flashes=chemsim_vessel_take_flashes(S,0);
        if (IsUnidentified(Id)) return true;
        Out.AlkaliFlash = (Flashes & CHEM_POTASSIUM_WATER) ? 2 : (Flashes & CHEM_SODIUM_WATER) ? 1 : 0;
        const auto Events = chemsim_vessel_milestones(S,0);
        int32& Seen = Observed.FindOrAdd(Id);
        if (int32(Events) != Seen)
        {
            Seen = int32(Events);
            if (!bSpecialRoom && GuidedLesson==INDEX_NONE)
            {
                bool Changed = false;
                if (Events & CHEM_SILVER_MIRROR) Changed |= Unlock(TEXT("Mirror"));
                if (Events & CHEM_GOLDEN_RAIN) Changed |= Unlock(TEXT("Rain"));
                if (Events & CHEM_COLD_DISSOLUTION) Changed |= Unlock(TEXT("Cold"));
                if (Events & CHEM_IODIDE_FOAM) Changed |= Unlock(TEXT("Foam"));
                if (Events & CHEM_SODIUM_WATER) Changed |= Unlock(TEXT("Sodium"));
                if (Events & CHEM_POTASSIUM_WATER) Changed |= Unlock(TEXT("Potassium"));
                if (Events & CHEM_PRECISE_NEUTRALIZATION) Changed |= Unlock(TEXT("Precision"));
                if (Changed) SaveProfile();
            }
        }
        int32& Index = DiscoveryIndex.FindOrAdd(Id);
        char Entry[4096];
        while (chemsim_vessel_discovery_utf8(S,0,Index,Entry,sizeof(Entry)) == 0)
        {
            ++Index;
            if (bSpecialRoom || GuidedLesson!=INDEX_NONE) continue;
            float RGB[3]{};
            const bool Liquid=!chemsim_liquid_rgb(&V,RGB);
            Discover(UTF8_TO_TCHAR(Entry),Out,Liquid,FLinearColor(RGB[0],RGB[1],RGB[2]));
        }
        return true;
    }
#endif
    return false;
}

void ULabSimSubsystem::BeginContract(ELabMode Kind, FString Expected)
{
    SetMode(Kind);
    for (const auto& Pair : Vessels)
    {
        StartContractOnVessel(Pair.Key,Expected.TrimStartAndEnd());
        break;
    }
}

bool ULabSimSubsystem::Submit(int32 Id, FString Identification)
{
    float Score;
    FString Message;
    return EvaluateContractOnVessel(Id,ActiveContract,Identification,Score,Message) && Score >= 100;
}

bool ULabSimSubsystem::GetFlameColor(int32 Id,FLinearColor& OutRGB,float& OutIntensity) const
{
    OutRGB = FLinearColor::Black;
    OutIntensity = 0;
#if LAB_NATIVE
    float RGB[3]{};
    if (auto* S = Vessels.FindRef(Id))
        if (chemsim_vessel_get_flame_rgb(S,0,RGB,&OutIntensity)==0)
        {
            OutRGB = FLinearColor(RGB[0],RGB[1],RGB[2]);
            return true;
        }
#endif
    return false;
}

// Only the burner action records a test. Queries from lights and UI are read-only.
bool ULabSimSubsystem::TestFlame(int32 Id,FLinearColor& OutRGB,float& OutIntensity)
{
    OutRGB = FLinearColor::Black;
    OutIntensity = 0;
#if LAB_NATIVE
    float RGB[3]{};
    uint32_t Signature = 0;
    if (auto* S = Vessels.FindRef(Id))
        if (chemsim_vessel_flame_test(S,0,RGB,&OutIntensity,&Signature)==0)
        {
            OutRGB = FLinearColor(RGB[0],RGB[1],RGB[2]);
            if (Signature) chemsim_observe(S,0,CHEM_FLAME);
            if (!IsUnidentified(Id) && !bSpecialRoom && GuidedLesson==INDEX_NONE && Signature && !(Profile.FlameMask & Signature))
                RecordSpectrum(int32(Signature), (Profile.FlameMask | Signature) == CHEM_FLAME_ALL);
            return true;
        }
#endif
    return false;
}

FString ULabSimSubsystem::GetCompositionJson(int32 Id) const
{
    if (IsUnidentified(Id)) return {};
#if LAB_NATIVE
    if (auto* S = Vessels.FindRef(Id))
    {
        TArray<char> Buffer;
        Buffer.SetNumZeroed(65536);
        if (chemsim_vessel_get_composition_json_utf8(S,0,Buffer.GetData(),Buffer.Num()-1)==0)
            return UTF8_TO_TCHAR(Buffer.GetData());
    }
#endif
    return {};
}

bool ULabSimSubsystem::SetVesselConditions(int32 Id, const FLabVesselConditions& Conditions)
{
#if LAB_NATIVE
    return chemsim_vessel_set_conditions(Vessels.FindRef(Id),0,Conditions.ApparatusMode,
        Conditions.Atmosphere,Conditions.PressureAtm,Conditions.bUVLight ? 1 : 0)==0;
#else
    return false;
#endif
}

bool ULabSimSubsystem::GetVesselConditions(int32 Id, FLabVesselConditions& OutConditions) const
{
    OutConditions={};
#if LAB_NATIVE
    int32 UV=0;
    if (chemsim_vessel_get_conditions(Vessels.FindRef(Id),0,&OutConditions.ApparatusMode,
        &OutConditions.Atmosphere,&OutConditions.PressureAtm,&UV)) return false;
    OutConditions.bUVLight=UV!=0;
    return true;
#else
    return false;
#endif
}

bool ULabSimSubsystem::GetIRSpectrum(int32 Id, int32 NumBins, TArray<float>& OutTransmittancePct,
                                    FString& OutPeaksJson) const
{
    OutTransmittancePct.Reset();
    OutPeaksJson.Empty();
#if LAB_NATIVE
    if (IsUnidentified(Id) || NumBins<2 || NumBins>65536) return false;
    TArray<float> Samples;
    TArray<char> Peaks;
    Samples.SetNumZeroed(NumBins);
    Peaks.SetNumZeroed(262144);
    if (chemsim_vessel_get_ir_spectrum(Vessels.FindRef(Id),0,NumBins,Samples.GetData(),
        Peaks.GetData(),Peaks.Num())) return false;
    OutTransmittancePct=MoveTemp(Samples);
    OutPeaksJson=UTF8_TO_TCHAR(Peaks.GetData());
    return true;
#else
    return false;
#endif
}

FString ULabSimSubsystem::RunTLC(int32 Id, double EthylAcetateFraction, int32 Modifier) const
{
#if LAB_NATIVE
    if (IsUnidentified(Id)) return {};
    TArray<char> Buffer;
    Buffer.SetNumZeroed(262144);
    if (!chemsim_vessel_run_tlc(Vessels.FindRef(Id),0,EthylAcetateFraction,Modifier,
        Buffer.GetData(),Buffer.Num())) return UTF8_TO_TCHAR(Buffer.GetData());
#endif
    return {};
}

FString ULabSimSubsystem::PerceiveSmilesJson(const FString& Smiles) const
{
#if LAB_NATIVE
    TArray<char> Buffer;
    Buffer.SetNumZeroed(65536);
    if (!chemsim_organic_perceive_smiles_json_utf8(TCHAR_TO_UTF8(*Smiles),Buffer.GetData(),Buffer.Num()))
        return UTF8_TO_TCHAR(Buffer.GetData());
#endif
    return {};
}

bool ULabSimSubsystem::ExtractLLE(int32 FunnelId, int32 OrganicId, int32 AqueousId, bool& bOutOrganicOnBottom)
{
    bOutOrganicOnBottom=false;
#if LAB_NATIVE
    // Physical vessels own separate clones. Stage only slot 0 from each
    // clone, leaving practice snapshots and auxiliary gas traps untouched.
    chemsim::VesselBatch Batch{Vessels.FindRef(FunnelId),Vessels.FindRef(OrganicId),Vessels.FindRef(AqueousId)};
    int32 Bottom=0;
    if (chemsim_vessel_extract_lle(Batch.get(),0,1,2,&Bottom) || !Batch.commit()) return false;
    bOutOrganicOnBottom=Bottom!=0;
    if (IsUnidentified(FunnelId))
    {
        const auto Sample=UnidentifiedSamples.FindRef(FunnelId);
        UnidentifiedSamples.Add(OrganicId,Sample);
        UnidentifiedSamples.Add(AqueousId,Sample);
    }
    return true;
#else
    return false;
#endif
}

bool ULabSimSubsystem::DistillStep(int32 PotId, int32 ReceiverId, double Watts, double Dt,
                                  double& OutHeadTempC, double& OutDistilledMl)
{
    OutHeadTempC=OutDistilledMl=0;
#if LAB_NATIVE
    chemsim::VesselBatch Batch{Vessels.FindRef(PotId),Vessels.FindRef(ReceiverId)};
    double Head=0,Volume=0;
    if (chemsim_vessel_distill_step(Batch.get(),0,1,Watts,Dt,&Head,&Volume) || !Batch.commit()) return false;
    OutHeadTempC=Head;
    OutDistilledMl=Volume;
    if (Volume>0 && IsUnidentified(PotId))
        UnidentifiedSamples.Add(ReceiverId,UnidentifiedSamples.FindRef(PotId));
    return true;
#else
    return false;
#endif
}

FString ULabSimSubsystem::GetContractsJson() const
{
    return CatalogJson;
}

bool ULabSimSubsystem::StartContractOnVessel(int32 Id,FString ContractId)
{
#if LAB_NATIVE
    if (Mode == ELabMode::ChaosSandbox || Profile.bNeedsShower) return false;
    if (auto* S = Vessels.FindRef(Id))
        if (chemsim_career_start(S,0,TCHAR_TO_UTF8(*ContractId),Completed,
            Profile.CompletedContracts.Contains(ContractId),Mode==ELabMode::Forensic)==0)
        {
            ClearTracking(Id);
            if (Mode==ELabMode::Forensic) UnidentifiedSamples.Add(Id,ContractId);
            bIncident = Profile.bSafetyPenalty;
            bSubmitted = false;
            if (Id==DistillerFeed) { bDistilling = false; CollectedMl = 0; }
            AnalysisVessel = Id;
            ActiveContract = ContractId;
            ContractVessel = Id;
            return true;
        }
#endif
    return false;
}

bool ULabSimSubsystem::Assay(double& G,double& Goal,double& M,double& Target,double& Impurities) const
{
#if LAB_NATIVE
    return Mode == ELabMode::Synthesis && !chemsim_contract_assay(Vessels.FindRef(ContractVessel),0,
        TCHAR_TO_UTF8(*ActiveContract),&G,&Goal,&M,&Target,&Impurities);
#else
    return false;
#endif
}

bool ULabSimSubsystem::Preview(double& Score,double& Purity) const
{
#if LAB_NATIVE
    char Feedback[4096]{};
    if (Mode == ELabMode::Synthesis && !ActiveContract.IsEmpty())
        if (auto* S = Vessels.FindRef(ContractVessel))
            return !chemsim_contract_evaluate_details(S,0,TCHAR_TO_UTF8(*ActiveContract),nullptr,
                &Score,Feedback,sizeof Feedback,&Purity);
#endif
    return false;
}

bool ULabSimSubsystem::Filter(int32 Source,int32 Destination,double Ml,bool Pipette)
{
#if LAB_NATIVE
    auto* From=Vessels.FindRef(Source);
    auto* To=Vessels.FindRef(Destination);
    const bool Success=Pipette ? chemsim_pipette_transfer_ml(From,0,To,0,Ml)==0 :
                                  chemsim_filter_ml(From,0,To,0,Ml)!=0;
    if (!Success) return false;
    if (IsUnidentified(Source)) UnidentifiedSamples.Add(Destination,UnidentifiedSamples.FindRef(Source));
    return true;
#else
    return false;
#endif
}

bool ULabSimSubsystem::AddMilled(int32 Id,const FString& Reagent,double Grams)
{
#if LAB_NATIVE
    return (Mode==ELabMode::ChaosSandbox || Profile.bMortar) &&
        chemsim_vessel_add_milled_sample(Vessels.FindRef(Id),0,TCHAR_TO_UTF8(*Reagent),Grams)!=0;
#else
    return false;
#endif
}

bool ULabSimSubsystem::RecoverWater(double Ml)
{
#if LAB_NATIVE
    if (Mode!=ELabMode::ChaosSandbox && !Profile.bDistiller) return false;
    if (DistillerFeed==INDEX_NONE || DistillerReceiver==INDEX_NONE || !ProtectedAction()) return false;
    const bool Success=chemsim_distill_water_ml(Vessels.FindRef(DistillerFeed),0,
        Vessels.FindRef(DistillerReceiver),0,Ml,&CollectedMl)!=0;
    if (Success && Ml>0) ConfirmLesson(10);
    return Success;
#else
    return false;
#endif
}

bool ULabSimSubsystem::Recover(int32 Source,int32 Destination)
{
#if LAB_NATIVE
    if (ResidueGrams > 0 || !ProtectedAction()) return false;
    if (DishId == INDEX_NONE) DishId = CreateVessel();
    if (!chemsim_filter_recover(Vessels.FindRef(Source),0,Vessels.FindRef(Destination),0,
        Vessels.FindRef(DishId),0,&ResidueGrams)) return false;
    const FString Unknown=UnidentifiedSamples.FindRef(Source);
    if (Source == ContractVessel)
    {
        ContractVessel=Unknown.IsEmpty() ? DishId : Destination;
        AnalysisVessel=ContractVessel;
    }
    ClearTracking(Source);
    ClearTracking(DishId);
    if (!Unknown.IsEmpty())
    {
        UnidentifiedSamples.Add(Destination,Unknown);
        UnidentifiedSamples.Add(DishId,Unknown);
    }
    Step(DishId,0,Residue);
    return true;
#else
    return false;
#endif
}

bool ULabSimSubsystem::Ignite(int32 Id)
{
#if LAB_NATIVE
    ChemVesselVisualSnapshot Snapshot{};
    auto* S = Vessels.FindRef(Id);
    if (!S || !chemsim_vessel_get_visual_snapshot(S,0,&Snapshot) ||
        !(Snapshot.hazard_flags & CHEM_FLAMMABLE)) return false;
    Reset(Id);
    if (Profile.bClassroom) return true;
    KickSeconds=Profile.bReducedMotion ? 0.f : .22f;
    if (Mode != ELabMode::ChaosSandbox)
    {
        bIncident = Profile.bSafetyPenalty = true;
        Profile.SafeStreak = 0;
        Profile.Health = Profile.bHardcore ? 0 : (Profile.Health>75 ? Profile.Health-75 : 0);
        ChangeCredits(-80,TEXT("Blast"));
        SaveProfile();
    }
    return true;
#else
    return false;
#endif
}

bool ULabSimSubsystem::EvaluateContractOnVessel(int32 Id,FString ContractId,FString Guess,float& OutScore,FString& OutFeedback)
{
    OutScore = 0;
    OutFeedback.Empty();
#if LAB_NATIVE
    if (Mode == ELabMode::ChaosSandbox || Id != ContractVessel || ContractId != ActiveContract) return false;
    if (auto* S = Vessels.FindRef(Id))
    {
        double Score = 0;
        char Feedback[4096]{};
        double Purity = 0;
        const int32 Error = Mode == ELabMode::Forensic
            ? chemsim_contract_evaluate(S,0,TCHAR_TO_UTF8(*ContractId),TCHAR_TO_UTF8(*Guess),&Score,Feedback,sizeof(Feedback)-1)
            : chemsim_contract_evaluate_details(S,0,TCHAR_TO_UTF8(*ContractId),TCHAR_TO_UTF8(*Guess),&Score,Feedback,sizeof(Feedback)-1,&Purity);
        if (Error != 0)
            return false;
        OutFeedback = UTF8_TO_TCHAR(Feedback);
        OutScore = float(Score);
        if (bSubmitted) return true;
        ChemContractGrade Grade{};
        if (chemsim_contract_grade(S,0,TCHAR_TO_UTF8(*ContractId),TCHAR_TO_UTF8(*Guess),bIncident,&Grade)) return false;
        return CommitGrade(ContractId,Grade);
    }
#endif
    return false;
}

int32 ULabSimSubsystem::ReactionGroups(const FString& Equation)
{
#if LAB_NATIVE
    return int32(chemsim_equation_groups(TCHAR_TO_UTF8(*Equation)));
#else
    return 0;
#endif
}
