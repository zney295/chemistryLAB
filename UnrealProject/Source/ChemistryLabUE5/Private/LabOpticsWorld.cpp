#include "LabOpticsWorld.h"
#include "LabVesselActor.h"
#include "LabDirectToolActor.h"
#include "LabGasCollectorActor.h"
#include "LabLiquidOpticalComponent.h"
#include "LabScalabilitySubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/RectLight.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "NiagaraComponent.h"

TStatId ULabOpticsWorld::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(ULabOpticsWorld,STATGROUP_Tickables);
}

void ULabOpticsWorld::Tick(float Dt)
{
    auto* World=GetWorld();
    auto* PC=World->GetFirstPlayerController();
    if (!PC || !World->HasBegunPlay() || !World->GetGameInstance()) return;
    auto* Graphics=World->GetGameInstance()->GetSubsystem<ULabScalabilitySubsystem>();
    if (!Graphics) return;
    const bool Fast=Graphics->ActiveTier<=ELabGraphicsTier::Balanced_BakedSSR;
    const bool Changed=PreviousTier!=int32(Graphics->ActiveTier);
    if (Clusters.IsEmpty())
    {
        for (TActorIterator<ALabVesselActor> It(World);It;++It) Clusters.Add(*It);
        for (TActorIterator<ALabDirectToolActor> It(World);It;++It) Clusters.Add(*It);
        for (TActorIterator<ALabGasCollectorActor> It(World);It;++It) Clusters.Add(*It);
        for (TActorIterator<ADirectionalLight> It(World);It;++It) Sun=*It;
    }
    ALabVesselActor* Host=nullptr;
    for (auto& Entry:Clusters)
        if ((Host=Cast<ALabVesselActor>(Entry.Get()))) break;
    if (!Host || !Host->Sim) return;
    if (Changed)
        for (TActorIterator<class ARectLight> It(World);It;++It)
            if (It->Tags.Contains(TEXT("LabStrip")))
            {
                It->GetLightComponent()->SetLightingChannels(false,true,false);
                It->GetLightComponent()->SetVisibility(!Fast);
            }
    if (Changed && Host->GlassLibrary.Num()==4)
    {
        // Keep the same mesh and stencil. Swap only glass slots, never labels.
        auto SwapGlass=[&](UStaticMeshComponent* Mesh, ALabVesselActor* Vessel)
        {
            for (int32 I=0;I<Mesh->GetNumMaterials();++I)
            {
                auto* Mat=Mesh->GetMaterial(I);
                if (!Mat) continue;
                int32 Slot=Host->GlassLibrary.IndexOfByKey(Mat->GetMaterial());
                if (Slot<0) continue;
                Mesh->SetLightingChannels(true,true,false);
                Mesh->SetMaterial(I,Host->GlassLibrary[(Slot%2)+(Fast ? 2 : 0)]);
                if (Vessel)
                {
                    auto* Glass=Mesh->CreateDynamicMaterialInstance(I);
                    Vessel->Optics->GlassMat=Glass;
                    Glass->SetScalarParameterValue(TEXT("WallMm"),Vessel->bWideDish ? 3.f : Vessel->RackNumber ? .95f : 2.f);
                    Glass->SetScalarParameterValue(TEXT("FastPath"),Fast);
                }
            }
        };
        for (auto& Entry:Clusters)
            if (auto* Vessel=Cast<ALabVesselActor>(Entry.Get())) SwapGlass(Vessel->Glass,Vessel);
            else if (auto* Tool=Cast<ALabDirectToolActor>(Entry.Get()))
            {
                SwapGlass(Tool->Body,nullptr);
                SwapGlass(Tool->Cap,nullptr);
            }
            else if (auto* Gas=Cast<ALabGasCollectorActor>(Entry.Get()))
            {
                SwapGlass(Gas->PneumaticTrough,nullptr);
                SwapGlass(Gas->GasJar,nullptr);
                SwapGlass(Gas->GasPlate,nullptr);
            }
        PreviousTier=int32(Graphics->ActiveTier);
    }
    FVector Eye;
    FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    const FVector Forward=View.Vector();
    struct FCluster { AActor* Actor; double Depth; };
    TArray<FCluster,TInlineAllocator<96>> Order;
    for (auto& Entry:Clusters)
        if (auto* Actor=Entry.Get())
        {
            const auto* Root=Actor->GetRootComponent();
            Order.Add({Actor,FVector::DotProduct(Root->Bounds.Origin-Eye,Forward)});
        }
    Order.Sort([](const FCluster& A,const FCluster& B)
    {
        return A.Depth==B.Depth ? A.Actor->GetUniqueID()<B.Actor->GetUniqueID() : A.Depth>B.Depth;
    });
    auto Layer=[](UPrimitiveComponent* C,int32 N)
    {
        if (C && C->TranslucencySortPriority!=N) C->SetTranslucentSortPriority(N);
    };
    int32 Base=8;
    for (const auto& Item:Order)
    {
        if (auto* V=Cast<ALabVesselActor>(Item.Actor))
        {
            Layer(V->Fluid,Base);
            Layer(V->Precipitate,Base+1);
            Layer(V->PrecipitateFall,Base+2);
            Layer(V->PhaseLine,Base+2);
            Layer(V->Glass,Base+3);
            Layer(V->WaterLine,Base+4);
            Layer(V->Bubbles,Base+5);
            Layer(V->SurfaceFlame,Base+6);
            Layer(V->PlumeMesh,Base+7);
            Layer(V->Plume,Base+7);
        }
        else if (auto* T=Cast<ALabDirectToolActor>(Item.Actor))
        {
            Layer(T->StockLiquid,Base);
            Layer(T->Body,Base+3);
            Layer(T->Cap,Base+4);
            Layer(T->FlameMesh,Base+5);
            Layer(T->FlameVfx,Base+6);
        }
        else if (auto* G=Cast<ALabGasCollectorActor>(Item.Actor))
        {
            Layer(G->TroughWater,Base);
            Layer(G->GasVolume,Base+1);
            Layer(G->PneumaticTrough,Base+2);
            Layer(G->GasJar,Base+3);
            Layer(G->GasPlate,Base+4);
            Layer(G->DeliveryTube,Base+4);
            if (auto* Cloud=Cast<UStaticMeshComponent>(G->GetDefaultSubobjectByName(TEXT("SplintCloud"))))
                Layer(Cloud,Base+6);
        }
        Base+=8;
    }
    Elapsed+=Dt;
    // Sort translucent layers every frame. Inventory and projected light
    // only need the slower refresh, or an immediate update on a tier swap.
    if (!Changed && Elapsed<.05f) return;
    Elapsed=0;
    auto* Light=Sun.IsValid() ? Sun->GetLightComponent() : nullptr;
    const float Daylight=Light && Light->IsVisible() ? FMath::SmoothStep(.35f,5.2f,Light->Intensity) : 0.f;
    const float Ambient=.22f+.78f*Daylight;
    const bool IncidentChanged=Changed || LastIncident!=Ambient;
    LastIncident=Ambient;
    for (auto& Entry:Clusters)
    {
        if (auto* T=Cast<ALabDirectToolActor>(Entry.Get()))
        {
            if (T->IsHidden() || !T->StockMat || !T->StockLiquid->GetStaticMesh()) continue;
            // Inventory may include reserves beyond this bottle. Sandbox supplies are unlimited.
            const double Stock=Host->Sim->Available(T->Chemical);
            const float Fraction=Stock<0 ? .88f : FMath::Clamp(float(Stock/250.),0.f,.88f);
            if (Changed || T->StockFillFraction!=Fraction)
            {
                T->StockFillFraction=Fraction;
                T->StockLiquid->SetVisibility(Fraction>0);
                // Held and settling bottles update their own plane until release.
                if (!T->IsSloshActive()) T->ApplyStockPlane(FVector::UpVector);
            }
            if (IncidentChanged) T->StockMat->SetScalarParameterValue(TEXT("Incident"),Ambient);
        }
        else if (IncidentChanged)
        {
            auto* V=Cast<ALabVesselActor>(Entry.Get());
            if (V && V->Optics->GlassMat) V->Optics->GlassMat->SetScalarParameterValue(TEXT("Incident"),Ambient);
            if (V && V->Optics->Liquid) V->Optics->Liquid->SetScalarParameterValue(TEXT("Incident"),Ambient);
        }
    }
    if (Fast || !Light || !Host->ProjectionMaterial)
    {
        if (Quads) Quads->SetVisibility(false);
        return;
    }
    if (!Quads)
    {
        Quads=NewObject<UInstancedStaticMeshComponent>(Host);
        Quads->SetStaticMesh(Host->FlatCap);
        Quads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Quads->SetCastShadow(false);
        Quads->SetCanEverAffectNavigation(false);
        Quads->SetNumCustomDataFloats(4);
        Quads->SetMaterial(0,Host->ProjectionMaterial);
        Projection=Quads->CreateDynamicMaterialInstance(0);
        Quads->SetTranslucentSortPriority(1);
        Quads->RegisterComponent();
    }
    if (!Projection) return;
    const FVector Ray=Sun->GetActorForwardVector();
    const float Day=Daylight*FMath::Clamp(float(-Ray.Z*5),0.f,1.f);
    Quads->SetVisibility(Day>0);
    if (Day<=0) return;
    Projection->SetVectorParameterValue(TEXT("KeyRGB"),Light->GetLightColor()*Day);
    Projection->SetScalarParameterValue(TEXT("Motion"),Host->Sim->Profile.bReducedMotion ? 0.f : 1.f);
    int32 Count=0;
    // Stable instance indices, independent of camera sort order.
    for (auto& Entry:Clusters)
    {
        auto* Actor=Entry.Get();
        if (!Actor || Actor->IsHidden() || Actor->GetAttachParentActor()) continue;
        UStaticMeshComponent* Body=nullptr;
        FLinearColor Tint=FLinearColor::White;
        float Fill=0,Radius=0;
        if (auto* V=Cast<ALabVesselActor>(Actor))
        {
            if (V->bBroken || !V->Fluid->IsVisible() || V->RackNumber || V->Distiller) continue;
            Body=V->Glass;
            Tint=V->Optics->TransmissionRGB*(1.f-float(V->Visual.SilverMirrorCoverage));
            Fill=FMath::Clamp(float(V->Visual.LiquidVolumeLitres*1000/V->CapacityMl),0.f,1.f);
            Radius=V->Fluid->Bounds.BoxExtent.Y;
        }
        else if (auto* T=Cast<ALabDirectToolActor>(Actor))
        {
            if (!T->StockMat || !T->StockLiquid->IsVisible()) continue;
            Body=T->Body;
            Tint=T->StockTint;
            if (T->bAmberStock) Tint*=FLinearColor(.77f,.26f,.032f);
            Fill=T->StockFillFraction;
            Radius=T->StockLiquid->Bounds.BoxExtent.Y;
        }
        if (!Body || !Body->IsVisible() || Fill<=0) continue;
        FVector Foot=Body->Bounds.Origin;
        Foot.Z-=Body->Bounds.BoxExtent.Z;
        // Probe the actual supporting surface, including the hood, side and
        // recovery benches, risers and supply tray. Never project onto the floor
        // across an overhang. Static stock only needs one query after placement.
        if (Foot.Z<80. || Body->GetUpVector().Z<.99) continue;
        auto& Receiver=Receivers.FindOrAdd(Entry);
        if (!Receiver.Foot.Equals(Foot,.01))
        {
            Receiver.Foot=Foot;
            FHitResult Hit;
            const FVector Margin(0.,0.,.45);
            FCollisionQueryParams Params(SCENE_QUERY_STAT(LabReceiver),true,Actor);
            Receiver.bHorizontal=World->LineTraceSingleByChannel(Hit,Foot+Margin,Foot-Margin,ECC_Visibility,Params)
                && Hit.ImpactNormal.Z>.98 && FMath::Abs(Hit.ImpactPoint.Z-Foot.Z)<.20;
        }
        if (!Receiver.bHorizontal) continue;
        // A finite source produces a transmitted crescent near the footprint.
        Foot+=Ray.GetSafeNormal2D()*Radius*(.09+.08*Fill);
        Foot.Z+=.055;
        FTransform Xf(FRotator(0,Ray.Rotation().Yaw,0),Foot,FVector(.023*Radius,.026*Radius,1));
        if (Count==Quads->GetInstanceCount()) Quads->AddInstance(Xf,true);
        else Quads->UpdateInstanceTransform(Count,Xf,true,false,true);
        // Account for progressively shorter paths at the wings of the caustic.
        Tint=FLinearColor(FMath::Sqrt(Tint.R),FMath::Sqrt(Tint.G),FMath::Sqrt(Tint.B));
        Quads->SetCustomDataValue(Count,0,Tint.R,false);
        Quads->SetCustomDataValue(Count,1,Tint.G,false);
        Quads->SetCustomDataValue(Count,2,Tint.B,false);
        Quads->SetCustomDataValue(Count,3,Fill,false);
        ++Count;
    }
    while (Quads->GetInstanceCount()>Count) Quads->RemoveInstance(Quads->GetInstanceCount()-1);
    Quads->MarkRenderInstancesDirty();
}
