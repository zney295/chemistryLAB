#include "LabVesselActor.h"
#include "LabGameFeel.h"
#include "LabChemistCharacter.h"
#include "LabDirectToolActor.h"
#include "LabAudio.h"
#include "Components/PointLightComponent.h"
#include "LabLiquidOpticalComponent.h"
#include "LabScalabilitySubsystem.h"
#include "LabStationActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"

ALabVesselActor::ALabVesselActor()
{
    PrimaryActorTick.bCanEverTick = true;
    Glass = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glass"));
    SetRootComponent(Glass);
    MetalBead=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MetalBead"));
    SurfaceFlame=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SurfaceFlame"));
    WaterLine=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterLine"));
    Fragments=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fragments"));
    PhaseLine=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PhaseLine"));
    Silver=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Silver"));
    for (auto* Part : {Silver.Get(),PhaseLine.Get(),MetalBead.Get(),SurfaceFlame.Get(),WaterLine.Get(),Fragments.Get()})
    {
        Part->SetupAttachment(Glass);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetVisibility(false);
        Part->SetCastShadow(false);
    }
    Footprint=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Footprint"));
    Footprint->SetupAttachment(Glass);
    Footprint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Footprint->SetCastShadow(false);
    Fluid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Liquid"));
    Fluid->SetupAttachment(Glass);
    Fluid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Precipitate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Precipitate"));
    Precipitate->SetupAttachment(Glass);
    Precipitate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Bubbles = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Bubbles"));
    Bubbles->SetupAttachment(Glass);
    Bubbles->SetAutoActivate(false);
    PrecipitateFall = CreateDefaultSubobject<UNiagaraComponent>(TEXT("PrecipitateFall"));
    PrecipitateFall->SetupAttachment(Glass);
    PrecipitateFall->SetAutoActivate(false);
    Plume = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Mouth"));
    Plume->SetupAttachment(Glass,TEXT("mouth"));
    Plume->SetAutoActivate(false);
    PlumeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlumeMesh"));
    PlumeMesh->SetupAttachment(Glass,TEXT("mouth"));
    PlumeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PlumeMesh->SetCastShadow(false);
    PlumeMesh->SetVisibility(false);
    Fizz = CreateDefaultSubobject<UAudioComponent>(TEXT("Fizz"));
    Boil = CreateDefaultSubobject<UAudioComponent>(TEXT("Boil"));
    Alarm = CreateDefaultSubobject<UAudioComponent>(TEXT("Alarm"));
    for (auto* Sound : {Fizz.Get(),Boil.Get(),Alarm.Get()})
    {
        Sound->SetupAttachment(Glass);
        Sound->SetAutoActivate(false);
    }
    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlameGlow"));
    Glow->SetupAttachment(Glass);
    Glow->SetIntensity(0);
    Glow->SetAttenuationRadius(70);
    Glow->SetCastShadows(false);
    Optics = CreateDefaultSubobject<ULabLiquidOpticalComponent>(TEXT("Optics"));
}

FVector ALabVesselActor::MouthPosition() const
{
    if (Glass->DoesSocketExist(TEXT("mouth"))) return Glass->GetSocketLocation(TEXT("mouth"));
    const FBox Box=Glass->Bounds.GetBox();
    return FVector(Box.GetCenter().X,Box.GetCenter().Y,Box.Max.Z);
}

