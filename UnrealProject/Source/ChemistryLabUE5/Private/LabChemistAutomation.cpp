#include "LabChemistCharacter.h"
#if WITH_EDITOR
#include "LabLiquidOpticalComponent.h"
#include "LabUiComponents.h"
#include "LabHudOverlay.h"
#include "LabNotificationOverlay.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/Paths.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"
#include "RHI.h"
constexpr int32 FirstBenchReviewShot = 16;
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "CollisionShape.h"
#include "LabHUD.h"
#include "LabSimSubsystem.h"
#include "LabStationActor.h"
#include "LabLocalizationSubsystem.h"
#include "LabMenuOverlay.h"
#include "LabAudio.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "LabScalabilitySubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "LabDirectToolActor.h"
#include "LabVesselActor.h"
#include "LabGasCollectorActor.h"
#include "NiagaraComponent.h"
#include "HAL/FileManager.h"
#include "LabHandIKSolverComponent.h"

// Called once, on the locally controlled pawn. No staging path in packaged builds.
bool ALabChemistCharacter::BeginAutomation()
{
    if (FParse::Param(FCommandLine::Get(),TEXT("LabNeonReview")))
    {
        if (FParse::Param(FCommandLine::Get(),TEXT("LabContactAudit")))
        {
            auto* Graphics=GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
            Graphics->ApplyTier(FParse::Param(FCommandLine::Get(),TEXT("LabPotato")) ?
                ELabGraphicsTier::PotatoDX11_iGPU : ELabGraphicsTier::High_Lumen);
            UE_LOG(LogTemp,Display,TEXT("LAB_CONTACT_TIER %d scale=%.1f"),int32(Graphics->ActiveTier),Graphics->ResolutionPercent);
        }
        GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->ProtectReviewProfile();
        GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>()->Select(TEXT("vi"));
        return false;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("LabPhase4Test")))
    {
        const bool Passed=Phase4Test(FParse::Param(FCommandLine::Get(),TEXT("LabPhase4Read")));
        UE_LOG(LogTemp,Display,TEXT("LAB_PHASE4A_%s"),Passed ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExit(false);
        return true;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("LabPhase3Test")))
    {
        const bool Passed=Phase3Test(FParse::Param(FCommandLine::Get(),TEXT("LabPhase3Read")));
        UE_LOG(LogTemp,Display,TEXT("LAB_PHASE3_%s"),Passed ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExit(false);
        return true;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("LabSettingsTest")))
    {
        ToggleMenu();
        const bool Passed=Menu && Menu->TestSettings(FParse::Param(FCommandLine::Get(),TEXT("LabReadSettings")));
        UE_LOG(LogTemp,Display,TEXT("LAB_SETTINGS_%s"),Passed ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExit(false);
        return true;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("LabProgressTest")))
    {
        const bool Passed = GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->ProgressTest()
            && BenchTest() && InstrumentTest();
        UE_LOG(LogTemp,Display,TEXT("LAB_PROGRESS_%s"),Passed ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExit(false);
        return true;
    }
    if (!GIsEditor && FParse::Param(FCommandLine::Get(),TEXT("LabWorkReview")) &&
        FParse::Param(FCommandLine::Get(),TEXT("LabVisualReview")))
    {
        auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
        Lab->ProtectReviewProfile();
        Lab->Profile=FLabProfile{};
        Lab->Mode=ELabMode::ChaosSandbox;
        Lab->SolarHour=10.;
        auto* Graphics=GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
        Graphics->ApplyTier(FParse::Param(FCommandLine::Get(),TEXT("LabPotato")) ?
            ELabGraphicsTier::PotatoDX11_iGPU : ELabGraphicsTier::High_Lumen);
        FString Lang=TEXT("vi");
        FParse::Value(FCommandLine::Get(),TEXT("ReviewLanguage="),Lang);
        GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>()->Select(Lang);
        UE_LOG(LogTemp,Display,TEXT("LAB_WORK_TIER %d scale=%.1f"),int32(Graphics->ActiveTier),Graphics->ResolutionPercent);
        bWorkReview=true;
        return true;
    }
    const bool Realism=FParse::Param(FCommandLine::Get(),TEXT("LabRealismReview"));
    bReviewActive=!GIsEditor && (Realism || FParse::Param(FCommandLine::Get(),TEXT("LabVisualReview")));
    if (bReviewActive)
    {
        auto* Graphics = GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
        if (((FParse::Param(FCommandLine::Get(),TEXT("LabPlayability")) ||
              (Realism && !FParse::Param(FCommandLine::Get(),TEXT("LabBalanced")))) &&
              !FParse::Param(FCommandLine::Get(),TEXT("LabPotato"))) ||
            FParse::Param(FCommandLine::Get(),TEXT("LabHighBenchmark")) ||
            ((FParse::Param(FCommandLine::Get(),TEXT("LabPhaseTwoReview")) ||
              FParse::Param(FCommandLine::Get(),TEXT("LabPhaseThreeReview")) ||
              FParse::Param(FCommandLine::Get(),TEXT("LabPhaseFourReview"))) &&
            !FParse::Param(FCommandLine::Get(),TEXT("LabPotato"))))
            Graphics->ApplyTier(ELabGraphicsTier::High_Lumen);
        UE_LOG(LogTemp, Display, TEXT("LAB_REVIEW tier=%d scale=%.1f"), int32(Graphics->ActiveTier), Graphics->ResolutionPercent);
        if (Realism)
        {
            auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
            Lab->ProtectReviewProfile();
            Lab->Profile=FLabProfile{};
            Lab->Mode=ELabMode::ChaosSandbox;
            GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>()->Select(TEXT("vi"));
            return false;
        }
        FString Lang = TEXT("vi");
        FParse::Value(FCommandLine::Get(),TEXT("ReviewLanguage="),Lang);
        GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>()->Select(Lang);
        if (FParse::Param(FCommandLine::Get(),TEXT("LabBenchReview"))) ReviewShot = FirstBenchReviewShot;
        if (FParse::Param(FCommandLine::Get(),TEXT("LabGuideReview"))) ReviewShot = 42;
        if (FParse::Param(FCommandLine::Get(),TEXT("LabPhaseFourReview"))) ReviewShot = 96;
    }
    return false;
}

namespace
{
TSharedPtr<SWidget> FindPhase3Widget(const TSharedRef<SWidget>& Node,FName Type,const FString& Caption=FString())
{
    if (Node->GetType()==Type && (Caption.IsEmpty() || (Type==TEXT("STextBlock") &&
        StaticCastSharedRef<STextBlock>(Node)->GetText().ToString()==Caption))) return Node;
    if (FChildren* Children=Node->GetChildren())
        for (int32 I=0;I<Children->Num();++I)
            if (auto Found=FindPhase3Widget(Children->GetChildAt(I),Type,Caption)) return Found;
    return nullptr;
}

bool TypeInSearch(const TSharedRef<SLabMenuOverlay>& Page,const FString& Query)
{
    auto Field=StaticCastSharedPtr<SEditableTextBox>(FindPhase3Widget(Page,TEXT("SEditableTextBox")));
    if (!Field) return false;
    Field->SetText(FText::FromString(Query));
    return Field->GetText().ToString()==Query;
}
}

bool ALabChemistCharacter::Phase3Test(bool Restart)
{
#define P3_VERIFY(expr) if (!(expr)) { UE_LOG(LogTemp,Error,TEXT("Phase3 check failed at %d: %s"),__LINE__,TEXT(#expr)); return false; }
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    auto* Loc=GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>();
    auto* PC=Cast<APlayerController>(GetController());
    const auto& P=Sim->Profile;
    const FString Job=TEXT("golden-rain"), Salt=TEXT("calcium-chloride");
    const FString Path=Sim->Phase3TestProfile();
    P3_VERIFY(PC && !Path.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("LabPhase3Test")));
    if (Restart)
    {
        P3_VERIFY(P.bAnalyticalScale && Sim->Available(Salt)==10 && Sim->Worn==Sim->FullKit);
        P3_VERIFY(P.Favorites.Num()==1 && P.Observations.FindRef(P.Favorites[0]).Count==1);
        P3_VERIFY(P.CompletedContracts.Contains(Job) && P.Achievements.Contains(Job) && P.BestScores.FindRef(Job)==100);
        const int32 Credits=P.Credits;
        P3_VERIFY(P.Jobs==1 && !Sim->HasPendingContract() && !Sim->Submit(Sim->ContractVessel,FString()));
        P3_VERIFY(Sim->Notices.IsEmpty() && P.Credits==Credits && Binding(TEXT("Grab"))==EKeys::F);
        P3_VERIFY(P.FinishedLessons==(1<<20)-1 && Sim->Mode==ELabMode::Synthesis && Sim->SaveProfile());
        UE_LOG(LogTemp,Display,TEXT("LAB_P3_RESTART_PASS"));
        return true;
    }

    // Version 5 saves made before the cabinet change also lack stockRevision.
    // Reload every migrated profile to catch a second mL-to-g conversion.
    for (int32 Version=1;Version<=5;++Version)
    {
        const FString Source=FPaths::ChangeExtension(Path,FString::Printf(TEXT("v%d"),Version));
        const FString Result=FPaths::ChangeExtension(Path,FString::Printf(TEXT("migrated%d"),Version));
        P3_VERIFY(IFileManager::Get().Copy(*Path,*Source)==COPY_OK && Sim->LoadProfile());
        P3_VERIFY(P.SchemaVersion==5 && P.Credits==860 && P.bHotplate && P.Achievements.Contains(TEXT("Mirror")));
        P3_VERIFY(P.Journal.Num()==1 && P.Observations.IsEmpty() && Binding(TEXT("Reset"))==EKeys::T);
        P3_VERIFY(P.StockRevision==1 && Sim->SaveProfile() && Sim->LoadProfile());
        P3_VERIFY(P.Stock.FindRef(TEXT("sodium-hydroxide"))==2. && P.Stock.FindRef(TEXT("redox-kit"))==1.25);
        P3_VERIFY(P.Stock.FindRef(TEXT("complex-kit"))==3.75 && P.Stock.FindRef(TEXT("organic-solids"))==2.5);
        P3_VERIFY(Sim->SaveProfile() && IFileManager::Get().Copy(*Result,*Path)==COPY_OK);
    }
    UE_LOG(LogTemp,Display,TEXT("LAB_P3_LEGACY_PASS"));

    // An unreadable future schema activates the same write protection as a damaged save.
    P3_VERIFY(FFileHelper::SaveStringToFile(TEXT("{\"credits\":1,\"mode\":\"Synthesis\",\"schemaVersion\":999}"),*Path));
    P3_VERIFY(!Sim->LoadProfile() && !Sim->BuySupply(Salt) && !Sim->BuyEquipment(ELabEquipment::AnalyticalScale));
    P3_VERIFY(P.Credits==860 && Sim->Available(Salt)==0 && !P.bAnalyticalScale && Sim->Notices.IsEmpty());
    P3_VERIFY(IFileManager::Get().Copy(*Path,*FPaths::ChangeExtension(Path,TEXT("migrated2")))==COPY_OK);
    P3_VERIFY(Sim->LoadProfile() && !Sim->bSaveFailed);
    {
        const auto Saved=P;
        const int32 First=ULabSimSubsystem::Today()-8;
        int32 Total=P.Credits;
        P3_VERIFY(!Sim->StartSpecial() && !Sim->BuyAccess(true));
        for (int32 N=1;N<=7;++N)
        {
            Total+=Sim->Reward(N);
            P3_VERIFY(Sim->ClaimDay(First+N) && P.Credits==Total && P.CheckinStreak==N);
            P3_VERIFY(!Sim->ClaimDay(First+N) && !Sim->ClaimDay(First) && P.Credits==Total);
            P3_VERIFY(P.SpecialTickets==int32(N>=3)+int32(N==7));
        }
        P3_VERIFY(Sim->Available(TEXT("potassium-iodide"))>=30 && Sim->LoadProfile() && P.SpecialTickets==2);
        P3_VERIFY(Sim->ClaimDay(First+8) && P.CheckinStreak==1);
        Total=P.Credits;
        const int32 Sample=Sim->CreateVessel(250);
        FLabVisual Before,After;
        P3_VERIFY(Sim->Dose(Sample,TEXT("water"),55) && Sim->Step(Sample,.02,Before));
        P3_VERIFY(Sim->StartSpecial() && P.SpecialTickets==1 && Sim->Available(TEXT("calcite"))<0);
        P3_VERIFY(!Sim->StartSpecial() && !Sim->BuyAccess(false) && !Sim->BuySupply(TEXT("calcite")));
        P3_VERIFY(!Sim->ConsumePass(17.5) && P.TimedPassSecondsRemaining==1782.5);
        P3_VERIFY(Sim->Dose(Sample,TEXT("water"),30));
        Sim->StopSpecial();
        P3_VERIFY(Sim->Step(Sample,.02,After) && FMath::IsNearlyEqual(Before.LiquidVolumeLitres,After.LiquidVolumeLitres));
        Sim->ReleaseVessel(Sample);
        P3_VERIFY(P.Credits==Total && Sim->LoadProfile() && P.Health==Saved.Health && P.TimedPassSecondsRemaining==1782.5);
        P3_VERIFY(!Sim->ConsumePass(20) && P.TimedPassSecondsRemaining==1782.5);
        P3_VERIFY(Sim->StartSpecial() && P.SpecialTickets==1 && Sim->ConsumePass(1783) && P.TimedPassSecondsRemaining==0);
        Sim->StopSpecial();
        Sim->SetStoreEntitlement(true);
        P3_VERIFY(Sim->StartSpecial() && P.SpecialTickets==1 && !Sim->ConsumePass(1900));
        Sim->StopSpecial();
        Sim->SetStoreEntitlement(false);
        P3_VERIFY(Sim->BuyAccess(true) && P.Credits==Total-900 && !Sim->BuyAccess(true) && !Sim->BuyAccess(false));
        P3_VERIFY(Sim->LoadProfile() && P.bSpecialLabPermanent && P.Credits==Total-900);
        Sim->Profile=Saved;
        P3_VERIFY(Sim->SaveProfile() && Sim->LoadProfile());
        UE_LOG(LogTemp,Display,TEXT("LAB_P5_ENTITLEMENTS_PASS"));
    }
    Loc->Select(P.Language);
    ToggleMenu();
    P3_VERIFY(Menu && GetWorld()->IsPaused());
    Menu->ShowCategory(3);
    P3_VERIFY(Menu->CardCount()==34 && Menu->ProductCount(0)==9 && Menu->ProductCount(1)==7 && Menu->ProductCount(2)==5);
    P3_VERIFY(LabShell::SearchKey(TEXT("CuSO4"))==LabShell::SearchKey(TEXT("CuSO₄")));
    P3_VERIFY(TypeInSearch(Menu.ToSharedRef(),TEXT("CuSO4")) && Menu->Results.IsEmpty());
    P3_VERIFY(TypeInSearch(Menu.ToSharedRef(),TEXT("CaCl2")) && Menu->Results.Num()==1);
    P3_VERIFY(Menu->Products[Menu->Results[0]].Key==Salt && Menu->TestClickCard(0));
    Menu->Packs=2;
    Menu->ShowDetail();
    Menu->InspectProduct(1);
    Menu->InspectProduct(-1);
    P3_VERIFY(Menu->Packs==2 && Menu->Product==0);
    P3_VERIFY(Menu->TestClickPurchase() && P.Credits==820 && Sim->Available(Salt)==10);
    P3_VERIFY(Menu->TestClickPurchase() && P.Credits==820 && Sim->Available(Salt)==10);
    P3_VERIFY(Menu->ShopQuery==TEXT("CaCl2") && !Sim->BuySupply(TEXT("glucose"),99));
    P3_VERIFY(!Sim->BuySupply(Salt,-1) && !Sim->BuySupply(Salt,100) && P.Credits==820);
    P3_VERIFY(TypeInSearch(Menu.ToSharedRef(),TEXT("")));
    Menu->SortOrder=2;
    Menu->bAffordable=Menu->bNotOwned=true;
    Menu->Refresh();
    int32 Price=0;
    for (int32 I : Menu->Results)
    {
        const auto& Row=Menu->Products[I];
        P3_VERIFY(!Row.Owned && Row.Price>=Price && Row.Price<=P.Credits);
        Price=Row.Price;
    }
    P3_VERIFY(Price>0);
    Menu->SortOrder=0;
    Menu->bAffordable=Menu->bNotOwned=false;
    Menu->ShowShop(true);
    P3_VERIFY(Menu->TestClickCard(0) && Menu->TestClickPurchase() && P.bAnalyticalScale);
    P3_VERIFY(!Sim->BuyEquipment(ELabEquipment::AnalyticalScale) && P.Credits==760);
    Menu->ShowProtection();
    for (int32 Slot=0;Slot<5;++Slot)
        P3_VERIFY(Menu->TestClickCard(Slot) && Menu->TestClickPurchase());
    P3_VERIFY(Sim->Worn==Sim->FullKit && Sim->ChangeGear(4) && Sim->Worn==15 && Sim->ChangeGear(4));
    P3_VERIFY(Sim->Worn==Sim->FullKit && P.Credits==760);
    UE_LOG(LogTemp,Display,TEXT("LAB_P3_SHOP_PASS"));

    auto Hud=SNew(SLabHudOverlay).Owner(PC);
    Menu->ShowPage(ELabPage::Career);
    P3_VERIFY(Menu->TaskToggles.Num()==30);
    Menu->CareerFilter=1;
    Menu->Refresh();
    P3_VERIFY(Menu->TaskToggles.Num()==10 && !Menu->TaskToggles.Contains(Job));
    const FString Unknown=TEXT("unknown-acid");
    if (Menu->ChosenJob!=Unknown) P3_VERIFY(Menu->TestTaskRow(Unknown));
    P3_VERIFY(Menu->TestTaskRow(Unknown,true) && Sim->HasPendingContract());
    Hud->SyncTracker();
    P3_VERIFY(Hud->TrackedId==Unknown && Hud->TrackGoal->GetText().ToString()==Loc->Text(TEXT("Identification")));
    P3_VERIFY(!Sim->BeginGuidance(0));
    FLabVisual Visual;
    const int32 Aliquot=Sim->CreateVessel(100.);
    P3_VERIFY(Sim->IsUnidentified(Sim->ContractVessel) && Sim->GetCompositionJson(Sim->ContractVessel).IsEmpty());
    P3_VERIFY(Sim->Filter(Sim->ContractVessel,Aliquot,1.) && Sim->IsUnidentified(Aliquot));
    P3_VERIFY(Sim->AddReagent(Aliquot,TEXT("NaOH"),.04) && Sim->Step(Aliquot,.05,Visual));
    P3_VERIFY(Sim->Equation(Aliquot).IsEmpty() && Sim->GetCompositionJson(Aliquot).IsEmpty() && P.Journal.Num()==1);
    P3_VERIFY(Sim->Reset(Aliquot) && !Sim->IsUnidentified(Aliquot));
    Sim->ReleaseVessel(Aliquot);
    Menu->Guess=TEXT("invalid");
    Menu->SubmitSample();
    P3_VERIFY(Menu->bShowResult && !Sim->LastSubmission.Success && !Sim->LastSubmission.Credits);
    Menu->Back();
    P3_VERIFY(Menu->TestTaskRow(Unknown,true) && Menu->bConfirmCancel && Sim->HasPendingContract());
    Menu->Back();
    P3_VERIFY(!Menu->bConfirmCancel && Sim->HasPendingContract());
    P3_VERIFY(Menu->TestTaskRow(Unknown,true) && Menu->bConfirmCancel);
    P3_VERIFY(Menu->TestTaskRow(Unknown,true) && !Menu->bConfirmCancel && !Sim->HasPendingContract());
    Menu->CareerFilter=2;
    Menu->Refresh();
    P3_VERIFY(Menu->TaskToggles.Num()==20 && Menu->TaskToggles.Contains(Job));
    if (Menu->ChosenJob!=Job) P3_VERIFY(Menu->TestTaskRow(Job));
    P3_VERIFY(Menu->TestTaskRow(Job,true) && Sim->HasPendingContract() && Sim->ActiveContract==Job);
    Menu->CareerFilter=3;
    Menu->Refresh();
    P3_VERIFY(Menu->TaskToggles.Num()==1);
    Hud->SyncTracker();
    P3_VERIFY(Hud->TrackedId==Job && !Hud->TrackGoal->GetText().IsEmpty());
    Sim->Profile.bTrackerCollapsed=true;
    Hud->SyncTracker();
    P3_VERIFY(Hud->bTrackerSmall);
    Sim->Profile.bTrackerCollapsed=false;
    Menu->SubmitSample();
    P3_VERIFY(!Sim->LastSubmission.Success && Sim->HasPendingContract() && P.Credits==760);
    const int32 Id=Sim->ContractVessel;
    Sim->Notices.Reset();
    P3_VERIFY(Sim->Dispense(Id,TEXT("potassium-iodide"),3.35,true) && Sim->Step(Id,.05,Visual));
    P3_VERIFY(P.Journal.Num()==2 && P.Observations.Num()==1);
    const FString Eq=P.Journal.Last();
    const auto Data=P.Observations.FindRef(Eq);
    P3_VERIFY(Data.Count==1 && Data.bLiquid && Data.HeightMm>0 && Data.Solid==Visual.PrecipitateRGB);
    P3_VERIFY(FMath::IsNearlyEqual(Data.Ph,Visual.Ph) && FMath::IsNearlyEqual(Data.Temperature,Visual.TemperatureC));
    P3_VERIFY(Sim->Step(Id,.05,Visual) && P.Observations.FindRef(Eq).Count==1);
    const int32 Before=P.Credits;
    Menu->SubmitSample();
    const auto& R=Sim->LastSubmission;
    P3_VERIFY(Menu->bShowResult && R.Success && R.Score==100 && R.Safety==25 && R.Record && R.Applicable && R.Applicable==R.Passed);
    P3_VERIFY(R.Credits>0 && P.Credits==Before+R.Credits && P.Jobs==1 && R.Unlocked.Contains(Job));
    const int32 Balance=P.Credits,NoticeCount=Sim->Notices.Num();
    Menu->Refresh();
    Menu->SubmitSample();
    P3_VERIFY(Sim->Submit(Id,FString()) && P.Credits==Balance && P.Jobs==1 && Sim->Notices.Num()==NoticeCount);
    Hud->SyncTracker();
    P3_VERIFY(Hud->TrackedId.IsEmpty());
    UE_LOG(LogTemp,Display,TEXT("LAB_P3_CAREER_PASS"));
    Menu->ShowPage(ELabPage::Journal);
    P3_VERIFY(TypeInSearch(Menu.ToSharedRef(),TEXT("PbI2")) && Menu->SelectedReaction==Eq);
    P3_VERIFY(Sim->ToggleFavorite(Eq) && !Sim->ToggleFavorite(TEXT("invalid")));
    Menu->bFavorites=true;
    Menu->JournalRows();
    P3_VERIFY(Menu->SelectedReaction==Eq && P.Favorites.Contains(Eq));
    P3_VERIFY(!P.Observations.Contains(P.Journal[0]) && (Sim->ReactionGroups(Eq)&1));
    UE_LOG(LogTemp,Display,TEXT("LAB_P3_JOURNAL_PASS"));
    Menu->ShowPage(ELabPage::Achievements);
    const auto Progress=Sim->MilestoneProgress(TEXT("Journal:3"));
    P3_VERIFY(Progress.Key==2 && Progress.Value==3 && Sim->Milestones().Num()==59 &&
        Sim->Milestones().Contains(TEXT("Play:12")) && Sim->Milestones().Contains(TEXT("Play:30")));
    P3_VERIFY(P.Achievements.Contains(TEXT("Rain")) && P.Achievements.Contains(Job));
    P3_VERIFY(Sim->Notices.ContainsByPredicate([](const FLabNotice& N){return N.Kind==ELabNotice::Achievement;}));
    auto Toasts=Hud->Notifications;
    const auto Duplicate=Sim->Notices[0];
    Sim->Notices.Add(Duplicate);
    P3_VERIFY(Sim->Reset(Id));
    Sim->UpdateHazards(-901,1);
    Sim->UpdateHazards(-902,8);
    Toasts->Advance(*Sim,*Loc,.1f,false);
    P3_VERIFY(Toasts->VisibleToasts.Num()==2 && !Sim->Notices.IsEmpty() && Toasts->Flags==9);
    P3_VERIFY(!Sim->Notices.ContainsByPredicate([&](const FLabNotice& N){return N.Message==Duplicate.Message;}));
    Sim->UpdateHazards(-901,0);
    for (int32 I=0;I<NoticeCount;++I) Toasts->Advance(*Sim,*Loc,3.7f,false);
    P3_VERIFY(Toasts->VisibleToasts.IsEmpty() && Toasts->Flags==8 && Toasts->Safety->GetVisibility().IsVisible());
    Sim->UpdateHazards(-902,0);
    Toasts->Advance(*Sim,*Loc,.1f,false);
    P3_VERIFY(!Toasts->Flags && !Toasts->Safety->GetVisibility().IsVisible());
    UE_LOG(LogTemp,Display,TEXT("LAB_P3_ACHIEVEMENTS_PASS"));

    for (int32 I=0;I<20;++I)
    {
        Menu->ShowLesson(I);
        P3_VERIFY(Menu->ActiveLesson()==I && !Loc->LessonGoal(I).IsEmpty() && !Menu->LessonTitle(I).IsEmpty());
    }
    Menu->ShowLesson(1);
    P3_VERIFY(FindPhase3Widget(Menu.ToSharedRef(),TEXT("STextBlock"),EKeys::E.GetDisplayName().ToString()));
    P3_VERIFY(ApplyCustomKeybind(TEXT("Grab"),EKeys::F) && Binding(TEXT("Hood"))==EKeys::E);
    Menu->ShowLesson(1);
    P3_VERIFY(FindPhase3Widget(Menu.ToSharedRef(),TEXT("STextBlock"),EKeys::F.GetDisplayName().ToString()));
    P3_VERIFY(!Sim->BeginGuidance(20) && Sim->BeginGuidance(4));
    Sim->EndGuidance(true);
    P3_VERIFY(!P.FinishedLessons && StartPractice(4));
    ToggleMenu();
    OpenGuide();
    P3_VERIFY(Menu && Menu->ActiveLesson()==4 && GetWorld()->IsPaused());
    ToggleMenu();
    P3_VERIFY(!GetWorld()->IsPaused() && Sim->GuidedLesson==4);
    UpdatePractice(nullptr);
    P3_VERIFY(!P.FinishedLessons && PracticeStep==5);
    ToggleHood();
    UpdatePractice(nullptr);
    P3_VERIFY(P.FinishedLessons==16 && PracticeStep==INDEX_NONE && Sim->Mode==ELabMode::Synthesis);
    P3_VERIFY(PracticeTest());
    P3_VERIFY(P.Jobs==1 && P.Credits==Balance && Sim->Available(Salt)==10 && P.Journal.Num()==2 && Sim->SaveProfile());
    UE_LOG(LogTemp,Display,TEXT("LAB_P3_TUTORIAL_PASS"));
    return true;
}

