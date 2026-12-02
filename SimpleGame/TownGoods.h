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
enum class Id { MinorPotion, StandardPotion, RockBread, Jerky, Herb, HighPotion, MagicTorch, Compass, PocketWatch, Bandage, Backpack, Count };
enum class Use { Heal, Eat, Torch, Direction, Time, CureBleed, CurePoison, Storage };

struct Definition
{
    Id id;
    const wchar_t *name;
    std::int64_t buyPrice, sellPrice;
    int healing, satiety;
    ShopKind shop;
    Use use;
    const wchar_t *shortName, *description;
};

inline constexpr std::array<Definition, static_cast<size_t>(Id::Count)> Catalog{{
    {Id::MinorPotion, L"하급 회복 포션", 3000, 1200, 25, 0, ShopKind::Supplies, Use::Heal, L"하", L"HP +25 · 회복량/가격 임시"},
    {Id::StandardPotion, L"중급 회복 포션", 18000, 7200, 60, 0, ShopKind::Supplies, Use::Heal, L"중", L"HP +60 · 회복량/가격 임시"},
    {Id::RockBread, L"돌빵", 20, 8, 0, 35, ShopKind::Food, Use::Eat, L"빵", L"포만감 +35 · 구매가 원작 참고"},
    {Id::Jerky, L"육포", 100, 40, 0, 70, ShopKind::Food, Use::Eat, L"육", L"포만감 +70 · 가격 임시"},
    {Id::Herb, L"약초", 300, 120, 0, 0, ShopKind::Supplies, Use::CurePoison, L"약", L"마비독만 해제 · HP 회복 없음 · 가격 임시"},
    {Id::HighPotion, L"상급 회복 포션", 200000, 80000, 120, 0, ShopKind::Supplies, Use::Heal, L"상", L"HP +120 · 구매가 원작 참고 / 회복량 임시"},
    {Id::MagicTorch, L"마법 횃불", 10000, 4000, 0, 0, ShopKind::Magic, Use::Torch, L"불", L"켜기/끄기 · 3일 · 최초 점화 시 1개 소모 · 구매가 원작 참고"},
    {Id::Compass, L"나침반", 2000, 800, 0, 0, ShopKind::Supplies, Use::Direction, L"침", L"바라보는 방위를 HUD에 표시하거나 숨김 · 비소모"},
    {Id::PocketWatch, L"회중시계", 5000, 2000, 0, 0, ShopKind::Supplies, Use::Time, L"시", L"현재 시각과 미궁 폐쇄까지 남은 시간을 표시하거나 숨김 · 비소모"},
    {Id::Bandage, L"붕대", 200, 80, 0, 0, ShopKind::Supplies, Use::CureBleed, L"붕", L"출혈만 해제 · HP 회복 없음 · 가격 임시"},
    {Id::Backpack, L"탐험 배낭", 1500, 600, 0, 0, ShopKind::Supplies, Use::Storage, L"낭", L"소지 시 수납 +20L · 한 개만 보유"}
}};
static_assert([] {
    for (const auto &item : Catalog)
        if (!item.name || !*item.name || !item.shortName || !*item.shortName ||
            !item.description || !*item.description)
            return false;
    return true;
}(), "Goods require a name, short label and tooltip description.");

inline constexpr unsigned StackLimit = 99;
inline constexpr double TorchMinutes = 3 * 24 * 60;
inline constexpr float TorchRadius = 12.f; // Prototype lighting radius, not a canonical specification.

inline const Definition *Find(Id id)
{
    const auto index = static_cast<size_t>(id);
    return index < Catalog.size() ? &Catalog[index] : nullptr;
}

inline bool SoldAt(Id id, ShopKind shop)
{
    const auto *item = Find(id);
    return item && shop != ShopKind::None && item->shop == shop;
}

// User-defined steel starter values; optional iron shield retains its prototype estimate.
// Shared by specialized shop purchase prices and repair bases.
inline constexpr std::int64_t AxeValue = 300000, MaceValue = 250000, HammerValue = 300000;
inline constexpr std::int64_t SwordValue = 300000, SpearValue = 250000, BowValue = 45000;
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
