#include "LabChemistCharacter.h"
#include "LabGameFeel.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "LabSimSubsystem.h"
#include "LabDirectToolActor.h"
#include "LabHandIKSolverComponent.h"
#include "LabVesselActor.h"
#include "LabGasCollectorActor.h"
#include "LabMenuOverlay.h"
#include "LabStationActor.h"
#include "LabArmsAnimInstance.h"
#include "Materials/MaterialInstanceDynamic.h"

void ALabChemistCharacter::Look(const FInputActionValue& Value)
{
    const auto Axis = Value.Get<FVector2D>();
    const auto& P=GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile;
    constexpr float BaseMouseScale=.32f;
    const float Scale=BaseMouseScale*P.MouseSensitivity*(bInspect ? .65f : 1.f);
    AddControllerYawInput(Axis.X*Scale);
    AddControllerPitchInput(Axis.Y*Scale*(P.bInvertY ? -1.f : 1.f));
}

void ALabChemistCharacter::Inspect(bool Active) { bInspect = Active; }
void ALabChemistCharacter::StationFocusTouch_Implementation(bool Enabled) { Inspect(Enabled); }

void ALabChemistCharacter::CalcCamera(float DeltaTime,FMinimalViewInfo& View)
{
    Super::CalcCamera(DeltaTime,View);
    if (!bInLobby || !Menu)
    {
        if (!bReducedMotion && !Menu)
        {
            View.Rotation.Pitch+=Kick*.64f+FeelCamAngles.X;
            View.Rotation.Yaw+=FeelCamAngles.Y;
            View.Rotation.Roll+=FeelCamAngles.Z;
        }
        return;
    }
    // Paused views cannot produce matching velocity for translucent graduations.
    // Hold the showcase camera still while TSR accumulates the title frame.
    const FVector Target(0,-4.6,102);
    View.Location = Target + FVector(-47,12,19);
    View.Rotation = (Target-View.Location).Rotation();
    View.FOV = 45.f;
    View.PostProcessBlendWeight=1.f;
    View.PostProcessSettings.bOverride_MotionBlurAmount=true;
    View.PostProcessSettings.MotionBlurAmount=0.f;
}

