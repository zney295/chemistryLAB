#include "LabHandIKSolverComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "LabDirectToolActor.h"
#include "LabArmsAnimInstance.h"
#include "LabSimSubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

FQuat ULabHandIKSolverComponent::ToolGripRotation(const ALabDirectToolActor* Tool, bool bReducedMotion)
{
    if (!Tool) return FQuat::Identity;
    switch (Tool->Kind)
    {
        case ELabToolKind::ReagentBottle:
        case ELabToolKind::PowderJar:
        case ELabToolKind::AlkaliJar:
        case ELabToolKind::TitrationBurette:
            return FRotator(0.f, 90.f, 0.f).Quaternion();
        case ELabToolKind::WeighingBoat:
            return FRotator(bReducedMotion ? 15.f : 20.f, 0.f, 0.f).Quaternion();
        case ELabToolKind::GraduatedPipette:
            // Tip runs along local -Z. Keep it forward and left, graduations facing the player.
            return FRotator(16.f, -90.f, -14.f).Quaternion();
        case ELabToolKind::TransferPipette:
            return FRotator(20.f, 0.f, 20.f).Quaternion();
        case ELabToolKind::DigitalPhProbe:
            return FRotator(14.f, 0.f, 19.f).Quaternion();
        case ELabToolKind::Thermometer:
            return FRotator(16.f, 0.f, 22.f).Quaternion();
        case ELabToolKind::GlassRod:
            return FRotator(12.f, 0.f, 20.f).Quaternion();
        case ELabToolKind::TubeBrush:
            return FRotator(12.f, 0.f, 18.f).Quaternion();
        case ELabToolKind::PowderSpatula:
            // Local -Z points from the teal handle toward the scoop. +X is its open side.
            return FRotator(76.f,-43.f,0.f).Quaternion();
        case ELabToolKind::MetalTongs:
            // Hold the scissor finger-loops (+Z) in the palm and extend curved jaws (-Z) forward.
            return FRotator(62.f, -22.f, 0.f).Quaternion();
        case ELabToolKind::Colorimeter:
            return FRotator(42.f, 0.f, 0.f).Quaternion();
        case ELabToolKind::BunsenBurner:
            // Point +X gas inlet hose barb backward toward the bench, barrel upright.
            return FRotator(0.f, 180.f, 0.f).Quaternion();
        case ELabToolKind::FilterFunnel:
        case ELabToolKind::AlcoholLamp:
            return FQuat::Identity;
        case ELabToolKind::TestTubeClamp:
        case ELabToolKind::GasStopper:
        {
            const bool Clamp=Tool->Kind==ELabToolKind::TestTubeClamp;
            const FName Socket=Clamp ? FName(TEXT("tube")) : FName(TEXT("outlet"));
            const double Axis=Tool->Body->DoesSocketExist(Socket) ?
                Tool->Body->GetSocketTransform(Socket,RTS_Component).GetLocation().Rotation().Yaw : 0.;
            return FRotator(Clamp ? -6. : 0.,(Clamp ? -28. : -38.)-Axis,0.).Quaternion();
        }
        default:
            return FQuat::Identity;
    }
}

