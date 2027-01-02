#include "LabSimSubsystem.h"

#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Components/ReflectionCaptureComponent.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/MapBuildDataRegistry.h"
#include "Engine/ReflectionCapture.h"
#include "RenderingThread.h"
#include "EngineUtils.h"

bool ULabSimSubsystem::BuildLabReflections(UWorld* World, bool bBuild)
{
    if (!World || !GEditor) return false;
    if (bBuild)
    {
        if (World->IsGameWorld()) return false;
        FAssetCompilingManager::Get().FinishAllCompilation();
        World->SendAllEndOfFrameUpdates();
        FlushRenderingCommands();
        GEditor->BuildReflectionCaptures(World);
        if (!World->PersistentLevel || !World->PersistentLevel->MapBuildData) return false;
        World->PersistentLevel->MapBuildData->MarkPackageDirty();
        World->MarkPackageDirty();
    }
    int32 Count = 0;
    for (TActorIterator<AReflectionCapture> It(World); It; ++It)
    {
        auto* Capture=It->GetCaptureComponent();
        const auto* Data=Capture->GetMapBuildData();
        if (!Data || Data->CubemapSize<=0) return false;
        // The existing proxy was created before the new build data existed.
        // Recreate it with the same capture GUID, without invalidating the bake.
        if (bBuild) Capture->MarkRenderStateDirty();
        ++Count;
    }
    if (bBuild)
    {
        World->SendAllEndOfFrameUpdates();
        FlushRenderingCommands();
        GEditor->RedrawAllViewports();
        // NumUnbuiltReflectionCaptures is published by the next scene render.
        // The importer must call the read-only path on a later frame.
        return Count == 1;
    }
    UE_LOG(LogTemp, Display, TEXT("LAB_REFLECTIONS world=%s built=%d unbuilt=%u"),
        *World->GetName(), Count, World->NumUnbuiltReflectionCaptures);
    return Count == 1 && World->NumUnbuiltReflectionCaptures == 0;
}
#endif
