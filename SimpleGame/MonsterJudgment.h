#pragma once
#include <algorithm>

// Shared judgment rules. Senses and navigation belong to the world simulation.
namespace MonsterJudgment
{
struct Profile
{
    float intelligence;
    float fleeThreshold;
};

// CrystalCaveLayout order: goblin, gnome, ghoul, blade wolf. Prototype tuning values.
inline constexpr Profile Profiles[] = {{80, 68}, {50, 79}, {15, 94}, {55, 78}};

struct State
{
    float fear = 0;
    float estimatedThreat = 0;
    float experiencedDamage = 0;
};

inline void Damage(State &state, int damage, int maxHp)
{
    const float increase = static_cast<float>(damage) / (std::max)(1, maxHp) * 36.f;
    state.experiencedDamage = (std::min)(29.f, state.experiencedDamage + increase);
}

inline float LossThreat(const Profile &profile, int originalGroupSize, int observedDeaths)
{
    if (originalGroupSize <= 1 || observedDeaths <= 0)
        return 0;
    const float fraction = static_cast<float>(observedDeaths) / originalGroupSize;
    return fraction * (profile.intelligence >= 40 ? 96.f : 75.f);
}

inline void Evaluate(State &state, const Profile &profile, int hp, int maxHp, int groupSize, int observedDeaths,
                     int nearbyAllies, int perceivedEnemies, bool dangerKnown, float elapsed, float secondsSinceLoss)
{
    state.experiencedDamage = (std::max)(0.f, state.experiencedDamage - elapsed * (dangerKnown ? 4.f : 8.f));
    const float injury = (1.f - static_cast<float>(hp) / (std::max)(1, maxHp)) * 24.f;
    const float loss = LossThreat(profile, groupSize, observedDeaths) *
        (std::clamp)((18.f - secondsSinceLoss) / 12.f, 0.f, 1.f);
    const float outnumbered = static_cast<float>((std::max)(0, perceivedEnemies - nearbyAllies));
    const float pressure = (std::min)(30.f, outnumbered * (profile.intelligence >= 40 ? 12.f : 7.f));
    const float support = static_cast<float>((std::max)(0, nearbyAllies - 1)) * 3.f;
    state.estimatedThreat = dangerKnown ?
        (std::clamp)(loss + injury + pressure + state.experiencedDamage - support, 0.f, 100.f) : 0.f;
    state.fear = (std::max)(state.estimatedThreat, state.fear - elapsed * (dangerKnown ? 6.f : 14.f));
}

inline bool EnterFlee(const State &state, const Profile &profile)
{
    return state.fear >= profile.fleeThreshold;
}

enum class RetreatAction { Withdraw, Counter, Regroup };

inline RetreatAction DecideRetreat(float fleeingSeconds, bool enemySeen, float enemyDistance, bool blocked,
                                    bool supported, float distanceGained)
{
    if (fleeingSeconds < 1.35f) return RetreatAction::Withdraw;
    if (enemySeen && enemyDistance <= 9.f &&
        (blocked || (supported && fleeingSeconds >= 2.f) || fleeingSeconds >= 4.5f))
        return RetreatAction::Counter;
    if (fleeingSeconds >= 4.5f || (!enemySeen && fleeingSeconds >= 2.4f && distanceGained >= 6.f))
        return RetreatAction::Regroup;
    return RetreatAction::Withdraw;
}
}