bool ALabChemistCharacter::PracticeTest()
{
    using K=ELabToolKind;
    using S=ELabStationKind;
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const auto& P=Sim->Profile;
    auto* Cup=NearestVessel(FVector(0,0,95));
    ALabVesselActor *Tube=nullptr,*Receiver=nullptr;
    ALabDirectToolActor *Water=nullptr,*Jar=nullptr;
    TMap<K,ALabDirectToolActor*> Tools;
    TMap<S,ALabStationActor*> Stations;
    for (TActorIterator<ALabVesselActor> It(GetWorld());It;++It)
    {
        if (It->RackNumber) Tube=*It;
        if (*It!=Cup && It->CapacityMl>=100 && It->IsContractVessel()) Receiver=*It;
    }
    for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
    {
        Tools.Add(It->Kind,*It);
    }
    for (TActorIterator<ALabStationActor> It(GetWorld());It;++It) Stations.Add(It->StationKind,*It);
    P3_VERIFY(Cup && Tube && Receiver && !Held && !Menu);
    for (auto Kind : {K::TransferPipette,K::FilterFunnel,K::PowderSpatula,K::TitrationBurette,
                      K::TubeBrush,K::DigitalPhProbe,K::Colorimeter,K::Thermometer,K::BunsenBurner})
        P3_VERIFY(Tools.Contains(Kind));
    for (auto Kind : {S::AnalyticalScale,S::Hotplate,S::Mortar,S::Distiller,S::Drawer,S::ContractDesk})
        P3_VERIFY(Stations.Contains(Kind));
    P3_VERIFY(Sim->ChangeGear(0) && Sim->Worn!=Sim->FullKit);
    const auto Before=P;
    const int32 Id=Cup->VesselId;
    P3_VERIFY(Cup->ResetVessel() && Sim->Dose(Id,TEXT("water"),40));
    Cup->Tick(.02f);
    const auto Original=Sim->GetCompositionJson(Id);
    P3_VERIFY(!Original.IsEmpty() && StartPractice(6));
    P3_VERIFY(Sim->AddReagent(Id,TEXT("CaO"),1));
    Cup->Tick(.05f);
    P3_VERIFY(Sim->GetCompositionJson(Id)!=Original && StartPractice(6));
    P3_VERIFY(Sim->GetCompositionJson(Id)==Original && Cup->ResetVessel());
    Sim->EndGuidance(false);
    P3_VERIFY(Sim->GetCompositionJson(Id)==Original && P.FinishedLessons==16);
    const auto AimDown=[this](const FVector& Point){
        Camera->SetWorldLocationAndRotation(Point+FVector(0,0,55),FRotator(-90,0,0));
    };
    for (int32 I=0;I<20;++I)
    {
        if (I==4) continue; // Hood, pause and resume were exercised above.
        P3_VERIFY(StartPractice(I));
        UpdatePractice(nullptr);
        P3_VERIFY(PracticeStep!=INDEX_NONE && !(P.FinishedLessons & (1<<I)));
        switch (I)
        {
        case 0:
        {
            Water=PracticeBottle.Get();
            P3_VERIFY(Water && Water->Chemical==TEXT("water") && Water->GetActorLocation().X<0);
            const auto Home=GetActorLocation();
            GetCharacterMovement()->Velocity=FVector(40,0,0);
            UpdatePractice(nullptr,.1f);
            P3_VERIFY(!bWalkedToBench && !Sim->bLessonVerified);
            SetActorLocation(Home+FVector(21,0,0));
            AimDown(Cup->Glass->Bounds.Origin);
            Inspect(true);
            Camera->SetFieldOfView(50);
            for (int N=0;N<10;++N) UpdatePractice(Cup,.1f);
            P3_VERIFY(bWalkedToBench && !bPracticeLabelAimed && !LabelHold && !Sim->bLessonVerified);
            Inspect(false);
            const FVector Label=PracticeLabelPoint();
            const FVector Behind=Label-Water->GetActorRightVector()*75.+FVector(0,0,44);
            Camera->SetWorldLocationAndRotation(Behind,(Label-Behind).Rotation());
            Inspect(true);
            for (int N=0;N<10;++N) UpdatePractice(nullptr,.1f);
            P3_VERIFY(!bPracticeLabelAimed && !LabelHold && !Sim->bLessonVerified);
            Inspect(false);
            const FVector Eye=Label+FVector(-75,0,44);
            Camera->SetWorldLocationAndRotation(Eye,(Label-Eye).Rotation());
            P3_VERIFY(Trace()==Water);
            for (int N=0;N<10;++N) UpdatePractice(nullptr,.1f);
            P3_VERIFY(bPracticeLabelAimed && !LabelHold && !Sim->bLessonVerified);
            Inspect(true);
            for (int N=0;N<3;++N) UpdatePractice(nullptr,.1f);
            P3_VERIFY(LabelHold>0 && !Sim->bLessonVerified);
            Inspect(false);
            UpdatePractice(nullptr,.1f);
            P3_VERIFY(!LabelHold && PracticeStep==0);
            // Putting the bottle away cannot complete the lesson. Recall it
            // through the other clear slot and place it back on the bench.
            ReturnSupplies(true);
            UpdatePractice(nullptr,.1f);
            P3_VERIFY(!PracticeBottle.IsValid() && !bPracticeLabelAimed && PracticeStep==0);
            P3_VERIFY(StageSupply(TEXT("hydrochloric-acid"))==Water);
            P3_VERIFY(FetchSupply(TEXT("water")) && Held!=Water && PracticeBottle.Get()==Held);
            Water=Held.Get();
            AimDown(FVector(-29,12,95));
            P3_VERIFY(CanPlaceHeld());
            Grab();
            P3_VERIFY(!Held && Water==PracticeBottle.Get());
            const FVector Reissued=PracticeLabelPoint();
            const FVector Front=(Reissued-Water->GetActorLocation()).GetSafeNormal2D();
            const FVector NextEye=Reissued+Front*75.+FVector(0,0,44);
            Camera->SetWorldLocationAndRotation(NextEye,(Reissued-NextEye).Rotation());
            P3_VERIFY(Trace()==Water);
            Inspect(true);
            for (int N=0;N<5;++N) UpdatePractice(nullptr,.1f);
            Inspect(false);
            Camera->SetFieldOfView(P.FieldOfView);
            SetActorLocation(Home);
            P3_VERIFY(PracticeStep==INDEX_NONE && (P.FinishedLessons&1));
            UE_LOG(LogTemp,Display,TEXT("LAB_MOVE_PASS displacement, label, interrupted hold, cabinet return, sustained RMB"));
            break;
        }
        case 1: case 2: case 3:
            Water=PracticeBottle.Get();
            P3_VERIFY(Water);
            AimDown(Water->Body->Bounds.Origin);
            Grab();
            UpdatePractice(nullptr);
            P3_VERIFY(Held==Water && PracticeStep==1);
            AimDown(Cup->Glass->Bounds.Origin);
            P3_VERIFY(Trace()==Cup);
            Uncap();
            Water->Tick(.8f);
            UpdatePractice(Cup);
            P3_VERIFY(PracticeStep==2);
            Dose(true);
            Held->Use(Cup,.25f,true);
            Dose(false);
            Cup->Tick(.02f);
            UpdatePractice(Cup);
            P3_VERIFY(PracticeStep==3);
            ToggleInspector();
            P3_VERIFY(PracticeStep==4);
            ToggleInspector();
            Uncap();
            AimDown(FVector(-48,45,95));
            Grab();
            P3_VERIFY(!Held);
            break;
        case 5: P3_VERIFY(Stations[S::AnalyticalScale]->Interact(this)); break;
        case 6: P3_VERIFY(Stations[S::Hotplate]->Interact(this)); break;
        case 7: case 8:
        {
            auto* Transfer=Tools[I==7 ? K::TransferPipette : K::FilterFunnel];
            Transfer->Use(Cup,0,true);
            P3_VERIFY(Transfer->FilterSource.Get()==Cup && !Sim->bLessonVerified);
            Transfer->Use(Receiver,0,true);
            break;
        }
        case 9:
            Jar=PracticeBottle.Get();
            P3_VERIFY(Jar && Jar->Chemical==TEXT("glucose"));
            Camera->SetWorldLocationAndRotation(Tools[K::PowderSpatula]->Body->Bounds.Origin+FVector(0,-55,46),
                FVector(0,55,-46).Rotation());
            Grab();
            P3_VERIFY(Held==Tools[K::PowderSpatula]);
            Jar->ToggleCap();
            P3_VERIFY(Held->Scoop(Jar,this) && Stations[S::Mortar]->Interact(this) && Held->bMilled);
            Jar->ToggleCap();
            Camera->SetWorldRotation(FRotator(88,0,0));
            Grab();
            P3_VERIFY(Held==Tools[K::PowderSpatula]);
            // The scoopula is laid flat along the recovery bench. Its full
            // footprint must fit on the worktop, unlike an upright bottle.
            AimDown(FVector(391,434,95));
            Grab();
            P3_VERIFY(!Held);
            break;
        case 10: Stations[S::Distiller]->AdjustSetpoint(1); break;
        case 11:
            Tools[K::TitrationBurette]->Use(Cup,0,true);
            P3_VERIFY(!Sim->bLessonVerified && Tools[K::TitrationBurette]->FilterSource.Get()==Cup);
            Tools[K::TitrationBurette]->Use(Receiver,0,true);
            break;
        case 12: P3_VERIFY(Stations[S::Drawer]->Interact(this)); break;
        case 13:
            P3_VERIFY(Stations[S::ContractDesk]->Interact(this) && MenuOpen());
            ToggleMenu();
            break;
        case 14:
            ToggleMenu();
            Menu->ShowPage(ELabPage::Career);
            P3_VERIFY(Menu->TestTaskRow(TEXT("golden-rain")));
            ToggleMenu();
            break;
        case 15: Tools[K::TubeBrush]->Use(Tube,.01f,true); break;
        default:
        {
            const K Kinds[]={K::DigitalPhProbe,K::Colorimeter,K::Thermometer,K::BunsenBurner};
            Held=Tools[Kinds[I-16]];
            Dose(true);
            Held->Use(Cup,.05f,true);
            P3_VERIFY(bDosing && Sim->bLessonVerified);
            break;
        }
        }
        UpdatePractice(Cup);
        if (I==0) GetCharacterMovement()->StopMovementImmediately();
        if (I>=16) Held=nullptr;
        P3_VERIFY(!bDosing && PracticeStep==INDEX_NONE && (P.FinishedLessons & (1<<I)));
        P3_VERIFY(Sim->GuidedLesson==INDEX_NONE && Sim->Mode==ELabMode::Synthesis);
        P3_VERIFY(!Stations[S::Hotplate]->IsHeating() && !Tools[K::PowderSpatula]->Grams);
        P3_VERIFY(Sim->GetCompositionJson(Id)==Original && !Sim->ActiveHazards);
        P3_VERIFY(P.Health==Before.Health && P.Credits==Before.Credits && P.SafeStreak==Before.SafeStreak);
        P3_VERIFY(P.Achievements==Before.Achievements && P.Journal==Before.Journal && P.Jobs==Before.Jobs);
        UE_LOG(LogTemp,Display,TEXT("LAB_P3_PRACTICE %02d OK"),I+1);
    }
    P3_VERIFY(P.FinishedLessons==(1<<20)-1 && Sim->ChangeGear(0) && Sim->Worn==Sim->FullKit);
#undef P3_VERIFY
    return true;
}

