#include "LabChemistCharacter.h"
#include "LabGameFeel.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Misc/ScopeExit.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "LabHUD.h"
#include "LabLoadingScreen.h"
#include "LabLocalizationSubsystem.h"
#include "ShaderPipelineCache.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#include "UnrealClient.h"
#endif
#include "LabSimSubsystem.h"
#include "LabMenuOverlay.h"
#include "LabAudio.h"
#include "Engine/GameViewportClient.h"
#include "LabScalabilitySubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LabDirectToolActor.h"
#include "LabVesselActor.h"
#include "LabHandIKSolverComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

ALabGameMode::ALabGameMode()
{
    HUDClass = ALabHUD::StaticClass();
    DefaultPawnClass = ALabChemistCharacter::StaticClass();
}

ALabChemistCharacter::ALabChemistCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    bUseControllerRotationYaw = true;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Camera->SetupAttachment(RootComponent);
    Camera->SetRelativeLocation(FVector(0,0,64));
    Camera->bUsePawnControlRotation = true;
    Camera->PostProcessSettings.bOverride_MotionBlurAmount=true;
    Camera->PostProcessSettings.MotionBlurAmount=0.f;
    Arms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SK_ChemistArms_UE5"));
    Arms->SetupAttachment(Camera);
    Arms->SetRelativeLocationAndRotation(ArmsOffset, ArmsRotation);
    Camera->SetEnableFirstPersonScale(true);
    Camera->SetFirstPersonScale(.65f);
    Camera->SetEnableFirstPersonFieldOfView(true);
    Camera->SetFirstPersonFieldOfView(76.f);
    Arms->SetOnlyOwnerSee(true);
    Arms->SetCastShadow(false);
    // First-person fabric is close to the lens and lacks the torso's occlusion.
    // Use a soft key isolated from the room's direct fixtures.
    Arms->SetLightingChannels(false,true,false);
    auto* HandFill=CreateDefaultSubobject<UPointLightComponent>(TEXT("GloveFill"));
    HandFill->SetupAttachment(Camera);
    HandFill->SetRelativeLocation(FVector(12,-16,26));
    HandFill->SetLightingChannels(false,true,false);
    HandFill->SetCastShadows(false);
    HandFill->SetAttenuationRadius(110);
    HandFill->SetIntensityUnits(ELightUnits::Lumens);
    HandFill->SetIntensity(5.f);
    HandFill->SetIndirectLightingIntensity(0.f);
    HandFill->SetVolumetricScatteringIntensity(0.f);
    auto* Movement=GetCharacterMovement();
    Movement->MaxWalkSpeed=195.f;
    Movement->MaxAcceleration=820.f;
    Movement->BrakingDecelerationWalking=1350.f;
    Movement->GroundFriction=8.f;
    Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ambience = CreateDefaultSubobject<UAudioComponent>(TEXT("Ambience"));
    Ambience->SetupAttachment(Camera);
    Ambience->SetAutoActivate(false);
    Ambience->bAllowSpatialization = false;
    MusicLobby = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicLobby"));
    MusicLabCalm = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicLabCalm"));
    MusicLabTension = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicLabTension"));
    for (auto* Music : {MusicLobby.Get(), MusicLabCalm.Get(), MusicLabTension.Get()})
    {
        Music->SetupAttachment(Camera);
        Music->SetAutoActivate(false);
        Music->bIsUISound = true;
        Music->bAllowSpatialization = false;
    }
    Hands = CreateDefaultSubobject<ULabHandIKSolverComponent>(TEXT("Hands"));
    FeelState = MakeShared<FLabGameFeelState>();
}

