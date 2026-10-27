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
        .replace(/const double /g,'const ').replace(/std::isfinite/g,'Number.isFinite')
        .replace(/\(std::clamp\)/g,'clamp').replace(/\(std::max\)/g,'Math.max').replace(/\(std::min\)/g,'Math.min')
        .replace(/(\d+(?:\.\d*)?)f\b/g,'$1').replace(/\bm_missing\b/g,'this.missing')
        .replace(/\bm_quietMinutes\b/g,'this.quiet').replace(/\bCurrent\(/g,'this.current(')
        .replace(/\bRecoveryPerMinute\(/g,'recoveryForEndurance(');
}
const names=Object.keys(constants),values=Object.values(constants);
const recoverFn=Function(...names,'clamp','endurance',translated(body('inline double RecoveryPerMinute')));
const recovery=endurance=>recoverFn(...values,clamp,endurance);
function method(signature,args) {
    const fn=Function(...names,'clamp','recoveryForEndurance',...args,translated(body(signature)));
    return function(...p){return fn.call(this,...values,clamp,recovery,...p);};
}
class State { constructor(){this.missing=0;this.quiet=constants.RestDelayMinutes;} }
State.prototype.current=method('double Current(',['maximum']);
State.prototype.ratio=method('double Ratio(',['maximum']);
State.prototype.canMove=method('bool CanMove(',['maximum']);
State.prototype.attack=method('bool TryAttack(',['maximum']);
State.prototype.advance=method('void Advance(',['gameMinutes','active','maximum','endurance','moving','running','attacking']);
assert.equal(constants.MoveThreshold,.1);
const baseRecovery=recovery(10);close(baseRecovery,.05);
close(90/(constants.WalkCostPerMinute-baseRecovery),24*60);
close(90/(constants.RunCostPerMinute-baseRecovery),12*60);
for(const running of [false,true]) {
    const minutes=(running?12:24)*60;
    const once=new State();once.advance(minutes,true,100,10,true,running,false);close(once.current(100),10);
    // Same long expedition under different frame rates, independent of render FPS.
    for(const fps of [10,30,60,144]) {
        const sliced=new State(),seconds=minutes/2,frames=seconds*fps;
        for(let i=0;i<frames;++i) sliced.advance(2/fps,true,100,10,true,running,false);
        close(sliced.current(100),once.current(100));
    }
}
const boundary=new State();boundary.missing=90;
assert.equal(boundary.canMove(100),true,'exactly 10% is not blocked');
boundary.missing=90.0001;assert.equal(boundary.canMove(100),false,'strictly below 10% is blocked');
assert.equal(boundary.attack(100),true,'only movement is blocked at 10%; attacks still pay their actual cost');
const poor=new State();poor.missing=99.9;const poorBefore={...poor};assert.equal(poor.attack(100),false);
assert.deepEqual({...poor},poorBefore,'rejected attack neither spends nor resets rest');
const swing=new State();assert.equal(swing.attack(100),true);close(swing.current(100),99.7);
swing.advance(1.8,true,100,10,false,false,true);close(swing.current(100),99.79);
// Rest crossing the 10-minute boundary must be integrated, not paid at a per-frame multiplier.
const rested=new State();rested.missing=90;rested.quiet=0;
rested.advance(20,true,100,10,false,false,false);close(rested.current(100),15.5);
const restedSliced=new State();restedSliced.missing=90;restedSliced.quiet=0;
for(let i=0;i<1200;++i) restedSliced.advance(20/1200,true,100,10,false,false,false);
close(restedSliced.current(100),rested.current(100));
rested.advance(1e8,true,100,10,false,false,false);assert.equal(rested.current(100),100);
const frozen=new State();frozen.attack(100);const frozenBefore={...frozen};
for(const invalid of [NaN,Infinity,-1,0]) frozen.advance(invalid,true,100,10,true,true,true);
frozen.advance(1000,false,100,10,false,false,false);frozen.advance(1000,true,0,10,false,false,false);
assert.deepEqual({...frozen},frozenBefore,'inactive/dead/city/paused caller does not recover or consume');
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
assert.ok(world.indexOf('if (m_crystalCave && m_caveMapOpen)')<world.indexOf('m_inventory.AdvanceStamina('));
assert.ok(world.includes('m_crystalCave && !m_observing && !m_npcPaused && m_cavePlayerHp > 0 && ActorActive(m_playerActor)'));
assert.ok(world.includes('staminaMoving = distance > 1.e-6f') && world.includes('staminaMoving, fast, previousAttackTime'));
assert.ok(world.includes('m_inventory.Survival().MovementScale() * m_inventory.Ailments().MovementScale()'));
assert.ok(inventory.includes('PlayerStamina::State m_stamina') && read('SimpleGame/PlayerInventory.cpp').includes('m_stamina = {}'));
for(const file of ['PrototypeRavigion.cpp','PrototypeCrystalCave.cpp']) {
    const source=read('SimpleGame/'+file);
    assert.ok(source.includes('const auto inventory = m_inventory') && source.includes('m_inventory = inventory'));
    assert.ok(!source.includes('m_stamina = {}'));
}
for(const file of ['SimpleGame/SimpleGame.vcxproj','SimpleGame/SimpleGame.vcxproj.filters'])
    assert.ok(read(file).includes('PlayerStamina.h'));
console.log('Stamina audit passed: production arithmetic translation, 24h walk/12h run, strict 10% boundary, attack charges, rest splitting/FPS/guards/capacity/snapshots and runtime wiring. C++/game not executed.');
