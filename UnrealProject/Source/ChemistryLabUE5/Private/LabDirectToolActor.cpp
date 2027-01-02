#include "LabDirectToolActor.h"
#include "LabGameFeel.h"
#include "LabAudio.h"
#include "LabGasCollectorActor.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "LabScalabilitySubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "LabChemistCharacter.h"
#include "NiagaraComponent.h"
#include "LabVesselActor.h"
#include "Components/StaticMeshComponent.h"

namespace
{
    constexpr float CapReturnEnd = .78f;
}

ALabDirectToolActor::ALabDirectToolActor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    StockLiquid=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StockLiquid"));
    StockLiquid->SetupAttachment(Body);
    StockLiquid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StockLiquid->SetCastShadow(false);
    Footprint=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Footprint"));
    Footprint->SetupAttachment(Body);
    Footprint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Footprint->SetCastShadow(false);
    Continuous = CreateDefaultSubobject<UAudioComponent>(TEXT("Continuous"));
    Continuous->SetupAttachment(Body);
    Continuous->SetAutoActivate(false);
    FlameVfx = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FlameVfx"));
    FlameVfx->SetupAttachment(Body,TEXT("flame"));
    FlameVfx->SetAutoActivate(false);
    FlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlameMesh"));
    FlameMesh->SetupAttachment(Body,TEXT("flame"));
    FlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FlameMesh->SetCastShadow(false);
    FlameMesh->SetVisibility(false);
    Collar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Collar"));
    Collar->SetupAttachment(Body);
    Collar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Stopcock = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SM_Burette_StopcockValve"));
    Stopcock->SetupAttachment(Body);
    BuretteBase = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BuretteBase"));
    BuretteBase->SetupAttachment(Body);
    BuretteBase->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Stopcock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Cap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SM_Cap_Bottle"));
    Cap->SetupAttachment(Body,TEXT("cap"));
    Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SampleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SampleMesh"));
    SampleMesh->SetupAttachment(Body);
    SampleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SampleMesh->SetVisibility(false);
}

void ALabDirectToolActor::BeginPlay()
{
    Super::BeginPlay();
    StartingPose = GetActorTransform();
    InitialCollision = SlotType.IsEmpty() ? Body->GetCollisionEnabled() : ECollisionEnabled::QueryAndPhysics;
    if (Kind==ELabToolKind::GasStopper && Body->GetStaticMesh())
    {
        for (int32 I=0; I<Body->GetNumMaterials(); ++I)
        {
            const auto* Slot=Body->GetMaterial(I);
            if (!Slot || !Slot->GetName().Contains(TEXT("DeliveryGlass"))) continue;
            DeliveryMat=Body->CreateDynamicMaterialInstance(I);
            if (DeliveryMat) DeliveryMat->SetScalarParameterValue(TEXT("LocalToCm"),
                18.3/Body->GetStaticMesh()->GetBoundingBox().GetSize().Z);
            break;
        }
    }
    if (IsPipette() && Body->GetStaticMesh())
    {
        for (int32 I=0; I<Body->GetNumMaterials(); ++I)
        {
            const auto* Slot=Body->GetMaterial(I);
            if (!Slot || !Slot->GetName().Contains(TEXT("PipetteBulb"))) continue;
            BulbMat=Body->CreateDynamicMaterialInstance(I);
            if (!BulbMat) break;
            const FBox Bounds=Body->GetStaticMesh()->GetBoundingBox();
            const bool Transfer=Kind==ELabToolKind::TransferPipette;
            BulbMat->SetVectorParameterValue(TEXT("BulbShape"),
                FLinearColor(Bounds.Min.Z,Bounds.GetSize().Z,Transfer ? .84f : .86f));
            if (Transfer) BulbMat->SetVectorParameterValue(TEXT("BulbColor"),FLinearColor(.025f,.22f,.25f));
            break;
        }
    }
    if (Kind==ELabToolKind::ReagentBottle && StockLiquid->GetStaticMesh() && StockLiquid->GetMaterial(0))
    {
        StockMat=StockLiquid->CreateDynamicMaterialInstance(0);
        if (StockMat)
        {
            StockMat->SetVectorParameterValue(TEXT("StockRGB"),StockTint);
            const FBox Box=StockLiquid->GetStaticMesh()->GetBoundingBox();
            const float Scale=StockLiquid->GetComponentScale().Z;
            bAmberStock=StockLiquid->GetStaticMesh()->GetName().Contains(TEXT("Amber"));
            StockSizeCm=FVector2D(Box.GetSize().Z*Scale,Box.GetExtent().Y*Scale);
            const LabVolumePhysics::FStockProfile Profile(StockSizeCm.X,StockSizeCm.Y,bAmberStock);
            StockMat->SetVectorParameterValue(TEXT("StockStopsCm"),FLinearColor(Profile.Z[1],Profile.Z[2],Profile.Z[3]));
            StockMat->SetVectorParameterValue(TEXT("StockRadiiCm"),FLinearColor(Profile.R[1],Profile.R[2],Profile.R[3]));
            StockMat->SetVectorParameterValue(TEXT("LocalCenter"),FLinearColor(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z));
            StockMat->SetScalarParameterValue(TEXT("UnitCm"),Scale);
            StockMat->SetVectorParameterValue(TEXT("ProfileCm"),FLinearColor(StockSizeCm.X,StockSizeCm.Y,Profile.R[3]));
            ApplyStockPlane(FVector::UpVector);
        }
    }
    InitialGrams = Grams;
    InitialFlow = Flow;
    if (Kind == ELabToolKind::TitrationBurette && Stopcock->GetStaticMesh())
    {
        // The long horizontal dimension is the handle, perpendicular to its spindle.
        const FVector Size = Stopcock->GetStaticMesh()->GetBoundingBox().GetSize();
        ValveAxis = Size.X > Size.Y ? FVector::RightVector : FVector::ForwardVector;
    }
    if (Kind==ELabToolKind::AlcoholLamp)
    {
        Watts=180.f;
        if (!HasCap() && !DefaultCap)
            DefaultCap=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Art/RealismKit/SM_LabRealismKit_UE5_SM_Cap_AlcoholSnuffer.SM_LabRealismKit_UE5_SM_Cap_AlcoholSnuffer"));
    }
    if (Cap && DefaultCap && !HasCap()) Cap->SetStaticMesh(DefaultCap);
    if (HasCap()) ClosedCap=Cap->GetRelativeTransform();
    // These centimetre-scale bottle parts move together every frame in the hand.
    // Keep direct shadows, but avoid rebuilding the global distance field for them.
    if (Kind == ELabToolKind::ReagentBottle)
    {
        Body->SetAffectDistanceFieldLighting(false);
        if (Cap) Cap->SetAffectDistanceFieldLighting(false);
        Collar->SetAffectDistanceFieldLighting(false);
    }
    if (!Body->DoesSocketExist(TEXT("flame")) && FlameMesh->GetRelativeLocation().IsNearlyZero())
        FlameMesh->SetRelativeLocation(FlameVfx->GetRelativeLocation());
    if (FlameMesh->GetMaterial(0)) FlameMat = FlameMesh->CreateDynamicMaterialInstance(0);
    if (Kind == ELabToolKind::ReagentBottle)
        LabAudio::Init(Continuous,TEXT("/Game/Audio/SFX_PourLiquid.SFX_PourLiquid"));
    if (Kind == ELabToolKind::BunsenBurner || Kind==ELabToolKind::AlcoholLamp)
        LabAudio::Init(Continuous,TEXT("/Game/Audio/SFX_BunsenFlame.SFX_BunsenFlame"));
    if (!SlotType.IsEmpty()) ResetTool();
}

