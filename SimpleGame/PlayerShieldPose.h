#pragma once

#include "PlayerHitReaction.h"
#include "ShieldDefense.h"
#include "PlayerStats.h"
#include <array>

namespace PlayerShieldPose
{
// Character faces +Z: anatomical right is -X (forearm.R), left is +X.
inline constexpr size_t MainHandBone = 8;
inline constexpr size_t OffHandBone = 6;

inline PlayerAnimation::Matrix MirrorX(PlayerAnimation::Matrix matrix)
{
    // S * matrix * S, S=diag(-1,1,1,1): preserve proper rotations and reflect
    // translations. Mirror ANIMATION, never the body mesh or its tattoos.
    for (size_t column = 0; column < 4; ++column)
        for (size_t row = 0; row < 4; ++row)
            if ((column == 0) != (row == 0))
                matrix[column * 4 + row] = -matrix[column * 4 + row];
    return matrix;
}

inline PlayerAnimation::Pose RightHandedAttack(const PlayerAnimation::Pose &pose)
{
    // Legacy PAN1 attack was authored on forearm.L. Retarget to the right arm
    // along with torso/other limbs so the shoulder and elbow remain connected.
    constexpr std::array<size_t, 11> opposite{0, 3, 4, 1, 2, 7, 8, 5, 6, 10, 9};
    PlayerAnimation::Pose result{};
    for (size_t i = 0; i < result.size(); ++i)
        result[i] = MirrorX(pose[opposite[i]]);
    return result;
}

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

// Procedural spear thrust: rotate connected joints, never stretch limb vertices.
// The live model and cached damage ribbon use this same pose and strike window.
inline constexpr std::array<Key, 6> SpearKeys{{
    {0.f, 0.f, 0.f}, {.10f, .20f, .41f}, {.28f, .20f, .41f},
    {.38f, -.55f, 1.16f}, {.48f, .20f, .41f}, {.90f, 0.f, 0.f}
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
    // Shield/spear strikes use their own joints, not the baked axe upper-body swing.
    return attackKind == PlayerStatus::EquipmentKind::Shield || attackKind == PlayerStatus::EquipmentKind::Spear
        ? -1.f : elapsed;
}

inline PlayerAnimation::Pose Apply(PlayerAnimation::Pose pose, bool equipped, float remaining,
                                  float elapsed = -1, PlayerStatus::EquipmentKind attackKind = PlayerStatus::EquipmentKind::Axe)
{
    if (elapsed >= 0 && attackKind == PlayerStatus::EquipmentKind::Spear)
    {
        for (size_t i = 1; i < SpearKeys.size(); ++i)
            if (elapsed <= SpearKeys[i].time)
            {
                const auto &a = SpearKeys[i - 1], &b = SpearKeys[i];
                float t = (std::clamp)((elapsed - a.time) / (b.time - a.time), 0.f, 1.f);
                t = t * t * (3.f - 2.f * t);
                pose[7] = PlayerHitReaction::Multiply(pose[0], RotateX(a.shoulder + (b.shoulder - a.shoulder) * t,
                                                                       -.19f, .625f, 0));
                pose[MainHandBone] = PlayerHitReaction::Multiply(pose[7], RotateX(a.elbow + (b.elbow - a.elbow) * t,
                                                                               -.265f, .475f, .015f));
                break;
            }
    }
    else if (elapsed >= 0 && attackKind != PlayerStatus::EquipmentKind::Shield && attackKind != PlayerStatus::EquipmentKind::None)
        pose = RightHandedAttack(pose);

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

    pose[5] = PlayerHitReaction::Multiply(pose[0], RotateX(shoulder, .19f, .625f, 0));
    pose[OffHandBone] = PlayerHitReaction::Multiply(pose[5], RotateX(elbow, .265f, .475f, .015f));
    return pose;
}
}