// Exercise the imported actors and actual Slate pause path in an isolated profile.
bool ALabChemistCharacter::BenchTest()
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("LabProgressTest"))) return false;
#define LAB_BENCH_VERIFY(expr) if (!(expr)) { UE_LOG(LogTemp,Error,TEXT("Bench check failed at %d"),__LINE__); return false; }
    auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    auto* Vessel = NearestVessel(FVector(0,0,95));
    ALabDirectToolActor* Water = nullptr;
    ALabDirectToolActor* Burette = nullptr;
    ALabDirectToolActor* Jar = nullptr;
    for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
    {
        LAB_BENCH_VERIFY(It->Chemical.IsEmpty());
        if (!It->SlotType.IsEmpty())
            LAB_BENCH_VERIFY(It->IsHidden() && !It->GetActorEnableCollision() && !It->Body->IsVisible());
        if (It->Kind == ELabToolKind::TitrationBurette) Burette = *It;
    }
    Water=StageSupply(TEXT("water"));
    Jar=StageSupply(TEXT("glucose"));
    LAB_BENCH_VERIFY(Water && Burette && Vessel && Jar && Jar->IsJar());
    LAB_BENCH_VERIFY(GetCharacterMovement()->MaxWalkSpeed==195.f && !Arms->CastShadow);
    LAB_BENCH_VERIFY(!Water->StreamTarget.IsValid() && !Jar->StreamTarget.IsValid());
    LAB_BENCH_VERIFY(Water->HasCap() && Jar->HasCap() && !Water->bCapDetached && !Jar->bCapDetached);
    const int32 Id = Vessel->VesselId;
    FLabVisual Snapshot;
    LAB_BENCH_VERIFY(Vessel->ResetVessel() && Id != INDEX_NONE);
    Water->Use(Vessel,1.f,true);
    LAB_BENCH_VERIFY(Sim->Step(Id,.01,Snapshot) && Snapshot.LiquidVolumeLitres==0);
    Water->ToggleCap();
    Water->Use(nullptr,1.f,true);
    LAB_BENCH_VERIFY(Sim->Step(Id,.01,Snapshot) && Snapshot.LiquidVolumeLitres==0);
    Water->Use(Vessel,1.f,true);
    LAB_BENCH_VERIFY(Water->StreamTarget.Get()==Vessel && !Water->bPowderStream);
    Water->UpdateStream(Vessel,.01f,true);
    LAB_BENCH_VERIFY(Water->StreamMesh && Water->StreamMesh->IsVisible() && Vessel->GetFoamLife()==0);
    const auto* Jet=Water->StreamMesh->GetProcMeshSection(0);
    LAB_BENCH_VERIFY(Jet && Jet->ProcVertexBuffer.Num()==27*13 && Jet->ProcIndexBuffer.Num()==26*12*6);
    for (int32 Ring=0;Ring<27;++Ring)
    {
        const auto& A=Jet->ProcVertexBuffer[Ring*13];
        const auto& B=Jet->ProcVertexBuffer[Ring*13+12];
        LAB_BENCH_VERIFY(A.Position.Equals(B.Position,.0001) && A.UV0.X==0 && B.UV0.X==1);
        LAB_BENCH_VERIFY(!Ring || A.UV0.Y>Jet->ProcVertexBuffer[(Ring-1)*13].UV0.Y);
    }
    Water->StopUse();
    LAB_BENCH_VERIFY(Water->StreamMesh->IsVisible() && Water->TailAge==0);
    Water->UpdateStream(nullptr,.11f,true);
    LAB_BENCH_VERIFY(Water->StreamMesh->IsVisible() && Vessel->GetFoamLife()>0);
    Water->UpdateStream(nullptr,.26f,true);
    LAB_BENCH_VERIFY(!Water->StreamMesh->IsVisible() && !Water->StreamTarget.IsValid());
    Water->StartStream(Vessel,FLinearColor::White,false,1);
    Water->UpdateStream(Vessel,.105f,true);
    LAB_BENCH_VERIFY(Vessel->GetFoamLife()>0); // foam survives the previous tail
    Vessel->Tick(.36f);
    LAB_BENCH_VERIFY(Vessel->GetFoamLife()==0);
    Water->UpdateStream(Vessel,.01f,true);
    LAB_BENCH_VERIFY(Vessel->GetFoamLife()>0 && !Water->PourDroplets);
    Water->ToggleCap();
    LAB_BENCH_VERIFY(Water->TailAge==0 && Water->StreamMesh->IsVisible());
    Water->UpdateStream(nullptr,.075f,true);
    LAB_BENCH_VERIFY(Water->StreamMesh->GetProcMeshSection(0)->ProcVertexBuffer.Num()==27*13+2*9*11);
    Water->UpdateStream(nullptr,.14f,true);
    LAB_BENCH_VERIFY(!Water->StreamMesh->IsVisible());
    LAB_BENCH_VERIFY(Sim->Step(Id,.01,Snapshot) && Snapshot.LiquidVolumeLitres>0);
    LAB_BENCH_VERIFY(!Water->bCapDetached && Vessel->ResetVessel());
    Jar->Grams=1.;
    Jar->Use(Vessel,.01f,true);
    LAB_BENCH_VERIFY(Sim->Available(Jar->Chemical)==5);
    Jar->ToggleCap();
    Jar->Use(Vessel,.01f,true);
    Jar->Use(Vessel,.01f,false);
    LAB_BENCH_VERIFY(Jar->StreamTarget.Get()==Vessel && Jar->bPowderStream);
    Jar->UpdateStream(nullptr,.01f,false);
    LAB_BENCH_VERIFY(!Jar->StreamTarget.IsValid());
    Jar->StopUse();
    LAB_BENCH_VERIFY(Sim->LoadProfile() && Sim->Available(Jar->Chemical)==4);
    Jar->ToggleCap();
    LAB_BENCH_VERIFY(Vessel->ResetVessel());
    LAB_BENCH_VERIFY(Burette->Stopcock->GetStaticMesh() && Burette->ValveAngle == 0);
    Sim->Profile.bReducedMotion = true;
    Burette->Flow = 1.f;
    auto* Source=NearestVessel(FVector(-14,34,95));
    LAB_BENCH_VERIFY(Source && Source!=Vessel && Source->ResetVessel());
    const auto Base=FString(TEXT("sodium-hydroxide"));
    LAB_BENCH_VERIFY(!Sim->Dispense(Source->VesselId,Base,.4,false));
    LAB_BENCH_VERIFY(Sim->Dispense(Source->VesselId,Base,.4,true) &&
        Sim->Dispense(Source->VesselId,TEXT("water"),10.,false) && Sim->SaveProfile());
    Source->Tick(.01f);
    Burette->Use(Source,0,true);
    LAB_BENCH_VERIFY(Burette->FilterSource.Get()==Source && Burette->ValveAngle==0);
    Burette->Use(Vessel,0,true);
    LAB_BENCH_VERIFY(Burette->ValveAngle == 90.f && Burette->StreamTarget.Get()==Vessel);
    Burette->Use(Vessel,.035f,false);
    LAB_BENCH_VERIFY(Sim->Step(Id,.01,Snapshot) && FMath::IsNearlyEqual(Snapshot.LiquidVolumeLitres,.00005,1.e-9));
    Burette->Use(Vessel,.035f,false);
    Burette->StopUse();
    LAB_BENCH_VERIFY(Burette->ValveAngle == 0);
    Sim->Profile.bReducedMotion = false;
    LAB_BENCH_VERIFY(Sim->Step(Id,.01,Snapshot) && FMath::IsNearlyEqual(Snapshot.LiquidVolumeLitres,.0001,1.e-9));
    LAB_BENCH_VERIFY(Sim->LoadProfile() && FMath::IsNearlyEqual(Sim->Available(Base),3.6,1.e-7));
    LAB_BENCH_VERIFY(Sim->Step(Source->VesselId,.01,Snapshot) && FMath::IsNearlyEqual(Snapshot.LiquidVolumeLitres,.0099,1.e-9));
    LAB_BENCH_VERIFY(Vessel->ResetVessel());
    // A bench-mounted burette has an owner, but no attachment to the hand.
    // Exercise feedback through that owner and the full reset path.
    const auto InitialPose=Burette->GetActorTransform();
    const auto Reagent=Burette->Chemical;
    Burette->SetOwner(this);
    Burette->AlignBurette(Vessel,Camera->GetForwardVector());
    LAB_BENCH_VERIFY(!Burette->GetAttachParentActor() && Burette->GetOwner()==this);
    LAB_BENCH_VERIFY((Burette->OutletPosition(false)-Vessel->MouthPosition()).Equals(FVector(0,0,2.5),.01));
    Burette->Chemical=TEXT("water");
    PracticeVessel.Reset();
    PracticeStep=1;
    Burette->Use(Vessel,0,true);
    LAB_BENCH_VERIFY(PracticeStep==1 && !PracticeVessel.IsValid());
    PracticeStep=INDEX_NONE;
    PracticeVessel.Reset();
    Burette->StopUse();
    Burette->Chemical=Reagent;
    LAB_BENCH_VERIFY(Vessel->ResetVessel() && Sim->Dose(Id,TEXT("water"),Vessel->CapacityMl));
    LAB_BENCH_VERIFY(Sim->Step(Id,.01,Vessel->Visual));
    Banner.Reset();
    Burette->Use(Vessel,0,true);
    LAB_BENCH_VERIFY(Banner==GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>()->Text(TEXT("VesselFull")));
    Banner.Reset();
    BannerTime=0;
    Burette->ResetTool();
    LAB_BENCH_VERIFY(Source->ResetVessel() && !Burette->FilterSource.IsValid() && Burette->Chemical.IsEmpty());
    LAB_BENCH_VERIFY(!Burette->GetOwner() && Burette->ValveAngle==0 && Burette->GetActorTransform().Equals(InitialPose,.001));
    const FVector Foot=Burette->BuretteBase->Bounds.Origin;
    LAB_BENCH_VERIFY(Burette->Footprint->GetComponentLocation().Equals(FVector(Foot.X,Foot.Y,InitialPose.GetLocation().Z+.035),.01));
    LAB_BENCH_VERIFY(Vessel->ResetVessel() && Sim->Step(Id,.01,Vessel->Visual));
    UE_LOG(LogTemp,Display,TEXT("LAB_BURETTE_OWNER_RESET_PASS"));
    auto* Hood = NearestVessel(FVector(0,-420,95));
    LAB_BENCH_VERIFY(Hood && Hood->bUnderHood && !Vessel->bUnderHood && Sim->bHoodOn);
    // Exercise the same gas event on both sides of the hood boundary.
    auto GasTest = [Sim,&Snapshot](int32 Sample) {
        return Sim->Dose(Sample,TEXT("ammonia"),1) && Sim->Dose(Sample,TEXT("water"),1) &&
            Sim->AddReagent(Sample,TEXT("NaOH"),.04) &&
            Sim->Step(Sample,.03,Snapshot) && (Snapshot.HazardFlags & 1);
    };
    LAB_BENCH_VERIFY(GasTest(Hood->VesselId) && Sim->Profile.Health == 100);
    LAB_BENCH_VERIFY(GasTest(Id) && Sim->Profile.Health == 85);
    LAB_BENCH_VERIFY(Sim->Step(Id,.03,Snapshot) && Sim->Profile.Health == 85);
    Sim->bHoodOn = false;
    LAB_BENCH_VERIFY(Sim->Step(Hood->VesselId,.03,Snapshot) && Sim->Profile.Health==70);
    Sim->Profile.bNeedsShower=true;
    ToggleMenu();
    LAB_BENCH_VERIFY(MenuOpen() && GetWorld()->IsPaused());
    Menu->ShowPage(ELabPage::General);
    LAB_BENCH_VERIFY(Menu->CurrentPage==ELabPage::General);
    Menu->ShowPage(ELabPage::Career);
    LAB_BENCH_VERIFY(Menu->CurrentPage==ELabPage::Home);
    ToggleMenu();
    ToggleHood();
    LAB_BENCH_VERIFY(!MenuOpen() && !Sim->bHoodOn && Sim->Profile.bNeedsShower && !Sim->ProtectedAction());
    Sim->Profile.bNeedsShower=false;
    for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
        if (It->StationKind == ELabStationKind::EmergencyShower)
            LAB_BENCH_VERIFY(It->Interact(this));
    LAB_BENCH_VERIFY(Sim->bHoodOn && Sim->Profile.Health == 100 && Sim->Profile.Credits == 5);
    LAB_BENCH_VERIFY(Sim->Step(Id,.05,Snapshot) && !Snapshot.HazardFlags && Snapshot.LiquidVolumeLitres == 0);
    LAB_BENCH_VERIFY(ApplyCustomKeybind(TEXT("MoveForward"),EKeys::L) && Binding(TEXT("MoveForward"))==EKeys::L);
    LAB_BENCH_VERIFY(ApplyCustomKeybind(TEXT("MoveForward"),EKeys::Z));
    LAB_BENCH_VERIFY(!ApplyCustomKeybind(TEXT("Grab"),EKeys::Escape));
    LAB_BENCH_VERIFY(Sim->LoadProfile() && Binding(TEXT("MoveForward"))==EKeys::Z);
    LAB_BENCH_VERIFY(ApplyCustomKeybind(TEXT("MoveForward"),EKeys::W));
    auto* PC = Cast<APlayerController>(GetController());
    LAB_BENCH_VERIFY(PC && !MenuOpen());
    ToggleMenu();
    LAB_BENCH_VERIFY(MenuOpen() && PC->bShowMouseCursor && GetWorld()->IsPaused());
    for (ELabPage Page : {ELabPage::Career, ELabPage::Video, ELabPage::Audio, ELabPage::Controls, ELabPage::Journal, ELabPage::Shop, ELabPage::Achievements, ELabPage::Access}) Menu->ShowPage(Page);
    const FKeyEvent Esc(EKeys::Escape,FModifierKeysState(),0,false,0,0);
    // Preserve widget lifetime while its own event handler removes it.
    TSharedPtr<SLabMenuOverlay> OpenMenu = Menu;
    OpenMenu->OnPreviewKeyDown(FGeometry(),Esc);
    LAB_BENCH_VERIFY(MenuOpen() && GetWorld()->IsPaused());
    OpenMenu->OnPreviewKeyDown(FGeometry(),Esc);
    LAB_BENCH_VERIFY(!MenuOpen() && !PC->bShowMouseCursor && !GetWorld()->IsPaused());
    // Replay the complete guided exercise through real trace, grip, cap,
    // transfer, inspector and placement paths. Never touch the user's slot.
    const auto PriorMode=Sim->Mode;
    Sim->SetMode(ELabMode::ChaosSandbox);
    // Existing H binding must survive the addition of the context lesson.
    Sim->CustomKeybinds.Add(TEXT("Grab"),EKeys::H);
    LAB_BENCH_VERIFY(Binding(TEXT("Grab"))==EKeys::H && Binding(TEXT("Tutorial"))!=EKeys::H);
    Sim->CustomKeybinds.Remove(TEXT("Grab"));
    LAB_BENCH_VERIFY(ApplyCustomKeybind(TEXT("Tutorial"),EKeys::J));
    LAB_BENCH_VERIFY(Sim->LoadProfile() && Binding(TEXT("Tutorial"))==EKeys::J);
    const FKeyEvent QuickKey(EKeys::J,FModifierKeysState(),0,false,0,0);
    const FKeyEvent RightKey(EKeys::Right,FModifierKeysState(),0,false,0,0);
    const FKeyEvent LeftKey(EKeys::Left,FModifierKeysState(),0,false,0,0);
    ToggleMenu();
    OpenMenu=Menu;
    const int32 BeforePreview=Sim->Profile.Credits;
    OpenMenu->ShowShop(false);
    LAB_BENCH_VERIFY(OpenMenu->CardCount()==9);
    OpenMenu->ShowProtection();
    LAB_BENCH_VERIFY(OpenMenu->CardCount()==5);
    OpenMenu->ShowShop(true);
    LAB_BENCH_VERIFY(OpenMenu->CardCount()==7);
    const FKeyEvent DownKey(EKeys::Down,FModifierKeysState(),0,false,0,0);
    const FKeyEvent EnterKey(EKeys::Enter,FModifierKeysState(),0,false,0,0);
    OpenMenu->OnPreviewKeyDown(FGeometry(),DownKey);
    // On the four-column grid the last row contains three devices.
    if (OpenMenu->Columns==4)
    {
        OpenMenu->OnPreviewKeyDown(FGeometry(),RightKey);
        OpenMenu->OnPreviewKeyDown(FGeometry(),RightKey);
    }
    else OpenMenu->OnPreviewKeyDown(FGeometry(),DownKey);
    OpenMenu->OnPreviewKeyDown(FGeometry(),EnterKey);
    LAB_BENCH_VERIFY(OpenMenu->OpenProduct()==int32(ELabEquipment::Mortar));
    OpenMenu->OnPreviewKeyDown(FGeometry(),Esc);
    LAB_BENCH_VERIFY(OpenMenu->CardCount()==7);
    OpenMenu->OnPreviewKeyDown(FGeometry(),EnterKey);
    LAB_BENCH_VERIFY(OpenMenu->OpenProduct()==int32(ELabEquipment::Mortar));
    UE_LOG(LogTemp,Display,TEXT("LAB_GRID_PASS 9 supplies, 11 minerals, 2 entitlements, 7 devices, 5 PPE, keyboard and focus restored"));
    OpenMenu->InspectProduct(0);
    OpenMenu->OnPreviewKeyDown(FGeometry(),LeftKey);
    LAB_BENCH_VERIFY(OpenMenu->OpenProduct()==int32(ELabEquipment::Mortar));
    OpenMenu->OnPreviewKeyDown(FGeometry(),RightKey);
    LAB_BENCH_VERIFY(OpenMenu->OpenProduct()==0);
    OpenMenu->OnPreviewKeyDown(FGeometry(),Esc);
    LAB_BENCH_VERIFY(MenuOpen() && OpenMenu->OpenProduct()==INDEX_NONE && Sim->Profile.Credits==BeforePreview);
    // Test button delegates, including the absence of a buy action in free play.
    const FKeyEvent PageDownKey(EKeys::PageDown,FModifierKeysState(),0,false,0,0);
    const FKeyEvent PageUpKey(EKeys::PageUp,FModifierKeysState(),0,false,0,0);
    OpenMenu->OnPreviewKeyDown(FGeometry(),PageDownKey);
    LAB_BENCH_VERIFY(OpenMenu->CardCount()==5 && OpenMenu->TestClickCard(4) && !OpenMenu->TestClickPurchase());
    OpenMenu->OnPreviewKeyDown(FGeometry(),Esc);
    OpenMenu->OnPreviewKeyDown(FGeometry(),PageUpKey);
    LAB_BENCH_VERIFY(OpenMenu->CardCount()==7 && Sim->Profile.Credits==BeforePreview);
    const auto CartProfile=Sim->Profile;
    const auto CartNotices=Sim->Notices;
    const auto CartWorn=Sim->Worn;
    Sim->SetMode(ELabMode::Synthesis);
    Sim->Profile.Credits=200;
    Sim->Profile.bMortar=false;
    Sim->Profile.ProtectiveKit=0;
    Sim->Worn=0;
    OpenMenu->ShowPage(ELabPage::Career);
    // Expanding, changing and closing a job may never start it or deduct credit.
    LAB_BENCH_VERIFY(OpenMenu->TestTaskRow(TEXT("fine-glucose")));
    LAB_BENCH_VERIFY(OpenMenu->TestTaskRow(TEXT("golden-rain")));
    LAB_BENCH_VERIFY(!OpenMenu->TestTaskRow(TEXT("fine-glucose"),true));
    LAB_BENCH_VERIFY(OpenMenu->TestTaskRow(TEXT("golden-rain")));
    LAB_BENCH_VERIFY(!OpenMenu->TestTaskRow(TEXT("golden-rain"),true));
    LAB_BENCH_VERIFY(OpenMenu->TestTaskRow(TEXT("fine-glucose")));
    LAB_BENCH_VERIFY(OpenMenu->TestTaskRow(TEXT("fine-glucose"),true));
    LAB_BENCH_VERIFY(OpenMenu->CardCount()==7 && !Sim->HasPendingContract() && Sim->Profile.Credits==200);
    const auto Device=ELabEquipment::Mortar;
    OpenMenu->OnPreviewKeyDown(FGeometry(),EnterKey);
    LAB_BENCH_VERIFY(OpenMenu->OpenProduct()==int32(Device));
    OpenMenu->OnPreviewKeyDown(FGeometry(),Esc);
    UE_LOG(LogTemp,Display,TEXT("LAB_TASK_ROWS_PASS collapse, switch, required device focus, no purchase"));
    OpenMenu->ShowShop(true);
    const int32 Remaining=200-Sim->EquipmentPrice(Device);
    LAB_BENCH_VERIFY(OpenMenu->TestClickCard(int32(Device)) && Sim->Profile.Credits==200);
    LAB_BENCH_VERIFY(OpenMenu->TestClickPurchase() && Sim->HasEquipment(Device));
    LAB_BENCH_VERIFY(!OpenMenu->TestClickPurchase() && Sim->Profile.Credits==Remaining);
    OpenMenu->ShowCategory(5);
    LAB_BENCH_VERIFY(OpenMenu->CardCount()==11);
    const auto& Supply=Sim->Supplies().Last();
    const double Stock=Sim->Available(Supply.Chemical);
    LAB_BENCH_VERIFY(OpenMenu->TestClickCard(OpenMenu->CardCount()-1) && OpenMenu->TestClickPurchase());
    LAB_BENCH_VERIFY(Sim->Profile.Credits==Remaining-Supply.Price && Sim->Available(Supply.Chemical)==Stock+Supply.Quantity);
    OpenMenu->ShowProtection();
    LAB_BENCH_VERIFY(OpenMenu->TestClickCard(1) && OpenMenu->TestClickPurchase());
    const int32 Balance=Sim->Profile.Credits;
    LAB_BENCH_VERIFY(Balance==Remaining-Supply.Price-10 && Sim->Profile.ProtectiveKit==2 && !Sim->Worn);
    LAB_BENCH_VERIFY(OpenMenu->TestClickPurchase() && !Sim->Worn && Sim->Profile.Credits==Balance);
    OpenMenu->LastCheckout=-1;
    LAB_BENCH_VERIFY(OpenMenu->TestClickPurchase() && Sim->Worn==2 && Sim->Profile.Credits==Balance);
    OpenMenu->LastCheckout=-1;
    LAB_BENCH_VERIFY(OpenMenu->TestClickPurchase() && !Sim->Worn && Sim->Profile.Credits==Balance);
    LAB_BENCH_VERIFY(Sim->LoadProfile() && Sim->HasEquipment(Device) && Sim->Profile.ProtectiveKit==2 &&
        Sim->Available(Supply.Chemical)==Stock+Supply.Quantity && Sim->Profile.Credits==Balance);
    Sim->Profile=CartProfile;
    Sim->Worn=CartWorn;
    Sim->Notices=CartNotices;
    Sim->SetMode(ELabMode::ChaosSandbox);
    LAB_BENCH_VERIFY(Sim->SaveProfile());
    UE_LOG(LogTemp,Display,TEXT("LAB_SHOP_BUY_PASS preview, device, stock, PPE, persistence, duplicate lock"));
    ToggleMenu();
    LAB_BENCH_VERIFY(StartPractice(1));
    Water=PracticeBottle.Get();
    LAB_BENCH_VERIFY(Water);
    const auto WaterHome=Water->GetActorTransform();
    const auto AimDown = [this](FVector Point) {
        Camera->SetWorldLocationAndRotation(Point+FVector(0,0,55),FRotator(-90,0,0));
    };
    AimDown(Water->Body->Bounds.Origin);
    LAB_BENCH_VERIFY(Trace()==Water);
    OpenGuide();
    LAB_BENCH_VERIFY(MenuOpen() && Menu->ActiveLesson()==1 && GetWorld()->IsPaused());
    OpenMenu=Menu;
    for (int32 Expected=2; Expected<=20; ++Expected)
    {
        OpenMenu->OnPreviewKeyDown(FGeometry(),RightKey);
        LAB_BENCH_VERIFY(OpenMenu->ActiveLesson()==FMath::Min(Expected,19));
    }
    for (int32 Expected=18; Expected>=-1; --Expected)
    {
        OpenMenu->OnPreviewKeyDown(FGeometry(),LeftKey);
        LAB_BENCH_VERIFY(OpenMenu->ActiveLesson()==FMath::Max(Expected,0));
    }
    LAB_BENCH_VERIFY(GetWorld()->IsPaused() && PracticeStep==0);
    UE_LOG(LogTemp,Display,TEXT("LAB_LESSON_PAGING_PASS 20 lessons, both boundaries"));
    OpenMenu->OnPreviewKeyDown(FGeometry(),QuickKey);
    LAB_BENCH_VERIFY(!MenuOpen() && !GetWorld()->IsPaused() && PracticeStep==0);
    LAB_BENCH_VERIFY(ApplyCustomKeybind(TEXT("Tutorial"),EKeys::H));
    AimDown(Water->Body->Bounds.Origin);
    Grab();
    UpdatePractice(nullptr);
    LAB_BENCH_VERIFY(Held==Water && PracticeStep==1);
    AimDown(Vessel->Glass->Bounds.Origin);
    LAB_BENCH_VERIFY(Trace()==Vessel && !CanPlaceHeld());
    Grab();
    LAB_BENCH_VERIFY(Held==Water && Banner!=GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>()->Text(TEXT("Unavailable")));
    Dose(true);
    Held->Use(Vessel,.25f,true);
    Dose(false);
    Vessel->Tick(.02f);
    UpdatePractice(Vessel);
    LAB_BENCH_VERIFY(PracticeStep==1 && !Vessel->Visual.LiquidVolumeLitres);
    Sim->Profile.bReducedMotion=true;
    Uncap();
    UpdatePractice(Vessel);
    LAB_BENCH_VERIFY(PracticeStep==2 && !Water->Cap->IsVisible());
    OpenGuide();
    LAB_BENCH_VERIFY(MenuOpen() && Menu->ActiveLesson()==2);
    OpenMenu=Menu;
    OpenMenu->OnPreviewKeyDown(FGeometry(),Esc);
    LAB_BENCH_VERIFY(!MenuOpen() && PracticeStep==2 && Held==Water && Water->bCapDetached);
    AimDown(Vessel->Glass->Bounds.Origin);
    Dose(true);
    Held->Use(Vessel,.25f,true);
    Dose(false);
    Vessel->Tick(.02f);
    UpdatePractice(Vessel);
    LAB_BENCH_VERIFY(PracticeStep==3 && Vessel->Visual.LiquidVolumeLitres>0);
    // Looking away from the filled vessel must not satisfy the inspection step.
    AimDown(FVector(-48,45,95));
    ToggleInspector();
    UpdatePractice(nullptr);
    LAB_BENCH_VERIFY(PracticeStep==3);
    ToggleInspector();
    AimDown(Vessel->Glass->Bounds.Origin);
    ToggleInspector();
    LAB_BENCH_VERIFY(PracticeStep==4);
    ToggleInspector();
    Uncap();
    LAB_BENCH_VERIFY(Water->Cap->IsVisible());
    Sim->Profile.bReducedMotion=false;
    const FVector Spot(-48,45,95);
    AimDown(Spot);
    LAB_BENCH_VERIFY(CanPlaceHeld());
    Grab();
    UpdatePractice(nullptr);
    LAB_BENCH_VERIFY(!Held && PracticeStep==INDEX_NONE);
    LAB_BENCH_VERIFY(FMath::Abs(Water->Body->Bounds.GetBox().Min.Z-95)<.03 &&
        FVector::Dist2D(Water->Body->Bounds.Origin,Spot)<.05);
    const auto OnTable=Water->GetActorTransform();
    Grab();
    LAB_BENCH_VERIFY(Held==Water);
    AimDown(FVector(-71.8,45,95));
    Grab();
    LAB_BENCH_VERIFY(Held==Water && Water->GetAttachParentActor()==this && BannerTime>0.f);
    AimDown(Spot);
    Grab();
    LAB_BENCH_VERIFY(!Held && Water->GetActorTransform().Equals(OnTable,.02));
    Water->SetActorTransform(WaterHome);
    LAB_BENCH_VERIFY(Vessel->ResetVessel());
    // Verify the sink never consumes a remote sample, even with no local glass available.
    ALabStationActor* Sink=nullptr;
    ALabGasCollectorActor* Collector=nullptr;
    ALabDirectToolActor *Stopper=nullptr,*Burner=nullptr;
    for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
        if (It->StationKind==ELabStationKind::SinkWash) Sink=*It;
    for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
    {
        if (It->Kind==ELabToolKind::GasStopper) Stopper=*It;
        if (It->Kind==ELabToolKind::BunsenBurner) Burner=*It;
    }
    for (TActorIterator<ALabGasCollectorActor> It(GetWorld());It;++It) Collector=*It;
    LAB_BENCH_VERIFY(Sink && Stopper && Collector && Burner && Sim->Dose(Id,TEXT("water"),30));
    Sink->Interact(this);
    LAB_BENCH_VERIFY(Sim->Step(Id,.01,Snapshot) && FMath::IsNearlyEqual(Snapshot.LiquidVolumeLitres,.03,1.e-8));
    auto* Carry=NearestVessel(FVector(-14,34,95));
    LAB_BENCH_VERIFY(Carry && Carry!=Vessel && Sim->Dose(Carry->VesselId,TEXT("water"),15));
    AimDown(Carry->Glass->Bounds.Origin);
    GrabWithModifier(true);
    LAB_BENCH_VERIFY(CarriedVessel()==Carry && Sink->Interact(this));
    LAB_BENCH_VERIFY(Sim->Step(Carry->VesselId,.01,Snapshot) && Snapshot.LiquidVolumeLitres==0);
    ReturnBeaker();
    LAB_BENCH_VERIFY(Vessel->ResetVessel() && Sim->Step(Id,.01,Vessel->Visual));
    LAB_BENCH_VERIFY(!Stopper->MountOn(Hood) && !Hood->MountedStopper.IsValid() && !Collector->SourceVessel.IsValid());
    LAB_BENCH_VERIFY(Stopper->MountOn(Vessel) && Collector->SourceVessel.Get()==Vessel && Collector->TrapState.bSealed);
    const auto BeforeGas=Sim->Profile;
    LAB_BENCH_VERIFY(Sim->Dose(Id,TEXT("HCl-1M"),60.) && Sim->AddReagent(Id,TEXT("Zn"),1.6));
    for (int32 N=0;N<6;++N) { Vessel->Tick(.05f); Collector->Tick(.05f); }
    const double Partial=Collector->GetCollectedMl();
    LAB_BENCH_VERIFY(Partial>0 && !Collector->bSealedPlate && Sim->BeginGuidance(1));
    LAB_BENCH_VERIFY(!Collector->SourceVessel.IsValid() && !Vessel->MountedStopper.IsValid() && !Collector->GetCollectedMl());
    int32 Result=0;
    LAB_BENCH_VERIFY(!Sim->TestGasSplint(Collector->TrapVesselId,true,Result));
    Collector->CycleMethod(nullptr);
    Sim->EndGuidance(false);
    LAB_BENCH_VERIFY(Collector->CollectionMethod==1 && Collector->GetCollectedMl()==Partial &&
        Vessel->MountedStopper.Get()==Stopper && Collector->TrapState.bSealed);
    for (int32 N=0;N<60;++N) { Vessel->Tick(.05f); Collector->Tick(.05f); }
    LAB_BENCH_VERIFY(Collector->bSealedPlate && !Collector->TrapState.bSealed && !Vessel->bBroken &&
        Collector->GetCollectedMl()>=Collector->GetCapacityMl()-1.e-5);
    LAB_BENCH_VERIFY(Sim->BeginGuidance(2));
    Sim->EndGuidance(false);
    LAB_BENCH_VERIFY(Collector->bSealedPlate && Stopper->IsVented() &&
        Sim->TestGasSplint(Collector->TrapVesselId,true,Result) && Result==FLabGasTrapState::Pop);
    Sim->Profile.bReduceFlash=true;
    LAB_BENCH_VERIFY(Collector->TestSplint(Burner) && !Collector->CaptureState().FlashIntensity);
    Collector->CycleMethod(nullptr);
    LAB_BENCH_VERIFY(!Collector->bSealedPlate && Collector->TrapState.bSealed && !Collector->GetCollectedMl());
    RestartLab();
    LAB_BENCH_VERIFY(!Collector->SourceVessel.IsValid() && !Vessel->MountedStopper.IsValid() &&
        !Collector->GetCollectedMl() && Collector->CollectionMethod==1 &&
        !Sim->TestGasSplint(Collector->TrapVesselId,true,Result) && Vessel->ResetVessel());
    Sim->Profile=BeforeGas;
    UE_LOG(LogTemp,Display,TEXT("LAB_COLLECTOR_PASS sink isolation, range, practice, full jar vent, splint, restart"));
    Sim->SetMode(PriorMode);
    for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
        if (It->Kind==ELabToolKind::Colorimeter)
        {
            AimDown(It->Body->Bounds.Origin);
            LAB_BENCH_VERIFY(Trace()==*It);
            OpenGuide();
            LAB_BENCH_VERIFY(MenuOpen() && Menu->ActiveLesson()==17);
            OpenMenu=Menu;
            OpenMenu->OnPreviewKeyDown(FGeometry(),Esc);
            LAB_BENCH_VERIFY(!MenuOpen() && !GetWorld()->IsPaused());
            UE_LOG(LogTemp,Display,TEXT("LAB_CONTEXT_PASS colorimeter, guided step, legacy binding, rebind, Esc, shop paging"));
            break;
        }
    UE_LOG(LogTemp,Display,TEXT("LAB_TUTORIAL_PASS five steps, cap, flat placement and unsupported edge"));
    UE_LOG(LogTemp,Display,TEXT("LAB_BENCH_PASS caps, vessel target, stock, drops, hood, shower, rebind, pause and Esc"));
    return true;
