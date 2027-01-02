#include "LabDirectToolActor.h"
#include "LabScalabilitySubsystem.h"
#include "LabVesselActor.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

FVector ALabDirectToolActor::OutletPosition(bool Quiet) const
{
    const FBox Bounds=Body->GetStaticMesh()->GetBoundingBox();
    FVector Local=Bounds.GetCenter();
    Local.Z=Bounds.Min.Z;
    if (Kind==ELabToolKind::MetalTongs) Local.X=Bounds.Min.X+.68*Bounds.GetSize().X;
    if (HasCap() || Kind==ELabToolKind::WeighingBoat) Local.Z=Bounds.Max.Z;
    FVector Start=Body->GetComponentTransform().TransformPosition(Local);
    if (HasCap())
    {
        const FVector Down=FVector::VectorPlaneProject(FVector::DownVector,Body->GetUpVector()).GetSafeNormal();
        // Inner rim radii of the four neck profiles from the glassware export.
        const double Radius=Kind==ELabToolKind::PowderJar ? 3.2 : Kind==ELabToolKind::AlkaliJar ? 2.6 :
            Body->GetStaticMesh()->GetName().Contains(TEXT("Amber")) ? 1.3 : 1.9;
        // Begin inside the 18 mm neck so the jet remains continuous through
        // the transparent lip, including at oblique viewing angles.
        Start+=Down*Radius;
        if (Kind==ELabToolKind::ReagentBottle && !Quiet)
            Start-=Body->GetUpVector()*1.35;
    }
    if (Kind==ELabToolKind::TitrationBurette)
        Start=Body->DoesSocketExist(TEXT("Outlet")) ? Body->GetSocketLocation(TEXT("Outlet")) :
            Stopcock->GetComponentLocation()-Body->GetUpVector()*3.7;
    if (Kind==ELabToolKind::PowderSpatula && SampleMesh->GetStaticMesh()) Start=SampleMesh->GetComponentLocation();
    return Start;
}

void ALabDirectToolActor::HideStream()
{
    if (StreamMesh) StreamMesh->SetVisibility(false);
    if (PourDroplets && PourDroplets->IsActive()) PourDroplets->DeactivateImmediate();
    StreamTarget.Reset();
    BurettePulses.Reset();
    StreamAge=StreamLife=0;
    TailAge=-1;
}

void ALabDirectToolActor::ReleaseStream()
{
    if (TailAge>=0) return;
    if (!StreamTarget.IsValid() || bPowderStream || (StreamAge<=0 && !bDropStream))
    {
        HideStream();
        return;
    }
    // A press and release may both arrive before the next game tick.
    if (StreamAge<=0 && Body->GetStaticMesh()) JetSource=OutletPosition(false);
    TailAge=StreamLife=0;
    SetActorTickEnabled(true);
}

void ALabDirectToolActor::StartStream(ALabVesselActor* Target,FLinearColor Tint,bool Powder,float Duration)
{
    if (!StreamMesh)
    {
        auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_LabPourStream.M_LabPourStream"));
        auto* Fast=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_LabPourStream_Fast.M_LabPourStream_Fast"));
        if (!Base || !Fast) return;
        StreamMaterial=UMaterialInstanceDynamic::Create(Base,this);
        StreamFastMaterial=UMaterialInstanceDynamic::Create(Fast,this);
        StreamMesh=NewObject<UProceduralMeshComponent>(this);
        StreamMesh->ComponentTags.Add(TEXT("PourFX"));
        StreamMesh->SetAbsolute(true,true,true);
        StreamMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        StreamMesh->SetGenerateOverlapEvents(false);
        StreamMesh->SetCanEverAffectNavigation(false);
        StreamMesh->SetCastShadow(false);
        StreamMesh->SetVisibility(false);
        StreamMesh->SetBoundsScale(1.12f);
        StreamMesh->RegisterComponent();
    }
    const bool Drops=!Powder && (Flow<.3f || Kind==ELabToolKind::GraduatedPipette ||
        Kind==ELabToolKind::TransferPipette || Kind==ELabToolKind::TitrationBurette);
    if (StreamTarget.Get()!=Target || TailAge>=0 || bPowderStream!=Powder || bDropStream!=Drops)
        HideStream();
    StreamTint=Tint;
    StreamTarget=Target;
    StreamLife=Duration;
    bPowderStream=Powder;
    bDropStream=Drops;
    JetFlow=FMath::Max(Flow,.05f);
    // Only successful 0.05 mL dispensing events seed burette drops. Rapid
    // events share a visible bead when their projected separation is tiny.
    if (Kind==ELabToolKind::TitrationBurette &&
        (BurettePulses.IsEmpty() || StreamAge-BurettePulses.Last()>=.039f))
        BurettePulses.Add(StreamAge);
}