void ALabChemistCharacter::UpdateView(float Dt)
{
    const auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const float CurScale=GetWorld() ? UGameplayStatics::GetGlobalTimeDilation(this) : 1.f;
    const float RealDt=FMath::Clamp(Dt / FMath::Max(0.01f, CurScale), 0.f, 0.05f);
    float FlashAlpha=0.f;
    if (FeelState)
    {
        FeelState->ShakeStrength=Sim->Profile.ShakeStrength;
        FeelState->bReduceFlash=Sim->Profile.bReduceFlash;
        const bool Suppressed=IsFeelSuppressed();
        const auto* Source=Cast<ALabVesselActor>(Focus.Get());
        FeelState->UpdateBubbles(Source ? Source->BubbleFeedbackHz() : 0.f,RealDt,Suppressed,Sim->Profile.bClassroom);
        const auto Feel=FeelState->Step(FPlatformTime::Seconds(),CurScale,Suppressed);
        if (GetWorld() && !FMath::IsNearlyEqual(CurScale,Feel.TimeScale,1.e-4f))
            UGameplayStatics::SetGlobalTimeDilation(this,Feel.TimeScale);
        FeelCamAngles=FVector(Feel.CamPitchDeg,Feel.CamYawDeg,Feel.CamRollDeg);
        FeelArmOffset=FVector(Feel.ArmOffsetX,Feel.ArmOffsetY,Feel.ArmOffsetZ);
        FeelArmRot=FRotator(Feel.ArmPitchDeg,0.f,Feel.ArmRollDeg);
        FlashAlpha=Feel.FlashAlpha;
    }
    if (AimMaterial && !FMath::IsNearlyEqual(FlashAlpha,LastFlashAlpha,1.e-4f))
    {
        AimMaterial->SetScalarParameterValue(TEXT("ImpactFlash"),FlashAlpha);
        LastFlashAlpha=FlashAlpha;
    }
    const float Life=FMath::Clamp(Sim->KickSeconds/.22f,0.f,1.f);
    Kick=bReducedMotion || Sim->Profile.bClassroom ? 0.f : Life*FMath::Sin((1.f-Life)*2.f*PI);
    Camera->PostProcessSettings.bOverride_AutoExposureBias=true;
    Camera->PostProcessSettings.AutoExposureBias=(Sim->Profile.Brightness-.75f)*2.f;
    bool Gameplay=!Menu && !bInLobby && !bRCReview;
#if WITH_EDITOR
    static const bool NeonReview=FParse::Param(FCommandLine::Get(),TEXT("LabNeonReview"));
    Gameplay=Gameplay && !bReviewActive && !NeonReview;
#endif
    if (Gameplay)
    {
        const FVector Anchor(0,0,64);
        const FVector Origin=GetActorTransform().TransformPosition(Anchor);
        const auto* Vessel=Cast<ALabVesselActor>(Focus.Get());
        const bool Working=(Held || bComposition) && IsValid(Vessel) && !Vessel->bBroken &&
            !Vessel->GetAttachParentActor() && !CarryingBeaker() &&
            FVector::DistSquared(Origin,Vessel->GetActorLocation())<=FMath::Square(240.);
        // A momentary miss over a narrow glass rim should not pump the lens.
        WorkGrace=Working ? .115f : FMath::Max(0.f,WorkGrace-RealDt);
        const bool Close=WorkGrace>0.f && (Held || bComposition);
        const float Goal=bInspect ? 50.f : Close ? 62.f : Sim->Profile.FieldOfView;
        const float Ease=bReducedMotion ? 1.f : 1.f-FMath::Exp(-RealDt*(Close || bInspect ? 10.f : 8.f));
        Camera->SetFieldOfView(FMath::Lerp(Camera->FieldOfView,Goal,Ease));
        Camera->SetFirstPersonFieldOfView(FMath::Min(76.f,Camera->FieldOfView));

        // Move along the reticle ray. Translating along pawn X would move a
        // downward sightline off the glass as the camera approached it.
        const FVector Ray=GetControlRotation().Vector();
        ZoomAdvance=bReducedMotion ? 0.f : FMath::Lerp(ZoomAdvance,bInspect ? 13.f : Close ? 9.f : 0.f,Ease);
        if (ZoomAdvance>.01f)
        {
            FHitResult Hit;
            FCollisionQueryParams Params(NAME_None,false,this);
            if (Held) Params.AddIgnoredActor(Held.Get());
            if (GetWorld()->LineTraceSingleByChannel(Hit,Origin,Origin+Ray*(ZoomAdvance+12.),ECC_Visibility,Params))
                ZoomAdvance=FMath::Max(0.f,Hit.Distance-12.f);
        }
        Camera->SetRelativeLocation(Anchor+GetActorQuat().UnrotateVector(Ray)*ZoomAdvance);
    }
    const FRotator LookNow = GetControlRotation();
    const FRotator Delta = (LookNow - PreviousLook).GetNormalized();
    PreviousLook = LookNow;
    GetCharacterMovement()->MaxWalkSpeed=bInspect ? 110.f : 195.f;
    const float Walk = bReducedMotion ? 0.f : FMath::Clamp(float(GetVelocity().Size2D()) / GetCharacterMovement()->MaxWalkSpeed,0.f,1.f);
    WalkPhase = FMath::Fmod(WalkPhase + Walk * Dt * 10.f, 2.f * PI);
    const FVector Bob(0,.22f * FMath::Sin(WalkPhase),.16f * FMath::Sin(2.f * WalkPhase));
    const FVector Lag = FVector(0,-Delta.Yaw,-Delta.Pitch) * (.004 / FMath::Max(Dt,.001f));
    Sway = bReducedMotion ? FVector::ZeroVector : FMath::VInterpTo(Sway,Lag.GetClampedToMaxSize(1.2),Dt,10.f);
    const float IdleGoal = Held || CarryingBeaker() ? 0.f : 1.f;
    IdleArmWeight = bReducedMotion ? IdleGoal : FMath::FInterpTo(IdleArmWeight, IdleGoal, Dt, 8.f);
    const FVector IdleDrop = FVector(-2.5f, 3.5f, -4.5f) * IdleArmWeight;
    const FRotator IdleTilt = FRotator(-4.f, 4.f, -8.f) * IdleArmWeight;
    FVector GoalCm=FVector::ZeroVector;
    if (IsValid(Held))
    {
        // Lift the entire grip, leaving the centre of the view clear of the shaft.
        using K=ELabToolKind;
        switch (Held->Kind)
        {
        case K::ReagentBottle:
        case K::PowderJar:
        case K::AlkaliJar:
            if (Gameplay)
            {
                // Raise the label above the two-line HUD as the lens tightens.
                // Move the grip, forearm and bottle together, including on 21:9.
                const double Magnification=FMath::Clamp((76.-Camera->FieldOfView)/26.,0.,1.);
                GoalCm=FVector(0.,2.2,6.8)*Magnification;
            }
            break;
        case K::GraduatedPipette: GoalCm=FVector(5.5,6.5,15.); break;
        case K::TransferPipette: GoalCm=FVector(4.2,5.3,7.2); break;
        case K::Thermometer:
        case K::GlassRod:
        case K::TubeBrush: GoalCm=FVector(3.4,5.,5.6); break;
        case K::DigitalPhProbe: GoalCm=FVector(2.8,4.,3.8); break;
        case K::PowderSpatula: GoalCm=FVector(2,4.,3.2); break;
        case K::BunsenBurner:
        case K::GasStopper:
        case K::FilterFunnel: GoalCm=FVector(0,4.,0); break;
        case K::MetalTongs: GoalCm=FVector(2.6,-.8,2.8); break;
        default: break;
        }
    }
    PresentationCm=bReducedMotion ? GoalCm : FMath::Lerp(PresentationCm,GoalCm,1.-FMath::Exp(-16.*Dt));
    Arms->SetRelativeLocationAndRotation(ArmsOffset + PresentationCm + IdleDrop + Bob * Walk + Sway + FVector(-1,0,.55)*Kick + FeelArmOffset,
        ArmsRotation + IdleTilt + FeelArmRot);
    float Contact=0.f;
    if (auto* Drawer=DrawerInReach.Get())
    {
        if (Held || bReducedMotion || !Drawer->IsActorTickEnabled() || !CanReachSample(Drawer))
            DrawerInReach.Reset();
        else
        {
            const FVector Grip=Drawer->DrawerHandle()+Drawer->GetActorForwardVector()*7.2+Camera->GetRightVector()*1.4+FVector::UpVector*3.4;
            Contact=Drawer->HandleContact();
            Arms->AddWorldOffset((Grip-Arms->GetSocketLocation(TEXT("tool_grip_r")))*Contact);
        }
    }
    if (auto* Anim=Cast<ULabArmsAnimInstance>(Arms->GetAnimInstance()))
        Anim->DrawerReach=Contact;
}

