#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// Tunable prototype balance, not original-novel material statistics.
namespace ShieldDefense
{
enum class Material { Wood, Iron, Steel };
enum class Tier { Low, Medium, High };

struct Profile
{
    const wchar_t *name;
    int lowLimit, mediumLimit;
    float mediumReduction, highReduction, durability, wearMultiplier;
};

inline constexpr std::array<Profile, 3> Profiles{{
    {L"목재", 10, 18, .60f, .00f, 80.f, 1.25f},
    {L"철",   14, 26, .65f, .05f, 120.f, 1.f},
    {L"강철", 18, 36, .70f, .10f, 180.f, .75f}
}};
inline constexpr float ForwardCos = .5f; // +/-60 degrees; sides and rear are not guarded.
inline constexpr float ResponseDuration = .24f;

inline const Profile &For(Material material)
{
    return Profiles[static_cast<size_t>(material)];
}

inline bool InFront(float dx, float dz, float facing)
{
    const float distance = std::hypot(dx, dz);
    // A coincident attacker has no meaningful front direction.
    return distance > .0001f &&
           (dx * std::sin(facing) + dz * std::cos(facing)) / distance >= ForwardCos;
}

struct Result
{
    int damage, prevented;
    float wear, knockback;
    Tier tier;
};

inline Result Resolve(int incoming, Material material)
{
    incoming = (std::max)(0, incoming);
    const auto &p = For(material);
    const Tier tier = incoming <= p.lowLimit ? Tier::Low : incoming <= p.mediumLimit ? Tier::Medium : Tier::High;
    const float reduction = tier == Tier::Low ? 1.f : tier == Tier::Medium ? p.mediumReduction : p.highReduction;
    const int damage = (std::clamp)(static_cast<int>(std::lround(incoming * (1.f - reduction))), 0, incoming);
    const int prevented = incoming - damage;
    // Full blocks still wear the shield. Overwhelming impacts also load its material.
    const float wear = incoming > 0 ? (.15f + incoming * .04f + prevented * .02f) * p.wearMultiplier : 0.f;
    return {damage, prevented, wear, incoming > 0 ? damage / static_cast<float>(incoming) : 0.f, tier};
}
}
