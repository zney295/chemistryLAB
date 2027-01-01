#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LabSimSubsystem.h"
#include "LabGravityDrop.h"
#include "LabVesselActor.generated.h"

class ALabStationActor;
class ALabDirectToolActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;

UCLASS()
class CHEMISTRYLABUE5_API ALabVesselActor : public AActor
{
    GENERATED_BODY()
public:
    ALabVesselActor();
    UPROPERTY() TObjectPtr<class UAudioComponent> Fizz;
    UPROPERTY() TObjectPtr<class UAudioComponent> Boil;
    UPROPERTY() TObjectPtr<class UAudioComponent> Alarm;
    UPROPERTY() TObjectPtr<class UPointLightComponent> Glow;
    float ManualStirTime = 0;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UNiagaraComponent> Bubbles;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UNiagaraComponent> PrecipitateFall;
    TWeakObjectPtr<ALabDirectToolActor> MountedFunnel;
    TWeakObjectPtr<ALabDirectToolActor> MountedStopper;
    TWeakObjectPtr<ALabDirectToolActor> TubeClamp;
    FVector MouthPosition() const;
    bool HasNarrowOpening() const { return bNarrowNeck || RackNumber > 0; }
    float SparkTime = 0;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> MetalBead;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SurfaceFlame;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WaterLine;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PhaseLine;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Silver;
    UPROPERTY(EditAnywhere) TObjectPtr<class UStaticMesh> CurvedCap;
    UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> ProjectionMaterial;
    UPROPERTY(EditAnywhere) TArray<TObjectPtr<UMaterialInterface>> GlassLibrary;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SilverMat;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> FlatCap;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Fragments;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) bool bNarrowNeck=false;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) bool bWideDish=false;
    bool bBroken=false;
    bool bMechanicalBreak=false;
    bool CanDropGlass() const;
    void BeginGlassDrop(const FTransform& Landing,float HeightCm,bool Instant);
    void RestoreDropPose();
    float BubbleFeedbackHz() const;
    float SurfaceRadius=0, BubbleRadius=0, SurfaceAge=0;
    FVector SurfaceCenter=FVector::ZeroVector;
    float GetFoamLife() const { return FoamLife; }
    void NotifyPourImpact(FLinearColor Tint,float Strength,bool bSolid);
    void RestoreGlass();
    void InvalidatePresentation() { RestingTier=INDEX_NONE; }
    FLinearColor SparkColor = FLinearColor::White;
    float BlastTime = 0;
    float IncidentAlarmSeconds = 0;
    float HeatTime = 0;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Footprint;
    void BeginPlay() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void Tick(float Dt) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Glass;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Fluid;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Precipitate;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString VesselName = TEXT("Erlenmeyer 250 mL");
    UPROPERTY(EditAnywhere, BlueprintReadOnly) double CapacityMl = 250;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RackNumber = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<ALabStationActor> Hotplate;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UMaterialInterface> FastLiquidMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bUnderHood = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 ActiveIndicatorId = 0;
    UFUNCTION(BlueprintCallable) bool ResetVessel();
    UFUNCTION(BlueprintCallable) bool SetIndicator(int32 IndicatorId);
    UFUNCTION(BlueprintCallable) FString GetLastEquation() const;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) TObjectPtr<ALabStationActor> FilterStand;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) TObjectPtr<ALabStationActor> Distiller;
    bool IsContractVessel() const { return !bWideDish && RackNumber == 0 && !FilterStand && !Distiller; }
    void StopEquipment();
    FVector BaseSedimentScale = FVector::OneVector;
    FVector BasePlumeScale = FVector::OneVector;
    FVector BaseFluidScale = FVector::OneVector;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> PlumeMesh;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UNiagaraComponent> Plume;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class ULabLiquidOpticalComponent> Optics;
    UPROPERTY(BlueprintReadOnly) int32 VesselId = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) FLabVisual Visual;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ULabSimSubsystem> Sim;
    UFUNCTION(BlueprintImplementableEvent) void HazardChanged(int32 Flags);

private:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DetailedLiquid;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FastLiquid;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WaterMat;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PhaseMat;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FireMat;
    void SelectLiquidMaterial(bool bFast);
    void UpdateSurface(float Dt,bool bFast);
    FLabGravityDrop Drop;
    FTransform DropOrigin=FTransform::Identity;
    FVector DropBase=FVector::ZeroVector;
    ECollisionEnabled::Type DropCollision=ECollisionEnabled::QueryOnly;
    bool bMovedByDrop=false;
    void AdvanceGlassDrop(float Dt,bool Instant);
    void BreakGlass();
    void UpdatePrecipitateFall(float Dt,bool bFast,float FillHeightCm);
    float RenderDeposit=0, RenderTurbidity=0, DepositAge=0;
    float LastPrecipitateHeightM=0, FallRemaining=0;
    bool bTop=false;
    float ResidualTime=0;
    int32 RestingTier=INDEX_NONE;
    FTransform RestingPose=FTransform::Identity;
    FVector Slip=FVector::ZeroVector;
    FVector2D SloshPos=FVector2D::ZeroVector;
    FVector2D SloshVel=FVector2D::ZeroVector;
    float RippleStrength=0, FoamLife=0, FoamPower=0, StirSwirl=0;
    int32 LastAlkaliFlash=0;
    float DiffusionStrength=0;
    FLinearColor DiffusionTint=FLinearColor::White;
};
