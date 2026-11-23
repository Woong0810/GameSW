const assert = require('node:assert/strict');
const fs = require('node:fs');
const read = file => fs.readFileSync('SimpleGame/' + file, 'utf8');

const rules = read('Essence.h');
const value = name => Number(rules.match(new RegExp('\\b' + name + ' = ([.\\d]+)'))[1]);
const expected = {
    Goblin: {Patience: 2, Smell: 2, PoisonResistance: 4, Dexterity: 2, Vision: 3},
    Gnome: {Perception: 2, Flexibility: 4},
    Ghoul: {Strength: 4, Agility: 2, Vitality: 8},
    BladeWolf: {Smell: 8, Agility: 4, Hearing: 2},
};
for (const [name, stats] of Object.entries(expected)) {
    const definition = rules.match(new RegExp('Definition ' + name + '\\{[\\s\\S]*?;'))[0];
    assert.ok(definition.includes('Kind::' + name));
    const modifiers = Array.from(definition.matchAll(/Stat::(\w+), (\d+)/g),
        ([, stat, amount]) => [stat, Number(amount)]);
    assert.deepEqual(Object.fromEntries(modifiers), stats);
}
assert.equal(value('TestDropPercent'), 100);
assert.equal(value('GroundLifetimeSeconds'), 60);
assert.equal(value('RemovalPrice') * (Object.keys(expected).length - 1), 9000);

const essence = read('PrototypeEssence.cpp');
assert.match(essence, /^#include "stdafx\.h"/, 'the project uses the shared precompiled header');
const cave = read('PrototypeCrystalCave.cpp');
const world = read('PrototypeWorld.cpp');
const population = read('PrototypeCavePopulation.cpp');
const economy = read('PrototypeEconomy.cpp');
const activation = essence.slice(essence.indexOf('void PrototypeWorld::UseEssenceSkill'),
    essence.indexOf('void PrototypeWorld::AdvanceEssence'));
assert.match(population, /monster\.respawnMinute>=0\) return;[\s\S]*?DropCaveMagicStone\(monster, collector\);\s*DropCaveEssence\(monster\)/);
assert.match(cave, /if \(key == 't'\)[\s\S]*?InspectCaveEssence\(\);[\s\S]*?UseEssenceSkill\(\)/);
assert.match(essence, /if \(drop->id == m_inspectedEssence && !m_absorbedEssence\)[\s\S]*?SetEssence\(&essence\);\s*m_groundEssences.erase/);
assert.match(essence, /distance > \(inspected \? Essence::PickupRange : best\)/,
    'a closer orb cannot change the target of a pending confirmation');
assert.match(essence, /drop\.expires <= m_essenceTime[\s\S]*?ClearSight/);
assert.match(economy, /m_serviceSelection < 0[\s\S]*?m_serviceSelection = 0;[\s\S]*?return;[\s\S]*?Spend\(Essence::RemovalPrice\)[\s\S]*?SetEssence\(nullptr\)/);
assert.ok(read('PrototypeNpcInteraction.cpp').includes('NpcOccupation::Priest ? TownService::EssenceRemoval'));
assert.match(essence, /Source::Essence, 0\);\s*m_absorbedEssence = essence;\s*ApplyEssenceStats\(\)/);
assert.match(essence, /m_essenceTime \+ Essence::GroundLifetimeSeconds/);
assert.match(essence, /monster\.essencePoison <= 0\)\s*\{\s*monster\.essencePoison = Essence::PoisonDuration;\s*return true/);
assert.match(essence, /monster\.essenceBleedTicks == 0\)[\s\S]*?monster\.essenceBleedTicks = Essence::BleedTicks/);
assert.match(essence, /--monster\.essenceBleedTicks;\s*--monster\.hp;[\s\S]*?FinishCaveMonsterDeath\(monster, true\)/);
assert.match(activation, /stats\.weaponPower = 0;[\s\S]*?DamageCaveMonster\(\*target, damage, contact\);\s*const bool bled = ApplyEssenceBleed\(\*target\)/);
for (const effect of ['마비독 덫 설치', '일체화 발동', '할퀴기 적중', '돌진 발동'])
    assert.ok(activation.includes('[정수·액티브] ' + effect), effect);
