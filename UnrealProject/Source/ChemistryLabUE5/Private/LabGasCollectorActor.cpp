#include "LabGasCollectorActor.h"
#include "LabGameFeel.h"
#include "LabAudio.h"
#include "LabChemistCharacter.h"
#include "LabDirectToolActor.h"
#include "LabVesselActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

ALabGasCollectorActor::ALabGasCollectorActor()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    PneumaticTrough=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PneumaticTrough"));
    SetRootComponent(PneumaticTrough);
    GasJar=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GasJar"));
    GasJar->SetupAttachment(PneumaticTrough);
    TroughWater=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TroughWater"));
    GasPlate=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GasPlate"));
    GasVolume=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GasVolume"));
    DeliveryTube=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DeliveryTube"));
    Cloud=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SplintCloud"));
    for (auto* Part : {TroughWater.Get(),GasPlate.Get(),GasVolume.Get(),DeliveryTube.Get(),Cloud.Get()})
    {
        Part->SetupAttachment(Part==GasVolume.Get() ? GasJar.Get() : PneumaticTrough.Get());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
    }
    Cloud->SetVisibility(false);
    Flash=CreateDefaultSubobject<UPointLightComponent>(TEXT("SplintLight"));
    Flash->SetupAttachment(PneumaticTrough);
    Flash->SetIntensity(0);
    Flash->SetCastShadows(false);
    Flash->SetAttenuationRadius(60);
}

void ALabGasCollectorActor::BeginPlay()
{
    Super::BeginPlay();
    Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    TrapVesselId=Sim->AllocateGasTrap();
    UprightJar=GasJar->GetRelativeTransform();
    WaterRest=TroughWater->GetRelativeTransform();
    if (GasVolume->GetMaterial(0)) VolumeMat=GasVolume->CreateDynamicMaterialInstance(0);
    DefaultMethod=CollectionMethod=FMath::Clamp(CollectionMethod,1,3);
    UpdateGeometry();
}

void ALabGasCollectorActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(Sim)) DisconnectSource();
    Super::EndPlay(Reason);
}

FString ALabGasCollectorActor::GetMethodLabelKey() const
{
    return CollectionMethod==1 ? TEXT("GasWaterDisp") :
        CollectionMethod==2 ? TEXT("GasUpwardAir") : TEXT("GasDownwardAir");
}

FLabCollectorSnapshot ALabGasCollectorActor::CaptureState() const
{
    FLabCollectorSnapshot Saved;
    Saved.Source=SourceVessel;
    if (auto* Source=SourceVessel.Get()) Saved.Stopper=Source->MountedStopper;
    Saved.Method=CollectionMethod;
    Saved.SealedPlate=bSealedPlate;
    Saved.Trap=TrapState;
    Saved.CloudVisible=Cloud->IsVisible();
    Saved.FeedbackSeconds=FeedbackTime;
    Saved.FlashIntensity=Flash->Intensity;
    Saved.WarningSeconds=FMath::Max(0.,NextWarning-GetWorld()->GetTimeSeconds());
    return Saved;
}

void ALabGasCollectorActor::ResetCollector()
{
    CollectionMethod=DefaultMethod;
    if (auto* Source=SourceVessel.Get(); Source && Source->MountedStopper.IsValid())
        Source->MountedStopper->ResetTool();
    else DisconnectSource();
}

void ALabGasCollectorActor::RestoreState(const FLabCollectorSnapshot& Saved)
{
    CollectionMethod=Saved.Method;
    auto* Source=Saved.Source.Get();
    auto* Stopper=Saved.Stopper.Get();
    if (!Source || !Stopper || !Stopper->MountOn(Source,this))
    {
        if (Source) Sim->SetVesselSealed(Source->VesselId,false);
        DisconnectSource();
        return;
    }
    TrapState=Saved.Trap;
    bSealedPlate=Saved.SealedPlate;
    Sim->SetVesselSealed(Source->VesselId,TrapState.bSealed);
    NextWarning=GetWorld()->GetTimeSeconds()+Saved.WarningSeconds;
    FeedbackTime=Saved.FeedbackSeconds;
    Flash->SetIntensity(Sim->Profile.bReduceFlash ? 0.f : Saved.FlashIntensity);
    Cloud->SetVisibility(Saved.CloudVisible);
    UpdateGeometry();
}

