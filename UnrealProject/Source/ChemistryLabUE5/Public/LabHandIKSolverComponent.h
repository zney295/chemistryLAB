#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LabHandIKSolverComponent.generated.h"

class USkeletalMeshComponent;
class USceneComponent;

UCLASS(ClassGroup=Lab, meta=(BlueprintSpawnableComponent))
class CHEMISTRYLABUE5_API ULabHandIKSolverComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly) FTransform Right;
    UPROPERTY(BlueprintReadOnly) FTransform Left;
    UPROPERTY(BlueprintReadOnly) bool bGrip = false;
    UPROPERTY(BlueprintReadOnly) bool bCradle = false;
    UPROPERTY(Transient) TArray<TObjectPtr<class UAnimSequence>> Poses;
    int32 Pose = INDEX_NONE;
    static FVector GripPoint(const class ALabDirectToolActor* Tool);
    static FQuat ToolGripRotation(const class ALabDirectToolActor* Tool, bool bReducedMotion);
    void UpdatePose(USkeletalMeshComponent* Mesh,class ALabDirectToolActor* Held,bool bBeaker=false);
    void Solve(USceneComponent* Arms, USceneComponent* Tool, USceneComponent* Vessel);
};
