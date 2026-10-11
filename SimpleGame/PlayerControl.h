#pragma once

#include <cmath>

namespace PlayerControl
{
struct Direction
{
    float x, z;
};

// Inverse of the orthographic ground-plane projection. Pixels use top-left
// origin; aiming at the player's feet is intentionally a small dead zone.
inline bool GroundDirection(float dx, float dy, float scale, float yaw, float pitch, Direction &result)
{
    const float pitchSin = std::sin(pitch);
    if (!std::isfinite(dx) || !std::isfinite(dy) || scale <= 0 ||
        std::abs(pitchSin) < .08f || dx * dx + dy * dy < 9.f)
        return false;
    const float right = dx / scale, forward = dy / (scale * pitchSin);
    const float c = std::cos(yaw), s = std::sin(yaw);
    result = {right * c + forward * s, -right * s + forward * c};
    return true;
}

inline float LocalMovementAngle(float dx, float dz, float heading)
{
    return std::atan2(dx * std::cos(heading) - dz * std::sin(heading),
                      dx * std::sin(heading) + dz * std::cos(heading));
}
}
