#pragma once

#include "PlayerAnimation.h"
#include <algorithm>
#include <cmath>

namespace PlayerHitReaction
{
inline constexpr float RecoilDuration = .28f;
inline constexpr float FlashDuration = .16f;
inline constexpr float KnockbackDuration = .18f;
inline constexpr float KnockbackDistance = .30f;
inline constexpr float KnockbackStep = .05f;
inline constexpr float Invulnerability = .45f;
inline constexpr float NumberDuration = .85f;
inline constexpr float LeanAngle = .18f;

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

inline float KnockbackProgress(float remaining)
{
    const float t = (std::clamp)(1.f - remaining / KnockbackDuration, 0.f, 1.f);
    return t * (2.f - t);
}

inline PlayerAnimation::Matrix Multiply(const PlayerAnimation::Matrix &a, const PlayerAnimation::Matrix &b)
{
    PlayerAnimation::Matrix result{};
    for (size_t column = 0; column < 4; ++column)
        for (size_t row = 0; row < 4; ++row)
            for (size_t k = 0; k < 4; ++k)
                result[column * 4 + row] += a[k * 4 + row] * b[column * 4 + k];
    return result;
}

inline PlayerAnimation::Pose Pose(PlayerAnimation::Pose pose, float recoil, float side, float forward, bool attacking)
{
    if (recoil <= 0)
        return pose;
    // Hit response is additive. Feet/legs stay on their locomotion pose. During
    // an attack the arms/axe retain the authored swing and its exact hit path.
    const float amount = LeanAngle * (std::clamp)(recoil, 0.f, 1.f) * (attacking ? .5f : 1.f);
    const float ax = forward * amount, az = -side * amount;
    const float cx = std::cos(ax), sx = std::sin(ax), cz = std::cos(az), sz = std::sin(az);
    PlayerAnimation::Matrix bend{
        cz, sz, 0, 0, -sz * cx, cz * cx, sx, 0,
        sz * sx, -cz * sx, cx, 0, 0, 0, 0, 1
    };
    // Rotate around the upper torso, not the ground or actor origin.
    bend[12] = -bend[4] * .58f;
    bend[13] = .58f - bend[5] * .58f;
    bend[14] = -bend[6] * .58f;
    pose[0] = Multiply(bend, pose[0]);
    if (!attacking)
        for (size_t bone : {5u, 6u, 7u, 8u})
            pose[bone] = Multiply(bend, pose[bone]);
    return pose;
}
}