FVector ULabHandIKSolverComponent::GripPoint(const ALabDirectToolActor* Tool)
{
    const UStaticMesh* Mesh = Tool->Body->GetStaticMesh();
    if (!Mesh) return FVector::ZeroVector;
    const FBox Bounds = Mesh->GetBoundingBox();
    const FVector Scale = Tool->Body->GetComponentScale();
    const auto SafeDiv = [&](const FVector& WorldCm) {
        return FVector(
            WorldCm.X / (FMath::Abs(Scale.X) > 1.e-4 ? Scale.X : 1.),
            WorldCm.Y / (FMath::Abs(Scale.Y) > 1.e-4 ? Scale.Y : 1.),
            WorldCm.Z / (FMath::Abs(Scale.Z) > 1.e-4 ? Scale.Z : 1.));
    };
    if (Tool->Kind == ELabToolKind::TitrationBurette && Tool->Stopcock->GetStaticMesh())
    {
        // Pinch the blue stopcock tabs cleanly without clipping the glass tube above.
        const FVector Point = Tool->Stopcock->GetRelativeLocation() + SafeDiv(FVector(1.1, -0.7, 0.7));
        return Point * Tool->Body->GetRelativeScale3D();
    }
    if (Tool->Kind == ELabToolKind::WeighingBoat)
    {
        // Seat the right rim of the boat directly between the thumb and index pinch tips.
        FVector Point = Bounds.GetCenter();
        Point.Y = Bounds.Max.Y;
        Point.Z = Bounds.Max.Z;
        Point += SafeDiv(FVector(-.3,2.5,-.1));
        return Point * Tool->Body->GetRelativeScale3D();
    }
    const bool bAmber = Tool->Kind == ELabToolKind::ReagentBottle && Bounds.GetExtent().Y * FMath::Abs(Scale.Y) < 3.4;
    float Height = .68f;
    FVector CamOffsetCm(-0.95, -1.75, 0.);
    FVector Point = Bounds.GetCenter();
    switch (Tool->Kind)
    {
        case ELabToolKind::ReagentBottle:
            Height = bAmber ? .335f : .350f;
            CamOffsetCm = bAmber ? FVector(-1.00, -1.65, 0.) : FVector(-.85, -2.05, 0.);
            break;
        case ELabToolKind::PowderJar:
            Height = .380f;
            CamOffsetCm = FVector(-.85, -2.50, 0.);
            break;
        case ELabToolKind::AlkaliJar:
            Height = .400f;
            CamOffsetCm = FVector(-1.00, -1.65, 0.);
            break;
        case ELabToolKind::AlcoholLamp:
            // Cool lower glass reservoir belly (z ~ 30 mm of 105 mm), well below the brass wick collar.
            Height = .285f;
            CamOffsetCm = FVector(-1.00, -2.20, 0.);
            break;
        case ELabToolKind::TestTubeClamp:
            Height = .5f;
            if (Tool->Body->DoesSocketExist(TEXT("tube")))
            {
                FVector Jaw=Tool->Body->GetSocketTransform(TEXT("tube"),RTS_Component).GetLocation();
                Jaw.Z=0;
                Point-=Jaw*.64;
            }
            else Point.X=Bounds.Min.X+.22*Bounds.GetSize().X;
            CamOffsetCm=FVector(-.65,-1.45,0.35);
            break;
        case ELabToolKind::GasStopper:
            // Center on the tapered black rubber plug (z = 110..142 mm of 183 mm).
            Height = 126.f/183.f;
            Point.X = Point.Y = 0.;
            CamOffsetCm = FVector(-1.57, -4.42, 2.29);
            break;
        case ELabToolKind::BunsenBurner:
            // Hold the cool lower base stem (z ~ 34 mm of 153 mm), below the 45 mm air-mix collar.
            Height = .225f;
            Point.X = 0.;
            Point.Y = 0.;
            CamOffsetCm = FVector(-.97, -4.94, .61);
            break;
        case ELabToolKind::PowderSpatula:
            // Teal handle spans z = 111..198 mm (center ~ 154 mm -> 0.778).
            Height = .778f;
            CamOffsetCm = FVector(2.44, -5.90, -.58);
            break;
        case ELabToolKind::GraduatedPipette:
            // Silicone dropper bulb belly spans z = 330..354 mm of 366 mm (0.934).
            Height = .934f;
            CamOffsetCm = FVector(-1.45, -3.77, 3.34);
            break;
        case ELabToolKind::TransferPipette:
            // Teal suction bulb belly spans z = 208..226 mm of 235 mm (0.923); glass tube is 0..188 mm.
            Height = .923f;
            CamOffsetCm = FVector(-1.36, -3.42, 3.23);
            break;
        case ELabToolKind::DigitalPhProbe:
            // Ergonomic dark handle spans z = 95..148 mm of 168 mm (cyan LED at 148..156 mm, glass 0..85 mm).
            Height = .726f;
            CamOffsetCm = FVector(-.90, -4.43, 1.37);
            break;
        case ELabToolKind::Thermometer:
            // White digital handle spans z = 162..218 mm of 220 mm; stainless shaft is 0..157 mm.
            Height = .864f;
            CamOffsetCm = FVector(-1.45, -4.50, 3.21);
            break;
        case ELabToolKind::GlassRod:
            // Teal top grip spans z = 160..186 mm of 186 mm; clear glass rod is 0..155 mm.
            Height = .930f;
            CamOffsetCm = FVector(-.77, -3.60, 1.93);
            break;
        case ELabToolKind::TubeBrush:
            // Teal handle spans z = 161..235 mm of 235 mm; wire & bristles are 0..161 mm.
            Height = .843f;
            CamOffsetCm = FVector(-.93, -3.31, 2.29);
            break;
        case ELabToolKind::FilterFunnel:
            // Hold the outer cone throat (z ~ 73 mm of 114 mm), keeping the 0..65 mm stem untouched.
            Height = .640f;
            CamOffsetCm = FVector(-1.30, -2.53, 3.63);
            break;
        case ELabToolKind::MetalTongs:
            // Scissor tongs centerline is at X ~ 68% of combined mesh width; finger loops at z = 150..180 mm.
            Height = .855f;
            Point.X = Bounds.Min.X + .68 * Bounds.GetSize().X;
            CamOffsetCm = FVector(-0.75, -1.52, 1.10);
            break;
        case ELabToolKind::Colorimeter:
            Height = .500f;
            Point.X -= 2.0 / (FMath::Abs(Scale.X) > 1.e-4 ? Scale.X : 1.);
            CamOffsetCm = FVector(-0.90, -1.65, 0.);
            break;
        default:
            Height = .680f;
            CamOffsetCm = FVector(-0.95, -1.75, 0.);
            break;
    }
    Point.Z = Bounds.Min.Z + Height * Bounds.GetSize().Z;
    // Place the tool's local grip center at CamOffsetCm relative to tool_grip_r in camera space.
    const FQuat ToolRot = ToolGripRotation(Tool, false);
    Point -= SafeDiv(ToolRot.Inverse().RotateVector(CamOffsetCm));
    return Point * Tool->Body->GetRelativeScale3D();
}

