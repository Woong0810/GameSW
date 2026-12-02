// Offline arithmetic model and C++ wiring audit. Does NOT compile or run C++/game.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const read = p => fs.readFileSync(path.join(__dirname, '..', p), 'utf8');
const evidence = JSON.parse(read('TOWN_SERVICE_PRICES.json'));
const rules = evidence.satiety;
assert.deepEqual(Object.fromEntries(['Sword','Spear','Axe','Mace'].map(k => [k,evidence.repair.replacementValues[k]])),
    {Sword:300000,Spear:250000,Axe:300000,Mace:250000});
const header = read('SimpleGame/PlayerSurvival.h');
const source = read('SimpleGame/PlayerInventory.cpp');
const world = read('SimpleGame/PrototypeWorld.cpp');
const economy = read('SimpleGame/PrototypeEconomy.cpp');
const close = (a, b) => assert.ok(Math.abs(a-b) < 1e-7, `${a} != ${b}`);
assert.equal(rules.maximum, 100);
assert.equal(rules.mealThreshold, 30);
assert.equal(rules.gameMinutesPerMeal, 1440/3);
assert.equal(rules.lossPerMeal, 70);
assert.ok(header.includes('GameMinutesPerMeal = 1440. / 3.'));
assert.ok(header.includes('LossPerMeal / GameMinutesPerMeal'));
assert.ok(header.includes('Maximum = 100, LowThreshold = 30'));
assert.equal(rules.starvingDamageIntervalGameMinutes, 1);
assert.equal(rules.starvingDamageIntervalStatus, 'user-defined-one-game-minute');
assert.ok(header.includes('DamageInterval = 1, DamageFraction = .01'));
// Evaluate the production interpolation expression, checking endpoints, monotonicity and clamps.
assert.equal(rules.penaltyStatus, 'user-defined-linear-movement-penalty');
assert.equal(rules.hungryMovementScale,.9); assert.equal(rules.starvingMovementScale,.2);
const scales = header.match(/HungryMovementScale = ([\d.]+)f, StarvingMovementScale = ([\d.]+)f/);
assert.ok(scales);
const HungryMovementScale = Number(scales[1]), StarvingMovementScale = Number(scales[2]);
const movementBody = header.match(/float MovementScale\(\) const\s*\{([\s\S]*?)\n    \}/)[1];
assert.ok(movementBody.includes('if (m_satiety > LowThreshold)') && movementBody.includes('return 1.f;'));
assert.ok(movementBody.includes('(std::clamp)(m_satiety / LowThreshold, 0., 1.)'));
const movementReturn = movementBody.match(/return (StarvingMovementScale[^;]+);/)[1];
const interpolate = Function('StarvingMovementScale','HungryMovementScale','fullness',`return ${movementReturn};`);
const movement = s => s > rules.mealThreshold ? 1 : interpolate(StarvingMovementScale,HungryMovementScale,
    Math.min(1,Math.max(0,s/rules.mealThreshold)));
for (const [s,expected] of [[100,1],[31,1],[30,.9],[20,2/3],[15,.55],[10,13/30],[0,.2],[-1,.2]])
    close(movement(s),expected);