#undef LAB_BENCH_VERIFY
}

bool ALabChemistCharacter::InstrumentTest()
{
#define LAB_INSTRUMENT_VERIFY(expr) if (!(expr)) { UE_LOG(LogTemp,Error,TEXT("Instrument check failed: %hs"),#expr); return false; }
    auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    ALabStationActor* Scale = nullptr;
    ALabStationActor* Plate = nullptr;
    for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
    {
        if (It->StationKind == ELabStationKind::AnalyticalScale) Scale = *It;
        if (It->StationKind == ELabStationKind::Hotplate) Plate = *It;
    }
    LAB_INSTRUMENT_VERIFY(Scale && Plate && Scale->HasDockedBoat() && Plate->HeatedVessel);
    auto* Boat = Scale->WeighingBoat.Get();
    auto* Cup = Plate->HeatedVessel.Get();
    Sim->SetMode(ELabMode::Synthesis);
    LAB_INSTRUMENT_VERIFY(Scale->IsLocked() && Plate->IsLocked() && !Plate->Interact(this));
    LAB_INSTRUMENT_VERIFY(!Sim->BuyEquipment(ELabEquipment::Hotplate));
    Sim->Profile.Credits = 150;
    LAB_INSTRUMENT_VERIFY(Sim->BuyEquipment(ELabEquipment::AnalyticalScale));
    LAB_INSTRUMENT_VERIFY(Sim->BuyEquipment(ELabEquipment::Hotplate));
    LAB_INSTRUMENT_VERIFY(!Sim->BuyEquipment(ELabEquipment::Hotplate) && Sim->Profile.Credits == 0);
    LAB_INSTRUMENT_VERIFY(Sim->LoadProfile() && !Scale->IsLocked() && !Plate->IsLocked());
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(Scale->ReadingGrams(),Boat->EmptyMassGrams,1.e-8));
    LAB_INSTRUMENT_VERIFY(Scale->Interact(this) && FMath::IsNearlyZero(Scale->ReadingGrams()));
    auto* Jar=StageSupply(TEXT("glucose"));
    LAB_INSTRUMENT_VERIFY(Jar && Jar->HasCap() && !Jar->bCapDetached);
    const auto AimAt = [this](const UStaticMeshComponent* Part,const FVector& Offset)
    {
        const FVector Target = Part->Bounds.Origin;
        Camera->SetWorldLocationAndRotation(Target + Offset,(-Offset).Rotation());
    };
    AimAt(Jar->Body,FVector(-28,0,9));
    LAB_INSTRUMENT_VERIFY(Trace() == Jar);
    Grab();
    LAB_INSTRUMENT_VERIFY(GetHeldTool() == Jar);
    AimAt(Boat->Body,FVector(-17,0,18));
    LAB_INSTRUMENT_VERIFY(ALabStationActor::ScaleAt(Trace()) == Scale);
    Dose(true);
    LAB_INSTRUMENT_VERIFY(Boat->Grams == 0);
    Uncap();
    Jar->Tick(.8f);
    Jar->Grams = .35;
    Inspect(true);
    Flow(FInputActionValue(1.f));
    Inspect(false);
    Dose(true);
    Dose(false);
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(Scale->ReadingGrams(),.351,1.e-8));
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(Sim->Available(Jar->Chemical),4.,1.e-8));
    Uncap();
    Camera->SetWorldLocationAndRotation(FVector(-100,140,150),FRotator::ZeroRotator);
    Grab();
    LAB_INSTRUMENT_VERIFY(Held==Jar);
    Camera->SetWorldLocationAndRotation(FVector(-48,45,150),FRotator(-90,0,0));
    Grab();
    LAB_INSTRUMENT_VERIFY(!Held);
    Jar->ResetTool();
    Jar=StageSupply(TEXT("glucose"));
    LAB_INSTRUMENT_VERIFY(Jar);
    AimAt(Boat->Body,FVector(-17,0,18));
    LAB_INSTRUMENT_VERIFY(Trace() == Boat);
    Grab();
    LAB_INSTRUMENT_VERIFY(GetHeldTool() == Boat && !Scale->HasDockedBoat());
    LAB_INSTRUMENT_VERIFY(Sim->Dose(Cup->VesselId,TEXT("water"),40));
    AimAt(Cup->Glass,FVector(-29,-11,19));
    LAB_INSTRUMENT_VERIFY(Trace() == Cup);
    Dose(true);
    Dose(false);
    LAB_INSTRUMENT_VERIFY(Boat->Grams == 0 && !Boat->StreamTarget.IsValid() && Sim->LoadProfile());
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(Sim->Available(Jar->Chemical),3.649,1.e-8));
    LAB_INSTRUMENT_VERIFY(Scale->DockBoat(Boat));
    Held->Footprint->SetVisibility(true);
    Held->Body->SetCollisionEnabled(PickupCollision);
    Held = nullptr;
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyZero(Scale->ReadingGrams()));

    AimAt(Plate->Body,FVector(-27,0,4));
    LAB_INSTRUMENT_VERIFY(Trace() == Plate);
    Flow(FInputActionValue(2.f));
    Grab();
    Dose(true);
    Dose(false);
    LAB_INSTRUMENT_VERIFY(Plate->SetpointC() == 55. && Plate->IsHeating() && Plate->IsStirring());
    Cup->Tick(1);
    LAB_INSTRUMENT_VERIFY(Cup->Visual.TemperatureC > Sim->AmbientC && Cup->Visual.SolidVolumeLitres > 0);
    Sim->Profile.bReducedMotion = true;
    const FQuat Before = Plate->StirBar->GetRelativeRotation().Quaternion();
    Cup->Tick(40);
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(Cup->Visual.TemperatureC,55.,1.e-6) &&
        Plate->StirBar->GetRelativeRotation().Quaternion().Equals(Before) && Cup->Visual.SolidVolumeLitres < 1.e-9);
    LAB_INSTRUMENT_VERIFY(Cup->ResetVessel() && !Plate->IsHeating() && !Plate->IsStirring());

    TSet<int32> Slots;
    for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
    {
        if (It->RackNumber == 0) continue;
        const int32 Id = It->VesselId;
        FLabVisual Tube;
        LAB_INSTRUMENT_VERIFY(It->CapacityMl == 20. && Sim->Step(Id,0,Tube) && Tube.LiquidVolumeLitres == 0);
        LAB_INSTRUMENT_VERIFY(Sim->Dose(Id,TEXT("water"),20.) && !Sim->Dose(Id,TEXT("water"),.05));
        LAB_INSTRUMENT_VERIFY(Sim->Step(Id,0,Tube) && FMath::IsNearlyEqual(Tube.LiquidVolumeLitres,.02,1.e-10));
        Slots.Add(It->RackNumber);
    }
    LAB_INSTRUMENT_VERIFY(Slots.Num() == 4 && Sim->Profile.Health == 100);
    ALabVesselActor* Cylinder = nullptr;
    ALabDirectToolActor *Pipette=nullptr, *Thermometer=nullptr, *Rod=nullptr, *Meter=nullptr, *Funnel=nullptr;
    for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
        if (It->CapacityMl==100) Cylinder = *It;
    for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
    {
        if (It->Kind==ELabToolKind::TransferPipette) Pipette=*It;
        if (It->Kind==ELabToolKind::Thermometer) Thermometer=*It;
        if (It->Kind==ELabToolKind::GlassRod) Rod=*It;
        if (It->Kind==ELabToolKind::Colorimeter) Meter=*It;
        if (It->Kind==ELabToolKind::FilterFunnel) Funnel=*It;
    }
    LAB_INSTRUMENT_VERIFY(Cylinder && Pipette && Thermometer && Rod && Meter && Funnel);
    LAB_INSTRUMENT_VERIFY(Sim->Dose(Cylinder->VesselId,TEXT("water"),100));
    Cylinder->Tick(.01f);
    Pipette->Use(Cylinder,0,true);
    LAB_INSTRUMENT_VERIFY(!Pipette->FilterSource.IsValid());
    Sim->Profile.Credits = 120;
    LAB_INSTRUMENT_VERIFY(Sim->BuyEquipment(ELabEquipment::TransferPipette) &&
        Sim->BuyEquipment(ELabEquipment::Colorimeter) && Sim->LoadProfile() && Sim->Profile.Credits==0);
    for (auto* Tool : {Pipette,Funnel})
    {
        Tool->Use(Cylinder,0,true);
        LAB_INSTRUMENT_VERIFY(Tool->FilterSource.Get()==Cylinder);
        Tool->Use(Cup,0,true);
        LAB_INSTRUMENT_VERIFY(!Tool->FilterSource.IsValid());
    }
    Cylinder->Tick(.01f);
    Cup->Tick(.01f);
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(Cylinder->Visual.LiquidVolumeLitres,.09,1.e-8) &&
                          FMath::IsNearlyEqual(Cup->Visual.LiquidVolumeLitres,.01,1.e-8));
    Thermometer->Use(Cup,.05f,true);
    LAB_INSTRUMENT_VERIFY(Thermometer->Reading==Cup->Visual.TemperatureC);
    Rod->Use(Cup,.05f,true);
    LAB_INSTRUMENT_VERIFY(Cup->ManualStirTime>0);
    LAB_INSTRUMENT_VERIFY(!Sim->Dose(Cup->VesselId,TEXT("CuSO4"),1));
    LAB_INSTRUMENT_VERIFY(Sim->AddReagent(Cup->VesselId,TEXT("CuSO4"),.16));
    Cup->Tick(.25f);
    Meter->Use(Cup,.05f,true);
    LAB_INSTRUMENT_VERIFY(Cup->ManualStirTime==0 && Sim->LastReading.R>0);
    LAB_INSTRUMENT_VERIFY(Cup->ResetVessel() && Cylinder->ResetVessel());
    UE_LOG(LogTemp,Display,TEXT("LAB_ASSAY_PASS calibrated pipette, filter, cylinder, rod, thermometer and colorimeter"));
    int32 Drawers = 0, BlockedDrawers = 0;
    ALabStationActor* Desk = nullptr;
    ALabStationActor* Locker = nullptr;
    ALabStationActor* Stand = nullptr;
    ALabStationActor* Scope = nullptr;
    ALabStationActor* Door = nullptr;
    ALabStationActor* Still = nullptr;
    for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
    {
        if (It->StationKind == ELabStationKind::ContractDesk) Desk = *It;
        if (It->StationKind == ELabStationKind::Locker) Locker = *It;
        if (It->StationKind == ELabStationKind::FilterStand) Stand = *It;
        if (It->StationKind == ELabStationKind::Microscope) Scope = *It;
        if (It->StationKind == ELabStationKind::TerraceDoor) Door = *It;
        if (It->StationKind == ELabStationKind::Distiller) Still = *It;
        if (It->StationKind != ELabStationKind::Drawer) continue;
        const FVector Closed = It->GetActorLocation();
        const FVector Handle = Closed + It->GetActorForwardVector()*5.5 + FVector(0,0,19);
        const FVector View = Handle + It->GetActorForwardVector()*74 + FVector(0,0,155-Handle.Z);
        Camera->SetWorldLocationAndRotation(View,(Handle-View).Rotation());
        if (Trace()!=*It)
        {
            UE_LOG(LogTemp,Error,TEXT("Drawer at %s blocked by %s"),*Closed.ToString(),*GetNameSafe(Trace()));
            ++BlockedDrawers;
        }
        It->SlideDrawer(2);
        It->Tick(.2f);
        LAB_INSTRUMENT_VERIFY(!It->IsOpen() && It->GetActorLocation().Equals(Closed+It->GetActorForwardVector()*14.,.01));
        LAB_INSTRUMENT_VERIFY(It->Interact(this));
        It->Tick(.5f);
        LAB_INSTRUMENT_VERIFY(It->GetActorLocation().Equals(Closed+It->GetActorForwardVector()*35.,.01));
        if (!Drawers)
        {
            const FTransform Home = Jar->GetActorTransform();
            LAB_INSTRUMENT_VERIFY(It->Store(Jar,Home) && It->Contents()==Jar && !It->Store(Jar,Home));
            const FVector OpenPosition = Jar->GetActorLocation();
            LAB_INSTRUMENT_VERIFY(It->Interact(this));
            It->Tick(.5f);
            LAB_INSTRUMENT_VERIFY(!It->Contents() && Jar->Body->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            LAB_INSTRUMENT_VERIFY(It->Interact(this));
            It->Tick(.5f);
            LAB_INSTRUMENT_VERIFY(It->Contents()==Jar && Jar->GetActorLocation().Equals(OpenPosition,.01));
            Jar->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            Jar->SetActorTransform(Home);
            LAB_INSTRUMENT_VERIFY(!It->Contents());
        }
        LAB_INSTRUMENT_VERIFY(It->Interact(this));
        It->Tick(.5f);
        LAB_INSTRUMENT_VERIFY(It->GetActorLocation().Equals(Closed,.01));
        ++Drawers;
    }
    LAB_INSTRUMENT_VERIFY(Drawers==126 && BlockedDrawers==0 && Desk && Locker);
    for (auto* Panel : {Desk,Locker})
    {
        AimAt(Panel->Body,Panel->GetActorForwardVector()*65.);
        LAB_INSTRUMENT_VERIFY(Trace()==Panel);
        Grab();
        LAB_INSTRUMENT_VERIFY(MenuOpen());
        ToggleMenu();
    }
    LAB_INSTRUMENT_VERIFY(Stand && Scope && Stand->Filtrate && !Stand->Filtrate->IsContractVessel());
    LAB_INSTRUMENT_VERIFY(!Held && Scope->IsLocked() && !Scope->Interact(this));
    LAB_INSTRUMENT_VERIFY(Sim->StartContractOnVessel(Cup->VesselId,TEXT("chalk-filter")));
    Cup->Tick(.05f);
    AimAt(Funnel->Body,FVector(43,0,32));
    LAB_INSTRUMENT_VERIFY(Trace()==Funnel);
    Grab();
    LAB_INSTRUMENT_VERIFY(Held==Funnel);
    Held->Use(Cup,.05f,true);
    LAB_INSTRUMENT_VERIFY(Held->FilterSource.Get()==Cup);
    AimAt(Stand->Body,FVector(68,0,39));
    LAB_INSTRUMENT_VERIFY(Trace()==Stand || Trace()==Stand->Filtrate);
    Grab();
    Stand->Tick(.1f);
    LAB_INSTRUMENT_VERIFY(Sim->ResidueGrams>.49 && Sim->ResidueGrams<.51 && Stand->PilotLight->IsVisible());
    LAB_INSTRUMENT_VERIFY(Sim->ContractVessel==Sim->DishId && Sim->Residue.PrecipitateMorphology>0);
    double Predicted, Purity;
    LAB_INSTRUMENT_VERIFY(Sim->Preview(Predicted,Purity) && Predicted==100 && Purity==1);
    Camera->SetWorldRotation(FRotator(88,0,0));
    Grab();
    LAB_INSTRUMENT_VERIFY(Held==Funnel);
    Camera->SetWorldLocationAndRotation(FVector(-48,45,150),FRotator(-90,0,0));
    Grab();
    LAB_INSTRUMENT_VERIFY(!Held);
    Funnel->ResetTool();
    Sim->Profile.Credits = 65;
    LAB_INSTRUMENT_VERIFY(Sim->BuyEquipment(ELabEquipment::Microscope) && Sim->LoadProfile() && !Scope->IsLocked());
    AimAt(Scope->Body,FVector(-63,0,37));
    LAB_INSTRUMENT_VERIFY(Trace()==Scope);
    Grab();
    LAB_INSTRUMENT_VERIFY(MenuOpen());
    ToggleMenu();
    LAB_INSTRUMENT_VERIFY(Stand->ClearFilter() && !Sim->ResidueGrams && !Stand->PilotLight->IsVisible());
    LAB_INSTRUMENT_VERIFY(!Scope->Interact(this) && Stand->Filtrate->ResetVessel());
    UE_LOG(LogTemp,Display,TEXT("LAB_FILTER_PASS ring stand, watch glass, transfer, microscope and cleaning"));
    LAB_INSTRUMENT_VERIFY(Still && Still->IsLocked() && Still->Boiler && Still->Condensate &&
        Still->Boiler->VesselId==Sim->DistillerFeed && Still->Condensate->VesselId==Sim->DistillerReceiver);
    LAB_INSTRUMENT_VERIFY(!Still->Interact(this) && !Sim->bDistilling);
    Sim->Profile.Credits = 115;
    LAB_INSTRUMENT_VERIFY(Sim->BuyEquipment(ELabEquipment::Distiller) && Sim->LoadProfile() && !Still->IsLocked());
    LAB_INSTRUMENT_VERIFY(Sim->StartContractOnVessel(Sim->DistillerFeed,TEXT("brine-recovery")));
    Still->Boiler->Tick(.02f);
    AimAt(Still->Boiler->Glass,FVector(0,-72,42));
    LAB_INSTRUMENT_VERIFY(Trace()==Still->Boiler || Trace()==Still);
    Still->AdjustSetpoint(5);
    LAB_INSTRUMENT_VERIFY(Sim->CollectGoalMl==50);
    Grab();
    LAB_INSTRUMENT_VERIFY(Sim->bDistilling);
    Still->Tick(1);
    LAB_INSTRUMENT_VERIFY(Sim->CollectedMl==5 && Still->PilotLight->IsVisible());
    LAB_INSTRUMENT_VERIFY(Still->Interact(this) && !Sim->bDistilling);
    Still->Tick(.2f);
    LAB_INSTRUMENT_VERIFY(Sim->CollectedMl==5 && Still->Interact(this));
    for (int32 I=0; I<90; ++I) Still->Tick(.1f);
    LAB_INSTRUMENT_VERIFY(!Sim->bDistilling && FMath::IsNearlyEqual(Sim->CollectedMl,50.,.00001));
    Still->Boiler->Tick(.02f);
    Still->Condensate->Tick(.02f);
    LAB_INSTRUMENT_VERIFY(Sim->Preview(Predicted,Purity) && Predicted==100 && Purity==1);
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(Still->Condensate->Visual.LiquidVolumeLitres,.05,1.e-6));
    LAB_INSTRUMENT_VERIFY(Still->Boiler->ResetVessel() && Still->Condensate->ResetVessel() && !Sim->CollectedMl);
    UE_LOG(LogTemp,Display,TEXT("LAB_DISTILL_PASS purchase, reload, pause, 50 mL and assay"));
    ALabStationActor* Mortar = nullptr;
    ALabDirectToolActor* Spoon = nullptr;
    ALabDirectToolActor* Brush = nullptr;
    for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
        if (It->StationKind==ELabStationKind::Mortar) Mortar=*It;
    for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
    {
        if (It->Kind==ELabToolKind::PowderSpatula) Spoon=*It;
        if (It->Kind==ELabToolKind::TubeBrush) Brush=*It;
    }
    LAB_INSTRUMENT_VERIFY(Mortar && Spoon && Brush && Mortar->IsLocked() && !Mortar->Interact(this));
    Sim->Profile.Credits=35;
    LAB_INSTRUMENT_VERIFY(Sim->BuyEquipment(ELabEquipment::Mortar) && Sim->LoadProfile() && !Mortar->IsLocked());
    LAB_INSTRUMENT_VERIFY(Sim->StartContractOnVessel(Cup->VesselId,TEXT("fine-glucose")));
    AimAt(Spoon->Body,FVector(0,-55,46));
    LAB_INSTRUMENT_VERIFY(Trace()==Spoon);
    Grab();
    LAB_INSTRUMENT_VERIFY(Held==Spoon && !Spoon->Grams);
    if (Jar->bCapDetached) Jar->ToggleCap();
    LAB_INSTRUMENT_VERIFY(!Spoon->Scoop(Jar,this));
    Jar->ToggleCap();
    Spoon->Flow=1.8f;
    LAB_INSTRUMENT_VERIFY(Spoon->Scoop(Jar,this) && !Spoon->Scoop(Jar,this) && !Spoon->bMilled);
    LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(Sim->Available(Jar->Chemical),3.649,1.e-8));
    Jar->ToggleCap();
    AimAt(Mortar->Body,FVector(0,-53,38));
    LAB_INSTRUMENT_VERIFY(Trace()==Mortar);
    Grab();
    LAB_INSTRUMENT_VERIFY(Spoon->bMilled && Held==Spoon);
    Mortar->Tick(.1f);
    Mortar->Tick(1.f);
    LAB_INSTRUMENT_VERIFY(!Mortar->PilotLight->IsVisible());
    Spoon->Use(Cup,.01f,true);
    Spoon->StopUse();
    LAB_INSTRUMENT_VERIFY(!Spoon->bMilled && !Spoon->Grams && Sim->LoadProfile() &&
        FMath::IsNearlyEqual(Sim->Available(Jar->Chemical),1.849,1.e-8));
    LAB_INSTRUMENT_VERIFY(Sim->Step(Cup->VesselId,25,Cup->Visual));
    LAB_INSTRUMENT_VERIFY(Sim->Preview(Predicted,Purity) && Predicted==100);
    Camera->SetWorldRotation(FRotator(88,0,0));
    Grab();
    LAB_INSTRUMENT_VERIFY(Held==Spoon);
    Camera->SetWorldLocationAndRotation(FVector(-48,45,150),FRotator(-90,0,0));
    Grab();
    LAB_INSTRUMENT_VERIFY(!Held && Cup->ResetVessel());
    Spoon->ResetTool();
    for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
        if (It->RackNumber==1) Brush->Use(*It,0,true);
    for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
    {
        if (!It->RackNumber) continue;
        It->Tick(.01f);
        LAB_INSTRUMENT_VERIFY(FMath::IsNearlyEqual(It->Visual.LiquidVolumeLitres,It->RackNumber==1 ? 0. : .02,1.e-8));
    }
    UE_LOG(LogTemp,Display,TEXT("LAB_POWDER_PASS capped jar, scoopula, mill, consume once, tube brush"));
    LAB_INSTRUMENT_VERIFY(Door && !Door->IsOpen());
    const FVector Inside(605,300,100), Threshold(724,300,100), Outside(930,300,100);
    SetActorLocation(Inside,false,nullptr,ETeleportType::TeleportPhysics);
    FHitResult DoorHit;
    SetActorLocation(Outside,true,&DoorHit);
    LAB_INSTRUMENT_VERIFY(DoorHit.bBlockingHit && DoorHit.GetActor()==Door);
    AimAt(Door->Body,FVector(-108,0,28));
    LAB_INSTRUMENT_VERIFY(Trace()==Door);
    Grab();
    Door->Tick(1.f);
    LAB_INSTRUMENT_VERIFY(Door->IsOpen());
    SetActorLocation(Threshold,true,&DoorHit);
    LAB_INSTRUMENT_VERIFY(GetActorLocation().Equals(Threshold,.2));
    LAB_INSTRUMENT_VERIFY(Door->Interact(this));
    Door->Tick(1.f);
    LAB_INSTRUMENT_VERIFY(Door->IsOpen());
    SetActorLocation(Outside,true,&DoorHit);
    LAB_INSTRUMENT_VERIFY(GetActorLocation().Equals(Outside,.2));
    SetActorLocation(FVector(1230,300,100),true,&DoorHit);
    LAB_INSTRUMENT_VERIFY(DoorHit.bBlockingHit && GetActorLocation().X>1050 && GetActorLocation().X<1172);
    LAB_INSTRUMENT_VERIFY(Door->Interact(this));
    Door->Tick(1.f);
    LAB_INSTRUMENT_VERIFY(!Door->IsOpen());
    const bool ReducedBefore = Sim->Profile.bReducedMotion;
    Sim->Profile.bReducedMotion = true;
    LAB_INSTRUMENT_VERIFY(Door->Interact(this));
    Door->Tick(.001f);
    Sim->Profile.bReducedMotion = ReducedBefore;
    SetActorLocation(Inside,true,&DoorHit);
    LAB_INSTRUMENT_VERIFY(GetActorLocation().Equals(Inside,.2));
    AimAt(Funnel->Body,FVector(43,0,32));
    Grab();
    LAB_INSTRUMENT_VERIFY(Held==Funnel);
    RestartLab();
    LAB_INSTRUMENT_VERIFY(!Held && !Door->IsOpen() && Scale->HasDockedBoat() &&
        GetActorLocation().Equals(RoundStart.GetLocation(),.2) && Funnel->Body->IsCollisionEnabled());
    UE_LOG(LogTemp,Display,TEXT("LAB_TERRACE_PASS closed, open, obstruction, railing, return, reduced motion, restart"));
    UE_LOG(LogTemp,Display,TEXT("LAB_CABINETS_PASS 126 drawers, close with contents, reopen, PC and locker input"));
    UE_LOG(LogTemp,Display,TEXT("LAB_INSTRUMENTS_PASS purchase, reload, tare, capped jar, fine mass, single transfer, thermostat, motion, rack capacity"));
    return true;
