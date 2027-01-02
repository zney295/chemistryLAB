#pragma once
#include "CoreMinimal.h"
#include <atomic>
#include "Engine/EngineTypes.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "InputActionValue.h"
#include "LabChemistCharacter.generated.h"

class UInputAction;
class ALabDirectToolActor;
class ALabStationActor;

UCLASS()
class CHEMISTRYLABUE5_API ALabChemistCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ALabChemistCharacter();
    void BeginPlay() override;
    void CalcCamera(float DeltaTime,FMinimalViewInfo& View) override;
    bool bEvacuated = false;
    AActor* GetLookedAtActor() const { return Focus.Get(); }
    ALabDirectToolActor* GetHeldTool() const;
    bool CarryingBeaker() const { return CarriedBeaker.IsValid(); }
    class ALabVesselActor* CarriedVessel() const { return CarriedBeaker.Get(); }
    void EndPlay(const EEndPlayReason::Type Reason) override;
    bool bInLobby = false;
    int32 PracticeStep = INDEX_NONE;
    TWeakObjectPtr<class ALabVesselActor> PracticeVessel;
    double PracticeVolume = 0;
    TWeakObjectPtr<ALabDirectToolActor> PracticeBottle;
    FVector PracticeStart=FVector::ZeroVector;
    float LabelHold=0.f;
    bool bWalkedToBench=false, bPracticeLabelAimed=false, bPlacedPracticeBottle=false;
    FVector PracticeLabelPoint() const;
    bool StartPractice(int32 Lesson);
    void OnWaterDispensed(class ALabVesselActor* Target);
    bool bFirstFrame = true;
    void ToggleMenu();
    void OpenCabinet();
    ALabDirectToolActor* StageSupply(const FString& Key);
    bool FetchSupply(const FString& Key);
    void ReturnSupplies(bool bAll);
    bool CanPlaceHeld() const;
    void OpenDesk(bool Locker);
    void OpenMicroscope();
    void ToggleHood();
    void Status(const FString& Key);
    bool CanReachSample(const AActor* Target) const;
    bool MenuOpen() const { return Menu.IsValid(); }
    bool InspectorOpen() const { return bComposition; }
    class ALabVesselActor* NearestVessel(FVector Origin, bool bForContract = false) const;
    UFUNCTION(BlueprintCallable) bool ApplyCustomKeybind(FName ActionId,FKey NewKey);
    void RestoreBindings();
    FKey Binding(FName Id) const;
    static const TMap<FName,FKey>& Defaults();
    UPROPERTY() TObjectPtr<UInputAction> MenuAction;
    UPROPERTY() TObjectPtr<UInputAction> TutorialAction;
    void OpenGuide();
    UPROPERTY() TObjectPtr<UInputAction> ZoomAction;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UAudioComponent> Ambience;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UAudioComponent> MusicLobby;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UAudioComponent> MusicLabCalm;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UAudioComponent> MusicLabTension;
    FString GetLastStatusBanner() const { return Banner; }
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> ResetVesselAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> CycleTierAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> CycleIndicatorAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> ToggleHoodAction;
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void Tick(float Dt) override;
#if WITH_EDITOR
    bool BeginAutomation();
    bool Phase3Test(bool Restart);
    bool PracticeTest();
    void Phase3Frame();
    void Phase4Frame();
    bool Phase4Test(bool Restart);
    bool bReviewActive=false;
    bool bWorkReview=false;
    double WorkStart=0;
    void WorkReviewFrame();
    bool BenchTest();
    bool InstrumentTest();
    void ReviewFrame();
    void NeonFrame();
    void ContactFrame();
    void PolishFrame();
    void NeonStreamFrame();
    double GripShotStart=0;
    FString GripAuditFolder;
    FString PendingGripShot;
    bool bGripActions=false;
    bool bGripActionStarted=false;
    int32 ReviewFrames = 0;
    int32 ReviewShot = 0;
    double ReviewHoldUntil = 0;
    double PreviousSampleTime = 0;
    TArray<double> ReviewIntervalsMs;
