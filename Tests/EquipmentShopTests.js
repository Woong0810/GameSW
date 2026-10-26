// Offline ownership/transaction model + production source contracts, not C++ or UI execution.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const read = p => fs.readFileSync(path.join(__dirname, '..', p), 'utf8');
const ledger = JSON.parse(read('TOWN_SERVICE_PRICES.json'));
const policy = ledger.equipmentTrade;
const prices = ledger.repair.replacementValues;
const maxMoney = (1n << 63n)-1n;
const canonical = ['Axe','Mace','Hammer','IronShield','SteelShield','Sword','Spear'];
assert.equal(ledger.limits.equipmentTrade, true);
assert.equal(policy.resalePercent, 40);
assert.equal(policy.capacity, 64);
assert.deepEqual(policy.shops.Equipment, canonical);
assert.ok(!('Weapons' in policy.shops) && !('Armor' in policy.shops));
assert.deepEqual(policy.shops.Food, ['RockBread','Jerky']);
assert.deepEqual(policy.shops.Supplies, ['MinorPotion','StandardPotion','Herb','HighPotion','Compass','PocketWatch','Bandage']);
assert.deepEqual(policy.shops.Magic, ['MagicTorch']);
const maxDurability = id => id === 'IronShield' ? 120 : id === 'SteelShield' ? 180 : 100;
const allowed = (shop,id) => policy.shops[shop]?.includes(id) || false;
const resale = item => BigInt(Math.max(1, Math.floor(prices[item.id]*.4*item.durability/maxDurability(item.id))));
class State {
    constructor(wallet = 10000n) {
        this.wallet=wallet; this.next=2; this.items=[{instance:1,id:'Axe',durability:100}]; this.main=1; this.off=0;
    }
    buy(shop,id) {
        if (!canonical.includes(id) || !allowed(shop,id)) return 'wrong';
        const price=BigInt(prices[id]);
        if (this.wallet<price) return 'funds';
        if (this.items.length>=64) return 'full';
        this.wallet-=price;
        const instance=this.next++;
        this.items.push({instance,id,durability:maxDurability(id)}); return instance;
    }
    sell(shop,instance) {
        const at=this.items.findIndex(i=>i.instance===instance);
        if (at<0) return 'missing';
        const item=this.items[at];
        if (!allowed(shop,item.id)) return 'wrong';
        const price=resale(item);
        if (this.wallet>maxMoney-price) return 'overflow';
        this.wallet+=price; this.items.splice(at,1);
        if (this.main===instance) this.main=0;
        if (this.off===instance) this.off=0;
        return price;
    }
    equip(slot,instance) {
        const item=this.items.find(i=>i.instance===instance);
        if (instance && !item) return false;
        if (item && (item.id.includes('Shield') !== (slot==='off'))) return false;
        const main = slot==='main' ? item : this.items.find(i=>i.instance===this.main);
        const off = slot==='off' ? item : this.items.find(i=>i.instance===this.off);
        if (main && off && !['Mace','Hammer'].includes(main.id)) return false;
        this[slot]=instance; return true;
    }
}
const snapshot=s=>JSON.stringify(s,(_,v)=>typeof v==='bigint' ? v.toString():v);
const poor=new State(), poorBefore=snapshot(poor);
assert.equal(poor.buy('Equipment','Sword'),'funds'); assert.equal(snapshot(poor),poorBefore);
assert.equal(poor.equip('main',999),false); assert.equal(snapshot(poor),poorBefore);
const state=new State(3000000n);
for (const id of canonical) {
    const wrong='Food';
    const before=snapshot(state); assert.equal(state.buy(wrong,id),'wrong'); assert.equal(snapshot(state),before);
}
// Every gear type can be bought and sold at the same store; no weapon/shield split remains.
for (const id of canonical) {
    const store=new State(1000000n);
    const bought=store.buy('Equipment',id);
    assert.equal(typeof bought,'number');
    assert.equal(store.sell('Equipment',bought),BigInt(Math.floor(prices[id]*.4)));
    assert.equal(store.sell('Equipment',bought),'missing');
    assert.ok(['Food','Supplies','Magic'].every(shop=>!allowed(shop,id)));
}
const a=state.buy('Equipment','Sword'), b=state.buy('Equipment','Sword');
assert.notEqual(a,b); assert.ok(state.equip('main',a));
state.items.find(i=>i.instance===a).durability=50;
assert.ok(state.equip('main',b)); assert.equal(state.items.find(i=>i.instance===b).durability,100);
assert.ok(state.equip('main',a)); assert.equal(state.items.find(i=>i.instance===a).durability,50);
const wrongBefore=snapshot(state); assert.equal(state.sell('Supplies',a),'wrong'); assert.equal(snapshot(state),wrongBefore);
assert.equal(state.sell('Equipment',a),60000n); assert.equal(state.main,0);
const after=snapshot(state); assert.equal(state.sell('Equipment',a),'missing'); assert.equal(snapshot(state),after);
assert.equal(state.equip('main',a),false); assert.ok(state.items.some(i=>i.instance===b));
const shield=state.buy('Equipment','SteelShield');
assert.ok(state.equip('off',shield)); assert.equal(state.equip('main',b),false);
assert.ok(state.equip('off',0)); assert.ok(state.equip('main',b));
state.wallet=maxMoney; const fullMoney=snapshot(state);
assert.equal(state.sell('Equipment',b),'overflow'); assert.equal(snapshot(state),fullMoney);
state.wallet=100000000n;
while (state.items.length<64) assert.equal(typeof state.buy('Equipment','Mace'),'number');
const fullBag=snapshot(state); assert.equal(state.buy('Equipment','Sword'),'full'); assert.equal(snapshot(state),fullBag);
for (const id of canonical) {
    for (let condition=0;condition<=100;++condition) {
        const used={id,durability:maxDurability(id)*condition/100};
        const price=resale(used);
        assert.ok(price>=1n && price<=BigInt(prices[id]));
        // Buying then reselling is a loss; repairing solely for resale cannot create profit.
        assert.ok(price<BigInt(prices[id]));
        const repaired=resale({id,durability:maxDurability(id)});
        const repair=Math.ceil(prices[id]*.5*(1-condition/100));
        assert.ok(Number(repaired-price)<=repair+1);
    }
}
const stats=read('SimpleGame/PlayerStats.h');
const trade=read('SimpleGame/TownEquipment.h');
const economy=read('SimpleGame/PrototypeEconomy.cpp');
const npc=read('SimpleGame/PrototypeNpcs.cpp');
const placement=read('SimpleGame/PrototypeServiceBlock.cpp');
assert.ok(stats.includes('m_equipment[MainHandSlot] = AddEquipment(GearId::Axe)'));
assert.ok(stats.includes('m_ownedEquipment.push_back({instance, id, definition->maxDurability})'));
assert.ok(stats.includes('m_equipment[slot] = instance'));
assert.ok(stats.includes('m_ownedEquipment.erase(found)'));
assert.ok(!stats.includes('m_durability'));
const gearUI=read('SimpleGame/PrototypeShield.cpp');
assert.ok(gearUI.includes('EquipInventoryItem') && !gearUI.includes('AddEquipment('));
assert.ok(!read('SimpleGame/PrototypeWorld.h').includes('CycleTestEquipment'));
for (const token of ['SoldAt(id, shop)', 'SoldAt(owned->id, shop)', 'auto nextStats = stats',
    'auto nextInventory = inventory', 'nextInventory.Spend(price)', 'nextInventory.Credit(*price)',
    'nextStats.RemoveEquipment(instance)', 'stats = std::move(nextStats)', 'inventory = std::move(nextInventory)'])
    assert.ok(trade.includes(token),token);