void ALabDirectToolActor::UpdateStream(ALabVesselActor* Target,float Dt,bool Quiet)
{
    if (!StreamMesh || (!StreamTarget.IsValid() && !StreamTarget.IsStale())) return;
    ALabVesselActor* Receiver=StreamTarget.Get();
    if (!Receiver || Receiver->bBroken || !Body->GetStaticMesh())
    {
        HideStream();
        return;
    }
    if (TailAge<0 && (Target!=Receiver || StreamLife<=0 || (HasCap() && !CapClear())))
    {
        ReleaseStream();
        if (TailAge<0) return;
    }
    const float PreviousAge=StreamAge;
    const float PreviousTailAge=TailAge;
    StreamAge+=Dt;
    if (TailAge>=0) TailAge+=Dt;
    else
    {
        StreamLife-=Dt;
        JetSource=OutletPosition(Quiet);
    }
    constexpr float HeadTime=.11f, TailTime=.14f;
    const bool Fast=GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>()->NeedsSkyFill();
    auto* Mat=Fast ? StreamFastMaterial.Get() : StreamMaterial.Get();
    if (StreamMesh->GetMaterial(0)!=Mat) StreamMesh->SetMaterial(0,Mat);
    // Light reflected from fresh crystal faces keeps dark grains readable
    // against the slate. Keep the catalog tint for the actual surface impact.
    // Temporal upscaling blends rapidly moving, isolated crystal faces into
    // the background. Keep enough covered pixels to retain their highlights.
    const FLinearColor Grain=FMath::Lerp(StreamTint,FLinearColor::White,.16f)*(Fast ? 1.f : 1.7f);
    Mat->SetVectorParameterValue(TEXT("StreamTint"),bPowderStream ? Grain : StreamTint);
    Mat->SetScalarParameterValue(TEXT("Powder"),bPowderStream ? 1.f : 0.f);
    Mat->SetScalarParameterValue(TEXT("Motion"),Quiet ? 0.f : 1.f);
    const int32 Layer=Receiver->Fluid->TranslucencySortPriority+2;
    if (StreamMesh->TranslucencySortPriority!=Layer) StreamMesh->SetTranslucentSortPriority(Layer);
    FVector End=Receiver->SurfaceCenter;
    if (Receiver->Visual.LiquidVolumeLitres<=0 || End.IsNearlyZero()) End=Receiver->GetActorLocation()+FVector(0,0,.4);
    const auto* Funnel=Receiver->MountedFunnel.Get();
    if (Funnel) End=Funnel->FunnelMouth();
    Mat->SetScalarParameterValue(TEXT("SurfaceZ"),End.Z);
    const double DropCm=JetSource.Z-End.Z;
    if (DropCm<=.01)
    {
        HideStream();
        return;
    }
    // The valve releases from rest. A bottle jet's initial downward speed
    // would skip the 2.5 cm air gap on a slow frame. Keep the drop on axis.
    const bool Burette=Kind==ELabToolKind::TitrationBurette;
    const double DripTime=Burette ? FMath::Sqrt(2.*DropCm/981.) : .16;
    const bool Finished=TailAge>=(bDropStream ? DripTime : TailTime+.065f);
    // Local coordinates in cm, with gravity along -Z. Lateral motion ends
    // at the glass mouth so the jet cannot cross a narrow neck below it.
    StreamMesh->SetWorldLocation(End);
    const FVector Origin=JetSource-End;
    const double Rim=Funnel ? End.Z : Receiver->MouthPosition().Z;
    const double Mouth=FMath::Clamp((JetSource.Z-Rim)/DropCm,.01,1.);
    const double MouthTime=2.*Mouth/(.4+FMath::Sqrt(.16+2.4*Mouth));
    auto Path=[&](double T)
    {
        if (Burette) return Origin-FVector(0,0,DropCm*T*T);
        const double U=1.-FMath::Min(T/MouthTime,1.);
        FVector P=Origin*(U*U);
        P.Z=DropCm*(1.-T*(.4+.6*T));
        return P;
    };
    auto AxisAt=[&](double T)
    {
        if (Burette) return FVector::DownVector;
        return (Path(T+.0001)-Path(T-.0001)).GetSafeNormal();
    };
    const double Clock=Quiet ? 0. : StreamAge;
    const double Head=FMath::Min(1.f,StreamAge/HeadTime);
    const double Tail=FMath::Clamp(TailAge/TailTime,0.f,1.f);
    const float Power=FMath::Clamp(JetFlow/6.f,.28f,1.f);
    // Bound subpixel breakup at 576p without making close-up streams thicker.
    double PixelCm=0.;
    if (auto* PC=GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
    {
        int32 X=0,Y=0;
        PC->GetViewportSize(X,Y);
        const auto* Eye=PC->PlayerCameraManager.Get();
        // Visibility is decided at the actual raster size, before upscaling.
        const auto* Graphics=GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
        const double Scale=FMath::Clamp(Graphics->ResolutionPercent*.01,.5,1.);
        if (X>0) PixelCm=FMath::Min(.27,2.*FVector::Dist(JetSource,Eye->GetCameraLocation())*
            FMath::Tan(FMath::DegreesToRadians(Eye->GetFOVAngle()*.5))/(X*Scale));
    }
    const bool Tube=!bDropStream && !bPowderStream;
    bool Hit=Tube && Head>=1 && PreviousTailAge<TailTime;
    JetPositions.Reset();
    JetNormals.Reset();
    JetTangents.Reset();
    JetUV.Reset();
    JetIndices.Reset();

    // Duplicate only the UV seam. The cross-section frame is transported
    // in the fixed plane of the ballistic arc, including its vertical end.
    const FVector Side=FVector(-Origin.Y,Origin.X,0).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector);
    auto Ring=[&](int32 Row,int32 Sides,FVector Center,FVector Axis,double Radius,double Arc,double Slope)
    {
        const FVector Other=FVector::CrossProduct(Axis,Side);
        for (int32 J=0;J<=Sides;++J)
        {
            const double U=double(J)/Sides;
            double S,C;
            FMath::SinCos(&S,&C,U*UE_DOUBLE_TWO_PI);
            const FVector Radial=C*Side+S*Other;
            const int32 I=JetPositions.Add(Center+Radius*Radial);
            JetNormals.Add((Radial-Slope*Axis).GetSafeNormal());
            JetTangents.Emplace(C*Other-S*Side,false);
            JetUV.Emplace(U,Arc);
            if (Row && J)
            {
                const int32 A=I-Sides-2;
                // UE5 left-handed CW winding: Cross(v1-v0, v2-v0) must point outward (+Radial).
                JetIndices.Append({A,I,I-1,A,A+1,I});
            }
        }
    };
    if (Tube && Head>Tail)
    {
        constexpr int32 Rings=27;
        const double R0=FMath::Clamp(.133*FMath::Sqrt(JetFlow),.109,.48);
        // Integrate from the original outlet even after release. Otherwise
        // the texture jumps back to UV.y=0 at the receding end every frame.
        double Length=0;
        FVector Last=Origin;
        auto Advance=[&](double T)
        {
            const FVector P=Path(T);
            Length+=FVector::Distance(P,Last);
            Last=P;
        };
        for (int I=1;I<=16 && Tail>0;++I) Advance(Tail*I/16.);
        for (int I=0;I<Rings;++I)
        {
            const double T=FMath::Lerp(Tail,Head,double(I)/(Rings-1));
            Advance(T);
            const double Speed=.4+1.2*T;
            const double Wave=Quiet ? 0 : FMath::SmoothStep(.08,.22,T)*
                (.087*FMath::Sin(Length*2.1-Clock*28.)+.049*FMath::Sin(Length*3.7-Clock*39.+1.4));
            double R=FMath::Max(PixelCm*1.06,R0*FMath::Pow(.4/Speed,.45))*(1.+Wave);
            if ((I==0 && Tail>0) || (I==Rings-1 && Head<1)) R*=.13;
            Ring(I,12,Last,AxisAt(T),R,Length,0.);
        }
    }
    // One draw for the entire train. Stretch along the instantaneous velocity
    // and taper the upstream half more strongly than the rounded front.
    auto Bead=[&](double T,double R,FVector Offset,bool Solid)
    {
        const FVector Axis=AxisAt(T);
        const FVector Center=Path(T)+Offset;
        const double Half=R*(Solid ? 1. : 1.55+.8*T);
        const int Steps=Solid ? 4 : 8;
        for (int J=0;J<=Steps;++J)
        {
            const double A=UE_DOUBLE_PI*J/Steps;
            const double Z=-FMath::Cos(A), S=FMath::Sin(A);
            const double K=Solid ? 0. : .32;
            const double Width=R*S*(1.+K*Z);
            const double Slope=R*(-Z*(1.+K*Z)+K*S*S)/(Half*FMath::Max(.015,S));
            Ring(J,Solid ? 6 : 10,Center+Axis*Half*Z,Axis,Width,Half*(1.+Z),Slope);
        }
    };
    if (Kind==ELabToolKind::TitrationBurette)
    {
        for (float Born:BurettePulses)
        {
            const double T=(StreamAge-Born)/DripTime;
            if (T<1) Bead(T,.204,FVector::ZeroVector,false);
            else Hit=true;
        }
        BurettePulses.RemoveAll([&](float Born){ return StreamAge-Born>=DripTime; });
    }
    else if (!Tube)
    {
        const float Flight=bPowderStream ? .19f : float(DripTime);
        const float Interval=bPowderStream ? Flight/32.f : FMath::Clamp(.063f/JetFlow,.049f,.31f);
        const int32 Last=FMath::FloorToInt((StreamAge-FMath::Max(0.f,TailAge))/Interval);
        const int32 First=FMath::Max(0,FMath::FloorToInt((PreviousAge-Flight)/Interval)+1);
        for (int32 I=First;I<=Last;++I)
        {
            // Grow a meniscus on the nib before detachment. Keep the original
            // arrival time so impact, dose, and tail cleanup stay synchronous.
            const double Age=StreamAge-I*Interval;
            const double Hold=IsPipette() && !Quiet ? .044 : 0.;
            const double T=FMath::Max(0.,Age-Hold)/(Flight-Hold);
            const double Growth=Hold>0. ? FMath::SmoothStep(0.,Hold,Age) : 1.;
            if (T>=1.) { Hit=true; continue; }
            const double Spread=bPowderStream ? .11+.25*T : 0.;
            const double R=bPowderStream ? FMath::Max(Fast ? .14 : .215,PixelCm*(Fast ? 1.18 : 1.6))*(1.+.16*FMath::Cos(I*5.1)) :
                FMath::Max(.079+.058*Growth,PixelCm*.96);
            Bead(T,R,
                Spread*FVector(FMath::Sin(I*12.7),FMath::Cos(I*9.3),0) +
                FVector::DownVector*(Hold>0. ? .145*Growth*(1.-T) : 0.),bPowderStream);
        }
    }
    else if (TailAge>=0)
    {
        for (float Delay : {.029f,.065f})
        {
            const double T=(TailAge-Delay)/TailTime;
            if (T>=0 && T<1) Bead(T,Delay<.05f ? .123 : .088,FVector::ZeroVector,false);
            if (TailAge>=Delay+TailTime && PreviousTailAge<Delay+TailTime)
                Receiver->NotifyPourImpact(StreamTint,.17f,false);
        }
    }
    if (Hit) Receiver->NotifyPourImpact(StreamTint,bDropStream ? .24f : Power,bPowderStream);
    if (Finished)
    {
        HideStream();
        return;
    }
    StreamMesh->SetVisibility(!JetPositions.IsEmpty());
    if (!JetPositions.IsEmpty())
    {
        const auto* Section=StreamMesh->GetProcMeshSection(0);
        if (!Section || Section->ProcVertexBuffer.Num()!=JetPositions.Num() || Section->ProcIndexBuffer.Num()!=JetIndices.Num())
            StreamMesh->CreateMeshSection(0,JetPositions,JetIndices,JetNormals,JetUV,{},JetTangents,false);
        else
            StreamMesh->UpdateMeshSection(0,JetPositions,JetNormals,JetUV,{},JetTangents);
    }

    const bool Spill=!Funnel && Kind==ELabToolKind::ReagentBottle && JetFlow>8.f && Receiver->HasNarrowOpening();
    const bool Spray=Tube && Hit && !Quiet && JetFlow>=2.f && (Spill || Receiver->SurfaceRadius>.31f);
    if (!Spray)
    {
        if (PourDroplets && PourDroplets->IsActive()) PourDroplets->DeactivateImmediate();
        return;
    }
    if (!PourDroplets)
    {
        if (!PourSprayTemplate) return;
        PourDroplets=NewObject<UNiagaraComponent>(this);
        PourDroplets->SetAutoActivate(false);
        PourDroplets->SetAbsolute(true,true,true);
        PourDroplets->SetAsset(PourSprayTemplate);
        PourDroplets->SetCastShadow(false);
        PourDroplets->RegisterComponent();
    }
    PourDroplets->SetWorldLocation(Spill ? Receiver->MouthPosition() : End);
    if (PourDroplets->TranslucencySortPriority!=Layer) PourDroplets->SetTranslucentSortPriority(Layer);
    // Conservative mouth clearance even at the wide base of a conical flask.
    const float Limit=FMath::Min(Receiver->SurfaceRadius*.73f,Receiver->bNarrowNeck ? .93f : 1.45f);
    const int32 Count=Fast ? 3 : FMath::Clamp(FMath::RoundToInt(4.f+JetFlow*.85f),4,10);
    PourDroplets->SetVariableFloat(TEXT("User.EmissionHz"),(Spill ? 2.f : 1.f)*Count/.12f);
    PourDroplets->SetVariableFloat(TEXT("User.RadiusCm"),Spill ? 2.8f : Limit);
    PourDroplets->SetVariableFloat(TEXT("User.HeightCm"),Spill ? 2.3f : FMath::Clamp(float(Rim-End.Z)*.72f,.03f,1.55f));
    PourDroplets->SetVariableLinearColor(TEXT("User.StreamTint"),StreamTint);
    if (!PourDroplets->IsActive()) PourDroplets->Activate(true);
}
