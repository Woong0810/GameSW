#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

// Bounded local hit response. Damage/Fear rules and global world time are unchanged.
namespace HitFeedback
{
constexpr float RecoilDuration = .24f;
constexpr float FlashDuration = .07f;
constexpr float EffectDuration = .28f;
constexpr float HitStopDuration = .045f;
constexpr float KnockbackDuration = .16f;
constexpr float KnockbackStep = .05f;
constexpr float MonsterWalkRadius = 1.25f; // Same clearance as existing cave monster movement.
inline constexpr float KnockbackDistance[] = {.45f, .30f, .25f, .40f};
constexpr size_t EffectCapacity = 32;
constexpr size_t SparkCount = 6;

constexpr float DeathDustDuration = .85f;
constexpr float DeathDustDelay = .035f;
constexpr float DeathDustEmission = .12f;
constexpr size_t DeathDustCapacity = 32;
constexpr size_t DeathDustParticles = 48;

inline float Advance(float remaining, float dt)
{
    return (std::max)(0.f, remaining - (std::max)(0.f, dt));
}

inline float ConsumePause(float &remaining, float dt)
{
    dt = (std::max)(0.f, dt);
    const float paused = (std::clamp)(remaining, 0.f, dt);
    remaining = Advance(remaining, dt);
    return dt - paused; // Preserve the active part when a frame crosses the pause end.
}

inline float KnockbackProgress(float remaining)
{
    const float t = (std::clamp)(1.f - remaining / KnockbackDuration, 0.f, 1.f);
    return t * (2.f - t); // Integrated ease-out distance; independent of frame rate.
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
