#pragma once
#include "PlayerInventory.h"
#include "PlayerStats.h"
#include <cmath>

namespace CarryLoad
{
// Compare whole grams and deciliters at capacity boundaries.
struct Load
{
    std::int64_t grams = 0;
    std::int64_t deciliters = 0;

    void Add(Load item, std::int64_t count = 1)
    {
        grams += item.grams * count;
        deciliters += item.deciliters * count;
    }
};

inline constexpr std::int64_t BaseStorage = 500, BackpackStorage = 200;
inline constexpr Load MagicStone{50, 1};
// Indexed by TownGoods::Id and PlayerStatus::GearId, respectively.
inline constexpr std::array<Load, TownGoods::Catalog.size()> Goods{{
    {400, 4}, {550, 5}, {650, 11}, {400, 7}, {100, 2}, {650, 6},
    {1550, 18}, {150, 2}, {300, 3}, {150, 3}, {0, 0}
}};
inline constexpr std::array<Load, PlayerStatus::GearCatalog.size()> Equipment{{
    {4000, 50}, {3000, 40}, {5000, 60}, {6000, 90}, {8000, 110}, {2000, 30}, {3000, 50}, {1200, 25}
}};

inline Load Good(TownGoods::Id id) { return Goods[static_cast<size_t>(id)]; }
inline Load Gear(PlayerStatus::GearId id) { return Equipment[static_cast<size_t>(id)]; }
inline Load Capacity(const PlayerInventory &inventory, const PlayerStatus::Stats &stats)
{
    return {std::llround(static_cast<double>(stats.CarryCapacity()) * 1000.0),
            BaseStorage + (inventory.GoodCount(TownGoods::Id::Backpack) ? BackpackStorage : 0)};
}

inline Load Current(const PlayerInventory &inventory, const PlayerStatus::Stats &stats)
{
    Load load;
    load.Add(MagicStone, static_cast<std::int64_t>(inventory.MagicStones().size()));
    for (const auto &good : TownGoods::Catalog)
        load.Add(Good(good.id), inventory.GoodCount(good.id));
    if (inventory.TorchFuelMinutes() > 0)
        load.Add(Good(TownGoods::Id::MagicTorch));
    for (const auto &owned : stats.OwnedEquipment())
    {
        Load item = Gear(owned.id);
        if (stats.IsEquipped(owned.instance))
            item.deciliters = 0;
        load.Add(item);
    }
    return load;
}

enum class Limit { None, Weight, Storage };
inline Limit Check(Load current, Load capacity, Load item)
{
    if (current.grams + item.grams > capacity.grams)
        return Limit::Weight;
    if (current.deciliters + item.deciliters > capacity.deciliters)
        return Limit::Storage;
    return Limit::None;
}

inline const wchar_t *Message(Limit limit)
{
    return limit == Limit::Weight ? L"소지 중량 한도를 초과합니다." : L"수납 공간이 부족합니다.";
}
}
