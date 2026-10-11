#pragma once

#include "PlayerHitReaction.h"
#include "ShieldDefense.h"

namespace PlayerShieldPose
{
inline PlayerAnimation::Pose Apply(PlayerAnimation::Pose pose, bool equipped, float remaining)
{
    if (!equipped)
        return pose;
    const float t = (std::clamp)(remaining / ShieldDefense::ResponseDuration, 0.f, 1.f);
    const float response = std::sin(3.14159265359f * t);
    // Passive ready pose: free hand follows the torso, not the axe's two-hand swing.
    auto shift = PlayerAnimation::Matrices(PlayerAnimation::Rest())[0];
    shift[12] = .07f;
    shift[13] = .16f;
    shift[14] = .18f - .045f * response;
    pose[7] = pose[8] = PlayerHitReaction::Multiply(pose[0], shift);
    return pose;
}
}
