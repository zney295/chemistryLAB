#pragma once
#include "LabPalette.h"
#include "LabSimSubsystem.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
namespace LabShell
{
using namespace LabPalette;
inline const FSlateRoundedBoxBrush GoldTile(FLinearColor::White,8.f,BorderHairline,1.f);
inline const FSlateRoundedBoxBrush Tile(FLinearColor::White,10.f,BorderSubtle,1.f);
inline const FSlateRoundedBoxBrush CardFace(FLinearColor::White,10.f,BorderSubtle,1.f);
inline const FSlateRoundedBoxBrush ModalTile(FLinearColor::White,16.f,BorderModal,1.f);
inline const FSlateRoundedBoxBrush HudTile(FLinearColor::White,10.f,BorderHud,1.f);
inline const FSlateRoundedBoxBrush KeycapBrush(FLinearColor::White,4.f,BorderKeycap,1.f);
TSharedRef<STextBlock> LabText(const FString& Caption,float Size,FLinearColor Color=TextPrimary,bool Bold=false,bool Wrap=true);
const FButtonStyle* ActionStyle(bool Active,bool Quiet=false,bool OnRail=false);
const FButtonStyle* PrimaryStyle();
const FScrollBoxStyle* GlassScrollBoxStyle();
const FScrollBarStyle* ScrollStyle();
const FEditableTextBoxStyle* ResponseFieldStyle();
TSharedRef<SBorder> Backdrop(FLinearColor Color);
TSharedRef<SWidget> Keycap(const FString& Key,bool Hud=false);
class SLabSlider final : public SSlider
{
#if WITH_EDITOR
public:
    void TestCommit(float InValue) { CommitValue(InValue); }
#endif
};

// Retain a distinct keyboard ring even when the mouse rests on a different card.
class SLabAnimatedButton : public SButton
{
public:
    void SetMotionSource(TWeakObjectPtr<ULabSimSubsystem> InSim) { Source=InSim; }
    void OnMouseEnter(const FGeometry& Geometry,const FPointerEvent& Event) override;
    void OnMouseLeave(const FPointerEvent& Event) override;
    FReply OnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event) override;
    FReply OnMouseButtonUp(const FGeometry& Geometry,const FPointerEvent& Event) override;
private:
    TWeakObjectPtr<ULabSimSubsystem> Source;
    float From=0,To=0,Position=0,Elapsed=0;
    bool Running=false;
    void EaseTo(float Offset);
    EActiveTimerReturnType AdvanceMotion(double Now,float Dt);
};

class SLabProductCard final : public SLabAnimatedButton
{
    const FSlateBrush* GetFocusBrush() const override
    {
        static const FSlateRoundedBoxBrush Ring(FLinearColor::Transparent,12.f,BorderFocus,2.f);
        return &Ring;
    }
};

class SLabRailButton final : public SLabAnimatedButton
{
public:
    void UseLightFocusRing() { bLightFocus=true; }
private:
    bool bLightFocus=false;
    const FSlateBrush* GetFocusBrush() const override
    {
        static const FSlateRoundedBoxBrush Ring(FLinearColor::Transparent,9.f,BorderFocus,2.f);
        static const FSlateRoundedBoxBrush LightRing(FLinearColor::Transparent,10.f,Swatch(0xA2CBFF),3.f);
        return bLightFocus ? &LightRing : &Ring;
    }
};

}
