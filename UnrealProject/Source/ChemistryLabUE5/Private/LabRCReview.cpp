#include "LabChemistCharacter.h"
#include "LabDirectToolActor.h"
#include "LabHandIKSolverComponent.h"
#include "LabArmsAnimInstance.h"
#include "LabLiquidOpticalComponent.h"
#include "LabLocalizationSubsystem.h"
#include "LabMenuOverlay.h"
#include "LabScalabilitySubsystem.h"
#include "LabSimSubsystem.h"
#include "LabVesselActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "DynamicRHI.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "NiagaraComponent.h"
#include "Serialization/JsonSerializer.h"
#include "ShaderPipelineCache.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif
#include "UnrealClient.h"
#include "LabUiComponents.h"

// Fixed, opt-in standalone review. No console, arbitrary commands, input files
// or profile imports. Only writes under this run's Saved/LabRC.
void ALabChemistCharacter::ReleaseFrame()
{
    if (FScreenshotRequest::IsScreenshotRequested()) return;
    auto* Sim=GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    auto* Graphics=GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
    auto* Loc=GetGameInstance()->GetSubsystem<ULabLocalizationSubsystem>();
    auto* PC=CastChecked<APlayerController>(GetController());
    static const bool Bench=FParse::Param(FCommandLine::Get(),TEXT("LabRCBenchmark"));
    static const bool Matrix=FParse::Param(FCommandLine::Get(),TEXT("LabRCMatrix"));
    static const TCHAR* Codes[]={TEXT("en"),TEXT("vi"),TEXT("zh-Hans"),TEXT("ja"),TEXT("ko"),TEXT("de"),
        TEXT("fr"),TEXT("es"),TEXT("pt-BR"),TEXT("ru"),TEXT("pl"),TEXT("tr")};
    static const TCHAR* Pages[]={TEXT("Title"),TEXT("Sandbox_HUD"),TEXT("Shop"),TEXT("Settings"),
        TEXT("Career1"),TEXT("Career2"),TEXT("Career3"),TEXT("Career4"),TEXT("Career5"),TEXT("Endless"),
        TEXT("UV_Vis"),TEXT("Titration")};
    static const bool Effects=FParse::Param(FCommandLine::Get(),TEXT("Lab5FX"));
    static const bool Shell=FParse::Param(FCommandLine::Get(),TEXT("Lab5Shell"));
    static const bool WaveSamples=Shell && FParse::Param(FCommandLine::Get(),TEXT("LabWaveSamples"));
    static const TCHAR* ShellPages[]={TEXT("Loading"),TEXT("HomeHub"),TEXT("ModeSelect_4Cards"),TEXT("DailyCheckin"),
        TEXT("ShopGrid_Gold"),TEXT("Shop_Minerals"),TEXT("Shop_Detail"),TEXT("Shop_Access"),
        TEXT("Settings_GoldFrame"),TEXT("Settings_Access"),TEXT("SpecialLab"),TEXT("SpecialLab_Minerals"),TEXT("SpecialLab_Tray"),
        TEXT("Career"),TEXT("Endless"),TEXT("Sandbox_HUD"),TEXT("UV_Vis"),TEXT("Titration")
        ,TEXT("DemoEnd")
    };
    static const int32 Route[]={12,0,13,14,2,15,16,17,18,19,20,21,23,4,9,1,10,11,22};
    static const TCHAR* Shots[]={TEXT("108_Tray"),TEXT("Hood_OFF"),TEXT("Hood_ON"),TEXT("Bubbles"),
        TEXT("Spark_Na"),TEXT("Spark_K"),TEXT("Flame_Na"),TEXT("Flame_K"),TEXT("Flame_Cu"),
        TEXT("Flame_Sr"),TEXT("Flame_Ba"),TEXT("Flame_Li"),TEXT("Flame_Ca"),TEXT("Grip"),
        TEXT("Contact"),TEXT("Lift"),TEXT("Open"),TEXT("Close"),TEXT("Reduced"),TEXT("Idle"),TEXT("Pinch"),TEXT("Stopcock"),TEXT("Jar"),TEXT("Jar_Lift"),
        TEXT("Hood_Empty"),TEXT("Steam"),TEXT("Gas_Cl2"),TEXT("Gas_NH3"),
        TEXT("Reduced_Na"),TEXT("Reduced_Flame")};
    static const int32 DetailRoute[]={41,42,36,37,38,39,40,43,45,30,31,32,48,33,34,35,44,47,1,2,46,3,8,9,13,14,15,16,17,18,19,20,21,22,23};
    static const TCHAR* Details[]={TEXT("Spark_Na_WideDish"),TEXT("Spark_K_WideDish"),TEXT("Spark_Na_NarrowWarning"),
        TEXT("Glass_Broken"),TEXT("Classroom_Narrow"),TEXT("Reduced_WideDish"),TEXT("Colored_Reagent_Bottles"),
        TEXT("CoCl2_I2"),TEXT("NiSO4_KMnO4"),TEXT("K2Cr2O7_I2"),TEXT("CuSO4_Stock"),TEXT("Water"),
        TEXT("NaOH"),TEXT("Window_Focus_Highlight"),TEXT("Metal_Consumed"),TEXT("SafetyZone_Shield"),
        TEXT("Classroom_Hood_OFF"),TEXT("Thermal_Shock"),TEXT("Spark_Na")};
    static const TCHAR* Poses[]={TEXT("01_Lab_Overview"),TEXT("02_Bench_Glassware_Labels"),
        TEXT("03_Reaction_Color_Plume_Flame"),TEXT("04_FPS_Hands_View"),TEXT("05_HUD_And_Menu")};
    const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("LabRC"));
    const bool DemoPreview=LAB_DEMO_BUILD || FParse::Param(FCommandLine::Get(),TEXT("LabOpticsShell"));
    const int32 Count=Shell ? int32(UE_ARRAY_COUNT(ShellPages))-(DemoPreview ? 0 : 1) : UE_ARRAY_COUNT(Pages);
    const bool OpticsReview=FParse::Param(FCommandLine::Get(),TEXT("LabOptics"));
    static const int32 OpticRoutes[]={50,51,52,53,54,55,56,57,30,36,37,38,39,58,59,60,61,63,64,62};
    static const TCHAR* OpticNames[]={TEXT("Optics_Water_Clear"),TEXT("Optics_Water_50mL"),
        TEXT("Optics_BeerLambert_Depth"),TEXT("Optics_Permanganate"),TEXT("Optics_Thiocyanate"),
        TEXT("Optics_TwoPhase_Extraction"),TEXT("Optics_SilverMirror"),TEXT("Optics_GlassOverlap_Sorting"),
        TEXT("Optics_SparkNa_WideDish"),TEXT("Optics_ColoredBottles_Caustics"),TEXT("Optics_Cobalt"),
        TEXT("Optics_Nickel"),TEXT("Optics_Dichromate"),TEXT("Optics_Potato_DX11"),TEXT("Optics_Precipitate"),
        TEXT("Optics_Overlap_Close"),TEXT("Optics_Empty"),TEXT("Optics_Focus"),TEXT("Optics_Banner"),TEXT("Optics_Night")};
    static_assert(UE_ARRAY_COUNT(OpticNames)==UE_ARRAY_COUNT(OpticRoutes));
    const bool PourReview=FParse::Param(FCommandLine::Get(),TEXT("LabPourReview"));
    static const TCHAR* PourNames[]={TEXT("01_Pour_H2O_CloseUp"),TEXT("02_Pour_CuSO4_MidStream"),
        TEXT("03_Pour_Drip_Pipette"),TEXT("04_Pour_Tail_Cutoff"),TEXT("05_Pour_ReducedMotion"),
        TEXT("07_Potato_DX11_Pour"),TEXT("06_Glassware_CloseUp")};
    const bool Potato=FParse::Param(FCommandLine::Get(),TEXT("LabPotato"));
    const int32 End=PourReview ? (Potato ? 7 : 6) : OpticsReview ? int32(UE_ARRAY_COUNT(OpticRoutes)) : Effects ? int32(UE_ARRAY_COUNT(DetailRoute)) : Bench ? 5 : Matrix ? Count*int32(UE_ARRAY_COUNT(Codes)) : Shell ? Count : Count+int32(UE_ARRAY_COUNT(Shots));
    if (RCIndex>=End)
    {
        if (++RCFrames==12) FPlatformMisc::RequestExit(false);
        return;
    }
    const int32 RouteIndex=Matrix ? RCIndex%Count : RCIndex;
    const int32 PourIndex=RouteIndex+int32(PourReview && !Potato && RouteIndex==5);
    const int32 Fx=PourReview ? 70+PourIndex : OpticsReview ? OpticRoutes[RouteIndex] : Effects ? DetailRoute[RouteIndex] : RouteIndex-Count;
    const int32 Step=Effects ? Count+Fx : Shell && !Bench ? Route[RouteIndex] : RouteIndex;
    const FString Lang=Matrix ? Codes[RCIndex/Count] : TEXT("vi");
    const FString Dir=Bench ? Root : Root/Lang;
    const TCHAR* Page=PourReview ? PourNames[PourIndex] : OpticsReview ? OpticNames[RouteIndex] : Bench ? Poses[Step] : Shell ? ShellPages[RouteIndex] : Fx<0 ? Pages[Step] :
        Effects && Fx>=30 ? Details[Fx-30] : Effects && Fx==15 ? TEXT("Uncap_LeftHand") : Shots[Fx];
    const FString File=Dir/(FString(Page)+TEXT(".png"));
    auto Log=[&](const FString& Line) {
        FFileHelper::SaveStringToFile(Line+TEXT("\n"),*(Root/TEXT("run.tsv")),
            FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
    };
    auto Probe=[&](const TCHAR* Name,UNiagaraComponent* System,const TCHAR* Field) {
        bool HasFast=false, HasRate=false, HasValue=false;
        const bool Fast=System->GetVariableBool(TEXT("User.FastPath"),HasFast);
        const float Rate=System->GetVariableFloat(TEXT("User.EmissionHz"),HasRate);
        const float Value=System->GetVariableFloat(Field,HasValue);
        Log(FString::Printf(TEXT("emitter\t%d\t%s\t%d\t%d\t%.3f\t%.4f\t%d"),Fx,Name,
            int32(System->IsActive()),int32(Fast),Rate,Value,int32(HasFast && HasRate && HasValue)));
    };
    auto* Sample=NearestVessel(FVector(0,0,95),true);
    if (!Sample || !PC) { FPlatformMisc::RequestExit(false); return; }
    const int32 Id=Sample->VesselId;
    auto Aim=[&](FVector Eye,FVector Target,float Field) {
        Camera->bUsePawnControlRotation=false;
        Camera->SetWorldLocationAndRotation(Eye,(Target-Eye).Rotation());
        Camera->SetFieldOfView(Field);
        Focus=Trace();
    };
    auto Prepare=[&](float Water) {
        Sample->SetActorTickEnabled(true);
        Sample->ResetVessel();
        if (Water>0) Sim->Dose(Id,TEXT("water"),Water);
        Sim->AnalysisVessel=Id;
    };
    auto Dissolve=[&](const TCHAR* Powder,double Grams,double Water)
    {
        return Sim->Dose(Id,TEXT("water"),Water) && Sim->AddReagent(Id,Powder,Grams);
    };
    if (!RCFrames)
    {
        IFileManager::Get().MakeDirectory(*Dir,true);
        RCStart=FPlatformTime::Seconds();
        if (!RCIndex)
        {
            // The review owns its camera. A desktop input event must not move a
            // comparison pose between the two screenshots.
            PC->SetIgnoreLookInput(true);
            PC->SetIgnoreMoveInput(true);
            DisableInput(PC);
            if (FParse::Param(FCommandLine::Get(),TEXT("LabOpticsUltra"))) Graphics->ApplyTier(ELabGraphicsTier::Ultra_SubstrateNiagara);
            else if (!FParse::Param(FCommandLine::Get(),TEXT("LabPotato"))) Graphics->ApplyTier(ELabGraphicsTier::High_Lumen);
            auto Rows=[](const FString& Json) {
                TArray<TSharedPtr<FJsonValue>> Values;
                return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Values) ? Values.Num() : -1;
            };
            Log(FString::Printf(TEXT("catalog\t%d\t%d\t%d\t%s\t%d\t%.1f\t%s\t%d"),
                Rows(Sim->SupplyCatalog()),Rows(Sim->GetContractsJson()),Loc->Languages().Num(),
                GDynamicRHI->GetName(),int32(Graphics->ActiveTier),Graphics->ResolutionPercent,*GRHIAdapterName,UE_BUILD_SHIPPING));
            Log(FString::Printf(TEXT("limits\t%d\t%d"),ULabSimSubsystem::LastChapter,ULabSimSubsystem::LastDispatchTier));
            Sim->SetMode(ELabMode::ChaosSandbox);
            Sim->Profile.bReducedMotion=bReducedMotion=Matrix;
            Loc->Select(Lang);
        }
        Arms->SetVisibility(false);
        if (Bench)
        {
            const FVector Eye[]={{-625,155,236},{-81,-6,132},{-64,-40,113},{-140,0,154},{-140,0,154}};
            const FVector At[]={{42,-30,117},{8,2,103},{0,-12,111},{0,0,105},{0,0,105}};
            const float Field[]={89,63,52,82,90};
            Aim(Eye[Step],At[Step],Field[Step]);
            Arms->SetVisibility(Step>=3);
            if (Step==2)
            {
                // Stable synthetic optical inputs for repeatability, with both emitters active.
                Prepare(195);
                Dissolve(TEXT("copper-sulfate"),.15961,1);
                Sample->Tick(.016f);
                Sample->SetActorTickEnabled(false);
                auto* O=Sample->Optics.Get();
                Sample->Precipitate->SetVisibility(true);
                Sample->Precipitate->SetWorldScale3D(FVector(1,1,.42));
                Sample->PlumeMesh->SetVisibility(true);
                O->Liquid->SetVectorParameterValue(TEXT("AbsorbanceRGB"),FLinearColor(4,1.1f,.03f));
                O->PrecipitateMat->SetVectorParameterValue(TEXT("PrecipitateRGB"),FLinearColor(1,.56f,.005f));
                O->PrecipitateMat->SetScalarParameterValue(TEXT("PrecipitateMorphology"),1);
                const FLinearColor Gas(.42f,.105f,.024f);
                O->PlumeMat->SetVectorParameterValue(TEXT("GasPlumeRGB"),Gas);
                O->PlumeMat->SetScalarParameterValue(TEXT("GasPlumeOpacity"),.83f);
                Sample->Plume->SetVariableLinearColor(TEXT("User.GasPlumeRGB"),Gas);
                Sample->Plume->SetVariableFloat(TEXT("User.GasPlumeOpacity"),.83f);
                Sample->Plume->SetVariableFloat(TEXT("User.EmissionHz"),26);
                Sample->Plume->Activate(true);
                auto* Foam=Sample->Bubbles.Get();
                const auto Box=Sample->Fluid->Bounds.GetBox();
                Foam->SetWorldLocation(FVector(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z));
                Foam->SetVariableFloat(TEXT("User.FillHeightCm"),Box.GetSize().Z*.78f);
                Foam->SetVariableFloat(TEXT("User.RadiusCm"),1.2f);
                Foam->SetVariableFloat(TEXT("User.BubbleRateHz"),45);
                Foam->SetVariableFloat(TEXT("User.EmissionHz"),90);
                Foam->Activate(true);
                for (TActorIterator<ALabDirectToolActor> T(GetWorld());T;++T)
                    if (T->Kind==ELabToolKind::BunsenBurner) T->Use(Sample,.016f,true);
            }
        }
        else if (Shell && Step==12)
        {
            if (Menu) ToggleMenu();
            Sim->SetMode(ELabMode::Synthesis);
            Sim->Profile.bStarted=false;
            Sim->Profile.SpecialTickets=1;
            Sim->Profile.CheckinDay=Sim->Today()-1;
            Sim->Profile.CheckinStreak=2;
            Sim->Profile.TimedPassSecondsRemaining=0;
            Loc->Select(Lang);
            bInLobby=true;
            ToggleMenu();
            Menu->ShowPage(ELabPage::Loading);
            Log(FString::Printf(TEXT("edition\t%d\t%s"),LAB_DEMO_BUILD,*Lang));
        }
        else if (Step==0)
        {
            if (Menu) ToggleMenu();
            Loc->Select(Lang);
            Sample->SetActorTickEnabled(false);
            Sim->Profile.bStarted=false;
            bInLobby=true;
            ToggleMenu();
            Menu->ShowPage(ELabPage::Home);
        }
        else if (Step==1)
        {
            Sim->SetMode(ELabMode::ChaosSandbox);
            Menu->Enter();
            if (!Matrix)
            {
                Prepare(0);
                Sample->Tick(.016f);
                Probe(TEXT("empty"),Sample->Plume,TEXT("User.GasPlumeOpacity"));
            }
            Prepare(90);
            Dissolve(TEXT("copper-sulfate"),1.5961,10);
            if (WaveSamples && Sample->SetIndicator(4))
                Log(FString::Printf(TEXT("indicator\t%s\t%d\t%s"),*Lang,Sample->ActiveIndicatorId,
                    *Loc->Text(TEXT("Dye4"))));
            Sample->Tick(.016f);
            Aim(FVector(-68,1,116),FVector(0,0,102),51);
        }
        else if (Fx<0)
        {
            if (!Menu) ToggleMenu();
            if (Step==13) Menu->ShowPage(ELabPage::Modes);
            if (Step==14) Menu->ShowPage(ELabPage::Daily);
            if (Step==2) Menu->ShowCategory(3);
            if (Step==15) Menu->ShowCategory(5);
            if (Step==16) Menu->InspectProduct(0);
            if (Step==17) Menu->ShowCategory(6);
            if (Step==18) Menu->ShowPage(ELabPage::Audio);
            if (Step==19) Menu->ShowPage(ELabPage::Access);
            if (Step==20) Menu->ShowPage(ELabPage::Special);
            if (Step==21)
            {
                const bool Granted=Sim->StartSpecial();
                Log(FString::Printf(TEXT("pass\t%d\t%.0f\t%d\t%.0f"),int32(Granted),Sim->Profile.TimedPassSecondsRemaining,
                    Sim->Profile.SpecialTickets,Sim->Available(TEXT("calcite"))));
                Menu->CabinetType=4;
                Menu->ShowPage(ELabPage::Cabinet);
            }
            if (Step==23)
            {
                auto* Mineral=StageSupply(TEXT("calcite"));
                Log(FString::Printf(TEXT("mineral\t%d\t%s"),int32(Mineral!=nullptr),
                    Mineral ? *Mineral->Chemical : TEXT("")));
                Menu->Enter();
                Aim(FVector(158,35,121),FVector(223,35,106),61);
            }
            if (Step==22) Menu->ShowPage(ELabPage::DemoEnd);
            if (Shell && Step==4) Sim->StopSpecial();
            if (Step==3) Menu->ShowPage(ELabPage::Video);
            if (Step>=4 && Step<=9)
            {
                Menu->Chapter=Step<=8 ? Step-3 : 0;
                Menu->bDispatch=Step==9;
                Menu->ChosenJob.Reset();
                Menu->ShowPage(ELabPage::Career);
            }
            if (Step==10 || Step==11)
            {
                Prepare(Step==10 ? 92 : 50);
                if (Step==10)
                {
                    if (WaveSamples) Dissolve(TEXT("copper-sulfate"),1.27688,8);
                    else Dissolve(TEXT("potassium-permanganate"),.012643,8);
                }
                else
                {
                    Sim->Dose(Id,TEXT("HCl-1M"),10);
                    Sample->SetIndicator(3);
                    Sim->RecordCurve(Id,true);
                    for (TActorIterator<ALabDirectToolActor> T(GetWorld());T;++T)
                        if (T->Kind==ELabToolKind::TitrationBurette)
                        {
                            // Prepare finite base in a separate vessel before recording drops.
                            for (TActorIterator<ALabVesselActor> Source(GetWorld());Source;++Source)
                                if (*Source!=Sample && Source->IsContractVessel() && Source->CapacityMl>=20 &&
                                    !Source->bUnderHood && Source->ResetVessel() &&
                                    Sim->Dose(Source->VesselId,TEXT("water"),20) &&
                                    Sim->AddReagent(Source->VesselId,TEXT("sodium-hydroxide"),.8))
                                {
                                    Source->Tick(.016f);
                                    T->ResetTool();
                                    T->Use(*Source,.01f,true);
                                    break;
                                }
                            for (int32 I=0;I<400;++I) T->Use(Sample,.01f,true);
                            T->StopUse();
                            break;
                        }
                }
                Sample->Tick(.016f);
                FLabCurve Curve;
                Sim->ReadCurve(Id,Step==11,Curve);
                Log(FString::Printf(TEXT("curve\t%s\t%d\t%d"),*Lang,Step,Curve.Points.Num()));
                if (WaveSamples && Step==10 && !Curve.Points.IsEmpty())
                    Log(FString::Printf(TEXT("copper\t%s\t%.0f\t%.0f\t%.0f\t%.4f"),*Lang,
                        Curve.Points[0].X,Curve.Points.Last().X,Curve.Peak,Curve.Height));
                Menu->AnalysisTab=Step-10;
                Menu->ShowPage(ELabPage::Desk);
            }
        }
        else if (PourReview)
        {
            if (ReviewPourTool.IsValid()) ReviewPourTool->ResetTool();
            ReviewPourTool.Reset();
            ClearHighlights();
            Sim->Profile.bReducedMotion=bReducedMotion=Fx==74;
            Prepare(135);
            if (Fx==71) Sim->AddReagent(Id,TEXT("copper-sulfate"),.104);
            Sample->Tick(.016f);
            if (Fx==76)
            {
                // Group the actual imported glassware on the rack bench in this
                // disposable -game world. No edits to the playable map.
                Sample->SetActorLocation(FVector(-57,-98,95));
                for (TActorIterator<ALabVesselActor> V(GetWorld());V;++V)
                    if (V->Glass->GetStaticMesh() && V->Glass->GetStaticMesh()->GetName().Contains(TEXT("Beaker250")))
                    {
                        V->SetActorLocation(FVector(-58,-109,95));
                        break;
                    }
                Aim(FVector(-95,-88,117),FVector(-52,-107,101),43);
            }
            else
            {
                const bool Pipette=Fx==72;
                auto* Water=StageSupply(TEXT("water"));
                for (TActorIterator<ALabDirectToolActor> T(GetWorld());T;++T)
                    if (Pipette ? T->Kind==ELabToolKind::GraduatedPipette :
                        *T==Water)
                    {
                        ReviewPourTool=*T;
                        if (Pipette && Water)
                        {
                            T->Chemical=Water->Chemical;
                            T->StockTint=Water->StockTint;
                        }
                        T->Body->SetSimulatePhysics(false);
                        T->Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                        T->Footprint->SetVisibility(false);
                        if (T->HasCap() && !T->bCapDetached) T->ToggleCap();
                        T->Flow=Pipette ? 1.25f : 6.f;
                        T->SetActorRotation(FRotator(0,0,Pipette ? 0 : -102));
                        const FVector Source=Sample->SurfaceCenter+FVector(0,Pipette ? .3 : 5.,16.);
                        T->AddActorWorldOffset(Source-T->OutletPosition(bReducedMotion));
                        const FVector At=Sample->SurfaceCenter+FVector(0,1.3,6.7);
                        Aim(At+FVector(-36,-9,12),At,53);
                        break;
                    }
                if (!ReviewPourTool.IsValid()) { FPlatformMisc::RequestExit(false); return; }
            }
        }
        else if (Fx>=30)
        {
            Sim->Profile.bClassroom=Fx==34 || Fx==46;
            Sim->Profile.bReducedMotion=bReducedMotion=Fx==35;
            ALabVesselActor* Dish=nullptr;
            for (TActorIterator<ALabVesselActor> V(GetWorld()); V; ++V)
            {
                if (V->bWideDish) Dish=*V;
                if (V->bUnderHood) { V->ResetVessel(); V->SetActorTickEnabled(true); }
            }
            if (!Dish) { FPlatformMisc::RequestExit(false); return; }
            Sample->ResetVessel();
            Dish->ResetVessel();
            if (OpticsReview && Fx>=50)
            {
                if (Fx!=61) Prepare(Fx==51 ? 50 : Fx==55 ? 85 : Fx==56 ? 110 : 125);
                if (Fx==62) Sim->SolarHour=0;
                if (Fx==64)
                {
                    ClearHighlights();
                }
                if (Fx==60 || Fx==62 || Fx==63 || Fx==64) Dissolve(TEXT("copper-sulfate"),1.5961,10);
                if (Fx==50)
                    for (float Fill : {.1f,.25f,.5f,.75f,1.f})
                        Log(FString::Printf(TEXT("volume\t%.4f\t%.7f\t%.7f"),Fill,
                            ULabLiquidOpticalComponent::HeightFraction(Fill,.5f,false),
                            ULabLiquidOpticalComponent::HeightFraction(Fill,1.f,false)));
                if (Fx==52 || Fx==57 || Fx==58 || Fx==59) Dissolve(TEXT("copper-sulfate"),1.5961,10);
                if (Fx==53) Dissolve(TEXT("potassium-permanganate"),.00316,2);
                if (Fx==54)
                {
                    Dissolve(TEXT("iron-iii-chloride"),.01622,1);
                    Dissolve(TEXT("potassium-thiocyanate"),.004,1);
                }
                if (Fx==55)
                {
                    Dissolve(TEXT("iodine"),.006345,25);
                    Sim->Dose(Id,TEXT("hexane"),65);
                    Sample->ManualStirTime=2;
                }
                if (Fx==56)
                {
                    Dissolve(TEXT("silver-nitrate"),1.6987,10);
                    Sim->AddReagent(Id,TEXT("glucose"),2);
                    Sim->Dose(Id,TEXT("ammonia"),5);
                }
                if (Fx==59) Dissolve(TEXT("sodium-hydroxide"),.8,20);
                for (int32 Frame=0;Frame<60;++Frame) Sample->Tick(.05f);
                Sample->SetActorTickEnabled(false);
                const auto& V=Sample->Visual;
                Log(FString::Printf(TEXT("optical\t%d\t%.5f\t%.5f\t%.5f\t%.5f\t%.5f\t%s"),Fx,
                    V.LiquidVolumeLitres,Sample->Optics->SurfaceFraction,V.OrganicLayerFraction,
                    V.SilverMirrorCoverage,V.PrecipitateHeightM,*V.AbsorbanceRGB.ToString()));
                if (Fx==64) Aim(FVector(-41,-20,108),FVector(0,0,100),58);
                else if (Fx==63)
                {
                    Aim(FVector(-31,-6,106),FVector(0,0,101.7),48);
                    UpdateFocus(.016f);
                    Log(FString::Printf(TEXT("focus\t%d\t%d"),int32(HighlightedParts.Contains(Sample->Glass.Get())),int32(Sample->Glass->bRenderCustomDepth)));
                }
                else if (Fx==60) Aim(FVector(-29,-22,104),FVector(0,0,100),44);
                else if (Fx==57) Aim(FVector(-55,-6,110),FVector(9,2,101),38);
                else Aim(FVector(-31,-6,106),FVector(0,0,101.7),48);
            }
            else if (Fx==45)
            {
                Aim(FVector(-107,14,129),FVector(-43,63,105),46);
                Sim->Dose(Dish->VesselId,TEXT("water"),425);
                Dish->Tick(.02f);
            }
            else if (Fx==46)
            {
                Sim->bHoodOn=false;
                Aim(FVector(-45,-381,115),FVector(0,-425,112),55);
                for (TActorIterator<ALabVesselActor> V(GetWorld()); V; ++V)
                    if (V->bUnderHood)
                    {
                        Sim->Dose(V->VesselId,TEXT("nitric-acid"),10);
                        Sim->AddReagent(V->VesselId,TEXT("Cu"),.1);
                        V->Tick(.62f);
                        V->SetActorTickEnabled(false);
                    }
            }
            else if (Fx==47)
            {
                Prepare(50);
                Sim->Heat(Id,21000,1);
                Sample->Tick(.02f);
                Sample->SetActorTickEnabled(false);
                Aim(FVector(-24,-15,17+95),FVector(0,0,97),49);
                Log(FString::Printf(TEXT("shock\t%d\t%d"),int32(Sample->bBroken),int32(Sample->Fragments->IsVisible())));
            }
            else if (Fx<=35 || Fx==44 || Fx==48)
            {
                const bool Wide=Fx==30 || Fx==31 || Fx==35 || Fx==44;
                auto* Target=Wide ? Dish : Sample;
                const int32 SurfaceId=Target->VesselId;
                Target->SetActorTickEnabled(false);
                Sim->Dose(SurfaceId,TEXT("water"),Wide ? 425 : 134);
                Sim->AddReagent(SurfaceId,Fx==31 ? TEXT("potassium") : TEXT("sodium"),.28);
                FVector First;
                double MinGap=100,ErrorZ=0,ErrorCenter=0,Motion=0;
                int32 Samples=0;
                const int32 Limit=Fx==33 || Fx==34 ? 58 : Fx==44 ? 240 : 23;
                for (int32 I=0;I<Limit && !Target->bBroken;++I)
                {
                    Target->Tick(.02f);
                    if (!Target->MetalBead->IsVisible()) continue;
                    const FVector Metal=Target->MetalBead->GetComponentLocation();
                    if (!Samples) First=Metal;
                    Motion=FMath::Max(Motion,FVector::Dist(Metal,First));
                    const double Lateral=FVector::Dist2D(Metal,Target->SurfaceCenter);
                    MinGap=FMath::Min(MinGap,Target->SurfaceRadius-Lateral-Target->BubbleRadius-.21);
                    ErrorZ=FMath::Max(ErrorZ,FMath::Abs(Metal.Z-Target->SurfaceCenter.Z));
                    ErrorCenter=FMath::Max(ErrorCenter,FVector::Dist(Metal,Target->Bubbles->GetComponentLocation()));
                    ++Samples;
                }
                const auto& Snapshot=Target->Visual;
                Log(FString::Printf(TEXT("surface\t%d\t%d\t%.4f\t%.5f\t%.5f\t%.4f\t%d\t%d\t%d\t%d\t%.5f\t%.5f\t%.4f"),Fx,
                    Samples,MinGap,ErrorZ,ErrorCenter,Motion,int32(Target->bBroken),int32(Snapshot.bNarrowRisk),
                    int32(Target->MetalBead->IsVisible()),int32(Target->SurfaceFlame->IsVisible()),
                    Snapshot.SodiumMol,Snapshot.PotassiumMol,Target->Glow->Intensity));
                if (Fx!=33 && Fx!=44)
                {
                    Probe(TEXT("surface"),Target->Bubbles,TEXT("User.SurfaceMode"));
                    Probe(TEXT("spark"),Target->Bubbles,TEXT("User.SparkBurst"));
                }
                const FVector Center=Target->GetActorLocation();
                if (Fx==48) Aim(FVector(-34,-6,104),FVector(0,0,102),47);
                else if (Wide) Aim(Center+FVector(-15.5,-22.,16.5),Center+FVector(0,0,2.75),49);
                else Aim(Center+FVector(-30.,-8.,12.),Center+FVector(0,0,Fx==33 ? 2.1 : 6.9),49);
            }
            else if (Fx>=36 && Fx<=39)
            {
                static const TCHAR* Salts[]={TEXT("iron-iii-chloride"),TEXT("cobalt-chloride"),
                    TEXT("nickel-sulfate"),TEXT("potassium-dichromate")};
                ReturnSupplies(true);
                for (const TCHAR* Key : {Salts[Fx-36],Fx%2 ? TEXT("iodine") : TEXT("potassium-permanganate")})
                {
                    auto* Jar=StageSupply(Key);
                    const bool Ready=Jar && Jar->IsJar() && !Jar->IsHidden();
                    Log(FString::Printf(TEXT("stock\t%d\t%s\t%d\t%s"),Fx,Key,int32(Ready),
                        Ready ? *Jar->StockTint.ToFColorSRGB().ToHex() : TEXT("")));
                }
                Aim(FVector(179,35.5,116),FVector(223,35.5,105),53);
            }
            else if (Fx==40)
                Aim(FVector(-13,18,108),FVector(21,16,102),45);
            else
            {
                Prepare(157);
                if (Fx==42) Dissolve(TEXT("sodium-hydroxide"),1.,25);
                Sample->Tick(.02f);
                Sample->SetActorTickEnabled(false);
                if (Fx==43) Aim(FVector(-73,2,122),FVector(0,0,102),60);
                else Aim(FVector(-33,-6,104),FVector(0,0,101),41);
            }
        }
        else if (Fx==0)
        {
            ToggleMenu();
            Aim(FVector(158,35,121),FVector(223,35,106),61);
            ReturnSupplies(true);
            for (const auto* Key : {TEXT("water"),TEXT("hydrogen-peroxide"),TEXT("copper-sulfate"),
                TEXT("sodium"),TEXT("sodium-hydroxide")}) StageSupply(Key);
            Aim(FVector(140,51,122),FVector(223,51,106),69);
        }
        else if (Fx<=2 || (Fx>=24 && Fx<=27))
        {
            if (Fx==24 && Held)
            {
                Held->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                Held->ResetTool();
                Held=nullptr;
            }
            Sim->bHoodOn=Fx==2 || Fx>=24;
            Aim(FVector(-45,-381,115),FVector(0,-425,112),55);
            for (TActorIterator<ALabVesselActor> V(GetWorld());V;++V)
                if (V->bUnderHood)
                {
                    V->ResetVessel();
                    if (Fx<=2)
                    {
                        Sim->Dose(V->VesselId,TEXT("nitric-acid"),10);
                        Sim->AddReagent(V->VesselId,TEXT("Cu"),.1);
                    }
                    else if (Fx==25)
                    {
                        Sim->Dose(V->VesselId,TEXT("water"),35);
                        Sim->Heat(V->VesselId,12000,1);
                    }
                    else if (Fx==26)
                    {
                        Sim->Dose(V->VesselId,TEXT("water"),5);
                        Sim->AddReagent(V->VesselId,TEXT("potassium-permanganate"),.008);
                        Sim->Dose(V->VesselId,TEXT("HCl-1M"),10);
                    }
                    else if (Fx==27)
                    {
                        Sim->Dose(V->VesselId,TEXT("ammonia"),10);
                        Sim->Heat(V->VesselId,900,1);
                    }
                    V->Tick(Fx==27 ? .35f : Effects && Fx<=2 ? .62f : .016f);
                    V->SetActorTickEnabled(false);
                    if (Fx>=24)
                    {
                        const auto& C=V->Visual.GasPlumeRGB;
                        Log(FString::Printf(TEXT("vapor\t%d\t%.3f\t%.3f\t%.3f\t%.3f\t%.4f\t%d"),Fx,
                            V->Visual.TemperatureC,C.R,C.G,C.B,V->Visual.GasPlumeOpacity,int32(V->Plume->IsActive())));
                        Probe(Fx==24 ? TEXT("empty") : TEXT("vapor"),V->Plume,TEXT("User.GasPlumeOpacity"));
                        continue;
                    }
                    Probe(TEXT("hood"),V->Plume,TEXT("User.HoodSuction"));
                    Log(FString::Printf(TEXT("hood\t%d\t%.4f\t%d"),Fx,V->Visual.GasPlumeOpacity,int32(V->Plume->IsActive())));
                }
        }
        else if (Fx<=5 || Fx==28)
        {
            Sim->Profile.bClassroom=false;
            if (Fx==28) bReducedMotion=Sim->Profile.bReducedMotion=true;
            if (Fx==3 || Fx==28)
                for (TActorIterator<ALabVesselActor> V(GetWorld());V;++V)
                    if (V->bUnderHood) { V->ResetVessel(); V->SetActorTickEnabled(true); }
            Prepare(138);
            Sample->Bubbles->DeactivateImmediate();
            Aim(FVector(-34,-6,104),FVector(0,0,Fx==3 ? 99 : 102),Fx==3 ? 32 : 47);
            if (Fx==3)
            {
                Sim->Dose(Id,TEXT("hydrogen-peroxide"),10);
                Sim->AddReagent(Id,TEXT("MnO2"),1);
                Sample->Tick(.15f);
                Sample->SetActorTickEnabled(false);
            }
            else
            {
                Sim->AddReagent(Id,Fx==5 ? TEXT("potassium") : TEXT("sodium"),.1);
                // Sample the same point in each short burst, independent of
                // the previous PNG readback or the frame rate of this RHI.
                Sample->Tick(.15f);
                Sample->Tick(.01f);
                Sample->SetActorTickEnabled(false);
            }
            bool Valid=false;
            if (Fx==28) Probe(TEXT("quiet_spark"),Sample->Bubbles,TEXT("User.Motion"));
            else Probe(TEXT("bubbles"),Sample->Bubbles,TEXT("User.SparkBurst"));
            const float Height=Sample->Bubbles->GetVariableFloat(TEXT("User.FillHeightCm"),Valid);
            Log(FString::Printf(TEXT("fill\t%d\t%.3f\t%.3f\t%s\t%d"),Fx,Height,Sample->Optics->SurfaceFraction,
                *Sample->Bubbles->GetComponentLocation().ToString(),int32(Valid)));
        }
        else if (Fx<=12 || Fx==29)
        {
            const TCHAR* Salts[]={TEXT("NaCl"),TEXT("KI"),TEXT("CuSO4"),TEXT("SrCl2"),TEXT("BaCl2"),TEXT("LiCl"),TEXT("CaCl2")};
            Prepare(10);
            Sim->AddReagent(Id,Salts[Fx==29 ? 2 : Fx-6],.1);
            for (TActorIterator<ALabDirectToolActor> T(GetWorld());T;++T)
                if (T->Kind==ELabToolKind::BunsenBurner)
                {
                    T->Use(Sample,.016f,true);
                    const FVector At=T->FlameMesh->Bounds.Origin;
                    Aim(At+FVector(-32,-9,4),At-FVector(0,0,.75),37);
                    FLinearColor C;
                    float Power=0;
                    Sim->GetFlameColor(Id,C,Power);
                    if (Fx==29)
                    {
                        Probe(TEXT("quiet_flame"),T->FlameVfx,TEXT("User.Motion"));
                        break;
                    }
                    Probe(TEXT("flame"),T->FlameVfx,TEXT("User.Motion"));
                    Log(FString::Printf(TEXT("flame\t%d\t%.3f\t%.3f\t%.3f\t%.3f\t%d"),Fx,C.R,C.G,C.B,Power,int32(T->FlameVfx->IsActive())));
                    break;
                }
        }
        if (Fx>=19 && Fx<=22)
        {
            bReducedMotion=Sim->Profile.bReducedMotion=(Fx==19);
            Arms->SetVisibility(true);
            if (Held)
            {
                Held->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                Held->ResetTool();
                Held=nullptr;
            }
        }
        if ((Bench && Step==3) || Fx==13 || (Fx>=20 && Fx<=22))
        {
            if (!Bench) Aim(FVector(-140,0,154),FVector(0,0,105),82);
            Arms->SetVisibility(true);
            auto* Stock=Fx==20 || Fx==21 ? nullptr : StageSupply(Fx==22 ? TEXT("copper-sulfate") : TEXT("water"));
            for (TActorIterator<ALabDirectToolActor> T(GetWorld());T;++T)
                if (Fx==20 ? T->Kind==ELabToolKind::GraduatedPipette :
                    Fx==21 ? T->Kind==ELabToolKind::TitrationBurette :
                    *T==Stock && T->HasCap())
                {
                    Held=*T;
                    Held->Body->SetSimulatePhysics(false);
                    Held->Footprint->SetVisibility(false);
                    Held->Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    const FName Socket(TEXT("tool_grip_r"));
                    Held->AttachToComponent(Arms,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Socket);
                    GripPivot=Hands->GripPoint(Held);
                    GripRotation=Arms->GetSocketQuaternion(Socket).Inverse()*Camera->GetComponentQuat()
                                *ULabHandIKSolverComponent::ToolGripRotation(Held,bReducedMotion);
                    break;
                }
        }
        if (Fx==23 && Held)
        {
            Arms->SetVisibility(true);
            Uncap();
            Held->SetActorTickEnabled(false);
            Held->Tick(.42f);
        }
        if (Fx>=14 && Fx<=18)
        {
            Arms->SetVisibility(true);
            if (Fx==18) Sim->Profile.bReducedMotion=bReducedMotion=true;
            if (Held)
            {
                if (Fx==14 || Fx==17 || Fx==18) Uncap();
                Held->SetActorTickEnabled(false);
                Held->Tick(Fx==14 ? .21f : Fx==15 ? .21f : Fx==17 ? .34f : .8f);
            }
        }
        Sim->Notices.Reset();
        PC->SetPause(false);
    }
    ++RCFrames;
    if (PourReview && ReviewPourTool.IsValid())
    {
        auto* Tool=ReviewPourTool.Get();
        Tool->UpdateStockSlosh(.016f,bReducedMotion);
        Tool->Use(Sample,1.f/60,RCFrames==1);
        Tool->UpdateStream(Sample,1.f/60,bReducedMotion);
    }
