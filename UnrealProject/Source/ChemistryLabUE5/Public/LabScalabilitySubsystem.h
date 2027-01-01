#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LabScalabilitySubsystem.generated.h"

UENUM(BlueprintType)
enum class ELabGraphicsTier : uint8
{
    PotatoDX11_iGPU, Balanced_BakedSSR, High_Lumen, Ultra_SubstrateNiagara
};

UCLASS()
class CHEMISTRYLABUE5_API ULabScalabilitySubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    float ResolutionPercent = 100;
    static float DefaultScale(int32 Level)
    {
        constexpr float Percent[] = {60,67,85,100};
        return Percent[FMath::Clamp(Level,0,3)];
    }
    // Conventional shadow maps and a little more sky irradiance on non-Lumen tiers.
    bool NeedsSkyFill() const { return ActiveTier < ELabGraphicsTier::High_Lumen; }
    void Initialize(FSubsystemCollectionBase& Collection) override;
    UFUNCTION(BlueprintCallable) void ApplyTier(ELabGraphicsTier Tier);
    UFUNCTION(BlueprintCallable) void SetResolutionPercent(float Percent);
    UPROPERTY(BlueprintReadOnly) ELabGraphicsTier ActiveTier = ELabGraphicsTier::Balanced_BakedSSR;
    UPROPERTY(BlueprintReadOnly) bool bRestartForRHI = false;
};
