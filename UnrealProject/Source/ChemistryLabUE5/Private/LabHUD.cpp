#include "LabHUD.h"
#include "LabHudOverlay.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"

void ALabHUD::BeginPlay()
{
    Super::BeginPlay();
    if (!GEngine || !GEngine->GameViewport || !IsValid(PlayerOwner)) return;
    Viewport = GEngine->GameViewport;
    Overlay = SNew(SLabHudOverlay).Owner(PlayerOwner);
    Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(),10);
}

void ALabHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Viewport.IsValid() && Overlay)
        Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Overlay.Reset();
    Viewport.Reset();
    Super::EndPlay(Reason);
}

void ALabHUD::DrawHUD() {}