bool ALabGasCollectorActor::ConnectSource(ALabVesselActor* Source)
{
    if (!IsValid(Source) || Source->bBroken || !Sim || SourceVessel.IsValid() ||
        GetDistanceTo(Source)>MaxDistanceCm) return false;
    // A restored trap already lives in the cloned simulator. Read it without clearing it.
    if (!Sim->CollectGasStep(Source->VesselId,TrapVesselId,CollectionMethod,0,TrapState)) return false;
    SourceVessel=Source;
    AddTickPrerequisiteActor(Source);
    bSealedPlate=false;
    NextWarning=0;
    UpdateGeometry();
    SetActorTickEnabled(true);
    return true;
}

void ALabGasCollectorActor::DisconnectSource()
{
    if (auto* Source=SourceVessel.Get())
    {
        RemoveTickPrerequisiteActor(Source);
        Sim->SetVesselSealed(Source->VesselId,false);
    }
    SourceVessel.Reset();
    Sim->ResetGasTrap(TrapVesselId);
    TrapState={};
    bSealedPlate=false;
    FeedbackTime=0;
    NextWarning=0;
    Cloud->SetVisibility(false);
    Flash->SetIntensity(0);
    UpdateGeometry();
    SetActorTickEnabled(false);
}

void ALabGasCollectorActor::CycleMethod(ALabChemistCharacter* User)
{
    CollectionMethod=CollectionMethod%3+1;
    // Turning the open jar over starts a fresh sample.
    Sim->ResetGasTrap(TrapVesselId);
    TrapState={};
    if (auto* Source=SourceVessel.Get())
    {
        if (!Sim->SetVesselSealed(Source->VesselId,true) ||
            !Sim->CollectGasStep(Source->VesselId,TrapVesselId,CollectionMethod,0,TrapState))
        {
            ResetCollector();
            return;
        }
    }
    bSealedPlate=false;
    NextWarning=0;
    UpdateGeometry();
    if (User)
    {
        User->TriggerFeelPulse(0.16f, 0.f, 0.18f, 0.6f, 0.9f, 0.10f);
        User->Status(GetMethodLabelKey());
    }
}

void ALabGasCollectorActor::UpdateGeometry()
{
    const bool Inverted=CollectionMethod!=2;
    FTransform Jar=UprightJar;
    const UStaticMesh* Mesh=GasJar->GetStaticMesh();
    // Rotate around the centre even when the FBX pivot is at the foot.
    const FVector Pivot=Mesh ? Mesh->GetBoundingBox().GetCenter() : FVector::ZeroVector;
    Jar.SetRotation(FRotator(0,0,Inverted ? 180. : 0.).Quaternion());
    Jar.AddToTranslation(UprightJar.TransformPosition(Pivot)-Jar.TransformPosition(Pivot));
    GasJar->SetRelativeTransform(Jar);
    const FBox Box=GasJar->Bounds.GetBox();
    const FVector Mouth(Box.GetCenter().X,Box.GetCenter().Y,Inverted ? Box.Min.Z : Box.Max.Z);
    GasPlate->SetWorldLocation(Mouth);
    GasPlate->SetVisibility(bSealedPlate);
    Flash->SetWorldLocation(Mouth);
    DeliveryTube->SetVisibility(SourceVessel.IsValid() && !bSealedPlate);
    if (auto* Source=SourceVessel.Get())
    {
        if (Source->MountedStopper.IsValid())
            Source->MountedStopper->FitDeliveryLine(Mouth,Inverted,bSealedPlate);
    }
    UpdateFill();
}