void ALabChemistCharacter::ClearHighlights()
{
    for (auto& Part:HighlightedParts)
        if (Part.IsValid()) Part->SetRenderCustomDepth(false);
    HighlightedParts.Reset();
}

void ALabChemistCharacter::UpdateFocus(float Dt)
{
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    Sim->KickSeconds=FMath::Max(0.f,Sim->KickSeconds-Dt);
    UStaticMeshComponent* Part=nullptr;
    if (!Menu)
    {
        if (auto* Sample=Cast<ALabVesselActor>(Focus.Get()))
            Part=Sample->bBroken ? Sample->Fragments.Get() : Sample->Glass.Get();
        else if (auto* Tool=Cast<ALabDirectToolActor>(Focus.Get())) Part=Tool->Body.Get();
        else if (auto* Trap=Cast<ALabGasCollectorActor>(Focus.Get())) Part=Trap->GasJar.Get();
        else if (auto* Station=Cast<ALabStationActor>(Focus.Get())) Part=Station->Body.Get();
    }
    TInlineComponentArray<UStaticMeshComponent*> Parts;
    if (Part)
    {
        if (Cast<ALabVesselActor>(Focus.Get())) Parts.Add(Part);
        else Focus->GetComponents(Parts);
        for (const auto& Child:Focus->Children)
            if (IsValid(Child) && Child->ActorHasTag(TEXT("LabStationPart")))
                if (auto* Detail=Child->FindComponentByClass<UStaticMeshComponent>()) Parts.Add(Detail);
    }
    auto* Tool=Cast<ALabDirectToolActor>(Focus.Get());
    Parts.RemoveAll([Tool](UStaticMeshComponent* Piece) {
        return !Piece->IsVisible() || !Piece->GetStaticMesh() || Piece->ComponentHasTag(TEXT("PourFX")) ||
            (Tool && (Piece==Tool->Footprint || Piece==Tool->FlameMesh || (Piece==Tool->Cap && Tool->bCapDetached)));
    });
    for (int32 I=HighlightedParts.Num()-1;I>=0;--I)
    {
        auto* Old=HighlightedParts[I].Get();
        if (Old && Parts.Contains(Old)) continue;
        if (Old) Old->SetRenderCustomDepth(false);
        HighlightedParts.RemoveAtSwap(I);
    }
    for (auto* Piece:Parts)
        if (!HighlightedParts.Contains(Piece))
        {
            Piece->SetRenderCustomDepth(true);
            HighlightedParts.Add(Piece);
        }
    // The hand, printed label and receiving vessel span different depth planes.
    // Keep all three sharp through pickup, inspection and return.
    auto& PP=Camera->PostProcessSettings;
    const bool CloseWork=!Menu && (bInspect || IsValid(Held) || ForegroundTool.IsValid() ||
        CarryingBeaker() || (Part && FVector::DistSquared(Part->Bounds.Origin,Camera->GetComponentLocation()) < 116.f*116.f));
    PP.bOverride_DepthOfFieldFocalDistance=CloseWork;
    PP.DepthOfFieldFocalDistance=0.f;
    const double Exposure=Sim->ExposureSeconds();
    const float Strength=Exposure>0 ? FMath::Min(.88f,.34f+float(Exposure)*.06f) : 0.f;
    const float NewBlur=Menu || Sim->Profile.bClassroom || Sim->Profile.bReducedMotion ? 0.f :
        FMath::FInterpTo(BlurAmount,Strength,Dt,6.f);
    if (AimMaterial && NewBlur!=BlurAmount) AimMaterial->SetScalarParameterValue(TEXT("ExposureEdge"),NewBlur);
    BlurAmount=NewBlur;
}

