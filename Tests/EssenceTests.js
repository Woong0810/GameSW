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
for (const [name, percent] of [['RankNineDropPercent', 1], ['RankEightDropPercent', 2], ['SpecialDropPercent', 3]])
    assert.equal(value(name), percent);
const dropRule = rules.match(/unsigned DropPercent\(Kind kind\)\s*\{([^}]+)\}/)[1]
    .replace('const auto &definition = For(kind);', 'const definition = kind;').replace('Family::Field', '"Field"');
const dropPercent = Function('kind', 'RankNineDropPercent', 'RankEightDropPercent', 'SpecialDropPercent', dropRule);
for (const [grade, family, expectedPercent] of [[9,'Field',1], [8,'Field',2], [9,'Ranged',3],
    [9,'Armed',3], [9,'Large',3], [9,'Mutation',3], [8,'Armed',3]])
    assert.equal(dropPercent({grade, family}, 1, 2, 3), expectedPercent);
assert.equal(value('GroundLifetimeSeconds'), 60);
assert.equal(value('RemovalPrice') * (Object.keys(expected).length - 1), 9000);

const essence = read('PrototypeEssence.cpp');
assert.match(essence, /^#include "stdafx\.h"/, 'the project uses the shared precompiled header');
const cave = read('PrototypeCrystalCave.cpp');
const world = read('PrototypeWorld.cpp');
const population = read('PrototypeCavePopulation.cpp');
const economy = read('PrototypeEconomy.cpp');
assert.match(essence,/void PrototypeWorld::DropCaveEssence[\s\S]*?Essence::MonsterKind\(monster.spawn.monster, monster.visual\);\s*if \(Essence::RollPercent\([^\n]*\) >= Essence::DropPercent\(kind\)\)\s*return;\s*m_groundEssences.push_back/);
const activation = essence.slice(essence.indexOf('void PrototypeWorld::UseEssenceSkill'),
    essence.indexOf('void PrototypeWorld::AdvanceEssence'));
assert.match(read('PlayerStats.h'), /Stat::Soul, Group::Ability, L"영혼력", 1.f, 10.f/);
assert.match(essence, /CurrentSoul\(\) const\s*\{\s*return \(std::max\)\(0.f, static_cast<float>\(m_playerStats.MaxSoul\(\)\) - m_spentSoul\)/);
assert.equal(value('SoulRecoverySeconds'), 15);
assert.match(rules, /int SoulCost\(Kind kind\)[\s\S]*?Kind::Deathfiend \|\| kind == Kind::Megalith\)\s*return 4;\s*return For\(kind\)\.grade == 8 \? 3 : 2;/);
assert.match(activation, /kind == Kind::Gnome && m_essenceCamouflaged[\s\S]*?EndEssenceCamouflage\(\);\s*return;[\s\S]*?m_essenceTime < effect\.readyAt\)\s*return;[\s\S]*?CurrentSoul\(\) < static_cast<float>\(soulCost\)[\s\S]*?return;\s*\}\s*UpdatePlayerAim\(\)/,
    'releasing camouflage and blocked casts exit before spending');
assert.match(activation, /if \(!UseFieldEssenceSkill\(kind, forward, result\)\)\s*return;[\s\S]*?if \(!m_debugInvulnerable\)\s*m_spentSoul \+= static_cast<float>\(soulCost\);/);
assert.equal((essence.match(/m_spentSoul \+=/g) || []).length, 1, 'only active skill activation spends soul');
assert.match(essence, /if \(m_spentSoul > 0.f && !m_debugInvulnerable\)\s*m_spentSoul = \(std::max\)\(0.f, m_spentSoul - dt \/ Essence::SoulRecoverySeconds\)/);
assert.match(cave, /BeginExpedition\(\);[\s\S]*?m_spentSoul = 0;/);
assert.equal((cave.match(/m_spentSoul =/g) || []).length, 1, 'floor transitions do not refill soul');
assert.match(population, /monster\.respawnMinute>=0\) return;[\s\S]*?DropCaveMagicStone\(monster, collector\);\s*DropCaveEssence\(monster\)/);
assert.match(cave, /if \(key == 't'\)[\s\S]*?InspectCaveEssence\(\);[\s\S]*?key == EssenceSlotKeys\[slot\] && \(slot < 3 \? !control : control\)[\s\S]*?UseEssenceSkill\(slot\)/);
assert.match(read('PrototypeWorld.h'), /EssenceSlotKeys\[\] = \{'1', '2', '3', '4'\}/);
assert.match(read('PrototypeWorld.h'), /EssenceSlotLabels\[\] = \{L"1", L"2", L"3", L"Ctrl\+4"\}/);
assert.match(essence, /if \(drop->id == m_inspectedEssence\)[\s\S]*?if \(duplicate \|\| slot == end\)[\s\S]*?return;[\s\S]*?SetEssence\(index, &essence\);\s*m_groundEssences.erase/);
assert.match(essence, /distance > \(inspected \? Essence::PickupRange : best\)/,
    'a closer orb cannot change the target of a pending confirmation');
