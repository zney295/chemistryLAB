#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LabSimSubsystem.h"
#include "LabGasCollectorActor.generated.h"

class ALabVesselActor;
class ALabDirectToolActor;
class ALabChemistCharacter;
class UStaticMeshComponent;

struct FLabCollectorSnapshot
{
    TWeakObjectPtr<ALabVesselActor> Source;
    TWeakObjectPtr<ALabDirectToolActor> Stopper;
    FLabGasTrapState Trap;
    int32 Method=1;
    bool SealedPlate=false, CloudVisible=false;
    float FeedbackSeconds=0, FlashIntensity=0;
    double WarningSeconds=0;
};

UCLASS()
class CHEMISTRYLABUE5_API ALabGasCollectorActor : public AActor
{
    GENERATED_BODY()
public:
    ALabGasCollectorActor();
    void BeginPlay() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Tick(float Dt) override;

    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> PneumaticTrough;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> TroughWater;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> GasJar;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> GasPlate;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> GasVolume;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> DeliveryTube;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,meta=(ClampMin="1",ClampMax="3")) int32 CollectionMethod=1;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) bool bSealedPlate=false;
    TWeakObjectPtr<ALabVesselActor> SourceVessel;
    int32 TrapVesselId=INDEX_NONE;
    FLabGasTrapState TrapState;

    FString GetMethodLabelKey() const;
    FString GetFormula() const { return TrapState.GasFormula; }
    double GetCollectedMl() const { return TrapState.CollectedMl; }
    double GetCapacityMl() const { return TrapState.CapacityMl; }
    float GetPurity() const { return TrapState.Purity; }
    bool IsWaterAbsorbed() const { return TrapState.bWaterAbsorbed; }
    bool IsWrongDensity() const { return TrapState.bWrongDensity; }

    static constexpr double MaxDistanceCm=180.;
    bool ConnectSource(ALabVesselActor* Source);
    void DisconnectSource();
    FLabCollectorSnapshot CaptureState() const;
    void ResetCollector();
    void RestoreState(const FLabCollectorSnapshot& Saved);
    void CycleMethod(ALabChemistCharacter* User);
    bool TestSplint(ALabDirectToolActor* Tool);

private:
    UPROPERTY(Transient) TObjectPtr<ULabSimSubsystem> Sim;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> VolumeMat;
    UPROPERTY() TObjectPtr<class UPointLightComponent> Flash;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Cloud;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CloudMat;
    FTransform UprightJar, WaterRest;
    int32 DefaultMethod=1;
    double NextWarning=0;
    float FeedbackTime=0;
    void UpdateGeometry();
    void UpdateFill();
};
