#pragma once
#include "CoreMinimal.h"

// White glass surfaces use sRGB swatches. Slate composites in linear space.
namespace LabPalette
{
inline FLinearColor Swatch(uint32 Hex)
{
    return FLinearColor::FromSRGBColor(FColor(uint8(Hex >> 16),uint8(Hex >> 8),uint8(Hex)));
}
inline const FLinearColor Void = Swatch(0x10203A);
inline const FLinearColor GoldFrame = Swatch(0xC5D1DF);
inline const FLinearColor GoldGlow = Swatch(0x835311);
inline const FLinearColor GoldMuted = Swatch(0xDADFE8);
inline const FLinearColor GoldSurface = Swatch(0xFFF6E5);
inline const FLinearColor AccentCyan = Swatch(0x155BBA);
inline const FLinearColor AccentIce = Swatch(0x1758AD);
inline const FLinearColor OwnedBanner = Swatch(0xE1EBE3);
inline const FLinearColor OwnedInk = Swatch(0x27645C);
inline const FLinearColor PriceBanner = Swatch(0xF8F2E6);
inline const FLinearColor InkDark = Swatch(0x142238);
inline const FLinearColor Scrim = Swatch(0x10203A).CopyWithNewOpacity(.24f);
inline const FLinearColor SurfaceBase = Swatch(0xF9FBFF).CopyWithNewOpacity(.86f);
inline const FLinearColor SurfaceSidebar = Swatch(0xEFF5FC).CopyWithNewOpacity(.88f);
inline const FLinearColor SurfaceLobbyRow = Swatch(0xFFFFFF).CopyWithNewOpacity(.84f);
inline const FLinearColor SurfaceSettings = Swatch(0xF8FBFF).CopyWithNewOpacity(.89f);
inline const FLinearColor SurfaceHud = Swatch(0xFAFCFF).CopyWithNewOpacity(.92f);
inline const FLinearColor SurfaceHotbar = Swatch(0xF4F8FE).CopyWithNewOpacity(.94f);
inline const FLinearColor SurfaceModal = Swatch(0xFAFCFF).CopyWithNewOpacity(.96f);
inline const FLinearColor SurfaceCardHead = Swatch(0xF1F6FD);
inline const FLinearColor SurfaceElevated = Swatch(0xFFFFFF);
inline const FLinearColor SurfaceHover = Swatch(0xECF3FD);
inline const FLinearColor SurfaceActive = Swatch(0xD8E9FF);
inline const FLinearColor SurfaceActiveAlt = Swatch(0xE2EEFF);
inline const FLinearColor SurfaceInput = Swatch(0xE9F0F9);
inline const FLinearColor BorderSubtle = Swatch(0xCED9E7);
inline const FLinearColor BorderHairline = Swatch(0xA8B8CD);
inline const FLinearColor BorderKeycap = Swatch(0xBDCDE0);
inline const FLinearColor BorderHud = Swatch(0xDFE8F3);
inline const FLinearColor BorderModal = Swatch(0xFFFFFF);
inline const FLinearColor BorderFocus = Swatch(0x185BB9);
inline const FLinearColor ToggleTrackOn = Swatch(0x165EC5);
inline const FLinearColor ToggleKnobOn = Swatch(0xFFFFFF);
inline const FLinearColor TextPrimary = Swatch(0x122138);
inline const FLinearColor TextHud = Swatch(0x122138);
inline const FLinearColor TextSecondary = Swatch(0x354963);
inline const FLinearColor TextMuted = Swatch(0x485C75);
inline const FLinearColor TextFormula = Swatch(0x124F9B);
inline const FLinearColor AccentPrimary = Swatch(0x104FA6);
inline const FLinearColor AccentSecondary = Swatch(0x386CA8);
inline const FLinearColor OnAccent = Swatch(0x103B78);
inline const FLinearColor LightPaper = Swatch(0xFBFCFF);
inline const FLinearColor GraphPaper = Swatch(0xFFFFFF);
inline const FLinearColor GraphGrid = Swatch(0xDDE6F1);
inline const FLinearColor GraphAxis = Swatch(0x91A5C1);
inline const FLinearColor GraphCurve = Swatch(0x145EBD);
inline const FLinearColor GraphInk = Swatch(0x14253B);
inline const FLinearColor GraphMuted = Swatch(0x405574);
inline const FLinearColor GraphBadge = Swatch(0xE4EFFF);
inline const FLinearColor PaperRule = Swatch(0xC4D2E4);
inline const FLinearColor PaperIndex = Swatch(0x315982);
inline const FLinearColor StatusSafe = Swatch(0x096441);
inline const FLinearColor StatusWarn = Swatch(0x854508);
inline const FLinearColor StatusDanger = Swatch(0xAB2338);
inline const FLinearColor PhGradient[] = {Swatch(0xE05A5A),Swatch(0xEE8B4E),Swatch(0xE6C35A),Swatch(0x52B788),Swatch(0x4FA8B8),Swatch(0x3E7CB1),Swatch(0x8064B8)};
}
