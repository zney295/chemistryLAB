#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LabLocalizationSubsystem.generated.h"

UCLASS()
class CHEMISTRYLABUE5_API ULabLocalizationSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
    TMap<FString,TMap<FString,FString>> Tables;
    TSharedPtr<struct FStreamableHandle> Preload;
    void BeginLoading(const FString& Map);
    void EndLoading(UWorld* World);
    FString Current = TEXT("en");
    int32 TipIndex=0;
public:
    void Deinitialize() override;
    void Initialize(FSubsystemCollectionBase& Collection) override;
    FString Text(const FString& Key) const;
    FString LoadingTip() const;
    FString LessonGoal(int32 Lesson) const;
    FString Language() const { return Current; }
    void Select(const FString& Code);
    const TMap<FString,TMap<FString,FString>>& Languages() const { return Tables; }
};
