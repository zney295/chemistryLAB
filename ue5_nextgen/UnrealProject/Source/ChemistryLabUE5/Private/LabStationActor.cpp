#include "LabStationActor.h"
#include "LabGameFeel.h"
#include "LabAudio.h"
#include "LabChemistCharacter.h"
#include "LabDirectToolActor.h"
#include "LabVesselActor.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/RectLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "LabScalabilitySubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Components/LightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

ALabStationActor::ALabStationActor()
{
    PrimaryActorTick.bCanEverTick = true;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    PilotLight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PilotLight"));
    PilotLight->SetupAttachment(Body);
    PilotLight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PilotLight->SetCastShadow(false);
    PilotLight->SetVisibility(false);
    StirBar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StirBar"));
    StirBar->SetupAttachment(Body);
    StirBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ALabStationActor::BeginPlay()
{
    Super::BeginPlay();
    if (StationKind==ELabStationKind::SinkWash || StationKind==ELabStationKind::ContractDesk)
    {
        const FName Tag=StationKind==ELabStationKind::SinkWash ? TEXT("LabFaucet") : TEXT("Monitor");
        for (TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
            if (It->ActorHasTag(Tag)) It->SetOwner(this);
    }
    Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    if (StationKind == ELabStationKind::AnalyticalScale) DockBoat(WeighingBoat);
    ClosedPosition = GetActorLocation();
    // The static cabinet casts the shadow of a fully retracted tray.
    if (StationKind == ELabStationKind::Drawer) Body->SetCastShadow(false);
    SetActorTickEnabled(StationKind == ELabStationKind::ContractDesk || StationKind == ELabStationKind::FilterStand);
    if (StationKind == ELabStationKind::FilterStand) SetActorTickInterval(.1f);
    if (StationKind == ELabStationKind::Mortar)
    {
        PestleOrigin = StirBar->GetRelativeLocation();
        StirBar->SetVisibility(true);
        StirBar->SetRelativeRotation(FRotator(22,0,0));
    }
    if (StationKind == ELabStationKind::Distiller)
    {
        DripOrigin = StirBar->GetRelativeLocation();
        StirBar->SetVisibility(false);
    }
    if (StationKind == ELabStationKind::ContractDesk)
    {
        for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
        {
            auto* Part = It->GetStaticMeshComponent();
            if (It->ActorHasTag(TEXT("Monitor"))) Monitor = Part->CreateDynamicMaterialInstance(0);
            if (It->ActorHasTag(TEXT("AlpineSky"))) AlpineSky = Part->CreateDynamicMaterialInstance(0);
            if (It->ActorHasTag(TEXT("FrostedPanes"))) FrostedPanes = Part->CreateDynamicMaterialInstance(0);
        }
        for (TActorIterator<ARectLight> It(GetWorld()); It; ++It)
            if (It->ActorHasTag(TEXT("WashLight"))) WashLight = It->GetLightComponent();
        for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) Sun = *It;
        for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It) Skylight = It->GetLightComponent();
        for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It) HeightFog = It->GetComponent();
        // Also initialize the paused home screen, before the first gameplay tick.
        UpdateDaylight();
        SetActorTickInterval(.1f);
    }
}

