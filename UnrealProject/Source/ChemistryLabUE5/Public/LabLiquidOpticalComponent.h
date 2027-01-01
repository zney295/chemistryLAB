#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LabSimSubsystem.h"
#include "LabLiquidOpticalComponent.generated.h"

class UMaterialInstanceDynamic;
class UNiagaraComponent;

UCLASS(ClassGroup=Lab, meta=(BlueprintSpawnableComponent))
class CHEMISTRYLABUE5_API ULabLiquidOpticalComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Liquid;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlassMat;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PrecipitateMat;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PlumeMat;
    float SurfaceFraction = 0, PhaseFraction = 0, RadiusRatio = 1;
    FLinearColor TransmissionRGB = FLinearColor::White;
    static float HeightFraction(float Volume, float Ratio, bool Sphere);
    void SetGeometry(const FBox& Bounds, const FLabVisual& V, const FVector& Up);
    void SetTiltedGeometry(const FVector& LocalBase, float HeightCm, float RadiusCm, const FVector& Axis,
                           const FVector& Up, float SurfaceCm, float PhaseCm, const FLabVisual& V);
    void SetDiffusion(const FLinearColor& Tint, float Strength, float StirSwirl);
#if WITH_EDITOR
    // Wire native BSDF inputs independent of translated graph pin captions.
    UFUNCTION(BlueprintCallable, Category="Lab")
    static void WireOpticalBSDF(class UMaterialExpression* Root, UMaterialExpression* Transmission,
        UMaterialExpression* Radiance, UMaterialExpression* Roughness, UMaterialExpression* Reflectance);
    UFUNCTION(BlueprintCallable, Category="Lab")
    static FString BindParticles(class UNiagaraSystem* System, class UNiagaraSpriteRendererProperties* Renderer,
                                 const TArray<FString>& Scalars, const TArray<FString>& Colors);
#endif
    void Push(const FLabVisual& V, UNiagaraComponent* Plume, bool Fast, double CapacityMl, bool RoundFlask=false);
};
