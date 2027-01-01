#include "LabLiquidOpticalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "Engine/World.h"
#if WITH_EDITOR
#include "NiagaraSystem.h"
#include "Materials/MaterialExpressionSubstrate.h"

void ULabLiquidOpticalComponent::WireOpticalBSDF(UMaterialExpression* Root, UMaterialExpression* Transmission,
    UMaterialExpression* Radiance, UMaterialExpression* Roughness, UMaterialExpression* Reflectance)
{
    if (auto* Slab=Cast<UMaterialExpressionSubstrateSlabBSDF>(Root))
    {
        Slab->SubSurfaceType=MSS_SimpleVolume;
        Slab->DiffuseAlbedo.Connect(0,Radiance);
        Slab->F0.Connect(0,Reflectance);
        Slab->SSSMFP.Connect(0,Transmission);
        Slab->Roughness.Connect(0,Roughness);
    }
    else if (auto* Unlit=Cast<UMaterialExpressionSubstrateUnlitBSDF>(Root))
    {
        Unlit->TransmittanceColor.Connect(0,Transmission);
        Unlit->EmissiveColor.Connect(0,Radiance);
    }
}
#include "NiagaraSpriteRendererProperties.h"

// Called by the asset builder. Export the actual registered float type so the
// Python importer never depends on a particular Niagara type registry order.
FString ULabLiquidOpticalComponent::BindParticles(UNiagaraSystem* System, UNiagaraSpriteRendererProperties* Renderer,
                                                const TArray<FString>& Scalars, const TArray<FString>& Colors)
{
    System->Modify();
    Renderer->Modify();
    auto& Store = System->GetExposedParameters();
    auto& Params = Renderer->MaterialParameters.AttributeBindings;
    Params.Reset();
    auto Bind = [&](const FString& Key, const FNiagaraTypeDefinition& Type)
    {
        FNiagaraVariable Var(Type,FName(*(TEXT("User.")+Key)));
        Store.AddParameter(Var);
        auto& Param = Params.AddDefaulted_GetRef();
        Param.MaterialParameterName = FName(*Key);
        Param.NiagaraVariable = Var;
        Param.ResolvedNiagaraVariable = Var;
    };
    for (const auto& Key : Scalars) Bind(Key,FNiagaraTypeDefinition::GetFloatDef());
    for (const auto& Key : Colors) Bind(Key,FNiagaraTypeDefinition::GetColorDef());
    Store.AddParameter(FNiagaraVariable(FNiagaraTypeDefinition::GetBoolDef(),TEXT("User.FastPath")));
    FNiagaraVariable Rate(FNiagaraTypeDefinition::GetFloatDef(),TEXT("User.EmissionHz"));
    Store.AddParameter(Rate);
    Renderer->PostEditChange();
    FString Text;
    FNiagaraVariableBase::StaticStruct()->ExportText(Text,&Rate,nullptr,nullptr,PPF_None,nullptr);
    return Text;
}
#endif

// Integral of the square of a linearly varying radius. No scale dependence.
float ULabLiquidOpticalComponent::HeightFraction(float Volume,float Ratio,bool Sphere)
{
    const float F=FMath::Clamp(Volume,0.f,1.f);
    if (F==0 || F==1 || (!Sphere && FMath::IsNearlyEqual(Ratio,1.f))) return F;
    if (!Sphere)
        return (1-FMath::Pow(1-F*(1-Ratio*Ratio*Ratio),1.f/3.f))/(1-Ratio);
    float Low=0,High=1;
    for (int32 I=0;I<18;++I)
    {
        float H=(Low+High)*.5f;
        if (H*H*(3-2*H)<F) Low=H; else High=H;
    }
    return (Low+High)*.5f;
}

