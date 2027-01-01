#pragma once
#include <algorithm>
#include <cmath>

enum class ELabFeelTier : unsigned char
{
    Small = 0,
    Medium = 1,
    Large = 2
};

enum class ELabToolWeightClass : unsigned char
{
    LightPrecision = 0,
    MediumVessel = 1,
    HeavyApparatus = 2
};

namespace LabFeelMath
{
inline constexpr double Pi = 3.14159265358979323846;

inline constexpr float Clamp01(float V)
{
    return V < 0.f ? 0.f : (V > 1.f ? 1.f : V);
}

inline constexpr float Clamp(float V, float Lo, float Hi)
{
    return V < Lo ? Lo : (V > Hi ? Hi : V);
}

// Overshoot ease-out curve (TRANS_BACK, EASE_OUT) for nimble pickup pops.
inline float EaseOutBack(float T, float Overshoot = 1.45f)
{
    const float U = Clamp01(T) - 1.f;
    return 1.f + (Overshoot + 1.f) * U * U * U + Overshoot * U * U;
}

// Smooth cubic deceleration (TRANS_CUBIC, EASE_OUT) for settling to rest.
inline constexpr float EaseOutCubic(float T)
{
    const float U = 1.f - Clamp01(T);
    return 1.f - U * U * U;
}

// Layered incommensurate sines (Squirrel Eiserloh trauma noise, never per-frame rand).
inline float SampleLayeredNoise(float Seed, float Phase)
{
    return 0.6f * std::sin(Phase * 11.0f + Seed) + 0.4f * std::sin(Phase * 23.0f + Seed * 2.0f);
}
}

