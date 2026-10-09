#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

// CrystalCaveLayout order: goblin, gnome, ghoul, blade wolf.
// One source for combat, temporary box poses and debug range visualization.
namespace MonsterAttack
{
struct Profile
{
    float range, windup, recovery;
    int damage;
};

inline constexpr Profile Profiles[] = {{1.35f, .65f, .95f, 10}, {1.45f, .55f, 1.1f, 14},
                                       {1.4f, .4f, .7f, 18}, {1.6f, .5f, .9f, 15}};
constexpr float ForwardCos = .4f;
constexpr float StrikeFlash = .12f; // Display only; damage occurs once at the windup boundary.
constexpr size_t RangeSegments = 24;
constexpr size_t RangeCapacity = 8;
constexpr float RangeRefresh = .1f;

inline float ApproachStop(const Profile &profile)
{
    // Stop inside the shared attack range, not at the former fixed 2m distance.
    return (std::max)(.1f, profile.range - .2f);
}

inline bool InRange(float dx, float dz, float heading, const Profile &profile)
{
    const float distance = std::hypot(dx, dz);
    return distance <= profile.range &&
           -dx * std::sin(heading) + dz * std::cos(heading) >= distance * ForwardCos;
}

inline float Smooth(float t)
{
    t = (std::clamp)(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

struct Pose
{
    float lean = 0, crouch = 0, twist = 0;
    float leftPitch = 0, rightPitch = 0, leftRoll = 0, rightRoll = 0;
    float jaw = 0;
};

inline Pose Mix(const Pose &a, const Pose &b, float t)
{
    const auto mix = [t](float x, float y) { return x + (y - x) * t; };
    return {mix(a.lean, b.lean), mix(a.crouch, b.crouch), mix(a.twist, b.twist),
            mix(a.leftPitch, b.leftPitch), mix(a.rightPitch, b.rightPitch),
            mix(a.leftRoll, b.leftRoll), mix(a.rightRoll, b.rightRoll), mix(a.jaw, b.jaw)};
}

inline Pose Sample(int type, int phase, float remaining)
{
    if (phase == 0 || type < 0 || type >= 4)
        return {};
    const Pose ready[] = {{-.10f, .04f, -.25f, -.3f, -2.45f, .12f, -.35f, 0},
                          {-.08f, .16f, 0, -.65f, -.65f, .3f, -.3f, 0},
                          {-.08f, .05f, .12f, -2.1f, -1.7f, .45f, -.45f, 0},
                          {-.10f, .16f, 0, 0, -.22f, 0, 0, 1}};
    const Pose strike[] = {{.18f, .02f, .25f, -.4f, -.95f, .12f, .30f, 0},
                           {.20f, .04f, 0, -1.45f, -1.45f, .08f, -.08f, 0},
                           {.24f, .02f, -.12f, -.9f, -1.1f, .12f, -.12f, 0},
                           {.30f, .03f, 0, 0, .12f, 0, 0, 0}};
    const auto &profile = Profiles[type];
    if (phase == 1)
    {
        const float t = (std::clamp)(1.f - remaining / profile.windup, 0.f, 1.f);
        if (t < .82f)
            return Mix({}, ready[type], Smooth(t / .82f));
        return Mix(ready[type], strike[type], Smooth((t - .82f) / .18f));
    }
    // The first recovery pose is the impact pose, not a jump back to idle.
    const float elapsed = profile.recovery - remaining;
    return Mix(strike[type], {}, Smooth(elapsed / (profile.recovery * .55f)));
}
}