void ULabLiquidOpticalComponent::SetGeometry(const FBox& Bounds,const FLabVisual& V,const FVector& Up)
{
    if (!Liquid) return;
    const FVector C=Bounds.GetCenter();
    const float H=Bounds.GetSize().Z, R=Bounds.GetExtent().Y;
    const float Aq=PhaseFraction*H, Org=(SurfaceFraction-PhaseFraction)*H;
    // Coefficients are optical depths per cm. Measure distance in world cm.
    const float RefCm=1.f;
    Liquid->SetVectorParameterValue(TEXT("AxisBase"),FLinearColor(C.X,C.Y,Bounds.Min.Z));
    Liquid->SetVectorParameterValue(TEXT("ProfileCm"),FLinearColor(H,R,R*RadiusRatio));
    Liquid->SetVectorParameterValue(TEXT("PlaneUp"),FLinearColor(Up.X,Up.Y,Up.Z));
    Liquid->SetVectorParameterValue(TEXT("CylAxis"),FLinearColor(0.f,0.f,1.f));
    Liquid->SetVectorParameterValue(TEXT("LevelOverride"),FLinearColor(0.f,0.f,0.f));
    Liquid->SetScalarParameterValue(TEXT("RefCm"),RefCm);
    Liquid->SetScalarParameterValue(TEXT("PhaseFraction"),PhaseFraction);
    auto Through=[&](float A,float B)
    {
        return FMath::Exp(-(A*Aq+B*Org)/RefCm)*FMath::Pow(FMath::Max(.00001f,1.f-float(V.Turbidity)),Aq/RefCm);
    };
    const auto A=V.AbsorbanceRGB,B=V.OrganicAbsorbanceRGB;
    TransmissionRGB=FLinearColor(Through(A.R,B.R),Through(A.G,B.G),Through(A.B,B.B));
}

void ULabLiquidOpticalComponent::SetTiltedGeometry(const FVector& LocalBase, float HeightCm, float RadiusCm,
    const FVector& Axis, const FVector& Up, float SurfaceCm, float PhaseCm, const FLabVisual& V)
{
    if (!Liquid) return;
    const float Aq=PhaseFraction*HeightCm, Org=(SurfaceFraction-PhaseFraction)*HeightCm;
    const float RefCm=1.f;
    const FVector UnitAxis=Axis.GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
    Liquid->SetVectorParameterValue(TEXT("AxisBase"),FLinearColor(LocalBase.X,LocalBase.Y,LocalBase.Z));
    Liquid->SetVectorParameterValue(TEXT("ProfileCm"),FLinearColor(HeightCm,RadiusCm,RadiusCm*RadiusRatio));
    Liquid->SetVectorParameterValue(TEXT("PlaneUp"),FLinearColor(Up.X,Up.Y,Up.Z));
    Liquid->SetVectorParameterValue(TEXT("CylAxis"),FLinearColor(UnitAxis.X,UnitAxis.Y,UnitAxis.Z));
    Liquid->SetVectorParameterValue(TEXT("LevelOverride"),FLinearColor(SurfaceCm,PhaseCm,1.f));
    Liquid->SetScalarParameterValue(TEXT("RefCm"),RefCm);
    Liquid->SetScalarParameterValue(TEXT("PhaseFraction"),PhaseFraction);
    auto Through=[&](float A,float B)
    {
        return FMath::Exp(-(A*Aq+B*Org)/RefCm)*FMath::Pow(FMath::Max(.00001f,1.f-float(V.Turbidity)),Aq/RefCm);
    };
    const auto A=V.AbsorbanceRGB,B=V.OrganicAbsorbanceRGB;
    TransmissionRGB=FLinearColor(Through(A.R,B.R),Through(A.G,B.G),Through(A.B,B.B));
}

void ULabLiquidOpticalComponent::SetDiffusion(const FLinearColor& Tint, float Strength, float StirSwirl)
{
    if (!Liquid) return;
    Liquid->SetVectorParameterValue(TEXT("DiffusionRGB"), Tint);
    Liquid->SetScalarParameterValue(TEXT("DiffusionStrength"), FMath::Clamp(Strength, 0.f, 1.f));
    Liquid->SetScalarParameterValue(TEXT("StirSwirl"), FMath::Clamp(StirSwirl, 0.f, 1.f));
}

