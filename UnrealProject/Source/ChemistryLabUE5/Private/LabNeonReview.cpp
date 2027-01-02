#include "LabChemistCharacter.h"
#if WITH_EDITOR
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "LabDirectToolActor.h"
#include "LabLocalizationSubsystem.h"
#include "LabMenuOverlay.h"
#include "LabUiComponents.h"
#include "LabSimSubsystem.h"
#include "LabStationActor.h"
#include "LabVesselActor.h"
#include "UnrealClient.h"
#include "HAL/FileManager.h"
#include "LabArmsAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Misc/Guid.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

// Optional editor-only inspection of live previews, release physics and
// material parameters. The caller supplies a disposable game profile.
void ALabChemistCharacter::PolishFrame()
{
    static constexpr const TCHAR* Shots[]={
        TEXT("01_Home"),TEXT("02_Video"),TEXT("03_VideoDim"),TEXT("04_Access"),TEXT("05_AccessScrolled"),
        TEXT("06_BeakerGrip"),TEXT("07_BeakerFall"),TEXT("08_Impact"),TEXT("09_Reset"),
        TEXT("10_BrushFall"),TEXT("11_BrushRest"),TEXT("12_GasStopper"),TEXT("13_Clear12"),TEXT("14_Amber27"),
        TEXT("15_Bulb"),TEXT("16_Pressed"),TEXT("17_Pendant"),TEXT("18_TransferPressed")
    };
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("LAB_POLISH_FAIL shot=%d %s"),ReviewShot+1,Reason);
        FPlatformMisc::RequestExit(false);
    };
    auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const bool MenuMatrix=FParse::Param(FCommandLine::Get(),TEXT("LabPolishMenus"));
    if (GripAuditFolder.IsEmpty())
    {
        const bool Potato=FParse::Param(FCommandLine::Get(),TEXT("LabPotato"));
        GripAuditFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() /
            TEXT("../Reports/VisualReview") / (Potato ? TEXT("Polish_DX11") : TEXT("Polish_DX12")));
        if (MenuMatrix) GripAuditFolder/=TEXT("Menus");
        if (!IFileManager::Get().MakeDirectory(*GripAuditFolder,true)) { Fail(TEXT("directory")); return; }
    }
    if (FScreenshotRequest::IsScreenshotRequested()) return;
    if (!PendingGripShot.IsEmpty())
    {
        if (IFileManager::Get().FileSize(*PendingGripShot)<=0) return;
        PendingGripShot.Empty();
        ++ReviewShot;
        ReviewFrames=0;
    }
    if (MenuMatrix)
    {
        if (!Menu) { Fail(TEXT("missing menu")); return; }
        static constexpr ELabPage Pages[]={ELabPage::Home,ELabPage::Video,ELabPage::Audio,
            ELabPage::Controls,ELabPage::Access,ELabPage::Cabinet,ELabPage::General,
            ELabPage::Journal,ELabPage::Achievements,ELabPage::Tutorial,ELabPage::Tutorial};
        auto* Loc=GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>();
        TArray<FString> Codes;
        Loc->Languages().GetKeys(Codes);
        Codes.Sort();
        constexpr int32 Count=UE_ARRAY_COUNT(Pages);
        if (ReviewShot>=Count*Codes.Num())
        {
            UE_LOG(LogTemp,Display,TEXT("LAB_POLISH_PASS frames=%d"),ReviewShot);
            FPlatformMisc::RequestExit(false);
            return;
        }
        const int32 Index=ReviewShot%Count;
        const FString& Code=Codes[ReviewShot/Count];
        if (!ReviewFrames)
        {
            Lab->Profile.bReducedMotion=true;
            Loc->Select(Code);
            if (Pages[Index]==ELabPage::Tutorial) Menu->ShowLesson(Index==Count-1 ? 19 : 0);
            else Menu->ShowPage(Pages[Index]);
        }
        if (++ReviewFrames<9) return;
        if (Loc->Language()!=Code || Menu->CurrentPage!=Pages[Index]) { Fail(TEXT("page or language")); return; }
        const FString Name=FString::Printf(TEXT("%s_%d"),*Code,Index);
        int32 Labels=0;
        FString Findings;
        LabShell::MeasureLabText(Menu.ToSharedRef(),Labels,Findings);
        UE_LOG(LogTemp,Display,TEXT("LAB_MENU_LAYOUT %s %d%s"),*Name,Labels,*Findings);
        PendingGripShot=GripAuditFolder/(Name+TEXT(".png"));
        UE_LOG(LogTemp,Display,TEXT("LAB_POLISH_FRAME %s"),*Name);
        FScreenshotRequest::RequestScreenshot(PendingGripShot,true,false);
        return;
    }
    if (ReviewShot>=int32(UE_ARRAY_COUNT(Shots)))
    {
        UE_LOG(LogTemp,Display,TEXT("LAB_POLISH_PASS frames=%d"),ReviewShot);
        FPlatformMisc::RequestExit(false);
        return;
    }
    const bool Start=ReviewFrames++==0;
    if (Menu)
    {
        if (ReviewShot==5)
        {
            Lab->Profile.Brightness=.75f;
            Lab->Profile.HudScale=1.f;
            Lab->Profile.SafeMargin=.05f;
            Lab->Profile.bShowCrosshair=Lab->Profile.bShowKeyHints=true;
            Lab->SetMode(ELabMode::ChaosSandbox);
            auto Open=Menu;
            Open->Enter();
            ReviewFrames=0;
            return;
        }
        if (Start && ReviewShot==1) Menu->ShowPage(ELabPage::Video);
        if (Start && ReviewShot==3) Menu->ShowPage(ELabPage::Access);
        if (Start && (ReviewShot==2 || ReviewShot==4))
        {
            if (ReviewShot==2) Lab->Profile.Brightness=.08f;
            else
            {
                Lab->Profile.HudScale=1.25f;
                Lab->Profile.SafeMargin=.08f;
                Lab->Profile.bShowCrosshair=Lab->Profile.bShowKeyHints=false;
            }
            // On a tall viewport the controls may fit without scrolling.
            // Force a small overflow in this fixture only. Refresh the
            // controls to reflect the profile values before scrolling.
            const float Spare=Menu->PageScroll->GetCachedGeometry().GetLocalSize().Y -
                Menu->Body->GetDesiredSize().Y;
            Menu->Refresh();
            Menu->Body->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(FMath::Max(0.f,Spare+64.f))];
            Menu->PageScroll->ScrollToEnd();
        }
        if (ReviewFrames<22) return;
        if (ReviewShot>0)
        {
            if (!Menu->SettingsPreview) { Fail(TEXT("missing preview")); return; }
            const auto& Bounds=Menu->SettingsPreview->GetCachedGeometry();
            const auto& Panel=Menu->GetCachedGeometry();
            const auto Origin=Panel.AbsoluteToLocal(Bounds.LocalToAbsolute(FVector2D::ZeroVector));
            const auto End=Panel.AbsoluteToLocal(Bounds.LocalToAbsolute(Bounds.GetLocalSize()));
            if (Origin.X<0 || Origin.Y<0 || End.X>Panel.GetLocalSize().X || End.Y>Panel.GetLocalSize().Y ||
                End.X<=Origin.X || End.Y<=Origin.Y) { Fail(TEXT("preview outside menu")); return; }
            // Slate coordinates use the viewport DPI curve (notably at 720p).
            const FIntPoint Pixels=GetWorld()->GetGameViewport()->Viewport->GetSizeXY();
            const double ScaleX=Pixels.X/Panel.GetLocalSize().X;
            const double ScaleY=Pixels.Y/Panel.GetLocalSize().Y;
            UE_LOG(LogTemp,Display,TEXT("LAB_PREVIEW y=%.2f scroll=%.2f x=%.2f w=%.2f h=%.2f"),
                Origin.Y*ScaleY,Menu->PageScroll->GetScrollOffset(),Origin.X*ScaleX,
                (End.X-Origin.X)*ScaleX,(End.Y-Origin.Y)*ScaleY);
        }
    }
    else
    {
        using K=ELabToolKind;
        ALabVesselActor *Cup=nullptr,*Tube=nullptr;
        ALabDirectToolActor *Brush=nullptr,*Stopper=nullptr,*Tip=nullptr,*Transfer=nullptr;
        for (TActorIterator<ALabVesselActor> It(GetWorld());It;++It)
        {
            if (It->RackNumber==1) Tube=*It;
            if (It->IsContractVessel() && !It->Hotplate && !It->bUnderHood && It->Glass->GetStaticMesh() &&
                It->Glass->GetStaticMesh()->GetName().Contains(TEXT("Beaker")) &&
                (!Cup || It->GetActorLocation().Size2D()<Cup->GetActorLocation().Size2D())) Cup=*It;
        }
        for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
        {
            if (It->Kind==K::TubeBrush) Brush=*It;
            if (It->Kind==K::GasStopper) Stopper=*It;
            if (It->Kind==K::GraduatedPipette) Tip=*It;
            if (It->Kind==K::TransferPipette) Transfer=*It;
        }
        if (!Cup || !Tube || !Brush || !Stopper || !Tip || !Transfer)
        { Fail(TEXT("missing actor")); return; }
        Camera->bUsePawnControlRotation=false;
        auto Aim=[&](FVector At,FVector Offset,float Fov){
            Camera->SetWorldLocationAndRotation(At+Offset,(-Offset).Rotation());
            Camera->SetFieldOfView(Fov);
        };
        const FVector Spot(-48,45,95);
        if (ReviewShot==5)
        {
            if (Start)
            {
                Cup->ResetVessel();
                Aim(Cup->Glass->Bounds.Origin,FVector(-44,0,24),65);
                GrabWithModifier(true);
                if (CarriedBeaker.Get()!=Cup) { Fail(TEXT("empty beaker grip")); return; }
            }
            Aim(Spot,FVector(-102,0,93),72);
        }
        else if (ReviewShot==6 || ReviewShot==7)
        {
            Aim(Spot,FVector(-102,0,93),54);
            if (ReviewShot==6 && Start)
            {
                GrabWithModifier(true);
                if (CarryingBeaker()) { Fail(TEXT("glass support")); return; }
            }
            if (ReviewShot==6)
            {
                // Frame the released vessel after tracing the worktop. At full
                // reach it starts above the horizontal field of the bench shot.
                Aim(Cup->Glass->Bounds.Origin,FVector(-52,-10,16),56);
                if (Cup->Glass->Bounds.GetBox().Min.Z<=Spot.Z || !Cup->Glass->IsVisible())
                { Fail(TEXT("beaker not airborne")); return; }
            }
            if (ReviewShot==7)
            {
                Aim(Spot+FVector(0,0,2),FVector(-33,-18,22),50);
                if (ReviewFrames>30 && (!Cup->bMechanicalBreak || !Cup->bBroken || !Cup->Fragments->IsVisible()))
                { Fail(TEXT("mechanical break")); return; }
                if (ReviewFrames<=30) return;
            }
        }
        else if (ReviewShot==8)
        {
            if (Start)
            {
                Aim(Spot+FVector(0,0,1),FVector(0,0,40),60);
                ResetVessel();
                if (Cup->bBroken || Cup->bMechanicalBreak || Cup->Fragments->IsVisible() || !Cup->Glass->IsVisible() ||
                    Cup->IncidentAlarmSeconds>0 || !Tube->CanDropGlass()) { Fail(TEXT("reset or rack tube")); return; }
                const auto Home=Tube->GetActorTransform();
                Lab->Profile.bClassroom=true;
                Tube->BeginGlassDrop(Home,50.f,true);
                Lab->Profile.bClassroom=false;
                if (Tube->bBroken || !Tube->GetActorTransform().Equals(Home)) { Fail(TEXT("classroom")); return; }
                Tube->BeginGlassDrop(Home,4.f,true);
                if (Tube->bBroken) { Fail(TEXT("low speed")); return; }
                Tube->BeginGlassDrop(Home,50.f,true);
                if (!Tube->bMechanicalBreak || !Tube->ResetVessel()) { Fail(TEXT("tube impact")); return; }
                Lab->KickSeconds=0;
                // Trigger only the transient visual and alarm timers on the
                // empty test vessel. The next normal actor tick must separate them.
                Lab->Profile.bReducedMotion=true;
                Cup->BlastTime=.75f;
                Cup->IncidentAlarmSeconds=2.f;
            }
            if (ReviewFrames==3)
            {
                if (Cup->BlastTime>0.f || Cup->IncidentAlarmSeconds<=0.f)
                { Fail(TEXT("reduced burst or lost alarm")); return; }
                Cup->IncidentAlarmSeconds=0.f;
                Lab->Profile.bReducedMotion=false;
                UE_LOG(LogTemp,Display,TEXT("LAB_REDUCED_BURST_PASS"));
            }
            Aim(Cup->Glass->Bounds.Origin,FVector(-48,0,26),55);
        }
        else if (ReviewShot==9 || ReviewShot==10)
        {
            if (Start && ReviewShot==9)
            {
                Aim(Brush->Body->Bounds.Origin,FVector(0,0,45),70);
                GrabWithModifier(false);
                if (Held!=Brush) { Fail(TEXT("brush pickup")); return; }
                Aim(Spot,FVector(-102,0,92),60);
                UpdateGrip(.016f,nullptr);
                GrabWithModifier(true);
                if (Held || Brush->Footprint->IsVisible()) { Fail(TEXT("tool flight")); return; }
            }
            Aim(Spot+FVector(0,0,ReviewShot==9 ? 21. : 2.),FVector(-76,0,46),52);
            if (ReviewShot==10 && ReviewFrames>28 &&
                (FMath::Abs(Brush->Body->Bounds.GetBox().Min.Z-95.)>.06 || !Brush->Footprint->IsVisible()))
            { Fail(TEXT("tool landing")); return; }
        }
        else if (ReviewShot==11)
        {
            Arms->SetVisibility(false);
            Aim(Stopper->Body->Bounds.Origin,FVector(-31,-16,26),52);
        }
        else if (ReviewShot==12 || ReviewShot==13)
        {
            if (Start) ReturnSupplies(true);
            auto* Bottle=StageSupply(ReviewShot==12 ? TEXT("water") : TEXT("hydrogen-peroxide"));
            if (!Bottle || !Bottle->StockMat) { Fail(TEXT("liquid cabinet slot")); return; }
            if (Start)
            {
                Bottle->AttachToComponent(GetRootComponent(),FAttachmentTransformRules::KeepWorldTransform);
                // Keep the UV shield post outside the low-fill inspection shot.
                Bottle->SetActorLocationAndRotation(FVector(-44,10,127),FRotator(0,0,102));
                Bottle->Footprint->SetVisibility(false);
                Bottle->Cap->SetVisibility(false);
            }
            Bottle->StockFillFraction=ReviewShot==12 ? .12f : .27f;
            Bottle->ApplyStockPlane(Bottle->StockLiquid->GetComponentQuat().UnrotateVector(FVector::UpVector));
            Aim(Bottle->StockLiquid->Bounds.Origin,FVector(-28,0,3),42);
        }
        else
        {
            const bool Other=ReviewShot==17;
            auto* Tool=Other ? Transfer : Tip;
            if (!Tool->BulbMat) { Fail(TEXT("elastomer material")); return; }
            if (Start)
            {
                if (ReviewShot==14) ReturnSupplies(true);
                if (Other) Tip->ResetTool();
                Tool->SetActorLocationAndRotation(Cup->MouthPosition()+FVector(0,0,3),FRotator::ZeroRotator);
                Tool->Footprint->SetVisibility(false);
                if (ReviewShot==16)
                {
                    Tool->StartStream(Cup,FLinearColor(.4f,.75f,1.f),false,.25f);
                    Tool->UpdateStream(Cup,.038f,false);
                }
            }
            Tool->UsePulse=ReviewShot==14 ? 0.f : 1.f;
            Tool->UpdateStockSlosh(.016f,false);
            if (ReviewShot==16)
            {
                if (!Tool->StreamMesh || !Tool->StreamMesh->IsVisible()) { Fail(TEXT("pendant drop")); return; }
                Aim(Tool->OutletPosition(false),FVector(-13,0,1),33);
            }
            else Aim(Tool->Body->Bounds.Origin+FVector(0,0,Tool->Body->Bounds.BoxExtent.Z*.82),FVector(-23,0,1),34);
        }
        if (ReviewFrames<((ReviewShot==6 || ReviewShot==9) ? 2 : 30)) return;
    }
    PendingGripShot=GripAuditFolder/(FString(Shots[ReviewShot])+TEXT(".png"));
    UE_LOG(LogTemp,Display,TEXT("LAB_POLISH_FRAME %s"),Shots[ReviewShot]);
    FScreenshotRequest::RequestScreenshot(PendingGripShot,ReviewShot<12,false);
}

