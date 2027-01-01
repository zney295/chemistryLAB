#pragma once
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "LabSimSubsystem.h"

namespace LabAudio
{
inline void Play(AActor* Owner,const TCHAR* Path,float ImpactGain=1.f)
{
    if (!Owner || !Owner->GetGameInstance()) return;
    auto* Sim = Owner->GetGameInstance()->GetSubsystem<ULabSimSubsystem>();
    const float Gain = Sim->GetMasterVolume()*Sim->GetSfxVolume()*(Sim->ActiveHazards ? .38f : .78f);
    const float Trim=FCString::Strstr(Path,TEXT("SFX_PhBeep")) ? .6f : 1.f;
    if (Gain > 0 && ImpactGain > 0.f)
        if (auto* Sound = LoadObject<USoundWave>(nullptr,Path))
            UGameplayStatics::PlaySoundAtLocation(Owner,Sound,Owner->GetActorLocation(),Gain*Trim*ImpactGain);
}

inline void Init(UAudioComponent* Component,const TCHAR* Path)
{
    if (auto* Sound = LoadObject<USoundWave>(nullptr,Path))
        Component->SetSound(Sound);
}

// Restart non-looping imported waves without changing the shared asset.
inline void Loop(UAudioComponent* Component,float Gain)
{
    if (!Component->GetSound()) return;
    if (Gain <= 0)
    {
        if (Component->IsPlaying()) Component->Stop();
        return;
    }
    Component->SetVolumeMultiplier(Gain);
    if (!Component->IsPlaying()) Component->Play();
}
}
