#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

// Game estimates, NOT canonical shop prices. Evidence and limitations: TOWN_SERVICES.md.
namespace TownGoods
{
enum class Id { MinorPotion, StandardPotion, Count };

struct Definition
{
    Id id;
    const wchar_t *name;
    std::int64_t buyPrice, sellPrice;
    int healing;
};

inline constexpr std::array<Definition, 2> Catalog{{
    {Id::MinorPotion, L"하급 회복 포션", 3000, 1200, 25},
    {Id::StandardPotion, L"중급 회복 포션", 18000, 7200, 60}
}};
inline constexpr unsigned StackLimit = 99;

inline const Definition *Find(Id id)
{
    const auto index = static_cast<size_t>(id);
    return index < Catalog.size() ? &Catalog[index] : nullptr;
}

// Estimated replacement values for the existing prototype equipment, not actual gear-sale offers.
inline constexpr std::int64_t AxeValue = 8000, MaceValue = 10000, HammerValue = 12000;
inline constexpr std::int64_t IronShieldValue = 10000, SteelShieldValue = 18000;
inline constexpr int FullRepairPercent = 20;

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
