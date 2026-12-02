#pragma once

#include <algorithm>
#include <cmath>

// Shared prototype combat rules. These coefficients are project balance, not canonical formulas.
namespace CombatStats
{
struct Values
{
    float strength = 0, agility = 0, dexterity = 0;
    float vitality = 1, endurance = 0, physicalResistance = 0;
    float weaponPower = 0, magicResistance = 0;

    int AttackPower() const
    {
        return (std::max)(1, static_cast<int>(std::lround(weaponPower + strength * 1.25f +
                                                        agility * .5f + dexterity * .5f)));
    }

    int MaxHp() const
    {
        return (std::max)(1, static_cast<int>(std::lround(vitality)));
    }

    int MaxStamina() const
    {
        return (std::max)(1, static_cast<int>(std::lround(endurance * 10.f)));
    }
};

inline int PhysicalDamage(const Values &attacker, const Values &defender)
{
    // Minimum one damage for a successful hit; dodge/critical/elemental effects are separate future systems.
    return (std::max)(1, static_cast<int>(std::lround(attacker.AttackPower() -
                                                    (std::max)(0.f, defender.physicalResistance))));
}
}