void ALabStationActor::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!Sim) return;
    if (StationKind == ELabStationKind::Mortar)
    {
        GrindingTime=Sim->Profile.bReducedMotion ? 0.f : FMath::Max(0.f,GrindingTime-Dt);
        const float AngleRad=GrindingTime*4.f*UE_PI;
        const float Env=FMath::Sin(GrindingTime*UE_PI);
        StirBar->SetRelativeLocation(PestleOrigin + FVector(FMath::Cos(AngleRad)*.72f,FMath::Sin(AngleRad)*.72f,
            -FMath::Abs(FMath::Sin(AngleRad*1.5f))*.38f)*Env);
        StirBar->SetRelativeRotation(FRotator(22.f+6.f*Env*FMath::Cos(AngleRad),GrindingTime*720.f,0.f));
        if (!GrindingTime)
        {
            StirBar->SetRelativeLocation(PestleOrigin);
            StirBar->SetRelativeRotation(FRotator(22,0,0));
            PilotLight->SetVisibility(false);
            SetActorTickEnabled(false);
        }
        return;
    }
    if (StationKind == ELabStationKind::Distiller)
    {
        const double Left = Sim->CollectGoalMl-Sim->CollectedMl;
        if (Sim->bDistilling && Left>1.e-6 && Dt>0 && !Sim->RecoverWater(FMath::Min(Left,Dt*5.)))
        {
            Sim->bDistilling = false;
            if (OperatorPawn.IsValid()) OperatorPawn->Status(TEXT("DistillBlocked"));
        }
        if (Sim->CollectedMl+1.e-6>=Sim->CollectGoalMl && Sim->bDistilling)
        {
            Sim->bDistilling=false;
            LabAudio::Play(this,TEXT("/Game/Audio/SFX_PhBeep.SFX_PhBeep"));
        }
        DripPhase=FMath::Fmod(DripPhase+Dt*3.f,1.f);
        StirBar->SetVisibility(Sim->bDistilling && !Sim->Profile.bReducedMotion);
        StirBar->SetRelativeLocation(DripOrigin - FVector(0,0,DripPhase*DripPhase*4./GetActorScale3D().Z));
        PilotLight->SetVisibility(Sim->bDistilling);
        SetActorTickEnabled(Sim->bDistilling);
        return;
    }
    if (StationKind == ELabStationKind::TerraceDoor)
    {
        // Re-open if the player steps through the threshold during closing.
        if (!bOpen && SliderUser.IsValid())
        {
            const FVector Local = SliderUser->GetActorLocation()-ClosedPosition;
            if (FMath::Abs(Local.X)<54 && FMath::Abs(Local.Y)<145) bOpen = true;
        }
        const FVector Goal = ClosedPosition + FVector(0,bOpen ? 185. : 0.,0);
        SetActorLocation(Sim->Profile.bReducedMotion ? Goal :
            FMath::VInterpConstantTo(GetActorLocation(),Goal,Dt,215.f));
        if (GetActorLocation().Equals(Goal,.01)) SetActorTickEnabled(false);
        return;
    }
    if (StationKind == ELabStationKind::Drawer)
    {
        SlideTime+=Dt;
        const float Alpha=Sim->Profile.bReducedMotion ? 1.f :
            FMath::SmoothStep(0.f,bUsingHandle ? .28f : .15f,SlideTime);
        SetActorLocation(ClosedPosition+GetActorForwardVector()*FMath::Lerp(SlideStartCm,TravelCm,Alpha));
        if (Alpha>=1 && (!bUsingHandle || Sim->Profile.bReducedMotion || SlideTime>=.48f))
        {
            if (TravelCm == 0) Body->SetCastShadow(false);
            SetActorTickEnabled(false);
        }
        return;
    }
    if (StationKind == ELabStationKind::FilterStand)
    {
        if (PilotLight->IsVisible() && Sim->ResidueGrams <= 0) PilotLight->SetVisibility(false);
        if (!PilotLight->IsVisible() && Sim->ResidueGrams>0)
        {
            PilotLight->SetVisibility(true);
            if (auto* Mat = PilotLight->CreateDynamicMaterialInstance(0))
            {
                Mat->SetVectorParameterValue(TEXT("PrecipitateRGB"),Sim->Residue.PrecipitateRGB);
                Mat->SetScalarParameterValue(TEXT("PrecipitateMorphology"),Sim->Residue.PrecipitateMorphology*.25f);
            }
        }
        return;
    }
    Sim->SolarHour = FMath::Fmod(Sim->SolarHour + Dt/30.,24.);
    UpdateDaylight();
    if (Monitor) Monitor->SetVectorParameterValue(TEXT("Reading"),Sim->LastReading);
}