void ALabChemistCharacter::BeginPlay()
{
    Super::BeginPlay();
    bRCReview=!GIsEditor && FParse::Param(FCommandLine::Get(),TEXT("LabRCReview"));
    RoundStart = GetActorTransform();
    if (!GIsEditor && !bRCReview && !IsRunningCommandlet() && !IsRunningDedicatedServer() &&
        !FParse::Param(FCommandLine::Get(),TEXT("LabVisualReview")) &&
        !GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower)
    {
        if (auto* View=GetGameInstance()->GetGameViewportClient())
        {
            Arms->SetVisibility(false);
            StartupProgress=MakeShared<std::atomic<float>,ESPMode::ThreadSafe>(.92f);
            StartupCover=LabLoadingScreen(GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>()->LoadingTip(),
                GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bReducedMotion,StartupProgress.ToSharedRef());
            View->AddViewportWidgetContent(StartupCover.ToSharedRef(),1000);
        }
    }
    if (auto* Outline=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_LabFocusOutline.M_LabFocusOutline")))
    {
        AimMaterial=UMaterialInstanceDynamic::Create(Outline,this);
        Camera->PostProcessSettings.WeightedBlendables.Array.Emplace(1.f,AimMaterial.Get());
    }
    Arms->SetRelativeLocationAndRotation(ArmsOffset, ArmsRotation);
    PreviousLook = GetControlRotation();
    const auto& P = GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile;
    bReducedMotion = P.bReducedMotion;
    auto* Graphics = GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
    if (P.GraphicsTier >= 0 && !FParse::Param(FCommandLine::Get(),TEXT("LabUltra")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("LabPotato")))
    {
        Graphics->ApplyTier(ELabGraphicsTier(P.GraphicsTier));
        Graphics->SetResolutionPercent(P.ResolutionScale);
    }
    LabAudio::Init(Ambience,TEXT("/Game/Audio/AMB_LabHum.AMB_LabHum"),true);
    LabAudio::Init(MusicLobby,TEXT("/Game/Audio/BGM_Lobby.BGM_Lobby"),true);
    LabAudio::Init(MusicLabCalm,TEXT("/Game/Audio/BGM_LabCalm.BGM_LabCalm"),true);
    LabAudio::Init(MusicLabTension,TEXT("/Game/Audio/BGM_LabTension.BGM_LabTension"),true);
    if (!Arms->GetSkeletalMeshAsset())
        if (auto* MeshAsset = LoadObject<USkeletalMesh>(nullptr,
            TEXT("/Game/Art/Arms/SK_ChemistArms_UE5.SK_ChemistArms_UE5")))
            Arms->SetSkeletalMeshAsset(MeshAsset);
    // This FBX retains metre-space vertices. Match UE centimetres without
    // double-scaling meshes imported with baked units.
    if (const auto* Rig = Arms->GetSkeletalMeshAsset())
    {
        Arms->SetRelativeScale3D(FVector(Rig->GetBounds().SphereRadius < 2.f ? 100.f : 1.f));
        // The FBX stops at the elbow. Cover the authored 23 cm upper-arm
        // interval with independent coat fabric instead of stretching the
        // forearm bones for long reaches at wide aspect ratios.
        if (IsLocallyControlled() && FApp::CanEverRender())
        {
            auto* Fabric=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
            const auto& Skeleton=Rig->GetRefSkeleton();
            for (bool Right : {true,false})
            {
                const FName Elbow=Right ? TEXT("lowerarm_r") : TEXT("lowerarm_l");
                const int32 Wrist=Skeleton.FindBoneIndex(Right ? TEXT("hand_r") : TEXT("hand_l"));
                if (!Fabric || Wrist==INDEX_NONE || Skeleton.GetParentIndex(Wrist)!=Skeleton.FindBoneIndex(Elbow)) continue;
                const FVector Axis=-Skeleton.GetRefBonePose()[Wrist].GetTranslation();
                const double Unit=Axis.Size()/27.;
                auto* Cloth=NewObject<UStaticMeshComponent>(this);
                Cloth->SetupAttachment(Arms,Elbow);
                Cloth->SetStaticMesh(Fabric);
                Cloth->SetMaterial(0,Arms->GetMaterial(0));
                Cloth->SetRelativeLocationAndRotation(Axis.GetSafeNormal()*(11.1*Unit),
                    FQuat::FindBetweenNormals(FVector::UpVector,Axis.GetSafeNormal()));
                Cloth->SetRelativeScale3D(FVector(.105,.105,.238)*Unit);
                Cloth->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Cloth->SetGenerateOverlapEvents(false);
                Cloth->SetCanEverAffectNavigation(false);
                Cloth->SetOnlyOwnerSee(true);
                Cloth->SetCastShadow(false);
                Cloth->SetLightingChannels(false,true,false);
                Cloth->SetVisibility(false);
                Cloth->RegisterComponent();
                UpperSleeves.Add(Cloth);
            }
        }
        if (StartupCover)
        {
            // The lobby pauses mesh ticks. Resolve the authored pose while hidden,
            // before a menu can expose the reference pose for one render frame.
            Hands->UpdatePose(Arms,nullptr);
            Arms->TickAnimation(0.f,false);
            Arms->RefreshBoneTransforms();
        }
    }
}

ALabDirectToolActor* ALabChemistCharacter::GetHeldTool() const { return Held.Get(); }

bool ALabChemistCharacter::IsFeelSuppressed() const
{
    if (bReducedMotion || bInLobby || MenuOpen() || bRCReview || IsRunningCommandlet()) return true;
#if WITH_EDITOR
    static const bool bScripted = FParse::Param(FCommandLine::Get(),TEXT("LabNeonReview")) ||
        FParse::Param(FCommandLine::Get(),TEXT("LabProgressTest")) ||
        FParse::Param(FCommandLine::Get(),TEXT("LabPhase3Test")) ||
        FParse::Param(FCommandLine::Get(),TEXT("LabPhase4Test")) ||
        FParse::Param(FCommandLine::Get(),TEXT("LabSettingsTest"));
    if (bReviewActive || (bScripted && !bGripActions)) return true;
#endif
    return false;
}

void ALabChemistCharacter::TriggerFeelEvent(uint8 Tier, bool bWithHitStop)
{
    if (!FeelState || IsFeelSuppressed()) return;
    const auto* Sim = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULabSimSubsystem>() : nullptr;
    const bool bClass = Sim && Sim->Profile.bClassroom;
    const float CurScale = GetWorld() ? UGameplayStatics::GetGlobalTimeDilation(this) : 1.f;
    const float NextScale = FeelState->TriggerEvent(FPlatformTime::Seconds(),
        ELabFeelTier(FMath::Clamp<uint8>(Tier, 0, 2)), CurScale, false, bClass, bWithHitStop);
    if (GetWorld() && !FMath::IsNearlyEqual(CurScale, NextScale, 1.e-4f))
        UGameplayStatics::SetGlobalTimeDilation(this, NextScale);
}

void ALabChemistCharacter::TriggerFeelPulse(float ForwardCm, float RightCm, float UpCm, float PitchDeg, float RollDeg, float Duration)
{
    if (!FeelState || IsFeelSuppressed()) return;
    FeelState->TriggerPulse(ForwardCm, RightCm, UpCm, PitchDeg, RollDeg, Duration, false);
}

void ALabChemistCharacter::TriggerEquipFeel(const ALabDirectToolActor* Tool)
{
    if (!FeelState || !Tool || IsFeelSuppressed()) return;
    using K = ELabToolKind;
    ELabToolWeightClass Weight = ELabToolWeightClass::LightPrecision;
    switch (Tool->Kind)
    {
    case K::ReagentBottle:
    case K::PowderJar:
    case K::AlkaliJar:
    case K::AlcoholLamp:
        Weight = ELabToolWeightClass::MediumVessel;
        break;
    case K::BunsenBurner:
    case K::Colorimeter:
    case K::TitrationBurette:
        Weight = ELabToolWeightClass::HeavyApparatus;
        break;
    default:
        Weight = ELabToolWeightClass::LightPrecision;
        break;
    }
    FeelState->TriggerEquip(Weight, false);
    FeelState->AddTrauma(FPlatformTime::Seconds(), Weight == ELabToolWeightClass::LightPrecision ? 0.045f : 0.075f, false);
}

void ALabChemistCharacter::ResetFeelState()
{
    if (FeelState) FeelState->Reset(1.f);
    FeelCamAngles = FeelArmOffset = FVector::ZeroVector;
    FeelArmRot = FRotator::ZeroRotator;
    PresentationCm = ToolReachCm = FVector::ZeroVector;
    StirOrbitPhase = 0.f;
    if (GetWorld() && !FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), 1.f, 1.e-4f))
        UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
    if (AimMaterial && LastFlashAlpha != 0.f)
    {
        AimMaterial->SetScalarParameterValue(TEXT("ImpactFlash"), 0.f);
        LastFlashAlpha = 0.f;
    }
}