assert.match(essence, /drop\.expires <= m_essenceTime[\s\S]*?ClearSight/);
assert.match(economy, /const auto slot = static_cast<size_t>\(m_serviceSelection\);\s*if \(slot >= m_absorbedEssences.size\(\) \|\| !m_absorbedEssences\[slot\]\)\s*return;[\s\S]*?Spend\(Essence::RemovalPrice\)[\s\S]*?SetEssence\(slot, nullptr\)/);
assert.ok(read('PrototypeNpcInteraction.cpp').includes('NpcOccupation::Priest ? TownService::EssenceRemoval'));
assert.match(essence, /for \(const auto \*essence : m_absorbedEssences\)[\s\S]*?totals\[static_cast<size_t>\(modifier.stat\)\] \+= static_cast<float>\(modifier.amount\);[\s\S]*?Source::Essence, totals\[i\]\)/);
const change = essence.slice(essence.indexOf('void PrototypeWorld::SetEssence'),
    essence.indexOf('void PrototypeWorld::ResetCaveEssence'));
for (const reset of ['EssenceEffects(old->kind) = {}', 'm_essenceDashRemaining =', 'm_essenceCamouflaged = false',
    'm_essenceTracks = {}', 'm_essenceTrap.reset()', 'm_inactiveCaveFloor->essenceTrap.reset()'])
    assert.ok(change.includes(reset), reset);
assert.match(change, /void PrototypeWorld::DebugRemoveEssence\(\)[\s\S]*?m_absorbedEssences.rbegin\(\)[\s\S]*?if \(last == m_absorbedEssences.rend\(\)\)[\s\S]*?return;[\s\S]*?SetEssence\(.*nullptr\)/);
assert.doesNotMatch(change, /m_groundEssences|ResetCaveEssence(?:Effects)?\(\)|Spend\(|m_spentSoul/);
assert.match(essence, /m_essenceTime \+ Essence::GroundLifetimeSeconds/);
assert.match(essence, /monster\.essencePoison <= 0\)\s*\{\s*monster\.essencePoison = Essence::PoisonDuration;\s*return true/);
assert.match(essence, /monster\.essenceBleedTicks == 0\)[\s\S]*?monster\.essenceBleedTicks = Essence::BleedTicks/);
assert.match(essence, /--monster\.essenceBleedTicks;\s*--monster\.hp;[\s\S]*?FinishCaveMonsterDeath\(monster, true\)/);
assert.match(activation, /stats\.weaponPower = 0;[\s\S]*?DamageCaveMonster\(\*target, damage, contact\);\s*const bool bled = ApplyEssenceBleed\(\*target\)/);
assert.match(activation,/const auto &skill = Essence::For\(kind\);[\s\S]*?skill.active \+ L" · " \+ skill.activeDescription;[\s\S]*?m_systemMessages.Push\(std::move\(message\)/);
assert.equal((activation.match(/\[정수·액티브\]/g)||[]).length,1,'one use message for every successful active skill');
assert.match(essence, /if \(ApplyEssencePoison\(monster\)\)\s*m_systemMessages\.Push/);
assert.match(essence, /Essence::RollPercent\(seed\) < Essence::BleedChance && ApplyEssenceBleed\(monster\)\)\s*m_systemMessages\.Push/);
assert.match(cave, /!inView && !audible && \(archerStealth \|\| camouflagedWhileStill\)[\s\S]*?CaveInVision\(monster, m_player, true, true\) : CaveInVision\(monster, m_player\)[\s\S]*?if \(wouldSee\)[\s\S]*?도둑걸음 · 몬스터의 시각 탐지를 피했습니다[\s\S]*?\[정수·패시브\] 위장/);
assert.match(cave, /const bool watched =\s*!hiddenFromMonster/);
assert.match(essence, /if \(kind == Kind::GoblinArcher && ArcherStealthActive\(\)\)\s*activeState \+= L" · 공격 사거리 밖 은신"/);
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
assert.match(essence, /EssenceEffects\(Kind::Gnome\)\.readyAt = m_essenceTime \+\s*\(std::min\)\(Essence::CamouflageDuration, m_essenceTime - m_camouflageStarted\)/);
assert.match(cave, /ResetCaveEssenceEffects\(true\)/, 'changing floors keeps per-skill cooldowns');
assert.equal((cave.match(/ResetCaveEssence\(\)/g) || []).length, 2, 'reset only at expedition boundaries');
assert.ok(read('SimpleGame.vcxproj').includes('<ClCompile Include="PrototypeEssence.cpp" />'));

