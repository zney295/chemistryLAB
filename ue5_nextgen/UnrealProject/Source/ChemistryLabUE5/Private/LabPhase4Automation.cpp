#include "LabChemistCharacter.h"
#if WITH_EDITOR
#include "LabMenuOverlay.h"
#include "LabDirectToolActor.h"
#include "LabVesselActor.h"
#include "LabSimSubsystem.h"
#include "LabStationActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

bool ALabChemistCharacter::Phase4Test(bool Restart)
{
#define P4_VERIFY(Expr) if (!(Expr)) { UE_LOG(LogTemp,Error,TEXT("Phase4A failed at %d: %s"),__LINE__,TEXT(#Expr)); return false; }
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    auto& P=Sim->Profile;
    P4_VERIFY(!Sim->Phase3TestProfile().IsEmpty() && P.SchemaVersion==5);
    if (Restart)
    {
        P4_VERIFY(Sim->Completed==30 && P.Jobs==30);
        P4_VERIFY(P.DispatchBest==100 && P.DispatchStreak==3 && P.DispatchWins==3 && P.RankXp==600 && Sim->Rank()==2);
        P4_VERIFY(!Sim->HasPendingContract() && !Sim->FinishDispatch(TEXT("X")));
        UE_LOG(LogTemp,Display,TEXT("LAB_P4_RESTART_PASS"));
        return true;
    }
    auto* Sample=NearestVessel(FVector(0,0,95),true);
    P4_VERIFY(Sample && Sample->ResetVessel());
    const int32 Id=Sample->VesselId;
    Sim->SetMode(ELabMode::Synthesis);
    P4_VERIFY(P.Credits==200 && Sim->Completed==0);
    for (int32 Slot=0;Slot<5;++Slot) P4_VERIFY(Sim->ChangeGear(Slot) && Sim->ChangeGear(Slot));
    P4_VERIFY(Sim->Worn==Sim->FullKit);
    ToggleMenu();
    Menu->ShowPage(ELabPage::Career);
    P4_VERIFY(Menu->TaskToggles.Num()==30);
    for (int32 I=1;I<=5;++I)
    {
        Menu->Chapter=I;
        Menu->Refresh();
        P4_VERIFY(Menu->TaskToggles.Num()==6);
    }
    ToggleMenu();
    // Replay the same actions as the DLL tests through gameplay APIs. The
    // isolated test profile supplies the inputs. No answer key is in the game.
    FString Fixture;
    TArray<TSharedPtr<FJsonValue>> Runs;
    P4_VERIFY(FFileHelper::LoadFileToString(Fixture,*(FPaths::GetPath(Sim->Phase3TestProfile())/TEXT("Phase4Inputs.json"))));
    P4_VERIFY(FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Fixture),Runs) && Runs.Num()==30);
    Sim->SetMode(ELabMode::Forensic);
    P4_VERIFY(!Sim->StartContractOnVessel(Id,TEXT("case-01")) && !Sim->HasPendingContract());
    UE_LOG(LogTemp,Display,TEXT("LAB_P4_LOCK_PASS"));
    const int32 Receiver=Sim->CreateVessel(250.);
    for (const auto& Entry:Runs)
    {
        const auto Job=Entry->AsObject();
        const FString Key=Job->GetStringField(TEXT("id"));
        const FString Answer=Job->GetStringField(TEXT("guess"));
        const bool Unknown=Job->GetBoolField(TEXT("forensic"));
        const bool Distill=Job->GetBoolField(TEXT("distill"));
        const int32 Source=Distill ? Sim->DistillerFeed : Id;
        Sim->SetMode(Unknown ? ELabMode::Forensic : ELabMode::Synthesis);
        if (Distill) P4_VERIFY(Sim->BuyEquipment(ELabEquipment::Distiller));
        P4_VERIFY(Sim->StartContractOnVessel(Source,Key));
        if (Unknown) P4_VERIFY(Sim->IsUnidentified(Source) && Sim->GetCompositionJson(Source).IsEmpty());
        if (Job->GetBoolField(TEXT("separate")))
        {
            P4_VERIFY(!Sim->Submit(Source,Answer) && Sim->HasPendingContract());
            P4_VERIFY(Sim->IsUnidentified(Source));
        }
        for (const auto& Step:Job->GetArrayField(TEXT("actions")))
        {
            const auto Action=Step->AsObject();
            const FString Kind=Action->GetStringField(TEXT("action"));
            FString Item=Action->GetStringField(TEXT("item"));
            const double Amount=Action->GetNumberField(TEXT("amount"));
            if (Kind==TEXT("scan"))
            {
                FLabCurve Scan;
                P4_VERIFY(Sim->ReadCurve(Source,false,Scan,true) && Scan.Points.Num()==371);
            }
            else if (Kind==TEXT("flame"))
            {
                FLinearColor Tint;
                float Strength=0;
                P4_VERIFY(Sim->TestFlame(Source,Tint,Strength) && Strength>0);
            }
            else if (Kind==TEXT("distill"))
            {
                for (int32 Ml=0;Ml<int32(Amount);++Ml) P4_VERIFY(Sim->RecoverWater(1));
            }
            else if (Kind==TEXT("filter"))
            {
                if (Unknown) P4_VERIFY(!Sim->Submit(Source,Answer));
                if (Sim->DishId!=INDEX_NONE) P4_VERIFY(Sim->Reset(Sim->DishId));
                P4_VERIFY(Sim->Reset(Receiver) && Sim->Recover(Source,Receiver));
                P4_VERIFY(Sim->ContractVessel==(Unknown ? Receiver : Sim->DishId));
                if (Unknown) P4_VERIFY(Sim->IsUnidentified(Receiver) && Sim->GetCompositionJson(Sim->DishId).IsEmpty());
            }
            else if (Kind==TEXT("tick"))
            {
                FLabVisual State;
                for (int32 I=0;I<int32(Amount);++I) P4_VERIFY(Sim->Step(Source,.5,State));
            }
            else
            {
                const bool Cabinet=Item.RemoveFromEnd(TEXT("-supply"));
                const bool Powder=Kind==TEXT("powder") || Kind==TEXT("mill");
                P4_VERIFY(Powder || Kind==TEXT("drop") || Kind==TEXT("pour"));
                if (Powder && !Sim->HasEquipment(ELabEquipment::AnalyticalScale))
                    P4_VERIFY(Sim->BuyEquipment(ELabEquipment::AnalyticalScale));
                if (Kind==TEXT("mill")) P4_VERIFY(Sim->BuyEquipment(ELabEquipment::Mortar));
                if (Sim->Available(Item)==0) P4_VERIFY(Sim->BuySupply(Sim->StockKey(Item)));
                if (Kind==TEXT("drop"))
                {
                    for (int32 Drop=0;Drop<int32(Amount);++Drop)
                        P4_VERIFY(Sim->Dispense(Source,Item,.05,false,false,true));
                }
                else P4_VERIFY(Sim->Dispense(Source,Item,Amount,Powder,Kind==TEXT("mill"),false,Cabinet));
            }
        }
        P4_VERIFY(Sim->Submit(Sim->ContractVessel,Answer) && P.CompletedContracts.Contains(Key));
        UE_LOG(LogTemp,Display,TEXT("LAB_P4_DONE %s credits=%d"),*Key,P.Credits);
    }
    Sim->ReleaseVessel(Receiver);
    P4_VERIFY(Sim->Completed==30 && P.Jobs==30 && P.Outstanding==0);
    UE_LOG(LogTemp,Display,TEXT("LAB_P4_CAMPAIGN_PASS"));
    P4_VERIFY(Sim->StartDispatch(Id,721054,1));
    P4_VERIFY(Sim->FinishDispatch(TEXT("X")) && !Sim->Dispatch.Exact && !P.DispatchStreak);
    for (int32 Tier=1;Tier<=3;++Tier)
    {
        FString Answer;
        P4_VERIFY(FParse::Value(FCommandLine::Get(),*FString::Printf(TEXT("LabAnswer%d="),Tier),Answer,false));
        Answer.ReplaceInline(TEXT(";"),TEXT(","));
        P4_VERIFY(Sim->StartDispatch(Id,721054,Tier) && Sim->Dispatch.Budget>0);
        P4_VERIFY(Sim->GetCompositionJson(Id).IsEmpty() && Sim->Equation(Id).IsEmpty() && !Sim->Dispatch.Graded);
        P4_VERIFY(Sim->Dispense(Id,TEXT("water"),1,false) && Sim->Dispense(Id,TEXT("water"),1,false));
        P4_VERIFY(Sim->Dispatch.Used.Num()==1);
        const int32 Credits=P.Credits;
        P4_VERIFY(Sim->FinishDispatch(Answer) && Sim->Dispatch.Exact && Sim->Dispatch.Score==100);
        P4_VERIFY(P.DispatchStreak==Tier && P.Credits>Credits && !Sim->FinishDispatch(Answer));
    }
    UE_LOG(LogTemp,Display,TEXT("LAB_P4_DISPATCH_PASS"));
    FLabCurve Curve;
    for (auto Name : {TEXT("water"),TEXT("CuSO4"),TEXT("KMnO4"),TEXT("KSCN")})
    {
        P4_VERIFY(Sample->ResetVessel() && Sim->Dose(Id,TEXT("water"),100));
        if (FString(Name)==TEXT("KSCN")) P4_VERIFY(Sim->Dose(Id,TEXT("FeCl3"),.1));
        P4_VERIFY(Sim->Dose(Id,Name,.05) && Sim->ReadCurve(Id,false,Curve));
        P4_VERIFY(Curve.Points.Num()==371);
        UE_LOG(LogTemp,Display,TEXT("LAB_P4_SCAN %s %.2f %.5f"),Name,Curve.Peak,Curve.Height);
    }
    ALabDirectToolActor *Burette=nullptr,*Clear=nullptr,*Amber=nullptr,*Jar=nullptr,*Reader=nullptr;
    ALabStationActor* Cabinet=nullptr;
    TSet<FString> Labels;
    int32 ClearCount=0,JarCount=0,AmberCount=0;
    for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
    {
        if (It->Kind==ELabToolKind::TitrationBurette) Burette=*It;
        if (It->Kind==ELabToolKind::Colorimeter) Reader=*It;
        if (It->SlotType==TEXT("clear")) { Clear=*It; ++ClearCount; }
        if (It->SlotType==TEXT("amber")) { Amber=*It; ++AmberCount; }
        if (It->SlotType==TEXT("powder")) { Jar=*It; ++JarCount; }
        for (const auto& Pair : It->CabinetLabels) Labels.Add(Pair.Key);
    }
    for (TActorIterator<ALabStationActor> It(GetWorld());It;++It)
        if (It->StationKind==ELabStationKind::SupplyCabinet) Cabinet=*It;
    P4_VERIFY(Burette && Clear && Amber && Jar && Labels.Num()==83 && Cabinet);
    P4_VERIFY(ClearCount==2 && JarCount==2 && AmberCount==1);
    P4_VERIFY(Sample->ResetVessel() && Sim->Dose(Id,TEXT("HCl-1M"),10) && Sim->RecordCurve(Id,true));
    for (int32 Drop=0;Drop<400;++Drop) Burette->Use(Sample,.01f,true);
    Burette->StopUse();
    P4_VERIFY(Sim->ReadCurve(Id,true,Curve) && Curve.Points.Num()==401 && FMath::Abs(Curve.Endpoint-10)<.06);
    UE_LOG(LogTemp,Display,TEXT("LAB_P4_CURVE %d %.3f %.3f"),Curve.Points.Num(),Curve.Endpoint,Curve.Slope);
    P4_VERIFY(Sim->RecordCurve(Id,false) && Sim->ReadCurve(Id,true,Curve) && Curve.Points.IsEmpty());
    const int32 TransferSource=Sim->CreateVessel(250.);
    P4_VERIFY(Sim->Dose(TransferSource,TEXT("water"),10.) && Sim->RecordCurve(Id,true));
    P4_VERIFY(Sim->Filter(TransferSource,Id,5.,true) && !Sim->Filter(TransferSource,Id,6.,true));
    P4_VERIFY(Sim->ReadCurve(Id,true,Curve) && Curve.Points.Num()==2 && Curve.Points.Last().X==5.);
    P4_VERIFY(Sim->RecordCurve(Id,false));
    auto Aim=[this](AActor* Actor,const UStaticMeshComponent* Part) {
        const auto Center=Part->Bounds.Origin, Extent=Part->Bounds.BoxExtent;
        for (const FVector& Offset : {FVector(-47,0,50), FVector(-31,0,12), FVector(0,-28,30)})
            for (double X : {-.8,0.,.8})
                for (double Z : {0.,-.85,.7})
                {
                    const auto Point=Center+FVector(X*Extent.X,0,Z*Extent.Z);
                    Camera->SetWorldLocationAndRotation(Point+Offset,(-Offset).Rotation());
                    if (Trace()==Actor) return true;
                }
        return false;
    };
    P4_VERIFY(Aim(Cabinet,Cabinet->Body));
    Grab();
    P4_VERIFY(Menu && Menu->CurrentPage==ELabPage::Cabinet);
    ToggleMenu();
    const double PreviousStock=Sim->Available(TEXT("potassium-thiocyanate"));
    P4_VERIFY(PreviousStock>0 && PreviousStock<100 && Sim->BuySupply(TEXT("complex-kit")));
    const double Purchased=Sim->Available(TEXT("potassium-thiocyanate"));
    P4_VERIFY(!Sim->BuySupply(TEXT("complex-kit")) && FMath::IsNearlyEqual(Purchased,PreviousStock+100));
    int32 VerifiedLabels=0;
    for (auto* Tool : {Clear,Amber,Jar})
    {
        const int32 MaterialIndex=Tool->Body->GetMaterialIndex(TEXT("PaperLabel_UV"));
        for (auto& Item:Tool->CabinetLabels)
        {
            P4_VERIFY(MaterialIndex>=0 && Tool->Restock(Item.Key,Item.Key));
            P4_VERIFY(Tool->Body->GetMaterial(MaterialIndex)==Item.Value.Get() && Tool->Chemical==Item.Key);
            ++VerifiedLabels;
        }
    }
    P4_VERIFY(VerifiedLabels==83);
    Clear->ToggleCap();
    P4_VERIFY(Clear->CapClear() && Clear->Restock(TEXT("iron-iii-chloride"),TEXT("FeCl3")) &&
        !Clear->bCapDetached && Clear->Cap->IsVisible() && !Clear->ReachWeight);
    P4_VERIFY(Clear->Restock(TEXT("potassium-thiocyanate"),TEXT("KSCN")) && Amber->Restock(TEXT("iodine"),TEXT("I2")));
    P4_VERIFY(Jar->Restock(TEXT("starch"),TEXT("Starch")) && !Clear->Restock(TEXT("starch"),TEXT("Starch")));
    P4_VERIFY(Sample->ResetVessel() && Sim->Dose(Id,TEXT("FeCl3"),.1));
    Clear->Use(Sample,1,true);
    P4_VERIFY(Sim->Available(Clear->Chemical)==Purchased);
    P4_VERIFY(Aim(Clear,Clear->Body));
    Grab();
    P4_VERIFY(Held==Clear && !Clear->Restock(TEXT("iron-iii-chloride"),TEXT("FeCl3")));
    Uncap();
    if (!Sim->Profile.bReducedMotion)
    {
        P4_VERIFY(!Clear->CapClear());
        Clear->Tick(.2f);
        P4_VERIFY(Clear->ReachWeight>.99f && !Clear->CapClear());
    }
    Clear->Tick(.8f);
    P4_VERIFY(Clear->CapClear() && Clear->ReachWeight==0 && !Clear->Cap->IsVisible());
    P4_VERIFY(Clear->bCapDetached && !Clear->Restock(TEXT("iron-iii-chloride"),TEXT("FeCl3")));
    P4_VERIFY(Aim(Burette,Burette->Body));
    Grab();
    P4_VERIFY(Held==Clear && Burette->Chemical==Clear->Chemical);
    Clear->Use(Sample,1,true);
    Clear->StopUse();
    Uncap();
    Camera->SetWorldLocationAndRotation(FVector(-100,140,150),FRotator(88,0,0));
    Grab();
    P4_VERIFY(Held==Clear && Clear->GetAttachParentActor()==this);
    Camera->SetWorldLocationAndRotation(FVector(-48,45,150),FRotator(-90,0,0));
    Grab();
    P4_VERIFY(!Held && !Clear->bCapDetached);
    P4_VERIFY(Sim->Available(Clear->Chemical)<Purchased && Sim->ReadCurve(Id,false,Curve) && Curve.Height>0);
    P4_VERIFY(Sim->BuySupply(TEXT("organic-kit")) && Sample->ResetVessel());
    Amber->ToggleCap();
    Amber->Use(Sample,1,true);
    Amber->StopUse();
    P4_VERIFY(Sim->ReadCurve(Id,false,Curve) && Curve.Height>0);
    Jar->ToggleCap();
    Jar->Use(Sample,1,true);
    Jar->StopUse();
    P4_VERIFY(Sim->ReadCurve(Id,false,Curve) && FMath::Abs(Curve.Peak-605)<2);
    UE_LOG(LogTemp,Display,TEXT("LAB_P4_CABINET_PASS materials=%d tray=E hand=E pipette=5"),VerifiedLabels);
    P4_VERIFY(Reader && Sim->BuyEquipment(ELabEquipment::Colorimeter));
    P4_VERIFY(!Sim->BuyEquipment(ELabEquipment::Colorimeter));
    Sim->SetMode(ELabMode::Forensic);
    P4_VERIFY(Sim->StartContractOnVessel(Id,TEXT("case-01")) && Sim->Evidence()==0);
    Sample->Tick(.016f);
    P4_VERIFY(Aim(Reader,Reader->Body));
    Grab();
    P4_VERIFY(Held==Reader && Aim(Sample,Sample->Glass));
    Uncap();
    P4_VERIFY(Menu && Menu->CurrentPage==ELabPage::Desk && Menu->AnalysisTab==0 &&
              Sim->AnalysisVessel==Id && (Sim->Evidence()&1));
    ToggleMenu();
    Sim->CancelContract();
    UE_LOG(LogTemp,Display,TEXT("LAB_P4_PORTABLE_PASS"));
    P4_VERIFY(Sim->SaveProfile());
    return true;