#endif
    UFUNCTION(BlueprintNativeEvent,BlueprintCallable) void StationFocusTouch(bool Enabled);
    UPROPERTY(EditDefaultsOnly) TObjectPtr<class UInputMappingContext> Context;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> MoveAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> LookAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> GrabAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> CabinetAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> UncapAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> DoseAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> FlowAction;
    UPROPERTY(EditDefaultsOnly) TObjectPtr<UInputAction> InspectAction;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UCameraComponent> Camera;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector ArmsOffset = FVector(32.f, -2.f, -7.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRotator ArmsRotation = FRotator(0.f, 74.f, 20.f);
    UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Arms;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<class ULabHandIKSolverComponent> Hands;
    UPROPERTY(BlueprintReadWrite) bool bReducedMotion = false;
    bool IsFeelSuppressed() const;
    void TriggerFeelEvent(uint8 Tier, bool bWithHitStop = true);
    void TriggerFeelPulse(float ForwardCm, float RightCm, float UpCm, float PitchDeg, float RollDeg, float Duration = 0.12f);
    void TriggerEquipFeel(const ALabDirectToolActor* Tool);
    void ResetFeelState();
private:
    friend class SLabMenuOverlay;
    void ReleaseFrame();
    bool bRCReview=false;
    int32 RCIndex=0, RCFrames=0;
    TWeakObjectPtr<class ALabDirectToolActor> ReviewPourTool;
    double RCStart=0, RCLast=0;
    TArray<double> RCIntervals;
    void UpdateView(float Dt);
    void UpdateFocus(float Dt);
    void RouteToShower(float Dt);
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> AimMaterial;
    TArray<TWeakObjectPtr<class UPrimitiveComponent>> HighlightedParts;
    void ClearHighlights();
    float EvacuationTimer=0, Kick=0, BlurAmount=0, LastFlashAlpha=-1.f;
    TSharedPtr<struct FLabGameFeelState> FeelState;
    FVector FeelCamAngles=FVector::ZeroVector;
    FVector FeelArmOffset=FVector::ZeroVector;
    FRotator FeelArmRot=FRotator::ZeroRotator;
    FVector PresentationCm=FVector::ZeroVector;
    FVector ToolReachCm=FVector::ZeroVector;
    float StirOrbitPhase=0.f;
    bool bAtShower=false;
    void UpdateGrip(float Dt,ALabVesselActor* Vessel);
    int32 VisibleKit = INDEX_NONE;
    UPROPERTY() TObjectPtr<ALabDirectToolActor> Held;
    TWeakObjectPtr<class ALabVesselActor> CarriedBeaker;
    FTransform BeakerHome=FTransform::Identity;
    ECollisionEnabled::Type BeakerCollision=ECollisionEnabled::QueryOnly;
    void GrabWithModifier(bool Modified);
    void PickUpTool(AActor* Surface);
    void ReturnBeaker();
    void PositionBeaker();
    bool TryDropGlass(ALabVesselActor* Vessel,const FHitResult& Hit);
    TWeakObjectPtr<AActor> Focus;
    TSharedPtr<class SLabMenuOverlay> Menu;
    bool bComposition = false;
    void ToggleInspector();
    void MapBindings();
    TWeakObjectPtr<class UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
    FString Banner;
    float BannerTime = 0;
    void BuildInput();
    void ResetVessel();
    void UpdatePractice(ALabVesselActor* Vessel,float Dt=0.f);
    void CycleTier();
    void CycleIndicator();
    FVector GripPivot = FVector::ZeroVector;
    FQuat GripRotation = FQuat::Identity;
    FQuat PourRotation = FQuat::Identity;
    float PourAlpha = 0.f;
    TWeakObjectPtr<ALabVesselActor> BuretteTarget;
    TWeakObjectPtr<AActor> SpoonTarget;
    float SpoonTime = 0.f;
    bool bSpoonDelivered = false;
    TWeakObjectPtr<ALabStationActor> DrawerInReach;
    TWeakObjectPtr<ALabDirectToolActor> ForegroundTool;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> UpperSleeves;
    uint64 RevealArmsFrame=0;
    void UpdateForeground();
    TSharedPtr<SWidget> StartupCover;
    TSharedPtr<std::atomic<float>,ESPMode::ThreadSafe> StartupProgress;
    int32 ReadyFrames=0;
    double StartupDeadline=0.;
    bool bTitleSampleReady=false;
    void UpdateStartup();
    float IdleArmWeight = 1.f;
    FRotator PreviousLook = FRotator::ZeroRotator;
    FVector Sway = FVector::ZeroVector;
    float WalkPhase = 0;
    FTransform RoundStart;
    void RestartLab();
    FTransform PickupTransform;
    TWeakObjectPtr<ALabStationActor> PickupScale;
    ECollisionEnabled::Type PickupCollision = ECollisionEnabled::QueryOnly;
    bool bPickupPhysics = false;
    bool bPickupCastShadow = true;
    AActor* Trace(FHitResult* Result = nullptr) const;
    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void Grab();
    void Uncap();
    void Flow(const FInputActionValue& Value);
    void Dose(bool Active);
    void ReleaseDose() { if (!SpoonTarget.IsValid() && !JarTarget.IsValid()) Dose(false); }
    TWeakObjectPtr<ALabVesselActor> JarTarget;
    float ZoomAdvance=0.f, WorkGrace=0.f;
    void Inspect(bool Active);
    bool bInspect = false;
    double LobbyStartedAt = 0;
    void UpdateAudioMix(bool bPausedMenu);
    float MusicLobbyBlend = 1.f;
    float MusicTensionBlend = 0.f;
    float MusicHazardDuck = 1.f;
    float AmbienceBlend = 0.f;
    double LastAudioTime = 0.;
    bool bDosing = false;
    float HeldTime = 0;
};

UCLASS()
class CHEMISTRYLABUE5_API ALabGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ALabGameMode();
};
