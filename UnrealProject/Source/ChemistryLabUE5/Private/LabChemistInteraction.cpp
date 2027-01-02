#include "LabChemistCharacter.h"
#include "LabGameFeel.h"
#include "LabGravityDrop.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "CollisionShape.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "LabSimSubsystem.h"
#include "LabDirectToolActor.h"
#include "LabStationActor.h"
#include "LabVesselActor.h"
#include "LabGasCollectorActor.h"
#include "LabLocalizationSubsystem.h"
#include "LabHandIKSolverComponent.h"
#include "LabMenuOverlay.h"

bool ALabChemistCharacter::CanReachSample(const AActor* Target) const
{
    if (!IsValid(Target)) return false;
    const FVector Delta=Target->GetActorLocation()-Camera->GetComponentLocation();
    return Delta.SizeSquared()<=FMath::Square(145.) && Delta.GetSafeNormal().Dot(Camera->GetForwardVector())>.7;
}

AActor* ALabChemistCharacter::Trace(FHitResult* Result) const
{
    const FVector Start = Camera->GetComponentLocation();
    FHitResult Hit;
    FCollisionQueryParams Params(NAME_None,false,this);
    if (Held) Params.AddIgnoredActor(Held.Get());
    if (CarriedBeaker.IsValid()) Params.AddIgnoredActor(CarriedBeaker.Get());
    GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Camera->GetForwardVector()*240.f,ECC_Visibility,Params);
    // A convex collision hull spans the recess between the worktop and plinth.
    // Trace against the visible front when aiming at the cabinet or a drawer.
    static const FName CaseworkName(TEXT("AlpineLab_SM_Casework"));
    const auto* HitPart = Cast<UStaticMeshComponent>(Hit.GetComponent());
    const auto* Station = Cast<ALabStationActor>(Hit.GetActor());
    if ((Station && (Station->StationKind == ELabStationKind::Drawer ||
        Station->StationKind == ELabStationKind::Distiller)) ||
        (HitPart && HitPart->GetStaticMesh() && HitPart->GetStaticMesh()->GetFName()==CaseworkName))
    {
        Params.bTraceComplex = true;
        GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Camera->GetForwardVector()*240.f,ECC_Visibility,Params);
    }
    if (Result) *Result = Hit;
    if (auto* Detail=Hit.GetActor(); Detail && Detail->ActorHasTag(TEXT("LabStationPart")))
        if (auto* OwnerStation=Cast<ALabStationActor>(Detail->GetOwner())) return OwnerStation;
    if (auto* Mounted=Cast<ALabDirectToolActor>(Hit.GetActor()); Mounted && Mounted->MountedVessel.IsValid())
        return Mounted->MountedVessel.Get();
    return Hit.GetActor();
}

void ALabChemistCharacter::RouteToShower(float Dt)
{
    if (!GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower)
    {
        EvacuationTimer=0;
        bAtShower=false;
        return;
    }
    Dose(false);
    if (bAtShower) return;
    EvacuationTimer+=Dt;
    if (EvacuationTimer<1.25f && !bReducedMotion) return;
    for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
        if (It->StationKind==ELabStationKind::EmergencyShower)
        {
            // Place the player on the aisle side and leave the last action to Grab.
            RestartLab();
            const FVector Target=It->GetActorLocation();
            const FVector Pos(Target.X+110.,Target.Y,RoundStart.GetLocation().Z);
            SetActorLocation(Pos,false,nullptr,ETeleportType::TeleportPhysics);
            if (GetController()) GetController()->SetControlRotation((Target-Pos-FVector(0,0,64)).Rotation());
            bAtShower=true;
            return;
        }
}

// Both precise placement and deliberate drops require the same five
// supporting points and footprint clearance. A drop also needs a clear shaft.
static bool ResolveLabSupport(UWorld* World,UStaticMeshComponent* Part,const FTransform& Original,
    const FHitResult& Hit,float HeightCm,FTransform& Placement)
{
    AActor* Surface=Hit.GetActor();
    Placement=Original;
    if (Part->GetStaticMesh() && Hit.bBlockingHit && Hit.ImpactNormal.Z > .95 && !Cast<ALabVesselActor>(Surface)
        && !Cast<ALabDirectToolActor>(Surface) && !Cast<APawn>(Surface))
    {
        const FBox LocalBox = Part->GetStaticMesh()->GetBoundingBox();
        const FBox Bounds = LocalBox.TransformBy(Original);
        const FVector LocalExtent = LocalBox.GetExtent() * Original.GetScale3D().GetAbs();
        const FQuat PlaceRot = Original.GetRotation();
        const FVector Offset = Hit.ImpactPoint -
            FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
        FCollisionQueryParams Query(NAME_None,false,Part->GetOwner());
        // Require a flat, visible support under the footprint. A convex collision
        // hull alone can bridge open air (a cabinet recess or the lip of a tray).
        FCollisionQueryParams SupportQuery(Query);
        SupportQuery.bTraceComplex=true;
        bool Supported=true;
        for (const FVector2D Point : {FVector2D(0,0),FVector2D(.72,0),FVector2D(-.72,0),
                                      FVector2D(0,.72),FVector2D(0,-.72)})
        {
            FHitResult Foot;
            const FVector LocalAt = PlaceRot.RotateVector(FVector(Point.X*LocalExtent.X,Point.Y*LocalExtent.Y,0));
            const FVector At=Hit.ImpactPoint+FVector(LocalAt.X,LocalAt.Y,0);
            if (!World->LineTraceSingleByChannel(Foot,At+FVector(0,0,1),At-FVector(0,0,1),
                ECC_Visibility,SupportQuery) || FMath::Abs(Foot.ImpactPoint.Z-At.Z)>.05 ||
                Foot.ImpactNormal.Z<.98 || !Foot.GetComponent() || !Foot.GetComponent()->IsVisible())
            {
                Supported=false;
                break;
            }
        }
        // Clearance belongs to the overlap probe only, never to the resting pose.
        if (Supported && !World->OverlapBlockingTestByChannel(Bounds.GetCenter()+Offset+FVector(0,0,.10),
            PlaceRot,ECC_Visibility, FCollisionShape::MakeBox(LocalExtent), Query))
        {
            Placement.AddToTranslation(Offset);
            if (HeightCm>0.f)
            {
                const FVector Base=Bounds.GetCenter()+Offset+FVector(0,0,.10);
                FHitResult Block;
                if (World->SweepSingleByChannel(Block,Base,Base+FVector::UpVector*HeightCm,
                    PlaceRot,ECC_Visibility,FCollisionShape::MakeBox(LocalExtent),Query)) return false;
            }
            return true;
        }
    }
    return false;
}