namespace LabVolumePhysics
{
// Exact area of a disk of radius R cut by signed chord offset c (u <= c).
inline double DiskCutArea(double R, double C)
{
    if (R <= 1e-6 || C <= -R) return 0.0;
    if (C >= R) return LabFeelMath::Pi * R * R;
    const double U = std::clamp(C / R, -1.0, 1.0);
    return R * R * (std::acos(-U) + U * std::sqrt(std::max(0.0, 1.0 - U * U)));
}

// Evaluates enclosed volume fraction [0, 1] inside a frustum z in [0, H], r(z) = lerp(R0, R1, z/H),
// below the plane dot(LocalUp, X) <= PlaneCm.
inline float ComputeTiltedVolumeFraction(float HeightCm, float BottomRadiusCm, float TopRadiusCm,
    float UpX, float UpY, float UpZ, float PlaneCm)
{
    if (HeightCm <= 1e-4f) return 0.f;
    const double H = HeightCm;
    const double R0 = std::max(0.0, double(BottomRadiusCm));
    const double R1 = std::max(0.0, double(TopRadiusCm));
    const double VTotal = (LabFeelMath::Pi * H / 3.0) * (R0 * R0 + R0 * R1 + R1 * R1);
    if (VTotal <= 1e-8) return 0.f;
    const double Norm = std::sqrt(double(UpX) * UpX + double(UpY) * UpY + double(UpZ) * UpZ);
    const double Ux = Norm > 1e-6 ? UpX / Norm : 0.0;
    const double Uy = Norm > 1e-6 ? UpY / Norm : 0.0;
    const double Uz = Norm > 1e-6 ? UpZ / Norm : 1.0;
    const double Uxy = std::sqrt(Ux * Ux + Uy * Uy);
    constexpr int Slices = 200;
    const double Dz = H / Slices;
    double Sum = 0.0;
    for (int I = 0; I < Slices; ++I)
    {
        const double Z = (I + 0.5) * Dz;
        const double R = R0 + (R1 - R0) * (Z / H);
        double Area = 0.0;
        if (Uxy < 1e-5)
        {
            Area = (Uz * Z <= double(PlaneCm)) ? (LabFeelMath::Pi * R * R) : 0.0;
        }
        else
        {
            const double C = (double(PlaneCm) - Uz * Z) / Uxy;
            Area = DiskCutArea(R, C);
        }
        Sum += Area * Dz;
    }
    return LabFeelMath::Clamp01(float(Sum / VTotal));
}

// Solves the exact signed plane constant s = dot(LocalUp, X) in cm for z in [0, H]
// so that liquid volume is conserved at ANY tilt angle from 0 to 180 degrees.
inline float SolveTiltedPlaneCm(float HeightCm, float BottomRadiusCm, float TopRadiusCm,
    float UpX, float UpY, float UpZ, float VolumeFraction)
{
    const float F = LabFeelMath::Clamp01(VolumeFraction);
    if (HeightCm <= 1e-4f) return 0.f;
    const double H = HeightCm;
    const double R0 = std::max(0.0, double(BottomRadiusCm));
    const double R1 = std::max(0.0, double(TopRadiusCm));
    const double Norm = std::sqrt(double(UpX) * UpX + double(UpY) * UpY + double(UpZ) * UpZ);
    const double Ux = Norm > 1e-6 ? UpX / Norm : 0.0;
    const double Uy = Norm > 1e-6 ? UpY / Norm : 0.0;
    const double Uz = Norm > 1e-6 ? UpZ / Norm : 1.0;
    const double Uxy = std::sqrt(Ux * Ux + Uy * Uy);
    const double S0Min = -Uxy * R0;
    const double S0Max = Uxy * R0;
    const double S1Min = Uz * H - Uxy * R1;
    const double S1Max = Uz * H + Uxy * R1;
    const double SMin = std::min(S0Min, S1Min);
    const double SMax = std::max(S0Max, S1Max);
    if (F <= 0.f) return float(SMin - 0.05);
    if (F >= 1.f) return float(SMax + 0.05);

    // Upright fast path: closed-form frustum height integral.
    if (Uxy < 1e-4)
    {
        const double Ratio = R0 > 1e-6 ? (R1 / R0) : 1.0;
        auto UprightFrac = [&](double Vol) -> double {
            if (std::abs(Ratio - 1.0) < 1e-4) return Vol;
            return (1.0 - std::cbrt(1.0 - Vol * (1.0 - Ratio * Ratio * Ratio))) / (1.0 - Ratio);
        };
        if (Uz >= 0.0) return float(Uz * H * UprightFrac(F));
        // Inverted 180 deg: liquid fills from top z = H downward, so dry bottom occupies (1 - F).
        return float(Uz * H * UprightFrac(1.0 - F));
    }

    const double VTotal = (LabFeelMath::Pi * H / 3.0) * (R0 * R0 + R0 * R1 + R1 * R1);
    const double VTarget = double(F) * VTotal;
    constexpr int Slices = 16;
    const double Dz = H / Slices;
    double Lo = SMin;
    double Hi = SMax;
    for (int Iter = 0; Iter < 14; ++Iter)
    {
        const double Mid = 0.5 * (Lo + Hi);
        double Vol = 0.0;
        for (int I = 0; I < Slices; ++I)
        {
            const double Z = (I + 0.5) * Dz;
            const double R = R0 + (R1 - R0) * (Z / H);
            Vol += DiskCutArea(R, (Mid - Uz * Z) / Uxy) * Dz;
        }
        if (Vol < VTarget) Lo = Mid;
        else Hi = Mid;
    }
    return float(0.5 * (Lo + Hi));
}

// Axial stations of StockClear/StockAmber_LiquidVolume. Scale both axes
// from the imported bounds so the CPU and the four shader slabs agree.
struct FStockProfile
{
    double Z[5], R[5];

    FStockProfile(double Height, double Radius, bool Amber)
    {
        const double Scale = Height / (Amber ? 133.5 : 124.5);
        const double Radial = Radius / (Amber ? 31.1 : 33.1);
        Z[0] = 0.;
        Z[1] = Scale * (Amber ? 80. : 73.);
        Z[2] = Z[1] + Scale * 6.;
        Z[3] = Height - Scale * 16.5;
        Z[4] = Height;
        R[0] = R[1] = Radius;
        R[2] = Radius - Radial * 2.;
        R[3] = R[4] = Radial * (Amber ? 12.9 : 18.9);
    }

    double SlabVolume(int I, double A, double B) const
    {
        const double Ra = R[I] + (R[I+1] - R[I]) * A;
        const double Rb = R[I] + (R[I+1] - R[I]) * B;
        return LabFeelMath::Pi / 3. * (B - A) * (Z[I+1] - Z[I]) * (Ra*Ra + Ra*Rb + Rb*Rb);
    }