#if WITH_EDITOR
    // Cold SM5 material permutations can finish after the first rendered
    // frames. Wait for shader application, independently of the PSO counter.
    // The first visible draw can request additional SM5 permutations.
    // Drain those requests after the renderer has seen each new material.
    if ((RCFrames==1 && (!RCIndex || Effects)) ||
        (RCFrames==10 && (PourReview || (OpticsReview && (Fx==50 || Fx==56)) || (Effects && (Fx==30 || Fx==33 || Fx==1)) ||
                          (Shell && Step==0 && RCIndex==1))))
    {
        FlushRenderingCommands();
        FAssetCompilingManager::Get().FinishAllCompilation();
        if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
        FlushRenderingCommands();
        RCStart=FPlatformTime::Seconds();
    }
#endif
    if (FShaderPipelineCache::NumPrecompilesRemaining()>0 && FPlatformTime::Seconds()-RCStart<30.)
    {
        // Warm-up starts with the first settled frame, not during PSO compilation.
        RCFrames=1;
        return;
    }
    if (Fx==13 || (Fx>=19 && Fx<=22))
        if (const auto* Anim=Cast<ULabArmsAnimInstance>(Arms->GetAnimInstance()))
            if (RCFrames==2 || Anim->Transition<1)
                Log(FString::Printf(TEXT("fade\t%d\t%d\t%d\t%.5f\t%.3f"),Fx,RCFrames,
                    int32(Anim->bInstant),Anim->Transition,(FPlatformTime::Seconds()-RCStart)*1000.));
    const double Now=FPlatformTime::Seconds();
    if (Bench)
    {
        if (RCFrames>120) RCIntervals.Add((Now-RCLast)*1000.);
        RCLast=Now;
        if (RCIntervals.Num()<300) return;
        double Total=0;
        for (double Ms:RCIntervals) Total+=Ms;
        RCIntervals.Sort();
        Log(FString::Printf(TEXT("fps\t%s\t%.2f\t%.2f\t%.2f"),Poses[Step],300000./Total,RCIntervals[284],RCIntervals.Last()));
        RCIntervals.Reset();
    }
    else if (Fx==4 || Fx==5 || Fx==28)
    {
        if (RCFrames<14 || Now-RCStart<.32) return;
        Log(FString::Printf(TEXT("spark\t%d\t%.4f\t%d"),Fx,Sample->SparkTime,int32(Sample->Bubbles->IsActive())));
    }
    else if (Fx==14 || Fx==15 || Fx==17)
    {
        if (RCFrames<12 || Now-RCStart<.25) return;
    }
    else if (RCFrames<(RCIndex==0 ? 110 : Matrix ? 10 : 18) ||
             Now-RCStart<(Matrix ? .10 : Fx==1 || Fx==2 || Fx==46 || (Fx>=25 && Fx<=27) ? 1.5 : Fx==3 ? .9 : Effects ? .91 : Fx==16 ? .8 : .42)) return;
    if (PourReview && ReviewPourTool.IsValid())
    {
        auto* Tool=ReviewPourTool.Get();
        if (Fx==73)
        {
            Tool->StopUse();
            Tool->UpdateStream(nullptr,.074f,false);
        }
        Log(FString::Printf(TEXT("pour\t%d\t%.3f\t%.3f\t%d\t%d\t%.3f\t%s"),Fx,Tool->StreamAge,
            Tool->TailAge,int32(bReducedMotion),int32(Tool->PourDroplets && Tool->PourDroplets->IsActive()),
            Sample->GetFoamLife(),*Tool->StockTint.ToString()));
    }
    if (Fx==3) Log(FString::Printf(TEXT("bubbles\t%.3f\t%d"),Sample->Visual.BubbleRateHz,int32(Sample->Bubbles->IsActive())));
    if (!Bench && Fx>=13 && Fx<=23)
        Log(FString::Printf(TEXT("pose\t%d\t%d\t%d\t%d"),Fx,Hands->Pose,int32(bReducedMotion),int32(Arms->DoesSocketExist(TEXT("tool_grip_r")))));
    if (Fx>=13 && Fx<24 && Held)
        Log(FString::Printf(TEXT("hand\t%d\t%.3f\t%.3f\t%s\t%s\t%s"),Fx,Held->ReachWeight,Held->Twist(),
            *Arms->GetComponentScale().ToString(),*Arms->GetSocketLocation(TEXT("middle_01_l")).ToString(),*Held->Cap->Bounds.Origin.ToString()));
    if (Menu)
    {
        int32 Labels=0;
        FString Findings;
        LabShell::MeasureLabText(Menu.ToSharedRef(),Labels,Findings);
        Log(FString::Printf(TEXT("layout\t%s\t%s\t%d%s"),*Lang,*FPaths::GetBaseFilename(File),Labels,*Findings));
    }
    Log(FString::Printf(TEXT("shot\t%d\t%s\t%s"),RCIndex,*Loc->Language(),*FPaths::GetBaseFilename(File)));
    const bool ShowHud=Effects && (Fx==32 || Fx==33 || Fx==34 || Fx==43 || Fx==1 || Fx==2 || Fx==46);
    if (Effects && (Fx==43 || Fx==1 || Fx==2 || Fx==46))
        Log(FString::Printf(TEXT("focus\t%d\t%d\t%.4f\t%.4f"),Fx,int32(!HighlightedParts.IsEmpty()),Sim->ExposureSeconds(),BlurAmount));
    FScreenshotRequest::RequestScreenshot(File,Bench ? Step==4 : Fx<0 || ShowHud,false);
    ++RCIndex;
    RCFrames=0;
}