void ALabChemistCharacter::PositionBeaker()
{
    auto* Cup=CarriedBeaker.Get();
    if (!Cup || !Cup->Glass->GetStaticMesh()) return;
    const FBox Box=Cup->Glass->GetStaticMesh()->GetBoundingBox();
    // The projecting lip shifts the bounds. Grip the cylinder around its
    // pivot and face the spout away from the thumb.
    const FVector Center=FVector(0,0,Box.GetCenter().Z)*Cup->GetActorScale3D();
    const FQuat View=Camera->GetComponentQuat();
    const FQuat Orientation=View*FRotator(0,160,0).Quaternion();
    const FVector Socket=Arms->GetSocketLocation(TEXT("tool_grip_r"));
    const FVector Axis=Socket+View.RotateVector(FVector(-.877,-1.461,.32));
    Cup->SetActorLocationAndRotation(Axis-Orientation.RotateVector(Center),Orientation);
}

void ALabChemistCharacter::ReturnBeaker()
{
    if (auto* Cup=CarriedBeaker.Get())
    {
        Cup->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        Cup->Glass->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
        Cup->SetActorTransform(BeakerHome,false,nullptr,ETeleportType::TeleportPhysics);
        Cup->Glass->SetCollisionEnabled(BeakerCollision);
        Cup->Footprint->SetVisibility(true);
        Arms->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
        Camera->SetFirstPersonScale(.65f);
    }
    CarriedBeaker.Reset();
}

bool ALabChemistCharacter::TryDropGlass(ALabVesselActor* Vessel,const FHitResult& Hit)
{
    if (!Vessel || !Vessel->CanDropGlass() || !Hit.bBlockingHit || Cast<ALabStationActor>(Hit.GetActor()) ||
        Cast<ALabGasCollectorActor>(Hit.GetActor())) return false;
    const bool Cup=CarriedBeaker.Get()==Vessel;
    if (!Cup && (!Held || Held->ClampedTube.Get()!=Vessel)) return false;
    const float Height=FMath::Clamp(float(Vessel->Glass->Bounds.GetBox().Min.Z-Hit.ImpactPoint.Z),0.f,FLabGravityDrop::MaxHeight);
    FTransform Target;
    if (Height<1.f || !ResolveLabSupport(GetWorld(),Vessel->Glass,Cup ? BeakerHome : Held->TubeHomeTransform,
            Hit,Height,Target)) return false;
    if (Cup) ReturnBeaker();
    else Held->ReturnTube();
    Vessel->BeginGlassDrop(Target,Height,bReducedMotion);
    return true;
}

void ALabChemistCharacter::Grab()
{
    const auto* PC=Cast<APlayerController>(GetController());
    const bool Modified=PC && PracticeStep<0 &&
        ((Binding(TEXT("Grab"))!=EKeys::LeftShift && PC->IsInputKeyDown(EKeys::LeftShift)) ||
         (Binding(TEXT("Grab"))!=EKeys::RightShift && PC->IsInputKeyDown(EKeys::RightShift)));
    GrabWithModifier(Modified);
}