#undef LAB_INSTRUMENT_VERIFY
}

// Standalone game only. No level edits or persistent simulation changes.
// Use live Slate delegates, the simulation API and the same HUD as gameplay.
// All fixture state belongs to the disposable review profile.
void ALabChemistCharacter::Phase3Frame()
{
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    auto* PC=CastChecked<APlayerController>(GetController());
    const FVector EyePoint(-131,-65,157);
    const FVector Target=FVector(0,0,104);
    Camera->SetWorldLocationAndRotation(EyePoint,(Target-EyePoint).Rotation());
    Camera->SetFieldOfView(80.f);
    Focus=Trace();
    if (ReviewFrames) return;
    ReviewHoldUntil=FPlatformTime::Seconds()+.6;
    const FString Job=TEXT("golden-rain");
    FLabVisual Snapshot;
    bool Ok=true;
    switch (ReviewShot)
    {
        case 80:
            if (Menu) ToggleMenu();
            bInLobby=false;
            Sim->SetMode(ELabMode::Synthesis);
            Sim->Profile.Credits=270;
            for (int32 Slot=0;Slot<5;++Slot) Ok &= Sim->ChangeGear(Slot) && Sim->ChangeGear(Slot);
            Sim->Notices.Reset();
            ToggleMenu();
            Menu->ShowCategory(3);
            Ok &= Menu->CardCount()==34;
            break;
        case 81:
            Ok=TypeInSearch(Menu.ToSharedRef(),TEXT("CaCl2")) && Menu->CardCount()==1 && Menu->TestClickCard(0);
            Menu->Packs=2;
            Menu->ShowDetail();
            break;
        case 82:
            Ok=TypeInSearch(Menu.ToSharedRef(),TEXT(""));
            Menu->ShowShop(true);
            Ok &= Menu->TestClickCard(0) && Menu->TestClickPurchase() && Sim->Profile.bAnalyticalScale;
            break;
        case 83:
            Ok=Menu->TestClickCard(5) && !Menu->TestClickPurchase() && !Sim->Profile.bDistiller;
            break;
        case 84:
            Menu->ShowPage(ELabPage::Career);
            Ok=Menu->ChosenJob==Job || Menu->TestTaskRow(Job);
            break;
        case 85:
            Ok=Menu->TestTaskRow(Job,true) && Sim->HasPendingContract();
            Sim->Notices.Reset();
            ToggleMenu();
            break;
        case 86:
            Ok=Sim->Dispense(Sim->ContractVessel,TEXT("potassium-iodide"),3.35,true) &&
                Sim->Step(Sim->ContractVessel,.05,Snapshot);
            ToggleMenu();
            Menu->ShowPage(ELabPage::Career);
            Menu->SubmitSample();
            Ok &= Menu->bShowResult && Sim->LastSubmission.Success;
            break;
        case 87:
            Menu->bShowResult=false;
            Menu->StartJob(TEXT("glucose-standard"),false,false);
            Menu->SubmitSample();
            Ok=Menu->bShowResult && !Sim->LastSubmission.Success;
            break;
        case 88:
        {
            Sim->CancelContract();
            // Two independent reactions give a real list and a real last observation.
            const int32 TestId=Sim->CreateVessel(250.);
            Ok=TestId!=INDEX_NONE && Sim->Dose(TestId,TEXT("water"),50) &&
                Sim->AddReagent(TestId,TEXT("CaO"),.25) && Sim->Step(TestId,.05,Snapshot);
            if (TestId!=INDEX_NONE) Sim->ReleaseVessel(TestId);
            Menu->bShowResult=false;
            Menu->ShowPage(ELabPage::Journal);
            auto Match=Sim->Profile.Journal.FindByPredicate([](const FString& Raw){return Raw.Contains(TEXT("PbI2"));});
            Ok &= Match!=nullptr;
            if (Match) { Menu->SelectedReaction=*Match; Menu->Observation(); }
            break;
        }
        case 89:
            Ok=Sim->ToggleFavorite(Menu->SelectedReaction);
            Menu->bFavorites=true;
            Menu->Refresh();
            Ok &= TypeInSearch(Menu.ToSharedRef(),TEXT("PbI2")) && !Menu->SelectedReaction.IsEmpty();
            break;
        case 90:
            Menu->ShowPage(ELabPage::Achievements);
            break;
        case 91:
            Ok=Sim->Notices.ContainsByPredicate([](const FLabNotice& N){return N.Kind==ELabNotice::Achievement;});
            ToggleMenu();
            break;
        case 92:
            ToggleMenu();
            Menu->ShowLesson(5);
            break;
        case 93:
            Ok=ApplyCustomKeybind(TEXT("Grab"),EKeys::F);
            Menu->ShowLesson(1);
            break;
        case 94:
            Ok=StartPractice(1);
            ToggleMenu();
            if (PracticeBottle.IsValid()) PickUpTool(PracticeBottle.Get());
            Ok &= Held && Held->Chemical==TEXT("water");
            break;
        case 95:
            Sim->EndGuidance(false);
            PracticeStep=INDEX_NONE;
            RestartLab();
            ToggleMenu();
            Menu->ShowPage(ELabPage::Career);
            Menu->StartJob(Job,false,false);
            Ok=Menu->TestTaskRow(Job,true) && Menu->bConfirmCancel && Sim->HasPendingContract();
            break;
    }
    PC->SetPause(false);
    UE_LOG(LogTemp,Display,TEXT("LAB_PHASE3_FRAME %d %s"),ReviewShot+1,Ok ? TEXT("PASS") : TEXT("FAIL"));
}

