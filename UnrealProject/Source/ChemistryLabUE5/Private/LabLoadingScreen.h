#pragma once
#include "CoreMinimal.h"
#include <atomic>

TSharedRef<class SWidget> LabLoadingScreen(const FString& Tip,bool Reduced,
    TSharedRef<std::atomic<float>,ESPMode::ThreadSafe> Progress);
