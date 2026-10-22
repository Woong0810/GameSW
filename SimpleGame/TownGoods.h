#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include "ShopKind.h"

// Game estimates/user-defined prices, NOT canonical shop prices. See TOWN_SERVICES.md.
namespace TownGoods
{
enum class Id { MinorPotion, StandardPotion, RockBread, Jerky, Count };

struct Definition
{
    Id id;
    const wchar_t *name;
    std::int64_t buyPrice, sellPrice;
    int healing, satiety;
};

inline constexpr std::array<Definition, 4> Catalog{{
    {Id::MinorPotion, L"하급 회복 포션", 3000, 1200, 25, 0},
    {Id::StandardPotion, L"중급 회복 포션", 18000, 7200, 60, 0},
    {Id::RockBread, L"돌빵", 20, 8, 0, 35},
    {Id::Jerky, L"육포", 100, 40, 0, 70}
}};
inline constexpr unsigned StackLimit = 99;

inline const Definition *Find(Id id)
{
    const auto index = static_cast<size_t>(id);
    return index < Catalog.size() ? &Catalog[index] : nullptr;
}

inline bool SoldAt(Id id, ShopKind shop)
{
    const auto *item = Find(id);
    return item && ((shop == ShopKind::General && item->satiety > 0) ||
                    (shop == ShopKind::Potions && item->healing > 0));
}

// User-defined steel starter values; optional iron shield retains its prototype estimate.
// Shared by specialized shop purchase prices and repair bases.
inline constexpr std::int64_t AxeValue = 300000, MaceValue = 250000, HammerValue = 300000;
inline constexpr std::int64_t SwordValue = 300000, SpearValue = 250000;
inline constexpr std::int64_t IronShieldValue = 10000, SteelShieldValue = 300000;
inline constexpr int FullRepairPercent = 50;

inline std::optional<std::int64_t> RepairPrice(std::int64_t replacement, float current, float maximum)
{
    if (replacement <= 0 || replacement > 1000000000 || !std::isfinite(current) || !std::isfinite(maximum) ||
        maximum <= 0 || current < 0 || current > maximum)
        return std::nullopt;

    if (current == maximum)
        return 0;

    const double missing = (static_cast<double>(maximum) - current) / maximum;
    const auto price = static_cast<std::int64_t>(std::ceil(replacement * .01 * FullRepairPercent * missing));
    return price > 0 ? price : 1;
}
}
