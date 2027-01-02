#include "LabArmsAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"

namespace
{
// Offsets from the authored bottle grip, measured in the closure frame.
// Wrist in cm above the cap, MCP/PIP/DIP flexion and abduction in degrees.
struct FClosureGrip
{
    FVector Wrist;
    FVector Flex[5];
    double Spread[5];
    double ThumbRoll,ThumbOpposition;
};
const FClosureGrip StopperGrip{
    {-9.599,-.410,5.477},
    {{-1.53,5.27,1.50},{-10.74,7.24,2.29},{-2.44,4.01,.97},{-1.56,1.39,.39},{11.97,-.66,-.70}},
    {1.80,3.21,5.40,-.87,-24.19},-12.10,-9.57};
const FClosureGrip ScrewGrip{
    {-9.463,-.629,5.607},
    {{-4.27,-7.67,-1.19},{-11.74,-4.42,-.52},{-4.09,-.68,-.28},{-1.66,-.64,-.22},{14.70,11.55,5.85}},
    {4.26,2.76,1.81,-.85,-20.40},-9.76,-8.49};
const FClosureGrip JarGrip{
    {-9.827,-1.757,5.725},
    {{-18.54,-10.80,-.66},{-22.34,-6.70,1.82},{.15,-2.02,1.19},{-.95,-2.34,.03},{26.11,17.84,4.65}},
    {6.76,1.81,-1.33,-.89,-15.31},-6.31,-6.79};

struct FLabArmsProxy final : FAnimInstanceProxy
{
    explicit FLabArmsProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}
    // All clips remain referenced by the solver. Copy game-thread inputs only here.
    UAnimSequence* Sequence = nullptr;
    TArray<FTransform> From, Last;
    double Time = 0;
    float Fade = 1, Reach = 0;
    FTransform Contact;
    float CapRadiusCm=2.485f;
    bool bCarryGrip=false;
    FQuat RestGripFrame=FQuat::Identity;
    FQuat GripFrame=FQuat::Identity;
    float GripWeight=0;
    float GripSpread=0;
    float PinchTuck=0;
    float BulbSqueeze=0;
    bool bTurningValve=false;
    bool bShortPour=false;
    float DrawerReach=0.f;
    double RigLift=0.;
    FQuat ViewFrame=FQuat::Identity;

    void PreUpdate(UAnimInstance* Instance,float Dt) override
    {
        FAnimInstanceProxy::PreUpdate(Instance,Dt);
        auto* Arms=CastChecked<ULabArmsAnimInstance>(Instance);
        const bool Changed=Sequence!=Arms->Clip;
        if (Changed)
        {
            From=Last;
            Fade=From.IsEmpty() ? 1.f : 0.f;
            Sequence=Arms->Clip;
            Time=0;
        }
        // The first delta belongs to the old clip. A hitch before the input
        // (loading the next tool, for example) must not skip the transition.
        if (Arms->bInstant) Fade=1.f;
        else if (!Changed) Fade=FMath::Min(1.f,Fade+Dt/.18f);
        Arms->Transition=Fade;
        bTurningValve=Arms->ValveProgress>=0;
        bShortPour=Arms->bInstant && Arms->bSideGrip &&
            Arms->GripFrame.AngularDistance(Arms->RestGripFrame)>FMath::DegreesToRadians(8.);
        DrawerReach=Arms->bInstant || bTurningValve ? 0.f : Arms->DrawerReach;
        const USkeletalMeshComponent* Mesh=Instance->GetSkelMeshComponent();
        RigLift=Mesh ? FMath::Max(0.,Mesh->GetRelativeLocation().Z) : 0.;
        if (Mesh && Mesh->GetAttachParent())
            ViewFrame=Mesh->GetComponentQuat().Inverse()*Mesh->GetAttachParent()->GetComponentQuat();
        // The Blender clip turns out and back. Sample its first half from the actual valve.
        if (Arms->ValveProgress>=0 && Sequence)
            Time=FMath::Acos(1.f-2.f*Arms->ValveProgress)*Sequence->GetPlayLength()/(2.f*PI);
        // The authored finger sway is for idle poses. A closed hand on
        // rigid glass must keep the same spacing across the whole twist.
        else Time=Arms->bInstant || Arms->bSteadyPinch || Arms->bCarryGrip ||
            Arms->Reach>0.f || Changed ? 0. : Time+Dt;
        Reach=Arms->bInstant ? 0.f : Arms->Reach;
        Contact=Arms->Contact;
        CapRadiusCm=Arms->CapRadiusCm;
        bCarryGrip=Arms->bCarryGrip;
        if (Arms->bSideGrip)
        {
            RestGripFrame=Arms->RestGripFrame;
            GripFrame=Arms->GripFrame;
        }
        const float Goal=Arms->bSideGrip ? 1.f : 0.f;
        GripWeight=Arms->bInstant ? Goal : FMath::FInterpConstantTo(GripWeight,Goal,Dt,5.5f);
        const float SpreadGoal=Arms->bSideGrip ? Arms->GripSpread : 0.f;
        GripSpread=Arms->bInstant ? SpreadGoal : FMath::FInterpConstantTo(GripSpread,SpreadGoal,Dt,5.5f);
        const float TuckGoal=Arms->bSideGrip ? Arms->PinchTuck : 0.f;
        PinchTuck=Arms->bInstant ? TuckGoal : FMath::FInterpTo(PinchTuck,TuckGoal,Dt,12.f);
        const float SqueezeGoal=Arms->bSideGrip ? Arms->BulbSqueeze : 0.f;
        BulbSqueeze=Arms->bInstant ? SqueezeGoal :
            FMath::Lerp(BulbSqueeze,SqueezeGoal,1.f-FMath::Exp(-16.f*Dt));
    }