void ALabChemistCharacter::UpdateStartup()
{
    if (!StartupCover || bFirstFrame) return;
    if (!StartupDeadline) StartupDeadline=FPlatformTime::Seconds()+8.;
    bool Ready=(!bInLobby || bTitleSampleReady) && Arms->GetSkeletalMeshAsset() &&
        FShaderPipelineCache::NumPrecompilesRemaining()==0;
#if WITH_EDITOR
    Ready=Ready && !(GShaderCompilingManager && GShaderCompilingManager->IsCompiling());
#endif
    ReadyFrames=Ready ? ReadyFrames+1 : 0;
    StartupProgress->store(.92f+.01f*ReadyFrames);
    if (ReadyFrames<8)
    {
        if (FPlatformTime::Seconds()<StartupDeadline) return;
        UE_LOG(LogTemp,Warning,TEXT("Lab startup timeout (preview=%d, rig=%d, pending PSOs=%u)"),
            bTitleSampleReady,Arms->GetSkeletalMeshAsset()!=nullptr,uint32(FShaderPipelineCache::NumPrecompilesRemaining()));
    }
    else UE_LOG(LogTemp,Display,TEXT("Lab startup ready after eight stable frames"));
    if (auto* View=GetGameInstance()->GetGameViewportClient())
        View->RemoveViewportWidgetContent(StartupCover.ToSharedRef());
    StartupCover.Reset();
    StartupProgress.Reset();
    Arms->SetVisibility(!bInLobby);
}