#undef P4_VERIFY
}

void ALabChemistCharacter::Phase4Frame()
{
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    auto* PC=CastChecked<APlayerController>(GetController());
    auto* Sample=NearestVessel(FVector(0,0,95),true);
    const bool Live=ReviewShot==114;
    const bool Tray=ReviewShot==107;
    const bool Reaction=ReviewShot>=108 && ReviewShot<=110;
    const FVector Eye=Live ? FVector(-54,-19,134) : Tray ? FVector(157,64,118) : Reaction ? FVector(-34,-6,110) : FVector(-131,-65,157);
    const FVector Aim=Live && Sample ? Sample->Glass->Bounds.Origin : Tray ? FVector(223,71,107) : Reaction ? FVector(0,0,100) : FVector(0,0,104);
    Camera->SetWorldLocationAndRotation(Eye,(Aim-Eye).Rotation());
    Camera->SetFieldOfView(Tray ? 61.f : Reaction ? 44.f : 80.f);
    Arms->SetVisibility(Live);
    if (ReviewFrames)
    {
        if (Live && Held && Sample && ReviewFrames<=24) Held->Use(Sample,.01f,true);
        if (Live && Held && ReviewFrames==25) Held->StopUse();
        return;
    }
    ReviewHoldUntil=FPlatformTime::Seconds()+(ReviewShot==96 ? 3. : .75);
    if (!Sample) { UE_LOG(LogTemp,Error,TEXT("No review vessel")); return; }
    const int32 Id=Sample->VesselId;
    bool Ok=true;
    auto Prepare=[&](double Water){
        Ok &= Sample->ResetVessel();
        if (Water>0) Ok &= Sim->Dose(Id,TEXT("water"),Water);
        Sim->AnalysisVessel=Id;
    };
    auto Read=[&]{
        Sample->Tick(.016f);
        Menu->ShowPage(ELabPage::Desk);
    };
    switch (ReviewShot)
    {
        case 96:
            if (Menu) ToggleMenu();
            bInLobby=false;
            Sim->SetMode(ELabMode::Synthesis);
            Sim->Profile.Credits=850;
            for (int32 Slot=0;Slot<5;++Slot) Ok &= Sim->ChangeGear(Slot) && Sim->ChangeGear(Slot);
            Sim->Notices.Reset();
            ToggleMenu();
            Menu->ShowPage(ELabPage::Career);
            Menu->StartJob(TEXT("golden-rain"),false,false);
            Ok &= Menu->TestTaskRow(TEXT("golden-rain"),true) && Menu->bConfirmCancel;
            break;
        case 97:
        {
            Sim->CancelContract();
            Menu->bConfirmCancel=false;
            Prepare(50);
            Ok &= Sim->Dose(Id,TEXT("Pb(NO3)2"),5) && Sim->Dose(Id,TEXT("KI"),10);
            Sample->Tick(.05f);
            Menu->ShowPage(ELabPage::Journal);
            auto* Eq=Sim->Profile.Journal.FindByPredicate([](const FString& Line){return Line.Contains(TEXT("PbI2"));});
            Ok &= Eq!=nullptr;
            if (Eq) {Menu->SelectedReaction=*Eq; Menu->Observation();}
            break;
        }
        case 98:
        {
            TArray<TSharedPtr<FJsonValue>> Jobs;
            Ok &= FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Sim->GetContractsJson()),Jobs);
            for (const auto& Job:Jobs)
                if (Job->AsObject()->GetIntegerField(TEXT("chapter"))<4)
                    Sim->Profile.CompletedContracts.AddUnique(Job->AsObject()->GetStringField(TEXT("id")));
            Sim->Completed=Sim->Profile.CompletedContracts.Num();
            Menu->Chapter=3;
            Menu->ChosenJob=TEXT("blood-red");
            Menu->ShowPage(ELabPage::Career);
            Ok &= Menu->TaskToggles.Num()==6;
            break;
        }
        case 99:
            Menu->Chapter=5;
            Menu->StartJob(TEXT("case-04"),true,false);
            Ok &= Sim->HasPendingContract() && Sim->GetCompositionJson(Sim->ContractVessel).IsEmpty();
            break;
        case 100:
            Sim->CancelContract();
            Menu->bDispatch=true;
            Menu->DispatchTier=3;
            Menu->Feedback.Reset();
            Menu->Refresh();
            break;
        case 101:
            Prepare(0);
            Ok &= Sim->StartDispatch(Id,721054,3);
            Ok &= Sim->Dispense(Id,TEXT("water"),2,false) && Sim->Dispatch.Used.Num()==1;
            Menu->Guess.Reset();
            Menu->Refresh();
            break;
        case 102:
            Ok &= FParse::Value(FCommandLine::Get(),TEXT("LabFixture="),Menu->Guess,false);
            Menu->Guess.ReplaceInline(TEXT(";"),TEXT(","));
            Menu->SubmitDispatch();
            Ok &= Sim->Dispatch.Graded && Sim->Dispatch.Exact;
            break;
        case 103:
            Prepare(92);
            Ok &= Sim->Dose(Id,TEXT("KMnO4-supply"),8);
            Menu->AnalysisTab=0;
            Read();
            break;
        case 104:
            Prepare(100);
            Ok &= Sim->Dose(Id,TEXT("FeCl3"),.1) && Sim->Dose(Id,TEXT("KSCN-supply"),4);
            Read();
            break;
        case 105:
        {
            Prepare(50);
            Ok &= Sim->Dose(Id,TEXT("HCl-1M"),10) && Sample->SetIndicator(3) && Sim->RecordCurve(Id,true);
            for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
                if (It->Kind==ELabToolKind::TitrationBurette)
                {
                    for (int32 Drop=0;Drop<400;++Drop) It->Use(Sample,.01f,true);
                    It->StopUse();
                    break;
                }
            FLabCurve Curve;
            Ok &= Sim->ReadCurve(Id,true,Curve) && Curve.Points.Num()==401 && FMath::Abs(Curve.Endpoint-10)<.06;
            Menu->AnalysisTab=1;
            Read();
            break;
        }
        case 106:
            Sim->SetMode(ELabMode::ChaosSandbox);
            Menu->ShowPage(ELabPage::Cabinet);
            break;
        case 107:
            ToggleMenu();
            for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
            {
                if (It->SlotType==TEXT("clear")) Ok &= It->Restock(TEXT("cobalt-chloride"),TEXT("CoCl2"));
                if (It->SlotType==TEXT("amber")) Ok &= It->Restock(TEXT("potassium-permanganate"),TEXT("KMnO4"));
                if (It->SlotType==TEXT("powder")) Ok &= It->Restock(TEXT("sodium-nitrite"),TEXT("NaNO2"));
            }
            break;
        case 108:
            Prepare(135);
            Ok &= Sim->Dose(Id,TEXT("FeCl3-supply"),3) && Sim->Dose(Id,TEXT("KSCN-supply"),24);
            break;
        case 109:
            Prepare(110);
            Ok &= Sim->Dose(Id,TEXT("FeCl3-supply"),40) && Sim->Dose(Id,TEXT("K4[Fe(CN)6]-supply"),30);
            break;
        case 110:
            Prepare(0);
            Ok &= Sim->Dose(Id,TEXT("iodine"),100) && Sim->Dose(Id,TEXT("hexane"),52);
            break;
        case 111:
            Sim->SetMode(ELabMode::Synthesis);
            ToggleMenu();
            Menu->ShowCategory(0);
            Ok &= Menu->TestClickCard(7);
            break;
        case 112:
            Prepare(0);
            Ok &= Sim->StartDispatch(Id,721054,3);
            Menu->AnalysisTab=2;
            Read();
            break;
        case 113:
            Menu->ShowPage(ELabPage::Career);
            Ok &= FParse::Value(FCommandLine::Get(),TEXT("LabPartial="),Menu->Guess,false);
            Menu->Guess.ReplaceInline(TEXT(";"),TEXT(","));
            Menu->SubmitDispatch();
            Ok &= Sim->Dispatch.Graded && !Sim->Dispatch.Exact && Sim->Dispatch.Mask!=0;
            break;
        case 114:
        {
            ToggleMenu();
            Prepare(75);
            Ok &= Sim->Dose(Id,TEXT("HCl-1M"),10) && Sample->SetIndicator(3) && Sim->RecordCurve(Id,true);
            // Use the same pickup and instrument actions as the player. Finish
            // the measurement over multiple frames so the HUD sees new points.
            for (TActorIterator<ALabDirectToolActor> It(GetWorld());It;++It)
                if (It->Kind==ELabToolKind::TitrationBurette)
                {
                    const FVector At=It->Body->Bounds.Origin;
                    for (double Height : {0.,-.85,.7})
                    {
                        const FVector Offset(-31,0,12);
                        Camera->SetWorldLocationAndRotation(At+Offset+FVector(0,0,Height*It->Body->Bounds.BoxExtent.Z),
                            (-Offset).Rotation());
                        if (Trace()==*It) { Grab(); break; }
                    }
                    Ok &= Held==*It;
                    if (Held) for (int32 Drop=0;Drop<214;++Drop) Held->Use(Sample,.01f,true);
                    break;
                }
            Camera->SetWorldLocationAndRotation(Eye,(Aim-Eye).Rotation());
            Ok &= IsValid(Held) && Trace()==Sample;
            break;
        }
    }
    Sim->Notices.Reset();
    PC->SetPause(false);
    UE_LOG(LogTemp,Display,TEXT("LAB_PHASE4A_FRAME %d %s"),ReviewShot+1,Ok ? TEXT("PASS") : TEXT("FAIL"));
}

#endif
