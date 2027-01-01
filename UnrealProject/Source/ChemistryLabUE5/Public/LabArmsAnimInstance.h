#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "LabArmsAnimInstance.generated.h"

UCLASS(Transient)
class CHEMISTRYLABUE5_API ULabArmsAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<class UAnimSequence> Clip;
    bool bInstant = false;
    bool bSteadyPinch = false;
    float ValveProgress = -1.f;
    float DrawerReach = 0.f;
    float Reach = 0;
    float Transition = 1; // Current normalized clip time within a crossfade.
    FTransform Contact;
    float CapRadiusCm=2.485f;
    bool bCarryGrip=false;
    bool bSideGrip=false;
    float GripSpread=0.f;
    float PinchTuck=0.f;
    float BulbSqueeze=0.f;
    FQuat RestGripFrame=FQuat::Identity;
    FQuat GripFrame=FQuat::Identity;
    FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
