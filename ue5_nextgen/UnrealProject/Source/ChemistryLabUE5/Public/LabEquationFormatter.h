#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LabEquationFormatter.generated.h"

USTRUCT(BlueprintType)
struct FLabEquationLayout
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString Left;
    UPROPERTY(BlueprintReadOnly) FString Arrow;
    UPROPERTY(BlueprintReadOnly) FString Right;
    UPROPERTY(BlueprintReadOnly) FText Above;
    UPROPERTY(BlueprintReadOnly) FText Below;
};

UCLASS()
class CHEMISTRYLABUE5_API ULabEquationFormatter : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure) static FLabEquationLayout Format(const FString& Raw, FText Above, FText Below);
};
