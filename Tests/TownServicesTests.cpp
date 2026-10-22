// Optional standalone regression source. Link PlayerInventory.cpp; not built/run by this change.
#include "../SimpleGame/PlayerInventory.h"
#include "../SimpleGame/PlayerStats.h"
#include <cassert>
#include <limits>

int main()
{
    using TownGoods::Id;
    PlayerInventory inventory;
    inventory.ResetPrototype();
    assert(inventory.GoodCount(Id::MinorPotion) == 0);
    assert(inventory.BuyGood(Id::StandardPotion) == TradeStatus::InsufficientFunds);
    assert(inventory.Stones() == 10000);
    assert(inventory.BuyGood(Id::MinorPotion) == TradeStatus::Ready);
    assert(inventory.Stones() == 7000 && inventory.GoodCount(Id::MinorPotion) == 1);
    int hp = 100;
    assert(!inventory.UseGood(Id::MinorPotion, hp, 100));
    hp = 0;
    assert(!inventory.UseGood(Id::MinorPotion, hp, 100));
    hp = 90;
    assert(inventory.UseGood(Id::MinorPotion, hp, 100) && hp == 100);
    assert(inventory.SellGood(Id::MinorPotion) == TradeStatus::Empty);
    assert(inventory.BuyGood(Id::MinorPotion) == TradeStatus::Ready);
    assert(inventory.SellGood(Id::MinorPotion) == TradeStatus::Ready);
    assert(inventory.Stones() == 5200);
    assert(inventory.BuyGood(static_cast<Id>(-1)) == TradeStatus::InvalidItem);
    assert(inventory.GoodCount(Id::Count) == 0);

    PlayerStatus::Stats stats;
    assert(PlayerStatus::StartingAxe.material == ShieldDefense::Material::Steel);
    assert(PlayerStatus::TestMace.material == ShieldDefense::Material::Steel);
    assert(PlayerStatus::TestHammer.material == ShieldDefense::Material::Steel);
    assert(PlayerStatus::StartingAxe.itemLevel == 24 && PlayerStatus::TestMace.itemLevel == 24 &&
           PlayerStatus::TestHammer.itemLevel == 24 && PlayerStatus::TestShields[1].itemLevel == 32);
    const int slot = PlayerStatus::MainHandSlot;
    assert(!stats.Repair(slot));
    stats.Wear(slot, 50);
    const auto price = TownGoods::RepairPrice(TownGoods::AxeValue, stats.Durability(slot), 100);
    assert(price && *price == 62500);
    assert(stats.Repair(slot) && stats.Durability(slot) == 100);
    stats.Wear(slot, 10000);
    assert(stats.Durability(slot) == 0);
    assert(stats.Repair(slot) && stats.Durability(slot) == 100);
    assert(!stats.Repair(-1));
    assert(!TownGoods::RepairPrice(8000, -1, 100));
    assert(!TownGoods::RepairPrice(8000, 10, 0));
    assert(!TownGoods::RepairPrice(8000, std::numeric_limits<float>::quiet_NaN(), 100));
    assert(TownGoods::RepairPrice(8000, 100, 100) == 0);
}