// Each second-floor model must use its own named species/grade, including after respawn.
const field = read('PrototypeFieldEssence.cpp');
const fieldActivation = field.slice(field.indexOf('bool PrototypeWorld::UseFieldEssenceSkill'),
    field.indexOf('void PrototypeWorld::', field.indexOf('bool PrototypeWorld::UseFieldEssenceSkill')));
assert.doesNotMatch(fieldActivation, /return;/, 'every field cast reports whether soul should be spent');
assert.match(fieldActivation, /받아치기에는 검이 필요합니다."\);\s*return false;/);
assert.match(fieldActivation, /result = L"대상이 진압에 저항함";\s*return true;/);
assert.match(fieldActivation, /ShowEssenceEffect\(kind,cuePosition,cueRadius,cueShape,cueImpact\);[\s\S]*?return true;\s*\}/);
assert.match(rules, /SandGustRange = 6.f, SandGustPush = 2.f/);
assert.match(field, /case Kind::Sandman:[\s\S]*?inGust\(monster.position\)[\s\S]*?PushCaveSandTarget\(monster.position,m_player,1.25f\)[\s\S]*?npc.hostile && npc.hp > 0 && inGust\(npc.position\)[\s\S]*?EssenceFx::Sand/);
assert.doesNotMatch(field, /wallA|wallB/);
assert.match(field, /effect\.readyAt = m_essenceTime \+ cooldown;\s*ShowEssenceEffect\(kind,cuePosition,cueRadius,cueShape,cueImpact\)/);
assert.match(field, /ShowEssenceEffect\(Kind::GoblinSwordsman,attacker.position,1.6f,EssenceFx::Slash,true\);\s*m_systemMessages.Push\(L"\[정수·액티브\] 받아치기 성공/);
assert.match(essence, /void PrototypeWorld::BuildEssenceCues\(\)[\s\S]*?age >= lifetime[\s\S]*?BuildFieldEssenceEffects\(\);\s*BuildEssenceCues\(\)/);
assert.match(field, /ArcherHiddenFrom\(const CaveMonster &monster\) const\s*\{\s*return ArcherStealthActive\(\) && Distance\(m_player,monster.position\) > CaveAttackProfile\(monster\).range/);
assert.match(cave, /if \(!companion && !monster.essenceDecoyTarget && ArcherHiddenFrom\(monster\)\)[\s\S]*?attackPhase == 1\) monster.attackPhase = 0;/);
assert.doesNotMatch(field, /SandGustSightScale|essenceBlindedUntil/);
assert.match(field, /kind == Kind::Deathfiend\)\s*\{\s*monster.summonPending = true;/);
assert.match(field, /maxSummons = 12;[\s\S]*?spawned < 2[\s\S]*?CrystalCaveLayout::Monster::Ghoul[\s\S]*?ghoul.summonUntil = m_essenceTime \+ 20.f;/);
assert.match(population, /if \(monster.summonedBy\) return;[\s\S]*?DropCaveMagicStone/);
assert.match(population, /if \(old.summonedBy \|\| old.hp>0/);
assert.match(essence, /Asset::player_goblin_essence_trap,\*m_essenceTrap[\s\S]*?Asset::player_goblin_essence_trap_triggered,m_triggeredEssenceTrap/);
assert.doesNotMatch(field.slice(field.indexOf('void PrototypeWorld::ResetCaveEssenceEffects'),
    field.indexOf('bool PrototypeWorld::CavePlayerActionBlocked')), /m_cavePlayerDisabledUntil|m_cavePlayerBreakOnDamage/);
const fieldModels = read('LabyrinthModels.generated.h').match(/enum class Monster : unsigned\s*\{([\s\S]*?)Count/)[1]
    .match(/\b[a-z_]+\b/g);
const mappings = [...rules.matchAll(/case LabyrinthModels::Monster::(\w+): return Kind::(\w+);/g)];
assert.deepEqual(mappings.map(match => match[1]).sort(), fieldModels.sort());
assert.equal(new Set(mappings.map(match => match[2])).size, 17);
const eight = ['SaberTiger', 'Werewolf', 'ChimeraWolf', 'Deathfiend', 'StoneGolem', 'Megalith', 'Sandman'];
for (const [, , kind] of mappings) {
    const definition = rules.match(new RegExp('Definition ' + kind + '\\{[\\s\\S]*?;'))[0];
    assert.match(definition, new RegExp('}, ' + (eight.includes(kind) ? 8 : 9) + ', Family::'));
    assert.match(field, new RegExp('case Kind::' + kind + ':'));
    assert.ok(rules.includes('case Kind::' + kind + ': return ' + kind + ';'));
}
const modifiersFor = kind => Object.fromEntries(
    [...rules.match(new RegExp('Definition ' + kind + '\\{[\\s\\S]*?;'))[0]
        .matchAll(/Stat::(\w+), (-?\d+)/g)].map(([, stat, value]) => [stat, Number(value)]));
assert.deepEqual(modifiersFor('GoblinArcher'), {
    Agility: 2, Flexibility: 4, Vision: 6, Smell: 2, Perception: 2,
    DetectionInterference: 6, Accuracy: 8, PoisonResistance: 4, Obsession: 7
});
for (const [kind, total] of Object.entries({GoblinSwordsman: 30, GiantBladeWolf: 31, CorruptedGnome: 31, KoboldShieldbearer: 29}))
    assert.equal(Object.values(modifiersFor(kind)).filter(x => x > 0).reduce((sum, x) => sum + x, 0), total);
assert.equal(modifiersFor('KoboldShieldbearer').Agility, -2);
assert.equal(modifiersFor('Skeleton').NaturalRecovery, -2);
assert.match(essence, /Essence::MonsterKind\(monster.spawn.monster, monster.visual\)[\s\S]*?m_groundEssences.push_back\(\{monster.position, kind/);
assert.match(cave, /monster.spawn.grade = essence.grade;/);
assert.match(population, /fresh.visual=old.visual;/);
assert.match(cave, /UpdateCaveCombat[\s\S]*?OnCaveMonsterDamaged\(monster\)|OnCaveMonsterDamaged\(monster\)[\s\S]*?UpdateCaveCombat/);
assert.match(field, /monster.essenceBreaksOnDamage = false;\s*monster.essenceDisabledUntil = 0;/);
assert.match(field, /SpendAttackStamina[\s\S]*?AttackCombat\(EquipmentKind::Bow\)[\s\S]*?ApplyEssencePoison\(\*monsterHit\)/);
assert.match(field, /effect.summonExpires = m_essenceTime \+ 20.f;\s*cooldown = 60.f;/);
assert.match(read('PrototypeWorld.h'), /std::array<Summon, 2> ghouls/);
assert.match(cave, /ResetCaveEssenceEffects\(true\);[\s\S]*?swap\(m_caveLayout,destination.layout\)/);
const progression = read('PlayerProgression.h');
const milestones = progression.match(/LevelThresholds\{([^}]+)\}/)[1].split(',').map(Number);
const capacity = xp => 1 + milestones.filter(threshold => xp >= threshold).length;
assert.match(essence, /EssenceCapacity\(\) const\s*\{\s*return PlayerProgression::Level\(m_playerExperience\);/);
assert.deepEqual([0, 5, 6, 29, 30, 149, 150].map(capacity), [1, 1, 2, 2, 3, 3, 4]);
assert.match(essence, /const auto end = m_absorbedEssences.begin\(\) \+ EssenceCapacity\(\);\s*const auto slot = std::find\(m_absorbedEssences.begin\(\), end, nullptr\);/);
assert.match(field, /const float readyAt = keepCooldown \? effect.readyAt : 0.f;\s*effect = \{\};\s*effect.readyAt = readyAt/);
assert.match(field, /for \(const auto \*essence : m_absorbedEssences\)[\s\S]*?UpdateFieldEssence\(essence->kind, dt\)/);
assert.match(world, /m_essenceDashKind == Essence::Kind::Vulkar && HitEssenceCharge/);
assert.match(read('SimpleGame.cpp'), /LabyrinthKey\(lower, \(modifiers & GLFW_MOD_CONTROL\) != 0\)/);
assert.match(read('SimpleGame.cpp'),
    /if \(world->EconomyKey\(lower\) \|\| world->TransportKey\(lower\)\)\s*return;\s*if \(world->LabyrinthKey\(lower, \(modifiers & GLFW_MOD_CONTROL\) != 0\)\)\s*return;/);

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
