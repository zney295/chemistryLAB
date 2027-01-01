#include "LabVesselActor.h"
#include "LabGameFeel.h"
#include "LabChemistCharacter.h"
#include "LabAudio.h"
#include "LabDirectToolActor.h"
#include "LabStationActor.h"
#include "LabLiquidOpticalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"

void ALabVesselActor::RestoreGlass()
{
    InvalidatePresentation();
    if (MountedFunnel.IsValid()) MountedFunnel->ResetTool();
    if (MountedStopper.IsValid()) MountedStopper->ResetTool();
    if (TubeClamp.IsValid()) TubeClamp->ReturnTube();
    FallRemaining=LastPrecipitateHeightM=0;
    if (PrecipitateFall->IsActive()) PrecipitateFall->DeactivateImmediate();
    bMechanicalBreak=bBroken=bTop=false;
    IncidentAlarmSeconds=0;
    Glass->SetVisibility(true,false);
    for (auto* Part : {Silver.Get(),PhaseLine.Get(),Fragments.Get(),MetalBead.Get(),WaterLine.Get(),SurfaceFlame.Get(),Fluid.Get(),
                       Precipitate.Get(),PlumeMesh.Get()}) Part->SetVisibility(false);
    SurfaceAge=SurfaceRadius=BubbleRadius=SparkTime=ResidualTime=0.f;
    FoamLife=FoamPower=RippleStrength=DiffusionStrength=StirSwirl=0.f;
    LastAlkaliFlash=0;
    SloshPos=SloshVel=FVector2D::ZeroVector;
    Slip=FVector::ZeroVector;
    if (Optics) Optics->SetDiffusion(FLinearColor::White,0.f,0.f);
    if (Bubbles->IsActive()) Bubbles->DeactivateImmediate();
    if (Plume->IsActive()) Plume->DeactivateImmediate();
    Glow->SetIntensity(0);
    for (auto* Source : {Fizz.Get(),Boil.Get(),Alarm.Get()}) LabAudio::Loop(Source,0);
    Visual={};
}

void ALabVesselActor::BreakGlass()
{
    StopEquipment();
    RestoreGlass();
    bBroken=true;
    Glass->SetVisibility(false,false);
    Fragments->SetVisibility(true);
    LabAudio::Play(this,TEXT("/Game/Audio/SFX_GlassBreak.SFX_GlassBreak"));
    IncidentAlarmSeconds=2.f;
    Sim->GlassIncident();
    if (auto* User=Cast<ALabChemistCharacter>(UGameplayStatics::GetPlayerPawn(this,0)))
        User->TriggerFeelEvent(uint8(ELabFeelTier::Large),true);
    Sim->Reset(VesselId);
    HazardChanged(0);
}

void ALabVesselActor::NotifyPourImpact(FLinearColor Tint,float Strength,bool bSolid)
{
    if (bBroken) return;
    const float Power=FMath::Clamp(Strength,.15f,1.f);
    RippleStrength=FMath::Max(RippleStrength,Power);
    if (!bSolid)
    {
        FoamLife=.35f;
        FoamPower=Power;
    }
    const bool bColored=!Tint.Equals(FLinearColor::White,.08f);
    if (bColored)
    {
        DiffusionTint=Tint;
        DiffusionStrength=FMath::Max(DiffusionStrength,FMath::Clamp(Power*.85f,.25f,.9f));
    }
    const double T=GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
    const float Kick=(bSolid ? .24f : .18f)*Power;
    SloshVel+=FVector2D(FMath::Cos(T*7.3)*Kick,FMath::Sin(T*5.9)*Kick);
}