void ALabChemistCharacter::GrabWithModifier(bool Modified)
{
    Dose(false);
    if (GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower)
    {
        if (bAtShower)
            for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
                if (It->StationKind==ELabStationKind::EmergencyShower)
                {
                    It->Interact(this);
                    break;
                }
        return;
    }
    FHitResult Hit;
    AActor* Surface = Trace(&Hit);
    if (auto* Cup=CarriedBeaker.Get())
    {
        if (auto* Sink=Cast<ALabStationActor>(Surface); !Modified && Sink && Sink->StationKind==ELabStationKind::SinkWash)
        {
            Sink->Interact(this);
            return;
        }
        if (Modified)
        {
            if (!TryDropGlass(Cup,Hit)) Status(TEXT("Unavailable"));
        }
        else ReturnBeaker();
        return;
    }
    if (Modified && !Held)
    {
        if (auto* Cup=Cast<ALabVesselActor>(Surface); Cup && !Cup->RackNumber && Cup->CanDropGlass() &&
            !Cup->GetAttachParentActor() && CanReachSample(Cup) && Arms->DoesSocketExist(TEXT("tool_grip_r")))
        {
            if (!Cup->Sim->ProtectedAction()) return;
            BeakerHome=Cup->GetActorTransform();
            BeakerCollision=Cup->Glass->GetCollisionEnabled();
            if (!Cup->AttachToComponent(Arms,FAttachmentTransformRules::KeepWorldTransform,TEXT("tool_grip_r"))) return;
            CarriedBeaker=Cup;
            Cup->Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Cup->Footprint->SetVisibility(false);
            Cup->Glass->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Arms->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Camera->SetFirstPersonScale(.5f);
            PositionBeaker();
            return;
        }
    }
    if (Held && Held->Kind==ELabToolKind::TitrationBurette)
    {
        Held->SetOwner(nullptr);
        Held->SetActorTransform(PickupTransform);
        Held->BuretteBase->SetRelativeLocation(FVector::ZeroVector);
        const FVector Center=Held->BuretteBase->Bounds.Origin;
        Held->Footprint->SetWorldLocation(FVector(Center.X,Center.Y,PickupTransform.GetLocation().Z+.035));
        Held->Body->SetCollisionEnabled(PickupCollision);
        if (Held->Clink(), true)
        {
            TriggerFeelPulse(0.28f, 0.f, -0.48f, -1.6f, 0.8f, 0.14f);
        }
        Held=nullptr;
        BuretteTarget.Reset();
        return;
    }
    if (Held && Held->Kind==ELabToolKind::TestTubeClamp)
    {
        if (Held->ClampedTube.IsValid())
        {
            if (Modified)
            {
                if (!TryDropGlass(Held->ClampedTube.Get(),Hit)) Status(TEXT("Unavailable"));
                return;
            }
            Held->ReturnTube();
            Held->Clink();
            TriggerFeelPulse(-0.20f, 0.f, 0.22f, 0.8f, -0.9f, 0.11f);
            return;
        }
        if (Held->ClampTube(Cast<ALabVesselActor>(Surface)))
        {
            TriggerFeelPulse(0.24f, 0.f, -0.25f, -1.1f, 1.1f, 0.12f);
            Status(TEXT("TubeClamped"));
            return;
        }
    }
    if (auto* Trap=Cast<ALabGasCollectorActor>(Surface); Trap && !Held)
    {
        Trap->CycleMethod(this);
        return;
    }
    if (auto* Beaker = Cast<ALabVesselActor>(Surface))
    {
        // A vessel is a dosing target. Its rim cannot support another container.
        if (Held && !Held->SlotType.IsEmpty())
        {
            Status(Held->CapClear() ? (Held->IsJar() ? TEXT("SpoonPour") : TEXT("Pour")) : TEXT("Uncap"));
            return;
        }
        if (Held && ((Held->Kind==ELabToolKind::FilterFunnel && !Held->FilterSource.IsValid() &&
            Beaker->HasNarrowOpening()) || Held->Kind==ELabToolKind::GasStopper))
        {
            if (!Held->MountOn(Beaker)) { Status(TEXT("Unavailable")); return; }
            if (Held->Kind==ELabToolKind::FilterFunnel) Status(TEXT("FunnelMounted"));
            else Status(TEXT("GasStopperSealed"));
            TriggerFeelPulse(0.25f, 0.f, -0.45f, -1.5f, 0.9f, 0.13f);
            Held=nullptr;
            return;
        }
        if (!Held && Beaker->MountedFunnel.IsValid())
        {
            Surface=Beaker->MountedFunnel.Get();
            Beaker->MountedFunnel->ResetTool();
            Status(TEXT("FunnelRemoved"));
        }
        else if (!Held && Beaker->MountedStopper.IsValid())
        {
            Surface=Beaker->MountedStopper.Get();
            Beaker->MountedStopper->ResetTool();
        }
        else if (Beaker->FilterStand) Surface = Beaker->FilterStand;
        else if (Beaker->Distiller) Surface = Beaker->Distiller;
    }
    if (auto* Drawer = Cast<ALabStationActor>(Surface); Drawer && !Held && Drawer->Contents())
        Surface = Drawer->Contents();
    if (auto* Station = Cast<ALabStationActor>(Surface))
    {
        if (Station->StationKind==ELabStationKind::SupplyCabinet && Held && !Held->SlotType.IsEmpty())
        {
            ReturnSupplies(false);
            Status(TEXT("ReturnedStock"));
            return;
        }
        if (Station->Store(Held,PickupTransform) || Station->DockBoat(Held))
        {
            Held->Footprint->SetVisibility(true);
            Held->Body->SetCastShadow(bPickupCastShadow);
            Held->Body->SetCollisionEnabled(PickupCollision);
            Held->ReleaseSlosh(bReducedMotion);
            Held->NotifyPlacementSlosh(0.55f, bReducedMotion);
            Held->Clink();
            TriggerFeelPulse(0.30f, 0.f, -0.48f, -1.6f, 0.9f, 0.14f);
            Held = nullptr;
        }
        else
        {
            if (Station->StationKind==ELabStationKind::Drawer && !Held) DrawerInReach=Station;
            Station->Interact(this);
        }
        return;
    }
    if (auto* Burette=Cast<ALabDirectToolActor>(Surface); Burette &&
        (Burette->Kind==ELabToolKind::TitrationBurette || Burette->Kind==ELabToolKind::GraduatedPipette) &&
        IsValid(Held) && Held->Kind==ELabToolKind::ReagentBottle)
    {
        if (!Held->HasCap() || !Held->CapClear()) { Status(TEXT("Uncap")); return; }
        auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
        if (!Lab->ProtectedAction() || Lab->Available(Held->Chemical)==0) {Status(TEXT("Insufficient")); return;}
        // Select the titrant feed. Charge inventory only on actual drops.
        Burette->StopUse();
        Burette->Chemical=Held->Chemical;
        Burette->StockTint=Held->StockTint;
        Burette->FilterSource.Reset();
        Burette->SampleLabel=Held->DisplayLabel;
        Burette->Clink();
        TriggerFeelPulse(0.24f, 0.f, -0.22f, -1.0f, 0.7f, 0.12f);
        Status(TEXT("LoadBurette"));
        return;
    }
    if (IsValid(Held))
    {
        const bool SafeToDrop=Held->CanFreeDrop();
        const bool DropRequested=Modified && !bPickupPhysics && SafeToDrop && Hit.bBlockingHit;
        const float Height=DropRequested ?
            FMath::Clamp(float(Held->Body->Bounds.GetBox().Min.Z-Hit.ImpactPoint.Z),0.f,FLabGravityDrop::MaxHeight) : 0.f;
        FTransform Placement;
        const bool bPlaced=ResolveLabSupport(GetWorld(),Held->Body,PickupTransform,Hit,Height,Placement);
        const bool bDocked = !bPlaced && PickupScale.IsValid() && PickupScale->DockBoat(Held);
        if (!bPlaced && !bDocked)
        {
            GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->UiSound(ELabUiSound::Error);
            TriggerFeelPulse(0.f, 0.f, 0.28f, 1.2f, -1.0f, 0.10f);
            Status(TEXT("Unavailable"));
            return;
        }
        Held->FilterSource.Reset();
        if (bPlaced)
        {
            if (PracticeStep==4 && Held==PracticeBottle.Get()) bPlacedPracticeBottle=true;
            Held->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            Held->SetActorTransform(Placement,false,nullptr,ETeleportType::TeleportPhysics);
        }
        Held->Footprint->SetVisibility(true);
        Held->Body->SetCastShadow(bPickupCastShadow);
        Held->Body->SetCollisionEnabled(PickupCollision);
        Held->Body->SetSimulatePhysics(bPickupPhysics);
        Held->ReleaseSlosh(bReducedMotion);
        if (bPlaced && Height>0.f)
            Held->BeginDrop(Height,bReducedMotion);
        else
        {
            Held->Clink();
            Held->NotifyPlacementSlosh(0.75f, bReducedMotion);
            TriggerFeelPulse(0.32f, 0.f, -0.55f, -1.8f, 1.1f, 0.14f);
        }
        Held = nullptr;
    }
    else PickUpTool(Surface);
}

