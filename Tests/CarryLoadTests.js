'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const read = name => fs.readFileSync(path.join(__dirname, '..', 'SimpleGame', name), 'utf8');

const source = read('CarryLoad.h');
const loads = name => [...source.match(new RegExp(name + '\\{\\{([\\s\\S]*?)\\}\\}'))[1]
    .matchAll(/\{(\d+), (\d+)\}/g)].map(([, grams, deciliters]) => ({grams: +grams, deciliters: +deciliters}));
const goods = loads('Goods');
const gear = loads('Equipment');
const stone = {grams: 50, deciliters: 1};
assert.ok(source.includes('MagicStone{50, 1}'));
assert.equal(goods.length, [...read('TownGoods.h').matchAll(/\{Id::\w+, L"/g)].length);
assert.equal(gear.length, 8);
const [, base, extra] = source.match(/BaseStorage = (\d+), BackpackStorage = (\d+)/).map(Number);
const body = source.match(/inline Limit Check[^\n]*\s*\{([\s\S]*?)\n\}/)[1]
    .replace(/Limit::(\w+)/g, (_, name) => JSON.stringify(name));
const check = new Function('current', 'capacity', 'item', body);

const starter = {grams: gear[0].grams, deciliters: 0}; // Worn axe uses weight without bag volume.
const capacity = {grams: 40000, deciliters: base};
for (const item of [...gear.slice(1), ...goods.slice(0, -1), stone, stone]) {
    assert.equal(check(starter, capacity, item), 'None');
    starter.grams += item.grams;
    starter.deciliters += item.deciliters;
}
assert.deepEqual(starter, {grams: 37200, deciliters: 468});
assert.equal(check({...starter, grams: capacity.grams - gear[0].grams}, capacity, gear[0]), 'Storage');
assert.equal(check({grams: capacity.grams - gear[0].grams, deciliters: 0}, capacity, gear[0]), 'None', 'exact weight fits');
assert.equal(check(starter, capacity, gear[2]), 'Weight', 'a 5kg hammer cannot be added at 37.2kg');
const backpack = goods.at(-1);
assert.deepEqual(backpack, {grams: 0, deciliters: 0});
assert.equal(check({...starter, grams: capacity.grams}, capacity, backpack), 'None', 'a backpack fits at the weight limit');
const backpackCapacity = {...capacity, deciliters: base + extra};
const bulky = {grams: 100, deciliters: 58};
assert.equal(check(starter, capacity, bulky), 'Storage');
assert.equal(check(starter, backpackCapacity, bulky), 'None');
const fullVolume = {grams: 39000, deciliters: base - 1};
assert.equal(check(fullVolume, capacity, stone), 'None', 'last deciliter fits');
assert.equal(check({...fullVolume, deciliters: base}, capacity, stone), 'Storage');

const shop = read('PrototypeEconomy.cpp');
assert.match(shop, /load\.deciliters > CarryLoad::BaseStorage\)[\s\S]*?return;[\s\S]*?m_inventory.SellGood\(item.id\)/);
assert.match(read('TownEquipment.h'), /CarryLoad::Check[\s\S]*?return \{Status::LoadLimit[\s\S]*?nextStats.AddEquipment/);
assert.match(read('PrototypeCrystalCave.cpp'), /CarryLoad::Check[\s\S]*?m_inventory.AddMagicStone\(loot.item\)[\s\S]*?--loot.count/);
assert.match(read('PrototypeShield.cpp'), /Current\(m_inventory, nextStats\).deciliters[\s\S]*?return;[\s\S]*?m_playerStats = std::move\(nextStats\)/);
assert.match(source, /TorchFuelMinutes\(\) > 0[\s\S]*?load.Add\(Good\(TownGoods::Id::MagicTorch\)\)/);
console.log('Carry load boundaries, starter grants and transaction paths passed. C++ and game not executed.');
