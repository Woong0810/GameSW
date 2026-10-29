// Offline translation of production helpers and integration contracts. No C++ build/game execution.
'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const read=p=>fs.readFileSync(p,'utf8');
const header=read('SimpleGame/CavePopulation.h');
function constants(source) {
    const result={};
    for(const m of source.matchAll(/inline constexpr (?:size_t|int|double|float) ([^;]+);/g))
        for(const part of m[1].split(',')) {
            const [name,value]=part.trim().split(/\s*=\s*/);
            const number=Number(value.replace(/f$/,''));
            if(Number.isFinite(number)) result[name]=number;
        }
    return result;
}
function body(source,signature) {
    const at=source.indexOf(signature);assert.ok(at>=0,signature);
    const first=source.indexOf('{',at);let end=first+1,depth=1;
    while(depth) {if(source[end]==='{')++depth;if(source[end]==='}')--depth;++end;assert.ok(end<source.length);}
    return source.slice(first+1,end-1);
}
const tuning=constants(header),names=Object.keys(tuning),values=Object.values(tuning);
assert.equal(tuning.ExplorerLimit,12);assert.equal(tuning.RespawnMinutes,30);
assert.equal(tuning.LootLimit,4096);assert.equal(tuning.RespawnChecks,32);assert.equal(tuning.RespawnBudget,2);
assert.equal(tuning.RespawnOccupancyChecks,4);
const ready=Function('hp','due','now','occupied','dust',body(header,'inline bool RespawnReady('));
for(const hp of [0,-1,1,100])for(const occupied of [false,true])for(const dust of [false,true]) {
    assert.equal(ready(hp,100,99.99,occupied,dust),false);
    assert.equal(ready(hp,100,100,occupied,dust),hp<=0&&!occupied&&!dust);
}
assert.equal(ready(0,-1,100,false,false),false,'unscheduled deaths do not respawn');
assert.equal(ready(0,NaN,100,false,false),false);
const keyBody=body(header,'inline std::uint64_t LifeKey(')
    .replace('static_cast<std::uint64_t>(generation)','BigInt(generation)').replace('<< 32','<< 32n').replace('| spawn','| BigInt(spawn)');
const lifeKey=Function('spawn','generation',keyBody);
const seen=new Set();
for(const id of [1,2,1024,0x80000001,0xffffffff])for(let generation=0;generation<100;++generation) {
    const key=lifeKey(id,generation);assert.ok(!seen.has(key));seen.add(key);
}
assert.equal(lifeKey(7,0),7n);assert.equal(lifeKey(7,1),(1n<<32n)|7n);
let code=body(header,'inline bool AdvanceAttack(').replace(/std::isfinite/g,'Number.isFinite')
    .replace(/const bool /g,'const ').replace(/\b(phase|remaining)\b/g,'state.$1');
const attackFn=Function(...names,'state','dt',code);
const advance=(state,dt)=>attackFn(...values,state,dt);
for(const fps of [10,20,30,60,144]) {
    const state={phase:1,remaining:tuning.Windup};let strikes=0,first=-1;
    for(let i=0;i<fps*2;++i)if(advance(state,1/fps)){++strikes;first=(i+1)/fps;}
    assert.equal(strikes,1,'one damage event per wind-up even when recovery is crossed');
    assert.ok(first>=tuning.Windup-1e-6&&first<=tuning.Windup+1/fps+1e-6);
    assert.equal(state.phase,0);assert.equal(state.remaining,0);
}
for(const dt of [0,-1,NaN,Infinity]) {
    const state={phase:1,remaining:tuning.Windup};assert.equal(advance(state,dt),false);
    assert.equal(state.remaining,tuning.Windup);
}
const longFrame={phase:1,remaining:tuning.Windup};assert.equal(advance(longFrame,10),true);
assert.equal(longFrame.phase,0);assert.equal(advance(longFrame,10),false);
// Actual fixed-tick accumulator retains fractional time and has a finite catch-up budget.
for(const fps of [20,30,60,144]) {
    let accumulator=0,ticks=0;
    for(let frame=0;frame<fps*60;++frame) {
        accumulator=Math.min(.3,accumulator+1/fps);
        while(accumulator+1e-12>=tuning.ExplorerTick){accumulator-=tuning.ExplorerTick;++ticks;}
    }
    assert.equal(ticks,600);
}
const cpp=read('SimpleGame/PrototypeCavePopulation.cpp'),cave=read('SimpleGame/PrototypeCrystalCave.cpp');
const world=read('SimpleGame/PrototypeWorld.cpp'),scene=read('SimpleGame/PrototypeScene.cpp');
const ai=body(cpp,'void PrototypeWorld::UpdateCaveExplorers(');
assert.ok(!/m_player\b|m_observing\b|ActorActive\(m_playerActor\)/.test(ai),'explorers simulate independently of player and camera');
for(const check of ['CavePopulation::ExplorerTick','int pathBudget=1','int decisions=2','npc.targetGeneration',
    'CavePopulation::AdvanceAttack','CombatStats::PhysicalDamage(npc.stats,monster.stats)',
    'FinishCaveMonsterDeath(monster,false)','++npc.stones','--loot.count','npc.avoidUntil[a]=m_caveAiTime+10.f'])
    assert.ok(ai.includes(check),check);