bool ALabDirectToolActor::HasCap() const { return IsValid(Cap) && Cap->GetStaticMesh(); }

void ALabDirectToolActor::DetachCap() { ToggleCap(); }

void ALabDirectToolActor::SetSample(const FString& Reagent, const FString& Label, double AmountGrams)
{
    if (Kind!=ELabToolKind::WeighingBoat && Kind!=ELabToolKind::PowderSpatula && Kind!=ELabToolKind::MetalTongs) return;
    bMilled=false;
    Chemical = Reagent;
    SampleLabel = Label;
    Grams = AmountGrams;
    SampleMesh->SetVisibility(Grams > 0);
    if (Grams>0 && Kind==ELabToolKind::WeighingBoat)
        SampleMesh->SetRelativeScale3D(FVector(FMath::Clamp(FMath::Pow(Grams / 5,1. / 3),.18,1.)));
}

void ALabDirectToolActor::ClearSample() { SetSample({}, {}, 0); }

bool ALabDirectToolActor::Scoop(ALabDirectToolActor* Jar, ALabChemistCharacter* User)
{
    const bool Tongs=Kind==ELabToolKind::MetalTongs;
    if ((!Tongs && Kind!=ELabToolKind::PowderSpatula) || !User || Grams>0) return false;
    if (Tongs && (!Jar || Jar->Chemical!=TEXT("copper")))
    {
        User->Status(TEXT("LoadTongs"));
        return false;
    }
    if (!Jar || Jar->Kind!=ELabToolKind::PowderJar || !Jar->HasCap() || !Jar->CapClear())
    {
        User->Status(TEXT("OpenPowderJarNeeded"));
        return false;
    }
    auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const double Stock=Lab->Available(Jar->Chemical);
    const double Amount=Tongs ? Jar->Grams : FMath::RoundToInt(Flow*20.)*.05;
    if (Stock>=0 && Stock+1.e-6<Amount) { User->Status(TEXT("Insufficient")); return false; }
    if (!Lab->ProtectedAction()) return false;
    SetSample(Jar->Chemical,Jar->DisplayLabel,Amount);
    Clink();
    return true;
}

void ALabDirectToolActor::ToggleCap()
{
    if (!HasCap() || Kind == ELabToolKind::DigitalPhProbe) return;
    StopUse();
    CapClock=ReachWeight>0 ? .2f*ReachWeight : 0.f;
    bCapSound=true;
    bCapDetached = !bCapDetached;
    if (Kind==ELabToolKind::AlcoholLamp && !bCapDetached) StopUse();
    Cap->SetSimulatePhysics(false);
    Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // Close / open along the neck. Never park a cap in the air beside a jar.
    Cap->SetVisibility(CapTravel<1.f);
    SetActorTickEnabled(true);
    if (!GetAttachParentActor() || GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion)
        UpdateCap(1.f);
}

void ALabDirectToolActor::AlignBurette(ALabVesselActor* Target,const FVector& ViewDirection)
{
    if (Kind!=ELabToolKind::TitrationBurette || !Target || !Body->GetStaticMesh()) return;
    const FVector Mouth=Target->MountedFunnel.IsValid() ? Target->MountedFunnel->FunnelMouth() : Target->MouthPosition();
    // The FBX foot and tube share an origin. Only the tube and clamps move vertically.
    SetActorRotation(FRotator(0,ViewDirection.Rotation().Yaw+104.,0));
    AddActorWorldOffset(Mouth+FVector(0,0,2.5)-OutletPosition(false));
    const double Bench=Target->Glass->Bounds.GetBox().Min.Z;
    BuretteBase->SetWorldLocation(FVector(Mouth.X,Mouth.Y,Bench));
    Footprint->SetWorldLocation(FVector(BuretteBase->Bounds.Origin.X,BuretteBase->Bounds.Origin.Y,Bench+.035));
}

void ALabDirectToolActor::SetValve(bool Open)
{
    if (Kind != ELabToolKind::TitrationBurette || !Stopcock->GetStaticMesh()) return;
    // Complete even a single click before closing the stopcock.
    if (!Open && ValveTarget==90.f && ValveAngle<90.f) { bCloseAfterTurn=true; return; }
    bCloseAfterTurn=false;
    ValveTarget = Open ? 90.f : 0.f;
    if (GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion)
        UpdateValve(1.f);
    else if (ValveAngle != ValveTarget) SetActorTickEnabled(true);
}

void ALabDirectToolActor::UpdateValve(float Dt)
{
    ValveAngle = FMath::FInterpConstantTo(ValveAngle,ValveTarget,Dt,450.f);
    Stopcock->SetRelativeRotation(FQuat(ValveAxis,FMath::DegreesToRadians(ValveAngle)));
    if (bCloseAfterTurn && ValveAngle>=90.f) SetValve(false);
    if (ValveAngle == ValveTarget && TailAge<0) SetActorTickEnabled(false);
}

bool ALabDirectToolActor::CanFreeDrop() const
{
    if (Drop.Active || MountedVessel.IsValid() || ClampedTube.IsValid() || FilterSource.IsValid()) return false;
    using K=ELabToolKind;
    return Kind==K::GlassRod || Kind==K::TubeBrush || Kind==K::Thermometer ||
        Kind==K::TestTubeClamp || Kind==K::MetalTongs || Kind==K::TransferPipette ||
        (Kind==K::PowderSpatula && Grams<=0.);
}

void ALabDirectToolActor::BeginDrop(float HeightCm,bool Instant)
{
    if (!CanFreeDrop() || HeightCm<=0.f) return;
    DropBase=GetActorLocation();
    DropCollision=Body->GetCollisionEnabled();
    Drop.Begin(HeightCm);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Footprint->SetVisibility(false);
    AdvanceDrop(0.f,Instant);
    if (Drop.Active) SetActorTickEnabled(true);
}

void ALabDirectToolActor::AdvanceDrop(float Dt,bool Instant)
{
    const double Speed=Drop.Step(Dt,Instant);
    SetActorLocation(DropBase+FVector::UpVector*Drop.Height);
    if (Speed>0.) LabAudio::Play(this,TEXT("/Game/Audio/SFX_GlassClink.SFX_GlassClink"),Drop.ImpactGain(Speed));
    if (!Drop.Active)
    {
        Body->SetCollisionEnabled(DropCollision);
        Footprint->SetVisibility(true);
    }
}

