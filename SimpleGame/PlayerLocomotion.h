#pragma once

#include "PlayerHitReaction.h"
#include "BoxPlayerModel.h"

// Directional adaptation of the baked Walk/Run clips. No bone scaling or new
// per-frame IK: rotate each whole leg chain around its animated hip.
namespace PlayerLocomotion
{
using Matrix = PlayerAnimation::Matrix;
using Pose = PlayerAnimation::Pose;

inline std::array<float, 3> Point(const Matrix &m, float x, float y, float z)
{
    return {m[0] * x + m[4] * y + m[8] * z + m[12],
            m[1] * x + m[5] * y + m[9] * z + m[13],
            m[2] * x + m[6] * y + m[10] * z + m[14]};
}

inline Matrix HipTurn(float angle, float x, float z)
{
    const float c = std::cos(angle), s = std::sin(angle);
    return {c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0,
            x - c * x - s * z, 0, z + s * x - c * z, 1};
}

inline float LowestFoot(const Pose &pose)
{
    float lowest = 100;
    for (const auto &part : BoxPlayerModel::Parts)
    {
        if (part.bone != 9 && part.bone != 10)
            continue;
        for (int corner = 0; corner < 8; ++corner)
            lowest = (std::min)(lowest, Point(pose[part.bone],
                corner & 1 ? part.maxX : part.minX, corner & 2 ? part.maxY : part.minY,
                corner & 4 ? part.maxZ : part.minZ)[1]);
    }
    return lowest;
}

template<class Bones>
inline Pose Directional(Pose pose, const Pose &upper, float angle, const Bones &bones)
{
    if (!std::isfinite(angle) || std::abs(angle) < .00001f)
        return pose; // Forward walking and running remain byte-for-byte unchanged.

    const float floor = LowestFoot(pose);
    for (size_t bone : {0u, 5u, 6u, 7u, 8u})
        pose[bone] = upper[bone]; // Upright walking upper body for sideways/backward running.

    for (size_t thigh : {1u, 3u})
    {
        const size_t foot = thigh == 1 ? 9 : 10;
        const auto originalFoot = pose[foot];
        const auto &hip = bones[thigh];
        const auto current = Point(pose[thigh], hip.x, hip.y, hip.z);
        const auto turn = HipTurn(angle, current[0], current[2]);
        const auto wanted = Point(pose[0], hip.x, hip.y, hip.z);
        // One rigid correction for thigh/shin/foot preserves knee continuity,
        // segment lengths and level planted feet without rubber-leg stretching.
        for (size_t bone : {thigh, thigh + 1, foot})
        {
            pose[bone] = PlayerHitReaction::Multiply(turn, pose[bone]);
            for (size_t axis = 0; axis < 3; ++axis)
                pose[bone][12 + axis] += wanted[axis] - current[axis];
        }

        // Keep toes facing the aim instead of twisting boots 180 degrees while
        // backpedalling. Rotate back around the ankle, preserving the shin joint.
        const auto &ankle = bones[foot];
        const auto target = Point(pose[foot], ankle.x, ankle.y, ankle.z);
        for (size_t column = 0; column < 3; ++column)
            for (size_t row = 0; row < 3; ++row)
                pose[foot][column * 4 + row] = originalFoot[column * 4 + row];
        for (size_t row = 0; row < 3; ++row)
            pose[foot][12 + row] = target[row] - pose[foot][row] * ankle.x -
                pose[foot][4 + row] * ankle.y - pose[foot][8 + row] * ankle.z;
    }

    // Keep the source clip's grounded/airborne height after the upper body is
    // neutralized. Apply equally to all bones, never stretch individual limbs.
    const float correction = floor - LowestFoot(pose);
    for (auto &bone : pose)
        bone[13] += correction;
    return pose;
}

template<class Bones>
inline Pose AttackLayer(Pose attack, const Pose &locomotion, const Bones &bones)
{
    // Retarget the attack's hands FIRST. Never mirror the moving legs with the
    // legacy left-handed attack. Only the root and arms keep the attack pose.
    const float floor = LowestFoot(locomotion);
    for (size_t thigh : {1u, 3u})
    {
        const size_t foot = thigh == 1 ? 9 : 10;
        const auto &hip = bones[thigh];
        const auto current = Point(locomotion[thigh], hip.x, hip.y, hip.z);
        const auto wanted = Point(attack[0], hip.x, hip.y, hip.z);
        for (size_t bone : {thigh, thigh + 1, foot})
        {
            attack[bone] = locomotion[bone];
            for (size_t axis = 0; axis < 3; ++axis)
                attack[bone][12 + axis] += wanted[axis] - current[axis];
        }
    }

    // One shared vertical offset preserves the lower clip's ground contact and
    // airborne height. Weapons and hit samples use this SAME layered pose.
    const float correction = floor - LowestFoot(attack);
    for (auto &bone : attack)
        bone[13] += correction;
    return attack;
}
}
