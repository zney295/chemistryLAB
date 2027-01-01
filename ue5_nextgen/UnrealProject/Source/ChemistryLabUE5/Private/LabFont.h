#pragma once
#include "CoreMinimal.h"
#include "Fonts/CompositeFont.h"
#include "Styling/CoreStyle.h"

namespace LabFont
{
// Keep UE's Roboto and language fallbacks. The bundled fonts lack the
// superscript signs and several digits used in native chemical equations.
inline FSlateFontInfo Get(const FName& Face,float Size)
{
    auto Font = FCoreStyle::GetDefaultFontStyle(Face,Size);
#if PLATFORM_WINDOWS
    static const auto ChemicalFont = []{
        auto Base = FCoreStyle::GetDefaultFontStyle("Regular",12);
        auto Result = MakeShared<FCompositeFont>(*Base.GetCompositeFont());
        const FString Data=FPaths::ProjectContentDir()/TEXT("Data");
        const FString Regular=Data/TEXT("BeVietnamPro-Regular.ttf");
        const FString Bold=Data/TEXT("BeVietnamPro-Bold.ttf");
        if (FPaths::FileExists(Regular) && FPaths::FileExists(Bold) &&
            FPaths::FileExists(Data/TEXT("BeVietnamPro-OFL.txt")))
        {
            FCompositeSubFont Latin;
            Latin.Typeface=FTypeface(TEXT("Regular"),Regular,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
            Latin.Typeface.Fonts.Emplace(TEXT("Bold"),Bold,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
            Latin.CharacterRanges.Add(FInt32Range::Inclusive(0x0000,0x024F));
            Latin.CharacterRanges.Add(FInt32Range::Inclusive(0x1EA0,0x1EFF));
            Result->SubTypefaces.Insert(MoveTemp(Latin),0);
        }
        // Align changing measurements without replacing localized prose or
        // Unicode subscripts, superscripts and reaction arrows.
        const FString Numerals=FPaths::EngineContentDir()/TEXT("Slate/Fonts/DroidSansMono.ttf");
        if (FPaths::FileExists(Numerals))
        {
            FCompositeSubFont Digits;
            Digits.Typeface=FTypeface(TEXT("Regular"),Numerals,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
            Digits.Typeface.Fonts.Emplace(TEXT("Bold"),Numerals,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
            Digits.CharacterRanges.Add(FInt32Range::Inclusive(0x0030,0x0039));
            Result->SubTypefaces.Insert(MoveTemp(Digits),0);
        }
        const auto Path = FPlatformMisc::GetEnvironmentVariable(TEXT("SystemRoot")) / TEXT("Fonts/seguisym.ttf");
        if (FPaths::FileExists(Path))
        {
            FCompositeSubFont Symbols;
            Symbols.Typeface = FTypeface(TEXT("Regular"),Path,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
            Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x2070,0x21FF));
            Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x25CF,0x25CF));
            Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x2713,0x2713));
            Result->SubTypefaces.Insert(MoveTemp(Symbols),0);
        }
        return Result;
    }();
    Font.CompositeFont = ChemicalFont;
#endif
    return Font;
}
}