bool ALabChemistCharacter::CanPlaceHeld() const
{
    if (!Held || Held->Kind==ELabToolKind::TitrationBurette) return false;
    FHitResult Hit;
    const auto* Surface=Trace(&Hit);
    if (!Surface || Cast<ALabVesselActor>(Surface) || Cast<ALabDirectToolActor>(Surface) ||
        Cast<ALabStationActor>(Surface) || Cast<ALabGasCollectorActor>(Surface)) return false;
    FTransform Placement;
    return ResolveLabSupport(GetWorld(),Held->Body,PickupTransform,Hit,0.f,Placement);
}

ALabDirectToolActor* ALabChemistCharacter::StageSupply(const FString& Key)
{
    auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const FString Label=Lab->SupplyLabel(Key);
    if (Label.IsEmpty() || Lab->Available(Key)==0) return nullptr;
    ALabDirectToolActor* Slot=nullptr;
    for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
    {
        if (It->SlotType.IsEmpty() || !It->CabinetLabels.Contains(Key)) continue;
        if (It->Chemical==Key) return *It;
        if (It->Chemical.IsEmpty() && !It->GetAttachParentActor() &&
            (!Slot || It->GetActorLocation().Y<Slot->GetActorLocation().Y)) Slot=*It;
    }
    return Slot && Slot->Restock(Key,Label) ? Slot : nullptr;
}

bool ALabChemistCharacter::FetchSupply(const FString& Key)
{
    if (CarryingBeaker()) return false;
    auto* Slot=StageSupply(Key);
    if (Slot && Held==Slot) return true;
    const bool Swap=Held && !Held->SlotType.IsEmpty();
    if (!Slot && Swap && Held->CabinetLabels.Contains(Key))
    {
        auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
        if (Lab->Available(Key)==0 || Lab->SupplyLabel(Key).IsEmpty()) return false;
        ReturnSupplies(false);
        Slot=StageSupply(Key);
    }
    if (!Slot) return false;
    if (Swap && Held) ReturnSupplies(false);
    // Recalling an item from a closed drawer must restore its collisions and cap.
    if (Slot->GetAttachParentActor() || Held)
    {
        Slot->ResetTool();
        Slot=StageSupply(Key);
        if (!Slot) return false;
    }
    // A player can return the practice bottle and then check it out again
    // from a different slot. Follow the chemical, never the old slot index.
    if (Key==TEXT("water") && PracticeStep>=0 && PracticeStep<=4)
        PracticeBottle=Slot;
    if (Held) return true; // Hands occupied with an instrument. Use the tray.
    PickUpTool(Slot);
    return Held==Slot;
}

void ALabChemistCharacter::ReturnSupplies(bool bAll)
{
    if (PracticeStep>=0 && PracticeStep<=4 && PracticeBottle.IsValid() &&
        (bAll || Held==PracticeBottle.Get()))
    {
        PracticeBottle.Reset();
        bPracticeLabelAimed=false;
        LabelHold=0.f;
        if (PracticeStep<3) PracticeStep=0;
    }
    if (Held && !Held->SlotType.IsEmpty())
    {
        Dose(false);
        if (auto* PC=Cast<APlayerController>(GetController())) PC->HiddenActors.Remove(Held.Get());
        Held->ResetTool();
        Held=nullptr;
        PourAlpha=0.f;
    }
    if (bAll)
        for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
            if (!It->SlotType.IsEmpty() && !It->Chemical.IsEmpty()) It->ResetTool();
}

