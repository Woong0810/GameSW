#pragma once
#include <array>

namespace PlayerProgression
{
// Cumulative targets for levels 2, 3 and 4 (novel ch. 22, 35, 50).
inline constexpr std::array<unsigned,3> LevelThresholds{6,30,150};
inline constexpr auto MaxLevel = LevelThresholds.size() + 1;
inline constexpr unsigned SoulPerLevel = 10;

inline constexpr unsigned Level(unsigned experience)
{
    unsigned level = 1;
    for (unsigned threshold : LevelThresholds)
    {
        if (experience < threshold) break;
        ++level;
    }
    return level;
}

inline constexpr unsigned NextThreshold(unsigned experience)
{
    for (unsigned threshold : LevelThresholds)
        if (experience < threshold) return threshold;
    return 0;
}

inline constexpr unsigned FirstKillExperience(int grade)
{
    return grade >= 1 && grade <= 9 ? static_cast<unsigned>(10 - grade) : 0;
}
}