void ALabStationActor::UpdateDaylight()
{
    if (!Sim) return;
    const auto* Graphics = GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
    const bool WithoutGI = Graphics && Graphics->NeedsSkyFill();
    if (FMath::Abs(LastSolarHour-Sim->SolarHour) < 1./120. && bLastSkyFill==WithoutGI) return;
    bLastSkyFill=WithoutGI;
    LastSolarHour = Sim->SolarHour;
    const float Angle = float((LastSolarHour-6.)*UE_DOUBLE_PI/12.);
    const float Height = FMath::Sin(Angle);
    const float Day = FMath::SmoothStep(-.14f,.14f,Height);
    const float Noon = FMath::SmoothStep(.055f,.53f,Height);
    const float Dusk = Day*(1.f-Noon);
    if (AlpineSky) AlpineSky->SetScalarParameterValue(TEXT("SolarAngle"),Angle);
    const float Daylight=Day*(.23f+.77f*Noon);
    if (FrostedPanes) FrostedPanes->SetScalarParameterValue(TEXT("Daylight"),Daylight);
    if (WashLight.IsValid())
    {
        WashLight->SetTemperature(FMath::Lerp(3490.f,5120.f,Daylight));
        WashLight->SetIntensity(FMath::Lerp(WithoutGI ? 3010.f : 2610.f,2010.f,Daylight));
    }

    // Incoming rays must clear the 3.18 m lintel and reach the 95 cm bench
    // seven metres from the east wall. A single shadow map serves sun and moon.
    if (Sun.IsValid())
    {
        const FVector ToLight(1., -.48*FMath::Cos(Angle), .035+.255*FMath::Abs(Height));
        Sun->SetActorRotation((-ToLight).Rotation());
        auto* Key = Sun->GetLightComponent();
        Key->SetTemperature(FMath::Lerp(8500.f, FMath::Lerp(3400.f,5300.f,Noon),Day));
        Key->SetIntensity(FMath::Lerp(.20f, FMath::Lerp(2.8f,3.95f,Noon),Day));
        Key->SetLightColor(FMath::Lerp(FLinearColor(.38f,.61f,1.f), FLinearColor(1.f,.95f,.88f),Day));
    }
    if (Skylight.IsValid())
    {
        Skylight->SetIntensity(FMath::Lerp(WithoutGI ? 1.25f : .99f,WithoutGI ? 1.37f : 1.12f,Day));
        Skylight->SetLightColor(FMath::Lerp(FLinearColor(.83f,.91f,1.f),FLinearColor(.94f,.91f,1.f),Dusk));
    }
    if (HeightFog.IsValid())
    {
        const FLinearColor Haze = FMath::Lerp(FLinearColor(.028f,.061f,.14f),
            FMath::Lerp(FLinearColor(1.05f,.51f,.32f),FLinearColor(.55f,.83f,1.24f),Noon),Day);
        HeightFog->SetFogDensity(.077f+.041f*Dusk+.016f*(1.f-Day));
        HeightFog->SetFogInscatteringColor(Haze);
        HeightFog->SetDirectionalInscatteringColor(FMath::Lerp(FLinearColor(.018f,.03f,.072f),
            FMath::Lerp(FLinearColor(.9f,.35f,.14f),FLinearColor(.42f,.38f,.29f),Noon),Day));
    }
}

ALabDirectToolActor* ALabStationActor::Contents() const
{
    return bOpen && Stored.IsValid() && Stored->GetAttachParentActor()==this ? Stored.Get() : nullptr;
}

