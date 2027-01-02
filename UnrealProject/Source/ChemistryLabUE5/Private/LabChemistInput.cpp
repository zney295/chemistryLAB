#include "LabChemistCharacter.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "LabMenuOverlay.h"
#include "LabDirectToolActor.h"
#include "LabSimSubsystem.h"
#include "LabLocalizationSubsystem.h"
#include "LabScalabilitySubsystem.h"

void ALabChemistCharacter::BuildInput()
{
    if (MenuAction) return;
    Context = NewObject<UInputMappingContext>(this);
    auto Action = [this](EInputActionValueType Type = EInputActionValueType::Boolean)
    {
        auto* Result = NewObject<UInputAction>(this);
        Result->ValueType = Type;
        return Result;
    };
    MoveAction = Action(EInputActionValueType::Axis2D);
    MoveAction->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
    LookAction = Action(EInputActionValueType::Axis2D);
    FlowAction = Action(EInputActionValueType::Axis1D);
    GrabAction = Action();
    CabinetAction = Action();
    UncapAction = Action();
    DoseAction = Action();
    InspectAction = Action();
    ResetVesselAction = Action();
#if !UE_BUILD_SHIPPING
    CycleTierAction = Action();
#endif
    CycleIndicatorAction = Action();
    ToggleHoodAction = Action();
    MenuAction = Action();
    TutorialAction = Action();
    ZoomAction = Action();
    MapBindings();
}

const TMap<FName,FKey>& ALabChemistCharacter::Defaults()
{
    static const TMap<FName,FKey> Keys = {
        {TEXT("MoveForward"),EKeys::W},{TEXT("MoveBack"),EKeys::S},
        {TEXT("MoveLeft"),EKeys::A},{TEXT("MoveRight"),EKeys::D},
        {TEXT("Grab"),EKeys::E},{TEXT("Uncap"),EKeys::Q},{TEXT("Inspect"),EKeys::V},
        {TEXT("Reset"),EKeys::R},{TEXT("Indicator"),EKeys::I},{TEXT("Hood"),EKeys::F},
        {TEXT("Tutorial"),EKeys::H},{TEXT("SupplyCabinet"),EKeys::C}};
    return Keys;
}

FKey ALabChemistCharacter::Binding(FName Id) const
{
    const auto& Keys = GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->CustomKeybinds;
    if (const auto* Saved = Keys.Find(Id)) return *Saved;
    // Older profiles may already assign a new default to a different action.
    const bool Cabinet=Id==TEXT("SupplyCabinet");
    if ((Id==TEXT("Tutorial") || Cabinet) && Keys.FindKey(Defaults().FindRef(Id)))
    {
        for (const auto& Key : {EKeys::J,EKeys::K,EKeys::B,EKeys::N,EKeys::M,EKeys::O,
                                EKeys::P,EKeys::T,EKeys::U,EKeys::Y,EKeys::G,EKeys::X,EKeys::Z})
            if (!Keys.FindKey(Key) && (!Cabinet || Key!=Binding(TEXT("Tutorial")))) return Key;
    }
    return Defaults().FindRef(Id);
}

void ALabChemistCharacter::MapBindings()
{
    Context->UnmapAll();
    Context->MapKey(MoveAction, Binding(TEXT("MoveRight")));
    Context->MapKey(MoveAction, Binding(TEXT("MoveLeft"))).Modifiers.Add(NewObject<UInputModifierNegate>(Context.Get()));
    Context->MapKey(MoveAction, Binding(TEXT("MoveForward"))).Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Context.Get()));
    auto& Back = Context->MapKey(MoveAction, Binding(TEXT("MoveBack")));
    Back.Modifiers.Add(NewObject<UInputModifierNegate>(Context.Get()));
    Back.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Context.Get()));
    Context->MapKey(CabinetAction,Binding(TEXT("SupplyCabinet")));
    Context->MapKey(GrabAction,Binding(TEXT("Grab")));
    Context->MapKey(UncapAction,Binding(TEXT("Uncap")));
    Context->MapKey(InspectAction,Binding(TEXT("Inspect")));
    Context->MapKey(ResetVesselAction,Binding(TEXT("Reset")));
    Context->MapKey(CycleIndicatorAction,Binding(TEXT("Indicator")));
    Context->MapKey(ToggleHoodAction,Binding(TEXT("Hood")));
    Context->MapKey(TutorialAction,Binding(TEXT("Tutorial")));
    Context->MapKey(MenuAction,EKeys::Escape);
    Context->MapKey(MenuAction,EKeys::Tab);
    Context->MapKey(ZoomAction,EKeys::RightMouseButton);
    Context->MapKey(LookAction,EKeys::Mouse2D);
    Context->MapKey(DoseAction,EKeys::LeftMouseButton);
    Context->MapKey(FlowAction,EKeys::MouseWheelAxis);