assert.match(essence, /if \(ApplyEssencePoison\(monster\)\)\s*m_systemMessages\.Push/);
assert.match(essence, /Essence::RollPercent\(seed\) < Essence::BleedChance && ApplyEssenceBleed\(monster\)\)\s*m_systemMessages\.Push/);
assert.match(cave, /!inView && EssenceStealthActive\(\)[\s\S]*?CaveInVision\(monster, m_player\)\)[\s\S]*?if \(wouldSee\)[\s\S]*?\[정수·패시브\] 위장/);
assert.match(essence, /DrawCaveScentSignals\(\) \? L" · 몬스터\(주황\) \/ 탐험가\(청록\)"/);
assert.ok(value('StealthOpacity') < 1 && value('StealthOpacity') > value('CamouflageOpacity'));
assert.match(essence, /if \(m_essenceCamouflaged\)\s*\{[\s\S]*?constexpr float radius = Essence::CamouflageRadius/);
assert.match(essence, /radius \* std::cos\(latitude\), height = base \+ radius \* std::sin\(latitude\)/);
assert.match(essence, /WispLayer layers\[\][\s\S]*?tint\.a = layer\.opacity[\s\S]*?sparkColor/);
assert.match(read('PrototypeScene.cpp'), /SetDepthWrite\(false\);[\s\S]*?if \(drawTranslucentPlayer\)\s*drawPlayer\(\);\s*m_renderer.SetDepthWrite\(true\)/);
const shape = essence.match(/WispKnot shape\[\] = \{([\s\S]*?)\};/)[1];
const knots = Array.from(shape.matchAll(/\{([.\d]+)f?,\s*[-.\d]+f?,\s*([.\d]+)f?\}/g),
    ([, height, width]) => ({height: Number(height), width: Number(width)}));
assert.equal(knots.length, 8);
const widest = knots.reduce((best, knot) => knot.width > best.width ? knot : best);
assert.ok(widest.height < (knots[0].height + knots.at(-1).height) * .5,
    'the luminous core sits below the upward tail');
assert.equal(knots.at(-1).width, 0);
for (let i = knots.indexOf(widest) + 1; i < knots.length; ++i)
    assert.ok(knots[i].width < knots[i - 1].width && knots[i].height > knots[i - 1].height);
assert.match(read('PrototypePlayerModel.cpp'), /glVertexAttrib1f\(7, tint.a\)/);
assert.match(read('PrototypeEquipment.cpp'), /glVertexAttrib1f\(7, tint.a\)/);
assert.match(read('Shaders/Prototype.vs'), /v_Color\.a \*= a_InstanceOpacity/);
assert.match(population, /EssenceHides\(npc.position\)[\s\S]*?color\.a \*= Essence::CamouflageOpacity/);
assert.equal(value('ScentMapFraction'), .25);
const caveLayout = read('CrystalCaveLayout.h');
const mapSide = (Number(caveLayout.match(/int cells = (\d+)/)[1]) - 1) *
    Number(caveLayout.match(/float cellSize = ([\d.]+)/)[1]);
assert.equal(mapSide * value('ScentMapFraction'), 640);
const scent = essence.slice(essence.indexOf('bool PrototypeWorld::DrawCaveScentSignals()'),
    essence.indexOf('void PrototypeWorld::DrawCaveEssenceHud()'));
assert.match(scent, /-2.f \* m_caveLayout.Origin\(\) \* Essence::ScentMapFraction/);
assert.match(scent, /distanceSquared > rangeSquared/);
assert.match(scent, /for \(const auto &monster : m_caveMonsters\)\s*if \(monster.hp > 0\)\s*sample\(monster.position, monsters\)/);
assert.match(scent, /for \(const auto &npc : m_caveExplorers\)\s*if \(npc.hp > 0\)\s*sample\(npc.position, explorers\)/);
assert.match(scent, /onScreen \? signals.onScreen : signals.atEdge/);
assert.doesNotMatch(cave.slice(cave.indexOf('void PrototypeWorld::DrawCaveMap()')), /ScentMapFraction|DrawCaveScentSignals/);
assert.match(world, /MovePlayer\(dx, dz, !canDash\)/);
assert.match(world, /if \(!slide\)\s*break;/);
assert.match(cave, /if \(playerTarget && EssenceHides\(target\)\)\s*return distance <= Essence::CamouflageRadius/);
assert.match(essence, /m_essenceReadyAt = m_essenceTime \+\s*\(std::min\)\(Essence::CamouflageDuration, m_essenceTime - m_camouflageStarted\)/);
assert.equal((cave.match(/ResetCaveEssence\(\)/g) || []).length, 2, 'reset only at expedition boundaries');
assert.ok(read('SimpleGame.vcxproj').includes('<ClCompile Include="PrototypeEssence.cpp" />'));

// Model the time/distance arithmetic at different frame rates using the production constants.
for (const fps of [20, 60, 144]) {
    const dt = 1 / fps;
    let remaining = value('DashDistance');
    let traveled = 0;
    while (remaining > 0) {
        const step = Math.min(remaining, dt * value('DashSpeed'));
        traveled += step;
        remaining -= step;
    }
    assert.ok(Math.abs(traveled - 2.5) < 1e-8);
    let tick = 1, hp = 100, left = value('BleedTicks');
    for (let frame = 0; frame <= fps * 5; ++frame) {
        tick -= dt;
        if (tick > 0 || left === 0) continue;
        tick += 1;
        --left;
        --hp;
    }
    assert.equal(hp, 96);
}
console.log('Essence catalog, pickup/removal/respawn, ability wiring and timing models passed. No C++/game execution.');