// Drive the ordinary trace, HUD and simulation in an isolated -game session.
void ALabChemistCharacter::NeonFrame()
{
    if (FParse::Param(FCommandLine::Get(),TEXT("LabContactAudit"))) { ContactFrame(); return; }
    if (FParse::Param(FCommandLine::Get(),TEXT("LabPolishReview"))) { PolishFrame(); return; }
    auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const double Now=FPlatformTime::Seconds();
    if (Menu)
    {
        if (!ReviewHoldUntil)
        {
            ReviewHoldUntil=Now+3.;
            UE_LOG(LogTemp,Display,TEXT("NEON lobby"));
        }
        if (Now<ReviewHoldUntil) return;
        ReviewHoldUntil=Now+2.;
        if (ReviewShot==0) { ++ReviewShot; Menu->ShowPage(ELabPage::Modes); return; }
        if (ReviewShot==1) { ++ReviewShot; Menu->ShowLesson(0); return; }
        if (ReviewShot==2) { ++ReviewShot; Menu->ShowLesson(19); return; }
        Lab->SetMode(ELabMode::ChaosSandbox);
        auto KeepAlive=Menu;
        UE_LOG(LogTemp,Display,TEXT("NEON entry"));
        KeepAlive->Enter();
        ReviewShot=ReviewFrames=0;
        // Leave the player camera untouched across the transition, before the
        // first automated pickup or camera cut can influence the recorded view.
        ReviewHoldUntil=Now+1.;
        return;
    }
    if (Now<ReviewHoldUntil) return;
    using K=ELabToolKind;
    auto* Cup=NearestVessel(FVector(0,0,95));
    auto* Hood=NearestVessel(FVector(0,-420,95));
    TMap<K,ALabDirectToolActor*> Tools;
    auto* Jar=StageSupply(TEXT("glucose"));
    auto* Water=StageSupply(TEXT("water"));
    if (!Jar || !Water) { UE_LOG(LogTemp,Error,TEXT("NEON missing cabinet stock")); FPlatformMisc::RequestExit(false); return; }
    for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
    {
        Tools.Add(It->Kind,*It);
    }
    Camera->bUsePawnControlRotation=false;
    auto Aim=[&](FVector At,FVector Offset,float Fov=60.f)
    {
        Camera->SetWorldLocationAndRotation(At+Offset,(-Offset).Rotation());
        Camera->SetFieldOfView(Fov);
    };
    auto Select=[&](ALabDirectToolActor* Item)
    {
        Dose(false);
        if (Held)
        {
            auto* Previous=Held.Get();
            Aim(FVector(-48,45,95),FVector(0,0,55));
            Grab();
            if (!Held) Previous->ResetTool();
        }
        if (!Item) return;
        // Review the jet with a connected supply. Both instruments start empty.
        if (Item->Kind==K::GraduatedPipette || Item->Kind==K::TitrationBurette)
        {
            if (auto* Feed=StageSupply(TEXT("water")))
            {
                if (!Feed->bCapDetached) Feed->ToggleCap();
                Item->Chemical=Feed->Chemical;
                Item->StockTint=Feed->StockTint;
            }
        }
        const FVector Point=Item->Kind==K::TitrationBurette ? Item->Stopcock->GetComponentLocation() : Item->Body->Bounds.Origin;
        for (FVector Offset:{FVector(-36,0,24),FVector(0,-45,30),FVector(0,0,36),FVector(0,35,14)})
        {
            Aim(Point,Offset);
            if (Trace()==Item) { Grab(); break; }
        }
        UE_LOG(LogTemp,Display,TEXT("NEON pick %s success=%d"),*Item->DisplayLabel,Held==Item);
    };
    if (!ReviewHoldUntil) ReviewHoldUntil=Now;
    // A GPU screenshot readback can stall for seconds. Advance the input
    // script by at most 100 ms per rendered frame, leaving simulation time alone.
    if (PreviousSampleTime>0.)
        ReviewHoldUntil+=FMath::Max(0.,Now-PreviousSampleTime-.1);
    PreviousSampleTime=Now;
    const double Time=Now-ReviewHoldUntil;
    if (FParse::Param(FCommandLine::Get(),TEXT("LabNeonLocales")))
    {
        auto* Loc=GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>();
        TArray<FString> Languages;
        Loc->Languages().GetKeys(Languages);
        Languages.Sort();
        const int Scene=ReviewFrames/12, Count=Languages.Num();
        if (Scene>=2*Count)
        {
            UE_LOG(LogTemp,Display,TEXT("NEON locales=%d"),Count);
            FPlatformMisc::RequestExit(false);
            return;
        }
        const bool Spoon=Scene<Count;
        const FString& Code=Languages[Scene%Count];
        if (ReviewFrames%12==0)
        {
            Loc->Select(Code);
            if (Scene==0)
            {
                if (!Jar->bCapDetached) Jar->ToggleCap();
                Select(Tools[K::PowderSpatula]);
            }
            if (Scene==Count)
            {
                Select(Tools[K::TitrationBurette]);
                Lab->Dose(Cup->VesselId,TEXT("water"),65.);
                Lab->AddReagent(Cup->VesselId,TEXT("glucose"),1.);
                ToggleInspector();
            }
            if (!Spoon) Status(TEXT("FunnelSpillWarn"));
        }
        if (Spoon) Aim(Jar->Body->Bounds.Origin,FVector(-60,-9,33),67);
        else Aim(Cup->Glass->Bounds.Origin+FVector(0,0,4),FVector(-52,-8,16),52);
        if (++ReviewFrames%12==0)
        {
            const auto Size=GetGameInstance()->GetGameViewportClient()->Viewport->GetSizeXY();
            const FString Path=FPaths::ProjectDir()/TEXT("../Reports/VisualReview/NeonLocales")/
                FString::Printf(TEXT("%dx%d_%s_%s.png"),Size.X,Size.Y,Spoon ? TEXT("spoon") : TEXT("valve"),*Code);
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Path),true,false);
        }
        return;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("LabGripAudit")))
    {
        struct FShot { K Kind; const TCHAR* Name; };
        static constexpr FShot Shots[]={
            {K::GraduatedPipette,TEXT("01_GraduatedPipette")}, {K::TransferPipette,TEXT("02_TransferPipette")},
            {K::Thermometer,TEXT("03_Thermometer")}, {K::DigitalPhProbe,TEXT("04_DigitalPhProbe")},
            {K::GlassRod,TEXT("05_GlassRod")}, {K::TubeBrush,TEXT("06_TubeBrush")},
            {K::PowderSpatula,TEXT("07_PowderSpatula")}, {K::MetalTongs,TEXT("08_MetalTongs")},
            {K::AlcoholLamp,TEXT("09_AlcoholLamp")}, {K::BunsenBurner,TEXT("10_BunsenBurner")},
            {K::FilterFunnel,TEXT("11_FilterFunnel")}, {K::TestTubeClamp,TEXT("12_TestTubeClamp")},
            {K::GasStopper,TEXT("13_GasStopper")}, {K::Colorimeter,TEXT("14_Colorimeter")},
            {K::WeighingBoat,TEXT("15_WeighingBoat")}, {K::ReagentBottle,TEXT("16_ReagentBottle")},
            {K::PowderJar,TEXT("17_PowderJar")}, {K::AlkaliJar,TEXT("18_AlkaliJar")},
            {K::TitrationBurette,TEXT("19_TitrationBurette")}
        };
        const auto Fail=[&](const TCHAR* Reason)
        {
            UE_LOG(LogTemp,Error,TEXT("NEON_GRIP_AUDIT_FAIL shot=%d reason=%s"),ReviewShot+1,Reason);
            FPlatformMisc::RequestExit(false);
        };
        if (!Cup || !Cup->Glass) { Fail(TEXT("missing receiver")); return; }
        if (GripAuditFolder.IsEmpty())
        {
            bGripActions=FParse::Param(FCommandLine::Get(),TEXT("LabGripActions"));
            Lab->Profile.bReducedMotion=bReducedMotion=FParse::Param(FCommandLine::Get(),TEXT("LabGripReduced"));
            const FString RunId=FGuid::NewGuid().ToString(EGuidFormats::Digits);
            GripAuditFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../Reports/VisualReview/GripAudit")/RunId);
            if (!IFileManager::Get().MakeDirectory(*GripAuditFolder,true)) { Fail(TEXT("output directory")); return; }
            UE_LOG(LogTemp,Display,TEXT("NEON_GRIP_RUN id=%s"),*RunId);
            if (bGripActions && !Lab->Dose(Cup->VesselId,TEXT("water"),65.)) { Fail(TEXT("missing sample")); return; }
        }
        // A unique directory and a completed readback prevent stale screenshots passing a failed pickup.
        if (!PendingGripShot.IsEmpty())
        {
            if (bDosing) Dose(false);
            if (Now-GripShotStart>15.) { Fail(TEXT("screenshot timeout")); return; }
            if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*PendingGripShot)<=0) return;
            PendingGripShot.Empty();
            ++ReviewShot;
            ReviewFrames=0;
        }
        const bool ReachAudit=FParse::Param(FCommandLine::Get(),TEXT("LabGripReach"));
        static constexpr const TCHAR* Reaches[]={TEXT("01_Cap"),TEXT("02_Pour"),TEXT("03_Drawer")};
        const int32 Total=ReachAudit ? int32(UE_ARRAY_COUNT(Reaches)) : bGripActions ? 5 : int32(UE_ARRAY_COUNT(Shots));
        if (ReviewShot>=Total)
        {
            Dose(false);
            UE_LOG(LogTemp,Display,TEXT("NEON_GRIP_AUDIT_COMPLETE count=%d"),Total);
            FPlatformMisc::RequestExit(false);
            return;
        }
        auto Capture=[&](const TCHAR* Name){
            PendingGripShot=GripAuditFolder/(FString(Name)+TEXT(".png"));
            UE_LOG(LogTemp,Display,TEXT("NEON_GRIP_READY %s elapsed=%.3f"),Name,Now-GripShotStart);
            FScreenshotRequest::RequestScreenshot(PendingGripShot,false,false);
            GripShotStart=Now;
        };
        if (ReachAudit)
        {
            const bool Start=ReviewFrames++==0;
            if (Start) { GripShotStart=Now; bGripActionStarted=false; }
            const double Elapsed=Now-GripShotStart;
            if (Elapsed>5.) { Fail(TEXT("reach timeout")); return; }
            if (ReviewShot<2)
            {
                if (!ReviewShot && Start) Select(Water);
                Aim(Cup->Glass->Bounds.Origin,FVector(-65,-10,24),76.f);
                if (!Water || Held!=Water) { Fail(TEXT("bottle pickup")); return; }
                if (!bGripActionStarted)
                {
                    if (Elapsed<.75) return;
                    if (!ReviewShot) Uncap();
                    else Dose(true);
                    bGripActionStarted=true;
                    return;
                }
                if (!ReviewShot && (Water->ReachWeight<.98f || Elapsed<1.05)) return;
                // Let the head reach the receiver and the render thread present
                // the new procedural mesh before sampling the full pour pose.
                if (ReviewShot && (Water->StreamTarget.Get()!=Cup || Water->StreamAge<.38f ||
                    Water->TailAge>=0.f || !Water->StreamMesh || !Water->StreamMesh->IsVisible() || PourAlpha<.98f)) return;
            }
            else
            {
                if (Start) Select(nullptr);
                ALabStationActor* Drawer=nullptr;
                for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
                    if (It->StationKind==ELabStationKind::Drawer && It->GetActorLocation().Z>50)
                    { Drawer=*It; break; }
                if (!Drawer) { Fail(TEXT("missing drawer")); return; }
                Aim(Drawer->DrawerHandle(true),Drawer->GetActorForwardVector()*80+FVector(0,0,36));
                if (!bGripActionStarted)
                {
                    if (Elapsed<.75) return;
                    Grab();
                    bGripActionStarted=true;
                    return;
                }
                if (DrawerInReach.Get()!=Drawer || Drawer->HandleContact()<.98f || Elapsed<1.) return;
            }
            Capture(Reaches[ReviewShot]);
            return;
        }
        const FShot& Shot=Shots[ReviewShot];
        auto* Pick=Shot.Kind==K::ReagentBottle ? Water : Shot.Kind==K::PowderJar ? Jar : Tools.FindRef(Shot.Kind);
        if (!Pick || !Pick->Body || !Pick->Body->GetStaticMesh()) { Fail(TEXT("missing tool")); return; }
        if (!ReviewFrames)
        {
            Select(Pick);
            bGripActionStarted=false;
            GripShotStart=Now;
        }
        Aim(Cup->Glass->Bounds.Origin+FVector(0,0,4),FVector(-62,-8,26),bGripActions ? 91.f : 78.f);
        const bool Stand=Shot.Kind==K::TitrationBurette;
        if (Held!=Pick || (Stand ? (Pick->GetOwner()!=this || Pick->GetAttachParentActor()!=nullptr) :
            (!Pick->IsHandheldTool() || Pick->Body->GetAttachParent()!=Arms ||
             Pick->Body->GetAttachSocketName()!=FName(TEXT("tool_grip_r")))))
        {
            Fail(TEXT("pickup or attachment"));
            return;
        }
        ++ReviewFrames;
        if (Now-GripShotStart>8.) { Fail(TEXT("pose timeout")); return; }
        if (!bGripActionStarted && (ReviewFrames<12 || Now-GripShotStart<.55)) return;
        const auto* Pose=Cast<ULabArmsAnimInstance>(Arms->GetAnimInstance());
        if (!Pose || !Pose->Clip || Pose->Transition<.999f || !Arms->IsVisible() || !Pick->Body->IsVisible() ||
            (Stand && (BuretteTarget.Get()!=Cup || PourAlpha<.999f))) return;
        if (bGripActions)
        {
            if (Trace()!=Cup) { Fail(TEXT("blocked receiver")); return; }
            if (!bGripActionStarted)
            {
                Dose(true);
                bGripActionStarted=true;
                GripShotStart=Now;
                return;
            }
            if (Shot.Kind==K::TransferPipette)
            {
                if (Held->FilterSource.Get()!=Cup) { Fail(TEXT("transfer source")); return; }
                if (Now-GripShotStart<.060) return;
            }
            else if (Now-GripShotStart<.36) return;
            if ((Shot.Kind==K::GraduatedPipette && !Held->StreamTarget.IsValid()) ||
                ((Shot.Kind==K::Thermometer || Shot.Kind==K::DigitalPhProbe) && Held->Reading<0.) ||
                (Shot.Kind==K::GlassRod && Cup->ManualStirTime<=0.f))
            {
                Fail(TEXT("use did not start"));
                return;
            }
        }
        Capture(Shot.Name);
        return;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("LabNeonDepthProbe")))
    {
        // Same still pinch, camera and table for both passes. Vary only foreground depth.
        if (!ReviewFrames)
        {
            Lab->Profile.bReducedMotion=bReducedMotion=true;
            Select(Tools[K::GraduatedPipette]);
        }
        if (!Held || ReviewFrames>=16*7)
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        const int Sample=ReviewFrames/7;
        const int Height=36+2*(Sample/2);
        Aim(FVector(-43,-31,95),FVector(-21,0,Height),65);
        Camera->SetFirstPersonScale((Sample%2) ? .65f : 1.f);
        if (ReviewFrames%7==6)
        {
            const FString Path=FPaths::ProjectDir()/TEXT("../Reports/PlaytestVideo_Fix/Depth")/
                FString::Printf(TEXT("%02d_%s.png"),Height,(Sample%2) ? TEXT("fixed") : TEXT("reference"));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Path),true,false);
            UE_LOG(LogTemp,Display,TEXT("NEON depth eye=%d scale=%.2f knuckle=%.2f tip=%.2f"),
                Height,Camera->FirstPersonScale,Arms->GetSocketLocation(TEXT("pinky_01_r")).Z,
                Arms->GetSocketLocation(TEXT("pinky_03_r")).Z);
        }
        ++ReviewFrames;
        return;
    }
    const bool Continuous=FParse::Param(FCommandLine::Get(),TEXT("LabNeonContinuous"));
    auto* Target=Time>=28 && Time<32 ? Hood : Cup;
    const FVector Center=Target->Glass->Bounds.Origin;
    Aim(Center,FVector(-55,-9,28),55);
    if (Time<4)
        Aim(Center,FVector(-34,0,42),65);
    else if (Time<10)
        Aim(Center+FVector(0,0,4),FVector(-52,-8,16),52);
    else if (Time<13)
        Aim(Jar->Body->Bounds.Origin,FVector(-60,-9,33),67);
    else if (Time<25)
        Aim(Center,FVector(-65,-10,24),63);
    else if (Time>=28 && Time<32)
        Aim(Center,FVector(0,65,18));
    else if (Time>=36 && Time<39)
        Aim(Tools[K::AlcoholLamp]->Body->Bounds.Origin+FVector(0,0,5),FVector(-38,-9,13),48);
    else if (Time>=39 && Time<43)
        Aim(Center+FVector(0,12,0),FVector(-48,-20,22),55);
    else if (Time>=60.5)
        Aim(FVector(-43,-31,95),FVector(-21,0,36),65);
    else if (Time>=58)
        Aim(Tools[K::BunsenBurner]->FlameMesh->GetComponentLocation()+FVector(0,0,2),FVector(-35,-9,12),48);
    else if (Time>=54.3)
        Aim(Center,FVector(-65,-10,24),63);
    else if (Time>=52)
        Aim(Jar->Body->Bounds.Origin,FVector(-60,-9,33),67);
    else if (Time>=47)
        Aim(Center,FVector(-65,-10,24),63);
    else if (Time>=43)
    {
        for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
        {
            if (It->StationKind!=ELabStationKind::Drawer || It->GetActorLocation().Z<=50) continue;
            const FVector Normal=It->GetActorForwardVector();
            Aim(It->DrawerHandle(true),Normal*80+FVector(0,0,36));
            break;
        }
    }
    static constexpr double Times[]={0,2,4,5.2,5.34,6.2,6.32,7.2,9,10,11.4,13.6,14.5,16.8,17.6,19,21,22,23,24.5,25,28,28.5,30,32,33,34,36,39,43.8,45.2,47,48,49.4,50.1,51.2,52,52.8,54.3,
        55.5,55.75,56.75,57,58,59.1,60.5,61.8,63.1,64.4,65.7,66.85,67.45,67.72};
    if (ReviewShot<int32(UE_ARRAY_COUNT(Times)) && Time>=Times[ReviewShot])
    {
        const int Step=ReviewShot++;
        const FTransform View=Camera->GetComponentTransform();
        const float Fov=Camera->FieldOfView;
        UE_LOG(LogTemp,Display,TEXT("NEON step=%d time=%.3f target=%s"),Step,Time,*GetNameSafe(Trace()));
        switch (Step)
        {
        case 0: Lab->Dose(Cup->VesselId,TEXT("water"),65.); Select(Tools[K::GraduatedPipette]); break;
        case 1: Lab->Profile.bReducedMotion=bReducedMotion=true; break;
        case 2: Lab->Profile.bReducedMotion=bReducedMotion=Continuous; Select(Tools[K::TitrationBurette]); break;
        case 3: case 5: case 7: case 10: case 11: case 15: case 18: Dose(true); break;
        case 4: case 6: case 8: case 16: case 19:
            Dose(false);
            if (Step==16 && FParse::Param(FCommandLine::Get(),TEXT("LabNeonStills")))
            {
                UE_LOG(LogTemp,Display,TEXT("NEON_STILLS_COMPLETE frames=%d"),ReviewFrames);
                FPlatformMisc::RequestExit(false);
            }
            break;
        case 9: Jar->ToggleCap(); Select(Tools[K::PowderSpatula]); break;
        case 12:
            Lab->AddReagent(Cup->VesselId,TEXT("glucose"),.9);
            ToggleInspector();
            break;
        case 13:
            Lab->Profile.bReducedMotion=bReducedMotion=false;
            ToggleInspector(); Select(Water); Water->Flow=4; break;
        case 14: Uncap(); break;
        case 17: Lab->Profile.bReducedMotion=bReducedMotion=Continuous; Water->Flow=12; break;
        case 20:
            Select(nullptr);
            Lab->bHoodOn=true;
            Cup->ResetVessel();
            Lab->Dose(Cup->VesselId,TEXT("nitric-acid"),10.);
            Lab->AddReagent(Cup->VesselId,TEXT("Cu"),.24);
            break;
        case 21: Cup->ResetVessel(); Lab->bHoodOn=false; break;
        case 22:
            Lab->Dose(Hood->VesselId,TEXT("nitric-acid"),10.);
            Lab->AddReagent(Hood->VesselId,TEXT("Cu"),.24);
            break;
        case 23: ToggleHood(); break;
        case 24: Hood->ResetVessel(); Lab->Dose(Cup->VesselId,TEXT("water"),144.); break;
        case 25: Lab->AddReagent(Cup->VesselId,TEXT("lead-nitrate"),3.312); break;
        case 26: Lab->AddReagent(Cup->VesselId,TEXT("potassium-iodide"),3.320); break;
        case 27: Tools[K::AlcoholLamp]->ToggleCap(); break;
        case 28:
            Cup->ResetVessel();
            Tools[K::GasStopper]->MountOn(Cup);
            Lab->Dose(Cup->VesselId,TEXT("HCl-1M"),12.);
            Lab->AddReagent(Cup->VesselId,TEXT("Zn"),.4);
            break;
        case 29: Grab(); break;
        case 30: Uncap(); break;
        // Original regression order: after the hood, return to the bench
        // at 32 mL/s. Close the cap and check that further input is inert.
        case 31:
            if (auto* Plug=Cup->MountedStopper.Get()) Plug->ResetTool();
            Cup->ResetVessel();
            Select(Water);
            Water->Flow=32.f;
            if (!Water->bCapDetached) Uncap();
            break;
        case 32: Dose(true); break;
        case 33: Dose(false); break;
        case 34: Uncap(); break;
        case 35:
            UE_LOG(LogTemp,Display,TEXT("NEON recap closed=%d ml=%.5f"),
                !Water->bCapDetached,1000.*Cup->Visual.LiquidVolumeLitres);
            Dose(true);
            break;
        case 36:
            Dose(false);
            UE_LOG(LogTemp,Display,TEXT("NEON closed_bottle ml=%.5f"),1000.*Cup->Visual.LiquidVolumeLitres);
            if (Jar->bCapDetached) Jar->ToggleCap();
            Select(Tools[K::PowderSpatula]);
            break;
        case 37: Dose(true); break;
        case 38:
            UE_LOG(LogTemp,Display,TEXT("NEON closed_jar closed=%d empty=%d"),!Jar->bCapDetached,
                Held==Tools[K::PowderSpatula] && Held->Grams==0);
            Select(nullptr);
            Cup->ResetVessel();
            Lab->Dose(Cup->VesselId,TEXT("water"),100.);
            for (const TCHAR* Salt:{TEXT("sodium-chloride"),TEXT("potassium-bromide"),TEXT("lithium-nitrate"),
                TEXT("magnesium-sulfate"),TEXT("zinc-nitrate"),TEXT("copper-sulfate"),TEXT("calcium-chloride"),
                TEXT("nickel-sulfate"),TEXT("ammonium-chloride"),TEXT("glucose")})
                Lab->AddReagent(Cup->VesselId,Salt,.08);
            ToggleInspector();
            break;
        case 39: case 40: case 41: case 42:
        {
            const bool Pressed=Step%2!=0;
            if (Step==39) UE_LOG(LogTemp,Display,TEXT("NEON species=%s"),*Lab->GetCompositionJson(Cup->VesselId));
            CastChecked<APlayerController>(GetController())->InputKey(FInputKeyEventArgs::CreateSimulated(
                Step<=40 ? EKeys::PageDown : EKeys::PageUp,Pressed ? IE_Pressed : IE_Released,Pressed ? 1.f : 0.f));
            break;
        }
        case 43:
            ToggleInspector();
            Cup->ResetVessel();
            Lab->Dose(Cup->VesselId,TEXT("water"),70.);
            Tools[K::BunsenBurner]->Use(Cup,.05f,true);
            break;
        case 44:
        {
            Lab->AddReagent(Cup->VesselId,TEXT("sodium-chloride"),.2);
            Tools[K::BunsenBurner]->Use(Cup,.05f,true);
            FLinearColor Color=FLinearColor::Black;
            float Strength=0;
            const bool Tested=Lab->TestFlame(Cup->VesselId,Color,Strength);
            UE_LOG(LogTemp,Display,TEXT("NEON flame tested=%d rgb=%s strength=%.4f"),Tested,*Color.ToString(),Strength);
            break;
        }
        case 45: Tools[K::BunsenBurner]->StopUse(); Select(Tools[K::PowderSpatula]); break;
        case 46: Select(Water); break;
        case 47: Select(Tools[K::GlassRod]); break;
        case 48: Select(Tools[K::Thermometer]); break;
        case 49: Select(Tools[K::TitrationBurette]); break;
        case 50:
            Select(Tools[K::PowderSpatula]);
            if (!Jar->bCapDetached) Jar->ToggleCap();
            Aim(Jar->Body->Bounds.Origin,FVector(-60,-9,33),67);
            Dose(true);
            UE_LOG(LogTemp,Display,TEXT("NEON scoop_pending=%d"),SpoonTarget.Get()==Jar);
            // Restoring the original camera below takes the jar out of view.
            break;
        case 51:
            UE_LOG(LogTemp,Display,TEXT("NEON scoop_cancelled=%d"),
                !SpoonTarget.IsValid() && Held==Tools[K::PowderSpatula] && Held->Grams==0);
            Select(nullptr);
            for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
            {
                if (It->StationKind!=ELabStationKind::Drawer || It->GetActorLocation().Z<=50) continue;
                Aim(It->DrawerHandle(true),It->GetActorForwardVector()*80+FVector(0,0,36));
                Grab();
                UE_LOG(LogTemp,Display,TEXT("NEON drawer_pending=%d"),DrawerInReach.Get()==*It);
                break;
            }
            break;
        case 52:
            UE_LOG(LogTemp,Display,TEXT("NEON drawer_released=%d"),!DrawerInReach.IsValid());
            UE_LOG(LogTemp,Display,TEXT("NEON_COMPLETE"));
            FPlatformMisc::RequestExit(false);
            break;
        }
        Camera->SetWorldTransform(View);
        Camera->SetFieldOfView(Fov);
    }
    if (ReviewShot<=9 && Held && Held->Kind==K::TitrationBurette)
    {
        const FVector Gap=Held->OutletPosition(false)-Cup->MouthPosition();
        UE_LOG(LogTemp,Display,TEXT("NEON burette delta=%s valve=%.1f ml=%.5f"),*Gap.ToString(),
            Held->ValveAngle,1000.*Cup->Visual.LiquidVolumeLitres);
    }
}

