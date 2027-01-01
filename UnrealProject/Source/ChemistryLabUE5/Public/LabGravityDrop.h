#pragma once

#include <algorithm>
#include <cmath>

// Vertical flight over a previously probed support. All units are cm and s.
// Evaluate at the exact contact time, even when a slow frame spans a bounce.
struct FLabGravityDrop
{
    double Height = 0.;
    double Speed = 0.;
    bool Active = false;

    static constexpr float MaxHeight = 140.f;
    static constexpr double Gravity = 850.;
    static constexpr double Restitution = .21;
    static constexpr double BreakSpeed = 208.;

    static float ImpactGain(double SpeedCmS)
    {
        return float(std::clamp(SpeedCmS / 285., 0., 1.));
    }

    void Begin(double HeightCm)
    {
        Height = std::clamp(HeightCm, 0., double(MaxHeight));
        Speed = 0.;
        Active = Height > 0.;
    }

    double Step(double Seconds, bool Instant)
    {
        double FirstImpact = 0.;
        while (Active && (Seconds > 0. || Instant))
        {
            const double ContactSpeed = std::sqrt(Speed*Speed + 2.*Gravity*Height);
            const double Until = (ContactSpeed - Speed) / Gravity;
            if (!Instant && Until > Seconds)
            {
                Height = std::max(0., Height - (Speed + .5*Gravity*Seconds)*Seconds);
                Speed += Gravity*Seconds;
                break;
            }
            if (FirstImpact == 0.) FirstImpact = ContactSpeed;
            Seconds -= Until;
            Height = 0.;
            Speed = -Restitution * ContactSpeed;
            Active = !Instant && Speed < -18.;
            if (!Active) Speed = 0.;
        }
        return FirstImpact;
    }
};