bool ALabStationActor::Store(ALabDirectToolActor* Tool,const FTransform& Pose)
{
    if (StationKind != ELabStationKind::Drawer || !bOpen || !IsValid(Tool) ||
        (Stored.IsValid() && Stored->GetAttachParentActor()==this)) return false;
    const FBox Bounds = Tool->Body->GetStaticMesh()->GetBoundingBox().TransformBy(Pose);
    const FVector Size = Bounds.GetSize();
    if (Size.X>42 || Size.Y>48 || Size.Z>25) return false;
    if (!Tool->AttachToActor(this,FAttachmentTransformRules::KeepWorldTransform)) return false;
    FTransform Destination = Pose;
    Destination.AddToTranslation(GetActorLocation() - GetActorForwardVector()*22. +
        FVector(0,0,2) - FVector(Bounds.GetCenter().X,Bounds.GetCenter().Y,Bounds.Min.Z));
    Tool->SetActorTransform(Destination);
    Tool->FilterSource.Reset();
    Stored = Tool;
    return true;
}

bool ALabStationActor::IsLocked() const
{
    if (!Sim || Sim->Mode == ELabMode::ChaosSandbox) return false;
    if (StationKind == ELabStationKind::Mortar) return !Sim->HasEquipment(ELabEquipment::Mortar);
    if (StationKind == ELabStationKind::Distiller) return !Sim->HasEquipment(ELabEquipment::Distiller);
    if (StationKind == ELabStationKind::Microscope) return !Sim->HasEquipment(ELabEquipment::Microscope);
    if (StationKind == ELabStationKind::AnalyticalScale) return !Sim->HasEquipment(ELabEquipment::AnalyticalScale);
    if (StationKind == ELabStationKind::Hotplate) return !Sim->HasEquipment(ELabEquipment::Hotplate);
    return false;
}

ALabStationActor* ALabStationActor::ScaleAt(AActor* Target)
{
    if (const auto* Tool = Cast<ALabDirectToolActor>(Target); Tool && Tool->Kind == ELabToolKind::WeighingBoat)
        Target = Tool->GetAttachParentActor();
    auto* Station = Cast<ALabStationActor>(Target);
    return Station && Station->StationKind == ELabStationKind::AnalyticalScale ? Station : nullptr;
}

bool ALabStationActor::DockBoat(ALabDirectToolActor* Boat)
{
    if (StationKind != ELabStationKind::AnalyticalScale || !IsValid(Boat) ||
        Boat != WeighingBoat || Boat->Kind != ELabToolKind::WeighingBoat) return false;
    if (!Boat->AttachToActor(this,FAttachmentTransformRules::KeepWorldTransform)) return false;
    Boat->SetActorLocationAndRotation(GetActorLocation() + GetActorUpVector() * PanHeightCm,GetActorRotation());
    return true;
}

bool ALabStationActor::HasDockedBoat() const
{
    return IsValid(WeighingBoat) && WeighingBoat->GetAttachParentActor() == this;
}

double ALabStationActor::GrossGrams() const
{
    return HasDockedBoat() ? WeighingBoat->EmptyMassGrams + double(WeighingBoat->Grams) : 0;
}

double ALabStationActor::ReadingGrams() const
{
    return GrossGrams() - TareGrams;
}

bool ALabStationActor::LoadSample(const ALabDirectToolActor* Jar, ALabChemistCharacter* User)
{
    if (!IsValid(User) || !IsValid(Jar) || !Sim || StationKind != ELabStationKind::AnalyticalScale) return false;
    if (IsLocked()) { User->Status(TEXT("EquipmentLocked")); return false; }
    if (!HasDockedBoat() || WeighingBoat->Grams > 0) { User->Status(TEXT("EmptyBoatNeeded")); return false; }
    if (Jar->Kind != ELabToolKind::PowderJar || !Jar->HasCap() || !Jar->CapClear() || Jar->Chemical.IsEmpty())
    {
        User->Status(TEXT("OpenPowderJarNeeded"));
        return false;
    }
    const double Amount = FMath::RoundToDouble(Jar->Grams * 1000.) * .001;
    const double Stock = Sim->Available(Jar->Chemical);
    if (!FMath::IsFinite(Amount) || Amount <= 0 || (Stock >= 0 && Stock + 1.e-6 < Amount))
    {
        User->Status(TEXT("Insufficient"));
        return false;
    }
    if (!Sim->ProtectedAction()) return false;
    WeighingBoat->SetSample(Jar->Chemical,Jar->DisplayLabel,Amount);
    WeighingBoat->Clink();
    return true;
}