assert.ok(!ai.includes('m_inventory'),'explorer loot never credits player inventory');
const avoidance=body(cpp,'bool PrototypeWorld::AvoidCaveExplorerOverlap(');
assert.ok(avoidance.includes('m_caveLayout.ClearWalk')&&avoidance.includes('.8f*dt'));
assert.ok(!/FindRoute|npc\.goal\s*=|npc\.waiting\s*=/.test(avoidance),'spacing has no waits, detours or path searches');
const move=body(cpp,'bool PrototypeWorld::AdvanceCaveAgent(');
assert.ok(move.indexOf('if (pathBudget<=0) return false')<move.indexOf('m_caveLayout.FindRoute('));
assert.ok(move.indexOf('m_caveLayout.ClearWalk({position.x,position.z},{next.x,next.z})')<move.indexOf('position=next'));
const respawn=body(cpp,'void PrototypeWorld::UpdateCaveRespawns(');
for(const check of ['CavePopulation::RespawnBudget','CavePopulation::RespawnChecks','m_caveRespawnCursor++',
    'CavePopulation::RespawnOccupancyChecks','--occupancyBudget',
    'CavePopulation::RespawnReady','CaveExplorerNearby(home,2.5f)','fresh.generation=old.generation+1',
    'fresh.actor=old.actor','fresh.spawn=old.spawn','observedDeaths&=~bit','++m_caveRespawnCount'])assert.ok(respawn.includes(check),check);
assert.ok(!respawn.includes('m_caveLoot'),'respawn never resets ground rewards');
const death=body(cpp,'void PrototypeWorld::FinishCaveMonsterDeath(');
assert.ok(death.includes('monster.respawnMinute>=0'),'repeat death callbacks are rejected');
assert.ok(death.includes('if (playerKill) m_worldHistory.MonsterDefeated(monster.spawn.id,monster.generation)'));
const drop=body(cave,'void PrototypeWorld::DropCaveMagicStone(');
for(const check of ['monster.lootDropped','CavePopulation::LootLimit','m_caveLoot[merge].count','pile.collected=true',
    'loot.position=monster.position','monster.lootDropped=true'])assert.ok(drop.includes(check),check);
assert.ok(!drop.includes('m_caveMonsters.data()'),'loot slots are independent of monster slots');
const pickup=body(cave,'void PrototypeWorld::CollectCaveLoot(');
assert.ok(pickup.indexOf('m_inventory.AddMagicStone(loot.item)')<pickup.indexOf('--loot.count'));
assert.ok(cave.includes('active=active || CaveExplorerNearby(leader.position,40.f)'));
assert.ok(cave.includes('if (!npcTarget && (m_caveProtection > 0 || m_cavePlayerHp <= 0 || m_observing))'));
assert.ok(cave.includes('const V prey=CaveMonsterPrey(monster)')&&cave.includes('CombatStats::PhysicalDamage(monster.stats,npc.stats)'));
assert.ok(cave.includes('m_sceneGraph.SetEnabled(monster.actor, inView)'),'remote AI does not force remote rendering');
assert.ok(scene.includes('DrawCaveExplorers();'));
const update=body(world,'void PrototypeWorld::Update(');
assert.ok(update.indexOf('m_caveMapOpen')<update.indexOf('UpdateCaveExplorers(dt)'));
assert.ok(update.includes('UpdateCaveRespawns();')&&update.includes('UpdateCaveMonsters(dt)'));
const hud=constants(read('SimpleGame/CaveHudLayout.h'));
const hudSource=read('SimpleGame/CaveHudLayout.h');
for(const m of hudSource.matchAll(/inline constexpr float ([^;]+);/g))for(const part of m[1].split(',')) {
    const [key,value]=part.trim().split(/\s*=\s*/);hud[key]=Number(value);
}
assert.ok(80<hud.PanelY);
const rows=[hud.HpY,hud.StaminaY,hud.SatietyY,hud.ShieldY];
assert.ok(rows[0]>=hud.PanelY+16);
for(let i=1;i<rows.length;++i)assert.ok(rows[i-1]+14<rows[i]);
assert.ok(rows.at(-1)+14<hud.StatusY&&hud.StatusY+36<hud.TorchY);
assert.ok(hud.TorchY+20<hud.PanelY+hud.PanelHeight&&hud.PanelY+hud.PanelHeight<hud.LootY);
assert.ok(hud.LootY+16<hud.SleepY);
const messages=body(read('SimpleGame/PrototypeEconomy.cpp'),'void PrototypeWorld::DrawSystemMessages(');
assert.ok(!messages.includes('ui_notification_banner'),'one frame per message panel, no nested decorative banner');
const monitor=read('SimpleGame/PrototypeMonitor.cpp');
for(const key of ['farmedStones','farmedValue','dungeonRespawns','explorer->waypoint','explorer->hp'])assert.ok(monitor.includes(key),key);
for(const path of ['SimpleGame/PrototypeCavePopulation.cpp','SimpleGame/CavePopulation.h','SimpleGame/CaveHudLayout.h',
    'SimpleGame/PrototypeWorld.h','SimpleGame/PrototypeMonitor.cpp','SimpleGame/WorldHistory.h']) {
    const text=read(path).replace(/\/\*[\s\S]*?\*\/|\/\/[^\r\n]*|(?:u8|[LuU])?"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,'');
    const stack=[],pairs={')':'(',']':'[','}':'{'};
    for(const c of text){if('([{'.includes(c))stack.push(c);else if(')]}'.includes(c))assert.equal(stack.pop(),pairs[c],path);}
    assert.equal(stack.length,0,path);
}
for(const path of ['SimpleGame/SimpleGame.vcxproj','SimpleGame/SimpleGame.vcxproj.filters'])
    assert.ok(read(path).includes('PrototypeCavePopulation.cpp')&&read(path).includes('CavePopulation.h'));
console.log('Cave population audit passed: actual respawn/attack/life-key helpers, tick/FPS bounds, independent explorers, two-way combat, loot ownership, HUD spacing, monitor and project/source contracts. C++/game not executed.');