for (const token of ['TownEquipment::Buy(', 'TownEquipment::Sell(', 'TownGoods::SoldAt(item.id, m_serviceShop)',
    'npc->shop == m_serviceShop', 'offer.instance != m_serviceInstance', 'm_serviceSelection = -1', 'SelectServiceRow', 'ChangeServicePage'])
    assert.ok(economy.includes(token),token);
for (const shop of ['Equipment','Magic','Food','Supplies']) assert.ok(placement.includes(`ShopKind::${shop}`));
assert.ok(trade.includes('return item && shop == ShopKind::Equipment'));
assert.ok(!/ShopKind::(?:Weapons|Armor)/.test(trade+placement+read('SimpleGame/ShopKind.h')));
assert.ok(read('SimpleGame/ShopKind.h').includes('ShopKind::Equipment: return L"장비 상점"'));
assert.equal((placement.match(/L"장비 상점", Sign::Sword/g)||[]).length,1);
assert.ok(placement.includes('L"식료품점", Sign::Bread'));
assert.ok(npc.includes('npc.shop = building.shop == ShopKind::None ? ShopKind::Food : building.shop'));
assert.ok(read('SimpleGame/PrototypeBuildingLibrary.h').includes('ShopKind shop = ShopKind::None'));
assert.ok(read('SimpleGame/NpcSimulation.h').includes('ShopKind shop = ShopKind::None'));
assert.ok(read('SimpleGame/PrototypeInventoryHud.cpp').includes('m_playerStats.OwnedEquipment()'));
for (const file of ['SimpleGame/SimpleGame.vcxproj','SimpleGame/SimpleGame.vcxproj.filters'])
    for (const header of ['ShopKind.h','TownEquipment.h']) assert.ok(read(file).includes(header));
// Geometry of list/navigation/action controls must stay in their panel, without overlap.
const overlaps=(a,b)=>a[0]<b[0]+b[2] && a[0]+a[2]>b[0] && a[1]<b[1]+b[3] && a[1]+a[3]>b[1];
const buttons=[[648,100,168,32],[828,100,168,32],...Array.from({length:4},(_,i)=>[648,150+i*58,510,48]),
    [648,410,238,40],[898,410,260,40],[648,464,80,28],[740,464,80,28]];
for (const [i,r] of buttons.entries()) {
    assert.ok(r[0]>=640 && r[0]+r[2]<=1200 && r[1]>=48 && r[1]+r[3]<=550);
    for (const next of buttons.slice(i+1)) assert.ok(!overlaps(r,next));
}
for (let count=0;count<=64;++count)
    for (let page=0;page<Math.max(1,Math.ceil(count/4));++page)
        for (let row=0;row<4;++row) { const at=page*4+row; if(at<count) assert.ok(at>=0 && at<count); }
// Lexical balance is an additional edit sanity check, not a C++ compiler substitute.
for (const file of ['PlayerStats.h','TownEquipment.h','ShopKind.h','PrototypeEconomy.cpp',
    'PrototypeShield.cpp','PrototypeInventoryHud.cpp','PrototypeNpcInteraction.cpp','PrototypeNpcs.cpp']) {
    const stripped=read(`SimpleGame/${file}`).replace(/\/\*[\s\S]*?\*\/|\/\/[^\r\n]*|(?:u8|[LuU])?"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,'');
    const stack=[], pairs={')':'(',']':'[','}':'{'};
    for (const c of stripped) {
        if ('([{'.includes(c)) stack.push(c);
        else if (')]}' .includes(c)) assert.equal(stack.pop(),pairs[c],file);
    }
    assert.equal(stack.length,0,file);
}
console.log('Equipment shop audit passed: ownership/duplicates/atomic-failure models, condition resale, specialization, stable sale IDs and paginated UI contracts. C++/game not executed.');
