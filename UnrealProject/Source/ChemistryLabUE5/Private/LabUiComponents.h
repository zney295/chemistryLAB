#pragma once
#include "LabUiStyles.h"
#include "Widgets/Input/SEditableTextBox.h"

class SBox;
namespace LabShell
{
TSharedRef<SWidget> TitrationInset(const FLabCurve& Curve);
TSharedRef<SWidget> PhScale(TSharedPtr<SBox>& Marker);
void SetPh(const TSharedPtr<SBox>& Marker,double Value);
FString Quantity(double Value,const TCHAR* Unit);
FString SearchKey(const FString& Value);
void MeasureLabText(const TSharedRef<SWidget>& Widget,int32& Labels,FString& Findings);
TSharedRef<SWidget> Badge(const FString& Text,FLinearColor Color);
TSharedRef<SWidget> Meter(float Fraction,FLinearColor Color=AccentPrimary);
TSharedRef<SWidget> EmptyState(const FString& Message);
TSharedRef<SWidget> Card(TSharedRef<SWidget> Content,bool Selected=false,FMargin Padding=FMargin(14));
TSharedRef<SWidget> LightCard(TSharedRef<SWidget> Content,FMargin Padding=FMargin(18),bool Paper=false);
TSharedRef<SWidget> Confirm(const FString& Message,TSharedRef<SWidget> Cancel,TSharedRef<SWidget> Accept);
}