for (let s=0;s<30;s+=.01) {
    assert.ok(movement(s) >= .2 && movement(s) <= .9);
    assert.ok(movement(s+.001) >= movement(s));
    close(movement(s+.001)-movement(s),.7*.001/30);
}
close(movement(0)*.5,.1); // poison remains multiplicative; hunger itself never drops below 20% speed
class Survival {
    constructor() { this.satiety = rules.maximum; this.emptyMinutes = 0; this.hp = 100; }
    advance(minutes, active = true, maxHp = 100) {
        if (!active || this.hp <= 0 || maxHp <= 0 || !Number.isFinite(minutes) || minutes <= 0) return;
        const rate = rules.lossPerMeal/rules.gameMinutesPerMeal;
        const fed = Math.min(minutes, this.satiety/rate);
        this.satiety = Math.max(0, this.satiety - minutes*rate);
        if (Math.abs(this.satiety-rules.mealThreshold) < 1e-8) this.satiety = rules.mealThreshold;
        if (this.satiety < 1e-8) this.satiety = 0;
        if (this.satiety > 0) { this.emptyMinutes = 0; return; }
        this.emptyMinutes += minutes-fed;
        const ticks = Math.floor((this.emptyMinutes+1e-8)/rules.starvingDamageIntervalGameMinutes);
        if (ticks < 1) return;
        this.emptyMinutes = Math.max(0, this.emptyMinutes-ticks*rules.starvingDamageIntervalGameMinutes);
        const damage = Math.max(1, Math.ceil(maxHp*rules.starvingDamageFraction));
        this.hp -= Math.min(this.hp, ticks*damage);
    }
    eat(amount) {
        if (amount <= 0 || this.satiety >= rules.maximum) return false;
        this.satiety = Math.min(rules.maximum, this.satiety+amount); this.emptyMinutes = 0; return true;
    }
}
const hunger = new Survival();
assert.equal(hunger.eat(70), false);
hunger.advance(480); close(hunger.satiety, 30); assert.equal(hunger.hp, 100);
hunger.advance(120); close(hunger.satiety, 12.5); // 30 is NOT a lower cap
hunger.advance(12.5*480/70); close(hunger.satiety, 0); assert.equal(hunger.hp, 100);
assert.equal(hunger.eat(70), true); close(hunger.satiety, 70);
assert.equal(hunger.eat(35), true); close(hunger.satiety, 100);
for (const realSecondsPerDay of [600, 720, 1440, 3600]) {
    const simulation = new Survival();
    simulation.advance((realSecondsPerDay/3)*(1440/realSecondsPerDay));
    close(simulation.satiety, 30); // three meals regardless of day length
}
for (const invalid of [-1, 0, NaN, Infinity]) hunger.advance(invalid);
hunger.advance(1440, false); close(hunger.satiety, 100);
const toEmpty = 100*480/70;
hunger.advance(toEmpty+.9); assert.equal(hunger.hp, 100);
hunger.advance(.1); assert.equal(hunger.hp, 99);
hunger.advance(.6); assert.equal(hunger.hp, 99);
hunger.eat(35); close(hunger.satiety, 35);
hunger.advance(35*480/70+.9); assert.equal(hunger.hp, 99); // eating cleared old fractional timer
hunger.advance(.1); assert.equal(hunger.hp, 98);
hunger.advance(1e6); assert.equal(hunger.hp, 0);
hunger.advance(480); assert.equal(hunger.hp, 0);
for (const fps of [10, 30, 60, 144]) {
    const sliced = new Survival(), whole = new Survival();
    const seconds = 350, minutesPerSecond = 2; // empty but still alive, so timing differences cannot hide at HP 0
    whole.advance(seconds*minutesPerSecond);
    for (let i = 0; i < seconds*fps; ++i) sliced.advance(minutesPerSecond/fps);
    close(sliced.satiety, whole.satiety); assert.equal(sliced.hp, whole.hp);
}
assert.deepEqual(evidence.goods.filter(g => g.satiety > 0).map(g => [g.id,g.buyPrice,g.sellPrice,g.satiety]),
    [['RockBread',20,8,35],['Jerky',100,40,70]]);
