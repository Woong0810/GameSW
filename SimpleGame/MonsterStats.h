#pragma once

#include "CombatStats.h"
#include "CrystalCaveLayout.h"
#include <array>
#include <cstddef>

namespace MonsterStatus
{
inline constexpr CombatStats::Values AlliedGhoul{10.f, 6.f, 1.f, 100.f, 10.f, 5.f, 2.f};

// Goblin, gnome, ghoul, blade wolf: strength, agility, dexterity, HP, endurance, resistance, attack tool.
// Tools include natural claws/teeth. Values are game balance estimates.
inline constexpr std::array<CombatStats::Values, 4> Profiles{{
    {5.f, 7.f, 2.f, 38.f, 7.f, 2.f, 2.f},
    {8.f, 5.f, 3.f, 72.f, 8.f, 4.f, 5.f},
    {13.f, 7.f, 1.f, 120.f, 12.f, 7.f, 5.f},
    {10.f, 13.f, 1.f, 90.f, 11.f, 4.f, 4.f}
}};

inline const CombatStats::Values &For(CrystalCaveLayout::Monster type)
{
    return Profiles[static_cast<std::size_t>(type)];
}

inline CombatStats::Values ForFloor(CrystalCaveLayout::Monster type, bool secondFloor, int grade)
{
    auto stats = For(type);
    if (secondFloor)
    {
        stats.vitality *= 1.25f;
        stats.weaponPower += 5.f;
        stats.physicalResistance += 2.f;
    }
    if (grade == 8)
    {
        stats.vitality *= 1.25f;
        stats.weaponPower += 5.f;
        stats.magicResistance = 10.f;
    }
    return stats;
}
}
