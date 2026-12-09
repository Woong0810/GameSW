// Production-header arithmetic translation and integration contracts; no C++/game execution.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const read = p => fs.readFileSync(p, 'utf8');
const h = read('SimpleGame/PlayerSleep.h');
const clamp = (v, lo, hi) => Math.max(lo, Math.min(v, hi));
const close = (a, b) => assert.ok(Math.abs(a-b) < 1e-6, `${a} != ${b}`);
function body(source, signature) {
    const at = source.indexOf(signature); assert.ok(at >= 0, signature);
    const start = source.indexOf('{', at); let end = start+1, depth = 1;
    for (; depth; ++end) {
        if (source[end] === '{') ++depth;
        if (source[end] === '}') --depth;
        assert.ok(end < source.length, signature);
    }
    return source.slice(start+1, end-1);
}
const constants = Object.fromEntries([...h.matchAll(/inline constexpr (?:float|double|size_t|int) (\w+) = ([\d.]+)f?;/g)]
    .map(m => [m[1], Number(m[2])]));
assert.equal(constants.ClockMultiplier, 10);
assert.equal(constants.RaiderCapacity, 8);
assert.equal(constants.PlacementTrials, 32);
function translate(text) {
    return text.replace(/\/\/[^\n]*/g, '').replace(/const float /g, 'const ')
        .replace(/std::isfinite/g, 'Number.isFinite').replace(/std::cos/g, 'Math.cos')
        .replace(/std::sin/g, 'Math.sin').replace(/\(std::max\)/g, 'Math.max').replace(/\(std::clamp\)/g, 'clamp')
        .replace(/static_cast<(?:float|double)>/g,'')
        .replace(/(\d+(?:\.\d*)?)f\b/g, '$1');
}
function fn(signature, args, source = h, extra = {}) {
    const env = {...constants, clamp, ...extra};
    return Function(...Object.keys(env), ...args, translate(body(source, signature))).bind(null, ...Object.values(env));
}
const advance = fn('inline float AdvanceBlend(', ['blend', 'sleeping', 'dt']);
const ease = fn('inline float Ease(', ['blend']);
const rootBody = translate(body(h, 'inline PlayerAnimation::Matrix Root('))
    .replace('return {', 'return [').replace('};', '];');
const root = Function('Ease', 'blend', rootBody).bind(null, ease);
const reuse = fn('inline bool CanReuse(', ['dead','dust']);
const remaining=fn('inline double Remaining(',['slept']),timedOut=fn('inline bool TimedOut(',['slept']);
const moveScale=fn('inline float MovementMultiplier(',['gameMinutes','seconds']);
assert.equal(moveScale(0,.05),0);assert.equal(moveScale(.1,.05),1);assert.equal(moveScale(1,.05),10);
assert.equal(moveScale(.25,.05),2.5);assert.equal(moveScale(999,.05),10);
for(const pair of [[NaN,1],[1,Infinity],[1,0],[-1,.1]])assert.equal(moveScale(...pair),0);
for(const fps of [10,30,60,144])for(const multiplier of [1,10]) {
    let minutes=0,travel=0;
    for(let i=0;i<fps*3;++i){const dt=1/fps,elapsed=2*multiplier*dt;minutes+=elapsed;travel+=3.9*dt*moveScale(elapsed,dt);}
    close(travel,3.9*minutes/2);
}
assert.equal(constants.DurationMinutes,120);
assert.equal(timedOut(119),false);assert.equal(timedOut(120),true);assert.equal(remaining(130),0);
for(const fps of [10,30,60,144])for(const multiplier of [1,10]) {
    let slept=0;
    while(!timedOut(slept))slept+=Math.min(2*multiplier/fps,remaining(slept));
    close(slept,120);
}
for (const dead of [false,true]) for (const dust of [false,true])
    assert.equal(reuse(dead,dust), dead && !dust);