void ALabVesselActor::UpdatePrecipitateFall(float Dt,bool bFast,float FillHeightCm)
{
    const float Height=Visual.PrecipitateHeightM;
    const bool Agitated=ManualStirTime>0 || (IsValid(Hotplate) && Hotplate->IsStirring()) ||
        SloshVel.SizeSquared()>.01;
    if (Height<=0 || FillHeightCm<=0) FallRemaining=0;
    else if (Height>LastPrecipitateHeightM || Agitated) FallRemaining=1.8f;
    else FallRemaining=FMath::Max(0.f,FallRemaining-Dt);
    LastPrecipitateHeightM=Height;
    if (FallRemaining<=0 || !PrecipitateFall->GetAsset())
    {
        if (PrecipitateFall->IsActive()) PrecipitateFall->DeactivateImmediate();
        return;
    }
    // The emitter's origin is the floor of the liquid. Finish spawning early
    // so the last flakes can settle before the system is retired.
    const float Fade=FMath::SmoothStep(.65f,1.8f,FallRemaining);
    const bool Quiet=Sim->Profile.bReducedMotion;
    PrecipitateFall->SetWorldLocation(SurfaceCenter-FVector(0,0,FillHeightCm));
    PrecipitateFall->SetVariableLinearColor(TEXT("User.PrecipitateRGB"),Visual.PrecipitateRGB);
    PrecipitateFall->SetVariableFloat(TEXT("User.Morphology"),Visual.PrecipitateMorphology/4.f);
    PrecipitateFall->SetVariableFloat(TEXT("User.FillHeightCm"),FillHeightCm);
    PrecipitateFall->SetVariableFloat(TEXT("User.RadiusCm"),SurfaceRadius*.85f);
    PrecipitateFall->SetVariableFloat(TEXT("User.Motion"),Quiet ? 0.f : 1.f);
    PrecipitateFall->SetVariableBool(TEXT("User.FastPath"),bFast);
    PrecipitateFall->SetVariableFloat(TEXT("User.EmissionHz"),Fade*(Quiet ? 10.f : bFast ? 42.f : 115.f));
    if (Fade>0 && !PrecipitateFall->IsActive()) PrecipitateFall->Activate(true);
}

