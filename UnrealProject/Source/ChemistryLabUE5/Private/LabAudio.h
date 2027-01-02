#pragma once
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "LabSimSubsystem.h"

namespace LabAudio
{
// Perceptual volume curve (slider^2): spreads audible dB travel evenly across
// 0..100% and guarantees true silence at 0.
inline constexpr float Curve(float Slider01)
{
    const float Clamped = FMath::Clamp(Slider01, 0.f, 1.f);
    return Clamped <= 0.f ? 0.f : Clamped * Clamped;
}

inline float StepSmooth(float Current, float Target, float Rate, float Dt)
{
    const float Alpha = 1.f - FMath::Exp(-Rate * FMath::Clamp(Dt, 0.f, .1f));
    return FMath::Lerp(Current, Target, Alpha);
}

inline void Play(AActor* Owner, const TCHAR* Path, float ImpactGain = 1.f)
{
    if (!Owner || !Owner->GetGameInstance()) return;
    auto* Sim = Owner->GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const float Gain = Curve(Sim->GetMasterVolume()) * Curve(Sim->GetSfxVolume()) * (Sim->ActiveHazards ? .38f : .78f);
    const bool bMeter = FCString::Strstr(Path, TEXT("SFX_PhBeep")) != nullptr;
    const bool bBlast = FCString::Strstr(Path, TEXT("SFX_Blast")) != nullptr;
    const float Trim = bMeter ? .6f : 1.f;
    if (Gain > 0.f && ImpactGain > 0.f)
    {
        if (auto* Sound = LoadObject<USoundWave>(nullptr, Path))
        {
            const float Pitch = bMeter ? FMath::FRandRange(.985f, 1.015f)
                : bBlast ? FMath::FRandRange(.94f, 1.03f)
                : FMath::FRandRange(.95f, 1.06f);
            const float Jitter = bMeter ? 1.f : FMath::FRandRange(.93f, 1.04f);
            UGameplayStatics::PlaySoundAtLocation(Owner, Sound, Owner->GetActorLocation(),
                Gain * Trim * ImpactGain * Jitter, Pitch);
        }
    }
}

inline void Init(UAudioComponent* Component, const TCHAR* Path, bool bUiMusic = false)
{
    if (!Component) return;
    if (bUiMusic)
    {
        Component->bIsUISound = true;
        Component->bAllowSpatialization = false;
        Component->bAutoDestroy = false;
    }
    if (auto* Sound = LoadObject<USoundWave>(nullptr, Path))
        Component->SetSound(Sound);
}

// Keep looping stems running cleanly without restarting mid-phrase.
// Pass bHoldSilent=true for synchronized vertical stems so they never drift.
inline void Loop(UAudioComponent* Component, float Gain, bool bHoldSilent = false)
{
    if (!Component || !Component->GetSound()) return;
    if (Gain <= 0.0005f && !bHoldSilent)
    {
        if (Component->IsPlaying()) Component->Stop();
        return;
    }
    Component->SetVolumeMultiplier(FMath::Max(Gain, 0.0001f));
    if (!Component->IsPlaying()) Component->Play();
}
}
