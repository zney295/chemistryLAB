#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "LabGravityDrop.h"
#include "LabDirectToolActor.generated.h"

class ALabVesselActor;
class ALabGasCollectorActor;

UENUM(BlueprintType)
enum class ELabToolKind : uint8
{
    ReagentBottle, TitrationBurette, GraduatedPipette, PowderSpatula,
    MetalTongs, BunsenBurner, DigitalPhProbe, PowderJar, AlkaliJar, WeighingBoat, FilterFunnel, Colorimeter, TransferPipette, Thermometer, GlassRod, TubeBrush,
    AlcoholLamp, TestTubeClamp, GasStopper
};

UCLASS()
class CHEMISTRYLABUE5_API ALabDirectToolActor : public AActor
{
    GENERATED_BODY()
public:
    ALabDirectToolActor();
    UPROPERTY(EditAnywhere) TMap<FString,TObjectPtr<class UMaterialInterface>> CabinetLabels;
    UPROPERTY(EditAnywhere) FString SlotType;
    bool Restock(const FString& Key,const FString& Label);
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UNiagaraComponent> FlameVfx;
    UPROPERTY() TObjectPtr<class UAudioComponent> Continuous;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> FlameMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Collar;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Stopcock;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BuretteBase;
    void AlignBurette(ALabVesselActor* Target, const FVector& ViewDirection);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> SampleMesh;
    UPROPERTY(BlueprintReadOnly) float ValveAngle = 0;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FlameMat;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<class UStaticMesh> DefaultCap;
    bool HasCap() const;
    bool IsJar() const { return Kind == ELabToolKind::PowderJar || Kind == ELabToolKind::AlkaliJar; }
    bool IsPipette() const { return Kind == ELabToolKind::GraduatedPipette || Kind == ELabToolKind::TransferPipette; }
    bool IsPrecisionGrip() const
    {
        using K=ELabToolKind;
        return IsPipette() || Kind==K::Thermometer || Kind==K::DigitalPhProbe ||
               Kind==K::GlassRod || Kind==K::TubeBrush;
    }
    bool IsHandheldTool() const
    {
        using K=ELabToolKind;
        return IsPrecisionGrip() || IsJar() || Kind==K::ReagentBottle || Kind==K::PowderSpatula ||
               Kind==K::MetalTongs || Kind==K::BunsenBurner || Kind==K::WeighingBoat ||
               Kind==K::FilterFunnel || Kind==K::Colorimeter || Kind==K::AlcoholLamp ||
               Kind==K::TestTubeClamp || Kind==K::GasStopper;
    }
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Footprint;
    void BeginPlay() override;
    void StopUse();
    void UpdateStockSlosh(float Dt,bool Quiet);
    void ReleaseSlosh(bool Instant=false);
    void NotifyPlacementSlosh(float Impulse,bool Quiet);
    bool IsSloshActive() const { return bSloshSettling || GetAttachParentActor()!=nullptr; }
    float StockFillFraction=.88f;
    void ApplyStockPlane(const FVector& Up);
    FVector2D StockSizeCm=FVector2D(8.f,2.5f);
    bool bAmberStock=false;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BulbMat;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DeliveryMat;
    float StirPhase=0.f;
    float UsePulse=0.f;
    void UpdateStream(ALabVesselActor* Target,float Dt,bool Quiet);
    void StartStream(ALabVesselActor* Target,FLinearColor Tint,bool Powder,float Duration);
    void HideStream();
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> StreamMesh;
    UPROPERTY(EditAnywhere) TObjectPtr<class UNiagaraSystem> PourSprayTemplate;
    UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> PourDroplets;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StreamMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StreamFastMaterial;
    float StreamAge=0, TailAge=-1;
private:
    TArray<FVector> JetPositions, JetNormals;
    TArray<FVector2D> JetUV;
    TArray<FProcMeshTangent> JetTangents;
    TArray<int32> JetIndices;
    FVector JetSource=FVector::ZeroVector;
    FLinearColor StreamTint=FLinearColor::White;
    bool bDropStream=false;
    float JetFlow=0;
    TArray<float,TInlineAllocator<5>> BurettePulses;
    void ReleaseStream();
public:
    FVector OutletPosition(bool Quiet) const;
    TWeakObjectPtr<ALabVesselActor> StreamTarget;
    float StreamLife=0;
    bool bPowderStream=false;
    bool CanFreeDrop() const;
    void BeginDrop(float HeightCm,bool Instant);
    void ResetTool();
    TWeakObjectPtr<ALabVesselActor> MountedVessel;
    TWeakObjectPtr<ALabVesselActor> ClampedTube;
    FTransform TubeHomeTransform=FTransform::Identity;
    bool MountOn(ALabVesselActor* Vessel,ALabGasCollectorActor* RestoreCollector=nullptr);
    void FitDeliveryLine(const FVector& JarMouth, bool bInverted, bool bVented);
    bool IsVented() const;
    FVector FunnelMouth() const;
    bool ClampTube(ALabVesselActor* Tube);
    void ReturnTube();
    bool IsHeatSource() const;
    void PositionTube(ALabDirectToolActor* Burner,bool ReducedMotion);
    void ShowFlame(FLinearColor RGB,float Intensity);
    TWeakObjectPtr<class ALabVesselActor> FilterSource;
    FVector Absorbance = FVector::ZeroVector;
    void Clink();
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> StockLiquid;
    UPROPERTY(EditAnywhere) FLinearColor StockTint=FLinearColor::White;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StockMat;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Cap;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) ELabToolKind Kind = ELabToolKind::ReagentBottle;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FString Chemical;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) float Flow = 1;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) float Watts = 250;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) double Grams = 0.1;
    UPROPERTY(EditAnywhere,BlueprintReadOnly) double EmptyMassGrams = 4.275;
    UPROPERTY(BlueprintReadOnly) FString SampleLabel;
    UPROPERTY(BlueprintReadOnly) double Reading = -1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString DisplayLabel;
    UPROPERTY(BlueprintReadOnly) bool bCapDetached = false;
    UFUNCTION(BlueprintCallable) void ToggleCap();
    void Tick(float Dt) override;
    UFUNCTION(BlueprintCallable) void DetachCap();
    void SetSample(const FString& Reagent, const FString& Label, double AmountGrams);
    void ClearSample();
    bool bMilled = false;
    bool Scoop(ALabDirectToolActor* Jar,class ALabChemistCharacter* User);
    static bool CanSelectSource(const ALabVesselActor* Vessel);
    void Use(class ALabVesselActor* Vessel, float Dt, bool First);