for (const item of evidence.goods) assert.ok(!(item.healing && item.satiety));
assert.ok(source.includes('item->healing <= 0'));
assert.ok(source.includes('!GoodCount(id) || !m_survival.Eat(item->satiety)'));
assert.ok(source.includes('m_survival = {}'));
assert.ok(economy.includes('m_cavePlayerHp <= 0') && economy.includes('m_inventory.EatGood(id)'));
assert.ok(world.includes('m_inventory.AdvanceSurvival(m_gameMinutes - gameMinutesBefore,'));
assert.match(world, /m_cavePlayerHp, m_playerStats.MaxHp\(\), PreservePlayerResources\(\)\)/);
assert.match(read('SimpleGame/PrototypeWorld.h'), /PreservePlayerResources\(\) const \{ return m_debugInvulnerable \|\| CaveClockAccelerated\(\); \}/);
assert.match(read('SimpleGame/PrototypeEconomy.cpp'), /if \(item->satiety > 0\)\s*\{\s*if \(m_debugInvulnerable\)\s*\{[^}]*return;[^}]*\}[\s\S]*?EatGood\(id\)/);
assert.match(source, /m_torchMinutes = \(std::max\)\(0\.0, m_torchMinutes - gameMinutes\);[\s\S]*?if \(!preserveSatiety\)\s*m_survival\.Advance\(gameMinutes, active, hp, maximumHp\)/);
assert.ok(world.includes('m_crystalCave && !m_observing && ActorActive(m_playerActor)'));
assert.ok(world.indexOf('if (m_crystalCave && m_caveMapOpen)') < world.indexOf('m_inventory.AdvanceSurvival'));
assert.ok(world.includes('m_crystalCave ? m_inventory.Survival().MovementScale() * m_inventory.Ailments().MovementScale() : 1.f'));
for (const file of ['SimpleGame/PrototypeRavigion.cpp','SimpleGame/PrototypeCrystalCave.cpp']) {
    const code = read(file);
    assert.ok(code.includes('const auto inventory = m_inventory') && code.includes('m_inventory = inventory'));
    assert.ok(!code.includes('m_survival = {}')); // Entry refills through the explicit inventory API only.
}
const caveSource = read('SimpleGame/PrototypeCrystalCave.cpp');
const enter = caveSource.slice(caveSource.indexOf('void PrototypeWorld::EnterCrystalCave()'), caveSource.indexOf('void PrototypeWorld::BuildCaveChunk('));
assert.ok(enter.indexOf('m_inventory.RefillSatiety();') > enter.indexOf('ClearCaveGeometry();'));
assert.match(enter, /if \(!m_debugInvulnerable\)\s*m_inventory.RefillSatiety\(\)/);
assert.equal((caveSource.match(/m_inventory\.RefillSatiety\(\)/g)||[]).length, 1);
assert.ok(read('SimpleGame/PlayerInventory.h').includes('void RefillSatiety() { m_survival = {}; }'));
const stats = read('SimpleGame/PlayerStats.h');
assert.ok(stats.includes('std::vector<EquipmentInstance> m_ownedEquipment'));
assert.ok(stats.includes('FindMutableEquipment(EquippedInstance(slot))'));
assert.ok(stats.includes('main->kind != EquipmentKind::Mace && main->kind != EquipmentKind::Hammer'));
const mesh = read('SimpleGame/PrototypeGearModel.h');
const renderer = read('SimpleGame/PrototypeRenderer.h');
const equipment = read('SimpleGame/PrototypeEquipment.cpp');
for (const kind of ['Sword','Spear']) {
    assert.ok(stats.includes(`Test${kind}{`) && renderer.includes(`EquipmentKind::${kind}`));
    assert.ok(mesh.includes(`EquipmentKind::${kind}`) && equipment.includes(`EquipmentKind::${kind}`));
    assert.ok(economy.includes(`case EquipmentKind::${kind}: return TownGoods::${kind}Value`));
}
assert.ok(renderer.includes('std::array<TestEquipmentMesh, CombatModels::Count - CombatModels::MonsterCount>'));
assert.ok(equipment.includes('PrototypeGearModel::ModelIndex(kind)'));
assert.ok(equipment.includes('ShieldDefense::Material::Steel') &&
    equipment.includes('CombatModels::SteelShield - CombatModels::MonsterCount'));
assert.ok(equipment.includes('PrototypeGearModel::Vertices(model)')); // Procedural fallback.
assert.ok(read('SimpleGame/PlayerShieldPose.h').includes('SpearKeys'));
console.log('Survival/weapon audit passed: three-meal clock, inactive/dead guards, partial starvation, FPS model, food and new-weapon wiring. C++/game not executed.');