#if !UE_BUILD_SHIPPING
    if (!GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->CustomKeybinds.FindKey(EKeys::F1))
        Context->MapKey(CycleTierAction,EKeys::F1);
#endif
}

void ALabChemistCharacter::RestoreBindings()
{
    if (!Context) return;
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    Sim->CustomKeybinds.Reset();
    MapBindings();
    if (auto* PC=Cast<APlayerController>(GetController()))
        if (auto* Sub=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
            Sub->RequestRebuildControlMappings();
    Sim->SaveProfile();
}

bool ALabChemistCharacter::ApplyCustomKeybind(FName ActionId,FKey NewKey)
{
    if (!Context || !Defaults().Contains(ActionId) || !NewKey.IsValid() ||
        NewKey == EKeys::Escape || NewKey == EKeys::Tab || NewKey.IsMouseButton() || NewKey.IsGamepadKey()) return false;
    auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const FKey Old = Binding(ActionId);
    for (const auto& Pair : Defaults())
        if (Pair.Key != ActionId && Binding(Pair.Key)==NewKey)
            Sim->CustomKeybinds.Add(Pair.Key,Old);
    Sim->CustomKeybinds.Add(ActionId,NewKey);
    MapBindings();
    if (auto* PC = Cast<APlayerController>(GetController()))
        if (auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
            Sub->RequestRebuildControlMappings();
    return Sim->SaveProfile();
}

void ALabChemistCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    auto* PC = Cast<APlayerController>(GetController());
    auto* E = Cast<UEnhancedInputComponent>(Input);
    if (!PC || !E) return;
    BuildInput();
    E->BindAction(ResetVesselAction,ETriggerEvent::Started,this,&ALabChemistCharacter::ResetVessel);
    E->BindAction(TutorialAction,ETriggerEvent::Started,this,&ALabChemistCharacter::OpenGuide);
#if !UE_BUILD_SHIPPING
    E->BindAction(CycleTierAction,ETriggerEvent::Started,this,&ALabChemistCharacter::CycleTier);
#endif
    E->BindAction(CycleIndicatorAction,ETriggerEvent::Started,this,&ALabChemistCharacter::CycleIndicator);
    E->BindAction(ToggleHoodAction,ETriggerEvent::Started,this,&ALabChemistCharacter::ToggleHood);
    if (auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
    {
        InputSubsystem=Sub;
        Sub->AddMappingContext(Context,0);
    }
    if (MoveAction) E->BindAction(MoveAction,ETriggerEvent::Triggered,this,&ALabChemistCharacter::Move);
    if (LookAction) E->BindAction(LookAction,ETriggerEvent::Triggered,this,&ALabChemistCharacter::Look);
    E->BindAction(CabinetAction,ETriggerEvent::Started,this,&ALabChemistCharacter::OpenCabinet);
    if (GrabAction) E->BindAction(GrabAction,ETriggerEvent::Started,this,&ALabChemistCharacter::Grab);
    if (UncapAction) E->BindAction(UncapAction,ETriggerEvent::Started,this,&ALabChemistCharacter::Uncap);
    if (DoseAction)
    {
        E->BindAction(DoseAction,ETriggerEvent::Started,this,&ALabChemistCharacter::Dose,true);
        E->BindAction(DoseAction,ETriggerEvent::Completed,this,&ALabChemistCharacter::ReleaseDose);
        E->BindAction(DoseAction,ETriggerEvent::Canceled,this,&ALabChemistCharacter::Dose,false);
    }
    if (FlowAction) E->BindAction(FlowAction,ETriggerEvent::Triggered,this,&ALabChemistCharacter::Flow);
    E->BindAction(MenuAction,ETriggerEvent::Started,this,&ALabChemistCharacter::ToggleMenu);
    E->BindAction(InspectAction,ETriggerEvent::Started,this,&ALabChemistCharacter::ToggleInspector);
    E->BindAction(ZoomAction,ETriggerEvent::Started,this,&ALabChemistCharacter::Inspect,true);
    E->BindAction(ZoomAction,ETriggerEvent::Completed,this,&ALabChemistCharacter::Inspect,false);
}

void ALabChemistCharacter::Move(const FInputActionValue& Value)
{
    if (GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower) return;
    const auto Axis = Value.Get<FVector2D>();
    AddMovementInput(GetActorForwardVector(),Axis.Y);
    AddMovementInput(GetActorRightVector(),Axis.X);
}

void ALabChemistCharacter::OpenGuide()
{
    if (Menu || bInLobby || GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower) return;
    Focus=Trace();
    ToggleMenu();
    if (Menu) Menu->ShowContextLesson();
}

void ALabChemistCharacter::OpenCabinet()
{
    if (Menu || bInLobby || GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->Profile.bNeedsShower) return;
    ToggleMenu();
    if (Menu) Menu->ShowPage(ELabPage::Cabinet);
}

void ALabChemistCharacter::OpenDesk(bool Locker)
{
    ToggleMenu();
    if (!Menu) return;
    if (Locker) Menu->ShowProtection();
    else Menu->ShowPage(ELabPage::Desk);
}

void ALabChemistCharacter::OpenMicroscope()
{
    ToggleMenu();
    if (Menu) Menu->ShowPage(ELabPage::Microscope);
}

#if !UE_BUILD_SHIPPING
void ALabChemistCharacter::CycleTier()
{
    auto* Graphics = GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
    const int32 Next = Graphics->bRestartForRHI && Graphics->ActiveTier == ELabGraphicsTier::Balanced_BakedSSR
        ? 0 : (int32(Graphics->ActiveTier) + 1) % 4;
    Graphics->ApplyTier(ELabGraphicsTier(Next));
    auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    Sim->Profile.GraphicsTier = Next;
    Sim->Profile.ResolutionScale = Graphics->ResolutionPercent;
    Sim->SaveProfile();
    if (Graphics->bRestartForRHI) Status(TEXT("Restart"));
}

#endif

void ALabChemistCharacter::ToggleMenu()
{
    auto* PC = Cast<APlayerController>(GetController());
    auto* View = GetGameInstance()->GetGameViewportClient();
    if (!PC || !View) return;
    if (Menu)
    {
        ResetFeelState();
        Menu->ClosePreview();
        View->RemoveViewportWidgetContent(Menu.ToSharedRef());
        Menu.Reset();
        const bool FromLobby=PC->HiddenActors.Remove(this)>0;
        if (FromLobby && PC->PlayerCameraManager)
        {
            PC->PlayerCameraManager->SetGameCameraCutThisFrame();
            PC->PlayerCameraManager->UpdateCamera(0.f);
        }
        // The first unpaused view can still reference the showcase camera.
        // Reveal the rig only once pawn and camera have ticked together.
        RevealArmsFrame=FromLobby ? GFrameCounter+1 : 0;
        Arms->SetVisibility(!StartupCover && !FromLobby);
        if (Held) PC->HiddenActors.Remove(Held.Get());
        GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->SaveProfile();
        PC->SetPause(false);
        PC->SetShowMouseCursor(false);
        PC->SetInputMode(FInputModeGameOnly());
        PC->FlushPressedKeys();
        return;
    }
    ResetFeelState();
    Dose(false);
    Inspect(false);
    auto* Room=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    ReturnBeaker();
    ClearHighlights();
    if (Room->bSpecialRoom) { Room->LastPassTick=0; Room->SaveProfile(); }
    if (bInLobby)
    {
        LobbyStartedAt = FPlatformTime::Seconds();
        if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        PC->HiddenActors.AddUnique(this);
        if (Held) PC->HiddenActors.AddUnique(Held.Get());
    }
    Menu = SNew(SLabMenuOverlay).User(this);
    View->AddViewportWidgetContent(Menu.ToSharedRef(),50);
    PC->SetPause(true);
    if (bInLobby && PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(0.f);
    PC->SetShowMouseCursor(true);
    PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Menu->InitialFocus()));
}