void ALabStationActor::AdjustSetpoint(float Scroll)
{
    if (StationKind == ELabStationKind::Distiller && Sim && !Sim->bDistilling && !IsLocked())
    {
        const double Old=Sim->CollectGoalMl;
        Sim->CollectGoalMl = FMath::Clamp(Old + 5.*FMath::RoundToInt(Scroll),5.,100.);
        if (Old!=Sim->CollectGoalMl) Sim->ConfirmLesson(10);
    }
    if (StationKind == ELabStationKind::Hotplate && !IsLocked())
        TargetC = FMath::Clamp(TargetC + FMath::RoundToInt(Scroll) * 5.,30.,80.);
}

void ALabStationActor::ToggleStirring(ALabChemistCharacter* User)
{
    if (StationKind != ELabStationKind::Hotplate || !IsValid(User)) return;
    if (IsLocked()) { User->Status(TEXT("EquipmentLocked")); return; }
    if (!bStir && !Sim->ProtectedAction()) return;
    bStir = !bStir;
    UpdatePilot();
    User->TriggerFeelEvent(uint8(ELabFeelTier::Small), false);
}

void ALabStationActor::UpdateHotplate(bool bHasLiquid, float Dt)
{
    if (IsLocked()) PowerOff();
    if (!Sim || Sim->Profile.bReducedMotion)
    {
        StirSpinSpeed = 0.f;
        return;
    }
    const float Goal = (bStir && bHasLiquid) ? 520.f : 0.f;
    StirSpinSpeed = FMath::FInterpTo(StirSpinSpeed, Goal, FMath::Min(Dt, .1f), bStir ? 6.5f : 4.5f);
    if (StirSpinSpeed > 1.f)
        StirBar->AddLocalRotation(FRotator(0, Dt * StirSpinSpeed, 0));
}

void ALabStationActor::UpdatePilot()
{
    PilotLight->SetVisibility(bHeat || bStir);
}

void ALabStationActor::PowerOff()
{
    StirSpinSpeed = 0.f;
    if (!bHeat && !bStir) return;
    bHeat = bStir = false;
    UpdatePilot();
}

float ALabStationActor::HandleContact() const
{
    if (!bUsingHandle || !IsActorTickEnabled()) return 0.f;
    return FMath::SmoothStep(-.16f,0.f,SlideTime)*(1.f-FMath::SmoothStep(.28f,.48f,SlideTime));
}

void ALabStationActor::SlideDrawer(float Steps,bool WithHandle)
{
    if (StationKind != ELabStationKind::Drawer) return;
    SlideStartCm=FVector::DotProduct(GetActorLocation()-ClosedPosition,GetActorForwardVector());
    bUsingHandle=WithHandle;
    SlideTime=WithHandle ? -.16f : 0.f;
    TravelCm = FMath::Clamp(TravelCm + 7.f*Steps,0.f,35.f);
    // Until the centre of the tray clears the cabinet, the item is inaccessible.
    if (TravelCm > 0) Body->SetCastShadow(true);
    const bool Accessible = TravelCm >= 21.f;
    if (Accessible != bOpen)
    {
        if (auto* Item = Stored.Get(); Item && Item->GetAttachParentActor()==this)
        {
            if (bOpen) StoredCollision = Item->Body->GetCollisionEnabled();
            Item->Body->SetCollisionEnabled(Accessible ? StoredCollision : ECollisionEnabled::NoCollision);
        }
        bOpen = Accessible;
    }
    SetActorTickEnabled(true);
}