void ALabVesselActor::BeginPlay()
{
    Super::BeginPlay();
    Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    LabAudio::Init(Fizz,TEXT("/Game/Audio/SFX_FizzBubbles.SFX_FizzBubbles"));
    LabAudio::Init(Boil,TEXT("/Game/Audio/SFX_Boiling.SFX_Boiling"));
    LabAudio::Init(Alarm,TEXT("/Game/Audio/SFX_HazardAlarm.SFX_HazardAlarm"));
    VesselId = Sim->CreateVessel(CapacityMl,true);
    if (!Sim->ConfigureShape(VesselId,bNarrowNeck))
        UE_LOG(LogTemp,Error,TEXT("Missing vessel surface state for %s"),*VesselName);
    Optics->RadiusRatio=bNarrowNeck && !Distiller ? .5f : 1.f;
    FlatCap=WaterLine->GetStaticMesh();
    PhaseLine->SetStaticMesh(FlatCap);
    PhaseLine->SetMaterial(0,WaterLine->GetMaterial(0));
    PhaseLine->SetVisibility(false);
    Silver->SetVisibility(false);
    if (Silver->GetMaterial(0)) SilverMat=Silver->CreateDynamicMaterialInstance(0);
    if (WaterLine->GetMaterial(0)) WaterMat=WaterLine->CreateDynamicMaterialInstance(0);
    if (PhaseLine->GetMaterial(0)) PhaseMat=PhaseLine->CreateDynamicMaterialInstance(0);
    if (SurfaceFlame->GetMaterial(0)) FireMat=SurfaceFlame->CreateDynamicMaterialInstance(0);
    if (Distiller)
    {
        if (Distiller->Boiler == this) Sim->DistillerFeed = VesselId;
        if (Distiller->Condensate == this) Sim->DistillerReceiver = VesselId;
    }
    if (bUnderHood && VesselId != INDEX_NONE) Sim->RegisterHoodVessel(VesselId);
    BaseSedimentScale = Precipitate->GetRelativeScale3D();
    BaseFluidScale = Fluid->GetRelativeScale3D();
    Fluid->SetVisibility(false);
    if (!Glass->DoesSocketExist(TEXT("mouth")) && PlumeMesh->GetRelativeLocation().IsNearlyZero())
        PlumeMesh->SetRelativeLocation(Plume->GetRelativeLocation());
    BasePlumeScale = PlumeMesh->GetRelativeScale3D();
    if (PlumeMesh->GetMaterial(0)) Optics->PlumeMat = PlumeMesh->CreateDynamicMaterialInstance(0);
    Precipitate->SetVisibility(false);
    if (Glass->GetMaterial(0)) Optics->GlassMat = Glass->CreateDynamicMaterialInstance(0);
    if (Precipitate->GetMaterial(0)) Optics->PrecipitateMat = Precipitate->CreateDynamicMaterialInstance(0);
    if (Fluid->GetStaticMesh() && Fluid->GetMaterial(0))
    {
        DetailedLiquid = Fluid->CreateDynamicMaterialInstance(0);
        Optics->Liquid = DetailedLiquid;
        if (FastLiquidMaterial)
            FastLiquid = UMaterialInstanceDynamic::Create(FastLiquidMaterial,this);
        const auto Tier = GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>()->ActiveTier;
        SelectLiquidMaterial(Tier <= ELabGraphicsTier::Balanced_BakedSSR);
    }
}

void ALabVesselActor::SelectLiquidMaterial(bool bFast)
{
    auto* ActiveLiquid = bFast && FastLiquid ? FastLiquid.Get() : DetailedLiquid.Get();
    if (Optics->Liquid == ActiveLiquid) return;
    Optics->Liquid = ActiveLiquid;
    Fluid->SetMaterial(0,ActiveLiquid);
}

void ALabVesselActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(Sim)) Sim->ReleaseVessel(VesselId);
    Super::EndPlay(Reason);
}

bool ALabVesselActor::CanDropGlass() const
{
    // Only empty, unmounted cylinders on the open bench. Never relocate
    // apparatus, a closed system, a sample, or an active contract vessel.
    if (!Sim || bBroken || Drop.Active || Hotplate || Distiller || FilterStand || bUnderHood ||
        bWideDish || bNarrowNeck || MountedFunnel.IsValid() || MountedStopper.IsValid() ||
        Sim->ContractVessel==VesselId || Sim->AnalysisVessel==VesselId ||
        ActiveIndicatorId || Visual.HazardFlags || Visual.LiquidVolumeLitres>0. ||
        Visual.SolidVolumeLitres>0. || Visual.PrecipitateHeightM>0. || Visual.BubbleRateHz>0.f ||
        Visual.MetalCoatingCoverage>0.f || Visual.SilverMirrorCoverage>0.f ||
        Visual.TemperatureC>40. || Visual.SodiumMol>0. || Visual.PotassiumMol>0.) return false;
    const UStaticMesh* Mesh=Glass->GetStaticMesh();
    return Mesh && (RackNumber>0 ? Mesh->GetName().Contains(TEXT("TestTube")) :
        Mesh->GetName().Contains(TEXT("Beaker")));
}