void ALabDirectToolActor::Tick(float Dt)
{
    Super::Tick(Dt);
    // The character drives held tools after grip and dosing. Detached tools
    // finish a released jet here, even if the player picked up another tool.
    if (!GetAttachParentActor() && !GetOwner() && TailAge>=0)
        UpdateStream(nullptr,Dt,GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion);
    if (Drop.Active)
        AdvanceDrop(Dt,GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion);
    bool bKeepTicking = TailAge>=0 || Drop.Active;
    if (Kind == ELabToolKind::TitrationBurette)
    {
        UpdateValve(Dt);
        return;
    }
    if (HasCap() && (CapTravel != (bCapDetached ? 1.f : 0.f) || CapClock < CapReturnEnd))
    {
        UpdateCap(Dt);
        bKeepTicking = true;
    }
    if (bSloshSettling && StockMat && !GetAttachParentActor())
    {
        const bool Quiet = GetGameInstance() && GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion;
        UpdateStockSlosh(Dt, Quiet);
        if (WobblePos.SizeSquared() < 1e-5 && WobbleVel.SizeSquared() < 1e-4)
        {
            WobblePos = WobbleVel = FVector2D::ZeroVector;
            ApplyStockPlane(FVector::UpVector);
            bSloshSettling = false;
        }
        else bKeepTicking = true;
    }
    if (!bKeepTicking) SetActorTickEnabled(false);
}

void ALabDirectToolActor::NotifyPlacementSlosh(float Impulse, bool Quiet)
{
    if (Quiet || !StockMat || StockFillFraction <= 0.f) return;
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    const float Power = FMath::Clamp(Impulse, 0.05f, 1.5f);
    WobbleVel += FVector2D(FMath::Cos(Now * 6.7) * 1.15f + 0.45f, FMath::Sin(Now * 5.3) * 0.95f) * Power;
    if (!GetAttachParentActor())
    {
        bSloshSettling = true;
        SetActorTickEnabled(true);
    }
}

