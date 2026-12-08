// Offline arithmetic models + production wiring audit. NOT a C++ build or a game/UI runtime test.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const root = path.join(__dirname, '..');
const read = p => fs.readFileSync(path.join(root, p), 'utf8');
const goods = read('SimpleGame/TownGoods.h');
const inventory = read('SimpleGame/PlayerInventory.cpp');
const stats = read('SimpleGame/PlayerStats.h');
const economy = read('SimpleGame/PrototypeEconomy.cpp');
const interaction = read('SimpleGame/PrototypeNpcInteraction.cpp');
const input = read('SimpleGame/SimpleGame.cpp');
const ui = read('SimpleGame/PrototypeInventoryHud.cpp');
const prices = JSON.parse(read('TOWN_SERVICE_PRICES.json'));
const catalog = [...goods.matchAll(/\{Id::(\w+), L"([^"]+)", (\d+), (\d+), (\d+), (\d+), ShopKind::\w+, Use::\w+,/g)]
    .map(m => ({ id: m[1], name: m[2], buy: BigInt(m[3]), sell: BigInt(m[4]), healing: +m[5], satiety: +m[6] }));
assert.equal(catalog.length, 11);
assert.equal(prices.goods.length, catalog.length);
for (const [i, item] of catalog.entries()) {
    const evidence = prices.goods[i];
    assert.equal(evidence.id, item.id);
    assert.equal(evidence.name, item.name);
    assert.equal(BigInt(evidence.buyPrice), item.buy);
    assert.equal(BigInt(evidence.sellPrice), item.sell);
    assert.equal(evidence.healing, item.healing);
    assert.equal(evidence.satiety, item.satiety);
    assert.equal(evidence.status, ['RockBread','HighPotion','MagicTorch'].includes(item.id) ? 'translated-text-reference' : 'estimated');
    assert.ok(item.buy > item.sell && item.sell > 0n);
    assert.equal(item.sell * 100n, item.buy * BigInt(prices.resale.percent));
    assert.ok(prices.sources[evidence.reference]);
}
assert.equal(prices.repair.status, 'user-defined');
const repairPercent = +goods.match(/FullRepairPercent = (\d+)/)[1];
assert.equal(repairPercent, 50);
assert.equal(prices.repair.fullRepairPercent, repairPercent);
for (const name of ['StartingAxe', 'TestMace', 'TestHammer', 'TestSword', 'TestSpear']) {
    const definition = stats.match(new RegExp(`${name}\\{([^}]+)\\}`));
    assert.ok(definition && definition[1].includes('ShieldDefense::Material::Steel'), name);
}
assert.ok(read('SimpleGame/PrototypeShield.cpp').includes('nextStats.EquipInstance(slot, remove ? 0 : m_selectedEquipment)'));
assert.ok(!read('SimpleGame/PrototypeShield.cpp').includes('AddEquipment('));
const starter = read('SimpleGame/PrototypeActors.cpp');
assert.ok(starter.includes('MagicStoneItem{9, 20}, MagicStoneItem{8, 100}'));
const drops = read('SimpleGame/PrototypeCrystalCave.cpp');
assert.match(drops, /if \(monster.spawn.grade != 9 && monster.spawn.grade != 8\)\s*return;/);
assert.ok(drops.includes('monster.spawn.grade == 8 ? 98 : 18'));
assert.ok(drops.includes('base + static_cast<StoneAmount>(Hash(static_cast<int>(seed)) % 5u)'));
const stackLimit = +goods.match(/StackLimit = (\d+)/)[1];
assert.equal(stackLimit, prices.limits.stackPerGood);
const maximum = (1n << 63n) - 1n;
const startingStones = BigInt(inventory.match(/void PlayerInventory::ResetPrototype\(\)\s*\{\s*m_stones = (\d+);/)[1]);
assert.equal(startingStones, 100000n);
assert.match(read('SimpleGame/PrototypeActors.cpp'), /\[테스트 지급\] " \+ std::to_wstring\(m_inventory\.Stones\(\)\)/);
class Bag {
    constructor(wallet = startingStones) { this.wallet = wallet; this.counts = catalog.map(() => 0); }
    buy(id) {
        const item = catalog[id];
        if (!item) return 'invalid';
        if (this.counts[id] >= stackLimit) return 'full';
        if (this.wallet < item.buy) return 'funds';
        this.wallet -= item.buy; ++this.counts[id]; return 'ready';
    }
    sell(id) {
        const item = catalog[id];
        if (!item) return 'invalid';
        if (!this.counts[id]) return 'empty';
        if (this.wallet > maximum - item.sell) return 'overflow';
        --this.counts[id]; this.wallet += item.sell; return 'ready';
    }
    use(id, hp, max) {
        const item = catalog[id];
        if (!item || !item.healing || hp <= 0 || max <= 0 || hp >= max || !this.counts[id]) return { ok: false, hp };
        --this.counts[id]; return { ok: true, hp: hp + Math.min(max - hp, item.healing) };
    }
}
const snapshot = bag => JSON.stringify({ wallet: bag.wallet.toString(), counts: bag.counts });
const bag = new Bag();
assert.equal(bag.buy(catalog.findIndex(item => item.id === 'HighPotion')), 'funds');
assert.equal(bag.wallet, startingStones);
assert.equal(bag.sell(0), 'empty');
assert.equal(bag.buy(-1), 'invalid'); assert.equal(bag.buy(catalog.length), 'invalid');
assert.equal(bag.buy(0), 'ready'); assert.equal(bag.wallet, 97000n);
for (const hp of [0, -1, 100, 101]) {
    const before = snapshot(bag);
    assert.deepEqual(bag.use(0, hp, 100), { ok: false, hp });
    assert.equal(snapshot(bag), before);
}
assert.deepEqual(bag.use(0, 90, 100), { ok: true, hp: 100 });
assert.deepEqual(bag.use(0, 90, 100), { ok: false, hp: 90 });
assert.equal(bag.buy(0), 'ready'); assert.equal(bag.sell(0), 'ready');
assert.equal(bag.wallet, 95200n);
const full = new Bag(100000000n);
for (let i = 0; i < stackLimit; ++i) assert.equal(full.buy(0), 'ready');
const capped = snapshot(full);
assert.equal(full.buy(0), 'full'); assert.equal(snapshot(full), capped);
full.wallet = maximum;
const overflowing = snapshot(full);
assert.equal(full.sell(0), 'overflow'); assert.equal(snapshot(full), overflowing);
// No price-dependent loop or wallet-negative path over repeated alternating operations.
const repeated = new Bag(100000000n);
for (let i = 0; i < 5000; ++i) {
    const id = i % 2;
    const before = repeated.wallet;
    assert.equal(repeated.buy(id), 'ready'); assert.equal(repeated.sell(id), 'ready');
    assert.ok(repeated.wallet < before && repeated.wallet >= 0n);
}
function repairPrice(replacement, current, max) {
    if (replacement <= 0 || replacement > 1e9 || !Number.isFinite(current) || !Number.isFinite(max) ||
        max <= 0 || current < 0 || current > max) return null;
    return current === max ? 0 : Math.max(1, Math.ceil(replacement * .01 * repairPercent * ((max - current) / max)));
}
for (const [kind, value] of Object.entries(prices.repair.replacementValues)) {
    assert.ok(goods.includes(`${kind}Value = ${value}`));
    assert.equal(repairPrice(value, 0, 100), value / 2);
    assert.equal(repairPrice(value, 50, 100), value / 4);
    assert.equal(repairPrice(value, 100, 100), 0);
    let previous = Infinity;
    for (let i = 0; i <= 1000; ++i) {
        const price = repairPrice(value, i / 10, 100);
        assert.ok(price <= previous); previous = price;
    }
}
for (const [current, max] of [[-1, 100], [101, 100], [NaN, 100], [0, NaN], [0, 0], [0, Infinity]])
    assert.equal(repairPrice(8000, current, max), null);
// Insufficient repair funds and a stale/repeated full-health quote cannot spend currency.
function repair(wallet, current) {
    const cost = repairPrice(prices.repair.replacementValues.Axe, current, 100);
    if (cost === null || cost === 0 || BigInt(cost) > wallet) return { wallet, current };
    return { wallet: wallet - BigInt(cost), current: 100 };
}
assert.deepEqual(repair(74999n, 50), { wallet: 74999n, current: 50 });
assert.deepEqual(repair(75000n, 50), { wallet: 0n, current: 100 });
assert.deepEqual(repair(75000n, 100), { wallet: 75000n, current: 100 });
assert.deepEqual(repair(150000n, 0), { wallet: 0n, current: 100 });
// Production contract checks; a model alone must not be presented as executing the C++ implementation.
for (const text of ['m_goods = {}', 'TownGoods::Find(id)', 'count >= TownGoods::StackLimit',
    'm_stones < item->buyPrice', 'm_stones -= item->buyPrice', 'm_stones += item->sellPrice',
    'max)() - item->sellPrice', 'hp <= 0', 'hp >= maximumHp', '(std::min)(maximumHp - hp, item->healing)'])
    assert.ok(inventory.includes(text), text);
assert.ok(inventory.indexOf('m_stones < item->buyPrice') < inventory.indexOf('m_stones -= item->buyPrice'));
assert.ok(stats.includes('owned->durability = item->maxDurability'));
for (const text of ['!TownServiceAvailable()', 'CanTalkTo(*npc)', 'NpcOccupation::Merchant',
    'NpcOccupation::Blacksmith', 'auto repaired = m_playerStats;', '!m_inventory.Spend(*quote)',
    'm_playerStats = repaired', 'm_inventory.BuyGood(item.id)', 'm_inventory.SellGood(item.id)',
    '!m_crystalCave', 'TownServiceUi::Confirm()', 'TownServiceUi::Item(i)', 'UseInventoryGood'])
    assert.ok(economy.includes(text), text);
assert.ok(economy.indexOf('!m_inventory.Spend(*quote)') < economy.indexOf('m_playerStats = repaired'));
assert.ok(interaction.includes('TownService::Shop') && interaction.includes('TownService::Repair'));
assert.ok(interaction.includes('m_townService = TownService::None'));
assert.match(input, /if \(world->EconomyKey\(lower\) \|\| world->TransportKey\(lower\)\)\s*return;/);
assert.match(economy, /if \(key\s*==\s*27 && m_dialogueNpc\)\s*\{\s*CloseNpcDialogue\(\);\s*return true;/);
assert.ok(ui.includes('DrawInventoryItem') && ui.includes('m_inventory.GoodCount'));
assert.ok(read('SimpleGame/PrototypeScene.cpp').includes('m_inventoryOpen || m_townService != TownService::None'));
assert.ok(read('SimpleGame/PrototypeWorld.cpp').includes('m_dialogueNpc || m_transportMenu >= 0 || m_inventoryOpen'));
for (const file of ['SimpleGame/PrototypeRavigion.cpp', 'SimpleGame/PrototypeCrystalCave.cpp']) {
    const code = read(file);
    assert.ok(code.includes('const auto inventory = m_inventory') && code.includes('m_inventory = inventory'));
    assert.ok(code.includes('const auto stats = m_playerStats') && code.includes('m_playerStats = stats'));
}
for (const file of ['SimpleGame/SimpleGame.vcxproj', 'SimpleGame/SimpleGame.vcxproj.filters'])
    for (const header of ['TownGoods.h', 'TownHospitality.h', 'TownServiceUi.h', 'PlayerSurvival.h']) assert.ok(read(file).includes(header));
// Icon geometry, paired panels and cursor-specific paging are audited in InventoryUiTests.js.
assert.ok(economy.includes('layout.LocalX(x)') && economy.includes('layout.LocalY(y)'));

const hospitality = read('SimpleGame/TownHospitality.h');
assert.match(hospitality, /MinutesPerDay = 24 \* 60/);
const day = 1440;
const month = day * Number(hospitality.match(/DaysPerMonth = (\d+)/)[1]);
const morning = 60 * Number(hospitality.match(/Morning = (\d+) \* 60/)[1]);
const nights = hospitality.match(/FixedNights\{([^}]+)\}/)[1].split(',').map(Number);
const lodgingPrices = hospitality.match(/nightly = district == 5 \? (\d+) : (\d+)/).slice(1).map(Number);
const opening = now => (Math.floor(now / month) + 1) * month;
const quote = (now, option, price) => {
    if (option === 3) {
        const wake = opening(now);
        return [wake, Math.ceil((wake - now) / day) * price];
    }
    return [(Math.floor(now / day) + nights[option]) * day + morning, nights[option] * price];
};
assert.equal(month, 30 * day);
assert.deepEqual(nights, [1, 3, 7]);
assert.deepEqual(lodgingPrices, [9000, 300]);
for (const clock of [0, 6 * 60 + 50, 23 * 60 + 59]) {
    for (const [i, days] of nights.entries())
        assert.deepEqual(quote(month - day + clock, i, lodgingPrices[1]), [month + (days - 1) * day + 420, days * 300]);
}
assert.deepEqual(quote(7 * day + 420, 3, lodgingPrices[1]), [month, 6900]);
assert.deepEqual(quote(month - 120, 3, lodgingPrices[0]), [month, 9000]);
assert.deepEqual(quote(month - 1, 3, lodgingPrices[1]), [month, 300]);
assert.deepEqual(quote(month, 3, lodgingPrices[1]), [month * 2, 9000]);
const entranceOpen = now => now % month < day;
assert.deepEqual([day - 1, day, month - 120, month - 1, month, month + day].map(entranceOpen),
    [true, false, false, false, true, false]);
assert.match(hospitality, /std::fmod\(now, MinutesPerMonth\) < MinutesPerDay/);
assert.match(hospitality, /wake = NextOpening\(now\);/);
assert.ok(entranceOpen(quote(month - 1, 3, lodgingPrices[1])[0]));
const lodgingPurchase = economy.slice(economy.indexOf('const auto quote = TownHospitality::QuoteLodging(m_serviceSelection'),
    economy.indexOf('const auto &meal = TownHospitality::Meals[m_serviceSelection]'));
assert.match(lodgingPurchase, /if \(!m_inventory\.Spend\(quote.price\)\)\s*\{[^}]+return;\s*\}/);
assert.match(lodgingPurchase, /m_lodgingWakeMinute = quote.wakeMinute;\s*m_lodgingPrice = quote.price;\s*BeginSceneTransition\(SceneTransition::Lodging\);/);
assert.doesNotMatch(lodgingPurchase, /m_gameMinutes\s*=/);
assert.match(read('SimpleGame/PrototypeWorld.cpp'), /m_gameMinutes = m_lodgingWakeMinute;\s*m_systemMessages\.Push/);
assert.match(economy, /m_inventory\.Spend\(meal.price\)[\s\S]*?m_serviceSelection = -1;\s*m_townMealTime = 2.f;/);
assert.match(interaction, /NpcOccupation::Innkeeper \? TownService::Lodging/);
assert.match(interaction, /NpcOccupation::Cook \? TownService::Meals/);
assert.match(read('SimpleGame/PrototypeRavigion.cpp'), /if \(TownHospitality::EntranceOpen\(m_gameMinutes\)\)\s*EnterCrystalCave\(\)/);
console.log('Town service audit passed: buy/sell/caps/overflow/healing/repair arithmetic + modal/persistence/source contracts. C++ and game not executed.');