void ALabVesselActor::BeginGlassDrop(const FTransform& Landing,float HeightCm,bool Instant)
{
    if (!CanDropGlass() || GetAttachParentActor() || HeightCm<=0.f) return;
    if (!bMovedByDrop)
    {
        DropOrigin=GetActorTransform();
        DropCollision=Glass->GetCollisionEnabled();
    }
    bMovedByDrop=true;
    DropBase=Landing.GetLocation();
    Drop.Begin(HeightCm);
    Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Footprint->SetVisibility(false);
    SetActorTransform(Landing);
    AdvanceGlassDrop(0.f,Instant);
}

void ALabVesselActor::AdvanceGlassDrop(float Dt,bool Instant)
{
    const double Speed=Drop.Step(Dt,Instant);
    SetActorLocation(DropBase+FVector::UpVector*Drop.Height);
    if (Speed>=Drop.BreakSpeed && !Sim->Profile.bClassroom)
    {
        Drop={};
        SetActorLocation(DropBase);
        Glass->SetCollisionEnabled(DropCollision);
        Footprint->SetVisibility(true);
        BreakGlass();
        bMechanicalBreak=true;
        return;
    }
    if (Speed>0.) LabAudio::Play(this,TEXT("/Game/Audio/SFX_GlassClink.SFX_GlassClink"),Drop.ImpactGain(Speed));
    if (!Drop.Active)
    {
        Glass->SetCollisionEnabled(DropCollision);
        Footprint->SetVisibility(true);
        // An intact round-bottom tube cannot stand unsupported.
        if (RackNumber>0) RestoreDropPose();
    }
}

void ALabVesselActor::RestoreDropPose()
{
    if (!bMovedByDrop) return;
    Drop={};
    bMovedByDrop=false;
    SetActorTransform(DropOrigin,false,nullptr,ETeleportType::TeleportPhysics);
    Glass->SetCollisionEnabled(DropCollision);
    Footprint->SetVisibility(true);
}

float ALabVesselActor::BubbleFeedbackHz() const
{
    if (bBroken || !Sim || Sim->Profile.bClassroom || Sim->Profile.bReducedMotion) return 0.f;
    return Visual.BubbleRateHz;
}