void ALabChemistCharacter::PickUpTool(AActor* Surface)
{
    if (Held || !Surface || Surface->IsHidden()) return;
    PickupScale = ALabStationActor::ScaleAt(Surface);
    if (PickupScale.IsValid() && PickupScale->IsLocked()) { Status(TEXT("EquipmentLocked")); return; }
    Held = Cast<ALabDirectToolActor>(Surface);
    if (!Held) return;
    auto* Lab = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    if (Lab->Mode!=ELabMode::ChaosSandbox &&
        ((Held->Kind==ELabToolKind::Colorimeter && !Lab->Profile.bColorimeter) ||
         (Held->Kind==ELabToolKind::TransferPipette && !Lab->Profile.bTransferPipette)))
    {
        Held = nullptr;
        Status(TEXT("EquipmentLocked"));
        return;
    }
    const bool OnStand=Held->Kind==ELabToolKind::TitrationBurette;
    const FName Socket(TEXT("tool_grip_r"));
    if (!Held->Body->GetStaticMesh() || (!OnStand && (!Held->IsHandheldTool() || !Arms->DoesSocketExist(Socket))))
    {
        Held=nullptr;
        Status(TEXT("Unavailable"));
        return;
    }
    PickupTransform = Held->GetActorTransform();
    PickupCollision = Held->Body->GetCollisionEnabled();
    if (OnStand)
    {
        Held->Clink();
        Held->Reading = -1;
        TriggerEquipFeel(Held);
        Held->SetOwner(this);
        Held->Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BuretteTarget.Reset();
        PourAlpha=0;
        return;
    }
    bPickupPhysics = Held->Body->IsSimulatingPhysics();
    bPickupCastShadow = Held->Body->CastShadow;
    Held->Body->SetSimulatePhysics(false);
    if (!Held->AttachToComponent(Arms,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Socket))
    {
        Held->SetActorTransform(PickupTransform,false,nullptr,ETeleportType::TeleportPhysics);
        Held->Body->SetSimulatePhysics(bPickupPhysics);
        Held=nullptr;
        Status(TEXT("Unavailable"));
        return;
    }
    Held->Clink();
    Held->Reading = -1;
    Held->UsePulse = 0.f;
    TriggerEquipFeel(Held);
    Held->NotifyPlacementSlosh(0.45f, bReducedMotion);
    Held->Body->SetCastShadow(false);
    Held->Footprint->SetVisibility(false);
    Held->Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PourRotation = FQuat::Identity;
    PourAlpha = 0.f;
    GripRotation = Arms->GetSocketQuaternion(Socket).Inverse() * Camera->GetComponentQuat()
                 * ULabHandIKSolverComponent::ToolGripRotation(Held, bReducedMotion);
    GripPivot = Hands->GripPoint(Held);
    Held->Body->SetRelativeLocationAndRotation(-GripRotation.RotateVector(GripPivot),GripRotation);
}

void ALabChemistCharacter::Uncap()
{
    if (CarryingBeaker()) return;
    if (GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower) return;
    auto* Aim=Trace();
    if (auto* Trap=Cast<ALabGasCollectorActor>(Aim); Trap && !Held)
    {
        Trap->CycleMethod(this);
        return;
    }
    auto* Lamp=Held ? Held.Get() : Cast<ALabDirectToolActor>(Aim);
    if (Lamp && Lamp->Kind==ELabToolKind::AlcoholLamp && Lamp->HasCap())
    {
        Dose(false);
        Lamp->ToggleCap();
        TriggerFeelPulse(0.18f, Lamp->bCapDetached ? -0.18f : 0.18f, 0.22f, 0.8f, Lamp->bCapDetached ? -1.4f : 1.4f, 0.11f);
        if (Lamp->bCapDetached) Status(TEXT("LampLit"));
        else Status(TEXT("LampSnuffed"));
        return;
    }
    // Reuse the configurable secondary tool action on this capless instrument.
    if (IsValid(Held) && Held->Kind==ELabToolKind::Colorimeter)
    {
        auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
        auto* Sample=Cast<ALabVesselActor>(Trace());
        if (Lab->Mode!=ELabMode::ChaosSandbox && !Lab->Profile.bColorimeter)
        {
            Status(TEXT("EquipmentLocked"));
            return;
        }
        if (!Sample || Sample->Visual.LiquidVolumeLitres<=0) { Status(TEXT("NoSample")); return; }
        if (!Lab->ProtectedAction()) return;
        Lab->AnalysisVessel=Sample->VesselId;
        OpenDesk(false);
        return;
    }
    if (!Held)
    {
        AActor* Hit = Trace();
        auto* Stand = Cast<ALabStationActor>(Hit);
        if (auto* Beaker = Cast<ALabVesselActor>(Hit)) Stand = Beaker->FilterStand;
        if (Stand && Stand->StationKind == ELabStationKind::FilterStand)
        {
            if (Stand->ClearFilter()) Status(TEXT("ClearSample"));
            return;
        }
    }
    if (auto* Drawer = Cast<ALabStationActor>(Trace());
        Drawer && (!Held || !Held->HasCap()) && Drawer->StationKind == ELabStationKind::Drawer)
    {
        if (!Held) DrawerInReach=Drawer;
        Drawer->Interact(this);
        return;
    }
    if (!IsValid(Held)) return;
    if (Held->Kind==ELabToolKind::TitrationBurette || Held->Kind==ELabToolKind::GraduatedPipette)
    {
        Dose(false);
        Held->Chemical.Reset();
        Held->SampleLabel.Reset();
        Held->FilterSource.Reset();
        Status(TEXT("ChooseSource"));
    }
    else if (Held->Kind == ELabToolKind::WeighingBoat || Held->Kind == ELabToolKind::PowderSpatula ||
        Held->Kind==ELabToolKind::MetalTongs)
    {
        Dose(false);
        Held->ClearSample();
    }
    else if (Held->HasCap())
    {
        const bool WasOpen=Held->bCapDetached;
        Held->ToggleCap();
        if (WasOpen!=Held->bCapDetached)
        {
            Status(WasOpen ? TEXT("CapClosed") : TEXT("CapOpened"));
            TriggerFeelPulse(-0.22f, WasOpen ? 0.26f : -0.26f, 0.24f, 0.85f, WasOpen ? 2.2f : -2.2f, 0.14f);
            Held->NotifyPlacementSlosh(0.32f, bReducedMotion);
        }
    }
}

