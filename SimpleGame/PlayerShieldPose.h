#pragma once

#include "PlayerHitReaction.h"
#include "ShieldDefense.h"
#include "PlayerStats.h"
#include <array>

namespace PlayerShieldPose
{
struct Key
{
    float time, shoulder, elbow;
};

// Raise, chop with the top rim, recover. Shared with the rendered hit ribbon;
// metres come from the existing rig, and rotations never lengthen either arm.
inline constexpr std::array<Key, 6> StrikeKeys{{
    {0.f, -.85f, .85f}, {.10f, -1.1f, .75f}, {.28f, -1.8f, .50f},
    {.38f, -.95f, .95f}, {.48f, -.35f, .80f}, {.90f, -.85f, .85f}
}};

inline PlayerAnimation::Matrix RotateX(float angle, float x, float y, float z)
{
    const float c = std::cos(angle), s = std::sin(angle);
    PlayerAnimation::Matrix rotation{1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 0, 0, 0, 1};
    rotation[12] = x - rotation[0] * x - rotation[4] * y - rotation[8] * z;
    rotation[13] = y - rotation[1] * x - rotation[5] * y - rotation[9] * z;
    rotation[14] = z - rotation[2] * x - rotation[6] * y - rotation[10] * z;
    return rotation;
}

inline float BaseAttackElapsed(float elapsed, PlayerStatus::EquipmentKind attackKind)
{
    // A shield strike must not simultaneously play the main-hand axe swing.
    return attackKind == PlayerStatus::EquipmentKind::Shield ? -1.f : elapsed;
}

inline PlayerAnimation::Pose Apply(PlayerAnimation::Pose pose, bool equipped, float remaining,
                                  float elapsed = -1, PlayerStatus::EquipmentKind attackKind = PlayerStatus::EquipmentKind::Axe)
{
    if (!equipped)
        return pose;

    const float t = (std::clamp)(remaining / ShieldDefense::ResponseDuration, 0.f, 1.f);
    const float response = std::sin(3.14159265359f * t);

    float shoulder = StrikeKeys[0].shoulder, elbow = StrikeKeys[0].elbow;
    if (elapsed >= 0 && attackKind == PlayerStatus::EquipmentKind::Shield)
    {
        for (size_t i = 1; i < StrikeKeys.size(); ++i)
            if (elapsed <= StrikeKeys[i].time)
            {
                const auto &a = StrikeKeys[i - 1], &b = StrikeKeys[i];
                float blend = (std::clamp)((elapsed - a.time) / (b.time - a.time), 0.f, 1.f);
                blend = blend * blend * (3.f - 2.f * blend);
                shoulder = a.shoulder + (b.shoulder - a.shoulder) * blend;
                elbow = a.elbow + (b.elbow - a.elbow) * blend;
                break;
            }
    }
    else
        elbow += .10f * response; // Blocking recoil only; do not alter a live strike's hit path.

    pose[7] = PlayerHitReaction::Multiply(pose[0], RotateX(shoulder, -.19f, .625f, 0));
    pose[8] = PlayerHitReaction::Multiply(pose[7], RotateX(elbow, -.265f, .475f, .015f));
    return pose;
}
}
