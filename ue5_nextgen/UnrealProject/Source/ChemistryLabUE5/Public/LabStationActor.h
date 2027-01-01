#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LabStationActor.generated.h"

class UStaticMeshComponent;
class ALabChemistCharacter;
class ALabDirectToolActor;
class ALabVesselActor;
class ULabSimSubsystem;

UENUM(BlueprintType)
enum class ELabStationKind : uint8 { SinkWash, FumeHoodSwitch, ContractDesk, EmergencyShower, AnalyticalScale, Hotplate, Drawer, Locker, FilterStand, Microscope, TerraceDoor, Distiller, Mortar, SupplyCabinet };

UCLASS()
class CHEMISTRYLABUE5_API ALabStationActor : public AActor
{
    GENERATED_BODY()
public:
    ALabStationActor();
    void Tick(float Dt) override;
    ALabDirectToolActor* Contents() const;
    bool Store(ALabDirectToolActor* Tool,const FTransform& Pose);
    void SlideDrawer(float Steps,bool WithHandle=false);
    FVector DrawerHandle(bool Closed=false) const
    {
        return (Closed ? ClosedPosition : GetActorLocation())+GetActorForwardVector()*5.5+FVector(0,0,19);
    }
    float HandleContact() const;
    float DrawerPercent() const
    {
        const double Position=FVector::DotProduct(GetActorLocation()-ClosedPosition,GetActorForwardVector());
        return FMath::Clamp(float(Position)*(100.f/35.f),0.f,100.f);
    }
    bool IsOpen() const { return bOpen; }
    void BeginPlay() override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> PilotLight;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> StirBar;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) ELabStationKind StationKind = ELabStationKind::SinkWash;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString DisplayLabel;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<ALabVesselActor> HeatedVessel;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<ALabDirectToolActor> WeighingBoat;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) double PanHeightCm = 4.2;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) double HeaterWatts = 300;
    UFUNCTION(BlueprintCallable) bool Interact(ALabChemistCharacter* User);
    bool IsLocked() const;
    static ALabStationActor* ScaleAt(AActor* Target);
    bool DockBoat(ALabDirectToolActor* Boat);
    bool HasDockedBoat() const;
    double ReadingGrams() const;
    bool LoadSample(const ALabDirectToolActor* Jar, ALabChemistCharacter* User);
    double SetpointC() const { return TargetC; }
    bool IsHeating() const { return bHeat; }
    bool IsStirring() const { return bStir; }
    void AdjustSetpoint(float Scroll);
    void ToggleStirring(ALabChemistCharacter* User);
    void UpdateHotplate(bool bHasLiquid, float Dt);
    void PowerOff();
    bool ClearFilter();
    void ResetStation();
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<ALabVesselActor> Filtrate;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<ALabVesselActor> Boiler;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<ALabVesselActor> Condensate;

private:
    UPROPERTY(Transient) TObjectPtr<ULabSimSubsystem> Sim;
    FVector ClosedPosition;
    TWeakObjectPtr<ALabChemistCharacter> SliderUser;
    TWeakObjectPtr<ALabChemistCharacter> OperatorPawn;
    FVector DripOrigin = FVector::ZeroVector;
    FVector PestleOrigin = FVector::ZeroVector;
    float DripPhase = 0;
    float GrindingTime = 0;
    float StirSpinSpeed = 0;
    float TravelCm = 0;
    float SlideStartCm = 0;
    float SlideTime = 0;
    bool bUsingHandle = false;
    bool bOpen = false;
    ECollisionEnabled::Type StoredCollision = ECollisionEnabled::QueryOnly;
    TWeakObjectPtr<ALabDirectToolActor> Stored;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> AlpineSky;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FrostedPanes;
    TWeakObjectPtr<class ULightComponent> WashLight;
    bool bLastSkyFill = false;
    TWeakObjectPtr<class USkyLightComponent> Skylight;
    TWeakObjectPtr<class UExponentialHeightFogComponent> HeightFog;
    double LastSolarHour = -1.;
    void UpdateDaylight();
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Monitor;
    TWeakObjectPtr<class ADirectionalLight> Sun;
    double TareGrams = 0;
    double TargetC = 45;
    bool bHeat = false;
    bool bStir = false;
    double GrossGrams() const;
    void UpdatePilot();
};