void ALabStationActor::ResetStation()
{
    if (StationKind==ELabStationKind::Drawer || StationKind==ELabStationKind::TerraceDoor)
    {
        Stored.Reset();
        SliderUser.Reset();
        TravelCm = 0;
        bOpen = false;
        SetActorLocation(ClosedPosition);
        SetActorTickEnabled(false);
        if (StationKind==ELabStationKind::Drawer) Body->SetCastShadow(false);
    }
    if (StationKind==ELabStationKind::AnalyticalScale)
    {
        TareGrams = 0;
        DockBoat(WeighingBoat);
    }
    if (StationKind==ELabStationKind::Mortar)
    {
        GrindingTime=0;
        PilotLight->SetVisibility(false);
        StirBar->SetRelativeLocation(PestleOrigin);
        StirBar->SetRelativeRotation(FRotator(22,0,0));
        SetActorTickEnabled(false);
    }
    if (StationKind==ELabStationKind::Distiller)
    {
        Sim->bDistilling=false;
        PilotLight->SetVisibility(false);
        StirBar->SetVisibility(false);
        SetActorTickEnabled(false);
    }
    if (StationKind==ELabStationKind::FilterStand) PilotLight->SetVisibility(false);
    if (StationKind==ELabStationKind::Hotplate)
    {
        PowerOff();
        TargetC = 45;
    }
}

bool ALabStationActor::ClearFilter()
{
    if (StationKind != ELabStationKind::FilterStand || !Sim || Sim->ResidueGrams <= 0) return false;
    if (!Sim->ProtectedAction() || !Sim->Reset(Sim->DishId)) return false;
    PilotLight->SetVisibility(false);
    LabAudio::Play(this,TEXT("/Game/Audio/SFX_GlassClink.SFX_GlassClink"));
    return true;
}