    bool Evaluate(FPoseContext& Out) override
    {
        Out.ResetToRefPose();
        if (!Sequence || Sequence->GetPlayLength()<=0) return true;
        FAnimationPoseData Data(Out);
        Sequence->GetAnimationPose(Data,FAnimExtractContext(FMath::Fmod(Time,double(Sequence->GetPlayLength()))));
        auto& Pose=Out.Pose;
        Last.SetNum(Pose.GetNumBones());
        const float Alpha=FMath::SmoothStep(0.f,1.f,Fade);
        for (auto I:Pose.ForEachBoneIndex())
        {
            FTransform Target=Pose[I];
            if (Alpha<1 && From.Num()==Last.Num()) Pose[I].Blend(From[I.GetInt()],Target,Alpha);
            Last[I.GetInt()]=Pose[I];
        }
        PlaceHand(Pose);
        return true;
    }

    void PlaceHand(FCompactPose& Pose) const
    {
        const auto& Bones=Pose.GetBoneContainer();
        auto Index=[&](FName Name) {
            return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(Name)));
        };
        const auto Wrist=Index(TEXT("hand_l")), Elbow=Index(TEXT("lowerarm_l"));
        const auto Middle=Index(TEXT("middle_01_l")), Finger=Index(TEXT("index_01_l")), Pinky=Index(TEXT("pinky_01_l"));
        if (Wrist.GetInt()<0 || Elbow.GetInt()<0 || Middle.GetInt()<0 || Finger.GetInt()<0 || Pinky.GetInt()<0) return;
        auto Component=[&](FCompactPoseBoneIndex I) {
            FTransform T=Pose[I];
            while ((I=Pose.GetParentBoneIndex(I)).GetInt()>=0) T*=Pose[I];
            return T;
        };
        if (GripWeight>0)
        {
            // Keep the forearm anchored along its upright bottom-right approach while
            // pronating around its own axis during pours so the sleeve never swings
            // across the camera lens, and let the wrist carry the full tilt to tool_grip_r.
            const auto R=Index(TEXT("hand_r")), L=Index(TEXT("lowerarm_r")), G=Index(TEXT("tool_grip_r"));
            const auto M=Index(TEXT("middle_01_r")), I=Index(TEXT("index_01_r")), P=Index(TEXT("pinky_01_r"));
            if (R.GetInt()>=0 && L.GetInt()>=0 && G.GetInt()>=0 && M.GetInt()>=0 && I.GetInt()>=0 && P.GetInt()>=0)
            {
                const float SmoothGrip=FMath::SmoothStep(0.f,1.f,GripWeight);
                const FVector Origin=Component(G).GetLocation();
                const FQuat Current=FRotationMatrix::MakeFromXZ(Component(M).GetLocation()-Component(R).GetLocation(),
                    Component(I).GetLocation()-Component(P).GetLocation()).ToQuat();
                const FQuat BaseDelta=FQuat::Slerp(FQuat::Identity,RestGripFrame*Current.Inverse(),SmoothGrip);
                const FQuat PourDelta=FQuat::Slerp(FQuat::Identity,GripFrame*RestGripFrame.Inverse(),SmoothGrip);
                const FTransform CompL=Component(L), CompR=Component(R);
                const FTransform BaseFore(BaseDelta*CompL.GetRotation(),
                    Origin+BaseDelta.RotateVector(CompL.GetLocation()-Origin),CompL.GetScale3D());
                const FTransform BaseHand(BaseDelta*CompR.GetRotation(),
                    Origin+BaseDelta.RotateVector(CompR.GetLocation()-Origin),CompR.GetScale3D());
                const FVector ForeAxis=(BaseHand.GetLocation()-BaseFore.GetLocation()).GetSafeNormal();
                FQuat Swing,Twist;
                PourDelta.ToSwingTwist(ForeAxis,Swing,Twist);
                const FQuat ForePour=FQuat::Slerp(FQuat::Identity,Swing,.12f)*FQuat::Slerp(FQuat::Identity,Twist,.65f);
                FTransform NewFore=BaseFore;
                NewFore.SetLocation(BaseHand.GetLocation()+ForePour.RotateVector(BaseFore.GetLocation()-BaseHand.GetLocation()));
                NewFore.SetRotation(ForePour*BaseFore.GetRotation());
                FTransform NewHand=BaseHand;
                NewHand.SetRotation(PourDelta*BaseHand.GetRotation());
                Pose[L]=NewFore.GetRelativeTransform(Component(Pose.GetParentBoneIndex(L)));
                Pose[R]=NewHand.GetRelativeTransform(NewFore);
                if (FMath::Abs(GripSpread)>1.e-3f)
                {
                    // Adapt right-hand finger wrap smoothly to wider jars (+Spread) or narrower handles (-Spread).
                    const FVector SpreadAxis=GripFrame.GetUpVector();
                    const double FingerRad=FMath::DegreesToRadians(3.6*double(GripSpread)*double(SmoothGrip));
                    for (const TCHAR* Name : {TEXT("index_01_r"),TEXT("middle_01_r"),TEXT("ring_01_r"),TEXT("pinky_01_r"),
                                              TEXT("index_02_r"),TEXT("middle_02_r"),TEXT("ring_02_r"),TEXT("pinky_02_r"),
                                              TEXT("index_03_r"),TEXT("middle_03_r"),TEXT("ring_03_r"),TEXT("pinky_03_r")})
                    {
                        const auto Bone=Index(Name);
                        if (Bone.GetInt()<0) continue;
                        const FQuat Frame=Component(Pose.GetParentBoneIndex(Bone)).GetRotation();
                        const FQuat Delta(SpreadAxis,FingerRad);
                        Pose[Bone].SetRotation(Frame.Inverse()*Delta*Frame*Pose[Bone].GetRotation());
                    }
                    const auto Thumb=Index(TEXT("thumb_01_r"));
                    if (Thumb.GetInt()>=0)
                    {
                        const FQuat Frame=Component(Pose.GetParentBoneIndex(Thumb)).GetRotation();
                        const FQuat Delta(SpreadAxis,FMath::DegreesToRadians(-5.5*double(GripSpread)*double(SmoothGrip)));
                        Pose[Thumb].SetRotation(Frame.Inverse()*Delta*Frame*Pose[Thumb].GetRotation());
                    }
                }
                if (bCarryGrip)
                {
                    // The beaker has a straight wall. Open the knuckles,
                    // then bring the distal pads round to meet the glass.
                    static const FName Joints[5][3]={
                        {TEXT("index_01_r"),TEXT("index_02_r"),TEXT("index_03_r")},
                        {TEXT("middle_01_r"),TEXT("middle_02_r"),TEXT("middle_03_r")},
                        {TEXT("ring_01_r"),TEXT("ring_02_r"),TEXT("ring_03_r")},
                        {TEXT("pinky_01_r"),TEXT("pinky_02_r"),TEXT("pinky_03_r")},
                        {TEXT("thumb_01_r"),TEXT("thumb_02_r"),TEXT("thumb_03_r")}};
                    static constexpr double Bend[5][3]={{-8.74,1.90,6.22},{-10.32,-.31,4.11},
                        {-11.74,2.61,5.97},{-10.95,8.48,10.17},{-2.21,4.38,8.95}};
                    for (int32 Digit=0;Digit<5;++Digit)
                        for (int32 Link=2;Link>=0;--Link)
                        {
                            const auto Bone=Index(Joints[Digit][Link]);
                            if (Bone.GetInt()<0) continue;
                            const FQuat Frame=Component(Pose.GetParentBoneIndex(Bone)).GetRotation();
                            const FQuat Delta(ViewFrame.GetUpVector(),FMath::DegreesToRadians(Bend[Digit][Link]*SmoothGrip));
                            Pose[Bone].SetRotation(Frame.Inverse()*Delta*Frame*Pose[Bone].GetRotation());
                        }
                }
                if (PinchTuck>1.e-3f || BulbSqueeze>1.e-3f)
                {
                    // Tuck lower fingers (ring/pinky) into the palm on bulb pipettes & short handles
                    // so only thumb + index/middle pinch the rubber bulb or ergonomic grip, never the glass stem.
                    const FVector Across=(Component(P).GetLocation()-Component(I).GetLocation()).GetSafeNormal();
                    if (PinchTuck>1.e-3f)
                    {
                        const FQuat RingCurl(Across,.33*double(PinchTuck)*double(SmoothGrip));
                        const FQuat PinkyCurl(Across,.40*double(PinchTuck)*double(SmoothGrip));
                        for (const TCHAR* Name : {TEXT("ring_01_r"),TEXT("ring_02_r"),TEXT("ring_03_r")})
                        {
                            const auto Joint=Index(Name);
                            if (Joint.GetInt()<0) continue;
                            const FQuat Frame=Component(Pose.GetParentBoneIndex(Joint)).GetRotation();
                            Pose[Joint].SetRotation(Frame.Inverse()*RingCurl*Frame*Pose[Joint].GetRotation());
                        }
                        for (const TCHAR* Name : {TEXT("pinky_01_r"),TEXT("pinky_02_r"),TEXT("pinky_03_r")})
                        {
                            const auto Joint=Index(Name);
                            if (Joint.GetInt()<0) continue;
                            const FQuat Frame=Component(Pose.GetParentBoneIndex(Joint)).GetRotation();
                            Pose[Joint].SetRotation(Frame.Inverse()*PinkyCurl*Frame*Pose[Joint].GetRotation());
                        }
                    }
                    if (BulbSqueeze>1.e-3f)
                    {
                        const FQuat PinchCurl(Across,.15*double(BulbSqueeze)*double(SmoothGrip));
                        for (const TCHAR* Name : {TEXT("index_01_r"),TEXT("index_02_r"),TEXT("index_03_r"),
                                                  TEXT("middle_01_r"),TEXT("middle_02_r")})
                        {
                            const auto Joint=Index(Name);
                            if (Joint.GetInt()<0) continue;
                            const FQuat Frame=Component(Pose.GetParentBoneIndex(Joint)).GetRotation();
                            Pose[Joint].SetRotation(Frame.Inverse()*PinchCurl*Frame*Pose[Joint].GetRotation());
                        }
                        const FVector ThumbAxis=GripFrame.GetUpVector();
                        for (const TCHAR* Name : {TEXT("thumb_01_r"),TEXT("thumb_02_r")})
                        {
                            const auto Joint=Index(Name);
                            if (Joint.GetInt()<0) continue;
                            const FQuat Frame=Component(Pose.GetParentBoneIndex(Joint)).GetRotation();
                            const FQuat Delta(ThumbAxis,.14*double(BulbSqueeze)*double(SmoothGrip));
                            Pose[Joint].SetRotation(Frame.Inverse()*Delta*Frame*Pose[Joint].GetRotation());
                        }
                    }
                }
            }
        }
        if (bTurningValve || bShortPour || DrawerReach>0.f || GripWeight>0.f)
        {
            // A rail reach points down, a valve reach comes from the side.
            // Keep the cuff behind the wrist and preserve the hand transform.
            const auto R=Index(TEXT("hand_r")), L=Index(TEXT("lowerarm_r"));
            if (R.GetInt()>=0 && L.GetInt()>=0)
            {
                const FTransform Hand=Component(R);
                FTransform Sleeve=Component(L);
                const FVector Axis=Sleeve.GetLocation()-Hand.GetLocation();
                // Bend the elbow down and back on raised pours. Preserve the
                // hand transform so the fingers retain their authored grip.
                const bool SideGrip=!bTurningValve && !bShortPour && DrawerReach<=0.f;
                const FVector Approach=FMath::Lerp(FVector(-.87,.60,-.83),FVector(-1.08,.88,-.93),
                    FMath::SmoothStep(3.,15.,RigLift));
                const FVector Direction=bTurningValve ? FVector(-.78,1.,-.14) :
                    bShortPour ? FVector(-1.,.83,-.90) : SideGrip ? Approach : FVector(-.63,.42,-1.);
                const double Weight=bTurningValve || bShortPour ? 1. : double(SideGrip ? GripWeight : DrawerReach);
                const FVector Goal=FMath::Lerp(Axis.GetSafeNormal(),
                    ViewFrame.RotateVector(Direction.GetSafeNormal()),Weight).GetSafeNormal();
                Sleeve.SetLocation(Hand.GetLocation()+Goal*Axis.Size());
                Sleeve.SetRotation(FQuat::FindBetweenNormals(Axis.GetSafeNormal(),Goal)*Sleeve.GetRotation());
                Pose[L]=Sleeve.GetRelativeTransform(Component(Pose.GetParentBoneIndex(L)));
                Pose[R]=Hand.GetRelativeTransform(Sleeve);
                if (DrawerReach>0.f)
                {
                    // Flex the two distal joints around the horizontal rail.
                    // Rotate around the knuckle line, retaining the thumb on the near side.
                    const auto A=Index(TEXT("index_01_r")), B=Index(TEXT("pinky_01_r"));
                    if (A.GetInt()>=0 && B.GetInt()>=0)
                    {
                        const FVector Across=(Component(B).GetLocation()-Component(A).GetLocation()).GetSafeNormal();
                        const FQuat Bend(Across,.42*Weight);
                        for (const TCHAR* Name:{TEXT("index_02_r"),TEXT("middle_02_r"),TEXT("ring_02_r"),TEXT("pinky_02_r"),
                                               TEXT("index_03_r"),TEXT("middle_03_r"),TEXT("ring_03_r"),TEXT("pinky_03_r")})
                        {
                            const auto Joint=Index(Name);
                            if (Joint.GetInt()<0) continue;
                            const FQuat Frame=Component(Pose.GetParentBoneIndex(Joint)).GetRotation();
                            Pose[Joint].SetRotation(Frame.Inverse()*Bend*Frame*Pose[Joint].GetRotation());
                        }
                    }
                }
            }
        }
        const FTransform Old=Component(Wrist);
        const FTransform Arm=Component(Elbow);
        // Use the authored knuckles as palm axes, independent of FBX bone roll.
        const FQuat Basis=FRotationMatrix::MakeFromXY(Pose[Middle].GetTranslation(),
            Pose[Finger].GetTranslation()-Pose[Pinky].GetTranslation()).ToQuat();
        const FQuat Aim=Contact.GetRotation();
        const double Unit=FVector::Distance(Old.GetLocation(),Arm.GetLocation())/27.;
        const FClosureGrip& Fit=CapRadiusCm<2.f ? StopperGrip : CapRadiusCm>3.f ? JarGrip : ScrewGrip;
        const FVector Goal=Contact.GetLocation()+Aim.RotateVector(Fit.Wrist*Unit);
        FVector Point=FMath::Lerp(Old.GetLocation(),Goal,double(Reach));
        Point+=Aim.GetUpVector()*(16.*Unit*Reach*(1.-Reach));
        FTransform NewArm=Arm;
        // Lead from below and left. The sleeve must leave the near field
        // through the bottom of the frame as the wrist comes over the cap.
        const FVector Ready=(Old.GetLocation()-Arm.GetLocation()).GetSafeNormal();
        const FVector Raised=ViewFrame.RotateVector(FVector(.56,.35,1.).GetSafeNormal());
        const FVector Axis=FMath::Lerp(Ready,Raised,double(Reach)).GetSafeNormal();
        const double Length=FVector::Distance(Old.GetLocation(),Arm.GetLocation());
        NewArm.SetLocation(Point-Axis*Length);
        NewArm.SetRotation(FQuat::FindBetweenNormals((Old.GetLocation()-Arm.GetLocation()).GetSafeNormal(),Axis)*Arm.GetRotation());
        // Drop the whole chain at rest, retaining the cap contact at full reach.
        // Moving the whole rig to a raised outlet must not lift the idle left hand.
        const FVector RestOffset(0,0,-(52.+RigLift)*Unit*(1.-Reach));
        NewArm.AddToTranslation(RestOffset);
        Point+=RestOffset;
        FTransform Hand=Old;
        Hand.SetLocation(Point);
        Hand.SetRotation(FQuat::Slerp(Old.GetRotation(),Aim*Basis.Inverse(),Reach));
        Pose[Elbow]=NewArm.GetRelativeTransform(Component(Pose.GetParentBoneIndex(Elbow)));
        Pose[Wrist]=Hand.GetRelativeTransform(NewArm);
        for (auto I : {Finger,Middle,Index(TEXT("ring_01_l")),Pinky,
                       Index(TEXT("index_02_l")),Index(TEXT("middle_02_l")),Index(TEXT("ring_02_l")),Index(TEXT("pinky_02_l"))})
        {
            if (I.GetInt()<0) continue;
            const auto Parent=Pose.GetParentBoneIndex(I);
            const FQuat Frame=Component(Parent).GetRotation();
            const FQuat Curl(Aim.GetRightVector(),(Parent==Wrist ? .46 : .63)*Reach);
            Pose[I].SetRotation(Frame.Inverse()*Curl*Frame*Pose[I].GetRotation());
        }
        // Work fingertip to knuckle so each axis is expressed in the same
        // pre-contact frame. The thumb opposes the first two fingers.
        if (Reach<=0.f) return;
        static const FName Joints[5][3]={
            {TEXT("index_01_l"),TEXT("index_02_l"),TEXT("index_03_l")},
            {TEXT("middle_01_l"),TEXT("middle_02_l"),TEXT("middle_03_l")},
            {TEXT("ring_01_l"),TEXT("ring_02_l"),TEXT("ring_03_l")},
            {TEXT("pinky_01_l"),TEXT("pinky_02_l"),TEXT("pinky_03_l")},
            {TEXT("thumb_01_l"),TEXT("thumb_02_l"),TEXT("thumb_03_l")}};
        for (int32 Digit=0;Digit<5;++Digit)
            for (int32 Link=2;Link>=0;--Link)
            {
                const auto Bone=Index(Joints[Digit][Link]);
                if (Bone.GetInt()<0) continue;
                const FVector Angles(Digit==4 && Link==0 ? Fit.ThumbRoll : 0.,Fit.Flex[Digit][Link],
                    Link==0 ? Fit.Spread[Digit] : Digit==4 && Link==1 ? Fit.ThumbOpposition : 0.);
                const FQuat Delta=FQuat::MakeFromRotationVector(Aim.RotateVector(Angles)*FMath::DegreesToRadians(double(Reach)));
                const FQuat Frame=Component(Pose.GetParentBoneIndex(Bone)).GetRotation();
                Pose[Bone].SetRotation(Frame.Inverse()*Delta*Frame*Pose[Bone].GetRotation());
            }
    }
};
}

FAnimInstanceProxy* ULabArmsAnimInstance::CreateAnimInstanceProxy() { return new FLabArmsProxy(this); }
void ULabArmsAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }
