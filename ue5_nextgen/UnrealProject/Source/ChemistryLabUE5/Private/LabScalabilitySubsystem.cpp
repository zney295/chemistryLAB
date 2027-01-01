#include "LabScalabilitySubsystem.h"
#include "RHI.h"
#include "DynamicRHI.h"
#include "Scalability.h"
#include "HAL/IConsoleManager.h"

template<typename T>
static void LabSetCVar(const TCHAR* Name, T Value)
{
    if (auto* Var = IConsoleManager::Get().FindConsoleVariable(Name))
        Var->Set(Value, ECVF_SetByGameOverride);
}

void ULabScalabilitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!GDynamicRHI || IsRunningCommandlet()) return;
    FTextureMemoryStats Stats{};
    GDynamicRHI->RHIGetTextureMemoryStats(Stats);
    const FString GPU = GRHIAdapterName;
    // Prefer the RHI's UMA flag. Names cover drivers that report shared memory
    // as dedicated VRAM. Keep discrete Arc A/B and Pro cards on the VRAM path.
    const bool MobileArc = GPU.Contains(TEXT("Intel")) && GPU.Contains(TEXT("Arc")) &&
        !GPU.Contains(TEXT("Arc A")) && !GPU.Contains(TEXT("Arc B")) &&
        !GPU.Contains(TEXT("Arc(TM) A")) && !GPU.Contains(TEXT("Arc(TM) B")) && !GPU.Contains(TEXT("Pro"));
    const bool EntryLevel = GRHIDeviceIsIntegrated || MobileArc ||
        GPU.Contains(TEXT("Adreno")) || GPU.Contains(TEXT("GeForce MX")) ||
        GPU.Contains(TEXT("UHD")) || GPU.Contains(TEXT("Iris")) ||
        (GPU.Contains(TEXT("Radeon")) && !GPU.Contains(TEXT("RX")) && !GPU.Contains(TEXT("Pro")));
    const double GB = Stats.DedicatedVideoMemory / 1073741824.0;
    using T = ELabGraphicsTier;
    T Tier = EntryLevel || GB < 4 ? T::PotatoDX11_iGPU :
        GB < 6 ? T::Balanced_BakedSSR : GB < 10 ? T::High_Lumen : T::Ultra_SubstrateNiagara;
    if (FParse::Param(FCommandLine::Get(),TEXT("LabUltra"))) Tier = T::Ultra_SubstrateNiagara;
    if (FParse::Param(FCommandLine::Get(),TEXT("LabPotato"))) Tier = T::PotatoDX11_iGPU;
    ApplyTier(Tier);
}

void ULabScalabilitySubsystem::ApplyTier(ELabGraphicsTier Tier)
{
    const bool DX11 = GDynamicRHI && FString(GDynamicRHI->GetName()).Contains(TEXT("D3D11"));
    int32 Level = FMath::Clamp(int32(Tier),0,3);
    bRestartForRHI = (DX11 && Level >= 2) || (!DX11 && Level == 0);
    if (DX11 || GMaxRHIFeatureLevel < ERHIFeatureLevel::SM6) Level = FMath::Min(Level,1);
    ActiveTier = ELabGraphicsTier(Level);
    Scalability::FQualityLevels Quality;
    Quality.SetFromSingleQualityLevel(Level);
    Scalability::SetQualityLevels(Quality);
    LabSetCVar(TEXT("r.DynamicGlobalIlluminationMethod"),Level >= 2 ? 1 : 0);
    LabSetCVar(TEXT("r.ReflectionMethod"),Level >= 2 ? 1 : 2);
    LabSetCVar(TEXT("r.Shadow.Virtual.Enable"),Level >= 2 ? 1 : 0);
    const bool AVB=Level>=2 && FParse::Param(FCommandLine::Get(),TEXT("LabAVB"));
    LabSetCVar(TEXT("r.OIT.Method"),AVB ? 1 : 0);
    LabSetCVar(TEXT("r.AVBOIT.NonNanite"),int32(AVB));
    LabSetCVar(TEXT("r.AVBOIT.RGB"),1);
    if (AVB)
        for (const TCHAR* Key : {TEXT("r.OIT.Method"),TEXT("r.AVBOIT.Support"),TEXT("r.AVBOIT.NonNanite"),TEXT("r.AVBOIT.RGB")})
            if (auto* Var=IConsoleManager::Get().FindConsoleVariable(Key))
                UE_LOG(LogTemp,Display,TEXT("Optics59 %s=%d"),Key,Var->GetInt());
    // TAAU leaves room for Lumen at the High 85% scale.
    const bool High = Level == int32(ELabGraphicsTier::High_Lumen);
    LabSetCVar(TEXT("r.AntiAliasingMethod"),High ? 2 : 4);
    // Release overrides when changing tiers, including a live return to Ultra.
    auto HighOnly = [High](const TCHAR* Name, auto Value)
    {
        if (auto* Var = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            if (High) Var->Set(Value, ECVF_SetByGameOverride);
            else Var->Unset(ECVF_SetByGameOverride);
        }
    };
    // The lab kit uses conventional FBX meshes. Avoid Nanite work on High.
    HighOnly(TEXT("r.Nanite"),0);
    HighOnly(TEXT("r.Lumen.ScreenProbeGather.ScreenTraces.HZBTraversal"),0);
    HighOnly(TEXT("r.Lumen.ScreenProbeGather.RadianceCache.NumClipmaps"),3);
    HighOnly(TEXT("r.Lumen.ScreenProbeGather.Temporal.MaxFramesAccumulated"),16);
    HighOnly(TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO.HorizonSearch"),0);
    HighOnly(TEXT("r.TemporalAA.Upsampling"),1);
    HighOnly(TEXT("r.Tonemapper.Sharpen"),.42f);
    HighOnly(TEXT("r.Lumen.Reflections.MaxRoughnessToTrace"),.24f);
    HighOnly(TEXT("r.Lumen.ScreenProbeGather.IntegrateDownsampleFactor"),2);
    HighOnly(TEXT("r.Lumen.ScreenProbeGather.SpatialFilterNumPasses"),1);
    HighOnly(TEXT("r.Lumen.ScreenProbeGather.RadianceCache.GridResolution"),32);
    HighOnly(TEXT("r.Shadow.Virtual.OnePassProjection.MaxLightsPerPixel"),8);
    // Refine shallow shelf shadows without exceeding the non-Nanite marking queue
    // at the workbench. Both clipmaps must agree as the solar light rotates.
    HighOnly(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"),-.65f);
    HighOnly(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectionalMoving"),-.65f);
    LabSetCVar(TEXT("r.DynamicRes.OperationMode"),0);
    LabSetCVar(TEXT("r.ScreenPercentage.Default"),0);
    SetResolutionPercent(DefaultScale(Level));
}

void ULabScalabilitySubsystem::SetResolutionPercent(float Percent)
{
    ResolutionPercent = FMath::Clamp(Percent,50.f,100.f);
    LabSetCVar(TEXT("r.ScreenPercentage"), ResolutionPercent);
}
