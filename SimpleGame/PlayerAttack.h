#pragma once

#include <algorithm>
#include <cmath>

// Timing shared by input, one-shot pose sampling and the impact event.
// Matches Tools/Hunyuan3D/player_attack.json and the baked Attack action.
namespace PlayerAttack
{
constexpr float Duration = .9f;
constexpr float ImpactTime = .38f;
constexpr float Range = 3.f;
constexpr float ForwardCosine = .35f;
constexpr float ImpactFlashDuration = .12f; // Display only; never repeats damage.

// Shared horizontal sector: gameplay and its debug drawing must not drift.
inline bool InRange(float dx, float dz, float heading)
{
    const float distance = std::hypot(dx, dz);
    return distance <= Range && dx * std::sin(heading) + dz * std::cos(heading) >= distance * ForwardCosine;
}

inline bool CrossedImpact(float beforeRemaining, float afterRemaining)
{
    const float impactRemaining = Duration - ImpactTime;
    return beforeRemaining > impactRemaining && afterRemaining <= impactRemaining;
}

inline float Elapsed(float remaining)
{
    return remaining > 0 ? (std::clamp)(Duration - remaining, 0.f, Duration) : -1.f;
}
}