    // Integrate fully covered intervals analytically, including near-vertical
    // bottles. Only the partial chord between tangent points needs quadrature.
    double WetVolume(double Plane, double Axial, double Radial) const
    {
        double Volume = 0.;
        for (int I = 0; I < 4; ++I)
        {
            const double D0 = Plane - Axial * Z[I], D1 = Plane - Axial * Z[I+1];
            const double F0 = D0 - Radial * R[I], F1 = D1 - Radial * R[I+1];
            const double E0 = D0 + Radial * R[I], E1 = D1 + Radial * R[I+1];
            if (F0 >= 0. && F1 >= 0.) { Volume += SlabVolume(I, 0., 1.); continue; }
            if (E0 <= 0. && E1 <= 0.) continue;
            double A = 0., B = 1.;
            if (F0 >= 0.) { A = F0 / (F0 - F1); Volume += SlabVolume(I, 0., A); }
            if (F1 >= 0.) { B = F0 / (F0 - F1); Volume += SlabVolume(I, B, 1.); }
            if (Radial < 1e-8) continue;
            if (E0 <= 0.) A = E0 / (E0 - E1);
            if (E1 <= 0.) B = E0 / (E0 - E1);
            constexpr int Slices = 32;
            const double Step = (B - A) / Slices;
            for (int J = 0; J < Slices; ++J)
            {
                const double T = A + (J + .5) * Step;
                Volume += DiskCutArea(R[I] + (R[I+1] - R[I]) * T,
                    (D0 + (D1 - D0) * T) / Radial) * Step * (Z[I+1] - Z[I]);
            }
        }
        return Volume;
    }

    float PlaneCm(double UnitUpZ, float Fraction) const
    {
        const double Axial = std::clamp(UnitUpZ, -1., 1.);
        const double Radial = std::sqrt(1. - Axial*Axial);
        double Lo = 0., Hi = 0., Total = 0.;
        for (int I = 0; I < 5; ++I)
        {
            Lo = std::min(Lo, Axial * Z[I] - Radial * R[I]);
            Hi = std::max(Hi, Axial * Z[I] + Radial * R[I]);
            if (I < 4) Total += SlabVolume(I, 0., 1.);
        }
        if (Fraction <= 0.f) return float(Lo - .05);
        if (Fraction >= 1.f) return float(Hi + .05);
        for (int I = 0; I < 18; ++I)
        {
            const double Mid = .5 * (Lo + Hi);
            if (WetVolume(Mid, Axial, Radial) < Fraction * Total) Lo = Mid;
            else Hi = Mid;
        }
        return float(.5 * (Lo + Hi));
    }
};
}

struct FLabFeelOutput
{
    float CamPitchDeg = 0.f;
    float CamYawDeg = 0.f;
    float CamRollDeg = 0.f;
    float ArmOffsetX = 0.f;
    float ArmOffsetY = 0.f;
    float ArmOffsetZ = 0.f;
    float ArmPitchDeg = 0.f;
    float ArmRollDeg = 0.f;
    float FlashAlpha = 0.f;
    float TimeScale = 1.f;
};

struct FLabGameFeelState
{
    float Trauma = 0.f;
    float TraumaDecay = 1.35f;
    float ShakeStrength = 0.72f;
    bool bReduceFlash = false;
    float NoiseClock = 0.f;
    float BubbleClock = 0.f;
    float BubbleStrength = 0.f;

    // Continuous bubbling has no flash, cooldown, impulse or time dilation.
    void UpdateBubbles(float RateHz, float Dt, bool Suppressed, bool Classroom)
    {
        if (Suppressed || Classroom || ShakeStrength <= 0.f)
        {
            BubbleClock = BubbleStrength = 0.f;
            return;
        }
        const float Goal = LabFeelMath::Clamp01(RateHz / 55.f);
        const float StepSeconds = LabFeelMath::Clamp(Dt, 0.f, .05f);
        BubbleStrength += (Goal - BubbleStrength) * (1.f - std::exp(-13.f * StepSeconds));
        if (BubbleStrength < .0001f) BubbleStrength = 0.f;
        else BubbleClock = std::fmod(BubbleClock + StepSeconds * 3.7f, float(2. * LabFeelMath::Pi));
    }
    double LastRealSec = -1.0;

