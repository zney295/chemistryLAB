#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LabHUD.generated.h"

UCLASS()
class CHEMISTRYLABUE5_API ALabHUD : public AHUD
{
    GENERATED_BODY()
public:
    void DrawHUD() override;
    void BeginPlay() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    TSharedPtr<class SLabHudOverlay> Overlay;
    TWeakObjectPtr<class UGameViewportClient> Viewport;
};