void ALabChemistCharacter::UpdateGrip(float Dt,ALabVesselActor* Vessel)
{
    if (Held->Kind==ELabToolKind::TitrationBurette)
    {
        if (Vessel && !Vessel->bBroken && BuretteTarget.Get()!=Vessel)
        {
            Held->AlignBurette(Vessel,Camera->GetForwardVector());
            BuretteTarget=Vessel;
        }
        const float Goal=Vessel && !Vessel->bBroken ? 1.f : 0.f;
        PourAlpha=bReducedMotion ? Goal : FMath::FInterpConstantTo(PourAlpha,Goal,Dt,3.8f);
        if (PourAlpha>0)
        {
            const double Reach=FMath::SmoothStep(0.f,1.f,PourAlpha);
            const double Angle=FMath::DegreesToRadians(Held->ValveAngle);
            const FVector Tab=Held->Stopcock->GetComponentLocation()+
                Camera->GetRightVector()*(2.0+1.35*FMath::Cos(Angle))+
                FVector::UpVector*(.65+1.35*FMath::Sin(Angle));
            Arms->AddWorldOffset((Tab-Arms->GetSocketLocation(TEXT("tool_grip_r")))*Reach);
        }
        return;
    }
    const bool Pour = bDosing && Vessel && !Vessel->bBroken && !Vessel->MountedStopper.IsValid() && (!Held->HasCap() || Held->CapClear())
        && (Held->Kind == ELabToolKind::ReagentBottle || Held->IsJar());
    const bool LiquidBottle = Held->Kind == ELabToolKind::ReagentBottle;
    const float TiltDegrees = bReducedMotion ? 12.f : Held->IsJar() ? 69.f : 102.f;
    // Roll toward the flask with a controlled, mass-appropriate wrist cadence.
    const FQuat TargetPour(FVector(.97,.24,0).GetSafeNormal(), FMath::DegreesToRadians(Pour ? TiltDegrees : 0.f));
    const float PourSpeed = Held->IsJar() ? (Pour ? -11.f : -9.5f) : (Pour ? -9.5f : -8.5f);
    const float Alpha = bReducedMotion ? 1.f : 1.f - FMath::Exp(PourSpeed * Dt);
    PourRotation = FQuat::Slerp(PourRotation,TargetPour,Alpha);
    PourAlpha = FMath::Lerp(PourAlpha, Pour ? 1.f : 0.f, Alpha);
    // Raise and shift the pouring hand cleanly above the flask mouth without entering the lens.
    const double Lift = FMath::Clamp(PourRotation.GetAngle() / FMath::DegreesToRadians(54.), 0., 1.);
    if (!bRCReview)
    {
        // Compensate for the lip dropping as the bottle rolls past horizontal, keeping an upper-right approach.
        const FVector Reach = LiquidBottle && !bReducedMotion ? FVector(15., 2.5, 27.) : FVector(4., 3.5, 16.5);
        Arms->SetRelativeLocation(Arms->GetRelativeLocation() + Reach * PourAlpha);
    }
    FQuat Rotation = GripRotation * PourRotation;
    if (Held->Body->GetAttachParent() == Arms)
    {
        // Keep the pivot on tool_grip_r. A previous pose may still be fading
        // when the tool is picked up, so compensate for the current wrist roll.
        const FQuat ToView = Arms->GetSocketQuaternion(Held->Body->GetAttachSocketName()).Inverse()
                             * Camera->GetComponentQuat();
        const bool Bottle = Held->IsJar() || Held->Kind == ELabToolKind::ReagentBottle;
        const FQuat ToolRot = ULabHandIKSolverComponent::ToolGripRotation(Held, bReducedMotion);
        Rotation = ToView * (Bottle ? PourRotation : FQuat::Identity) * ToolRot;
        if (Held->Kind==ELabToolKind::PowderSpatula && SpoonTarget.IsValid())
        {
            // Never skip the contact pose, even if the frame spans the whole dip.
            SpoonTime=bSpoonDelivered ? SpoonTime+Dt : FMath::Min(.28f,SpoonTime+Dt);
            auto* Jar=Cast<ALabDirectToolActor>(SpoonTarget.Get());
            auto* Cup=Cast<ALabVesselActor>(SpoonTarget.Get());
            if (Focus.Get()!=SpoonTarget.Get() || !CanReachSample(SpoonTarget.Get()) ||
                (Jar ? !Jar->CapClear() : !Cup || Cup->bBroken || Cup->MountedStopper.IsValid()))
            {
                Dose(false);
                Held->Body->SetRelativeLocationAndRotation(-Rotation.RotateVector(GripPivot),Rotation);
                return;
            }
            const float T=bReducedMotion ? 1.f : FMath::SmoothStep(0.f,.28f,SpoonTime)*
                (1.f-FMath::SmoothStep(Jar ? .40f : .64f,Jar ? .68f : .92f,SpoonTime));
            const FQuat Dip(FVector::RightVector,FMath::DegreesToRadians(Jar ? 26. : 6.)*T);
            const FQuat Roll(FVector::UpVector,FMath::DegreesToRadians(Jar ? 14. : -108.)*T);
            if (!bReducedMotion) Rotation=ToView*Dip*ToolRot*Roll;
            Held->Body->SetRelativeLocationAndRotation(-Rotation.RotateVector(GripPivot),Rotation);
            const FVector Aim=Jar ? Jar->OutletPosition(true)-FVector(0,0,1.2) :
                (Cup->MountedFunnel.IsValid() ? Cup->MountedFunnel->FunnelMouth() : Cup->MouthPosition())+FVector(0,0,4.);
            Arms->AddWorldOffset((Aim-Held->OutletPosition(false))*T);
            if (!bSpoonDelivered && T>=.99f)
            {
                if (Jar) Held->Scoop(Jar,this);
                else Held->Use(Cup,0,true);
                bSpoonDelivered=true;
            }
            if (T<=0 || (bReducedMotion && (Jar || SpoonTime>=.38f))) Dose(false);
            return;
        }
        const FVector Pivot = Bottle ? FRotator(0, 18. * Lift, 0).RotateVector(GripPivot) : GripPivot;
        const float Pinch = (!IsFeelSuppressed() && Held->UsePulse > 0.f) ? FMath::Sin(Held->UsePulse * PI) : 0.f;
        const bool bScrub = Held->Kind == ELabToolKind::TubeBrush;
        // Keep the contact point fixed in socket space, even on a metre-scale rig.
        Held->Body->SetRelativeLocationAndRotation(-Rotation.RotateVector(Pivot), Rotation);
        if (Pinch>0.f)
        {
            const double TravelCm=bScrub ? 2.1 : Held->IsPipette() ? .22 : .42;
            Arms->SetRelativeLocation(Arms->GetRelativeLocation()-FVector::UpVector*(TravelCm*Pinch));
        }
    }
    else Held->SetActorRelativeRotation(Rotation);
    if (Pour && Held->Body->GetStaticMesh())
    {
        const FVector Mouth=Vessel->MountedFunnel.IsValid() ? Vessel->MountedFunnel->FunnelMouth() : Vessel->MouthPosition();
        // Leave room for the wrist above the lip on a short viewport.
        const double Headroom=FMath::Clamp((Camera->GetComponentLocation()-Mouth).Size()*.105,5.,9.5);
        FVector Lip=Mouth+Camera->GetRightVector()*(LiquidBottle ? 2.8 : 2.)+FVector(0,0,Headroom);
        if (!IsFeelSuppressed() && Held->Flow > 6.f)
        {
            const float Glug = FMath::Clamp((Held->Flow - 6.f) / 36.f, 0.f, 1.f);
            const double T = FPlatformTime::Seconds();
            Lip += FVector(FMath::Sin(T * 19.0) * 0.11f, FMath::Cos(T * 23.0) * 0.09f, FMath::Sin(T * 31.0) * 0.13f) * Glug;
        }
        Arms->AddWorldOffset((Lip-Held->OutletPosition(bReducedMotion))*FMath::SmoothStep(.12f,.85f,PourAlpha));
    }
    const bool Rod=Held->Kind==ELabToolKind::GlassRod;
    const bool Probe=Rod || Held->Kind==ELabToolKind::DigitalPhProbe || Held->Kind==ELabToolKind::Thermometer;
    if (Held->IsPipette() || Probe)
    {
        const bool Quiet=IsFeelSuppressed();
        const bool InRange=Vessel && !Vessel->bBroken && !Vessel->MountedStopper.IsValid() && CanReachSample(Vessel);
        const bool Active=InRange && (Quiet ? bDosing : (!Probe || (bDosing && (!Rod || Vessel->Visual.LiquidVolumeLitres>0))));
        FVector Goal=FVector::ZeroVector;
        if (Active)
        {
            const FVector Mouth=!Probe && Vessel->MountedFunnel.IsValid() ?
                Vessel->MountedFunnel->FunnelMouth() : Vessel->MouthPosition();
            FVector Tip=Mouth+FVector(0,0,Probe ? -1.35 : 4.2);
            if (Rod && !Quiet)
            {
                StirOrbitPhase=FMath::Fmod(StirOrbitPhase+Dt*11.6f,2.f*PI);
                const float Radius=FMath::Clamp(Vessel->SurfaceRadius*.42f,.32f,1.35f);
                Tip+=FVector(FMath::Cos(StirOrbitPhase)*Radius,FMath::Sin(StirOrbitPhase)*Radius,-.45);
            }
            Goal=Camera->GetComponentQuat().UnrotateVector(Tip-Held->OutletPosition(false));
            // Keep the detached forearm sleeve anchored off-screen even at wide FOV.
            Goal.X=FMath::Clamp(Goal.X,-8.,Probe ? 7.5 : 11.);
            Goal.Y=FMath::Clamp(Goal.Y,Probe ? -7. : -11.,8.);
            Goal.Z=FMath::Clamp(Goal.Z,-10.,Probe ? 5.5 : 16.);
            Goal=Goal.GetClampedToMaxSize(Probe ? 14. : 22.);
            // Hover is a small alignment cue. The full stroke belongs to an action.
            if (Held->IsPipette() && !bDosing)
                Goal*=.22+.78*FMath::SmoothStep(0.,.5,double(Held->UsePulse));
        }
        // Ease back even when the ray leaves the vessel or crosses an invalid target.
        const double Rate=Active ? (Probe ? 12. : 10.) : 9.;
        ToolReachCm=bReducedMotion ? Goal : FMath::Lerp(ToolReachCm,Goal,1.-FMath::Exp(-Rate*Dt));
        Arms->SetRelativeLocation(Arms->GetRelativeLocation()+ToolReachCm);
    }
    else ToolReachCm=FVector::ZeroVector;
    if (Held->Kind==ELabToolKind::TestTubeClamp && Held->ClampedTube.IsValid() && bDosing)
    {
        auto* Burner=Cast<ALabDirectToolActor>(Focus.Get());
        if (!Burner || !Burner->IsHeatSource()) return;
        Held->PositionTube(Burner,bReducedMotion);
        if (Held->Body->GetAttachParent()==Arms)
        {
            const FTransform Pose=Held->GetActorTransform();
            const FVector Grip=Pose.TransformPositionNoScale(GripPivot);
            Arms->AddWorldOffset(Grip-Arms->GetSocketLocation(TEXT("tool_grip_r")));
            Held->SetActorTransform(Pose);
        }
    }
}