    // Single-owner hit-stop state in unscaled wall-clock seconds.
    double StopUntilSec = 0.0;
    double NextHitStopAllowedSec = 0.0;
    float PreStopTimeScale = 1.f;
    float ActiveSlowScale = 1.f;

    // Tactile pose tweens (visual-only offsets on FPS arms/tool, never on collision hulls).
    float EquipElapsed = 1.f;
    float EquipDuration = 0.16f;
    bool bEquipActive = false;
    ELabToolWeightClass EquipWeight = ELabToolWeightClass::LightPrecision;

    // Action micro-pulses: scroll wheel dial detent, cap breakaway torque, release cushion, pinch.
    float PulseElapsed = 1.f;
    float PulseDuration = 0.12f;
    bool bPulseActive = false;
    float PulseRightCm = 0.f;
    float PulseUpCm = 0.f;
    float PulseForwardCm = 0.f;
    float PulseRollDeg = 0.f;
    float PulsePitchDeg = 0.f;

    // WCAG 2.3.1 photosensitivity limiter: max 3 flashes in any rolling 1.0 s real-time window.
    double FlashWindow[3] = {-10.0, -10.0, -10.0};
    int FlashCursor = 0;
    float FlashAlpha = 0.f;
    float FlashDecay = 4.5f;

    void Reset(float RestTimeScale = 1.f)
    {
        Trauma = 0.f;
        NoiseClock = BubbleClock = BubbleStrength = 0.f;
        LastRealSec = -1.0;
        StopUntilSec = 0.0;
        NextHitStopAllowedSec = 0.0;
        PreStopTimeScale = RestTimeScale;
        ActiveSlowScale = RestTimeScale;
        bEquipActive = false;
        EquipElapsed = EquipDuration;
        bPulseActive = false;
        PulseElapsed = PulseDuration;
        PulseRightCm = PulseUpCm = PulseForwardCm = PulseRollDeg = PulsePitchDeg = 0.f;
        FlashAlpha = 0.f;
    }

    void AddTrauma(double NowSec, float Amount, bool bReducedMotion)
    {
        if (bReducedMotion || Amount <= 0.f) return;
        if (Trauma <= 0.f && LastRealSec < 0.0) LastRealSec = NowSec;
        Trauma = LabFeelMath::Clamp01(Trauma + Amount);
    }

    float RequestHitStop(double NowSec, float Duration, float SlowScale, float CurrentTimeScale,
        bool bReducedMotion, bool bAllowOverlapExtend = true)
    {
        if (bReducedMotion || Duration <= 0.f) return CurrentTimeScale;
        if (StopUntilSec <= 0.0 && NowSec < NextHitStopAllowedSec) return CurrentTimeScale;
        const float TargetSlow = std::min(CurrentTimeScale, LabFeelMath::Clamp(SlowScale, 0.01f, 1.f));
        if (StopUntilSec <= 0.0)
        {
            PreStopTimeScale = CurrentTimeScale;
            ActiveSlowScale = TargetSlow;
            StopUntilSec = NowSec + double(Duration);
        }
        else if (bAllowOverlapExtend)
        {
            StopUntilSec = std::max(StopUntilSec, NowSec + double(Duration));
            ActiveSlowScale = std::min(ActiveSlowScale, TargetSlow);
        }
        NextHitStopAllowedSec = NowSec + 0.025;
        return ActiveSlowScale;
    }

    bool TryTriggerFlash(double NowSec, float PeakAlpha, bool bReducedMotion, bool bSuppressFlash)
    {
        if (bReducedMotion || bSuppressFlash || PeakAlpha <= 0.f) return false;
        int Recent = 0;
        for (double Stamp : FlashWindow)
            if (NowSec - Stamp < 1.0) ++Recent;
        if (Recent >= 3) return false;
        FlashWindow[FlashCursor] = NowSec;
        FlashCursor = (FlashCursor + 1) % 3;
        FlashAlpha = std::max(FlashAlpha, LabFeelMath::Clamp01(PeakAlpha));
        return true;
    }

