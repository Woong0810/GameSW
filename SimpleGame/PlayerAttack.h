#pragma once

#include <algorithm>

// Timing shared by input, one-shot pose sampling and the impact event.
// Matches Tools/Hunyuan3D/player_attack.json and the baked Attack action.
namespace PlayerAttack
{
constexpr float Duration = .9f;
constexpr float ImpactTime = .38f;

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
