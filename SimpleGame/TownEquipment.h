#pragma once
#include "PlayerStats.h"
#include "PlayerInventory.h"
#include "CarryLoad.h"
#include <utility>

namespace TownEquipment
{
inline constexpr int ResalePercent = 40; // Temporary game rule, not a canonical price.
inline bool SoldAt(PlayerStatus::GearId id, ShopKind shop)
{
    const auto *item = PlayerStatus::GearDefinition(id);
    return item && shop == ShopKind::Equipment; // One store buys/sells both weapons and defensive equipment.
}
inline StoneAmount BasePrice(PlayerStatus::GearId id)
{
    using PlayerStatus::GearId;
    switch (id)
    {
    case GearId::Axe: return TownGoods::AxeValue;
    case GearId::Mace: return TownGoods::MaceValue;
    case GearId::Hammer: return TownGoods::HammerValue;
    case GearId::Sword: return TownGoods::SwordValue;
    case GearId::Spear: return TownGoods::SpearValue;
    case GearId::Bow: return TownGoods::BowValue;
    case GearId::IronShield: return TownGoods::IronShieldValue;
    case GearId::SteelShield: return TownGoods::SteelShieldValue;
    default: return 0;
    }
}
inline std::optional<StoneAmount> SellPrice(const PlayerStatus::EquipmentInstance &owned)
{
    const auto *item = PlayerStatus::GearDefinition(owned.id);
    const auto base = BasePrice(owned.id);
    if (!item || base <= 0 || !std::isfinite(owned.durability) || owned.durability < 0 ||
        owned.durability > item->maxDurability || item->maxDurability <= 0)
        return std::nullopt;
    const auto price = static_cast<StoneAmount>(std::floor(base * .01 * ResalePercent *
                                                         (owned.durability / item->maxDurability)));
    return (std::max)(StoneAmount{1}, price);
}
enum class Status { Ready, Invalid, WrongShop, InsufficientFunds, Full, Missing, Overflow, LoadLimit };
struct Result
{
    Status status = Status::Invalid;
    std::uint64_t instance = 0;
    StoneAmount price = 0;
    CarryLoad::Limit loadLimit = CarryLoad::Limit::None;
};

inline Result Buy(PlayerStatus::Stats &stats, PlayerInventory &inventory, ShopKind shop, PlayerStatus::GearId id)
{
    if (!SoldAt(id, shop))
        return {Status::WrongShop};
    const auto price = BasePrice(id);
    if (price <= 0)
        return {Status::Invalid};
    if (inventory.Stones() < price)
        return {Status::InsufficientFunds};
    const auto limit = CarryLoad::Check(CarryLoad::Current(inventory, stats), CarryLoad::Capacity(inventory, stats), CarryLoad::Gear(id));
    if (limit != CarryLoad::Limit::None)
        return {Status::LoadLimit, 0, 0, limit};
    auto nextStats = stats;
    const auto instance = nextStats.AddEquipment(id);
    if (!instance)
        return {Status::Full};
    auto nextInventory = inventory;
    if (!nextInventory.Spend(price))
        return {Status::InsufficientFunds};
    stats = std::move(nextStats);
    inventory = std::move(nextInventory);
    return {Status::Ready, instance, price};
}

inline Result Sell(PlayerStatus::Stats &stats, PlayerInventory &inventory, ShopKind shop, std::uint64_t instance)
{
    const auto *owned = stats.FindEquipment(instance);
    if (!owned)
        return {Status::Missing};
    if (!SoldAt(owned->id, shop))
        return {Status::WrongShop};
    const auto price = SellPrice(*owned);
    if (!price)
        return {Status::Invalid};
    auto nextInventory = inventory;
    if (!nextInventory.Credit(*price))
        return {Status::Overflow};
    auto nextStats = stats;
    if (!nextStats.RemoveEquipment(instance))
        return {Status::Missing};
    stats = std::move(nextStats); // Selling an equipped item unequips only that instance.
    inventory = std::move(nextInventory);
    return {Status::Ready, instance, *price};
}
}
