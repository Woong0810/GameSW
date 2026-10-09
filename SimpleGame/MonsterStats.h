#pragma once

#include "CombatStats.h"
#include "CrystalCaveLayout.h"
#include <array>
#include <cstddef>

namespace MonsterStatus
{
// Goblin, gnome, ghoul, blade wolf: strength, agility, dexterity, HP, endurance, resistance, attack tool.
// Tools include natural claws/teeth. Rank 9 starter opponents, not original-novel stat claims.
inline constexpr std::array<CombatStats::Values, 4> Profiles{{
    {4.f, 6.f, 2.f, 35.f, 6.f, 1.f, 1.f},
    {6.f, 4.f, 3.f, 55.f, 7.f, 2.f, 3.f},
    {10.f, 6.f, 1.f, 100.f, 10.f, 5.f, 2.f},
    {7.f, 10.f, 1.f, 70.f, 9.f, 3.f, 1.f}
}};

inline const CombatStats::Values &For(CrystalCaveLayout::Monster type)
{
    return Profiles[static_cast<std::size_t>(type)];
}
}