void ALabChemistCharacter::UpdateForeground()
{
    // Compress all rigid parts of any handheld tool attached to Arms by the same
    // factor as the glove. Bench-mounted stands and world vessels retain true depth.
    ALabDirectToolActor* Item=(Held && Held->IsHandheldTool() && Held->Body->GetAttachParent()==Arms) ? Held.Get() : nullptr;
    if (ForegroundTool.Get()==Item && !ForegroundTool.IsStale()) return;
    auto SetParts=[](ALabDirectToolActor* Tool,EFirstPersonPrimitiveType Mode)
    {
        if (!Tool) return;
        for (auto* Part:{Tool->Body.Get(),Tool->Cap.Get(),Tool->StockLiquid.Get(),Tool->SampleMesh.Get(),Tool->Collar.Get(),Tool->FlameMesh.Get()})
            if (Part && Part->GetStaticMesh()) Part->SetFirstPersonPrimitiveType(Mode);
        if (auto* Tube=Tool->ClampedTube.Get())
            for (auto* VPart:{Tube->Glass.Get(),Tube->Fluid.Get(),Tube->Precipitate.Get(),Tube->WaterLine.Get(),Tube->PhaseLine.Get()})
                if (VPart && VPart->GetStaticMesh()) VPart->SetFirstPersonPrimitiveType(Mode);
    };
    SetParts(ForegroundTool.Get(),EFirstPersonPrimitiveType::None);
    ForegroundTool=Item;
    ToolReachCm=FVector::ZeroVector;
    StirOrbitPhase=0.f;
    const bool Slender=Item && Item->IsPrecisionGrip();
    Camera->SetFirstPersonScale(Item && !Slender ? .5f : .65f);
    Arms->SetFirstPersonPrimitiveType(Item ? EFirstPersonPrimitiveType::FirstPerson : EFirstPersonPrimitiveType::None);
    SetParts(Item,EFirstPersonPrimitiveType::FirstPerson);
}

void ALabChemistCharacter::UpdateAudioMix(bool bPausedMenu)
{
    auto* GI = GetGameInstance();
    auto* Sim = GI ? GI->GetSubsystem<ULabSimSubsystem>() : nullptr;
    if (!Sim || IsRunningCommandlet()) return;

    const double Now = FPlatformTime::Seconds();
    const float RealDt = LastAudioTime > 0. ? FMath::Clamp(float(Now - LastAudioTime), 0.f, .1f) : .016f;
    LastAudioTime = Now;

    const bool bMenuAudio = bInLobby || MenuOpen() || bPausedMenu;
    const bool bHazard = Sim->ActiveHazards != 0;
    const float Master = LabAudio::Curve(Sim->GetMasterVolume());
    const float MusicBus = Master * LabAudio::Curve(Sim->GetMusicVolume());
    const float AmbBus = Master * LabAudio::Curve(Sim->GetAmbienceVolume());

    MusicLobbyBlend = LabAudio::StepSmooth(MusicLobbyBlend, bMenuAudio ? 1.f : 0.f, bMenuAudio ? 1.8f : 2.1f, RealDt);
    const float TensionTarget = (!bMenuAudio && bHazard) ? 1.f : 0.f;
    MusicTensionBlend = LabAudio::StepSmooth(MusicTensionBlend, TensionTarget, bHazard ? 2.6f : .45f, RealDt);
    MusicHazardDuck = LabAudio::StepSmooth(MusicHazardDuck, bHazard ? .26f : 1.f, bHazard ? 6.0f : 1.4f, RealDt);

    const float LabWeight = 1.f - MusicLobbyBlend;
    const float LobbyGain = MusicBus * MusicHazardDuck * .52f * MusicLobbyBlend;
    const float CalmGain = MusicBus * MusicHazardDuck * .46f * LabWeight * (1.f - .55f * MusicTensionBlend);
    const float TensionGain = MusicBus * MusicHazardDuck * .50f * LabWeight * MusicTensionBlend;
    const bool bLabMusicLive = MusicBus > .0005f && LabWeight > .002f;

    LabAudio::Loop(MusicLobby, LobbyGain);
    LabAudio::Loop(MusicLabCalm, bLabMusicLive ? CalmGain : 0.f, bLabMusicLive);
    LabAudio::Loop(MusicLabTension, bLabMusicLive ? TensionGain : 0.f, bLabMusicLive);

    const float AmbTarget = bInLobby ? .16f : (bPausedMenu ? .28f : (bHazard ? .24f : .82f));
    AmbienceBlend = LabAudio::StepSmooth(AmbienceBlend, AmbTarget, bHazard ? 5.0f : 2.0f, RealDt);
    LabAudio::Loop(Ambience, AmbBus * AmbienceBlend);
}