for (const fps of [20,30,60,144]) {
    let blend = 0;
    for(let i=0;i<Math.ceil(constants.LieSeconds*fps);++i) blend=advance(blend,true,1/fps);
    close(blend,1);
    for(let i=0;i<Math.ceil(constants.RiseSeconds*fps);++i) blend=advance(blend,false,1/fps);
    close(blend,0);
    let minutes = 0;
    for(let i=0;i<24*fps;++i) minutes+=2*constants.ClockMultiplier/fps;
    close(minutes,480); // Eight game hours take 24 real seconds; recovery still uses game minutes.
}
for (const dt of [0,-1,NaN,Infinity]) close(advance(.4,true,dt),.4);
close(advance(.3,true,100),1);close(advance(.7,false,100),0);
const transform = (m,p) => [0,1,2].map(r => m[r]*p[0]+m[4+r]*p[1]+m[8+r]*p[2]+m[12+r]);
const distance = (a,b) => Math.hypot(...a.map((v,i)=>v-b[i]));
const identity = [1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1];
root(0).forEach((v,i)=>close(v,identity[i]));
const parts = read('SimpleGame/BoxPlayerModel.h');
const boxes = [...parts.matchAll(/\{([\d.\-f, ]+),\s*\d+\}/g)].map(m=>m[1].split(',').map(v=>Number(v.trim().replace(/f$/,''))))
    .filter(v=>v.length===9);
assert.ok(boxes.length >= 40, 'audit actual player-box bounds');
for(let i=0;i<=100;++i) {
    const blend=i/100,m=root(blend);
    // Columns remain unit length and perpendicular: rotation never stretches limbs/gear.
    for(let c=0;c<3;++c) close(Math.hypot(m[c*4],m[c*4+1],m[c*4+2]),1);
    close(m[4]*m[8]+m[5]*m[9]+m[6]*m[10],0);
    close(distance(transform(m,[.2,.8,.1]),transform(m,[-.1,.3,-.05])),distance([.2,.8,.1],[-.1,.3,-.05]));
    for(const b of boxes) for(const x of [b[0],b[3]]) for(const y of [b[1],b[4]]) for(const z of [b[2],b[5]])
        assert.ok(transform(m,[x,y,z])[1]>=-1e-6,'rest-pose boxes never sink through ground during recline');
}
const sleepingHead = transform(root(1),[0,.95,0]);
const sleepingFeet = transform(root(1),[0,.04,0]);
close(sleepingHead[1],sleepingFeet[1]);
const State = class {constructor(){this.pending=false;this.dueMinutes=0;this.nextPlacementMinute=0;}};
for(const [name,sig,args] of [['begin','void Begin(',['roll','delayRoll']],['cancel','void Cancel(',[]],
    ['ready','bool Ready(',['slept']],['retry','void Retry(',['slept']]]) {
    const code=translate(body(h,sig)).replace(/\b(pending|dueMinutes|nextPlacementMinute)\b/g,'this.$1');
    const compiled=Function('clamp',...args,code);
    State.prototype[name]=function(...values){return compiled.call(this,clamp,...values);};
}
let encounters=0;
for(let roll=0;roll<100;++roll) {
    const a=new State();a.begin(roll,.5);
    if(a.pending)++encounters;
    close(a.dueMinutes,70);
    assert.equal(a.ready(69),false);assert.equal(a.ready(70),roll<80);
}
assert.equal(encounters,80,'exactly 80 of the 100 equally likely rolls schedule an extra ambush');
for(const delay of [0,.3,1]) {
    const a=new State();a.begin(79,delay);const due=a.dueMinutes;
    assert.ok(due>=30&&due<=110&&due<constants.DurationMinutes);
    assert.equal(a.ready(due),true);a.retry(due);
    assert.equal(a.ready(due+9.99),false);assert.equal(a.ready(due+10),true);
    close(a.dueMinutes,due);assert.equal(a.pending,true,'failed placement does not reroll the event');
    a.cancel();assert.equal(a.ready(10000),false);
    a.begin(80,delay);assert.equal(a.ready(10000),false,'20% result stays free of extra spawns');
}
const layout=read('SimpleGame/CrystalCaveLayout.h');
const biomeBody=body(layout,'static Monster BiomeMonster(').replace(/std::hypot/g,'Math.hypot').replace(/std::abs/g,'Math.abs')
    .replace(/static_cast<Monster>/g,'').replace(/Monster::Goblin/g,'0').replace(/Monster::Gnome/g,'1')
    .replace(/Monster::Ghoul/g,'2').replace(/Monster::BladeWolf/g,'3');