bool ALabStationActor::Interact(ALabChemistCharacter* User)
{
    if (!IsValid(User) || !GetGameInstance() || User->GetWorld()!=GetWorld()) return false;
    if (StationKind == ELabStationKind::Mortar)
    {
        if (IsLocked()) { User->Status(TEXT("EquipmentLocked")); return false; }
        auto* Tool = User->GetHeldTool();
        if (!Tool || (Tool->Kind!=ELabToolKind::PowderSpatula && Tool->Kind!=ELabToolKind::WeighingBoat)
            || Tool->Chemical!=TEXT("glucose") || Tool->Grams<=0)
        {
            User->Status(TEXT("GrindHint"));
            return false;
        }
        if (Tool->bMilled || !Sim->ProtectedAction()) return false;
        Tool->bMilled=true;
        Sim->ConfirmLesson(9);
        User->Status(TEXT("Ground"));
        GrindingTime = 1.f;
        SetActorTickEnabled(true);
        PilotLight->SetVisibility(!Sim->Profile.bReducedMotion);
        Tool->Clink();
        User->TriggerFeelEvent(uint8(ELabFeelTier::Small), false);
        return true;
    }
    if (StationKind == ELabStationKind::Distiller)
    {
        if (IsLocked()) { User->Status(TEXT("EquipmentLocked")); return false; }
        if (!Sim->bDistilling)
        {
            if (!IsValid(Boiler) || !IsValid(Condensate) || Sim->CollectGoalMl<=Sim->CollectedMl+1.e-6 ||
                Boiler->Visual.LiquidVolumeLitres<=0)
            {
                User->Status(TEXT("DistillBlocked"));
                return false;
            }
            if (!Sim->ProtectedAction()) return false;
        }
        OperatorPawn = User;
        Sim->bDistilling = !Sim->bDistilling;
        SetActorTickEnabled(true);
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_PhBeep.SFX_PhBeep"));
        return true;
    }
    if (StationKind == ELabStationKind::TerraceDoor)
    {
        bOpen = !bOpen;
        SliderUser = User;
        SetActorTickEnabled(true);
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_Drawer.SFX_Drawer"));
        return true;
    }
    if (StationKind == ELabStationKind::Microscope)
    {
        if (IsLocked()) { User->Status(TEXT("EquipmentLocked")); return false; }
        if (Sim->ResidueGrams <= 0) { User->Status(TEXT("NeedResidue")); return false; }
        if (!Sim->ProtectedAction()) return false;
        User->OpenMicroscope();
        return User->MenuOpen();
    }
    if (StationKind == ELabStationKind::FilterStand)
    {
        auto* Tool = User->GetHeldTool();
        auto* Sample = Tool && Tool->Kind==ELabToolKind::FilterFunnel ? Tool->FilterSource.Get() : nullptr;
        if (!IsValid(Sample)) { User->Status(TEXT("FilterHint")); return false; }
        if (!IsValid(Filtrate) || !Sim->Recover(Sample->VesselId,Filtrate->VesselId))
        {
            User->Status(TEXT("FilterBlocked"));
            return false;
        }
        Tool->FilterSource.Reset();
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_PourLiquid.SFX_PourLiquid"));
        User->Status(TEXT("WatchGlass"));
        Sim->ConfirmLesson(8);
        return true;
    }
    if (StationKind == ELabStationKind::FumeHoodSwitch) { User->ToggleHood(); return true; }
    if (StationKind == ELabStationKind::SupplyCabinet)
    {
        User->OpenCabinet();
        return true;
    }
    if (StationKind == ELabStationKind::ContractDesk || StationKind == ELabStationKind::Locker)
    {
        if (StationKind==ELabStationKind::ContractDesk) Sim->ConfirmLesson(13);
        User->OpenDesk(StationKind == ELabStationKind::Locker);
        return User->MenuOpen();
    }
    if (StationKind == ELabStationKind::Drawer)
    {
        SlideDrawer(bOpen ? -5.f : 5.f,true);
        Sim->ConfirmLesson(12);
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_Drawer.SFX_Drawer"));
        return true;
    }
    if (StationKind == ELabStationKind::AnalyticalScale || StationKind == ELabStationKind::Hotplate)
    {
        if (IsLocked()) { User->Status(TEXT("EquipmentLocked")); return false; }
        if (StationKind == ELabStationKind::AnalyticalScale)
        {
            TareGrams = GrossGrams();
            Sim->ConfirmLesson(5);
            LabAudio::Play(this,TEXT("/Game/Audio/SFX_PhBeep.SFX_PhBeep"));
            User->TriggerFeelEvent(uint8(ELabFeelTier::Small), false);
        }
        else
        {
            if (!IsValid(HeatedVessel)) return false;
            if (!bHeat && !Sim->ProtectedAction()) return false;
            bHeat = !bHeat;
            if (bHeat) Sim->ConfirmLesson(6);
            UpdatePilot();
            User->TriggerFeelEvent(uint8(ELabFeelTier::Small), false);
        }
        return true;
    }
    if (StationKind == ELabStationKind::EmergencyShower)
    {
        GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Shower();
        for (TActorIterator<ALabVesselActor> It(GetWorld());It;++It) It->ResetVessel();
        GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->bHoodOn = true;
        User->Status(TEXT("ShowerReset"));
    }
    else
    {
        auto* Target = User->CarriedVessel();
        if (!Target)
        {
            Target=User->NearestVessel(GetActorLocation());
            if (Target && FVector::DistSquared(GetActorLocation(),Target->GetActorLocation())>180.*180.)
                Target=nullptr;
        }
        if (!Target || !Target->ResetVessel()) { User->Status(TEXT("Unavailable")); return false; }
        LabAudio::Play(this,TEXT("/Game/Audio/SFX_GlassClink.SFX_GlassClink"));
        User->Status(TEXT("Washed"));
    }
    LabAudio::Play(this,TEXT("/Game/Audio/SFX_PourLiquid.SFX_PourLiquid"));
    return true;
}
