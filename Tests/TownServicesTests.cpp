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
    assert(PlayerStatus::TestSword.material == ShieldDefense::Material::Steel);
    assert(PlayerStatus::TestSpear.material == ShieldDefense::Material::Steel);
    assert(PlayerStatus::StartingAxe.itemLevel == 24 && PlayerStatus::TestMace.itemLevel == 24 &&
           PlayerStatus::TestHammer.itemLevel == 24 && PlayerStatus::TestShields[1].itemLevel == 32);
    const int slot = PlayerStatus::MainHandSlot;
    assert(!stats.Repair(slot));
    stats.Wear(slot, 50);
    const auto price = TownGoods::RepairPrice(TownGoods::AxeValue, stats.Durability(slot), 100);
    assert(price && *price == 75000);
    assert(stats.Repair(slot) && stats.Durability(slot) == 100);
    stats.Wear(slot, 10000);
    assert(stats.Durability(slot) == 0);
    assert(stats.Repair(slot) && stats.Durability(slot) == 100);
    assert(!stats.Repair(-1));
    assert(!TownGoods::RepairPrice(8000, -1, 100));
    assert(!TownGoods::RepairPrice(8000, 10, 0));
    assert(!TownGoods::RepairPrice(8000, std::numeric_limits<float>::quiet_NaN(), 100));
    assert(TownGoods::RepairPrice(8000, 100, 100) == 0);

    // Distinct instances: new weapon swaps must not alias the axe's durability.
    using namespace PlayerStatus;
    assert(stats.AddEquipment(GearId::Sword));
    assert(stats.AddEquipment(GearId::Spear));
    assert(stats.AddEquipment(GearId::SteelShield));
    assert(stats.Equip(MainHandSlot, &TestSword));
    stats.Wear(MainHandSlot, 10);
    assert(stats.Equip(MainHandSlot, &TestSpear));
    assert(stats.Durability(MainHandSlot) == 100);
    stats.Wear(MainHandSlot, 20);
    assert(stats.Equip(MainHandSlot, &TestSword));
    assert(stats.Durability(MainHandSlot) == 90);
    assert(!stats.Equip(OffHandSlot, &TestShields[1]));
    assert(stats.WeaponKind() == EquipmentKind::Sword);
    assert(stats.Equip(MainHandSlot, nullptr));
    assert(stats.Equip(OffHandSlot, &TestShields[1]));
    assert(!stats.Equip(MainHandSlot, &TestSpear));
    assert(!stats.Equip(MainHandSlot, &TestSword));

    PlayerSurvival::State hunger;
    hp = 100;
    hunger.Advance(480, true, hp, 100);
    assert(std::abs(hunger.Satiety() - 30) < 1e-7 && hp == 100);
    assert(hunger.Eat(70) && hunger.Satiety() == 100);
    hunger.Advance(1440, false, hp, 100); // city/observer guard
    assert(hunger.Satiety() == 100 && hp == 100);
    hunger.Advance(100 * 480. / 70, true, hp, 100);
    assert(hunger.Satiety() < 1e-7 && hp == 100); // no damage before time actually spent empty
    hunger.Advance(.9, true, hp, 100);
    assert(hp == 100);
    hunger.Advance(.1, true, hp, 100);
    assert(hp == 99);
    assert(hunger.Eat(35) && hunger.Satiety() == 35);
    hunger.Advance(100000, true, hp, 100);
    assert(hp == 0);
    hunger.Advance(1, true, hp, 100);
    assert(hp == 0);

    inventory.ResetPrototype();
    assert(inventory.BuyGood(Id::RockBread) == TradeStatus::Ready);
    assert(!inventory.EatGood(Id::RockBread)); // full: no waste
    hp = 100;
    inventory.AdvanceSurvival(480, true, hp, 100);
    hp = 50;
    assert(!inventory.UseGood(Id::RockBread, hp, 100)); // food never heals HP
    assert(inventory.EatGood(Id::RockBread) && hp == 50);
    assert(std::abs(inventory.Survival().Satiety() - 65) < 1e-7);
    auto snapshot = inventory;
    assert(snapshot.Survival().Satiety() == inventory.Survival().Satiety());

    PlayerInventory torch;
    torch.ResetPrototype();
    assert(torch.BuyGood(Id::MagicTorch) == TradeStatus::Ready);
    assert(torch.ToggleTorch() && torch.TorchLit());
    assert(torch.GoodCount(Id::MagicTorch) == 0 && torch.TorchFuelMinutes() == 4320);
    hp = 100;
    torch.AdvanceSurvival(60, true, hp, 100);
    assert(torch.TorchFuelMinutes() == 4260);
    assert(torch.ToggleTorch() && !torch.TorchLit());
    torch.AdvanceSurvival(60, true, hp, 100);
    assert(torch.TorchFuelMinutes() == 4260);
    assert(torch.ToggleTorch() && torch.TorchFuelMinutes() == 4260);
    torch.AdvanceSurvival(60, false, hp, 100);
    assert(torch.TorchFuelMinutes() == 4260);
    auto torchSnapshot = torch;
    assert(torchSnapshot.TorchLit() && torchSnapshot.TorchFuelMinutes() == 4260);
    torch.AdvanceSurvival(4260, true, hp, 100);
    assert(!torch.TorchLit() && torch.TorchFuelMinutes() == 0 && !torch.ToggleTorch());
}