void ALabVesselActor::UpdateSurface(float Dt,bool bFast)
{
    FoamLife=FMath::Max(0.f,FoamLife-Dt);
    const bool Wet=Fluid->IsVisible() && Fluid->GetStaticMesh();
    const bool Quiet=Sim->Profile.bReducedMotion || Sim->Profile.bClassroom;
    const bool Top=Wet && Visual.bSurfaceBubbles;
    const bool Burning=Top && (Visual.SodiumMol>0 || Visual.PotassiumMol>0) && Visual.HydrogenRate>0;
    WaterLine->SetVisibility(Wet);
    PhaseLine->SetVisibility(Wet && Optics->PhaseFraction>0 && Visual.OrganicLayerFraction>.0001);
    MetalBead->SetVisibility(Burning);
    SurfaceFlame->SetVisibility(Burning);
    if (!Wet || Top!=bTop)
    {
        if (Bubbles->IsActive()) Bubbles->DeactivateImmediate();
        bTop=Top;
        SparkTime=SurfaceAge=BubbleRadius=ResidualTime=0;
        Slip=FVector::ZeroVector;
        if (!Wet) { FoamLife=0; UpdatePrecipitateFall(Dt,bFast,0); return; }
    }
    // Use the exact clip height of the selected liquid shader, in world cm.
    const FBox Box=Fluid->GetStaticMesh()->GetBoundingBox().TransformBy(Fluid->GetComponentTransform());
    float H=Box.GetSize().Z*Optics->SurfaceFraction;
    SurfaceCenter=FVector(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z+H);
    float MaxR=FMath::Min(Box.GetExtent().X,Box.GetExtent().Y);
    const FVector Axis=Fluid->GetUpVector();
    const bool Tilted=TubeClamp.IsValid() && Axis.Z>.25 && Axis.Z<.9999;
    if (Tilted)
    {
        // A horizontal section through an inclined cylinder is an ellipse.
        // Use the tube's axis, not its inflated world AABB, for the meniscus.
        const FBox Local=Fluid->GetStaticMesh()->GetBoundingBox();
        FVector Point=Local.GetCenter();
        Point.Z=Local.Min.Z+Local.GetSize().Z*Optics->SurfaceFraction;
        SurfaceCenter=Fluid->GetComponentTransform().TransformPosition(Point);
        MaxR=Local.GetExtent().Y*FMath::Abs(Fluid->GetComponentScale().Y);
        H=SurfaceCenter.Z-Box.Min.Z;
    }
    auto RadiusAt=[&](float Fraction)
    {
        const bool Sphere=Distiller && Distiller->Boiler==this;
        const float Ratio=Sphere ? FMath::Sqrt(FMath::Max(0.f,4.f*Fraction*(1-Fraction))) :
            FMath::Lerp(1.f,Optics->RadiusRatio,Fraction);
        return FMath::Max(.08f,MaxR*Ratio);
    };
    SurfaceRadius=RadiusAt(Optics->SurfaceFraction);
    UpdatePrecipitateFall(Dt,bFast,H);
    const float Step=FMath::Clamp(Dt,1e-4f,.05f);
    const bool bStirring=(ManualStirTime>0) || (IsValid(Hotplate) && Hotplate->IsStirring());
    const float SwirlGoal=(!Quiet && bStirring) ? 1.f : 0.f;
    StirSwirl=Quiet ? 0.f : FMath::FInterpTo(StirSwirl,SwirlGoal,Step,bStirring ? 5.5f : 2.2f);
    RippleStrength=FMath::Max(0.f,RippleStrength-Dt*.85f);
    DiffusionStrength=FMath::Max(0.f,DiffusionStrength-Dt*(bStirring ? 1.45f : .55f));
    if (Quiet)
    {
        SloshPos=SloshVel=FVector2D::ZeroVector;
        // The volumetric plume has its own clock, independent of WaterLine.
        // Suppress only transient impact effects, preserving core absorbance.
        RippleStrength=FoamLife=DiffusionStrength=0.f;
    }
    else if (Top)
    {
        const float Decay=FMath::Exp(-8.f*Step);
        SloshPos*=Decay;
        SloshVel*=Decay;
        if (SloshPos.SizeSquared()<1e-6) SloshPos=SloshVel=FVector2D::ZeroVector;
    }
    else
    {
        const double Clock=GetWorld()->GetTimeSeconds();
        const float Agitate=bStirring ? .65f : FMath::Clamp(float(Visual.BubbleRateHz)/40.f,0.f,.35f);
        FVector2D Drive=FVector2D::ZeroVector;
        if (Agitate>.01f)
            Drive=FVector2D(FMath::Sin(Clock*6.5),FMath::Cos(Clock*5.7))*Agitate*.45f;
        constexpr float Omega=10.5f;
        constexpr float Damping=2.f*.22f*Omega;
        const FVector2D Force=Drive*20.f-(Omega*Omega)*SloshPos-Damping*SloshVel;
        SloshVel+=Force*Step;
        SloshPos+=SloshVel*Step;
        const float MaxSlope=FMath::Min(.055f,H*.24f/FMath::Max(.5f,SurfaceRadius));
        if (SloshPos.Size()>MaxSlope)
        {
            SloshPos=SloshPos.GetSafeNormal()*MaxSlope;
            SloshVel*=.5;
        }
    }
    const FVector Up=FVector(SloshPos.X,SloshPos.Y,1.f).GetSafeNormal();
    FVector PhaseWorldPos=FVector(SurfaceCenter.X,SurfaceCenter.Y,Box.Min.Z+Optics->PhaseFraction*Box.GetSize().Z);
    if (Tilted)
    {
        // Intersect in the tilted tube's exact orthonormal cylinder frame and conserve
        // true liquid and lower-phase volume across any clamp inclination angle.
        const FBox Local=Fluid->GetStaticMesh()->GetBoundingBox();
        const FVector Scale=Fluid->GetComponentScale().GetAbs();
        const FVector BaseLocal(Local.GetCenter().X,Local.GetCenter().Y,Local.Min.Z);
        const FVector LocalBase=Fluid->GetComponentTransform().TransformPosition(BaseLocal);
        const float TrueHeight=float(Local.GetSize().Z*Scale.Z);
        const float TrueRadius=float(Local.GetExtent().Y*Scale.Y*1.01f);
        const FVector UnitAxis=Axis.GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
        const FVector Ref=FMath::Abs(UnitAxis.Y)>.9f ? FVector::ForwardVector : FVector::RightVector;
        const FVector E1=FVector::CrossProduct(Ref,UnitAxis).GetSafeNormal();
        const FVector E2=FVector::CrossProduct(UnitAxis,E1);
        const FVector UpCyl(FVector::DotProduct(Up,E1),FVector::DotProduct(Up,E2),FVector::DotProduct(Up,UnitAxis));
        const float FillVol=FMath::Clamp(float(Visual.LiquidVolumeLitres*1000./FMath::Max(1.,CapacityMl)),0.f,1.f);
        const float AqVol=FillVol*(1.f-FMath::Clamp(float(Visual.OrganicLayerFraction),0.f,1.f));
        const float SurfCm=LabVolumePhysics::SolveTiltedPlaneCm(TrueHeight,TrueRadius,TrueRadius*Optics->RadiusRatio,
            float(UpCyl.X),float(UpCyl.Y),float(UpCyl.Z),FillVol);
        const float PhaseCm=LabVolumePhysics::SolveTiltedPlaneCm(TrueHeight,TrueRadius,TrueRadius*Optics->RadiusRatio,
            float(UpCyl.X),float(UpCyl.Y),float(UpCyl.Z),AqVol);
        const float UzSafe=FMath::Max(.18f,float(UpCyl.Z));
        SurfaceCenter=LocalBase+UnitAxis*FMath::Clamp(SurfCm/UzSafe,0.f,TrueHeight);
        PhaseWorldPos=LocalBase+UnitAxis*FMath::Clamp(PhaseCm/UzSafe,0.f,TrueHeight);
        Optics->SetTiltedGeometry(LocalBase,TrueHeight,TrueRadius,UnitAxis,Up,SurfCm,PhaseCm,Visual);
    }
    else if (SloshPos.SizeSquared()>1e-6)
    {
        const float HBox=Box.GetSize().Z;
        const float RBox=Box.GetExtent().Y;
        const FVector Base(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z);
        const float FillVol=FMath::Clamp(float(Visual.LiquidVolumeLitres*1000./FMath::Max(1.,CapacityMl)),0.f,1.f);
        const float AqVol=FillVol*(1.f-FMath::Clamp(float(Visual.OrganicLayerFraction),0.f,1.f));
        const float SurfCm=LabVolumePhysics::SolveTiltedPlaneCm(HBox,RBox,RBox*Optics->RadiusRatio,
            float(Up.X),float(Up.Y),float(Up.Z),FillVol);
        const float PhaseCm=LabVolumePhysics::SolveTiltedPlaneCm(HBox,RBox,RBox*Optics->RadiusRatio,
            float(Up.X),float(Up.Y),float(Up.Z),AqVol);
        Optics->SetTiltedGeometry(Base,HBox,RBox,FVector::UpVector,Up,SurfCm,PhaseCm,Visual);
    }
    else
    {
        Optics->SetGeometry(Box,Visual,Up);
    }
    Optics->SetDiffusion(DiffusionTint,DiffusionStrength,StirSwirl);
    const bool Curve=!bFast && CurvedCap;
    UStaticMesh* Cap=Curve ? CurvedCap.Get() : FlatCap.Get();
    if (WaterLine->GetStaticMesh()!=Cap) WaterLine->SetStaticMesh(Cap);
    const FQuat SurfaceRotation=Tilted ? FRotationMatrix::MakeFromZX(Up,Axis).ToQuat() :
        FRotationMatrix::MakeFromZ(Up).ToQuat();
    WaterLine->SetWorldLocationAndRotation(SurfaceCenter,SurfaceRotation);
    if (Cap)
    {
        const FBox Bounds=Cap->GetBoundingBox();
        const float S=SurfaceRadius/Bounds.GetExtent().Y;
        const float Rise=FMath::Min(.105f,SurfaceRadius*.035f);
        const float ZScale=Curve ? Rise/Bounds.GetSize().Z : .01f;
        WaterLine->SetWorldScale3D(FVector(Tilted ? S/Axis.Z : S,S,ZScale));
        WaterLine->SetWorldLocation(SurfaceCenter-Up*Bounds.Min.Z*ZScale);
    }
    if (WaterMat)
    {
        const float EffectiveRipple=Quiet ? 0.f : FMath::Max(RippleStrength, StirSwirl*.22f);
        WaterMat->SetVectorParameterValue(TEXT("Transmission"),Optics->TransmissionRGB);
        WaterMat->SetScalarParameterValue(TEXT("Curved"),Curve);
        WaterMat->SetScalarParameterValue(TEXT("RippleStrength"),EffectiveRipple);
        WaterMat->SetScalarParameterValue(TEXT("Foam"),Quiet ? 0.f : FMath::SmoothStep(0.f,.35f,FoamLife));
        WaterMat->SetScalarParameterValue(TEXT("FoamRadius"),FMath::Min(.59f,(.26f+.49f*FoamPower)/SurfaceRadius));
        WaterMat->SetScalarParameterValue(TEXT("Motion"),Quiet ? 0.f : 1.f);
        WaterMat->SetVectorParameterValue(TEXT("DiffusionRGB"),DiffusionTint);
        WaterMat->SetScalarParameterValue(TEXT("DiffusionStrength"),DiffusionStrength);
    }
    if (PhaseLine->IsVisible())
    {
        const float R=RadiusAt(Optics->PhaseFraction);
        PhaseLine->SetWorldLocationAndRotation(PhaseWorldPos,WaterLine->GetComponentQuat());
        PhaseLine->SetWorldScale3D(FVector(Tilted ? (.02f*R)/FMath::Max(.25f,Axis.Z) : .02f*R,.02f*R,.01f));
        if (PhaseMat)
        {
            const float OrgCm=FMath::Max(.1f,(Optics->SurfaceFraction-Optics->PhaseFraction)*Box.GetSize().Z);
            const auto B=Visual.OrganicAbsorbanceRGB;
            const FLinearColor OrgTrans(FMath::Exp(-B.R*OrgCm),FMath::Exp(-B.G*OrgCm),FMath::Exp(-B.B*OrgCm));
            PhaseMat->SetVectorParameterValue(TEXT("Transmission"),OrgTrans);
            PhaseMat->SetScalarParameterValue(TEXT("Curved"),0.f);
            PhaseMat->SetScalarParameterValue(TEXT("RippleStrength"),Quiet ? 0.f : FMath::Max(RippleStrength*.55f,StirSwirl*.16f));
            PhaseMat->SetScalarParameterValue(TEXT("Foam"),0.f);
            PhaseMat->SetScalarParameterValue(TEXT("Motion"),Quiet ? 0.f : 1.f);
            PhaseMat->SetScalarParameterValue(TEXT("DiffusionStrength"),0.f);
        }
    }
    FVector Origin=SurfaceCenter;
    if (Top)
    {
        if (Burning) { SurfaceAge+=Dt; ResidualTime=0; }
        else ResidualTime+=Dt;
        // Reserve room for the outermost sprite even at the narrowest section.
        const float Margin=FMath::Max(.02f,SurfaceRadius-(bNarrowNeck ? .91f : .34f));
        const float Orbit=Sim->Profile.bReducedMotion ? 0.f : FMath::Min(Margin*.44f,SurfaceRadius*.34f);
        if (Burning) Slip=Orbit*FVector(FMath::Cos(SurfaceAge*4.3f),FMath::Sin(SurfaceAge*4.3f)*.76f,0);
        Origin+=Slip.GetClampedToMaxSize(Orbit);
        BubbleRadius=FMath::Min(.85f,Margin-Orbit);
    }
    else
    {
        Origin.Z=Box.Min.Z;
        BubbleRadius=FMath::Min(1.2f,SurfaceRadius*.46f);
    }

    if (Burning)
    {
        const bool K=Visual.AlkaliFlash==2 || (Visual.AlkaliFlash==0 && Visual.PotassiumMol>Visual.SodiumMol);
        SparkColor=K ? FLinearColor(1.f,.066f,.74f) : FLinearColor(1.f,.32f,.012f);
        if (SurfaceAge<=Dt || (SparkTime<=0 && FMath::Sin(SurfaceAge*17.f)>.83f))
            SparkTime=.23f;
        // Molar volumes set the scale. Keep a small minimum while metal remains.
        const double Volume=Visual.SodiumMol*23.75+Visual.PotassiumMol*45.36;
        const float R=FMath::Min(.38f*SurfaceRadius,FMath::Clamp(float(FMath::Pow(Volume*(.75/PI),1./3.)),.105f,.52f));
        MetalBead->SetWorldLocation(Origin);
        MetalBead->SetWorldScale3D(FVector(.02f*R));
        const float Height=(Quiet ? 1.28f : 2.2f+.22f*FMath::Sin(15.f*SurfaceAge))*FMath::Clamp(3.2f*R,.43f,1.3f);
        const float Width=FMath::Min(3.5f*R,SurfaceRadius*.82f);
        SurfaceFlame->SetWorldScale3D(FVector(Width*.01f,Width*.01f,Height*.01f));
        const float Bottom=SurfaceFlame->GetStaticMesh() ? SurfaceFlame->GetStaticMesh()->GetBoundingBox().Min.Z : -50.f;
        SurfaceFlame->SetWorldLocation(Origin+FVector(0,0,R*.68f-Height*.01f*Bottom));
        if (FireMat)
        {
            FireMat->SetScalarParameterValue(TEXT("WidthCm"),Width);
            FireMat->SetVectorParameterValue(TEXT("FlameRGB"),SparkColor);
            FireMat->SetScalarParameterValue(TEXT("Motion"),Quiet ? 0.f : 1.f);
        }
    }
    else SparkTime=0;

    const float Fade=Top && !Burning ? FMath::Max(0.f,1.f-ResidualTime/.36f) : 1.f;
    const float Rate=FMath::Clamp(float(Visual.BubbleRateHz)*Fade,0.f,80.f);
    if ((Rate>.001f || Burning) && Bubbles->GetAsset())
    {
        Bubbles->SetWorldLocation(Origin);
        Bubbles->SetVariableFloat(TEXT("User.SurfaceMode"),Top ? 1.f : 0.f);
        Bubbles->SetVariableFloat(TEXT("User.FillHeightCm"),Top ? 0.f : H);
        Bubbles->SetVariableFloat(TEXT("User.RadiusCm"),BubbleRadius);
        Bubbles->SetVariableFloat(TEXT("User.BubbleRateHz"),Rate);
        Bubbles->SetVariableFloat(TEXT("User.SparkBurst"),(Quiet ? .12f : 1.f)*FMath::Clamp(SparkTime/.23f,0.f,1.f));
        Bubbles->SetVariableFloat(TEXT("User.Motion"),Quiet ? .18f : 1.f);
        Bubbles->SetVariableLinearColor(TEXT("User.SparkRGB"),SparkColor);
        Bubbles->SetVariableBool(TEXT("User.FastPath"),bFast);
        Bubbles->SetVariableFloat(TEXT("User.EmissionHz"),(bFast ? .43f : 1.f)*
            FMath::Clamp(Rate*2.f,Burning ? 72.f : 10.f,Quiet ? 72.f : 90.f));
        if (!Bubbles->IsActive()) Bubbles->Activate(true);
    }
    else if (Bubbles->IsActive()) Bubbles->DeactivateImmediate();
    SparkTime=FMath::Max(0.f,SparkTime-Dt);
}
