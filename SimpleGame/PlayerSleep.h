#pragma once

#include "PlayerHitReaction.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

// User rule: one 80/20 roll per sleep. Timing/visual coefficients are prototype tuning.
namespace PlayerSleep
{
inline constexpr float ClockMultiplier = 10.f;
inline float MovementMultiplier(double gameMinutes, float seconds)
{
    if (!std::isfinite(gameMinutes) || !std::isfinite(seconds) || seconds<=0) return 0;
    return static_cast<float>((std::clamp)(gameMinutes/(2.*seconds),0.,static_cast<double>(ClockMultiplier)));
}
inline constexpr double DurationMinutes = 120.;
inline double Remaining(double slept) { return (std::max)(0.,DurationMinutes-slept); }
inline bool TimedOut(double slept) { return slept>=DurationMinutes-1.e-7; }
inline constexpr float LieSeconds = .8f;
inline constexpr float RiseSeconds = .4f;
inline constexpr float Darkness = .90f;
inline constexpr size_t RaiderCapacity = 8;
inline constexpr int PlacementTrials = 32;

inline float AdvanceBlend(float blend, bool sleeping, float dt)
{
    if (!std::isfinite(dt) || dt <= 0) return blend;
    const float step = dt / (sleeping ? LieSeconds : RiseSeconds);
    return (std::clamp)(blend + (sleeping ? step : -step), 0.f, 1.f);
}

inline float Ease(float blend)
{
    const float t = (std::clamp)(blend, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// A rigid whole-body recline: no limb stretching. The same transform is applied
// to the rendered skin AND the hand sockets, so equipped gear follows the body.
inline PlayerAnimation::Matrix Root(float blend)
{
    const float t = Ease(blend), angle = t * 1.57079632679f;
    const float c = std::cos(angle), s = std::sin(angle);
    return {1,0,0,0, 0,c,-s,0, 0,s,c,0, 0,.12f*s,.42f*t,1};
}

inline PlayerAnimation::Pose Pose(PlayerAnimation::Pose pose, float blend)
{
    if (blend <= 0) return pose;
    const auto root = Root(blend);
    for (auto &bone : pose) bone = PlayerHitReaction::Multiply(root, bone);
    return pose;
}

inline bool CanReuse(bool dead, bool dust)
{
    return dead && !dust; // Loot is owned by the independent ground-pile pool.
}

struct Ambush
{
    bool pending = false;
    double dueMinutes = 0, nextPlacementMinute = 0;

    void Begin(int roll, double delayRoll)
    {
        pending = roll >= 0 && roll < 80;
        dueMinutes = 30. + 80. * (std::clamp)(delayRoll, 0., 1.); // Inside the two-hour sleep window.
        nextPlacementMinute = 0;
    }
    void Cancel() { pending = false; }
    bool Ready(double slept) const
    {
        return pending && slept >= dueMinutes && slept >= nextPlacementMinute;
    }
    void Retry(double slept) { nextPlacementMinute = slept + 10.; }
};
}