void ALabChemistCharacter::ReviewFrame()
{
    static const TCHAR* Names[] = { TEXT("01_Lab_Overview"), TEXT("02_Bench_Glassware_Labels"),
        TEXT("03_Reaction_Color_Plume_Flame"), TEXT("04_FPS_Hands_View"), TEXT("05_HUD_And_Menu"), TEXT("06_Menu_Open"),
        TEXT("07_Lobby"), TEXT("08_Journal"), TEXT("09_Achievements"), TEXT("10_Shop"), TEXT("11_Career"),
        TEXT("12_Supply_Jars"), TEXT("13_Career_HUD"), TEXT("14_Evacuation"),
        TEXT("15_Stopcock_Closed"), TEXT("16_Stopcock_Open"), TEXT("17_Analytical_Scale"),
        TEXT("18_Magnetic_Hotplate"), TEXT("19_Test_Tube_Rack"), TEXT("20_Equipment_Shop"),
        TEXT("21_Weighing_Boat_In_Hand"), TEXT("22_Alpine_Day"), TEXT("23_Alpine_Night"),
        TEXT("24_Drawers"), TEXT("25_Terminal"), TEXT("26_Prints"), TEXT("27_LabPC"), TEXT("28_OffDuty"), TEXT("29_Evening"), TEXT("30_AnalysisBench"), TEXT("31_PrecisionTools"), TEXT("32_Incident"), TEXT("33_FilterStation"),
        TEXT("34_Gravity_Filter"), TEXT("35_Microscope"), TEXT("36_Terrace_Door"),
        TEXT("37_Terrace_Day"), TEXT("38_Terrace_Dusk"), TEXT("39_Terrace_Night"),
        TEXT("40_Condenser"), TEXT("41_Recovery_Assay"), TEXT("42_Powder_Bench"), TEXT("43_Title"),
        TEXT("44_Tutorial"), TEXT("45_Controls"), TEXT("46_Audio"), TEXT("47_Practice"), TEXT("48_Protection"),
        TEXT("49_Branches"), TEXT("50_Active_Task"), TEXT("51_Find_Water"), TEXT("52_Uncap"),
        TEXT("53_Pour"), TEXT("54_Composition"), TEXT("55_Place"), TEXT("56_Completed"),
        TEXT("57_Lesson_02"), TEXT("58_Lesson_03"), TEXT("59_Lesson_04"), TEXT("60_Lesson_05"),
        TEXT("61_Lesson_06"), TEXT("62_Lesson_07"), TEXT("63_Lesson_08"), TEXT("64_Lesson_09"),
        TEXT("65_Lesson_10"), TEXT("66_Lesson_11"), TEXT("67_Lesson_12"), TEXT("68_Lesson_13"),
        TEXT("69_Lesson_14"), TEXT("70_Lesson_15"), TEXT("71_Product_Closeup"),
        TEXT("72_Reagent_Closeup"), TEXT("73_PPE_Closeup"),
        TEXT("74_Lesson_16"), TEXT("75_Lesson_17"), TEXT("76_Lesson_18"),
        TEXT("77_Lesson_19"), TEXT("78_Lesson_20"), TEXT("79_Equipment_Last"), TEXT("80_Access"),
        TEXT("81_Shop_Overview"), TEXT("82_Shop_Detail_Search"),
        TEXT("83_Shop_Purchase_Owned"), TEXT("84_Shop_Insufficient"),
        TEXT("85_Career_Overview"), TEXT("86_Career_Active_Tracker"),
        TEXT("87_Career_Submit_Success"), TEXT("88_Career_Submit_Retry"),
        TEXT("89_Journal_Detail"), TEXT("90_Journal_Search_Fav"),
        TEXT("91_Achievements_Grid"), TEXT("92_Achievement_Toast"),
        TEXT("93_Tutorial_Lesson"), TEXT("94_Tutorial_Rebound_Keys"),
        TEXT("95_Tutorial_Practice"), TEXT("96_Notifications_Dialog"),
        TEXT("97_Cancel"),
        TEXT("98_Journal"),
        TEXT("99_Chapters"),
        TEXT("100_MultiIon"),
        TEXT("101_Dispatch"),
        TEXT("102_Submit"),
        TEXT("103_Grade"),
        TEXT("104_UV_Permanganate"),
        TEXT("105_UV_Complex"),
        TEXT("106_Titration"),
        TEXT("107_Cabinet"),
        TEXT("108_Tray"),
        TEXT("109_Red"),
        TEXT("110_Prussian"),
        TEXT("111_Extraction"),
        TEXT("112_Shop"), TEXT("113_Report"), TEXT("114_PartialGrade"), TEXT("115_LiveCurve") };
    if (FScreenshotRequest::IsScreenshotRequested()) return;
    if (FParse::Param(FCommandLine::Get(), TEXT("LabRealismReview")))
    {
        static const TCHAR* Shots[]={
            TEXT("01_Precipitate_Fall"),TEXT("02_Funnel_HighFlow_Pour"),
            TEXT("03_AlcoholLamp_And_ClampedTube"),TEXT("04_Gas_WaterDisplacement"),
            TEXT("05_Gas_AirDisplacement_NO2"),
            TEXT("06_CuSO4_Conc_Low_005M"),TEXT("07_CuSO4_Conc_Med_025M"),
            TEXT("08_CuSO4_Conc_High_100M"),
            TEXT("09_NO2_OpenAir_Onset"),TEXT("10_NO2_OpenAir_Developed"),
            TEXT("11_NO2_OpenAir_Dispersing")};
        if (ReviewShot>=int32(UE_ARRAY_COUNT(Shots))) { FPlatformMisc::RequestExit(false); return; }
        const bool Potato=FParse::Param(FCommandLine::Get(),TEXT("LabPotato"));
        auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
        auto* Flask=NearestVessel(FVector(0,0,95));
        ALabVesselActor* Tube=nullptr;
        ALabGasCollectorActor* Trap=nullptr;
        ALabDirectToolActor *Lamp=nullptr,*Clamp=nullptr,*Bottle=nullptr,*Funnel=nullptr,*Stopper=nullptr;
        for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
            if (It->RackNumber==1) { Tube=*It; break; }
        for (TActorIterator<ALabGasCollectorActor> It(GetWorld()); It; ++It) { Trap=*It; break; }
        for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
        {
            if (It->Kind==ELabToolKind::TestTubeClamp) Clamp=*It;
            if (It->Kind==ELabToolKind::AlcoholLamp) Lamp=*It;
            if (It->Kind==ELabToolKind::GasStopper) Stopper=*It;
            if (It->Kind==ELabToolKind::FilterFunnel) Funnel=*It;
        }
        Bottle=StageSupply(TEXT("water"));
        auto Fail=[&]()
        {
            UE_LOG(LogTemp,Error,TEXT("LAB_REALISM %s ok=0 frame=%d"),Shots[ReviewShot],ReviewFrames);
            FPlatformMisc::RequestExit(false);
        };
        if (!Flask || !Flask->bNarrowNeck || !Tube || !Trap || !Funnel || !Bottle || !Lamp || !Clamp || !Stopper)
        {
            Fail();
            return;
        }
        static double OpenAirStart=0.;
        static bool bOpenNo2Dosed=false;
        const bool ConcShot=ReviewShot>=5 && ReviewShot<=7;
        const bool OpenNo2Shot=ReviewShot>=8 && ReviewShot<=10;
        if (!ReviewFrames)
        {
            Camera->bUsePawnControlRotation=false;
            Arms->SetVisibility(false);
            if (!ReviewShot)
            {
                OpenAirStart=0.;
                bOpenNo2Dosed=false;
                GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>()->ApplyTier(
                    Potato ? ELabGraphicsTier::PotatoDX11_iGPU : ELabGraphicsTier::High_Lumen);
                Lab->SetMode(ELabMode::ChaosSandbox);
                bReducedMotion=Lab->Profile.bReducedMotion=false;
                Lab->SolarHour=10.;
            }
            const int32 Id=Flask->VesselId;
            bool Ready=true;
            if (ReviewShot==0)
            {
                Ready=Flask->ResetVessel() && Lab->Dose(Id,TEXT("water"),144.) &&
                    Lab->AddReagent(Id,TEXT("lead-nitrate"),3.312) && Lab->AddReagent(Id,TEXT("potassium-iodide"),3.32);
            }
            else if (ReviewShot==1)
            {
                Ready=Flask->ResetVessel() && Lab->Dose(Id,TEXT("water"),60.) && Funnel->MountOn(Flask);
                Bottle->Footprint->SetVisibility(false);
                if (!Bottle->bCapDetached) Bottle->ToggleCap();
                Bottle->Flow=32.f;
                Bottle->SetActorRotation(FQuat(FVector::ForwardVector,FMath::DegreesToRadians(102.)));
                Bottle->AddActorWorldOffset(Funnel->FunnelMouth()+FVector(0,4.,10.)-Bottle->OutletPosition(false));
            }
            else if (ReviewShot==2)
            {
                Ready=Flask->ResetVessel();
                Bottle->ResetTool();
                if (!Lamp->bCapDetached) Lamp->ToggleCap();
                Clamp->Footprint->SetVisibility(false);
                Ready=Ready && Lamp->CapClear() && Tube->ResetVessel() &&
                    Lab->Dose(Tube->VesselId,TEXT("water"),7.) &&
                    Lab->AddReagent(Tube->VesselId,TEXT("copper-sulfate"),1.11727) && Clamp->ClampTube(Tube);
                if (Ready)
                {
                    const FVector Jaw=Clamp->Body->GetSocketTransform(TEXT("tube"),RTS_Component).GetLocation();
                    Clamp->SetActorRotation(FRotator(0.,-Jaw.Rotation().Yaw,0.));
                    Clamp->PositionTube(Lamp,false);
                }
            }
            else if (ReviewShot==3 || ReviewShot==4)
            {
                Ready=Flask->ResetVessel();
                if (ReviewShot==3)
                {
                    Clamp->ResetTool();
                    Lamp->ResetTool();
                }
                const bool Water=ReviewShot==3;
                if (Trap->CollectionMethod!=(Water ? 1 : 2)) Trap->CycleMethod(nullptr);
                Ready=Ready && Stopper->MountOn(Flask) && Trap->SourceVessel.Get()==Flask;
                if (Water)
                    Ready=Ready && Lab->Dose(Id,TEXT("HCl-1M"),12.) && Lab->AddReagent(Id,TEXT("Zn"),.4);
                else
                    Ready=Ready && Lab->Dose(Id,TEXT("nitric-acid"),10.) && Lab->AddReagent(Id,TEXT("Cu"),.24);
            }
            else if (ConcShot)
            {
                Focus=nullptr;
                Stopper->ResetTool();
                Trap->DisconnectSource();
                // Identical 120 mL total fill in the central flask: 0.05 M, 0.25 M, 1.00 M CuSO4.
                const double CopperG=ReviewShot==5 ? .95766 : ReviewShot==6 ? 4.7883 : 19.1532;
                Ready=Flask->ResetVessel() && Lab->Dose(Id,TEXT("water"),120.) &&
                    Lab->AddReagent(Id,TEXT("copper-sulfate"),CopperG);
            }
            else if (ReviewShot==8)
            {
                Focus=Flask;
                Stopper->ResetTool();
                Trap->DisconnectSource();
                Lab->bHoodOn=false;
                bOpenNo2Dosed=false;
                Ready=Flask->ResetVessel();
                // Force plume material & Niagara shader compilation before dosing NO2
                // so DX11 Potato does not decay the gas while shaders compile.
                if (Ready && Flask->Optics && Flask->Optics->PlumeMat)
                {
                    Flask->SetActorTickEnabled(false);
                    Flask->Optics->PlumeMat->SetScalarParameterValue(TEXT("GasPlumeOpacity"),.5f);
                    Flask->PlumeMesh->SetVisibility(true);
                    Flask->Plume->SetVariableFloat(TEXT("User.GasPlumeOpacity"),.5f);
                    Flask->Plume->SetVariableFloat(TEXT("User.EmissionHz"),26.f);
                    Flask->Plume->Activate(true);
                }
                OpenAirStart=GetWorld()->GetTimeSeconds();
            }
            else
            {
                Focus=Flask;
            }
            if (!Ready) { Fail(); return; }
            ReviewHoldUntil=OpenNo2Shot ? OpenAirStart+(ReviewShot==8 ? .20 : ReviewShot==9 ? .95 : 2.35) :
                GetWorld()->GetTimeSeconds()+(ReviewShot==0 ? 1.4 : ConcShot ? .45 : .85);
        }
        const float Dt=FMath::Clamp(GetWorld()->GetDeltaSeconds(),.001f,.05f);
        FVector Aim=Flask->Glass->Bounds.Origin;
        FVector Offset(-36.,-6.,5.);
        float Fov=47.f;
        if (ReviewShot==0) Flask->ManualStirTime=.2f;
        if (ReviewShot==1)
        {
            if (Flask->Visual.LiquidVolumeLitres>.18)
            {
                Lab->Reset(Flask->VesselId);
                Lab->Dose(Flask->VesselId,TEXT("water"),60.);
            }
            Bottle->Use(Flask,Dt,ReviewFrames==0);
            Bottle->UpdateStockSlosh(Dt,false);
            Bottle->UpdateStream(Flask,Dt,false);
            Aim=Funnel->FunnelMouth()+FVector(0,4.,-1.);
            Offset=FVector(-78.,-13.,21.);
            Fov=56.f;
        }
        if (ReviewShot==2)
        {
            Lamp->Use(Tube,Dt,ReviewFrames==0);
            Aim=Lamp->FlameMesh->Bounds.Origin+FVector(-2.,-3.,.5);
            Offset=FVector(-50.,13.,10.);
            Fov=58.f;
        }
        if (ReviewShot==3 || ReviewShot==4)
        {
            Aim=ReviewShot==3 ? (Trap->GasJar->Bounds.Origin+Flask->Glass->Bounds.Origin)*.5 :
                Trap->GasJar->Bounds.Origin;
            Offset=ReviewShot==3 ? FVector(-112.,-18.,44.) : FVector(-44.,-26.,18.);
            Fov=ReviewShot==3 ? 67.f : 55.f;
            if (ReviewShot==4) Focus=Trap;
        }
        if (ConcShot)
        {
            Aim=Flask->Glass->Bounds.Origin+FVector(0.,5.,-1.);
            Offset=FVector(-44.,-6.,10.);
            Fov=50.f;
        }
        if (OpenNo2Shot)
        {
            Aim=Flask->MouthPosition()+FVector(0.,0.,7.);
            Offset=FVector(-46.,38.,4.);
            Fov=56.f;
        }
        const FVector Eye=Aim+Offset;
        Camera->SetWorldLocationAndRotation(Eye,(Aim-Eye).Rotation());
        Camera->SetFieldOfView(Fov);
        ++ReviewFrames;
        if (ReviewShot==8 && !bOpenNo2Dosed)
        {
            // Keep plume components alive for a few frames until DX11 finishes compiling their shaders.
            if (Flask->Optics && Flask->Optics->PlumeMat)
            {
                Flask->Optics->PlumeMat->SetScalarParameterValue(TEXT("GasPlumeOpacity"),.5f);
                Flask->PlumeMesh->SetVisibility(true);
                if (!Flask->Plume->IsActive()) Flask->Plume->Activate(true);
            }
            if (ReviewFrames<12 || (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) ||
                FShaderPipelineCache::NumPrecompilesRemaining()>0)
                return;
            Flask->SetActorTickEnabled(true);
            if (!Lab->Dose(Flask->VesselId,TEXT("nitric-acid"),10.) ||
                !Lab->AddReagent(Flask->VesselId,TEXT("Cu"),.24))
            {
                Fail();
                return;
            }
            bOpenNo2Dosed=true;
            OpenAirStart=GetWorld()->GetTimeSeconds();
            ReviewHoldUntil=OpenAirStart+.20;
            ReviewFrames=1;
            return;
        }
        if ((GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) ||
            FShaderPipelineCache::NumPrecompilesRemaining()>0)
        {
            if (!OpenNo2Shot) ReviewHoldUntil=GetWorld()->GetTimeSeconds()+.4;
            return;
        }
        const int32 MinFrames=ReviewShot==8 ? 3 : 8;
        if (ReviewFrames<MinFrames || GetWorld()->GetTimeSeconds()<ReviewHoldUntil) return;
        bool Ok=false;
        switch (ReviewShot)
        {
        case 0: Ok=Flask->PrecipitateFall->IsActive() && Flask->Visual.PrecipitateHeightM>0; break;
        case 1: Ok=Flask->MountedFunnel.Get()==Funnel && Bottle->StreamMesh && Bottle->StreamMesh->IsVisible(); break;
        case 2:
        {
            FLinearColor Spectrum;
            float Intensity=0;
            Ok=Lamp->FlameMesh->IsVisible() && Clamp->ClampedTube.Get()==Tube && Tube->HeatTime>0 &&
                FMath::IsNearlyEqual(Tube->GetActorUpVector().Z,FMath::Sqrt(.5),.01) &&
                Lab->GetFlameColor(Tube->VesselId,Spectrum,Intensity) && Intensity>0;
            break;
        }
        case 3:
        case 4:
            Ok=Trap->GetCollectedMl()>0 && Trap->GetFormula()==(ReviewShot==3 ? TEXT("H2") : TEXT("NO2")) &&
                Trap->GasVolume->IsVisible() && Trap->GasVolume->GetMaterial(0) &&
                (ReviewShot==3 ? Trap->GasJar->GetUpVector().Z<-.99 : Trap->GasJar->GetUpVector().Z>.99);
            break;
        case 5:
        case 6:
        case 7:
            Ok=FMath::IsNearlyEqual(Flask->Visual.LiquidVolumeLitres,.120,1e-4) &&
                Flask->Fluid->IsVisible() && Flask->Visual.AbsorbanceRGB.R>0.f;
            break;
        default:
            Ok=!Flask->MountedStopper.IsValid() && Trap->GetCollectedMl()<=1e-6 &&
                ((Flask->Visual.HazardFlags & 1)!=0) && Flask->Visual.bGasExposure &&
                (ReviewShot==10 || (Flask->PlumeMesh->IsVisible() && Flask->Plume->IsActive()));
            break;
        }
        if (!Ok)
        {
            UE_LOG(LogTemp,Error,
                TEXT("LAB_REALISM_DIAG %s stopper=%d trap_ml=%.4f toxic=%d exp=%d plume_vis=%d niagara=%d op=%.4f vol=%.4f"),
                Shots[ReviewShot],int32(Flask->MountedStopper.IsValid()),Trap->GetCollectedMl(),
                int32((Flask->Visual.HazardFlags & 1)!=0),int32(Flask->Visual.bGasExposure),
                int32(Flask->PlumeMesh->IsVisible()),int32(Flask->Plume->IsActive()),
                Flask->Visual.GasPlumeOpacity,Flask->Visual.LiquidVolumeLitres);
            Fail();
            return;
        }
        const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../Reports/VisualReview")/
            (Potato ? TEXT("Phase7_RealismKit_dx11_1280x720_vi") : TEXT("Phase7_RealismKit_dx12_1920x1080_vi")));
        IFileManager::Get().MakeDirectory(*Folder,true);
        const bool ShowUi=(ReviewShot==4 || ReviewShot==9);
        FScreenshotRequest::RequestScreenshot(Folder/(FString(Shots[ReviewShot])+TEXT(".png")),ShowUi,false);
        const auto& Abs=Flask->Visual.AbsorbanceRGB;
        const auto& Trans=Flask->Optics->TransmissionRGB;
        const auto& PlumeRgb=Flask->Visual.GasPlumeRGB;
        UE_LOG(LogTemp,Display,
            TEXT("LAB_REALISM %s ok=1 gas=%s ml=%.2f vol=%.4f abs=%.4f,%.4f,%.4f trans=%.4f,%.4f,%.4f plume=%.4f plume_rgb=%.4f,%.4f,%.4f plume_vis=%d niagara=%d stopper=%d toxic=%d exposure=%d"),
            Shots[ReviewShot],*Trap->GetFormula(),Trap->GetCollectedMl(),Flask->Visual.LiquidVolumeLitres,
            Abs.R,Abs.G,Abs.B,Trans.R,Trans.G,Trans.B,Flask->Visual.GasPlumeOpacity,
            PlumeRgb.R,PlumeRgb.G,PlumeRgb.B,
            int32(Flask->PlumeMesh->IsVisible()),int32(Flask->Plume->IsActive()),
            int32(Flask->MountedStopper.IsValid()),int32((Flask->Visual.HazardFlags & 1)!=0),
            int32(Flask->Visual.bGasExposure));
        ++ReviewShot;
        ReviewFrames=0;
        return;
    }
    static const bool Four=FParse::Param(FCommandLine::Get(),TEXT("LabPhaseFourReview"));
    static const bool Languages=Four && FParse::Param(FCommandLine::Get(),TEXT("LabPhaseFourLanguages"));
    static const TCHAR* Codes[]={TEXT("en"),TEXT("vi"),TEXT("zh-Hans"),TEXT("ja"),TEXT("ko"),TEXT("de"),
        TEXT("fr"),TEXT("es"),TEXT("pt-BR"),TEXT("ru"),TEXT("pl"),TEXT("tr")};
    static const bool Three=FParse::Param(FCommandLine::Get(),TEXT("LabPhaseThreeReview"));
    static const bool Benchmark = FParse::Param(FCommandLine::Get(),TEXT("LabHighBenchmark"));
    if (Benchmark && ReviewShot >= 5)
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    // First use of an RHI may still be compiling individual materials.
    // Let UE keep ticking instead of recording an incomplete scene.
    static const bool BenchOnly = FParse::Param(FCommandLine::Get(),TEXT("LabBenchReview"));
    const bool WaitForShaders = Four || ReviewShot < 3 || (BenchOnly && ReviewShot == FirstBenchReviewShot) || ReviewShot == 42 ||
        ReviewShot == 17 || ReviewShot == 18;
    if (WaitForShaders && ReviewFrames >= 1 &&
        ((GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) ||
         FShaderPipelineCache::NumPrecompilesRemaining() > 0)) return;
    if (FParse::Param(FCommandLine::Get(),TEXT("LabPlayability")))
    {
        static const bool Cards=FParse::Param(FCommandLine::Get(),TEXT("LabWaveCards"));
        static const TCHAR* CardNames[]={TEXT("Scene_Career"),TEXT("Scene_Special"),
            TEXT("Scene_Endless"),TEXT("Scene_Training")};
        static const TCHAR* Shots[]={
            TEXT("01_Room_Day_Lighting"),TEXT("02_Room_Evening_Sink"),TEXT("03_FPS_Hands_Idle"),
            TEXT("04_FPS_Hold_Bottle"),TEXT("05_FPS_Hold_Bunsen"),TEXT("06_Pour_Stream_Liquid"),
            TEXT("07_Focus_Outline_Drawer_And_Sink"),TEXT("08_Focus_Outline_Flask_CloseUp"),TEXT("09_Potato_DX11_Check"),
            TEXT("10_Drawer"),TEXT("11_Powder"),TEXT("12_ReducedMotion"),TEXT("13_ToggleCap")};
        const bool Potato=FParse::Param(FCommandLine::Get(),TEXT("LabPotato"));
        if (ReviewShot==8 && !Potato) ++ReviewShot;
        if (ReviewShot>=(Cards ? int32(UE_ARRAY_COUNT(CardNames)) : int32(UE_ARRAY_COUNT(Shots))))
        { FPlatformMisc::RequestExit(false); return; }
        auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
        auto* Flask=NearestVessel(FVector(0,0,95));
        if (!Flask) { UE_LOG(LogTemp,Error,TEXT("Missing test flask")); FPlatformMisc::RequestExit(false); return; }
        const bool Powder=ReviewShot==10, CapTest=ReviewShot==12;
        const bool Pour=Cards ? ReviewShot==3 : ReviewShot==5 || ReviewShot==8 || Powder || ReviewShot==11;
        bReducedMotion=Lab->Profile.bReducedMotion=ReviewShot==11;
        if (!ReviewFrames)
        {
            Camera->bUsePawnControlRotation=false;
            if (!ReviewShot)
            {
                GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>()->ApplyTier(
                    Potato ? ELabGraphicsTier::PotatoDX11_iGPU : ELabGraphicsTier::High_Lumen);
                Lab->SetMode(ELabMode::ChaosSandbox);
                Lab->Dose(Flask->VesselId,TEXT("water"),55.);
                auto* PC=CastChecked<APlayerController>(GetController());
                const auto SavedInput=PC->RotationInput;
                const FInputActionValue Sweep(FVector2D(10,0));
                Look(Sweep);
                const double Yaw=PC->RotationInput.Yaw-SavedInput.Yaw;
                PC->RotationInput=SavedInput;
                Inspect(true);
                UpdateView(.016f);
                Look(Sweep);
                const double Fine=PC->RotationInput.Yaw-SavedInput.Yaw;
                PC->RotationInput=SavedInput;
                const float Slow=GetCharacterMovement()->MaxWalkSpeed;
                Inspect(false);
                UpdateView(.016f);
                UE_LOG(LogTemp,Display,TEXT("LAB_AIM sensitivity=%.2f yaw=%.3f inspect=%.3f walk=%.0f slow=%.0f"),
                    Lab->Profile.MouseSensitivity,Yaw,Fine,GetCharacterMovement()->MaxWalkSpeed,Slow);
            }
            Dose(false);
            if (Held)
            {
                Held->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                Held->SetActorTransform(PickupTransform);
                Held->Body->SetCastShadow(bPickupCastShadow);
                Held->Body->SetCollisionEnabled(PickupCollision);
                Held->Footprint->SetVisibility(true);
                Held->ReleaseSlosh(true);
                Held=nullptr;
            }
            if (Cards)
            {
                Flask->ResetVessel();
                const int32 Id=Flask->VesselId;
                if (ReviewShot==0 || ReviewShot==2)
                {
                    Lab->Dose(Id,TEXT("water"),ReviewShot==0 ? 94. : 10.);
                    Lab->AddReagent(Id,TEXT("copper-sulfate"),ReviewShot==0 ? 15.00334 : 1.5961);
                }
                if (ReviewShot==1)
                {
                    Lab->Dose(Id,TEXT("water"),109.);
                    Lab->AddReagent(Id,TEXT("silver-nitrate"),2.03844);
                    Lab->AddReagent(Id,TEXT("potassium-iodide"),2.158);
                }
                if (ReviewShot==3) Lab->Dose(Id,TEXT("water"),70.);
                for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
                    if (It->Kind==ELabToolKind::BunsenBurner)
                    {
                        if (ReviewShot==2) It->Use(Flask,.016f,true);
                        else It->StopUse();
                    }
            }
            Arms->SetVisibility((!Cards && ReviewShot>=2 && ReviewShot<=5) || Pour || CapTest);
            const FString StockId=Powder ? TEXT("copper-sulfate") : TEXT("water");
            if (ReviewShot==3 || Pour || CapTest) StageSupply(StockId);
            if (ReviewShot==3 || ReviewShot==4 || Pour || CapTest)
                for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
                {
                    if (ReviewShot==4 ? It->Kind!=ELabToolKind::BunsenBurner : It->Chemical!=StockId || It->SlotType.IsEmpty()) continue;
                    Held=*It;
                    PickupTransform=Held->GetActorTransform();
                    PickupCollision=Held->Body->GetCollisionEnabled();
                    bPickupCastShadow=Held->Body->CastShadow;
                    Held->Body->SetSimulatePhysics(false);
                    Held->Body->SetCastShadow(false);
                    Held->Footprint->SetVisibility(false);
                    Held->Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Held->AttachToComponent(Arms,FAttachmentTransformRules::SnapToTargetNotIncludingScale,TEXT("tool_grip_r"));
                    GripPivot=Hands->GripPoint(Held);
                    PourRotation=GripRotation=FQuat::Identity;
                    PourAlpha=0.f;
                    if (Pour && !Held->bCapDetached) Held->ToggleCap();
                    if (Pour && !Powder) Held->Flow=5.f;
                    break;
                }
        }
        Lab->SolarHour=Cards ? (ReviewShot==2 ? 17.8 : 9.5) : ReviewShot==1 ? 20. : 10.;
        const FVector Center=Flask->Glass->Bounds.Origin;
        FVector Eye(-124,0,147),Aim=Center;
        if (ReviewShot==0) { Eye=FVector(-625,155,236); Aim=FVector(42,-30,117); }
        if (ReviewShot==1) { Eye=FVector(-215,127,161); Aim=FVector(-370,395,113); }
        if (ReviewShot==6)
            for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
                if (It->StationKind==ELabStationKind::SinkWash)
                {
                    Aim=It->Body->Bounds.Origin;
                    for (const auto& Child:It->Children)
                        if (Child && Child->ActorHasTag(TEXT("LabFaucet")))
                        {
                            Aim=Child->GetRootComponent()->Bounds.Origin;
                            if (Child->GetRootComponent()->Bounds.BoxExtent.Z>8.) break;
                        }
                    Eye=Aim+FVector(21,-97,30);
                    break;
                }
        if (ReviewShot==9)
            for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
                if (It->StationKind==ELabStationKind::Drawer && It->GetActorLocation().Z>50)
                {
                    Aim=It->GetActorLocation()+It->GetActorForwardVector()*5.5+FVector(0,0,19);
                    Eye=Aim+It->GetActorForwardVector()*74+FVector(0,0,42);
                    break;
                }
        if (Pour) Eye=Center+FVector(-62,-7,32);
        if (ReviewShot==7) Eye=Center+FVector(-38,-3,14);
        if (Cards && ReviewShot==0) { Eye=FVector(-130,-38,146); Aim=Center+FVector(9.,7.,5.); }
        if (Cards && ReviewShot==1) { Eye=Center+FVector(-40,11,6); Aim=Center+FVector(0.,0.,-1.5); }
        if (Cards && ReviewShot==2)
            for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
                if (It->Kind==ELabToolKind::BunsenBurner)
                {
                    Aim=It->FlameMesh->Bounds.Origin-FVector(0,0,.75);
                    Eye=Aim+FVector(-32,-9,5);
                    break;
                }
        Camera->SetWorldLocationAndRotation(Eye,(Aim-Eye).Rotation());
        static const float CardFOV[]={60.f,39.f,37.f,68.f};
        Camera->SetFieldOfView(Cards ? CardFOV[ReviewShot] : ReviewShot==7 ? 52 : 83);
        if (CapTest && Held && ReviewFrames==70) Held->ToggleCap();
        if (Pour && Held && Held->CapClear() && !bDosing && (!Powder || ReviewFrames>=110)) Dose(true);
        ++ReviewFrames;
        const bool Contact=CapTest && Held && Held->ReachWeight>.98f;
        const bool Grains=Powder && Held && Held->StreamLife>0 && HeldTime>.14f;
        const bool ReadyCard=Cards && (Pour ? Held && Held->StreamLife>0 && HeldTime>.50f :
            ReviewFrames>=(ReviewShot==0 ? 240 : 120));
        if (ReadyCard || (!Cards && (Contact || Grains || ReviewFrames>=(ReviewShot==0 ? 240 : Pour || CapTest ? 175 : 100))))
        {
            const TCHAR* Shot=Cards ? CardNames[ReviewShot] : Shots[ReviewShot];
            UE_LOG(LogTemp,Display,TEXT("LAB_PLAY %s focus=%s parts=%d stream=%d ml=%.2f"),Shot,
                *GetNameSafe(Focus.Get()),HighlightedParts.Num(),Held && Held->StreamLife>0,Flask->Visual.LiquidVolumeLitres*1000.);
            FString Folder=Potato ? TEXT("dx11_1280x720_vi") : TEXT("dx12_1920x1080_vi");
            const FString Prefix=FParse::Param(FCommandLine::Get(),TEXT("LabWaveReview")) ? TEXT("Waves_Playability_") :
                FParse::Param(FCommandLine::Get(),TEXT("LabPourPlay")) ? TEXT("Phase6_3_Playability_") : TEXT("Phase6_2_Playability_");
            const FString File=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../Reports/VisualReview")/
                (Cards ? FString(TEXT("Waves_ModeCards")) : Prefix+Folder)/(FString(Shot)+TEXT(".png")));
            FScreenshotRequest::RequestScreenshot(File,false,false);
            ++ReviewShot;
            ReviewFrames=0;
        }
        return;
    }
    if (ReviewShot >= (Languages ? 96+int32(UE_ARRAY_COUNT(Codes)) : Four ? int32(UE_ARRAY_COUNT(Names)) : Three ? 96 : 80))
    {
        if (++ReviewFrames > 10) FPlatformMisc::RequestExit(false);
        return;
    }
    if (ReviewFrames == 0)
    {
        // The editor may only request the SM5 liquid shader when samples first become visible.
        ReviewHoldUntil = FPlatformTime::Seconds() + ((ReviewShot == 17 || ReviewShot == 18) ? 5. : 0.);
        Camera->bUsePawnControlRotation = false;
        Arms->SetVisibility(ReviewShot >= 3);
        if (ReviewShot == 5)
        {
            ToggleMenu();
            Menu->ShowPage(ELabPage::Video);
            // Keep the review tick running through capture and shutdown.
            CastChecked<APlayerController>(GetController())->SetPause(false);
        }
        if (ReviewShot == 6)
        {
            ToggleMenu();
            // Remove the staged optical demonstration before returning to the lobby.
            for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It) It->SetActorTickEnabled(true);
            RestartLab();
            bInLobby = true;
            ToggleMenu();
            Menu->ShowPage(ELabPage::Home);
            CastChecked<APlayerController>(GetController())->SetPause(false);
        }
        if (ReviewShot == 7)
        {
            auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
            Sim->SetMode(ELabMode::Synthesis);
            Sim->Profile.Credits = 200;
            const int32 TestId = Sim->CreateVessel();
            FLabVisual Snapshot;
            Sim->StartContractOnVessel(TestId,TEXT("golden-rain"));
            Sim->AddReagent(TestId,TEXT("KI"),3.32);
            Sim->Step(TestId,.01,Snapshot);
            Sim->ReleaseVessel(TestId);
            Menu->ShowPage(ELabPage::Journal);
        }
        if (ReviewShot == 8) Menu->ShowPage(ELabPage::Achievements);
        if (ReviewShot == 9) Menu->ShowPage(ELabPage::Shop);
        if (ReviewShot == 10) Menu->ShowPage(ELabPage::Career);
        if (ReviewShot == 11)
        {
            bInLobby = false;
            ToggleMenu();
            if (Held)
            {
                Held->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                Held->SetActorTransform(PickupTransform);
                Held->Footprint->SetVisibility(true);
                Held->Body->SetCollisionEnabled(PickupCollision);
                Held = nullptr;
            }
            Arms->SetVisibility(false);
            for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
                It->SetActorTickEnabled(true);
            for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
                if (It->Kind == ELabToolKind::BunsenBurner) It->StopUse();
        }
        if (ReviewShot == 12)
        {
            // An actual sample, with live telemetry, equation and career incident.
            auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
            for (int32 Slot=0; Slot<5; ++Slot)
            {
                Sim->ChangeGear(Slot);
                Sim->ChangeGear(Slot);
            }
            Sim->Notices.Reset();
            if (const auto* Vessel = NearestVessel(FVector(0,0,95)))
            {
                const int32 Id = Vessel->VesselId;
                Sim->StartContractOnVessel(Id,TEXT("golden-rain"));
                Sim->Dispense(Id,TEXT("potassium-iodide"),3.35,true);
                Sim->Heat(Id,350.,10.);
            }
            bComposition = true;
        }
        if (ReviewShot == 13)
        {
            auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
            Sim->Profile.bHardcore=true;
            Sim->Profile.Health = 0;
            if (Sim->EvacuateIfNeeded())
            {
                bEvacuated = bInLobby = true;
                ToggleMenu();
                CastChecked<APlayerController>(GetController())->SetPause(false);
            }
        }
        if (ReviewShot == 14)
        {
            bInLobby = bEvacuated = false;
            if (Menu) ToggleMenu();
            GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->SetMode(ELabMode::ChaosSandbox);
        }
        if (ReviewShot == 16)
        {
            auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
            Sim->Notices.Reset();
            Sim->SetMode(ELabMode::ChaosSandbox);
            bComposition = false;
            for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
                if (It->StationKind == ELabStationKind::AnalyticalScale && It->HasDockedBoat())
                {
                    It->Interact(this);
                    It->WeighingBoat->SetSample(TEXT("glucose"),TEXT("C₆H₁₂O₆"),.351);
                }
        }
        if (ReviewShot == 17)
            for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
                if (It->StationKind == ELabStationKind::Hotplate && It->HeatedVessel)
                {
                    auto* Vessel = It->HeatedVessel.Get();
                    Vessel->Sim->Dose(Vessel->VesselId,TEXT("water"),130);
                    Vessel->Sim->Step(Vessel->VesselId,50,Vessel->Visual,55,300,0);
                    It->AdjustSetpoint(2);
                    It->Interact(this);
                    It->ToggleStirring(this);
                }
        if (ReviewShot == 18)
            for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
                if (It->RackNumber > 0)
                {
                    It->Sim->Dose(It->VesselId,TEXT("water"),It->RackNumber * 5.);
                    It->SetIndicator(It->RackNumber);
                }
        if (ReviewShot == 19)
        {
            auto* Sim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
            Sim->SetMode(ELabMode::Synthesis);
            Sim->Profile.Credits = 120;
            ToggleMenu();
            Menu->ShowShop(true);
            CastChecked<APlayerController>(GetController())->SetPause(false);
        }
        if (ReviewShot == 20)
        {
            ToggleMenu();
            GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->SetMode(ELabMode::ChaosSandbox);
        }
        if (ReviewShot == 2)
        {
            for (TActorIterator<ALabVesselActor> It(GetWorld()); It; ++It)
            {
                if (It->GetActorLocation().Size2D() > 5) continue;
                It->SetActorTickEnabled(false);
                It->Fluid->SetVisibility(true);
                It->Precipitate->SetVisibility(true);
                It->Precipitate->SetWorldScale3D(FVector(1,1,.42f));
                It->PlumeMesh->SetVisibility(true);
                auto* O = It->Optics.Get();
                O->Liquid->SetVectorParameterValue(TEXT("AbsorbanceRGB"),FLinearColor(4,1.1f,.03f));
                O->Liquid->SetScalarParameterValue(TEXT("FillFraction"),.78f);
                O->PrecipitateMat->SetVectorParameterValue(TEXT("PrecipitateRGB"),FLinearColor(1,.56f,.005f));
                O->PrecipitateMat->SetScalarParameterValue(TEXT("PrecipitateMorphology"),1);
                O->PlumeMat->SetVectorParameterValue(TEXT("GasPlumeRGB"),FLinearColor(.42f,.105f,.024f));
                O->PlumeMat->SetScalarParameterValue(TEXT("GasPlumeOpacity"),.83f);
            }
            for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
                if (It->Kind == ELabToolKind::BunsenBurner)
                {
                    It->FlameMesh->SetVisibility(true);
                    It->FlameMat->SetVectorParameterValue(TEXT("FlameRGB"),FLinearColor(.005f,.62f,1));
                    It->FlameMat->SetScalarParameterValue(TEXT("FlameIntensity"),1);
                }
        }
        if (ReviewShot == 3)
        {
            StageSupply(TEXT("water"));
            for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
                if (!It->SlotType.IsEmpty() && It->Chemical == TEXT("water"))
                {
                    Held = *It;
                    PickupTransform = Held->GetActorTransform();
                    PickupCollision = Held->Body->GetCollisionEnabled();
                    Held->Body->SetSimulatePhysics(false);
                    Held->Footprint->SetVisibility(false);
                    Held->Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    const FName Socket(TEXT("tool_grip_r"));
                    Held->AttachToComponent(Arms, FAttachmentTransformRules::SnapToTargetNotIncludingScale,Socket);
                    GripPivot = Hands->GripPoint(Held);
                    UE_LOG(LogTemp, Display, TEXT("Review bones=%d grip=%d"),Arms->GetNumBones(),Arms->DoesSocketExist(Socket));
                    break;
                }
        }
    }
    const FVector Eye[] = {{-625,155,236},{-81,-6,132},{-64,-40,113},{-140,0,154},{-140,0,154},{-140,0,154}};
    const FVector Aim[] = {{42,-30,117},{8,2,103},{0,-12,111},{0,0,105},{0,0,105},{0,0,105}};
    const float Fov[] = {89,63,52,82,90,90};
    const int32 Pose = FMath::Min<int32>(ReviewShot,5);
    Camera->SetWorldLocationAndRotation(Eye[Pose],(Aim[Pose]-Eye[Pose]).Rotation());
    Camera->SetFieldOfView(Fov[Pose]);
    if (ReviewShot == 11)
    {
        if (!ReviewFrames)
        {
            ReturnSupplies(true);
            for (const auto* Key : {TEXT("water"),TEXT("copper-sulfate"),TEXT("hydrogen-peroxide"),
                TEXT("sodium-hydroxide"),TEXT("sodium")}) StageSupply(Key);
        }
        const FVector From(161,35,121);
        Camera->SetWorldLocationAndRotation(From,(FVector(223,35,106)-From).Rotation());
        Camera->SetFieldOfView(65.f);
        Arms->SetVisibility(false);
    }
    else if (ReviewShot == 12)
    {
        const FVector From(-68,1,116);
        Camera->SetWorldLocationAndRotation(From,(FVector(0,0,102)-From).Rotation());
        Camera->SetFieldOfView(51.f);
        Focus = Trace();
        Arms->SetVisibility(false);
    }
    else if (ReviewShot == 14 || ReviewShot == 15)
    {
        Arms->SetVisibility(false);
        for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
            if (It->Kind == ELabToolKind::TitrationBurette && It->Stopcock->GetStaticMesh())
            {
                const auto* Valve = It->Stopcock.Get();
                const FVector Center = Valve->GetComponentLocation();
                const FVector Offset = Valve->GetStaticMesh()->GetBoundingBox().GetCenter();
                const FVector Front = It->GetActorQuat().RotateVector(Offset.GetSafeNormal2D());
                const FVector From = Center + Front * 28.f + FVector(0,0,4);
                Camera->SetWorldLocationAndRotation(From,(Center-From).Rotation());
                Camera->SetFieldOfView(26.f);
                if (ReviewShot == 14 && ReviewFrames == 0)
                {
                    // The stand starts empty. Connect a real source before the
                    // next shot opens the stopcock for its first finite drop.
                    auto* Source=NearestVessel(FVector(-14,34,95));
                    auto* Receiver=NearestVessel(FVector(0,0,95));
                    if (Source && Receiver && Source!=Receiver && Source->ResetVessel() && Receiver->ResetVessel() &&
                        Source->Sim->Dose(Source->VesselId,TEXT("water"),10.))
                    {
                        Source->Tick(.01f);
                        It->Use(Source,0,true);
                    }
                }
                if (ReviewShot == 15 && ReviewFrames == 0)
                    It->Use(NearestVessel(FVector(0,0,95)),0,true);
                if (ReviewFrames == 35)
                    UE_LOG(LogTemp,Display,TEXT("Lab review valve %.0f"),It->ValveAngle);
                break;
            }
    }
    else if (ReviewShot >= 16 && ReviewShot <= 18)
    {
        const FVector From[] = {{-84,111,119},{200,-63,123},{-83,-120,112}};
        const FVector Target[] = {{-51,107,99.5},{236,-41,97.6},{-48,-112.6,103}};
        const int Index = ReviewShot - 16;
        Camera->SetWorldLocationAndRotation(From[Index],(Target[Index]-From[Index]).Rotation());
        Camera->SetFieldOfView(Index == 1 ? 62.f : 50.f);
        Focus = Trace();
        Arms->SetVisibility(false);
    }
    else if (ReviewShot == 20)
    {
        const FVector From(-115,101,144), Target(-51,107,99.5);
        Camera->SetWorldLocationAndRotation(From,(Target-From).Rotation());
        if (ReviewFrames == 0) Grab();
        Camera->SetFieldOfView(72.f);
        Focus = Trace();
    }
    if (ReviewShot >= 21 && ReviewShot < 50)
    {
        Arms->SetVisibility(false);
        if (Held) Held->SetActorHiddenInGame(true);
        auto* WorldSim = GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
        WorldSim->SolarHour = ReviewShot == 22 ? 0. : ReviewShot == 28 ? 17.75 : 7.9;
        if (ReviewShot == 27 && !ReviewFrames && Menu) ToggleMenu();
        if (ReviewShot == 26 && !ReviewFrames)
        {
            WorldSim->SetMode(ELabMode::Synthesis);
            const int32 Sample = WorldSim->CreateVessel();
            WorldSim->StartContractOnVessel(Sample,TEXT("glucose-standard"));
            WorldSim->AddReagent(Sample,TEXT("glucose"),.82);
            OpenDesk(false);
            CastChecked<APlayerController>(GetController())->SetPause(false);
        }
        const FVector From = ReviewShot == 25 ? FVector(385,-245,167) : ReviewShot == 23 ? FVector(-273,123,148) :
            ReviewShot == 24 ? FVector(-147,350,165) : FVector(360,50,165);
        const FVector Target = ReviewShot == 25 ? FVector(400,-560,196) : ReviewShot == 23 ? FVector(-440,0,91) :
            ReviewShot == 24 ? FVector(44,450,155) : FVector(730,-80,174);
        Camera->SetWorldLocationAndRotation(From,(Target-From).Rotation());
        Camera->SetFieldOfView(ReviewShot == 23 ? 85.f : 75.f);
        if (ReviewShot == 27)
        {
            Arms->SetVisibility(true);
            Camera->SetWorldLocationAndRotation(FVector(-140,0,154),FRotator(-18,0,0));
            Camera->SetFieldOfView(90.f);
        }
        if (ReviewShot == 29)
        {
            const FVector Origin(-170,108,155);
            Camera->SetWorldLocationAndRotation(Origin,(FVector(22,430,90)-Origin).Rotation());
            Camera->SetFieldOfView(83.f);
        }
        if (ReviewShot == 30 || ReviewShot == 32)
        {
            const bool Precision = ReviewShot == 30;
            const FVector ToolCentre(Precision ? 492. : -440.,0,99);
            const FVector EyePoint = ToolCentre + FVector(Precision ? -45. : 55.,0,49.);
            Camera->SetWorldLocationAndRotation(EyePoint,(ToolCentre-EyePoint).Rotation());
            Camera->SetFieldOfView(64.f);
        }
        if (ReviewShot == 33 || ReviewShot == 34)
        {
            const FVector TargetPoint(-440,91,111);
            const FVector StandView = TargetPoint + FVector(66,28,28);
            Camera->SetWorldLocationAndRotation(StandView,(TargetPoint-StandView).Rotation());
            Camera->SetFieldOfView(56.f);
            if (!ReviewFrames && ReviewShot == 33)
            {
                WorldSim->SetMode(ELabMode::Synthesis);
                WorldSim->Worn = ULabSimSubsystem::FullKit;
                const int32 Sample = WorldSim->CreateVessel();
                WorldSim->StartContractOnVessel(Sample,TEXT("chalk-filter"));
                for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
                    if (It->StationKind==ELabStationKind::FilterStand && It->Filtrate)
                        WorldSim->Recover(Sample,It->Filtrate->VesselId);
            }
            if (!ReviewFrames && ReviewShot == 34)
            {
                WorldSim->Profile.bMicroscope = true;
                OpenMicroscope();
                CastChecked<APlayerController>(GetController())->SetPause(false);
            }
        }
        if (ReviewShot >= 35 && ReviewShot <= 38)
        {
            if (ReviewShot==35 && !ReviewFrames && Menu) ToggleMenu();
            if (ReviewShot==36 && !ReviewFrames)
                for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
                    if (It->StationKind==ELabStationKind::TerraceDoor && !It->IsOpen()) It->Interact(this);
            WorldSim->SolarHour = ReviewShot==38 ? 22. : ReviewShot==37 ? 17.8 : 7.95;
            const FVector DeckEye = ReviewShot==35 ? FVector(525,286,155) :
                ReviewShot==36 ? FVector(780,321,154) : FVector(1005,315,158);
            const FVector DeckAim = ReviewShot==35 ? FVector(724,300,126) :
                ReviewShot==36 ? FVector(1190,255,159) : FVector(1450,277,228);
            Camera->SetWorldLocationAndRotation(DeckEye,(DeckAim-DeckEye).Rotation());
            Camera->SetFieldOfView(ReviewShot==36 ? 91.f : 75.f);
        }
        if (ReviewShot == 41)
        {
            if (!ReviewFrames && Menu) ToggleMenu();
            const FVector BenchCentre(418,439,99);
            const FVector BenchView(424,380,150);
            Camera->SetWorldLocationAndRotation(BenchView,(BenchCentre-BenchView).Rotation());
            Camera->SetFieldOfView(63.f);
        }
        if (ReviewShot == 39 || ReviewShot == 40)
        {
            const FVector StillCentre(312,440,111);
            const FVector StillView(349,354,148);
            Camera->SetWorldLocationAndRotation(StillView,(StillCentre-StillView).Rotation());
            Camera->SetFieldOfView(56.f);
            if (ReviewShot==39 && !ReviewFrames)
            {
                WorldSim->SetMode(ELabMode::Synthesis);
                WorldSim->Worn=ULabSimSubsystem::FullKit;
                WorldSim->Profile.bDistiller=true;
                WorldSim->StartContractOnVessel(WorldSim->DistillerFeed,TEXT("brine-recovery"));
                WorldSim->CollectGoalMl=50;
                WorldSim->RecoverWater(27);
                for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
                    if (It->StationKind==ELabStationKind::Distiller && It->Boiler)
                    {
                        It->Boiler->Tick(.01f);
                        It->Interact(this);
                    }
            }
            if (ReviewShot==40 && !ReviewFrames)
            {
                WorldSim->bDistilling=false;
                if (WorldSim->CollectedMl<50) WorldSim->RecoverWater(50-WorldSim->CollectedMl);
                OpenDesk(false);
                CastChecked<APlayerController>(GetController())->SetPause(false);
            }
        }
        if (ReviewShot == 31)
        {
            const FVector Point(-73,1,129);
            Camera->SetWorldLocationAndRotation(Point,(FVector(0,0,118)-Point).Rotation());
            Camera->SetFieldOfView(60.f);
            if (ReviewFrames==38)
            {
                WorldSim->SetMode(ELabMode::ChaosSandbox);
                auto* Flask = NearestVessel(FVector(0,0,95));
                if (Flask && Flask->ResetVessel())
                {
                    WorldSim->Dose(Flask->VesselId,TEXT("water"),50);
                    WorldSim->AddReagent(Flask->VesselId,TEXT("sodium"),.01);
                    Flask->Tick(.05f);
                    for (TActorIterator<ALabDirectToolActor> It(GetWorld()); It; ++It)
                        if (It->Kind==ELabToolKind::BunsenBurner) It->Use(Flask,.01f,true);
                }
            }
        }
        if (!ReviewFrames && ReviewShot == 23)
            for (TActorIterator<ALabStationActor> It(GetWorld()); It; ++It)
                if (It->StationKind==ELabStationKind::Drawer && It->GetActorLocation().Z > 50)
                    It->Interact(this);
    }
    if (ReviewShot>=42 && ReviewShot<50)
    {
        auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
        if (!ReviewFrames)
        {
            if (ReviewShot==42)
            {
                if (Menu) ToggleMenu();
                Lab->SetMode(ELabMode::ChaosSandbox);
                Lab->Notices.Reset();
                RestartLab();
                bInLobby=true;
                ToggleMenu();
            }
            if (ReviewShot==43) Menu->ShowPage(ELabPage::Tutorial);
            if (ReviewShot==44) Menu->ShowPage(ELabPage::Controls);
            if (ReviewShot==45) Menu->ShowPage(ELabPage::Audio);
            if (ReviewShot==46)
            {
                ToggleMenu();
                bInLobby=false;
                StartPractice(0);
                Lab->Notices.Reset();
            }
            if (ReviewShot==47)
            {
                Lab->SetMode(ELabMode::Synthesis);
                // Exercise both owned and equipped badges with the review profile.
                Lab->Worn=0;
                Lab->ChangeGear(0);
                Lab->ChangeGear(0);
                Lab->ChangeGear(1);
                ToggleMenu();
                Menu->ShowProtection();
            }
            if (ReviewShot==48)
            {
                Lab->Worn=ULabSimSubsystem::FullKit;
                Lab->SetMode(ELabMode::ChaosSandbox);
                Menu->ShowPage(ELabPage::Career);
            }
            if (ReviewShot==49)
            {
                Lab->SetMode(ELabMode::Forensic);
                Lab->StartContractOnVessel(NearestVessel(FVector(0,0,95))->VesselId,TEXT("unknown-acid"));
                Menu->ShowPage(ELabPage::Career);
            }
            CastChecked<APlayerController>(GetController())->SetPause(false);
        }
        const FVector EyePoint(-131,0,157);
        const FVector Target=PracticeBottle.IsValid() ? PracticeLabelPoint() : FVector(0,0,104);
        Camera->SetWorldLocationAndRotation(EyePoint,(Target-EyePoint).Rotation());
        Camera->SetFieldOfView(66.f);
        Focus=Trace();
    }
    if (Languages)
    {
        Arms->SetVisibility(false);
        const FVector ViewPos(-131,-65,157);
        Camera->SetWorldLocationAndRotation(ViewPos,(FVector(0,0,104)-ViewPos).Rotation());
        if (!ReviewFrames)
        {
            auto* LocaleSim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
            auto* LanguageTable=GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>();
            if (Menu) ToggleMenu();
            bInLobby=false;
            LocaleSim->Profile.bReducedMotion=true;
            LocaleSim->SetMode(ELabMode::Forensic);
            LocaleSim->Worn=ULabSimSubsystem::FullKit;
            TArray<TSharedPtr<FJsonValue>> Jobs;
            if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(LocaleSim->GetContractsJson()),Jobs))
                for (const auto& Job:Jobs)
                    if (Job->AsObject()->GetIntegerField(TEXT("chapter"))<3)
                        LocaleSim->Profile.CompletedContracts.AddUnique(Job->AsObject()->GetStringField(TEXT("id")));
            LocaleSim->Completed=LocaleSim->Profile.CompletedContracts.Num();
            const FString Code=Codes[ReviewShot-96];
            LanguageTable->Select(Code);
            ToggleMenu();
            Menu->ShowPage(ELabPage::Career);
            Menu->Chapter=5;
            Menu->StartJob(TEXT("case-04"),true,false);
            LocaleSim->Notices.Reset();
            const bool Ready=LanguageTable->Language()==Code && LocaleSim->IsUnidentified(LocaleSim->ContractVessel)
                && Menu->TaskToggles.Num()==6 && Menu->ChosenJob==TEXT("case-04");
            CastChecked<APlayerController>(GetController())->SetPause(false);
            UE_LOG(LogTemp,Display,TEXT("LAB_PHASE4A_FRAME %d %s language=%s"),ReviewShot+1,Ready ? TEXT("PASS") : TEXT("FAIL"),*Code);
        }
    }
    else if (Four) Phase4Frame();
    if (Three && ReviewShot>=80) Phase3Frame();
    if (ReviewShot>=56 && ReviewShot<80 && !ReviewFrames)
    {
        if (!Menu) ToggleMenu();
        if (ReviewShot==79) Menu->ShowPage(ELabPage::Access);
        else if (ReviewShot==78)
        {
            Menu->ShowShop(true);
            Menu->InspectProduct(int32(ELabEquipment::Mortar));
            Menu->OnPreviewKeyDown(FGeometry(),FKeyEvent(EKeys::Escape,FModifierKeysState(),0,false,0,0));
        }
        else if (ReviewShot>=73) Menu->ShowLesson(ReviewShot-58);
        else if (ReviewShot<70) Menu->ShowLesson(ReviewShot-55);
        else if (ReviewShot==70)
        {
            Menu->ShowShop(true);
            Menu->InspectProduct(int32(ELabEquipment::Microscope));
        }
        else if (ReviewShot==71)
        {
            GetGameInstance()->GetSubsystem<ULabSimSubsystem>()->SetMode(ELabMode::Synthesis);
            Menu->ShowShop(false);
            Menu->InspectProduct(2);
        }
        else
        {
            Menu->ShowProtection();
            Menu->InspectProduct(-1); // Left from the first product wraps to the last.
        }
        CastChecked<APlayerController>(GetController())->SetPause(false);
    }
    if (ReviewShot>=50 && ReviewShot<56)
    {
        if (ReviewShot==50 && !ReviewFrames)
        {
            if (Menu) ToggleMenu();
            auto* Lab=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
            Lab->SetMode(ELabMode::ChaosSandbox);
            // The previous contract used a temporary full kit. Resume the shop
            // review with only the coat that was equipped on the PPE screen.
            Lab->Worn=Lab->Profile.ProtectiveKit & 1;
            RestartLab();
            bComposition=false;
            StartPractice(1);
            Lab->Notices.Reset();
            NearestVessel(FVector(0,0,95))->ResetVessel();
        }
        // Walk up to the work instead of reaching from the wide overview.
        const FVector CameraEye=ReviewShot<=51 ? FVector(-131,0,157) : FVector(-52,-18,142);
        // Inspect the actual receiving vessel for a whole frame sequence before
        // looking down at the resting spot. The inspector deliberately uses Trace().
        const FVector AimAt=ReviewShot==51 && !Held ? PracticeLabelPoint() :
                            ReviewShot==55 ? FVector(-29,12,95) : FVector(0,0,104);
        Camera->SetWorldLocationAndRotation(CameraEye,(AimAt-CameraEye).Rotation());
        Camera->SetFieldOfView(ReviewShot==50 ? 84.f : 74.f);
        if (!ReviewFrames)
        {
            if (ReviewShot==51) Grab();
            if (ReviewShot==52) Uncap();
            if (ReviewShot==53) Dose(true);
            if (ReviewShot==54) { Dose(false); ToggleInspector(); }
            if (ReviewShot==55 && Held) Grab();
        }
        Focus=Trace();
        // At high FPS, 36 frames can be shorter than cap removal or a full
        // pour. Wait for the actual transition, bounded so a stalled step fails.
        if (ReviewFrames==36 && FPlatformTime::Seconds()<ReviewHoldUntil+3.0 &&
            ((ReviewShot==52 && Held && !Held->CapClear()) ||
             (ReviewShot==53 && PracticeStep!=3) || (ReviewShot==54 && PracticeStep!=4)))
            return;
        if (ReviewFrames==(ReviewShot==55 ? 8 : 36))
        {
            const auto* Sample=PracticeVessel.Get();
            const double Ml=Sample ? Sample->Visual.LiquidVolumeLitres*1000. : 0.;
            UE_LOG(LogTemp,Display,TEXT("LAB_GUIDE_STAGE %d %d volume=%.4f"),ReviewShot+1,PracticeStep,Ml);
        }
    }
    if (Held && Held->Kind != ELabToolKind::WeighingBoat && ReviewShot<50)
    {
        GripRotation = Arms->GetSocketQuaternion(TEXT("tool_grip_r")).Inverse()*Camera->GetComponentQuat()
            * FRotator(0,90,0).Quaternion();
    }
    // Measure wall time between game ticks, after camera changes and before PNG readback.
    // Keep the warm-up separate for each pose. The reaction view is a staged VFX sample.
    if (Benchmark)
    {
        constexpr int32 Warmup = 120, Samples = 300;
        const double Now = FPlatformTime::Seconds();
        if (ReviewFrames >= Warmup) ReviewIntervalsMs.Add((Now-PreviousSampleTime)*1000.);
        PreviousSampleTime = Now;
        if (ReviewIntervalsMs.Num() < Samples)
        {
            ++ReviewFrames;
            return;
        }
        double Total = 0;
        for (double Ms : ReviewIntervalsMs) Total += Ms;
        ReviewIntervalsMs.Sort();
        const auto* Graphics = GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
        UE_LOG(LogTemp,Display,TEXT("LAB_BENCH %s tier=%d scale=%.1f frames=%d fps=%.2f p95_ms=%.2f max_ms=%.2f gpu=%s"),
            Names[ReviewShot],int32(Graphics->ActiveTier),Graphics->ResolutionPercent,Samples,
            Samples*1000./Total,ReviewIntervalsMs[Samples*95/100-1],ReviewIntervalsMs.Last(),*GRHIAdapterName);
        ReviewIntervalsMs.Reset();
    }
    // Capture the transient completion message even on lower frame-rate GPUs.
    // Allow time-sliced sky capture, temporal history and exposure to settle on clock jumps.
    const bool NewSky = ReviewShot==21 || ReviewShot==22 || ReviewShot==28 ||
        (ReviewShot>=36 && ReviewShot<=38) || ReviewShot==42;
    const int32 SettleFrames=ReviewShot==0 ? 220 : ReviewShot==2 || NewSky ? 100 :
        ReviewShot==55 ? 12 : ReviewShot>=80 ? 30 : ReviewShot>=56 ? 18 : 42;
    if (++ReviewFrames >= SettleFrames &&
        FPlatformTime::Seconds() >= ReviewHoldUntil)
    {
        UE_LOG(LogTemp, Display, TEXT("Review grip in camera %s, arm extent %s"),
            *Camera->GetComponentTransform().InverseTransformPosition(Arms->GetSocketLocation(TEXT("tool_grip_r"))).ToString(),
            *Arms->Bounds.BoxExtent.ToString());
        FString Folder;
        FParse::Value(FCommandLine::Get(),TEXT("ReviewFolder="),Folder);
        if (Benchmark && FParse::Param(FCommandLine::Get(),TEXT("LabPhase4Benchmark"))) Folder=TEXT("Phase4A_HighBenchmark");
        else if (Benchmark && FParse::Param(FCommandLine::Get(),TEXT("LabPourPlay"))) Folder=TEXT("Phase6_3_HighBenchmark");
        else if (Benchmark) Folder = FParse::Param(FCommandLine::Get(),TEXT("LabPhase3Benchmark")) ?
            TEXT("Phase3_HighBenchmark") : TEXT("HighBenchmark");
        Folder = FPaths::MakeValidFileName(Folder);
        const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() /
            TEXT("../Reports/VisualReview") / Folder / ((Languages ? FString(Codes[ReviewShot-96]) : FString(Names[ReviewShot]))+TEXT(".png")));
        const bool IncludeHud = (ReviewShot >= 4 && ReviewShot != 11 && ReviewShot < 14) || (ReviewShot >= 16 && ReviewShot < 21) || ReviewShot == 26 || ReviewShot == 27 || ReviewShot == 34 || ReviewShot == 40 || ReviewShot>=42;
        FScreenshotRequest::RequestScreenshot(File,IncludeHud && !(Four && !Languages && ReviewShot>=107 && ReviewShot<=110),false);
        ++ReviewShot;
        if (Three)
        {
            if (ReviewShot==2) ReviewShot=3;
            else if (ReviewShot==4) ReviewShot=42;
            else if (ReviewShot==43) ReviewShot=80;
        }
        else if (FParse::Param(FCommandLine::Get(),TEXT("LabPhaseTwoReview")))
        {
            // Keep the actual menu transitions and contract setup from the full review.
            switch (ReviewShot)
            {
                case 8: ReviewShot=11; break;
                case 13: ReviewShot=21; break;
                case 23: ReviewShot=28; break;
                case 29: ReviewShot=36; break;
                case 39: ReviewShot=42; break;
                case 43: ReviewShot=44; break;
                case 46: ReviewShot=79; break;
            }
        }
        else if (FParse::Param(FCommandLine::Get(),TEXT("LabPhaseOneReview")))
        {
            if (ReviewShot==14) { bEvacuated=false; ReviewShot=42; }
            if (ReviewShot==56) ReviewShot=79;
        }
        ReviewFrames = 0;
    }
}
#endif
