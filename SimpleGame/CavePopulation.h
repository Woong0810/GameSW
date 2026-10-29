#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>

// Prototype tuning, not original-novel rules. Independent of the player's camera.
namespace CavePopulation
{
inline constexpr size_t ExplorerLimit = 12;
inline constexpr size_t LootLimit = 4096;
inline constexpr int RespawnChecks = 32, RespawnBudget = 2;
inline constexpr int RespawnOccupancyChecks = 4;
inline constexpr double RespawnMinutes = 30.;
inline constexpr float ExplorerTick = .1f, HuntRadius = 36.f;
inline constexpr float Windup = .32f, Recovery = .65f, MeleeRange = 1.65f;
inline constexpr size_t NoTarget = static_cast<size_t>(-1);
inline bool AdvanceAttack(int &phase, float &remaining, float dt)
{
    if (phase<=0 || !std::isfinite(dt) || dt<=0) return false;
    remaining-=dt;
    if (remaining>0) return false;
    const bool strike=phase==1;
    if (strike) remaining+=Recovery;
    phase=strike && remaining>0 ? 2 : 0;
    if (phase==0) remaining=0;
    return strike;
}
inline bool RespawnReady(int hp, double due, double now, bool occupied, bool dust)
{
    return hp <= 0 && due >= 0 && now >= due && !occupied && !dust;
}
inline std::uint64_t LifeKey(std::uint32_t spawn, std::uint32_t generation)
{
    return (static_cast<std::uint64_t>(generation) << 32) | spawn;
}
}
