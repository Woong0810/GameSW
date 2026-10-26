// Optional standalone regression. Link PlayerInventory.cpp. Not built/run by Codex.
#include "../SimpleGame/TownEquipment.h"
#include <cassert>
#include <limits>

int main()
{
    using namespace PlayerStatus;
    using TownEquipment::Status;
    Stats stats;
    PlayerInventory bag;
    bag.ResetPrototype();
    assert(stats.OwnedEquipment().size() == 1);
    assert(!stats.Equip(MainHandSlot, &TestSword)); // no free instance from equipping
    assert(!stats.EquipInstance(MainHandSlot, 9999));
    assert(TownEquipment::Buy(stats, bag, ShopKind::Equipment, GearId::Sword).status == Status::InsufficientFunds);
    assert(bag.Credit(2000000));
    const auto first = TownEquipment::Buy(stats, bag, ShopKind::Equipment, GearId::Sword);
    const auto second = TownEquipment::Buy(stats, bag, ShopKind::Equipment, GearId::Sword);
    assert(first.status == Status::Ready && second.status == Status::Ready && first.instance != second.instance);
    assert(stats.EquipInstance(MainHandSlot, first.instance));
    stats.Wear(MainHandSlot, 50);
    assert(stats.EquipInstance(MainHandSlot, second.instance) && stats.Durability(MainHandSlot) == 100);
    assert(stats.EquipInstance(MainHandSlot, first.instance) && stats.Durability(MainHandSlot) == 50);
    const auto before = bag.Stones();
    assert(TownEquipment::Sell(stats, bag, ShopKind::General, first.instance).status == Status::WrongShop);
    assert(bag.Stones() == before && stats.IsEquipped(first.instance));
    const auto sold = TownEquipment::Sell(stats, bag, ShopKind::Equipment, first.instance);
    assert(sold.status == Status::Ready && sold.price == 60000);
    assert(stats.WeaponKind() == EquipmentKind::None && !stats.FindEquipment(first.instance));
    assert(stats.FindEquipment(second.instance)->durability == 100);
    assert(bag.Stones() == before + sold.price);
    assert(TownEquipment::Sell(stats, bag, ShopKind::Equipment, first.instance).status == Status::Missing);
    assert(!stats.EquipInstance(MainHandSlot, first.instance));
    assert(TownEquipment::Buy(stats, bag, ShopKind::General, GearId::Spear).status == Status::WrongShop);
    const auto shield = TownEquipment::Buy(stats, bag, ShopKind::Equipment, GearId::SteelShield);
    assert(shield.status == Status::Ready && stats.EquipInstance(OffHandSlot, shield.instance));
    assert(!stats.EquipInstance(MainHandSlot, second.instance)); // forbidden sword + shield
    assert(stats.EquipInstance(OffHandSlot, 0));
    assert(stats.EquipInstance(MainHandSlot, second.instance));
    stats.Wear(MainHandSlot, 100);
    assert(TownEquipment::SellPrice(*stats.FindEquipment(second.instance)) == 1);
    const Stats snapshot = stats;
    assert(snapshot.FindEquipment(second.instance)->durability == 0);
    assert(bag.Credit((std::numeric_limits<StoneAmount>::max)() - bag.Stones()));
    assert(TownEquipment::Sell(stats, bag, ShopKind::Equipment, second.instance).status == Status::Overflow);
    assert(stats.IsEquipped(second.instance) && stats.FindEquipment(second.instance));
    assert(!bag.Credit(1));
    while (stats.OwnedEquipment().size() < GearCapacity) assert(stats.AddEquipment(GearId::Mace));
    const auto fullWallet = bag.Stones();
    assert(TownEquipment::Buy(stats, bag, ShopKind::Equipment, GearId::Mace).status == Status::Full);
    assert(bag.Stones() == fullWallet && stats.OwnedEquipment().size() == GearCapacity);
    assert(!TownGoods::SoldAt(TownGoods::Id::RockBread, ShopKind::Equipment));
    assert(TownGoods::SoldAt(TownGoods::Id::RockBread, ShopKind::General));
    assert(TownGoods::SoldAt(TownGoods::Id::Jerky, ShopKind::General));
    assert(!TownGoods::SoldAt(TownGoods::Id::MinorPotion, ShopKind::General));
    assert(TownGoods::SoldAt(TownGoods::Id::MinorPotion, ShopKind::Potions));
    for (size_t i = 0; i < GearCatalog.size(); ++i)
    {
        const auto id = static_cast<GearId>(i);
        assert(TownEquipment::SoldAt(id, ShopKind::Equipment));
        assert(!TownEquipment::SoldAt(id, ShopKind::General));
        assert(!TownEquipment::SoldAt(id, ShopKind::Potions));
    }
}