void ALabGasCollectorActor::UpdateFill()
{
    const float Fill=GetCapacityMl()>0 ? FMath::Clamp(float(GetCollectedMl()/GetCapacityMl()),0.f,1.f) : 0.f;
    const bool Water=CollectionMethod==1;
    TroughWater->SetVisibility(Water);
    if (Water)
    {
        // Water expelled from the jar raises the wider bath by a smaller amount.
        const FVector Ext=TroughWater->Bounds.BoxExtent;
        const double Remaining=FMath::Max(0.,GetCapacityMl()-GetCollectedMl());
        const double Lowering=Remaining/FMath::Max(1.,4.*Ext.X*Ext.Y);
        TroughWater->SetRelativeLocation(WaterRest.GetLocation()-FVector(0,0,Lowering/FMath::Max(.001,GetActorScale3D().Z)));
    }
    if (VolumeMat && (!SourceVessel.IsValid() || bSealedPlate))
        VolumeMat->SetScalarParameterValue(TEXT("BubbleFlow"),0.f);
    GasVolume->SetVisibility(Water || Fill>0);
    if (!VolumeMat) return;
    VolumeMat->SetVectorParameterValue(TEXT("GasRGB"),TrapState.GasRGB);
    VolumeMat->SetScalarParameterValue(TEXT("FillFraction"),Fill);
    VolumeMat->SetScalarParameterValue(TEXT("WaterDisplacement"),Water ? 1.f : 0.f);
    const auto& Color=TrapState.GasRGB;
    const float Lum=.2126f*Color.R+.7152f*Color.G+.0722f*Color.B;
    const float PurityScale=FMath::Clamp(TrapState.Purity,0.f,1.f);
    // Colored gases scale with purity; colorless gases remain faint.
    VolumeMat->SetScalarParameterValue(TEXT("OpacityScale"),PurityScale*FMath::Clamp(.10f+(1.f-Lum)*1.45f,.10f,1.45f));
    VolumeMat->SetScalarParameterValue(TEXT("DenseGas"),TrapState.MolarMass>29. ? 1.f : 0.f);
}

void ALabGasCollectorActor::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* Source=SourceVessel.Get();
    if (!Source || Source->bBroken || !Source->MountedStopper.IsValid())
    {
        ResetCollector();
        return;
    }
    if (GetDistanceTo(Source)>MaxDistanceCm) { ResetCollector(); return; }
    const double PreviousMl=GetCollectedMl();
    if (VolumeMat) VolumeMat->SetScalarParameterValue(TEXT("BubbleFlow"),0.f);
    if (!bSealedPlate)
    {
        if (!Sim->CollectGasStep(Source->VesselId,TrapVesselId,CollectionMethod,Dt,TrapState))
        {
            ResetCollector();
            return;
        }
        if (VolumeMat && CollectionMethod==1 && GetCollectedMl()>PreviousMl && !Sim->Profile.bReducedMotion)
            VolumeMat->SetScalarParameterValue(TEXT("BubbleFlow"),1.f);
        if (!TrapState.bSealed) { Source->MountedStopper->ResetTool(); return; }
        if (GetCapacityMl()>0 && GetCollectedMl()>=GetCapacityMl()-1.e-5)
        {
            // The plate seals the receiver only. Open the source outlet even
            // while the plug stays mounted, preserving the sample for testing.
            if (!Sim->SetVesselSealed(Source->VesselId,false)) { ResetCollector(); return; }
            TrapState.bSealed=false;
            bSealedPlate=true;
            if (auto* User=Cast<ALabChemistCharacter>(UGameplayStatics::GetPlayerPawn(this,0)))
            {
                User->Status(TEXT("GasVented"));
                User->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
            }
            UpdateGeometry();
        }
        else UpdateFill();
        const double Now=GetWorld()->GetTimeSeconds();
        if (!bSealedPlate && (IsWaterAbsorbed() || IsWrongDensity()) && Now>=NextWarning)
        {
            if (auto* User=Cast<ALabChemistCharacter>(UGameplayStatics::GetPlayerPawn(this,0)))
            {
                if (IsWaterAbsorbed()) User->Status(TEXT("GasWaterAbsorbed"));
                else User->Status(TEXT("GasWrongDensity"));
            }
            NextWarning=Now+3.;
        }
    }
    if (FeedbackTime<=0) return;
    FeedbackTime=FMath::Max(0.f,FeedbackTime-Dt);
    if (Cloud->IsVisible()) Sim->GasExposure(TrapVesselId,FeedbackTime>0,Dt);
    if (FeedbackTime<=0)
    {
        Flash->SetIntensity(0);
        Cloud->SetVisibility(false);
    }
}