const biome=Function('x','z','variation',translate(biomeBody));
for(let i=0;i<4;++i) assert.equal(biome(0,0,i),i);
for(const [x,z,kind] of [[0,-300,0],[-300,0,1],[0,300,2],[300,0,3]])
    for(let i=0;i<4;++i) assert.equal(biome(x,z,i),kind);
const world=read('SimpleGame/PrototypeWorld.cpp'),hit=read('SimpleGame/PrototypePlayerHit.cpp');
const cave=read('SimpleGame/PrototypeCrystalCave.cpp'),scene=read('SimpleGame/PrototypeScene.cpp');
const plan=body(hit,'void PrototypeWorld::BeginPlayerSleep('),spawn=body(hit,'void PrototypeWorld::UpdateSleepAmbush(');
assert.equal((plan.match(/uniform_int_distribution<int>\(0, 99\)/g)||[]).length,1);
assert.ok(!spawn.includes('uniform_int_distribution<int>(0, 99)'), 'placement retries do not reroll chance');
for(const check of ['m_sleepAmbush.Ready(slept)','m_sleepAmbush.Retry(slept)','PlayerSleep::PlacementTrials',
    'PlayerSleep::RaiderCapacity','PlayerSleep::CanReuse','m_caveLayout.Walkable','m_caveLayout.ClearWalk',
    'if (!found) return','monster.groupBegin = slot','monster.groupEnd = slot + 1',
    'AddCaveTrap(slot, raider.sleepTrap)','0x80000000u']) assert.ok(spawn.includes(check),check);
