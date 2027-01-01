#include "LabChemistCharacter.h"
#if WITH_EDITOR
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "LabArmsAnimInstance.h"
#include "LabDirectToolActor.h"
#include "LabMenuOverlay.h"
#include "LabSimSubsystem.h"
#include "LabVesselActor.h"
#include "Misc/FileHelper.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "StaticMeshResources.h"
#include "UnrealClient.h"

namespace
{
// Measure the evaluated LOD, including the glove's skin weights. Bone centres
// alone do not catch a fingertip or the fleshy part of the palm entering glass.
bool RecordContact(USkeletalMeshComponent* Arms, UStaticMeshComponent* Surface,
                   UStaticMeshComponent* Neck, const FString& Name)
{
    const auto* Anim=Cast<ULabArmsAnimInstance>(Arms->GetAnimInstance());
    auto* Render=Arms->GetSkeletalMeshRenderData();
    const auto* Weights=Arms->GetSkinWeightBuffer(0);
    if (!Render || !Weights || !Anim || !Surface->GetStaticMesh()) return false;
    const auto& LOD=Render->LODRenderData[0];
    TArray<FMatrix44f> Matrices;
    Arms->GetCurrentRefToLocalMatrices(Matrices,0);
    TArray<FVector3f> Points;
    USkinnedMeshComponent::ComputeSkinnedPositions(Arms,Points,Matrices,LOD,*Weights);
    if (!Points.Num()) return false;
    const FQuat Rotation=Neck ? Arms->GetComponentQuat()*Anim->Contact.GetRotation() :
        Surface->GetComponentQuat();
    const FVector BoxCentre=Surface->GetStaticMesh()->GetBoundingBox().GetCenter();
    const FVector Centre=Surface->GetComponentTransform().TransformPosition(
        Neck ? BoxCentre : FVector(0,0,BoxCentre.Z));
    const FTransform Frame(Rotation,Centre);
    FString Data;
    auto Position=[&](const FVector& World)
    {
        const FVector P=Frame.InverseTransformPosition(World);
        Data.Appendf(TEXT(" %.5f %.5f %.5f"),P.X,P.Y,P.Z);
    };
    for (int32 I=0; I<Arms->GetNumBones(); ++I)
    {
        Data.Appendf(TEXT("J %d %s"),I,*Arms->GetBoneName(I).ToString());
        Position(Arms->GetBoneLocation(Arms->GetBoneName(I)));
        Data.AppendChar('\n');
    }
    for (auto* Object : {Surface,Neck})
    {
        if (!Object) continue;
        const auto& Buffer=Object->GetStaticMesh()->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
        for (uint32 I=0; I<Buffer.GetNumVertices(); ++I)
        {
            Data.AppendChar(Object==Neck ? 'N' : 'S');
            Position(Object->GetComponentTransform().TransformPosition(FVector(Buffer.VertexPosition(I))));
            Data.AppendChar('\n');
        }
    }
    for (const auto& Section:LOD.RenderSections)
    {
        for (int32 J=0; J<Section.GetNumVertices(); ++J)
        {
            const int32 I=Section.GetVertexBufferIndex()+J;
            const FVector World=Arms->GetComponentTransform().TransformPosition(FVector(Points[I]));
            if (FVector::DistSquared(World,Centre)>FMath::Square(23.)) continue;
            Data.AppendChar('V');
            Position(World);
            for (int32 K=0; K<Section.MaxBoneInfluences; ++K)
            {
                const auto Weight=Weights->GetBoneWeight(I,K);
                if (Weight) Data.Appendf(TEXT(" %d %d"),Section.BoneMap[Weights->GetBoneIndex(I,K)],Weight);
            }
            Data.AppendChar('\n');
        }
    }
    const FString Root=FPaths::ProjectDir()/TEXT("Saved/ContactAudit");
    IFileManager::Get().MakeDirectory(*Root,true);
    return FFileHelper::SaveStringToFile(Data,*(Root/(Name+TEXT(".txt"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
}

void ALabChemistCharacter::ContactFrame()
{
    auto Fail=[&](const TCHAR* Message)
    {
        UE_LOG(LogTemp,Error,TEXT("LAB_CONTACT_FAIL shot=%d %s"),ReviewShot,Message);
        FPlatformMisc::RequestExit(false);
    };
    auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    if (Menu)
    {
        Lab->Profile.bReducedMotion=false;
        Lab->SetMode(ELabMode::ChaosSandbox);
        auto Keep=Menu;
        Keep->Enter();
        return;
    }
    static constexpr const TCHAR* Names[]={TEXT("06_BeakerGrip"),TEXT("12_CapContact"),
        TEXT("13_ToggleCap"),TEXT("14_CapLift"),TEXT("15_WideCap"),TEXT("16_AmberCap")};
    const bool PoseOnly=FParse::Param(FCommandLine::Get(),TEXT("LabContactDataOnly"));
    if (!PendingGripShot.IsEmpty())
    {
        if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*PendingGripShot)<=0) return;
        PendingGripShot.Empty();
        ++ReviewShot;
        ReviewFrames=0;
    }
    if (ReviewShot>=int32(UE_ARRAY_COUNT(Names)))
    {
        UE_LOG(LogTemp,Display,TEXT("LAB_CONTACT_PASS"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    Camera->bUsePawnControlRotation=false;
    auto Aim=[&](FVector At,FVector Offset,float Fov)
    {
        Camera->SetWorldLocationAndRotation(At+Offset,(-Offset).Rotation());
        Camera->SetFieldOfView(Fov);
    };
    const bool Beaker=!ReviewShot;
    if (!ReviewFrames)
    {
        if (CarryingBeaker()) ReturnBeaker();
        if (Held)
        {
            Held->CustomTimeDilation=1.f;
            auto* Old=Held.Get();
            Aim(FVector(-48,45,95),FVector(0,0,55),65);
            Grab();
            if (Held) { Fail(TEXT("placement")); return; }
            Old->ResetTool();
        }
        if (Beaker)
        {
            auto* Cup=NearestVessel(FVector(-14,34,95));
            if (!Cup) { Fail(TEXT("beaker")); return; }
            Aim(Cup->Glass->Bounds.Origin,FVector(-44,0,24),65);
            GrabWithModifier(true);
            if (CarriedBeaker.Get()!=Cup) { Fail(TEXT("carry")); return; }
        }
        else
        {
            const FString Key=ReviewShot==4 ? TEXT("glucose") : ReviewShot==5 ? TEXT("silver-nitrate") : TEXT("water");
            for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
                if (It->HasCap() && It->Chemical==Key && !It->ActorHasTag(TEXT("CabinetTray")))
                {
                    for (const FVector& Offset : {FVector(-36,0,24),FVector(0,0,36),FVector(0,35,14)})
                    {
                        Aim(It->Body->Bounds.Origin,Offset,65);
                        if (Trace()==*It) { Grab(); break; }
                    }
                    if (Held) break;
                }
            if (!Held || Held->Chemical!=Key) { Fail(TEXT("bottle")); return; }
        }
    }
    if (Beaker) Aim(FVector(-48,45,95),FVector(-102,0,93),72);
    else Aim(FVector(0,0,102),FVector(-85,-8,25),72);
    ++ReviewFrames;
    if (ReviewFrames<54) return;
    if (!Beaker)
    {
        if (ReviewFrames==54) { Uncap(); return; }
        const float Goal=ReviewShot==1 ? 0.f : ReviewShot==3 ? .91f : .25f;
        if (Held->ReachWeight<.999f || Held->Twist()<Goal)
        {
            if (ReviewFrames>125) Fail(TEXT("cap contact"));
            return;
        }
        if (Held->CustomTimeDilation>0)
        {
            Held->CustomTimeDilation=0;
            ReviewFrames=130;
        }
        if (ReviewFrames<139) return;
    }
    const FString Name=Names[ReviewShot];
    if (!RecordContact(Arms,Beaker ? CarriedBeaker->Glass.Get() : Held->Cap.Get(),
                       Beaker ? nullptr : Held->Body.Get(),Name)) { Fail(TEXT("mesh readback")); return; }
    UE_LOG(LogTemp,Display,TEXT("LAB_CONTACT_FRAME %s"),*Name);
    if (PoseOnly) { ++ReviewShot; ReviewFrames=0; return; }
    const auto Folder=FParse::Param(FCommandLine::Get(),TEXT("LabPotato")) ? TEXT("Waves_Hands_DX11") : TEXT("Waves_Hands_DX12");
    GripAuditFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../Reports/VisualReview")/Folder);
    IFileManager::Get().MakeDirectory(*GripAuditFolder,true);
    PendingGripShot=GripAuditFolder/(Name+TEXT(".png"));
    FScreenshotRequest::RequestScreenshot(PendingGripShot,true,false);
}
#endif