void ALabVesselActor::Tick(float Dt)
{
    Super::Tick(Dt);
    const int32 Old = Visual.HazardFlags;
    if (!Sim) return;
    if (Drop.Active)
    {
        AdvanceGlassDrop(Dt,Sim->Profile.bReducedMotion);
        return;
    }
    IncidentAlarmSeconds=FMath::Max(0.f,IncidentAlarmSeconds-Dt);
    if (bBroken)
    {
        LabAudio::Loop(Alarm,IncidentAlarmSeconds>0 ? LabAudio::Curve(Sim->GetMasterVolume())*LabAudio::Curve(Sim->GetSfxVolume()) : 0.f);
        return;
    }
    const bool bPowered = IsValid(Hotplate) && !Hotplate->IsLocked();
    if (!Sim->Step(VesselId,Dt,Visual,bPowered ? Hotplate->SetpointC() : 0,
        bPowered && Hotplate->IsHeating() ? Hotplate->HeaterWatts : 0,
        bPowered && Hotplate->IsStirring() ? 1 : (ManualStirTime > 0 ? .65 : 0),HeatTime>0)) return;
    if ((Visual.bThermalBreak || Visual.bHydrogenBreak) && !Sim->Profile.bClassroom)
    {
        BreakGlass();
        return;
    }
    if (Visual.AlkaliFlash != 0 && Visual.AlkaliFlash != LastAlkaliFlash && !Sim->Profile.bClassroom)
    {
        if (auto* User = Cast<ALabChemistCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
            User->TriggerFeelEvent(uint8(ELabFeelTier::Medium), true);
    }
    LastAlkaliFlash = Visual.AlkaliFlash;
    if (IsValid(Hotplate)) Hotplate->UpdateHotplate(Visual.LiquidVolumeLitres > 1e-6,Dt);
    // Always step the simulator. Only skip duplicate *presentation* after a
    // full frame with no contents, motion, transient effects or alarm tail.
    const auto Tier = GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>()->ActiveTier;
    const bool Resting=Visual.LiquidVolumeLitres==0 && Visual.SolidVolumeLitres==0 &&
        FMath::IsNearlyEqual(Visual.TemperatureC,Sim->AmbientC,.001) &&
        !Visual.HazardFlags && !Old && !Visual.AlkaliFlash && !Visual.GasPlumeOpacity &&
        !Visual.BubbleRateHz && !Visual.PrecipitateHeightM && !Visual.MetalCoatingCoverage &&
        !Visual.SilverMirrorCoverage && !Visual.SodiumMol && !Visual.PotassiumMol &&
        !HeatTime && !BlastTime && !ManualStirTime && !IncidentAlarmSeconds &&
        !SparkTime && !FoamLife && !FallRemaining && !ResidualTime && !GetAttachParentActor() &&
        !(bPowered && (Hotplate->IsHeating() || Hotplate->IsStirring()));
    if (Resting && RestingTier==int32(Tier) && GetActorTransform().Equals(RestingPose)) return;
    RestingTier=Resting ? int32(Tier) : INDEX_NONE;
    if (Resting) RestingPose=GetActorTransform();
    // Fill is clipped by the shader, preserving the cone against the glass.
    if (!Fluid->GetRelativeScale3D().Equals(BaseFluidScale)) Fluid->SetRelativeScale3D(BaseFluidScale);
    Fluid->SetVisibility(Visual.LiquidVolumeLitres > 1e-6);
    FLabVisual Presented=Visual;
    // The optical path amplifies even small turbidity values. Ease the onset
    // in square-root space so falling particles lead the suspended cloud.
    const float Blend=1.f-FMath::Exp(-1.8f*FMath::Min(Dt,.08f));
    // An undissolved dose has colour and volume but no reaction height.
    // Approximate a small conical heap (height / radius = 0.55). Unlike a
    // submerged precipitate its height is not capped by the liquid level.
    const bool Dry=Visual.PrecipitateHeightM<=0 && Visual.PrecipitateMorphology!=0 && Visual.SolidVolumeLitres>0;
    const double HeapRadius=Dry ? FMath::Pow(3000.*Visual.SolidVolumeLitres/(UE_DOUBLE_PI*.55),1./3.) : 0.;
    const float HeightM=Dry ? float(.0055*HeapRadius) : float(Visual.PrecipitateHeightM);
    RenderDeposit=HeightM>0 ? FMath::Lerp(RenderDeposit,HeightM,Blend) : 0.f;
    RenderTurbidity=Visual.PrecipitateHeightM>0 ?
        FMath::Square(FMath::Lerp(FMath::Sqrt(FMath::Max(0.f,RenderTurbidity)),
            FMath::Sqrt(FMath::Max(0.f,Visual.Turbidity)),Blend)) : Visual.Turbidity;
    Presented.PrecipitateHeightM=Dry ? 0.f : RenderDeposit;
    Presented.Turbidity=RenderTurbidity;
    // A thin opaque layer still covers the whole base on its first frame.
    // Grow its footprint from the landing point, retaining it across further doses.
    DepositAge=RenderDeposit>1e-5f ? FMath::Min(1.f,DepositAge+FMath::Min(Dt,.08f)) : 0.f;
    Precipitate->SetVisibility(DepositAge>0.f);
    const bool OpenMouth=!MountedStopper.IsValid() || MountedStopper->IsVented();
    // Only cancel the transient burst. The incident alarm, hazard state
    // and gas opacity still come from the normal simulation path.
    if (Sim->Profile.bReducedMotion || Sim->Profile.bClassroom) BlastTime=0.f;
    PlumeMesh->SetVisibility(BlastTime > 0 || (OpenMouth && Visual.GasPlumeOpacity > 0.02f));
    if (BlastTime <= 0 && !PlumeMesh->GetRelativeScale3D().Equals(BasePlumeScale))
    {
        PlumeMesh->SetRelativeScale3D(BasePlumeScale);
        if (Optics->PlumeMat) Optics->PlumeMat->SetScalarParameterValue(TEXT("BurstLife"),0);
    }
    const bool bFast = Tier <= ELabGraphicsTier::Balanced_BakedSSR;
    SelectLiquidMaterial(bFast);
    Optics->Push(Presented,Plume,bFast,CapacityMl,Distiller && Distiller->Boiler==this);
    const bool Emit = OpenMouth && Visual.GasPlumeOpacity > .001;
    const FVector Mouth=Plume->GetComponentLocation();
    // The extraction slot runs along the back of the hood above the worktop.
    const float Suction = Sim->bHoodOn && (bUnderHood ||
        (FMath::Abs(Mouth.X)<202 && Mouth.Y<-315 && Mouth.Y>-500)) ?
        FMath::Clamp(float((Mouth.Y+490)/70),0.f,1.f) : 0.f;
    if (Optics->PlumeMat) Optics->PlumeMat->SetScalarParameterValue(TEXT("HoodSuction"),Suction);
    Plume->SetVariableFloat(TEXT("User.HoodSuction"),Suction);
    Plume->SetVariableFloat(TEXT("User.EmissionHz"),Emit ? (bFast ? 8.f : 26.f) : 0.f);
    if (Emit && Plume->GetAsset() && !Plume->IsActive()) Plume->Activate(true);
    else if (!Emit && Plume->IsActive()) Plume->DeactivateImmediate();

    if (Precipitate->IsVisible() && Precipitate->GetStaticMesh())
    {
        FVector Scale=BaseSedimentScale;
        const FBox SedLocal=Precipitate->GetStaticMesh()->GetBoundingBox();
        const double BaseRadius=FMath::Max(.01,SedLocal.GetExtent().X*FMath::Abs(Scale.X*GetActorScale3D().X));
        const double Spread=Dry ? FMath::Min(1.,HeapRadius/BaseRadius) : 1.;
        const float Radius=FMath::SmoothStep(0.f,Dry ? .25f : 1.f,DepositAge)*Spread;
        Scale.X*=Radius;
        Scale.Y*=Radius;
        const float UnitHeight=SedLocal.GetSize().Z*FMath::Abs(GetActorScale3D().Z);
        const FVector Axis=Fluid->GetUpVector().GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
        const bool bTilted=TubeClamp.IsValid() && Axis.Z>.25 && Axis.Z<.9999 && Fluid->GetStaticMesh();
        if (bTilted)
        {
            const FBox Local=Fluid->GetStaticMesh()->GetBoundingBox();
            const float TrueHeight=float(Local.GetSize().Z*Fluid->GetComponentScale().GetAbs().Z);
            const float MaxCm=TrueHeight*Optics->SurfaceFraction;
            const float DepositCm=Dry ? 100.f*RenderDeposit : FMath::Min(100.f*RenderDeposit,MaxCm);
            Precipitate->SetVisibility(DepositCm>0);
            Scale.Z=FMath::Max(.00001f,DepositCm/FMath::Max(.0001f,UnitHeight));
            Precipitate->SetRelativeScale3D(Scale);
            const FVector BaseLocal(Local.GetCenter().X,Local.GetCenter().Y,Local.Min.Z);
            const FVector BaseWorld=Fluid->GetComponentTransform().TransformPosition(BaseLocal);
            const double OffsetZ=DepositCm*.5-SedLocal.GetCenter().Z*Precipitate->GetComponentScale().Z;
            Precipitate->SetWorldLocationAndRotation(BaseWorld+Axis*OffsetZ,Fluid->GetComponentQuat());
        }
        else
        {
            const float MaxCm=Fluid->Bounds.BoxExtent.Z*2*Optics->SurfaceFraction;
            const float DepositCm=Dry ? 100.f*RenderDeposit : FMath::Min(100.f*RenderDeposit,MaxCm);
            Precipitate->SetVisibility(DepositCm>0);
            Scale.Z=FMath::Max(.00001f,DepositCm/FMath::Max(.0001f,UnitHeight));
            Precipitate->SetRelativeScale3D(Scale);
            auto Pos=Fluid->Bounds.Origin;
            Pos.Z+=-Fluid->Bounds.BoxExtent.Z+DepositCm*.5-SedLocal.GetCenter().Z*Precipitate->GetComponentScale().Z;
            Precipitate->SetWorldLocationAndRotation(Pos,Fluid->GetComponentQuat());
        }
    }
    Silver->SetVisibility(Visual.SilverMirrorCoverage>0 && SilverMat);
    if (Silver->IsVisible())
        SilverMat->SetScalarParameterValue(TEXT("SilverMirrorCoverage"),Visual.SilverMirrorCoverage);
    UpdateSurface(Dt,bFast);
    ManualStirTime = FMath::Max(0.f,ManualStirTime-Dt);
    const float Gain = LabAudio::Curve(Sim->GetMasterVolume())*LabAudio::Curve(Sim->GetSfxVolume());
    LabAudio::Loop(Fizz,(Visual.HazardFlags ? .38f : .8f)*Gain*FMath::Clamp(Visual.BubbleRateHz/35.f,0.f,.6f));
    LabAudio::Loop(Boil,Visual.TemperatureC >= 92 ? (Visual.HazardFlags ? .14f : .36f)*Gain : 0.f);
    LabAudio::Loop(Alarm,Visual.HazardFlags || IncidentAlarmSeconds>0 ? Gain : 0.f);
    FLinearColor Color;
    float Strength = 0;
    if (HeatTime > 0 && Sim->GetFlameColor(VesselId,Color,Strength))
        Glow->SetLightColor(Color);
    if (BlastTime > 0)
    {
        const float Life = FMath::Clamp(BlastTime/.75f,0.f,1.f);
        const bool NoFlash = Sim->Profile.bReduceFlash;
        const float Spread = 1.6f + 4.8f*FMath::Sqrt(1.f-Life);
        PlumeMesh->SetRelativeScale3D(BasePlumeScale*FVector(Spread,Spread,1.6f-Life*.7f));
        if (Optics->PlumeMat)
        {
            Optics->PlumeMat->SetScalarParameterValue(TEXT("BurstLife"),Life);
            const float Fire = FMath::Square(FMath::Max(0.f,Life*2.f-1.f));
            const FLinearColor Tint = FLinearColor(.19f,.16f,.14f) +
                FLinearColor(1.f,.25f,.034f)*(NoFlash ? 0.f : Fire*80.f);
            Optics->PlumeMat->SetVectorParameterValue(TEXT("GasPlumeRGB"),Tint);
            Optics->PlumeMat->SetScalarParameterValue(TEXT("GasPlumeOpacity"),1.8f*Life);
        }
        const float RealDt=FMath::Clamp(Dt/FMath::Max(.01f,GetWorld() ? UGameplayStatics::GetGlobalTimeDilation(this) : 1.f),0.f,.05f);
        BlastTime = FMath::Max(0.f,BlastTime-RealDt);
        Glow->SetLightColor(FLinearColor(1,.26f,.035f));
        Glow->SetAttenuationRadius(260);
        Glow->SetIntensity(NoFlash ? 0.f : 2400.f*BlastTime);

    }
    else if (SurfaceFlame->IsVisible())
    {
        Glow->SetWorldLocation(MetalBead->GetComponentLocation()+FVector(0,0,.84));
        Glow->SetLightColor(SparkColor);
        Glow->SetAttenuationRadius(38);
        const bool Quiet=Sim->Profile.bReducedMotion || Sim->Profile.bClassroom;
        Glow->SetIntensity(Quiet ? .42f : .93f+.16f*FMath::Sin(19.f*SurfaceAge));
    }
    else
    {
        Glow->SetRelativeLocation(FVector::ZeroVector);
        Glow->SetAttenuationRadius(70);
        Glow->SetIntensity(Strength*80.f);
    }
    HeatTime = FMath::Max(0.f,HeatTime-Dt);
    if (Old != Visual.HazardFlags) HazardChanged(Visual.HazardFlags);
}

bool ALabVesselActor::ResetVessel()
{
    SparkTime=0;
    if (!Sim || !Sim->Reset(VesselId)) return false;
    ActiveIndicatorId = 0;
    RestoreDropPose();
    RestoreGlass();
    StopEquipment();
    return true;
}

void ALabVesselActor::StopEquipment()
{
    RenderDeposit=RenderTurbidity=DepositAge=0;
    FallRemaining=LastPrecipitateHeightM=0;
    if (PrecipitateFall->IsActive()) PrecipitateFall->DeactivateImmediate();
    BlastTime = ManualStirTime = HeatTime = 0;
    if (IsValid(Hotplate)) Hotplate->PowerOff();
}

bool ALabVesselActor::SetIndicator(int32 IndicatorId)
{
    if (!Sim || IndicatorId < 0 || IndicatorId > 4 || !Sim->Indicator(VesselId, IndicatorId)) return false;
    ActiveIndicatorId = IndicatorId;
    return true;
}

FString ALabVesselActor::GetLastEquation() const
{
    return Sim ? Sim->Equation(VesselId) : FString();
}
