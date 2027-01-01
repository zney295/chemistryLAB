#include "LabEquationFormatter.h"
#include "LabTypography.h"

FLabEquationLayout ULabEquationFormatter::Format(const FString& Raw, FText Above, FText Below)
{
    FLabEquationLayout Result;
    const FString Universal = Raw.Replace(TEXT("(I- catalyst)"),TEXT("(I⁻)"));
    const auto Markup = LabTypography::Format(TCHAR_TO_UTF8(*Universal));
    FString Full(UTF8_TO_TCHAR(Markup.c_str()));
    Result.Above = Above;
    Result.Below = Below;
    for (const TCHAR* Arrow : {TEXT("⇌"), TEXT("→")})
    {
        if (Full.Split(Arrow,&Result.Left,&Result.Right))
        {
            Result.Arrow = Arrow;
            return Result;
        }
    }
    Result.Left = Full;
    return Result;
}
