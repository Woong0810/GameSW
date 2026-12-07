#pragma once
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <cmath>

// User rule: two game hours between monster lives. Other values are prototype tuning.
namespace CavePopulation
{
inline constexpr size_t ExplorerLimit = 12;
inline constexpr size_t LootLimit = 4096;
inline constexpr int RespawnChecks = 32, RespawnBudget = 2;
inline constexpr int RespawnOccupancyChecks = 4;
inline constexpr double RespawnMinutes = 120.;
inline constexpr float WaitingNoSpawnRadius = 16.f, WaitingPlacementClearance = 20.f, WaitingGridCell = 32.f;
inline constexpr size_t NoTarget = static_cast<size_t>(-1);
inline constexpr unsigned FieldPackLimit = 8;
inline constexpr unsigned FieldPackSize(unsigned day, unsigned firstDay, bool deathfiend)
{
    const unsigned growth = deathfiend ? day / 2 : ((std::max)(1u, day) - 1) / 2;
    return (std::min)(FieldPackLimit, firstDay + growth);
}
inline int WaitingCell(float coordinate)
{
    return static_cast<int>(std::floor(coordinate / WaitingGridCell));
}
inline bool WaitingSpotClear(float distanceSquared)
{
    return std::isfinite(distanceSquared) && distanceSquared >= WaitingPlacementClearance * WaitingPlacementClearance;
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