    void TriggerEquip(ELabToolWeightClass Weight, bool bReducedMotion)
    {
        if (bReducedMotion)
        {
            bEquipActive = false;
            EquipElapsed = EquipDuration;
            return;
        }
        EquipWeight = Weight;
        EquipDuration = Weight == ELabToolWeightClass::LightPrecision ? 0.15f :
                        Weight == ELabToolWeightClass::MediumVessel ? 0.19f : 0.23f;
        EquipElapsed = 0.f;
        bEquipActive = true;
    }

    void TriggerPulse(float ForwardCm, float RightCm, float UpCm, float PitchDeg, float RollDeg,
        float Duration, bool bReducedMotion)
    {
        if (bReducedMotion || Duration <= 1e-4f)
        {
            bPulseActive = false;
            return;
        }
        PulseForwardCm = ForwardCm;
        PulseRightCm = RightCm;
        PulseUpCm = UpCm;
        PulsePitchDeg = PitchDeg;
        PulseRollDeg = RollDeg;
        PulseDuration = Duration;
        PulseElapsed = 0.f;
        bPulseActive = true;
    }

    // Proportional event-tier feedback bundle (/game-feel workflow step 2).
    float TriggerEvent(double NowSec, ELabFeelTier Tier, float CurrentTimeScale,
        bool bReducedMotion, bool bClassroom, bool bWithHitStop = true)
    {
        if (bReducedMotion) return CurrentTimeScale;
        switch (Tier)
        {
        case ELabFeelTier::Small:
            AddTrauma(NowSec, 0.11f, false);
            TriggerPulse(-0.18f, 0.f, 0.14f, 0.45f, 0.6f, 0.09f, false);
            return CurrentTimeScale;
        case ELabFeelTier::Medium:
            AddTrauma(NowSec, bClassroom ? 0.12f : 0.34f, false);
            TriggerPulse(-0.55f, 0.16f, 0.42f, 1.35f, -1.6f, 0.14f, false);
            if (!bClassroom) TryTriggerFlash(NowSec, 0.20f, false, bReduceFlash);
            return (bWithHitStop && !bClassroom)
                ? RequestHitStop(NowSec, 0.042f, 0.14f, CurrentTimeScale, false)
                : CurrentTimeScale;
        case ELabFeelTier::Large:
            AddTrauma(NowSec, bClassroom ? 0.16f : 0.78f, false);
            TriggerPulse(-1.35f, 0.35f, 0.88f, 2.8f, -3.2f, 0.20f, false);
            if (!bClassroom) TryTriggerFlash(NowSec, 0.45f, false, bReduceFlash);
            return (bWithHitStop && !bClassroom)
                ? RequestHitStop(NowSec, 0.092f, 0.07f, CurrentTimeScale, false)
                : CurrentTimeScale;
        }
        return CurrentTimeScale;
    }