void ALabChemistCharacter::NeonStreamFrame()
{
    if (Held->Kind!=ELabToolKind::ReagentBottle || !bDosing) return;
    const double Degrees=FMath::RadiansToDegrees(PourRotation.GetAngle());
    // A synchronous screenshot can cause the compositor to present older
    // back buffers. The video and GPU readbacks use separate launches.
    if (!FParse::Param(FCommandLine::Get(),TEXT("LabNeonStills")))
    {
        // Recover the inlet centre from opposite vertices on the actual rendered ring.
        const auto* Section=Held->StreamMesh ? Held->StreamMesh->GetProcMeshSection(0) : nullptr;
        const bool Visible=Held->StreamTarget.IsValid() && Held->StreamMesh && Held->StreamMesh->IsVisible() &&
            Section && Section->ProcVertexBuffer.Num()>=13;
        double Gap=-1.;
        if (Visible)
        {
            const auto& V=Section->ProcVertexBuffer;
            const auto Inlet=Held->StreamMesh->GetComponentTransform().TransformPosition((V[0].Position+V[6].Position)*.5);
            Gap=FVector::Distance(Inlet,Held->OutletPosition(bReducedMotion));
        }
        UE_LOG(LogTemp,Display,TEXT("NEON pour step=%d reduced=%d angle=%.4f active=%d gap_cm=%.6f"),
            ReviewShot-1,bReducedMotion,Degrees,Visible,Gap);
    }
    else if (Held->StreamTarget.IsValid() && ReviewFrames<4)
    {
        const FString Path=FPaths::ProjectDir()/TEXT("../Reports/PlaytestVideo_Fix")/
            FString::Printf(TEXT("%s_jet_%02d.png"),FParse::Param(FCommandLine::Get(),TEXT("LabPotato")) ?
                TEXT("dx11") : TEXT("dx12"),++ReviewFrames);
        UE_LOG(LogTemp,Display,TEXT("NEON jet frame=%d tilt=%.1f source=%s"),ReviewFrames,
            Degrees,*Held->OutletPosition(false).ToString());
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Path),true,false);
    }
}
#endif
