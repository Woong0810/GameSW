#pragma once
#include <algorithm>

// Shared judgment rules. Senses and navigation belong to the world simulation.
namespace MonsterJudgment
{
struct Profile
{
    float intelligence;
    float fleeThreshold;
    float releaseThreshold;
};

// CrystalCaveLayout order: goblin, gnome, ghoul, blade wolf. Prototype tuning values.
inline constexpr Profile Profiles[] = {{80, 75, 55}, {50, 92, 72}, {15, 99, 79}, {55, 92, 72}};

struct State
{
    float fear = 0;
    float estimatedThreat = 0;
    float experiencedDamage = 0;
};

inline void Damage(State &state, int damage, int maxHp)
{
    // Individual injuries alone cannot cross any species' flee threshold.
    const float increase = static_cast<float>(damage) / (std::max)(1, maxHp) * 10.f;
    const float previous = state.experiencedDamage;
    state.experiencedDamage = (std::min)(15.f, previous + increase);
    state.fear = (std::min)(100.f, state.fear + state.experiencedDamage - previous);
}

inline float LossThreat(const Profile &profile, int originalGroupSize, int observedDeaths)
{
    if (originalGroupSize <= 1 || observedDeaths <= 0)
        return 0;
    // Even simple creatures react to witnessed loss; intelligence enables finer assessment.
    if (observedDeaths >= originalGroupSize - 1)
        return 85.f;
    const float fraction = static_cast<float>(observedDeaths) / originalGroupSize;
    if (profile.intelligence >= 40 && fraction >= .66f)
        return 70.f;
    return fraction >= .5f ? 45.f : 20.f;
}

inline void Evaluate(State &state, const Profile &profile, int hp, int maxHp, int groupSize, int observedDeaths,
                     int nearbyAllies, bool dangerKnown, float calmSeconds)
{
    if (!dangerKnown && calmSeconds > 0)
    {
        state.fear = (std::max)(0.f, state.fear - calmSeconds * 3.f);
        state.experiencedDamage = (std::max)(0.f, state.experiencedDamage - calmSeconds);
        state.estimatedThreat = 0;
        return;
    }
    const float injury = (1.f - static_cast<float>(hp) / (std::max)(1, maxHp)) * 8.f;
    const float loss = LossThreat(profile, groupSize, observedDeaths);
    const float support = profile.intelligence >= 40 ? (std::max)(0, nearbyAllies - 1) * 2.f : 0.f;
    state.estimatedThreat =
        (std::clamp)(loss + injury + (std::max)(0.f, state.experiencedDamage - support), 0.f, 100.f);
    state.fear = (std::max)(state.fear, state.estimatedThreat);
}

inline bool EnterFlee(const State &state, const Profile &profile)
{
    return state.fear >= profile.fleeThreshold;
}

inline bool ExitFlee(const State &state, const Profile &profile, float fleeingSeconds, float safeSeconds,
                     float dangerDistance)
{
    return fleeingSeconds >= 6.f && safeSeconds >= 8.f && dangerDistance >= 22.f &&
           state.fear <= profile.releaseThreshold;
}
}