void ALabChemistCharacter::Tick(float Dt)
{
    ON_SCOPE_EXIT
    {
        // The camera may be well behind the shoulder when reaching for
        // distant glass. Extend only the coat above the elbow, leaving the
        // wrist, cuff and lower arm at their authored lengths.
        if (!UpperSleeves.IsEmpty())
        {
            auto* Right=UpperSleeves[0].Get();
            const double Unit=Right->GetRelativeScale3D().X/.105;
            const FVector Axis=Right->GetRelativeRotation().RotateVector(FVector::UpVector);
            const double Reach=FVector::Dist(Arms->GetSocketLocation(TEXT("lowerarm_r")),Camera->GetComponentLocation());
            const double Length=FMath::Clamp(Reach*1.12,23.8,270.);
            Right->SetRelativeLocation(Axis*((Length*.5-.8)*Unit));
            Right->SetRelativeScale3D(FVector(.105,.105,Length*.01)*Unit);
        }
        // Also follow hidden arms on paused menu and review frames.
        for (UStaticMeshComponent* Cloth : UpperSleeves)
        {
            Cloth->SetVisibility(Arms->IsVisible() && !StartupCover && !bInLobby);
            if (Cloth->FirstPersonPrimitiveType!=Arms->FirstPersonPrimitiveType)
                Cloth->SetFirstPersonPrimitiveType(Arms->FirstPersonPrimitiveType);
        }
    };
    UpdateStartup();
#if WITH_EDITOR
    static const bool Neon=!GIsEditor && FParse::Param(FCommandLine::Get(),TEXT("LabNeonReview"));
    if (Neon && !bFirstFrame && Menu && !StartupCover) NeonFrame();
    if (bWorkReview) WorkReviewFrame();
#endif
    // Keep adaptive music & ambient mix alive even while the lobby/pause menu pauses the world.
    const bool bWorldPaused = Menu && GetWorld()->IsPaused();
    UpdateAudioMix(bWorldPaused);
    // Move only the lobby camera while the world and its chemistry are paused.
    if (bWorldPaused)
    {
        if (bInLobby)
            if (auto* PC = Cast<APlayerController>(GetController()))
                if (PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(0.f);
        return;
    }
    Super::Tick(Dt);
    if (RevealArmsFrame && GFrameCounter>=RevealArmsFrame && !Menu && !StartupCover)
    {
        Arms->SetVisibility(true);
        RevealArmsFrame=0;
    }
    if (bFirstFrame && IsLocallyControlled())
    {
        bFirstFrame = false;
#if WITH_EDITOR
        if (BeginAutomation()) return;
#endif
        if (!GIsEditor && !bRCReview && !GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower
#if WITH_EDITOR
            && !bReviewActive
#endif
        )
        {
            bInLobby = true;
            ToggleMenu();
            return;
        }
    }
    auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    if (Sim->bSpecialRoom)
    {
        const double Now=FPlatformTime::Seconds();
        const double Delta=Sim->LastPassTick>0 && !Menu ? Now-Sim->LastPassTick : 0.;
        Sim->LastPassTick=Menu ? 0. : Now;
        if (Sim->ConsumePass(Delta))
        {
            RestartLab();
            Sim->StopSpecial();
            bInLobby=true;
            ToggleMenu();
            Menu->ShowPage(ELabPage::Special);
            return;
        }
    }
    const int32 Kit = Sim->Mode==ELabMode::ChaosSandbox ? ULabSimSubsystem::FullKit : Sim->Worn;
    if (VisibleKit != Kit)
    {
        Arms->SetScalarParameterValueOnMaterials(TEXT("CoatOn"),(Kit & 1) ? 1.f : 0.f);
        Arms->SetScalarParameterValueOnMaterials(TEXT("GlovesOn"),(Kit & 2) ? 1.f : 0.f);
        for (UStaticMeshComponent* Cloth : UpperSleeves) Cloth->SetMaterial(0,Arms->GetMaterial(0));
        VisibleKit = Kit;
    }
    if (!Menu && Sim->EvacuateIfNeeded())
    {
        RestartLab();
        bEvacuated = bInLobby = true;
        ToggleMenu();
        return;
    }
    if (!Menu) RouteToShower(Dt);
    if (!bRCReview) UpdateView(Dt);
#if WITH_EDITOR
    if (Neon && !Menu) NeonFrame();
#endif
    Focus = Trace();
    UpdateFocus(Dt);
    auto* Vessel = Cast<ALabVesselActor>(Focus.Get());
    if (BannerTime > 0)
    {
        const float Dilation = GetWorld() ? FMath::Max(0.01f, UGameplayStatics::GetGlobalTimeDilation(this)) : 1.f;
        const float RealDt = FMath::Clamp(Dt / Dilation, 0.f, 0.05f);
        if ((BannerTime -= RealDt) <= 0) Banner.Empty();
    }
    if (!IsValid(Held)) Held = nullptr;
    UpdateForeground();
    if (PracticeStep>=0 && !Menu)
    {
        if (Sim->Mode!=ELabMode::ChaosSandbox) PracticeStep=INDEX_NONE;
        else UpdatePractice(Vessel,Dt);
    }
    if (Held)
    {
        if (JarTarget.IsValid() && (JarTarget.Get()!=Vessel || !Held->CapClear())) Dose(false);
        UpdateGrip(Dt,Vessel);
        // Pointing at a sample is safe. Only explicit use checks the protective kit.
        if (bDosing)
        {
            const bool Ready=(!JarTarget.IsValid() || PourAlpha>=.84f) &&
                (Held->Kind!=ELabToolKind::ReagentBottle ||
                (Held->CapClear() && PourAlpha>=.85f && PourRotation.GetAngle()>=FMath::DegreesToRadians(bReducedMotion ? 11. : 99.)));
            if (Ready)
            {
                if (Held->Kind != ELabToolKind::TitrationBurette || HeldTime >= 0.25f)
                    Held->Use(Vessel,Dt,HeldTime == 0);
                HeldTime += Dt;
                if (JarTarget.IsValid() && HeldTime>=.46f) Dose(false);
            }
        }
        Held->UpdateStream(Menu ? nullptr : Vessel,Dt,bReducedMotion);
        Held->UpdateStockSlosh(Dt,bReducedMotion);
#if WITH_EDITOR
        if (Neon) NeonStreamFrame();
#endif
    }
#if WITH_EDITOR
    if (bReviewActive) ReviewFrame();
#endif
    if (bRCReview) ReleaseFrame();
    if (CarryingBeaker()) PositionBeaker();
    Hands->UpdatePose(Arms,Held,CarryingBeaker());
    Hands->Solve(Arms,Held ? Held->Body.Get() : nullptr,Vessel ? Vessel->Glass.Get() : nullptr);
}

void ALabChemistCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    ResetFeelState();
    if (StartupCover && GetGameInstance())
        if (auto* View=GetGameInstance()->GetGameViewportClient())
            View->RemoveViewportWidgetContent(StartupCover.ToSharedRef());
    if (auto* Sub=InputSubsystem.Get(); Sub && Context)
        Sub->RemoveMappingContext(Context);
    InputSubsystem.Reset();
    if (Menu && GetGameInstance())
    {
        Menu->ClosePreview();
        if (auto* View = GetGameInstance()->GetGameViewportClient())
            View->RemoveViewportWidgetContent(Menu.ToSharedRef());
        Menu.Reset();
    }
    ClearHighlights();
    Super::EndPlay(Reason);
}