private:
    TWeakObjectPtr<class ALabVesselActor> LastTarget;
    TWeakObjectPtr<ALabGasCollectorActor> Collector;
    TWeakObjectPtr<ALabGasCollectorActor> LastSplint;
    TWeakObjectPtr<ALabDirectToolActor> HeatingBurner;
    ECollisionEnabled::Type TubeCollision=ECollisionEnabled::QueryOnly;
    double NextSpillWarning=0;
    void ReleaseBurner();
    FTransform ClosedCap;
    float CapTravel=0;
    float CapClock=1;
    bool bCapSound=false;
    void UpdateCap(float Dt);
public:
    float ReachWeight=0;
    float Twist() const { return FMath::SmoothStep(0.f,1.f,CapTravel); }
    bool CapClear() const { return bCapDetached && CapTravel>=1.f; }
private:
    FLabGravityDrop Drop;
    FVector DropBase=FVector::ZeroVector;
    ECollisionEnabled::Type DropCollision=ECollisionEnabled::QueryOnly;
    void AdvanceDrop(float Dt,bool Instant);
    FTransform StartingPose;
    ECollisionEnabled::Type InitialCollision = ECollisionEnabled::QueryOnly;
    float InitialFlow = 1;
    double InitialGrams = 0;
    FVector ValveAxis = FVector::RightVector;
    float ValveTarget = 0;
    bool bCloseAfterTurn = false;
    void SetValve(bool Open);
    void UpdateValve(float Dt);
    double PendingMl = 0;
    bool bStockChanged = false;
    FVector2D WobblePos = FVector2D::ZeroVector;
    FVector2D WobbleVel = FVector2D::ZeroVector;
    FVector PrevStockLocation = FVector::ZeroVector;
    FVector PrevStockVelocity = FVector::ZeroVector;
    FQuat PrevStockRotation = FQuat::Identity;
    bool bSloshInit = false;
    bool bSloshSettling = false;
};