bool ALabGasCollectorActor::TestSplint(ALabDirectToolActor* Tool)
{
    if (!Tool || !Tool->IsHeatSource() || !SourceVessel.IsValid() || FeedbackTime>0 ||
        GetCollectedMl()<=0 || !Sim->ProtectedAction()) return false;
    int32 Result=0;
    if (!Sim->TestGasSplint(TrapVesselId,true,Result) || !Result) return false;
    const bool Quiet=Sim->Profile.bReducedMotion || Sim->Profile.bClassroom;
    switch (Result)
    {
    case FLabGasTrapState::Pop:
        Flash->SetLightColor(FLinearColor(1.f,.42f,.12f));
        Flash->SetIntensity(Sim->Profile.bReduceFlash ? 0.f : Quiet ? 2.f : 185.f);
        Tool->ShowFlame(FLinearColor(1.f,.45f,.12f),1.3f);
        FeedbackTime=.19f;
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_Blast.SFX_Blast"));
        break;
    case FLabGasTrapState::Relight:
        Tool->ShowFlame(FLinearColor(.84f,.93f,1.f),1.65f);
        Flash->SetLightColor(FLinearColor(.65f,.85f,1.f));
        Flash->SetIntensity(Sim->Profile.bReduceFlash ? 0.f : Quiet ? 3.f : 35.f);
        FeedbackTime=.85f;
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_PhBeep.SFX_PhBeep"));
        break;
    case FLabGasTrapState::Extinguish:
        if (Tool->Kind==ELabToolKind::AlcoholLamp) Tool->ToggleCap();
        else Tool->ShowFlame(FLinearColor::Black,0);
        Flash->SetLightColor(FLinearColor(.1f,.36f,.78f));
        Flash->SetIntensity(Sim->Profile.bReduceFlash ? 0.f : Quiet ? 1.f : 7.f);
        FeedbackTime=.55f;
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_DropDrip.SFX_DropDrip"));
        break;
    case FLabGasTrapState::ToxicCloud:
    {
        auto* Source=SourceVessel.Get();
        Cloud->SetStaticMesh(Source->PlumeMesh->GetStaticMesh());
        auto* PlumeMaterial=Source->PlumeMesh->GetMaterial(0);
        if (auto* Dynamic=Cast<UMaterialInstanceDynamic>(PlumeMaterial)) PlumeMaterial=Dynamic->Parent;
        CloudMat=Cloud->CreateDynamicMaterialInstance(0,PlumeMaterial);
        if (CloudMat)
        {
            CloudMat->SetVectorParameterValue(TEXT("GasPlumeRGB"),TrapState.GasRGB);
            CloudMat->SetScalarParameterValue(TEXT("GasPlumeOpacity"),.9f);
        }
        Cloud->SetWorldScale3D(Source->PlumeMesh->GetComponentScale()*(Quiet ? .6 : 1.));
        Cloud->SetWorldLocation(Flash->GetComponentLocation()+FVector(0,0,Cloud->Bounds.BoxExtent.Z));
        Cloud->SetVisibility(true);
        Source->IncidentAlarmSeconds=2.f;
        FeedbackTime=1.6f;
        break;
    }
    default: return false;
    }
    if (auto* User=Cast<ALabChemistCharacter>(UGameplayStatics::GetPlayerPawn(this,0)))
    {
        const bool Major=Result==FLabGasTrapState::Pop || Result==FLabGasTrapState::ToxicCloud;
        User->TriggerFeelEvent(uint8(Major ? ELabFeelTier::Medium : ELabFeelTier::Small),Major);
    }
    return true;
}