assert.ok(!spawn.includes('m_caveLoot['),'actor reuse never changes independent ground rewards');
assert.ok(!/ReceiveMonsterAttack|FindRoute|m_caveMonsters\.erase|m_caveLoot\.clear/.test(spawn));
assert.ok(body(hit,'void PrototypeWorld::WakePlayer(').includes('m_sleepAmbush.Cancel()'));
const monsterStrike = body(read('SimpleGame/PrototypeShield.cpp'),'void PrototypeWorld::ReceiveMonsterAttack(');
const dealtDamage = body(monsterStrike,'if (damage > 0)');
assert.match(dealtDamage,/m_cavePlayerHp -= damage;[\s\S]*?if \(m_cavePlayerHp > 0 && !m_night.rest && m_inventory.Stamina\(\).Sleeping\(\)\)\s*WakePlayer\(/);
assert.ok(!body(hit,'void PrototypeWorld::UpdatePlayerAilments(').includes('몬스터의 공격을 받고'));
assert.ok(world.includes('m_gameMinutes + NightMinutes(dt)'));
assert.ok(read('SimpleGame/PrototypeNightCompanion.cpp').includes('sleeping ? PlayerSleep::Remaining(m_inventory.Stamina().SleptMinutes()) : 1.e30'));
assert.ok(!body(hit,'bool PrototypeWorld::SleepKey(').includes('WakePlayer('));
assert.ok(!body(world,'void PrototypeWorld::StartPlayerAttack(').includes('WakePlayer('));
assert.ok(world.includes('PlayerSleep::TimedOut(m_inventory.Stamina().SleptMinutes())'));
assert.ok(!world.includes('이동 입력으로 일어났습니다.'));
const npcStrike=body(read('SimpleGame/PrototypeNightCompanion.cpp'),'void PrototypeWorld::HitNightPlayer(');
assert.ok(npcStrike.includes('const bool sleeping=m_inventory.Stamina().Sleeping()'));
const lethal=body(npcStrike,'if (sleeping)');
assert.ok(lethal.includes('m_cavePlayerHp=0')&&lethal.includes('StartPlayerHitResponse(source,before)'));
assert.ok(!lethal.includes('ReceiveMonsterAttack'),'sleep ambush bypasses armor/shields only after a validated NPC strike');
assert.ok(world.includes('UpdateCaveMonsters(dt)'),'AI keeps its real-time update budget');
assert.ok(world.includes('PlayerSleep::MovementMultiplier(m_gameMinutes-gameMinutesBefore,dt)'));
const worldHeader=read('SimpleGame/PrototypeWorld.h');
assert.match(worldHeader,/MovementSpeedScale = 2\.f/);
assert.match(worldHeader,/StudyWalkSpeed = 2\.6f \* MovementSpeedScale/);
assert.match(worldHeader,/StudyRunSpeed = 5\.2f \* MovementSpeedScale/);
assert.match(worldHeader,/StudyNpcSpeed = \(StudyWalkSpeed \+ StudyRunSpeed\) \* \.5f/);
assert.ok(plan.indexOf('SleepThreatAt(m_player)')<plan.indexOf('m_inventory.BeginSleep()'),'unsafe sleep fails before RNG/state changes');
const companion=read('SimpleGame/PrototypeNightCompanion.cpp');
const threat=body(companion,'bool PrototypeWorld::SleepThreatAt(');
assert.ok(threat.includes('CaveInVision(monster,position,playerTarget)')&&threat.includes('CaveCombatSight(monster.position, position)')&&threat.includes('monster.memory>0'));
assert.ok(body(companion,'void PrototypeWorld::UpdateNightSleep(').includes('SleepThreatAt(npc->position)'),'recheck after reaching beds');
assert.ok(cave.includes('speed*dt*MovementSpeedScale*m_caveMovementScale') &&
    cave.includes('monsterStep * MovementSpeedScale * m_caveMovementScale'));
assert.ok(companion.includes('dt*speed*MovementSpeedScale*m_caveMovementScale'),
    'monsters chasing a guard use the same movement and sleep-clock multipliers');
assert.ok(companion.includes('sample<128')&&companion.includes('left,.5f'),'fast NPC movement stays swept and bounded');
assert.ok(world.includes('m_playerSleepBlend > .05f'));
assert.ok(body(world,'void PrototypeWorld::StartPlayerAttack(').includes('if (m_playerSleepBlend > .05f) return'));
assert.ok(cave.includes('monster.sleepRaider && !hiddenFromMonster && m_inventory.Stamina().Sleeping()'));
assert.ok(cave.includes('indices.erase(std::remove(indices.begin(), indices.end(), index), indices.end())'));
assert.ok(cave.includes('m_caveTrapGrid.erase(cell)'));
assert.ok(read('SimpleGame/CrystalCaveLayout.cpp').includes('BiomeMonster(p.x, p.z, spawnId - 1)'));
for(const file of ['SimpleGame/PrototypePlayerModel.cpp','SimpleGame/PrototypeEquipment.cpp'])
    assert.ok(read(file).includes('PlayerSleep::Pose(PlayerHitReaction::Pose('),file);
assert.ok(world.includes('PlayerSleep::Root(m_playerSleepBlend)'),'legacy fallback also reclines');
assert.equal((scene.match(/m_crystalCave \? m_playerSleepBlend : 0/g)||[]).length,3,'body/main/off-hand share blend');
const blackout=scene.indexOf('PlayerSleep::Darkness * PlayerSleep::Ease(m_playerSleepBlend)');
assert.ok(blackout>scene.lastIndexOf('m_renderer.EndScene()',blackout));
assert.ok(blackout<scene.indexOf('DrawPlayerHitHud();'),'HUD stays visible above blackout');
for(const p of ['SimpleGame/SimpleGame.vcxproj','SimpleGame/SimpleGame.vcxproj.filters'])assert.ok(read(p).includes('PlayerSleep.h'));
console.log('Sleep audit passed: actual 80/20 scheduling, retries/cancellation, loot-safe reuse, 10x clock/FPS, rigid pose/ground bounds, shared sockets/fallback, biome/placement/budget/input/blackout contracts. C++/game not executed.');