void ALabChemistCharacter::Flow(const FInputActionValue& Value)
{
    const float Scroll = Value.Get<float>();
    if (auto* Trap=Cast<ALabGasCollectorActor>(Trace()))
    {
        if (Scroll!=0 && !GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower)
            Trap->CycleMethod(this);
        return;
    }
    if (!IsValid(Held))
    {
        AActor* Surface = Trace();
        if (auto* Container = Cast<ALabVesselActor>(Surface); Container && Container->Distiller)
            Surface = Container->Distiller;
        if (auto* Station = Cast<ALabStationActor>(Surface))
        {
            if (Station->StationKind == ELabStationKind::Drawer) Station->SlideDrawer(Scroll);
            else Station->AdjustSetpoint(Scroll);
            if (FMath::Abs(Scroll) > 1.e-3f)
                TriggerFeelPulse(0.f, 0.f, Scroll > 0 ? 0.14f : -0.14f, Scroll > 0 ? 0.45f : -0.45f, 0.f, 0.075f);
        }
        return;
    }
    if (Held->Kind == ELabToolKind::PowderSpatula)
    {
        if (!Held->Grams)
        {
            const float Prev = Held->Flow;
            Held->Flow = FMath::Clamp(FMath::RoundToFloat(Held->Flow*20.f+Scroll)*.05f,.05f,2.f);
            if (!FMath::IsNearlyEqual(Prev, Held->Flow))
                TriggerFeelPulse(0.f, 0.f, Scroll > 0 ? 0.15f : -0.15f, Scroll > 0 ? 0.5f : -0.5f, 0.f, 0.075f);
        }
        return;
    }
    if (Held->IsJar())
    {
        const bool bFine = Held->Kind == ELabToolKind::PowderJar && bInspect && ALabStationActor::ScaleAt(Trace());
        const double Step = bFine ? .001 : .05;
        const double Prev = Held->Grams;
        Held->Grams = FMath::Clamp(FMath::RoundToDouble(Held->Grams / Step + Scroll) * Step,Step,5.);
        if (!FMath::IsNearlyEqual(Prev, Held->Grams))
            TriggerFeelPulse(0.f, 0.f, Scroll > 0 ? 0.15f : -0.15f, Scroll > 0 ? 0.5f : -0.5f, 0.f, 0.075f);
    }
    else if (Held->Kind != ELabToolKind::TransferPipette)
    {
        const float Prev = Held->Flow;
        Held->Flow = FMath::Clamp(Held->Flow + Scroll*0.25f,0.05f,50.f);
        if (!FMath::IsNearlyEqual(Prev, Held->Flow))
            TriggerFeelPulse(0.f, 0.f, Scroll > 0 ? 0.15f : -0.15f, Scroll > 0 ? 0.5f : -0.5f, 0.f, 0.075f);
    }
}

void ALabChemistCharacter::Dose(bool Active)
{
    if (Active && (CarryingBeaker() || JarTarget.IsValid())) return;
    if (!Active)
    {
        // Releasing a single click finishes its scoop. Dropping, pausing and resetting cancel it.
        SpoonTarget.Reset();
        JarTarget.Reset();
        if (IsValid(Held)) Held->StopUse();
    }
    if (Active && GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower) return;
    bDosing = Active;
    HeldTime = 0;
    if (!Active) return;
    AActor* Target = Trace();
    if (IsValid(Held))
    {
        if (Held->Kind==ELabToolKind::MetalTongs && !Held->Grams)
        {
            Held->Scoop(Cast<ALabDirectToolActor>(Target),this);
            bDosing=false;
            return;
        }
        if (Held->Kind==ELabToolKind::TestTubeClamp && !Held->ClampedTube.IsValid())
        {
            if (Held->ClampTube(Cast<ALabVesselActor>(Target))) Status(TEXT("TubeClamped"));
            bDosing=false;
            return;
        }
        if (Held->Kind==ELabToolKind::PowderSpatula)
        {
            if (!SpoonTarget.IsValid())
            {
                auto* Jar=Cast<ALabDirectToolActor>(Target);
                auto* Cup=Cast<ALabVesselActor>(Target);
                if (!CanReachSample(Target))
                {
                    bDosing=false;
                    return;
                }
                if (Held->Grams<=0 && (!Jar || Jar->Kind!=ELabToolKind::PowderJar || !Jar->CapClear()))
                    Status(TEXT("OpenPowderJarNeeded"));
                else if (Held->Grams<=0 || (Cup && !Cup->bBroken && !Cup->MountedStopper.IsValid()))
                {
                    SpoonTarget=Target;
                    SpoonTime=0;
                    bSpoonDelivered=false;
                }
            }
            bDosing=false;
            return;
        }
        if (Held->Kind == ELabToolKind::PowderJar)
            if (auto* Scale = ALabStationActor::ScaleAt(Target))
            {
                Scale->LoadSample(Held,this);
                bDosing = false;
                return;
            }
        if (Held->IsJar())
        {
            auto* Receiver=Cast<ALabVesselActor>(Target);
            if (Receiver && !Receiver->bBroken && !Receiver->MountedStopper.IsValid() && Held->CapClear())
                JarTarget=Receiver;
            else bDosing=false;
            return;
        }
        if (Held->Kind == ELabToolKind::TitrationBurette)
        {
            auto* Receiver=Cast<ALabVesselActor>(Target);
            if (Receiver && BuretteTarget.Get()!=Receiver)
            {
                Held->AlignBurette(Receiver,Camera->GetForwardVector());
                BuretteTarget=Receiver;
            }
            Held->Use(Receiver,0,true);
        }
        else if (Held->Kind == ELabToolKind::WeighingBoat || Held->Kind == ELabToolKind::FilterFunnel ||
                 Held->Kind == ELabToolKind::TransferPipette ||
                 Held->Kind == ELabToolKind::TubeBrush)
        {
            Held->Use(Cast<ALabVesselActor>(Target),0,true);
            bDosing = false;
        }
    }
    else if (auto* Station = Cast<ALabStationActor>(Target))
    {
        Station->ToggleStirring(this);
        bDosing = false;
    }
}

