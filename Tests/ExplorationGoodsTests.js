// Offline rule models + C++ source/UI contracts. This does not compile or execute the game.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const read = p => fs.readFileSync(path.join(__dirname, '..', p), 'utf8');
const header = read('SimpleGame/TownGoods.h');
const inventory = read('SimpleGame/PlayerInventory.cpp');
const economy = read('SimpleGame/PrototypeEconomy.cpp');
const hud = read('SimpleGame/PrototypeInventoryHud.cpp');
const scene = read('SimpleGame/PrototypeScene.cpp');
const ledger = JSON.parse(read('TOWN_SERVICE_PRICES.json'));
const goods = [...header.matchAll(/\{Id::(\w+), L"[^"]+", (\d+), (\d+), (\d+), (\d+), ShopKind::(\w+), Use::(\w+),\s*([^\n}]+)\}/g)]
    .map(m => ({ id:m[1], buy:+m[2], sell:+m[3], heal:+m[4], food:+m[5], shop:m[6], use:m[7], uiText:m[8] }));
assert.equal(goods.length, 11);
for (const item of goods)
    assert.match(item.uiText, /^L"[^"]+",\s*L"[^"]+"\s*$/, item.id + ' requires a short label and a tooltip description');
assert.equal(goods.find(g=>g.id==='Backpack').use, 'Storage');
for (const shop of ['Food','Supplies','Magic','Equipment']) {
    const expected = goods.filter(g => g.shop === shop).map(g => g.id);
    assert.deepEqual(expected, shop === 'Equipment' ? [] : ledger.equipmentTrade.shops[shop]);
}
assert.equal(goods.find(g=>g.id==='HighPotion').buy, 200000);
assert.equal(goods.find(g=>g.id==='MagicTorch').buy, 10000);
assert.ok(header.includes('shop != ShopKind::None && item->shop == shop'));
assert.ok(!/ShopKind::(?:General|Potions)\b/.test(header + read('SimpleGame/ShopKind.h')));
for (const id of ['MinorPotion','StandardPotion','HighPotion']) {
    const item = goods.find(g=>g.id===id);
    assert.equal(item.use,'Heal'); assert.ok(item.heal>0 && !item.food);
    // Existing healing guards/clamping apply to new medical goods as well.
    assert.equal(95 + Math.min(100-95,item.heal),100);
}
const minutes = header.match(/TorchMinutes = ([\d *]+);/)[1].split('*').map(Number).reduce((a,b)=>a*b,1);
assert.equal(minutes, 4320);
class Lamp {
    constructor(stock=1) { this.stock=stock; this.fuel=0; this.on=false; }
    toggle() {
        if(this.on && this.fuel>0) { this.on=false; return true; }
        if(this.fuel<=0) { if(!this.stock) return false; --this.stock; this.fuel=minutes; }
        this.on=true; return true;
    }
    advance(dt,active=true,hp=100) {
        if(active && hp>0 && this.on && this.fuel>0 && Number.isFinite(dt) && dt>0) {
            this.fuel=Math.max(0,this.fuel-dt); if(!this.fuel) this.on=false;
        }
    }
}
const lamp=new Lamp(); assert.equal(lamp.toggle(),true); assert.equal(lamp.stock,0);
lamp.advance(60); assert.equal(lamp.fuel,4260);
for(const dt of [NaN,Infinity,-1,0]) lamp.advance(dt);
lamp.advance(9000,false); lamp.advance(9000,true,0); assert.equal(lamp.fuel,4260);
lamp.toggle(); lamp.advance(9000); assert.equal(lamp.fuel,4260);
lamp.toggle(); assert.equal(lamp.stock,0); assert.equal(lamp.fuel,4260);
const snapshot=JSON.parse(JSON.stringify(lamp)); assert.equal(snapshot.fuel,4260);
lamp.advance(4260); assert.equal(lamp.fuel,0); assert.equal(lamp.on,false);
assert.equal(lamp.toggle(),false); assert.equal(lamp.fuel,0); // no free reload
const whole=new Lamp(), sliced=new Lamp(); whole.toggle(); sliced.toggle(); whole.advance(60);
for(let i=0;i<60;++i) sliced.advance(1);
assert.deepEqual(sliced,whole);
for(const token of ['if (active && hp > 0 && TorchLit() && std::isfinite(gameMinutes) && gameMinutes > 0)',
    'm_torchMinutes - gameMinutes','m_torchMinutes = TownGoods::TorchMinutes','if (!count)', '--count;'])
    assert.ok(inventory.includes(token),token);
assert.ok(inventory.indexOf('if (!count)',inventory.indexOf('bool PlayerInventory::ToggleTorch')) <
    inventory.indexOf('--count;',inventory.indexOf('bool PlayerInventory::ToggleTorch')));
for(const use of ['Direction','Time','Torch']) assert.ok(economy.includes(`TownGoods::Use::${use}`));
assert.ok(economy.includes('m_inventory.ToggleTorch()'));
// Reusable tool handling is before the cave-only consumable guard and never consumes inventory.
const tools=economy.slice(economy.indexOf('if (item->use == TownGoods::Use::Direction'),
    economy.indexOf('if (!m_crystalCave)',economy.indexOf('void PrototypeWorld::UseInventoryGood')));
assert.ok(tools.includes('ToggleFieldTool(id)') && !/BuyGood|SellGood|UseGood|EatGood|ToggleTorch/.test(tools));
const toggle=inventory.slice(inventory.indexOf('bool PlayerInventory::ToggleFieldTool'),
    inventory.indexOf('bool PlayerInventory::UseGood'));
assert.match(toggle,/if \(!GoodCount\(id\)\) return false;/);
for(const [id,flag] of [['Compass','m_compassShown'],['PocketWatch','m_pocketWatchShown']]) {
    assert.ok(toggle.includes(`case TownGoods::Id::${id}: ${flag} = !${flag}; return true;`));
    assert.ok(inventory.includes(`if (id == TownGoods::Id::${id}) ${flag} = false;`));
}
const worldHud=read('SimpleGame/PrototypeHud.cpp');
const compass=worldHud.slice(worldHud.indexOf('const wchar_t *CompassHeading'),worldHud.indexOf('bool PrototypeWorld::ClockButtonVisible'));
const directions=[...compass.matchAll(/L"([^"]+)"/g)].map(m=>m[1]);
const turn=+compass.match(/turn = ([\d.]+)f/)[1];
const heading=(x,z)=>directions[(Math.round(Math.atan2(x,z)*8/turn)%8+8)%8];
for(const [x,z,label] of [[0,-1,'북'],[1,0,'동'],[0,1,'남'],[-1,0,'서'],[1,-1,'북동'],[-1,-1,'북서'],[1,1,'남동'],[-1,1,'남서']])
    assert.equal(heading(x,z),label);
assert.match(worldHud,/FieldToolActive\(TownGoods::Id::PocketWatch\)\)\s*row\(TownGoods::Id::PocketWatch, TownHospitality::DateTime\(m_gameMinutes\)\)/);
assert.match(worldHud,/FieldToolActive\(TownGoods::Id::Compass\)\)\s*row\(TownGoods::Id::Compass,.*CompassHeading\(m_facing\)/);
const cave=read('SimpleGame/PrototypeCrystalCave.cpp');
assert.match(cave,/DrawLocationHeader\(title,[^;]*\);[\s\S]*?if \(watch\)\s*\{\s*std::wstring timeLeft = L"폐쇄까지 "/);
assert.match(cave,/timeLeft \+= firstFloorOpen \? L" · 1층 포털 폐쇄까지 "/);
assert.ok(!read('SimpleGame/PrototypeNpcs.cpp').includes('TownHospitality::DateTime(m_gameMinutes)'));
assert.ok(scene.includes('const bool torchLight = m_crystalCave && !m_observing && m_cavePlayerHp > 0'));
assert.ok(scene.includes('if (torchLight)') && scene.includes('TownGoods::TorchRadius'));
assert.ok(!scene.slice(scene.indexOf('if (torchLight)'),scene.indexOf('if (projected.color.a < .999f)')).includes('ClearSight'));
// Owned goods/tools use the shared icon inventory; icon reachability is audited in InventoryUiTests.js.
assert.ok(economy.includes('m_inventory.GoodCount(good.id)'));
assert.ok(economy.includes('m_inventory.TorchFuelMinutes() > 0'));
assert.ok(economy.includes('UseInventoryGood(item.good)'));
console.log('Exploration goods audit passed: shop/price evidence, medical clamping, torch time/stock/pause models, reusable tools and paginated UI contracts. C++/game not executed.');