    FLabFeelOutput Step(double NowSec, float CurrentTimeScale, bool bReducedMotion)
    {
        FLabFeelOutput Out{};
        const float RawDt = LastRealSec < 0.0 ? 0.f : float(NowSec - LastRealSec);
        LastRealSec = NowSec;
        const float RealDt = LabFeelMath::Clamp(RawDt, 0.f, 10.f);
        const float PhaseDt = LabFeelMath::Clamp(RawDt, 0.f, 0.05f);

        if (bReducedMotion)
        {
            const float Restore = StopUntilSec > 0.0 ? PreStopTimeScale : CurrentTimeScale;
            Reset(Restore);
            Out.TimeScale = Restore;
            return Out;
        }

        // 1. Hit-stop deadline check in real unscaled time.
        if (StopUntilSec > 0.0)
        {
            if (NowSec >= StopUntilSec)
            {
                Out.TimeScale = PreStopTimeScale;
                StopUntilSec = 0.0;
                ActiveSlowScale = PreStopTimeScale;
            }
            else
            {
                Out.TimeScale = ActiveSlowScale;
            }
        }
        else
        {
            Out.TimeScale = CurrentTimeScale;
        }

        // 2. Trauma decay and quadratic shake in real unscaled time.
        if (Trauma > 0.f)
        {
            Trauma = std::max(0.f, Trauma - TraumaDecay * RealDt);
            if (Trauma > 0.f)
            {
                NoiseClock += PhaseDt * 2.8f;
                const float Shake = Trauma * Trauma * ShakeStrength;
                Out.CamPitchDeg = 1.35f * Shake * LabFeelMath::SampleLayeredNoise(1.1f, NoiseClock);
                Out.CamYawDeg = 1.05f * Shake * LabFeelMath::SampleLayeredNoise(3.7f, NoiseClock);
                Out.CamRollDeg = 1.65f * Shake * LabFeelMath::SampleLayeredNoise(7.3f, NoiseClock);
                Out.ArmOffsetX -= 0.85f * Shake;
                Out.ArmOffsetY += 0.55f * Shake * LabFeelMath::SampleLayeredNoise(5.2f, NoiseClock);
                Out.ArmOffsetZ += 0.65f * Shake * LabFeelMath::SampleLayeredNoise(9.4f, NoiseClock);
            }
        }

        if (BubbleStrength > 0.f && ShakeStrength > 0.f)
        {
            const float Amplitude = BubbleStrength * ShakeStrength;
            Out.CamPitchDeg += .035f * Amplitude * LabFeelMath::SampleLayeredNoise(.5f, BubbleClock);
            Out.CamRollDeg += .020f * Amplitude * LabFeelMath::SampleLayeredNoise(2.1f, BubbleClock);
            Out.ArmOffsetZ += .028f * Amplitude * LabFeelMath::SampleLayeredNoise(4.f, BubbleClock);
        }

        // 3. Equip spring (overshoot pop for light precision tools; weighted lift-settle for heavy vessels).
        if (bEquipActive)
        {
            EquipElapsed += RealDt;
            if (EquipElapsed >= EquipDuration)
            {
                bEquipActive = false;
                EquipElapsed = EquipDuration;
            }
            else
            {
                const float T = EquipElapsed / EquipDuration;
                if (EquipWeight == ELabToolWeightClass::LightPrecision)
                {
                    const float Rem = 1.f - LabFeelMath::EaseOutBack(T, 1.55f);
                    Out.ArmOffsetZ -= 2.4f * Rem;
                    Out.ArmOffsetX -= 1.1f * Rem;
                    Out.ArmPitchDeg -= 4.2f * Rem;
                }
                else
                {
                    const float Scale = EquipWeight == ELabToolWeightClass::HeavyApparatus ? 1.35f : 1.0f;
                    const float Lift = 1.f - LabFeelMath::EaseOutCubic(T);
                    const float SettleDip = std::sin(T * float(LabFeelMath::Pi)) * (1.f - T);
                    Out.ArmOffsetZ -= (3.6f * Lift + 0.85f * SettleDip) * Scale;
                    Out.ArmOffsetX -= 1.3f * Lift * Scale;
                    Out.ArmPitchDeg -= (5.4f * Lift + 1.6f * SettleDip) * Scale;
                    Out.ArmRollDeg += 2.2f * Lift * Scale;
                }
            }
        }

        // 4. Micro-action pulse (bell envelope returning strictly to 0 rest).
        if (bPulseActive)
        {
            PulseElapsed += RealDt;
            if (PulseElapsed >= PulseDuration)
            {
                bPulseActive = false;
                PulseElapsed = PulseDuration;
            }
            else
            {
                const float T = PulseElapsed / PulseDuration;
                const float Env = std::sin(T * float(LabFeelMath::Pi)) * (1.f - 0.35f * T);
                Out.ArmOffsetX += PulseForwardCm * Env;
                Out.ArmOffsetY += PulseRightCm * Env;
                Out.ArmOffsetZ += PulseUpCm * Env;
                Out.ArmPitchDeg += PulsePitchDeg * Env;
                Out.ArmRollDeg += PulseRollDeg * Env;
            }
        }

        // 5. Photosensitivity-safe flash decay in real time.
        if (FlashAlpha > 0.f)
        {
            FlashAlpha = std::max(0.f, FlashAlpha - FlashDecay * RealDt);
            Out.FlashAlpha = FlashAlpha;
        }

        return Out;
    }
};
