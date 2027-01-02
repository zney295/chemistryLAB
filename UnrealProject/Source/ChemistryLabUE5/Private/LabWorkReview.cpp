#include "LabChemistCharacter.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "LabDirectToolActor.h"
#include "LabLocalizationSubsystem.h"
#include "LabMenuOverlay.h"
#include "LabScalabilitySubsystem.h"
#include "LabSimSubsystem.h"
#include "LabStationActor.h"
#include "LabVesselActor.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Exercise the normal controller, interaction trace, grip, HUD and camera.
// This path never writes a camera transform or field of view.
void ALabChemistCharacter::WorkReviewFrame()
{
    static const TCHAR* Names[]={
        TEXT("01_HomeHub"),TEXT("02_CleanBench"),TEXT("03_Cabinet"),TEXT("04_CuSO4"),
        TEXT("05_Tray"),TEXT("06_Capped"),TEXT("07_Uncapped"),TEXT("08_Liquid"),
        TEXT("09_RMB"),TEXT("10_Powder"),TEXT("11_Composition"),TEXT("12_Place"),
        TEXT("13_ReducedMotion"),TEXT("14_LookAway"),TEXT("15_OpenDrawer"),TEXT("16_Turn"),
        TEXT("17_MovePractice"),TEXT("18_Label"),TEXT("19_DryCrystals"),TEXT("20_Dissolved"),
        TEXT("21_Alkali"),TEXT("22_OilJar"),TEXT("23_Return"),TEXT("24_Cleared")};
    if (FScreenshotRequest::IsScreenshotRequested()) return;
    if (ReviewShot>=int32(UE_ARRAY_COUNT(Names)))
    {
        UE_LOG(LogTemp,Display,TEXT("LAB_WORK_PASS"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    auto* PC=CastChecked<APlayerController>(GetController());
    auto* Cup=NearestVessel(FVector(0,0,95));
    const auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("LAB_WORK_FAIL shot=%d %s focus=%s held=%s fov=%.2f"),
            ReviewShot+1,Why,*GetNameSafe(Focus.Get()),*GetNameSafe(Held.Get()),Camera->FieldOfView);
        FPlatformMisc::RequestExit(false);
    };
    if (!Cup || bReviewActive) { Fail(TEXT("Gameplay camera unavailable")); return; }
    const auto Face=[&](FVector From,FVector At)
    {
        // PlayerStart is above the floor. Keep the capsule at its settled elevation.
        From.Z=GetActorLocation().Z;
        SetActorLocation(From,false,nullptr,ETeleportType::TeleportPhysics);
        PC->SetControlRotation((At-From-FVector(0,0,64)).Rotation());
    };
    const auto Bench=[&](){ Face(FVector(-116,-8,0),Cup->Glass->Bounds.Origin); };
    const double Now=FPlatformTime::Seconds();
    if (!ReviewFrames)
    {
        WorkStart=Now;
        switch (ReviewShot)
        {
        case 0:
            PC->SetIgnoreLookInput(true);
            PC->SetIgnoreMoveInput(true);
            bInLobby=true;
            ToggleMenu();
            break;
        case 1:
            if (!Menu) { Fail(TEXT("Home")); return; }
            { auto OpenMenu=Menu; OpenMenu->Enter(); }
            Face(RoundStart.GetLocation(),Cup->Glass->Bounds.Origin);
            for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
                if (!It->Chemical.IsEmpty() || (!It->SlotType.IsEmpty() && !It->IsHidden()))
                { Fail(TEXT("Loose reagent")); return; }
            break;
        case 2:
            OpenCabinet();
            if (!Menu || Menu->CurrentPage!=ELabPage::Cabinet) { Fail(TEXT("Cabinet")); return; }
            break;
        case 3:
            Menu->CabinetType=3;
            Menu->CabinetQuery=TEXT("CuSO4");
            Menu->Refresh();
            break;
        case 4:
            { auto OpenMenu=Menu; OpenMenu->Enter(); }
            for (const auto* Key : {TEXT("water"),TEXT("copper-sulfate"),TEXT("hydrogen-peroxide"),TEXT("sodium-hydroxide"),
                TEXT("sodium"),TEXT("hydrochloric-acid"),TEXT("potassium-permanganate"),TEXT("nitric-acid")})
                if (!StageSupply(Key)) { Fail(Key); return; }
            Face(FVector(138,55,0),FVector(223,55,106));
            break;
        case 5:
            Bench();
            if (!FetchSupply(TEXT("water"))) { Fail(TEXT("Water")); return; }
            break;
        case 6:
            if (Focus.Get()!=Cup || CanPlaceHeld()) { Fail(TEXT("Invalid drop")); return; }
            Grab();
            if (!Held) { Fail(TEXT("Vessel drop")); return; }
            Uncap();
            break;
        case 7:
            if (!Held || !Held->CapClear()) { Fail(TEXT("Cap")); return; }
            Held->Flow=8.f;
            Dose(true);
            break;
        case 8:
            Dose(false);
            Inspect(true);
            break;
        case 9:
            Inspect(false);
            if (!FetchSupply(TEXT("copper-sulfate")) || !Held->IsJar()) { Fail(TEXT("CuSO4")); return; }
            Held->Grams=.40;
            Uncap();
            break;
        case 10:
            ReturnSupplies(true);
            ToggleInspector();
            break;
        case 11:
            ToggleInspector();
            if (!FetchSupply(TEXT("water"))) { Fail(TEXT("Recheckout")); return; }
            Face(FVector(-124,0,0),FVector(-34,20,95));
            break;
        case 12:
            if (!CanPlaceHeld()) { Fail(TEXT("Empty bench")); return; }
            bReducedMotion=Lab->Profile.bReducedMotion=true;
            Bench();
            Uncap();
            Held->Flow=4.f;
            break;
        case 13:
            Dose(false);
            bReducedMotion=Lab->Profile.bReducedMotion=false;
            Face(FVector(-140,0,0),FVector(0,0,158));
            break;
        case 14:
        {
            ReturnSupplies(true);
            ALabStationActor* Drawer=nullptr;
            for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
                if (It->StationKind==ELabStationKind::Drawer && It->GetActorLocation().Z>50 &&
                    (!Drawer || FVector::DistSquared(It->GetActorLocation(),GetActorLocation())<
                        FVector::DistSquared(Drawer->GetActorLocation(),GetActorLocation()))) Drawer=*It;
            if (!Drawer) { Fail(TEXT("Drawer")); return; }
            Drawer->SlideDrawer(12);
            const FVector Front=Drawer->GetActorForwardVector();
            Face(Drawer->GetActorLocation()+Front*86.,Drawer->GetActorLocation()+Front*20.+FVector(0,0,7));
            break;
        }
        case 15:
            for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
                if (It->StationKind==ELabStationKind::Drawer && It->IsOpen()) It->SlideDrawer(-12);
            break;
        case 16:
            Face(RoundStart.GetLocation(),Cup->Glass->Bounds.Origin);
            if (!StartPractice(0)) { Fail(TEXT("Practice")); return; }
            break;
        case 17:
            Face(RoundStart.GetLocation()+FVector(23,0,0),PracticeLabelPoint());
            Inspect(true);
            break;
        case 18:
            Inspect(false);
            Lab->EndGuidance(false);
            PracticeStep=INDEX_NONE;
            ReturnSupplies(true);
            Bench();
            if (!Cup->ResetVessel() || !FetchSupply(TEXT("copper-sulfate"))) { Fail(TEXT("Dry setup")); return; }
            Held->Grams=2.;
            Uncap();
            ReviewHoldUntil=0;
            break;
        case 19:
            if (!FetchSupply(TEXT("water"))) { Fail(TEXT("Solvent")); return; }
            Held->Flow=8.f;
            Uncap();
            ReviewHoldUntil=0;
            break;
        case 20:
            OpenCabinet();
            if (!Menu) { Fail(TEXT("Reopen cabinet")); return; }
            Menu->CabinetType=5;
            Menu->CabinetQuery.Reset();
            Menu->Refresh();
            break;
        case 21:
            { auto OpenMenu=Menu; OpenMenu->Enter(); }
            if (!FetchSupply(TEXT("sodium")) || Held->Kind!=ELabToolKind::AlkaliJar)
            { Fail(TEXT("Oil jar")); return; }
            break;
        case 22:
            ReturnSupplies(true);
            if (!FetchSupply(TEXT("sodium"))) { Fail(TEXT("Na")); return; }
            Face(FVector(138,55,0),FVector(223,55,100));
            break;
        case 23:
        {
            auto* Tray=Cast<ALabStationActor>(Trace());
            if (!Tray || Tray->StationKind!=ELabStationKind::SupplyCabinet)
            { Fail(TEXT("Return surface")); return; }
            Grab();
            if (Held) { Fail(TEXT("Return stock")); return; }
            for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
                if (!It->SlotType.IsEmpty() && (!It->Chemical.IsEmpty() || !It->IsHidden() || It->GetActorEnableCollision()))
                { Fail(TEXT("Tray not cleared")); return; }
            break;
        }
        default: break;
        }
    }
    ++ReviewFrames;
    if ((ReviewFrames==4 && (ReviewShot==0 || ReviewShot==1 || ReviewShot==4 || ReviewShot==5)) ||
        (ReviewShot==1 && ReviewFrames==24) || (ReviewShot==7 && ReviewFrames==40))
    {
        // Loading the first tray and opening a bottle can request new shader
        // permutations. Let the real materials draw before measuring or saving.
        FAssetCompilingManager::Get().FinishAllCompilation();
        if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
        WorkStart=FPlatformTime::Seconds();
        return;
    }
    const double Seconds=Now-WorkStart;
    if (Seconds>35.) { Fail(TEXT("Timed out")); return; }
    if (ReviewShot==15) PC->SetControlRotation(FRotator(-14.,ReviewFrames*5.,0));
    if (ReviewShot==9 || ReviewShot==12)
    {
        if (!Held) { Fail(TEXT("Lost stock")); return; }
        if (!bDosing && Held->CapClear() && Focus.Get()==Cup && Seconds>.75) Dose(true);
        if (HeldTime<.18f || !Held->StreamLife || !Held->StreamMesh || !Held->StreamMesh->IsVisible()) return;
    }
    else if (ReviewShot==18 || ReviewShot==19)
    {
        if (!Held || !Held->CapClear() || Focus.Get()!=Cup || Seconds<.75) return;
        if (!ReviewHoldUntil)
        {
            Dose(true);
            ReviewHoldUntil=Now+(ReviewShot==18 ? 2. : 5.);
            return;
        }
        if (Now<ReviewHoldUntil) return;
        if (ReviewHoldUntil>0)
        {
            Dose(false);
            ReviewHoldUntil=-Now;
            return;
        }
        if (Now+ReviewHoldUntil<1.) return;
        const bool Dry=ReviewShot==18;
        if ((Cup->Visual.SolidVolumeLitres>0)!=Dry || (Cup->Visual.LiquidVolumeLitres>0)==Dry ||
            Cup->Precipitate->IsVisible()!=Dry)
        { Fail(TEXT("Dry deposit")); return; }
    }
    else if (ReviewShot==17)
    {
        if (ReviewFrames==60)
        {
            const FVector D=PracticeLabelPoint()-Camera->GetComponentLocation();
            UE_LOG(LogTemp,Display,TEXT("LAB_WORK_LABEL move=%.2f near=%.2f miss=%.2f front=%.2f aimed=%d step=%d walked=%d inspect=%d"),
                FVector::Dist2D(PracticeStart,GetActorLocation()),FVector::Dist2D(GetActorLocation(),PracticeLabelPoint()),
                FVector::CrossProduct(D,Camera->GetForwardVector()).Size(),
                PracticeBottle.IsValid() ? FVector::DotProduct((PracticeLabelPoint()-PracticeBottle->GetActorLocation()).GetSafeNormal2D(),-D.GetSafeNormal2D()) : 0.,
                Focus.Get()==PracticeBottle.Get(),PracticeStep,bWalkedToBench,bInspect);
        }
        if (LabelHold<.28f) return;
    }
    else if (ReviewShot==15)
    {
        if (ReviewFrames<18) return;
    }
    else if (ReviewFrames<30 || Seconds<(ReviewShot<=1 ? 5. : ReviewShot==7 ? 5.5 : 1.25)) return;
    // A first focus outline can queue shaders after the level has loaded.
    // Wait for those jobs as well, leaving editor diagnostics visible.
    if (ReviewShot<=1 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return;
    float Expected=0;
    if (ReviewShot==5 || ReviewShot==6 || ReviewShot==7 || ReviewShot==9 ||
        ReviewShot==10 || ReviewShot==12 || ReviewShot==18 || ReviewShot==19 || ReviewShot==21) Expected=62;
    if (ReviewShot==8 || ReviewShot==17) Expected=50;
    if (ReviewShot==11 || ReviewShot==13 || ReviewShot>=22) Expected=Lab->Profile.FieldOfView;
    if (Expected && !FMath::IsNearlyEqual(Expected,Camera->FieldOfView,.45f))
    {
        Fail(TEXT("Unexpected FOV"));
        return;
    }
    if (ReviewShot==7 && (!Held || !Held->StreamLife)) { Fail(TEXT("Jet")); return; }
    if (ReviewShot==12 && (ZoomAdvance>0 || !Sway.IsNearlyZero())) { Fail(TEXT("Reduced motion")); return; }
    if (ReviewShot==14)
    {
        bool Open=false;
        for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
            if (It->StationKind==ELabStationKind::Drawer && It->IsOpen()) Open=true;
        if (!Open) { Fail(TEXT("Closed drawer")); return; }
    }
    FString Folder;
    if (!FParse::Value(FCommandLine::Get(),TEXT("ReviewFolder="),Folder) ||
        Folder!=FPaths::MakeValidFileName(Folder) || !Folder.StartsWith(TEXT("Cabinet_")))
    { Fail(TEXT("Output folder")); return; }
    const auto File=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../Reports/VisualReview")/
        Folder/(FString(Names[ReviewShot])+TEXT(".png")));
    UE_LOG(LogTemp,Display,TEXT("LAB_WORK %s fov=%.2f advance=%.1f ml=%.3f stream=%d blur=%.2f"),
        Names[ReviewShot], ReviewShot==0 ? PC->PlayerCameraManager->GetFOVAngle() : Camera->FieldOfView,ZoomAdvance,1000.*Cup->Visual.LiquidVolumeLitres,
        Held && Held->StreamLife>0, Camera->PostProcessSettings.MotionBlurAmount);
    FScreenshotRequest::RequestScreenshot(File,true,false);
    ++ReviewShot;
    ReviewFrames=0;
}
#endif