bool ALabChemistCharacter::StartPractice(int32 Lesson)
{
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    if (!Sim->BeginGuidance(Lesson)) return false;
    PracticeVessel.Reset();
    PracticeBottle.Reset();
    PracticeStart=GetActorLocation();
    LabelHold=0.f;
    bWalkedToBench=bPracticeLabelAimed=bPlacedPracticeBottle=false;
    PracticeStep=Lesson<=3 ? 0 : 5;
    if (Lesson<=3 || Lesson==5 || Lesson==9 || Lesson==19)
    {
        const FString Key=Lesson<=3 ? TEXT("water") : Lesson==19 ? TEXT("copper") : TEXT("glucose");
        if (Held && !Held->SlotType.IsEmpty()) ReturnSupplies(false);
        auto* Bottle=StageSupply(Key);
        if (!Bottle)
        {
            Sim->EndGuidance(false);
            PracticeStep=INDEX_NONE;
            Status(TEXT("TrayBusy"));
            return false;
        }
        Bottle->ResetTool();
        Bottle=StageSupply(Key);
        if (!Bottle) { Sim->EndGuidance(false); PracticeStep=INDEX_NONE; return false; }
        PracticeBottle=Bottle;
        // Reuse the normal support test so practising never overlays an item
        // the player has already put on the bench.
        // Blender wraps the print around -Y. The FBX conversion maps this
        // to local +Y, also used by ToolGripRotation for a forward-facing label.
        constexpr double Front=90.;
        FTransform Pose=Bottle->GetActorTransform();
        bool Placed=false;
        for (const double Y : {12.,-45.,54.,-66.,73.})
        {
            const FVector Spot(-29,Y,95);
            Pose.SetRotation(FRotator(0,(FVector(-140,0,95)-Spot).Rotation().Yaw-Front,0).Quaternion());
            FHitResult Hit;
            FTransform Placement;
            if (GetWorld()->LineTraceSingleByChannel(Hit,Spot+FVector(0,0,30),Spot-FVector(0,0,1),ECC_Visibility) &&
                FMath::Abs(Hit.ImpactPoint.Z-95.)<.1 && ResolveLabSupport(GetWorld(),Bottle->Body,Pose,Hit,0,Placement))
            {
                Placed=Bottle->SetActorTransform(Placement,false,nullptr,ETeleportType::TeleportPhysics);
                if (Placed) break;
            }
        }
        if (!Placed && Lesson<=3)
        {
            Sim->EndGuidance(false);
            PracticeStep=INDEX_NONE;
            PracticeBottle.Reset();
            Status(TEXT("ClearWorktop"));
            return false;
        }
        bComposition=false;
    }
    if (Lesson==7 || Lesson==8 || Lesson==11 || Lesson>=16)
    {
        // Guidance owns a snapshot. A clean lab also needs a liquid source
        // for transfers, the first burette drop, and the measuring tools.
        if (auto* Source=NearestVessel(FVector(0,0,95)); Source &&
            Source->Visual.LiquidVolumeLitres<=0 && Source->Visual.SolidVolumeLitres<=0)
            Sim->Dispense(Source->VesselId,TEXT("water"),40.,false);
    }
    return true;
}

FVector ALabChemistCharacter::PracticeLabelPoint() const
{
    const auto* Bottle=PracticeBottle.Get();
    if (!Bottle) return FVector::ZeroVector;
    // GL45 label centre in centimetres. Bounds also include the circular
    // shoulder and can be symmetric to within the mesh import tolerance.
    return Bottle->GetActorLocation()+Bottle->GetActorRightVector()*3.516+FVector(0,0,4.8);
}

void ALabChemistCharacter::OnWaterDispensed(ALabVesselActor* Target)
{
    // Capture the last rendered volume only after ChemSimCore has accepted the transfer.
    if (PracticeStep!=2 || !Target || PracticeVessel.Get()==Target || Held!=PracticeBottle.Get() ||
        !Held || !Held->CapClear()) return;
    PracticeVessel=Target;
    PracticeVolume=Target->Visual.LiquidVolumeLitres;
}

void ALabChemistCharacter::ToggleInspector()
{
    if (GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower) return;
    bComposition=!bComposition;
    if (PracticeStep==3 && bComposition && PracticeVessel.IsValid() && Trace()==PracticeVessel.Get())
        PracticeStep=4;
}