void ULabLiquidOpticalComponent::Push(const FLabVisual& V, UNiagaraComponent* Plume, bool Fast, double CapacityMl, bool RoundFlask)
{
    if (PlumeMat)
    {
        PlumeMat->SetVectorParameterValue(TEXT("GasPlumeRGB"), V.GasPlumeRGB);
        PlumeMat->SetScalarParameterValue(TEXT("GasPlumeOpacity"), float(V.GasPlumeOpacity));
    }
    if (GlassMat)
    {
        GlassMat->SetScalarParameterValue(TEXT("FastPath"), Fast);
        GlassMat->SetScalarParameterValue(TEXT("SilverMirrorCoverage"), V.SilverMirrorCoverage);
    }
    if (PrecipitateMat)
    {
        PrecipitateMat->SetVectorParameterValue(TEXT("PrecipitateRGB"), V.PrecipitateRGB);
        PrecipitateMat->SetScalarParameterValue(TEXT("PrecipitateMorphology"), float(V.PrecipitateMorphology) / 4.f);
    }
    if (Liquid)
    {
        Liquid->SetScalarParameterValue(TEXT("FastPath"), Fast);
        float Fill = float(V.LiquidVolumeLitres * 1000 / FMath::Max(1.0,CapacityMl));
        Fill=FMath::Clamp(Fill,0.f,1.f);
        SurfaceFraction=HeightFraction(Fill,RadiusRatio,RoundFlask);
        PhaseFraction=HeightFraction(Fill*(1.f-float(V.OrganicLayerFraction)),RadiusRatio,RoundFlask);
        Liquid->SetScalarParameterValue(TEXT("FillFraction"), SurfaceFraction);
        Liquid->SetScalarParameterValue(TEXT("TimeSec"), GetWorld()->GetTimeSeconds());
        Liquid->SetScalarParameterValue(TEXT("LiquidVolumeLitres"), float(V.LiquidVolumeLitres));
        Liquid->SetScalarParameterValue(TEXT("SolidVolumeLitres"), float(V.SolidVolumeLitres));
        Liquid->SetScalarParameterValue(TEXT("TemperatureC"), float(V.TemperatureC));
        Liquid->SetScalarParameterValue(TEXT("Ph"), float(V.Ph));
        Liquid->SetScalarParameterValue(TEXT("IonicStrengthMolar"), float(V.IonicStrengthMolar));
        Liquid->SetVectorParameterValue(TEXT("AbsorbanceRGB"), V.AbsorbanceRGB);
        Liquid->SetVectorParameterValue(TEXT("ScatterTintRGB"), V.ScatterTintRGB);
        Liquid->SetScalarParameterValue(TEXT("Turbidity"), float(V.Turbidity));
        Liquid->SetScalarParameterValue(TEXT("ViscosityCp"), float(V.ViscosityCp));
        Liquid->SetScalarParameterValue(TEXT("RefractiveIndex"), float(V.RefractiveIndex));
        Liquid->SetScalarParameterValue(TEXT("OrganicLayerFraction"), float(V.OrganicLayerFraction));
        Liquid->SetVectorParameterValue(TEXT("OrganicAbsorbanceRGB"), V.OrganicAbsorbanceRGB);
        Liquid->SetScalarParameterValue(TEXT("PrecipitateHeight"), float(V.PrecipitateHeightM));
        Liquid->SetVectorParameterValue(TEXT("PrecipitateRGB"), V.PrecipitateRGB);
        Liquid->SetScalarParameterValue(TEXT("PrecipitateMorphology"), float(V.PrecipitateMorphology) / 4.f);
        Liquid->SetScalarParameterValue(TEXT("MetalCoatingCoverage"), float(V.MetalCoatingCoverage));
        Liquid->SetVectorParameterValue(TEXT("MetalCoatingRGB"), V.MetalCoatingRGB);
        Liquid->SetScalarParameterValue(TEXT("SilverMirrorCoverage"), float(V.SilverMirrorCoverage));
        Liquid->SetScalarParameterValue(TEXT("BubbleRateHz"), float(V.BubbleRateHz));
        Liquid->SetVectorParameterValue(TEXT("GasPlumeRGB"), V.GasPlumeRGB);
        Liquid->SetScalarParameterValue(TEXT("GasPlumeOpacity"), float(V.GasPlumeOpacity));
        Liquid->SetScalarParameterValue(TEXT("HazardFlags"), float(V.HazardFlags));
    }
    if (Plume)
    {
        Plume->SetVariableLinearColor(TEXT("User.GasPlumeRGB"), V.GasPlumeRGB);
        Plume->SetVariableFloat(TEXT("User.GasPlumeOpacity"), V.GasPlumeOpacity);
        Plume->SetVariableFloat(TEXT("User.BubbleRateHz"), V.BubbleRateHz);
        Plume->SetVariableFloat(TEXT("User.TemperatureC"), float(V.TemperatureC));
        Plume->SetVariableBool(TEXT("User.FastPath"), Fast);
    }
}
