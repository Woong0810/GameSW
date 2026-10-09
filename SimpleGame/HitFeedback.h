#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

// Visual-only prototype response. Does not change HP, AI, collision or time scale.
namespace HitFeedback
{
constexpr float RecoilDuration = .24f;
constexpr float FlashDuration = .07f;
constexpr float EffectDuration = .28f;
constexpr size_t EffectCapacity = 32;
constexpr size_t SparkCount = 6;

inline float Advance(float remaining, float dt)
{
    return (std::max)(0.f, remaining - (std::max)(0.f, dt));
}

inline float Recoil(float remaining)
{
    if (remaining <= 0)
        return 0;
    const float elapsed = RecoilDuration - (std::clamp)(remaining, 0.f, RecoilDuration);
    return std::sin(3.14159265359f * elapsed / RecoilDuration);
}

inline float Flash(float remaining)
{
    const float elapsed = RecoilDuration - remaining;
    return remaining > 0 ? (std::clamp)(1.f - elapsed / FlashDuration, 0.f, 1.f) : 0.f;
}

inline float DeathOpacity(float remaining)
{
    return (std::clamp)(remaining / .10f, 0.f, 1.f);
}
}