void ALabChemistCharacter::UpdatePractice(ALabVesselActor* Vessel,float Dt)
{
    if (PracticeStep<0) return;
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    if (Sim->GuidedLesson==0)
    {
        auto* Water=PracticeBottle.Get();
        bPracticeLabelAimed=false;
        if (!Water || Water->Chemical!=TEXT("water")) { LabelHold=0; return; }
        const auto Point=PracticeLabelPoint();
        const FVector Delta=Point-Camera->GetComponentLocation();
        const bool Near=FVector::Dist2D(GetActorLocation(),Point)<165.;
        if (Near && FVector::Dist2D(PracticeStart,GetActorLocation())>=18.) bWalkedToBench=true;
        bPracticeLabelAimed=bWalkedToBench && Near && !Held && Trace()==Water &&
            FVector::CrossProduct(Delta,Camera->GetForwardVector()).SizeSquared()<=FMath::Square(2.1) &&
            FVector::DotProduct((Point-Water->GetActorLocation()).GetSafeNormal2D(),-Delta.GetSafeNormal2D())>.6;
        LabelHold=bPracticeLabelAimed && bInspect && Camera->FieldOfView<=53.f ? LabelHold+FMath::Min(.1f,Dt) : 0.f;
        if (LabelHold<.5f) return;
        Sim->ConfirmLesson(0);
        PracticeStep=5;
    }
    if (PracticeStep==5)
    {
        if (Sim->GuidedLesson==INDEX_NONE) PracticeStep=INDEX_NONE;
        else if (Sim->bLessonVerified)
        {
            // A held trigger must never keep pouring or heating in the restored mode.
            Dose(false);
            PracticeStep=INDEX_NONE;
            Sim->EndGuidance(true);
            TriggerFeelEvent(uint8(ELabFeelTier::Small), false);
            Status(TEXT("PracticeDone"));
        }
        return;
    }
    if (PracticeStep<=2)
    {
        if (PracticeStep==2 && PracticeVessel.IsValid() &&
            PracticeVessel->Visual.LiquidVolumeLitres>PracticeVolume+1.e-9)
            PracticeStep=3;
        else if (!Held || Held!=PracticeBottle.Get() || Held->Chemical!=TEXT("water"))
        {
            PracticeStep=0;
            PracticeVessel.Reset();
        }
        else if (!Held->CapClear()) PracticeStep=1;
        else PracticeStep=2;
    }
    else if (PracticeStep==4 && !Held && bPlacedPracticeBottle)
    {
        Dose(false);
        PracticeStep=INDEX_NONE;
        PracticeVessel.Reset();
        Sim->ConfirmLesson(Sim->GuidedLesson);
        Sim->EndGuidance(true);
        TriggerFeelEvent(uint8(ELabFeelTier::Small), false);
        Status(TEXT("PracticeDone"));
    }
}

void ALabChemistCharacter::RestartLab()
{
    ResetFeelState();
    Dose(false);
    Held = nullptr;
    ReturnBeaker();
    GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->ResetCollectors();
    DrawerInReach.Reset();
    BuretteTarget.Reset();
    PickupScale.Reset();
    bInspect = false;
    for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
    {
        It->ActiveIndicatorId = 0;
        It->StopEquipment();
        It->RestoreDropPose();
        if (It->bBroken) It->RestoreGlass();
    }
    for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It) It->ResetTool();
    GetCharacterMovement()->StopMovementImmediately();
    SetActorTransform(RoundStart,false,nullptr,ETeleportType::TeleportPhysics);
    if (GetController()) GetController()->SetControlRotation(RoundStart.Rotator());
    for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It) It->ResetStation();
}

void ALabChemistCharacter::ResetVessel()
{
    if (GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower) return;
    Dose(false);
    auto* Surface = Trace();
    auto* Vessel = Cast<ALabVesselActor>(Surface);
    if (const auto* Station = Cast<ALabStationActor>(Surface); Station && Station->StationKind==ELabStationKind::FilterStand)
        Vessel = Station->Filtrate;
    const bool Broken=Vessel && Vessel->bBroken;
    const bool bOk = Vessel && Vessel->ResetVessel();
    if (bOk) TriggerFeelPulse(-0.18f, 0.f, 0.16f, 0.55f, 0.f, 0.09f);
    if (!bOk || !Broken) Status(bOk ? TEXT("Washed") : TEXT("Unavailable"));
}

void ALabChemistCharacter::CycleIndicator()
{
    if (auto* Vessel = Cast<ALabVesselActor>(Trace()); Vessel && Vessel->Sim && Vessel->Sim->ProtectedAction())
    {
        if (Vessel->SetIndicator((Vessel->ActiveIndicatorId + 1) % 5))
        {
            Vessel->NotifyPourImpact(FLinearColor(0.85f, 0.35f, 0.75f), 0.25f, false);
            TriggerFeelPulse(0.f, 0.f, -0.14f, 0.45f, 0.f, 0.08f);
        }
    }
}

void ALabChemistCharacter::ToggleHood()
{
    auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    if (Sim->Profile.bNeedsShower) return;
    Sim->bHoodOn = !Sim->bHoodOn;
    Sim->ConfirmLesson(4);
    TriggerFeelEvent(uint8(ELabFeelTier::Small), false);
    Status(Sim->bHoodOn ? TEXT("On") : TEXT("Off"));
}

void ALabChemistCharacter::Status(const FString& Key)
{
    Banner = GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>()->Text(Key);
    BannerTime = 2.f;
}

ALabVesselActor* ALabChemistCharacter::NearestVessel(FVector Origin, bool bForContract) const
{
    ALabVesselActor* Result = nullptr;
    for (TActorIterator<ALabVesselActor> It(GetWorld());It;++It)
        if (It->VesselId != INDEX_NONE && (!bForContract || It->IsContractVessel()) && (!Result ||
            FVector::DistSquared(Origin,It->GetActorLocation()) < FVector::DistSquared(Origin,Result->GetActorLocation())))
            Result = *It;
    return Result;
}
