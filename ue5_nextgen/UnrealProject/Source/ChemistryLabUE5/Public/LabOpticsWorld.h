#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LabOpticsWorld.generated.h"

UCLASS()
class ULabOpticsWorld : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
private:
    TArray<TWeakObjectPtr<AActor>> Clusters;
    TMap<TWeakObjectPtr<AActor>,float> StockLevels;
    struct FReceiver
    {
        FVector Foot=FVector::ZeroVector;
        bool bHorizontal=false;
    };
    TMap<TWeakObjectPtr<AActor>,FReceiver> Receivers;
    TWeakObjectPtr<class ADirectionalLight> Sun;
    UPROPERTY(Transient) TObjectPtr<class UInstancedStaticMeshComponent> Quads;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Projection;
    int32 PreviousTier=-1;
    float Elapsed=1.f;
};