void ULabHandIKSolverComponent::Solve(USceneComponent* Arms, USceneComponent* Tool, USceneComponent* Vessel)
{
    const FName Grip(TEXT("tool_grip_r")), Cradle(TEXT("vessel_cradle_l"));
    const bool OnHand = Tool && Tool->GetAttachParent() == Arms && Tool->GetAttachSocketName() == Grip;
    bGrip = OnHand || (Tool && Tool->DoesSocketExist(Grip));
    bCradle = Vessel && Vessel->DoesSocketExist(Cradle);
    if (OnHand) Right = Arms->GetSocketTransform(Grip, RTS_Component);
    else if (bGrip) Right = Tool->GetSocketTransform(Grip).GetRelativeTransform(Arms->GetComponentTransform());
    if (bCradle) Left = Vessel->GetSocketTransform(Cradle).GetRelativeTransform(Arms->GetComponentTransform());
}

void ULabHandIKSolverComponent::UpdatePose(USkeletalMeshComponent* Mesh,ALabDirectToolActor* Held,bool bBeaker)
{
    if (!Mesh || !Mesh->GetSkeletalMeshAsset()) return;
    if (Poses.IsEmpty())
        for (const TCHAR* Path : {
            TEXT("/Game/Art/Arms/Anim_Idle_Ready.Anim_Idle_Ready"),
            TEXT("/Game/Art/Arms/Anim_Grip_ReagentBottle.Anim_Grip_ReagentBottle"),
            TEXT("/Game/Art/Arms/Anim_Pinch_PipetteDropper.Anim_Pinch_PipetteDropper"),
            TEXT("/Game/Art/Arms/Anim_Turn_BuretteStopcock.Anim_Turn_BuretteStopcock")})
            Poses.Add(LoadObject<UAnimSequence>(nullptr,Path));
    const bool bCylinderGrip = Held && (Held->Kind == ELabToolKind::ReagentBottle || Held->IsJar() ||
        Held->Kind == ELabToolKind::AlcoholLamp || Held->Kind == ELabToolKind::Colorimeter);
    const bool KitGrip=Held && (Held->Kind==ELabToolKind::TestTubeClamp || Held->Kind==ELabToolKind::GasStopper);
    const int32 Next = bBeaker ? 1 : !Held ? 0 : KitGrip ? 2 : bCylinderGrip ? 1 :
        Held->Kind == ELabToolKind::TitrationBurette ? 3 : 2;
    Pose=Next;
    if (!Cast<ULabArmsAnimInstance>(Mesh->GetAnimInstance()))
        Mesh->SetAnimInstanceClass(ULabArmsAnimInstance::StaticClass());
    auto* Anim=Cast<ULabArmsAnimInstance>(Mesh->GetAnimInstance());
    if (!Anim) return;
    Anim->ValveProgress=Next==3 ? Held->ValveAngle/90.f : -1.f;
    Anim->Clip=Poses[Next] ? Poses[Next] : Poses[0];
    Anim->bInstant=GetWorld()->GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion;
    Anim->bSideGrip=Held && Mesh->GetAttachParent() &&
        Held->Kind!=ELabToolKind::WeighingBoat && Held->Kind!=ELabToolKind::TitrationBurette;
    Anim->bSteadyPinch=Next==2 && Anim->bSideGrip;
    Anim->bCarryGrip=bBeaker;
    Anim->GripSpread=0.f;
    Anim->PinchTuck=0.f;
    Anim->BulbSqueeze=0.f;
    if (bBeaker && Mesh->GetAttachParent())
    {
        Anim->bSideGrip=true;
        Anim->GripSpread=.48f;
        Anim->RestGripFrame=Anim->GripFrame=Mesh->GetComponentQuat().Inverse()*
            Mesh->GetAttachParent()->GetComponentQuat()*FRotator(14.,-18.,0.).Quaternion();
    }
    else if (Anim->bSideGrip)
    {
        const FQuat Upright=Mesh->GetAttachParent()->GetComponentQuat();
        const FQuat ArmInv=Mesh->GetComponentQuat().Inverse();
        if (Held->IsJar() || Held->Kind==ELabToolKind::ReagentBottle)
        {
            const FQuat Tilt=Held->Body->GetComponentQuat()*FRotator(0,-90,0).Quaternion();
            const double Lift=FMath::Clamp(FMath::Acos(FMath::Clamp(FVector::DotProduct(Tilt.GetUpVector(),
                Upright.GetUpVector()),-1.,1.))/FMath::DegreesToRadians(54.),0.,1.);
            // +14 deg wrist pitch stacks all four knuckles vertically along the bottle/jar wall.
            Anim->RestGripFrame=ArmInv*Upright*FRotator(14.,-18.,0.).Quaternion();
            Anim->GripFrame=ArmInv*Tilt*FRotator(14.,-18.+18.*Lift,0.).Quaternion();
            const UStaticMesh* BodyMesh=Held->Body->GetStaticMesh();
            const bool bAmber=Held->Kind==ELabToolKind::ReagentBottle && BodyMesh &&
                BodyMesh->GetBoundingBox().GetExtent().Y*FMath::Abs(Held->Body->GetComponentScale().Y)<3.4;
            Anim->GripSpread=Held->Kind==ELabToolKind::PowderJar ? 1.f :
                (Held->Kind==ELabToolKind::AlkaliJar || bAmber) ? -0.65f : 0.f;
        }
        else if (Held->Kind==ELabToolKind::AlcoholLamp)
        {
            Anim->RestGripFrame=Anim->GripFrame=ArmInv*Upright*FRotator(14.,-18.,0.).Quaternion();
            Anim->GripSpread=0.72f;
        }
        else if (Held->Kind==ELabToolKind::PowderSpatula)
        {
            Anim->RestGripFrame=ArmInv*Upright*FRotator(10,-14,-36).Quaternion();
            Anim->GripFrame=ArmInv*Held->Body->GetComponentQuat()*ToolGripRotation(Held,false).Inverse()
                *FRotator(10,-14,-36).Quaternion();
            Anim->GripSpread=-0.58f;
            Anim->PinchTuck=0.35f;
        }
        else if (Held->Kind==ELabToolKind::MetalTongs)
        {
            Anim->RestGripFrame=Anim->GripFrame=ArmInv*Upright*FRotator(12.,-16.,0.).Quaternion();
            Anim->GripSpread=-0.32f;
            Anim->BulbSqueeze=Held->UsePulse;
        }
        else if (KitGrip)
        {
            Anim->RestGripFrame=ArmInv*Upright*FRotator(14.,-20.,0.).Quaternion();
            Anim->GripFrame=ArmInv*Held->Body->GetComponentQuat()*ToolGripRotation(Held,false).Inverse()
                *FRotator(14.,-20.,0.).Quaternion();
            Anim->GripSpread=Held->Kind==ELabToolKind::TestTubeClamp ? -0.55f : -0.35f;
            Anim->PinchTuck=Held->Kind==ELabToolKind::GasStopper ? 0.48f : 0.25f;
        }
        else if (Held->Kind==ELabToolKind::Colorimeter)
        {
            Anim->RestGripFrame=Anim->GripFrame=ArmInv*Upright*FRotator(14.,-18.,0.).Quaternion();
            Anim->GripSpread=-0.35f;
        }
        else
        {
            // Side-oriented precision pinch / narrow-barrel grip for pipettes, probes, rods, brush, funnel & burner.
            Anim->RestGripFrame=Anim->GripFrame=ArmInv*Upright*FRotator(14.,-20.,0.).Quaternion();
            switch (Held->Kind)
            {
            case ELabToolKind::GraduatedPipette:
                Anim->GripSpread=-0.22f;
                Anim->PinchTuck=1.0f;
                Anim->BulbSqueeze=Anim->bInstant ? 0.f : .08f*Held->UsePulse;
                break;
            case ELabToolKind::TransferPipette:
                Anim->GripSpread=-0.32f;
                Anim->PinchTuck=1.0f;
                Anim->BulbSqueeze=Anim->bInstant ? 0.f : .08f*Held->UsePulse;
                break;
            case ELabToolKind::GlassRod:
                Anim->GripSpread=-0.55f;
                Anim->PinchTuck=1.0f;
                Anim->BulbSqueeze=.64f;
                break;
            case ELabToolKind::Thermometer:
                Anim->GripSpread=-0.25f;
                Anim->PinchTuck=0.75f;
                Anim->BulbSqueeze=.32f;
                break;
            case ELabToolKind::DigitalPhProbe:
                Anim->GripSpread=-0.38f;
                Anim->PinchTuck=0.65f;
                Anim->BulbSqueeze=.32f;
                break;
            case ELabToolKind::TubeBrush:
                Anim->GripSpread=-0.52f;
                Anim->PinchTuck=0.45f;
                Anim->BulbSqueeze=.54f;
                break;
            case ELabToolKind::BunsenBurner:
                Anim->RestGripFrame=Anim->GripFrame=ArmInv*Upright*FRotator(14.,-20.,-36.).Quaternion();
                Anim->GripSpread=-0.48f;
                Anim->PinchTuck=.85f;
                break;
            case ELabToolKind::FilterFunnel:
                Anim->GripSpread=-0.15f;
                Anim->PinchTuck=0.70f;
                break;
            default:
                break;
            }
        }
    }
    Anim->Reach=Held && Held->HasCap() ? Held->ReachWeight : 0.f;
    if (Anim->Reach>0)
    {
        const FTransform Space=Mesh->GetComponentTransform();
        // Work in the cap frame. A tilted world AABB raises and offsets
        // the wrist as the player looks up or down.
        const FTransform Cap=Held->Cap->GetComponentTransform();
        const FBox Box=Held->Cap->GetStaticMesh()->GetBoundingBox();
        const FVector Top=Cap.TransformPosition(FVector(Box.GetCenter().X,Box.GetCenter().Y,Box.Max.Z));
        Anim->CapRadiusCm=Box.GetExtent().X*Cap.GetScale3D().GetAbs().X;
        const FQuat Twist(FVector::UpVector,-.67+.61*Held->Twist());
        Anim->Contact=FTransform(Space.InverseTransformRotation(Held->Body->GetComponentQuat()*Twist),
                                 Space.InverseTransformPosition(Top));
    }
}
