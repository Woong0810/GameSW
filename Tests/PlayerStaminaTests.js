// Offline translation of production header arithmetic + source contracts. No C++ build/game execution.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const read = p => fs.readFileSync(p,'utf8');
const header = read('SimpleGame/PlayerStamina.h');
const constants = Object.fromEntries([...header.matchAll(/inline constexpr double ([^;]+);/g)]
    .flatMap(m => m[1].split(',').map(p => p.trim().split(/\s*=\s*/))).map(([k,v]) => [k,Number(v)]));
const close = (a,b) => assert.ok(Math.abs(a-b)<1e-7,`${a} != ${b}`);
const clamp = (v,lo,hi) => Math.max(lo,Math.min(v,hi));
function body(signature) {
    const at = header.indexOf(signature); assert.ok(at>=0,signature);
    const start = header.indexOf('{',at); let depth=1,end=start+1;
    for(;depth;++end) {if(header[end]==='{')++depth;if(header[end]==='}')--depth;assert.ok(end<header.length);}
    return header.slice(start+1,end-1);
}
function translated(text) {
    return text.replace(/\/\/[^\n]*/g,'').replace(/static_cast<double>\(maximum\)/g,'maximum')
        .replace(/const (?:double|bool) /g,'const ').replace(/std::isfinite/g,'Number.isFinite')
        .replace(/\(std::clamp\)/g,'clamp').replace(/\(std::max\)/g,'Math.max').replace(/\(std::min\)/g,'Math.min')
        .replace(/(\d+(?:\.\d*)?)f\b/g,'$1').replace(/\bm_missing\b/g,'this.missing')
        .replace(/\bm_sleeping\b/g,'this.sleeping').replace(/\bm_sleptMinutes\b/g,'this.slept')
        .replace(/\bCurrent\(/g,'this.current(').replace(/\bRecoveryPerMinute\(/g,'recoveryForEndurance(')
        .replace(/\bSleepRecoveryPerMinute\(/g,'sleepRecoveryForEndurance(');
}
const names=Object.keys(constants),values=Object.values(constants);
const recoverFn=Function(...names,'clamp','endurance',translated(body('inline double RecoveryPerMinute')));
const recovery=endurance=>recoverFn(...values,clamp,endurance);
const sleepRecoverFn=Function(...names,'clamp','recoveryForEndurance','endurance',translated(body('inline double SleepRecoveryPerMinute')));
const sleepRecovery=endurance=>sleepRecoverFn(...values,clamp,recovery,endurance);
function method(signature,args) {
    const fn=Function(...names,'clamp','recoveryForEndurance','sleepRecoveryForEndurance',...args,translated(body(signature)));
    return function(...p){return fn.call(this,...values,clamp,recovery,sleepRecovery,...p);};
}
class State { constructor(){this.missing=0;this.sleeping=false;this.slept=0;} }
State.prototype.current=method('double Current(',['maximum']);
State.prototype.ratio=method('double Ratio(',['maximum']);
State.prototype.canMove=method('bool CanMove(',['maximum']);
State.prototype.attack=method('bool TryAttack(',['maximum','preserveStamina','costScale=1']);
State.prototype.beginSleep=method('bool BeginSleep(',[]);
State.prototype.wake=method('bool Wake(',[]);
State.prototype.advance=method('void Advance(',['gameMinutes','active','maximum','endurance','moving','running','preserveStamina','freezeStamina']);
State.prototype.preserveCurrent=method('void PreserveCurrent(',['previousMaximum','maximum']);
State.prototype.initialize=method('void Initialize(',['maximum','ratio']);
for(const ratio of [.4,.8,0,1,-1,2,NaN]) {
    const npc=new State();npc.beginSleep();npc.initialize(120,ratio);
    close(npc.current(120),120*(Number.isFinite(ratio)?clamp(ratio,0,1):0));
    assert.equal(npc.sleeping,false);assert.equal(npc.slept,0);
}
assert.equal(constants.MoveThreshold,.1);
const baseRecovery=recovery(10);close(baseRecovery,.05);
close(90/(constants.WalkCostPerMinute-baseRecovery),24*60);
close(90/(constants.RunCostPerMinute-baseRecovery),12*60);
for(const running of [false,true]) {
    const minutes=(running?12:24)*60;
    const once=new State();once.advance(minutes,true,100,10,true,running);close(once.current(100),10);
    // Same long expedition under different frame rates, independent of render FPS.
    for(const fps of [10,30,60,144]) {
        const sliced=new State(),seconds=minutes/2,frames=seconds*fps;
        for(let i=0;i<frames;++i) sliced.advance(2/fps,true,100,10,true,running);
        close(sliced.current(100),once.current(100));
    }
}
const boundary=new State();boundary.missing=90;
assert.equal(boundary.canMove(100),true,'exactly 10% is not blocked');
boundary.missing=90.0001;assert.equal(boundary.canMove(100),false,'strictly below 10% is blocked');
assert.equal(boundary.attack(100),true,'only movement is blocked at 10%; attacks still pay their actual cost');
const poor=new State();poor.missing=99.9;const poorBefore={...poor};assert.equal(poor.attack(100),false);
assert.deepEqual({...poor},poorBefore,'rejected attack does not spend');
const swing=new State();assert.equal(swing.attack(100),true);close(swing.current(100),99.7);
const frenzy=new State();assert.equal(frenzy.attack(100,false,1.25),true);close(frenzy.current(100),99.625);
swing.advance(1.8,true,100,10,false,false);close(swing.current(100),99.79);
assert.ok(!/RestMultiplier|RestDelayMinutes|RestReady|m_quietMinutes/.test(header),'automatic rest is removed');
// Awake idling never switches to a bonus multiplier, even across the old 10-minute boundary.
const idle=new State();idle.missing=90;
idle.advance(20,true,100,10,false,false);close(idle.current(100),11);
idle.advance(60,true,100,10,false,false);close(idle.current(100),14);
const sleeping=new State();sleeping.missing=100;
assert.equal(sleeping.beginSleep(),true);close(sleeping.current(100),0);close(sleeping.slept,0);
assert.equal(sleeping.beginSleep(),false);
assert.equal(sleeping.attack(100),false,'sleeping does not perform attacks');
sleeping.advance(120,true,100,10,false,false);close(sleeping.current(100),25);close(sleeping.slept,120);
const chunkCopy=Object.assign(new State(),sleeping);
for(const invalid of [NaN,Infinity,-1,0]) sleeping.advance(invalid,true,100,10,false,false);
sleeping.advance(400,false,100,10,false,false);assert.deepEqual({...sleeping},{...chunkCopy},'paused sleep earns neither time nor recovery');
for(const fps of [10,60,144]) {
    const sliced=new State();sliced.missing=100;sliced.beginSleep();
    for(let i=0;i<240*fps;++i) sliced.advance(2/fps,true,100,10,false,false);
    close(sliced.current(100),100);close(sliced.slept,480);
}
sleeping.advance(360,true,100,10,false,false);close(sleeping.current(100),100);close(sleeping.slept,480);
chunkCopy.advance(60,true,100,10,false,false);close(chunkCopy.current(100),37.5);
assert.equal(chunkCopy.wake(),true);const atWake=chunkCopy.current(100);
assert.equal(chunkCopy.wake(),false);close(chunkCopy.current(100),atWake,'wake never awards a second lump sum');
chunkCopy.advance(60,true,100,10,false,false);close(chunkCopy.current(100),atWake+3);close(chunkCopy.slept,180);
assert.ok(sleepRecovery(20)>sleepRecovery(10));
const frozen=new State();frozen.attack(100);const frozenBefore={...frozen};
for(const invalid of [NaN,Infinity,-1,0]) frozen.advance(invalid,true,100,10,true,true);
frozen.advance(1000,false,100,10,false,false);frozen.advance(1000,true,0,10,false,false);
assert.deepEqual({...frozen},frozenBefore,'inactive/dead/city/paused caller does not recover or consume');
const accelerated=new State();
accelerated.initialize(100,.5);
accelerated.advance(1440,true,100,10,true,true,true);
assert.equal(accelerated.attack(100,true),true);
close(accelerated.current(100),50);
accelerated.beginSleep();
accelerated.advance(120,true,100,10,false,false,true);
close(accelerated.current(100),75);
close(accelerated.slept,120);
accelerated.wake();
accelerated.advance(60,true,100,10,true,true,false);
close(accelerated.current(100),67.5);
assert.equal(poor.attack(100,true),false,'test speed retains the attack eligibility check');
const invulnerable=new State();
invulnerable.initialize(100,.5);
for (const [moving,running] of [[false,false],[true,false],[true,true]])
    invulnerable.advance(60,true,100,10,moving,running,false,true);
assert.equal(invulnerable.attack(100,true),true);
close(invulnerable.current(100),50);
invulnerable.beginSleep();
invulnerable.advance(120,true,100,10,false,false,false,true);
close(invulnerable.current(100),50);
close(invulnerable.slept,120);
invulnerable.wake();
invulnerable.preserveCurrent(100,150);close(invulnerable.current(150),50);
invulnerable.preserveCurrent(150,40);close(invulnerable.current(40),40);
invulnerable.preserveCurrent(40,100);close(invulnerable.current(100),40);
invulnerable.advance(60,true,100,10,true,true);
close(invulnerable.current(100),32.5);
assert.ok(recovery(20)>recovery(10));assert.ok(recovery(-1)>0);assert.ok(Number.isFinite(recovery(NaN)));
const capacity=new State();capacity.attack(100);close(capacity.current(200),199.7);
const copy=Object.assign(new State(),capacity);close(copy.current(100),capacity.current(100));
const world=read('SimpleGame/PrototypeWorld.cpp'),inventory=read('SimpleGame/PlayerInventory.h');
const start=world.slice(world.indexOf('void PrototypeWorld::StartPlayerAttack'),world.indexOf('void PrototypeWorld::BuildPlayerAttackPath'));
assert.equal((start.match(/SpendAttackStamina\(/g)||[]).length,1);
assert.ok(start.indexOf('PlayerAttackReady(kind)')<start.indexOf('SpendAttackStamina('));
assert.ok(start.indexOf('SpendAttackStamina(')<start.indexOf('m_playerAttackTime = PlayerAttack::Duration'));
assert.ok(start.includes('m_crystalCave && !m_npcPaused'));
assert.ok(world.includes('!m_inventory.Stamina().CanMove(m_playerStats.MaxStamina())'));
assert.ok(world.indexOf('MovePlayer(dx, dz)')<world.indexOf('m_inventory.AdvanceStamina('));
assert.match(world,/if \(\(m_crystalCave && m_caveMapOpen\) \|\| m_cityMapOpen\)\s*\{[^}]*return;\s*\}[\s\S]*?m_inventory.AdvanceStamina\(/);
assert.ok(world.includes('m_crystalCave && !m_observing && !m_npcPaused && m_cavePlayerHp > 0 && ActorActive(m_playerActor)'));
assert.ok(world.includes('staminaMoving = distance > 1.e-6f') && world.includes('staminaMoving, fast, CaveClockAccelerated(), m_debugInvulnerable)'));
assert.ok(start.includes('SpendAttackStamina(m_playerStats.MaxStamina(), PreservePlayerResources(), frenzy && !shieldAttack ? 1.25 : 1.)'));
const fieldEssence=read('SimpleGame/PrototypeFieldEssence.cpp');
assert.match(fieldEssence, /SpendAttackStamina\(m_playerStats.MaxStamina\(\), PreservePlayerResources\(\)\)/);
assert.match(fieldEssence, /OnEssenceKill\(\)\s*\{\s*if \(m_debugInvulnerable \|\|[^\n]+\)\s*return;\s*m_inventory.RecoverStamina/);
assert.match(read('SimpleGame/PrototypeEssence.cpp'), /if \(m_debugInvulnerable\)\s*m_inventory.PreserveCurrentStamina\(previousStaminaMaximum, m_playerStats.MaxStamina\(\)\)/);
assert.ok(world.includes('m_inventory.Survival().MovementScale() * m_inventory.Ailments().MovementScale()'));
assert.ok(inventory.includes('PlayerStamina::State m_stamina') && read('SimpleGame/PlayerInventory.cpp').includes('m_stamina = {}'));
for(const file of ['PrototypeCrystalCave.cpp']) {
    const source=read('SimpleGame/'+file);
    assert.ok(source.includes('const auto inventory = m_inventory') && source.includes('m_inventory = inventory'));
    assert.ok(!source.includes('m_stamina = {}'));
}
for(const file of ['SimpleGame/SimpleGame.vcxproj','SimpleGame/SimpleGame.vcxproj.filters'])
    assert.ok(read(file).includes('PlayerStamina.h'));
// Sleep remains a vulnerable world state; it must not pause or advance the world in a bulk time jump.
const input=read('SimpleGame/SimpleGame.cpp'),hit=read('SimpleGame/PrototypePlayerHit.cpp');
const cave=read('SimpleGame/PrototypeCrystalCave.cpp'),shield=read('SimpleGame/PrototypeShield.cpp');
assert.match(input, /if \(world->SleepKey\(lower\)\)\s*return;[\s\S]*?if \(world->EconomyKey\(lower\) \|\| world->TransportKey\(lower\)\)/);
assert.ok(hit.includes("key != 'b'") && hit.includes('return true; // Sleeping players cannot wake'));
assert.ok(hit.includes('void PrototypeWorld::BeginPlayerSleep()') && hit.includes('void PrototypeWorld::WakePlayer('));
const monsterHit=hit.slice(hit.indexOf('void PrototypeWorld::StartPlayerHitResponse'),hit.indexOf('void PrototypeWorld::UpdatePlayerHitResponse'));
assert.ok(monsterHit.includes('WakePlayer(') && monsterHit.includes('m_cavePlayerHp <= 0'));
assert.ok(shield.includes('const bool guarded = !m_inventory.Stamina().Sleeping()'));
assert.ok(cave.includes('!m_inventory.Stamina().Sleeping() && visible && playerFacingDot'));
assert.ok(cave.includes('monster.state = (m_inventory.Stamina().Sleeping() || monster.state == State::Chase'));
const returnTrip=cave.slice(cave.indexOf('void PrototypeWorld::ReturnFromCrystalCave'),cave.indexOf('bool PrototypeWorld::LabyrinthKey'));
assert.ok(returnTrip.indexOf('WakePlayer(')<returnTrip.indexOf('const auto inventory = m_inventory'));
const endUpdate=world.slice(world.indexOf('UpdateBuildingFade(dt);'),world.indexOf('void PrototypeWorld::Zoom('));
assert.ok(endUpdate.includes('UpdateCaveMonsters(dt);') && !endUpdate.includes('Sleeping()'));
assert.ok(world.includes('m_gameMinutes + NightMinutes(dt)') && world.includes('WakePlayer(L"굶주림'));
assert.ok(!start.includes('WakePlayer(')&&start.indexOf('m_inventory.Stamina().Sleeping()')<start.indexOf('SpendAttackStamina('),
    'sleeping attack input neither wakes nor spends stamina');
console.log('Stamina/sleep audit passed: production arithmetic translation, 24h walk/12h run, strict 10%, proportional sleep/FPS/pause/copy/wake, no idle bonus, vulnerable monster/shield/input/transition contracts. C++/game not executed.');