void ALabDirectToolActor::UpdateStockSlosh(float Dt, bool Quiet)
{
    const float PulseSeconds = Kind==ELabToolKind::TubeBrush ? .34f : IsPipette() ? .20f : .135f;
    UsePulse = Quiet ? 0.f : FMath::Max(0.f, UsePulse - Dt/PulseSeconds);
    if (BulbMat)
    {
        const float Pressure=FMath::SmoothStep(0.f,.62f,UsePulse);
        BulbMat->SetScalarParameterValue(TEXT("BulbPressure"),Pressure);
    }
    if (!StockMat || !StockLiquid) return;
    const FTransform Xf = StockLiquid->GetComponentTransform();
    const FVector Loc = Xf.GetLocation();
    const FQuat Rot = Xf.GetRotation();
    const float Step = FMath::Clamp(Dt, 1e-4f, .05f);
    if (!bSloshInit)
    {
        PrevStockLocation = Loc;
        PrevStockVelocity = FVector::ZeroVector;
        PrevStockRotation = Rot;
        bSloshInit = true;
    }
    if (Quiet)
    {
        WobblePos = WobbleVel = FVector2D::ZeroVector;
    }
    else
    {
        const FVector Vel = (Loc - PrevStockLocation) / Step;
        // Ignore teleport spikes (e.g. instant snap on pickup/drop/reset).
        if (Vel.Size() < 450.f)
        {
            const FVector Accel = ((Vel - PrevStockVelocity) / Step).GetClampedToMaxSize(1200.f);
            const FVector LocalAccel = Xf.InverseTransformVectorNoScale(Accel);
            FQuat DeltaQ = PrevStockRotation.Inverse() * Rot;
            DeltaQ.EnforceShortestArcWith(FQuat::Identity);
            FVector Axis;
            float Angle = 0.f;
            DeltaQ.ToAxisAndAngle(Axis, Angle);
            const FVector AngVel = Axis * FMath::Clamp(Angle / Step, -12.f, 12.f);
            // Inertial push opposes bottle acceleration and tilt angular velocity.
            const FVector2D Drive(
                FMath::Clamp(float(-LocalAccel.X * .0016 + AngVel.Y * .12), -2.4f, 2.4f),
                FMath::Clamp(float(-LocalAccel.Y * .0016 - AngVel.X * .12), -2.4f, 2.4f));
            constexpr float Omega = 9.5f;
            constexpr float Damping = 2.f * .24f * Omega;
            const FVector2D Force = Drive * 22.f - (Omega * Omega) * WobblePos - Damping * WobbleVel;
            WobbleVel += Force * Step;
            WobblePos += WobbleVel * Step;
            if (WobblePos.Size() > .34)
            {
                WobblePos = WobblePos.GetSafeNormal() * .34;
                WobbleVel *= .5;
            }
            PrevStockVelocity = Vel;
        }
        else PrevStockVelocity = FVector::ZeroVector;
    }
    PrevStockLocation = Loc;
    PrevStockRotation = Rot;
    const FVector LocalUp = Xf.InverseTransformVectorNoScale(FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
    const FVector TangentX = FVector::VectorPlaneProject(FVector::ForwardVector, LocalUp).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
    const FVector TangentY = FVector::CrossProduct(LocalUp, TangentX).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
    const FVector Tilted = (LocalUp + TangentX * WobblePos.X + TangentY * WobblePos.Y).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
    ApplyStockPlane(Tilted);
}

void ALabDirectToolActor::ApplyStockPlane(const FVector& Up)
{
    if (!StockMat) return;
    const LabVolumePhysics::FStockProfile Profile(StockSizeCm.X,StockSizeCm.Y,bAmberStock);
    const float SurfCm=Profile.PlaneCm(Up.Z,StockFillFraction);
    StockMat->SetVectorParameterValue(TEXT("PlaneUp"), FLinearColor(Up.X, Up.Y, Up.Z));
    StockMat->SetScalarParameterValue(TEXT("FillFraction"), StockFillFraction);
    StockMat->SetScalarParameterValue(TEXT("PhaseFraction"), StockFillFraction);
    StockMat->SetVectorParameterValue(TEXT("LevelOverride"), FLinearColor(SurfCm, SurfCm, 1.f));
}

void ALabDirectToolActor::ReleaseSlosh(bool Instant)
{
    if (BulbMat) BulbMat->SetScalarParameterValue(TEXT("BulbPressure"),0.f);
    if (!StockMat) return;
    if (Instant)
    {
        WobblePos = WobbleVel = FVector2D::ZeroVector;
        bSloshInit = bSloshSettling = false;
        ApplyStockPlane(FVector::UpVector);
        return;
    }
    bSloshInit = false;
    bSloshSettling = true;
    SetActorTickEnabled(true);
}

void ALabDirectToolActor::UpdateCap(float Dt)
{
    const bool Instant=GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion;
    const float Goal=bCapDetached ? 1.f : 0.f;
    CapClock=Instant ? 1.f : CapClock+Dt;
    const float Reach=FMath::SmoothStep(0.f,.20f,CapClock)*(1.f-FMath::SmoothStep(.54f,CapReturnEnd,CapClock));
    ReachWeight=FMath::SmoothStep(0.f,1.f,Reach);
    // Conceal the transfer to the off-hand at contact, never leave the
    // removed cap floating over the neck during the return stroke.
    Cap->SetVisibility(CapTravel<1.f || ReachWeight>.93f);
    if (CapClock<.20f) return;
    if (bCapSound)
    {
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_CapUnscrew.SFX_CapUnscrew"));
        bCapSound=false;
        if (auto* User = Cast<ALabChemistCharacter>(GetAttachParentActor()))
            User->TriggerFeelPulse(0.f, bCapDetached ? -0.22f : 0.22f, 0.16f, 0.5f, bCapDetached ? -1.8f : 1.8f, 0.10f);
    }
    CapTravel=Instant ? Goal : FMath::FInterpConstantTo(CapTravel,Goal,FMath::Min(Dt,CapClock-.2f),2.85f);
    const float T=Twist();
    const double ScaleZ=FMath::Max(.001,FMath::Abs(Body->GetComponentScale().Z));
    const bool bSnuffer=Kind==ELabToolKind::AlcoholLamp;
    const bool bGroundStopper=!bSnuffer && Body->GetStaticMesh() && Body->GetStaticMesh()->GetName().Contains(TEXT("Amber"));
    const double LiftCm=bSnuffer ? 3.2 : bGroundStopper ? 2.8 : 2.45;
    const double SpinRad=bSnuffer ? 0.0 : bGroundStopper ? (T*UE_PI*.22) : (T*UE_PI*1.05);
    FTransform Pose=ClosedCap;
    Pose.AddToTranslation(FVector(0,0,LiftCm*FMath::SmoothStep(bSnuffer ? .05f : .22f,1.f,T)/ScaleZ));
    Pose.SetRotation(ClosedCap.GetRotation()*FQuat(FVector::UpVector,SpinRad));
    Cap->SetRelativeTransform(Pose);
    if (CapTravel==Goal && CapClock>=CapReturnEnd)
    {
        Cap->SetVisibility(!bCapDetached);
        if (Kind==ELabToolKind::AlcoholLamp && CapClear() && !LastTarget.IsValid())
            ShowFlame(FLinearColor(.16f,.42f,1.f),.32f);
        if (!bSloshSettling && TailAge<0) SetActorTickEnabled(false);
    }
}

bool ALabDirectToolActor::IsVented() const
{
    return Collector.IsValid() && Collector->bSealedPlate;
}

bool ALabDirectToolActor::MountOn(ALabVesselActor* Vessel,ALabGasCollectorActor* RestoreCollector)
{
    if (!IsValid(Vessel) || Vessel->bBroken || !Vessel->Sim || !Body->GetStaticMesh() ||
        Vessel->MountedFunnel.IsValid() || Vessel->MountedStopper.IsValid() || Vessel->TubeClamp.IsValid() ||
        MountedVessel.IsValid() || FilterSource.IsValid()) return false;
    const bool Funnel=Kind==ELabToolKind::FilterFunnel;
    if (Funnel ? !Vessel->HasNarrowOpening() : Kind!=ELabToolKind::GasStopper) return false;
    if (!Vessel->Sim->ProtectedAction()) return false;
    ALabGasCollectorActor* Nearest=nullptr;
    if (!Funnel)
    {
        for (TActorIterator<ALabGasCollectorActor> It(GetWorld()); It; ++It)
            if ((!RestoreCollector || RestoreCollector==*It) && !It->SourceVessel.IsValid() &&
                Vessel->GetDistanceTo(*It)<=ALabGasCollectorActor::MaxDistanceCm &&
                (!Nearest || Vessel->GetDistanceTo(*It)<Vessel->GetDistanceTo(Nearest)))
                Nearest=*It;
        if (!Nearest || !Vessel->Sim->SetVesselSealed(Vessel->VesselId,true)) return false;
    }
    const FName Socket=Vessel->Glass->DoesSocketExist(TEXT("mouth")) ? FName(TEXT("mouth")) : NAME_None;
    if (!AttachToComponent(Vessel->Glass,FAttachmentTransformRules::KeepWorldTransform,Socket))
    {
        if (!Funnel) Vessel->Sim->SetVesselSealed(Vessel->VesselId,false);
        return false;
    }
    const FVector Mouth=Vessel->MouthPosition();
    const FBox Box=Body->GetStaticMesh()->GetBoundingBox();
    FVector Seat=Box.GetCenter();
    // The funnel stem ends at 65 mm. The stopper FBX includes the entire
    // bent delivery line, so seat the tapered plug instead of the box centre.
    Seat.Z=Box.Min.Z+Box.GetSize().Z*(Funnel ? 78./114. : 125./183.);
    FRotator Facing=FRotator::ZeroRotator;
    if (!Funnel)
    {
        const bool AlongX=Box.GetSize().X>Box.GetSize().Y;
        const int32 Axis=AlongX ? 0 : 1;
        const FVector LocalOutlet=Body->DoesSocketExist(TEXT("outlet")) ?
            Body->GetSocketTransform(TEXT("outlet"),RTS_Component).GetLocation() : Box.Max;
        const bool Positive=LocalOutlet[Axis]>Box.GetCenter()[Axis];
        const double Offset=Box.GetSize()[Axis]*18./244.;
        Seat[Axis]=Positive ? Box.Min[Axis]+Offset : Box.Max[Axis]-Offset;
        if (Nearest)
            Facing.Yaw=(Nearest->GasJar->Bounds.Origin-Mouth).Rotation().Yaw-(AlongX ? 0. : 90.)-(Positive ? 0. : 180.);
    }
    SetActorLocationAndRotation(Mouth-Facing.RotateVector(Seat*GetActorScale3D()),Facing);
    MountedVessel=Vessel;
    Footprint->SetVisibility(false);
    Body->SetCastShadow(true);
    // The stopper hull spans the entire curved delivery line. Leave the
    // collector targetable through it and use the flask to remove the plug.
    Body->SetCollisionEnabled(Funnel ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    if (Funnel) Vessel->MountedFunnel=this;
    else
    {
        Vessel->MountedStopper=this;
        Collector=Nearest;
        if (!Nearest->ConnectSource(Vessel)) { ResetTool(); return false; }
    }
    if (!RestoreCollector) Clink();
    return true;
}

void ALabDirectToolActor::FitDeliveryLine(const FVector& JarMouth, bool bInverted, bool bVented)
{
    if (!DeliveryMat || !Body->DoesSocketExist(TEXT("outlet"))) return;
    // The upturned submerged tip sits below the porcelain shelf. For upright
    // collection raise the elbow above the lip. Withdraw it when plating.
    FVector Target=JarMouth+FVector(0.,0.,bInverted ? -2.4 : 2.1);
    if (bVented) Target-=(JarMouth-GetActorLocation()).GetSafeNormal2D()*5.4;
    const FVector Shift=Target-Body->GetSocketLocation(TEXT("outlet"));
    DeliveryMat->SetVectorParameterValue(TEXT("TubeShift"),FLinearColor(Shift.X,Shift.Y,Shift.Z));
    DeliveryMat->SetScalarParameterValue(TEXT("TubeLift"),FMath::Max(0.,Shift.Z));
    Body->SetBoundsScale(1.+Shift.Size()/12.);
}

FVector ALabDirectToolActor::FunnelMouth() const
{
    const FBox Box=Body->Bounds.GetBox();
    return FVector(Box.GetCenter().X,Box.GetCenter().Y,Box.Max.Z);
}

bool ALabDirectToolActor::ClampTube(ALabVesselActor* Tube)
{
    if (Kind!=ELabToolKind::TestTubeClamp || ClampedTube.IsValid() || !IsValid(Tube) || Tube->bBroken ||
        Tube->RackNumber<=0 || Tube->TubeClamp.IsValid() || Tube->MountedFunnel.IsValid() ||
        Tube->MountedStopper.IsValid() || !Tube->Sim || !Tube->Sim->ProtectedAction()) return false;
    TubeHomeTransform=Tube->GetActorTransform();
    TubeCollision=Tube->Glass->GetCollisionEnabled();
    const FName Socket=Body->DoesSocketExist(TEXT("tube")) ? FName(TEXT("tube")) : NAME_None;
    if (!Tube->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Socket)) return false;
    ClampedTube=Tube;
    Tube->TubeClamp=this;
    Tube->Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Tube->Footprint->SetVisibility(false);
    const auto FpMode=Body->FirstPersonPrimitiveType;
    if (FpMode!=EFirstPersonPrimitiveType::None)
        for (auto* VPart:{Tube->Glass.Get(),Tube->Fluid.Get(),Tube->Precipitate.Get(),Tube->WaterLine.Get(),Tube->PhaseLine.Get()})
            if (VPart) VPart->SetFirstPersonPrimitiveType(FpMode);
    Tube->SetActorRotation(Body->GetComponentQuat());
    const FVector Jaw=Socket.IsNone() ? GetActorLocation()+GetActorQuat().RotateVector(FVector(7.05,0,.8)) :
        Body->GetSocketLocation(Socket);
    const UStaticMesh* GlassMesh=Tube->Glass->GetStaticMesh();
    if (GlassMesh)
    {
        const FBox Box=GlassMesh->GetBoundingBox();
        const FVector Grip=Box.GetCenter()+FVector(0,0,.22*Box.GetSize().Z);
        Tube->SetActorLocation(Jaw-Tube->GetActorQuat().RotateVector(Grip*Tube->GetActorScale3D()));
    }
    Clink();
    return true;
}

void ALabDirectToolActor::ReleaseBurner()
{
    if (HeatingBurner.IsValid()) HeatingBurner->StopUse();
    HeatingBurner.Reset();
}

void ALabDirectToolActor::ReturnTube()
{
    ReleaseBurner();
    if (auto* Tube=ClampedTube.Get())
    {
        for (auto* VPart:{Tube->Glass.Get(),Tube->Fluid.Get(),Tube->Precipitate.Get(),Tube->WaterLine.Get(),Tube->PhaseLine.Get()})
            if (VPart) VPart->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
        Tube->TubeClamp.Reset();
        Tube->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        Tube->SetActorTransform(TubeHomeTransform,false,nullptr,ETeleportType::TeleportPhysics);
        Tube->Glass->SetCollisionEnabled(TubeCollision);
        Tube->Footprint->SetVisibility(true);
    }
    ClampedTube.Reset();
}

void ALabDirectToolActor::PositionTube(ALabDirectToolActor* Burner,bool ReducedMotion)
{
    auto* Tube=ClampedTube.Get();
    if (!Tube || !Burner || !Burner->IsHeatSource()) return;
    const UStaticMesh* Mesh=Tube->Glass->GetStaticMesh();
    if (!Mesh) return;
    const FBox Box=Mesh->GetBoundingBox();
    const FVector Bottom(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z);
    const FVector Tip=Burner->FlameMesh->Bounds.Origin+FVector(0,0,Burner->FlameMesh->Bounds.BoxExtent.Z*.65);
    // Keep the tube coaxial with the jaws, independent of camera pitch.
    const FVector Handle=Body->DoesSocketExist(TEXT("tube")) ?
        Body->GetSocketTransform(TEXT("tube"),RTS_Component).GetLocation() : FVector::ForwardVector;
    const double Yaw=GetActorRotation().Yaw;
    const FQuat Tilt=FRotator(0.,Yaw+Handle.Rotation().Yaw,ReducedMotion ? 12. : 45.).Quaternion()*
        FRotator(0.,-Handle.Rotation().Yaw,0.).Quaternion();
    const FVector Anchor=Tube->Glass->Bounds.Origin;
    const FQuat Delta=Tilt*Tube->GetActorQuat().Inverse();
    SetActorLocationAndRotation(Anchor+Delta.RotateVector(GetActorLocation()-Anchor),Delta*GetActorQuat());
    const FVector Shift=Tip-Tube->GetActorTransform().TransformPosition(Bottom);
    AddActorWorldOffset(Shift);
}

bool ALabDirectToolActor::IsHeatSource() const
{
    return Kind==ELabToolKind::BunsenBurner || (Kind==ELabToolKind::AlcoholLamp && CapClear());
}

void ALabDirectToolActor::ShowFlame(FLinearColor RGB,float Intensity)
{
    if (Intensity<=0)
    {
        FlameMesh->SetVisibility(false);
        FlameVfx->SetVisibility(false);
        if (FlameVfx->IsActive()) FlameVfx->DeactivateImmediate();
        return;
    }
    const auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const bool Fast=GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>()->ActiveTier<=ELabGraphicsTier::Balanced_BakedSSR;
    const float Motion=Sim->Profile.bReducedMotion ? 0.f : 1.f;
    if (FlameMat)
    {
        FlameMat->SetScalarParameterValue(TEXT("Motion"),Motion);
        FlameMat->SetVectorParameterValue(TEXT("FlameRGB"),RGB);
        FlameMat->SetScalarParameterValue(TEXT("FlameIntensity"),Intensity*.78f);
    }
    FlameMesh->SetVisibility(true);
    if (FlameVfx->GetAsset())
    {
        FlameVfx->SetVisibility(true);
        FlameVfx->SetVariableBool(TEXT("User.FastPath"),Fast);
        FlameVfx->SetVariableFloat(TEXT("User.Motion"),Motion);
        FlameVfx->SetVariableFloat(TEXT("User.EmissionHz"),Fast ? 22.f : 64.f);
        FlameVfx->SetVariableLinearColor(TEXT("User.FlameRGB"),RGB);
        FlameVfx->SetVariableFloat(TEXT("User.FlameIntensity"),Intensity);
        if (!FlameVfx->IsActive()) FlameVfx->Activate();
    }
}

bool ALabDirectToolActor::CanSelectSource(const ALabVesselActor* Vessel)
{
    return IsValid(Vessel) && Vessel->Sim && !Vessel->bBroken && !Vessel->MountedStopper.IsValid() &&
        Vessel->Visual.LiquidVolumeLitres>0 && Vessel->Visual.SolidVolumeLitres<=0 &&
        Vessel->Visual.PrecipitateHeightM<=0 && !Vessel->Sim->IsUnidentified(Vessel->VesselId);
}

void ALabDirectToolActor::Use(ALabVesselActor* Vessel, float Dt, bool First)
{
    auto* Holder=Cast<ALabChemistCharacter>(Kind==ELabToolKind::TitrationBurette ? GetOwner() : GetAttachParentActor());
    AActor* Aim=Holder ? Holder->GetLookedAtActor() : nullptr;
    if (Kind==ELabToolKind::TestTubeClamp)
    {
        auto* Burner=Cast<ALabDirectToolActor>(Aim);
        if (Burner!=HeatingBurner.Get()) ReleaseBurner();
        if (!ClampedTube.IsValid() || !Burner || !Burner->IsHeatSource()) { ReleaseBurner(); return; }
        HeatingBurner=Burner;
        Burner->Use(ClampedTube.Get(),Dt,First);
        return;
    }
    if (Kind==ELabToolKind::GasStopper) return;
    if (auto* Trap=Cast<ALabGasCollectorActor>(Aim); !Vessel && Trap && IsHeatSource())
    {
        if (LastSplint.Get()!=Trap)
        {
            StopUse();
            ShowFlame(FLinearColor(.15f,.55f,1.f),.8f);
            if (Trap->TestSplint(this)) LastSplint=Trap;
        }
        return;
    }
    LastSplint.Reset();
    if (Kind==ELabToolKind::AlcoholLamp && !CapClear()) return;
    if (Vessel && Vessel->MountedStopper.IsValid()) { StopUse(); return; }
    if (!IsValid(Vessel) || Vessel->bBroken || !Vessel->Sim) { StopUse(); return; }
    if (Kind != ELabToolKind::DigitalPhProbe && HasCap() && !CapClear()) return;
    auto* Sim = Vessel->Sim.Get();
    const int32 Id = Vessel->VesselId;
    Sim->AnalysisVessel=Id;
    const float Gain = LabAudio::Curve(Sim->GetMasterVolume())*LabAudio::Curve(Sim->GetSfxVolume())*(Sim->ActiveHazards ? .38f : .78f);
    const bool Start = First || LastTarget.Get()!=Vessel;
    LastTarget = Vessel;
    if (!Sim->ProtectedAction()) { StopUse(); return; }
    switch (Kind)
    {
    case ELabToolKind::DigitalPhProbe:
        if (Start)
        {
            LabAudio::Play(this,TEXT("/Game/Audio/SFX_PhBeep.SFX_PhBeep"));
            if (Vessel->Visual.LiquidVolumeLitres>0) Vessel->NotifyPourImpact(FLinearColor::White,.16f,false);
            if (Holder) Holder->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
        }
        Reading = Vessel->Visual.Ph;
        if (Vessel->Visual.LiquidVolumeLitres>0) Sim->ConfirmLesson(16);
        break;
    case ELabToolKind::Thermometer:
        if (Start)
        {
            LabAudio::Play(this,TEXT("/Game/Audio/SFX_PhBeep.SFX_PhBeep"));
            if (Vessel->Visual.LiquidVolumeLitres>0) Vessel->NotifyPourImpact(FLinearColor::White,.15f,false);
            if (Holder) Holder->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
        }
        Reading = Vessel->Visual.TemperatureC;
        if (Vessel->Visual.LiquidVolumeLitres>0) Sim->ConfirmLesson(18);
        break;
    case ELabToolKind::GlassRod:
        if (Vessel->Visual.LiquidVolumeLitres > 0)
        {
            Vessel->ManualStirTime = .2f;
            if (Start)
            {
                StirPhase = 0.f;
                Clink();
                Vessel->NotifyPourImpact(FLinearColor::White,.22f,false);
                if (Holder) Holder->TriggerFeelPulse(0.f,.18f,-.15f,.6f,.8f,.09f);
            }
            else if (Dt > 0.f)
            {
                StirPhase += Dt;
                if (StirPhase >= .45f)
                {
                    StirPhase = 0.f;
                    Vessel->NotifyPourImpact(FLinearColor::White,.15f,false);
                }
            }
        }
        break;
    case ELabToolKind::TransferPipette:
        if (Sim->Mode != ELabMode::ChaosSandbox && !Sim->Profile.bTransferPipette) break;
        // Move one calibrated aliquot from the clear phase. The two vessels
        // change together, so a failed destination never loses a sample.
        [[fallthrough]];
    case ELabToolKind::FilterFunnel:
        if (First)
        {
            if (!FilterSource.IsValid() || FilterSource.Get()==Vessel)
            {
                if (FilterSource.Get()==Vessel) FilterSource.Reset();
                else if (Vessel->Visual.LiquidVolumeLitres > 0)
                {
                    FilterSource = Vessel;
                    if (Kind==ELabToolKind::TransferPipette) UsePulse=1.f;
                }
                Clink();
            }
            else if ((Kind != ELabToolKind::TransferPipette ||
                      (FilterSource->Visual.SolidVolumeLitres <= 0 && FilterSource->Visual.PrecipitateHeightM <= 0)) &&
                     Sim->Filter(FilterSource->VesselId,Id,Kind==ELabToolKind::TransferPipette ? 5. : Flow,
                                 Kind==ELabToolKind::TransferPipette))
            {
                if (Kind==ELabToolKind::TransferPipette)
                {
                    const auto A=FilterSource->Visual.AbsorbanceRGB;
                    const FLinearColor Tint(FMath::Exp(-A.R),FMath::Exp(-A.G),FMath::Exp(-A.B));
                    StartStream(Vessel,Tint,false,.38f);
                    UsePulse=1.f;
                }
                FilterSource.Reset();
                Sim->ConfirmLesson(Kind==ELabToolKind::TransferPipette ? 7 : 8);
                LabAudio::Play(this,TEXT("/Game/Audio/SFX_DropDrip.SFX_DropDrip"));
                if (Holder) Holder->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
            }
            else if (auto* User = Cast<ALabChemistCharacter>(GetAttachParentActor()))
                User->Status(TEXT("Unavailable"));
        }
        break;
    case ELabToolKind::Colorimeter:
        if (Sim->Mode == ELabMode::ChaosSandbox || Sim->Profile.bColorimeter)
        {
            const auto& A = Vessel->Visual.AbsorbanceRGB;
            Absorbance = FVector(A.R,A.G,A.B);
            Sim->LastReading = A;
            if (Vessel->Visual.LiquidVolumeLitres>0) Sim->ConfirmLesson(17);
            if (Start)
            {
                LabAudio::Play(this,TEXT("/Game/Audio/SFX_PhBeep.SFX_PhBeep"));
                if (Holder) Holder->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
            }
        }
        break;
    case ELabToolKind::AlcoholLamp:
    case ELabToolKind::BunsenBurner:
        if (Sim->Ignite(Id))
        {
            if (!Sim->Profile.bClassroom)
            {
                Vessel->BlastTime = .75f;
                LabAudio::Play(Vessel,TEXT("/Game/Audio/SFX_Blast.SFX_Blast"));
                if (Holder) Holder->TriggerFeelEvent(uint8(ELabFeelTier::Large),true);
            }
            Vessel->IncidentAlarmSeconds=2.f;
            StopUse();
            return;
        }
        if (Sim->Heat(Id, Watts, Dt))
        {
            Vessel->HeatTime = .12f;
            if (Dt>0 && Vessel->Visual.LiquidVolumeLitres>0) Sim->ConfirmLesson(19);
            LabAudio::Loop(Continuous,Gain);
            FLinearColor RGB;
            float Intensity = 0;
            if (!Sim->TestFlame(Id,RGB,Intensity) || Intensity <= 0)
            {
                RGB = FLinearColor(.15f,.55f,1.f);
                Intensity = 1.f;
            }
            ShowFlame(RGB,Intensity);
        }
        else StopUse();
        break;
    case ELabToolKind::PowderJar:
    case ELabToolKind::AlkaliJar:
        if (First && Sim->Dispense(Id,Chemical,Grams,true))
        {
            const FLinearColor Tint=Sim->GetStockTint(Chemical);
            StartStream(Vessel,Tint,true,.38f);
            bStockChanged = Sim->Available(Chemical)>=0;
            Clink();
            if (auto* User = Cast<ALabChemistCharacter>(GetAttachParentActor()))
            {
                User->Status(FString::Printf(TEXT("+ %.3f g  ·  %s"),Grams,*DisplayLabel));
                User->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
            }
        }
        else if (First)
        {
            if (auto* User = Cast<ALabChemistCharacter>(GetAttachParentActor()))
                User->Status(TEXT("Insufficient"));
        }
        break;
    case ELabToolKind::TubeBrush:
        if (First && Vessel->RackNumber>0 && Vessel->ResetVessel())
        {
            Sim->ConfirmLesson(15);
            UsePulse = 1.f;
            Clink();
            if (auto* User=Cast<ALabChemistCharacter>(GetAttachParentActor()))
            {
                User->Status(TEXT("Washed"));
                User->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
            }
        }
        break;
    case ELabToolKind::MetalTongs:
        if (First)
        {
            if (Sim->Dispense(Id,Chemical,Grams,true))
            {
                const FLinearColor Tint=Sim->GetStockTint(Chemical);
                StartStream(Vessel,Tint,true,.34f);
                Vessel->NotifyPourImpact(Tint,.72f,true);
                bStockChanged = Sim->Available(Chemical)>=0;
                UsePulse = 1.f;
                Clink();
                if (Holder)
                {
                    Holder->Status(FString::Printf(TEXT("+ %.3f g  ·  %s"),Grams,*SampleLabel));
                    Holder->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
                }
                ClearSample();
            }
            else if (Holder)
            {
                Holder->Status(TEXT("Insufficient"));
            }
        }
        break;
    case ELabToolKind::PowderSpatula:
    case ELabToolKind::WeighingBoat:
        if (First && Grams > 0 && (Kind==ELabToolKind::PowderSpatula ||
            Sim->Mode == ELabMode::ChaosSandbox || Sim->HasEquipment(ELabEquipment::AnalyticalScale)))
        {
            if (Sim->Dispense(Id,Chemical,Grams,true,bMilled))
            {
                const FLinearColor Tint=Sim->GetStockTint(Chemical);
                StartStream(Vessel,Tint,true,.38f);
                bStockChanged = Sim->Available(Chemical)>=0;
                ClearSample();
                Clink();
                if (Holder) Holder->TriggerFeelEvent(uint8(ELabFeelTier::Small),false);
            }
            else if (auto* User = Cast<ALabChemistCharacter>(GetAttachParentActor()))
                User->Status(TEXT("Insufficient"));
        }
        break;
    default:
        const bool Instrument=Kind==ELabToolKind::TitrationBurette || Kind==ELabToolKind::GraduatedPipette;
        const bool FromVessel=Instrument && Chemical.IsEmpty();
        if (FromVessel && !FilterSource.IsValid())
        {
            // Select a prepared sample. Each subsequent aliquot is transferred
            // atomically by ChemSimCore and cannot exceed the remaining volume.
            if (First && CanSelectSource(Vessel))
            {
                FilterSource=Vessel;
                const auto A=Vessel->Visual.AbsorbanceRGB;
                StockTint=FLinearColor(FMath::Exp(-A.R),FMath::Exp(-A.G),FMath::Exp(-A.B));
                UsePulse=1.f;
                Clink();
                if (Holder) Holder->Status(TEXT("SourceReady"));
            }
            else if (First && Holder) Holder->Status(TEXT("ChooseSource"));
            break;
        }
        if (FromVessel && (FilterSource.Get()==Vessel || FilterSource->bBroken ||
            FilterSource->MountedStopper.IsValid() || Sim->IsUnidentified(FilterSource->VesselId))) break;
        // Accumulate whole burette drops. Holding the button cannot leave a
        // fractional drop that makes the endpoint unreachable by single clicks.
        double Amount = Flow*Dt;
        const bool Spill=Kind==ELabToolKind::ReagentBottle && Flow>8.f &&
            Vessel->HasNarrowOpening() && !Vessel->MountedFunnel.IsValid();
        const double Stock=Spill ? Sim->Available(Chemical) : -1.;
        const double Drawn=Stock>=0 ? FMath::Min(Stock,Amount) : Amount;
        if (Spill) Amount=Drawn*.70;
        if (Kind == ELabToolKind::TitrationBurette)
        {
            if (First) PendingMl = .05;
            else PendingMl += Amount;
            Amount = .05 * FMath::FloorToInt(PendingMl/.05 + 1e-8);
            if (Amount <= 0) break;
            PendingMl = FMath::Max(0.,PendingMl-Amount);
        }
        if (FromVessel ? Sim->Filter(FilterSource->VesselId,Id,Amount,true) :
            Sim->Dispense(Id,Chemical,Amount,false,false,Instrument))
        {
            if (Amount>0)
            {
                if (Spill)
                {
                    // Dispense debits only the accepted volume. Charge lost stock
                    // after success, including a final partially full bottle.
                    if (Stock>=0) Sim->Profile.Stock.Add(Sim->StockKey(Chemical),FMath::Max(0.,Stock-Drawn));
                    const double Now=GetWorld()->GetTimeSeconds();
                    if (Now>=NextSpillWarning)
                    {
                        if (auto* User=Cast<ALabChemistCharacter>(GetAttachParentActor()))
                            User->Status(TEXT("FunnelSpillWarn"));
                        NextSpillWarning=Now+2.5;
                    }
                }
                StartStream(Vessel,StockTint,false,Kind==ELabToolKind::TitrationBurette ? .13f : Dt+.035f);
                if (Kind==ELabToolKind::TitrationBurette || Kind==ELabToolKind::GraduatedPipette)
                {
                    UsePulse=Kind==ELabToolKind::GraduatedPipette ? FMath::Max(UsePulse,.75f) : (First ? 1.f : UsePulse);
                    if (First && Holder) Holder->TriggerFeelPulse(0.f,0.f,-.14f,.45f,0.f,.08f);
                }
            }
            if (Holder && Chemical==TEXT("water") && Amount>0)
                Holder->OnWaterDispensed(Vessel);
            bStockChanged = Sim->Available(Chemical)>=0;
            if (Kind==ELabToolKind::TitrationBurette && Amount>0) Sim->ConfirmLesson(11);
            SetValve(true);
            if (Kind == ELabToolKind::ReagentBottle) LabAudio::Loop(Continuous,Gain);
            else if (Start) LabAudio::Play(this,TEXT("/Game/Audio/SFX_DropDrip.SFX_DropDrip"));
        }
        else
        {
            StopUse();
            if (Holder && Vessel->Visual.LiquidVolumeLitres * 1000 + Amount > Vessel->CapacityMl + 1.e-6)
                Holder->Status(TEXT("VesselFull"));
        }
    }
}

bool ALabDirectToolActor::Restock(const FString& Key,const FString& Label)
{
    auto* Material=CabinetLabels.FindRef(Key).Get();
    const int32 Index=Body->GetMaterialIndex(TEXT("PaperLabel_UV"));
    if (!Material || Index==INDEX_NONE || GetAttachParentActor() || !HasCap() || !Chemical.IsEmpty()) return false;
    ResetTool();
    Chemical=Key;
    DisplayLabel=Label;
    Body->SetMaterial(Index,Material);
    StockTint=GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->GetStockTint(Key);
    if (StockMat) StockMat->SetVectorParameterValue(TEXT("StockRGB"),StockTint);
    Body->SetVisibility(true);
    Footprint->SetVisibility(true);
    Cap->SetVisibility(true);
    StockLiquid->SetVisibility(StockMat!=nullptr);
    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    SetActorTickEnabled(true);
    return true;
}

void ALabDirectToolActor::ResetTool()
{
    if (DeliveryMat)
    {
        DeliveryMat->SetVectorParameterValue(TEXT("TubeShift"),FLinearColor::Black);
        DeliveryMat->SetScalarParameterValue(TEXT("TubeLift"),0.f);
        Body->SetBoundsScale(1.f);
    }
    Drop={};
    StopUse();
    HideStream();
    ReturnTube();
    if (auto* Vessel=MountedVessel.Get())
    {
        if (Vessel->MountedFunnel.Get()==this) Vessel->MountedFunnel.Reset();
        if (Vessel->MountedStopper.Get()==this)
        {
            Vessel->MountedStopper.Reset();
            if (Collector.IsValid() && Collector->SourceVessel.Get()==Vessel) Collector->DisconnectSource();
            else if (Vessel->Sim) Vessel->Sim->SetVesselSealed(Vessel->VesselId,false);
        }
    }
    Collector.Reset();
    MountedVessel.Reset();
    NextSpillWarning=0;
    FilterSource.Reset();
    Reading = -1;
    Absorbance = FVector::ZeroVector;
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    if (Kind==ELabToolKind::TitrationBurette)
    {
        SetOwner(nullptr);
        bCloseAfterTurn=false;
        ValveTarget=0.f;
        UpdateValve(1.f);
        BuretteBase->SetRelativeLocation(FVector::ZeroVector);
    }
    SetActorTransform(StartingPose,false,nullptr,ETeleportType::TeleportPhysics);
    if (Kind==ELabToolKind::TitrationBurette)
    {
        const FVector Center=BuretteBase->Bounds.Origin;
        Footprint->SetWorldLocation(FVector(Center.X,Center.Y,StartingPose.GetLocation().Z+.035));
    }
    Body->SetCollisionEnabled(InitialCollision);
    Body->SetCastShadow(true);
    Footprint->SetVisibility(true);
    // Reset and restock may interrupt either half of an uncapping animation.
    // Close the old container immediately before changing its label and stock.
    if (HasCap())
    {
        CapTravel=ReachWeight=0.f;
        CapClock=1.f;
        bCapDetached=bCapSound=false;
        Cap->SetSimulatePhysics(false);
        Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Cap->SetRelativeTransform(ClosedCap);
        Cap->SetVisibility(true);
    }
    if (Kind==ELabToolKind::WeighingBoat || Kind==ELabToolKind::PowderSpatula || Kind==ELabToolKind::MetalTongs)
        ClearSample();
    if (Kind==ELabToolKind::TitrationBurette || Kind==ELabToolKind::GraduatedPipette)
    {
        Chemical.Reset();
        SampleLabel.Reset();
        StockTint=FLinearColor::White;
    }
    if (!SlotType.IsEmpty())
    {
        Chemical.Reset();
        DisplayLabel.Reset();
        SetActorEnableCollision(false);
        SetActorHiddenInGame(true);
        Body->SetVisibility(false,true);
        SetActorTickEnabled(false);
    }
    Grams = InitialGrams;
    Flow = InitialFlow;
    StirPhase = UsePulse = 0.f;
    if (BulbMat) BulbMat->SetScalarParameterValue(TEXT("BulbPressure"),0.f);
    WobblePos = WobbleVel = FVector2D::ZeroVector;
    bSloshInit = bSloshSettling = false;
    if (StockMat)
    {
        ApplyStockPlane(FVector::UpVector);
    }
}

void ALabDirectToolActor::Clink()
{
    LabAudio::Play(this,TEXT("/Game/Audio/SFX_GlassClink.SFX_GlassClink"));
}

void ALabDirectToolActor::StopUse()
{
    ReleaseStream();
    if (bStockChanged && LastTarget.IsValid() && LastTarget->Sim)
        LastTarget->Sim->SaveProfile();
    bStockChanged = false;
    PendingMl = 0;
    SetValve(false);
    LastTarget.Reset();
    LastSplint.Reset();
    ReleaseBurner();
    LabAudio::Loop(Continuous,0);
    if (Kind==ELabToolKind::AlcoholLamp && CapClear()) ShowFlame(FLinearColor(.16f,.42f,1.f),.32f);
    else ShowFlame(FLinearColor::Black,0);
}
