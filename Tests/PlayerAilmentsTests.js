// Offline calculations and production wiring checks; no C++ compilation/game execution.
'use strict';
const assert=require('node:assert/strict'), fs=require('node:fs'), path=require('node:path');
const read=p=>fs.readFileSync(path.join(__dirname,'..',p),'utf8');
const rules=JSON.parse(read('TOWN_SERVICE_PRICES.json')).combatAilments;
const source=read('SimpleGame/PlayerAilments.h');
const inventory=read('SimpleGame/PlayerInventory.cpp');
const hit=read('SimpleGame/PrototypePlayerHit.cpp');
const cave=read('SimpleGame/PrototypeCrystalCave.cpp');
const scene=read('SimpleGame/PrototypeScene.cpp');
const world=read('SimpleGame/PrototypeWorld.cpp');
const economy=read('SimpleGame/PrototypeEconomy.cpp');
const chance=(kind,physical=1,poison=0)=>Math.min(.95,Math.max(.05,.5-(kind==='bleed'?.015*(physical-1):.02*poison)));
assert.equal(rules.baseChance,.5); assert.equal(rules.attackerDexterityModifier,false);
assert.equal(rules.poisonMovementScale,.5); assert.equal(rules.poisonAttackScale,.5);
assert.ok(source.includes('PoisonMovementScale = .5f, PoisonAttackScale = .5f'));
assert.equal(rules.shieldBlocksTraps,false);
assert.equal(chance('bleed'),.5); assert.equal(chance('poison'),.5);
for(const kind of ['bleed','poison']) {
    let successes=0;
    for(let i=0;i<10000;++i) successes+=i/10000<chance(kind);
    assert.equal(successes,5000);
}
for(let resistance=1;resistance<150;++resistance) {
    assert.ok(chance('bleed',resistance+1)<=chance('bleed',resistance));
    assert.ok(chance('poison',1,resistance+1)<=chance('poison',1,resistance));
}
assert.equal(chance('bleed',999),.05); assert.equal(chance('poison',1,999),.05);
assert.equal(chance('bleed',-999),.95);
assert.ok(!/dexterity/i.test(source));
assert.ok(source.includes('BaseChance = .5f') && source.includes('.015f * (resistance.physical - 1.f)'));
assert.ok(source.includes('.02f * resistance.poison') && source.includes('resistance.recovery : resistance.poison'));
class Ailments {
    constructor() { this.bleeding=0; this.poison=0; this.tick=0; this.hp=100; this.herbs=1; this.bandages=1; }
    inflict(kind,roll) { if(roll>=.5) return false; this[kind]=Math.max(this[kind],kind==='bleeding'?20:8); return true; }
    advance(dt,active=true) {
        if(!active || this.hp<=0 || !Number.isFinite(dt) || dt<=0) return;
        const elapsed=Math.min(dt,this.bleeding);
        if(elapsed>0) { this.tick+=elapsed; const count=Math.floor((this.tick+1e-9)/2); this.tick=Math.max(0,this.tick-count*2); this.hp=Math.max(0,this.hp-count); }
        this.bleeding=Math.max(0,this.bleeding-dt); this.poison=Math.max(0,this.poison-dt);
        if(!this.bleeding) this.tick=0;
    }
    cure(kind) {
        const item=kind==='bleeding'?'bandages':'herbs';
        if(this[kind]<=0 || !this[item]) return false;
        --this[item]; this[kind]=0; if(kind==='bleeding') this.tick=0; return true;
    }
}
for(const [a,b,expected] of [[.2,.2,[true,true]],[.2,.7,[true,false]],[.7,.2,[false,true]],[.7,.7,[false,false]]]) {
    const s=new Ailments(); assert.deepEqual([s.inflict('bleeding',a),s.inflict('poison',b)],expected);
}
const full=new Ailments(); full.inflict('bleeding',0); full.inflict('poison',0); full.advance(20);
assert.equal(full.hp,90); assert.equal(full.bleeding,0); assert.equal(full.poison,0);
for(const fps of [20,30,60,120]) {
    const s=new Ailments(); s.inflict('bleeding',0); s.inflict('poison',0);
    for(let i=0;i<fps*20;++i) s.advance(1/fps);
    assert.equal(s.hp,full.hp,`bleeding damage at ${fps} FPS`);
}
const paused=new Ailments(); paused.inflict('bleeding',0);
for(const dt of [0,-10,NaN,Infinity]) paused.advance(dt);
paused.advance(20,false); assert.equal(paused.bleeding,20); assert.equal(paused.hp,100);
const pair=new Ailments(); pair.inflict('bleeding',0); pair.inflict('poison',0); pair.advance(1);
pair.inflict('bleeding',0); assert.equal(pair.tick,1); pair.advance(1); assert.equal(pair.hp,99);
assert.ok(pair.cure('poison')); assert.ok(pair.bleeding>0); assert.equal(pair.hp,99);
assert.ok(pair.cure('bleeding')); assert.equal(pair.hp,99); assert.equal(pair.tick,0);
assert.equal(pair.cure('poison'),false); assert.equal(pair.cure('bleeding'),false);
const cureBody=inventory.slice(inventory.indexOf('bool PlayerInventory::CureGood'),inventory.indexOf('void PlayerInventory::AdvanceSurvival'));
assert.ok(cureBody.includes('!GoodCount(id)') && cureBody.includes('if (!m_ailments.Cure(kind)) return false;'));
assert.ok(!/\bhp\b|UseGood|EatGood/.test(cureBody));
assert.ok(economy.includes('m_inventory.CureGood(id)'));
assert.ok(hit.includes('if (kind == Kind::ParalyticPoison && type != CrystalCaveLayout::Monster::Goblin) continue;'));
assert.ok(world.includes('m_inventory.Ailments().AttackScale()') && world.includes('m_inventory.Ailments().MovementScale()'));
assert.ok(world.includes('previousAttackTime > 0 ? attackMotionDt : dt'));
// Swept contact detects a crossed trap even when both endpoints lie outside its radius.
function contact(a,b,p) {
    const dx=b.x-a.x,dz=b.z-a.z,l=dx*dx+dz*dz;
    const t=l>1e-6?Math.max(0,Math.min(1,((p.x-a.x)*dx+(p.z-a.z)*dz)/l)):0;
    return (a.x+dx*t-p.x)**2+(a.z+dz*t-p.z)**2<=.65**2;
}
assert.ok(contact({x:-3,z:0},{x:3,z:0},{x:0,z:0}));
assert.ok(contact({x:0,z:0},{x:0,z:0},{x:0,z:.6}));
assert.ok(!contact({x:-3,z:1},{x:3,z:1},{x:0,z:0}));
for(const p of [{x:-16,z:0},{x:16,z:-16},{x:-.01,z:-.01},{x:0,z:0}]) {
    const a={x:p.x-5,z:p.z},b={x:p.x+5,z:p.z};
    const gridX=Math.floor(p.x/16),gridZ=Math.floor(p.z/16);
    assert.ok(gridX>=Math.floor((a.x-.65)/16) && gridX<=Math.floor((b.x+.65)/16));
    assert.ok(gridZ>=Math.floor((a.z-.65)/16) && gridZ<=Math.floor((b.z+.65)/16));
    assert.ok(contact(a,b,p));
}
const trapBody=cave.slice(cave.indexOf('void PrototypeWorld::UpdateCaveTraps'),cave.indexOf('void PrototypeWorld::BuildCaveTraps'));
assert.ok(trapBody.includes('m_caveTrapGrid.find') && trapBody.includes('trap.triggered = true;'));
assert.ok(trapBody.includes('ApplyPlayerAilments(owner)'));
assert.ok(!/ShieldDefense|ReceiveMonsterAttack|m_caveInvulnerability|\.Wear\(/.test(trapBody));
assert.match(trapBody, /trap.triggered = true;\s*if \(trap.fieldCell\) m_fieldTriggeredTraps.insert\(\*trap.fieldCell\);\s*if \(m_debugInvulnerable\) continue;/);
assert.match(read('SimpleGame/PrototypeShield.cpp'), /ReceiveMonsterAttack\([^)]*\)\s*\{\s*if \(m_debugInvulnerable\) return;/);
assert.match(read('SimpleGame/PrototypeNightCompanion.cpp'), /HitNightPlayer\([^)]*\)\s*\{\s*if \(m_debugInvulnerable \|\|/);
assert.match(read('SimpleGame/PrototypeFieldEssence.cpp'), /ResolveCaveMonsterAbility\([^)]*\)\s*\{[\s\S]*?if \(!target && m_debugInvulnerable\) return;\s*if \(kind == Kind::Sandman\)/);
assert.match(read('SimpleGame/PrototypePlayerHit.cpp'),
    /int simulatedHp = m_cavePlayerHp;\s*m_inventory.AdvanceAilments\([\s\S]*?m_debugInvulnerable \? simulatedHp : m_cavePlayerHp/);
assert.ok(cave.includes('RegisterCaveTrap({owner,position},reuse)') && cave.includes('CreateCaveTraps();'));
assert.match(cave,/fieldCellSize = 64.f;[\s\S]*?Region::GoblinForest &&\s*seed%4u != 0 && clearSite\(trap,32.f\)[\s\S]*?m_fieldTriggeredTraps.count\(key\)!=0/);
assert.match(cave, /CreateCaveTraps\(\)[\s\S]*?Settings\(\).secondFloor\) return;[\s\S]*?owner == monster.groupBegin/);
assert.match(cave, /AddCaveTrap\(size_t owner, size_t reuse\)[\s\S]*?m_caveTrapGrid.find[\s\S]*?dx \* dx \+ dz \* dz < spacing \* spacing[\s\S]*?return reuse;/);
assert.match(read('SimpleGame/PrototypeCavePopulation.cpp'), /if \(old.sleepTrap < m_caveTraps.size\(\)\)[\s\S]*?AddCaveTrap\(index, old.sleepTrap\)/);
assert.match(trapBody,/trap.owner < m_caveMonsters.size\(\) \? m_caveMonsters\[trap.owner\] : forestTrap/);
const trapStart=cave.match(/if \(!m_observing && m_cavePlayerHp > 0\)\s*UpdateCaveTraps\(([^,]+), m_player\)/)[1];
const trapOrigin=Function('m_caveHasPlayerSample','moved','m_caveLastPlayer','m_player',
    'return '+trapStart.replace('12.f','12'));
const previous={x:2,z:3}, landing={x:20,z:3};
assert.equal(trapOrigin(true,6,previous,landing),previous,'normal movement checks the full traveled segment');
assert.equal(trapOrigin(true,18,previous,landing),landing,'teleport immediately checks the landing cell');
assert.equal(trapOrigin(false,0,previous,landing),landing,'portal entry checks the landing cell without a previous sample');
for (const file of ['PrototypeWorld.h','PrototypeCrystalCave.cpp','PrototypeExplorerCombat.cpp','PrototypeNightCompanion.cpp','PrototypePlayerHit.cpp'])
    assert.doesNotMatch(read('SimpleGame/'+file),/m_caveProtection/);
// The torch lifts black with bounded luminance and interpolates light in the triangle batch.
const torchRadius=+read('SimpleGame/TownGoods.h').match(/TorchRadius = ([\d.]+)f/)[1];
const gain=+scene.match(/lift\(projected\.color\.r, (\.[\d]+)f \* gain\)/)[1];
const illuminate=d=>gain*Math.max(0,1-d*d/(torchRadius*torchRadius))**2;
assert.equal(torchRadius,12); assert.ok(illuminate(0)>=.35 && illuminate(0)<.55);
assert.ok(illuminate(6)>.15 && illuminate(6)<illuminate(0));
assert.equal(illuminate(torchRadius),0); assert.equal(illuminate(20),0);
assert.ok(scene.includes('face.litColors[0], face.litColors[1], face.litColors[2]'));
assert.ok(scene.includes('channel + gain * (std::max)(0.f, 1.f - channel)'));
for(const code of [scene,world,cave]) assert.ok(code.includes('TorchIllumination('));
assert.ok(hit.includes('UiAssets::Asset::ui_bar_fill_satiety,36,CaveHud::SatietyY+offset,width,14,satiety/100.f'));
assert.ok(hit.includes('DrawUiStatusIcons(HudStatusX,HudStatusY+offset,HudStatusSize)'));
for(const file of ['SimpleGame/SimpleGame.vcxproj','SimpleGame/SimpleGame.vcxproj.filters']) assert.ok(read(file).includes('PlayerAilments.h'));
for(const name of ['PlayerAilments.h','PlayerInventory.h','PlayerInventory.cpp','PrototypeWorld.h',
    'PrototypePlayerHit.cpp','PrototypeCrystalCave.cpp','PrototypeWorld.cpp','PrototypeScene.cpp','PrototypeEconomy.cpp']) {
    const code=read(`SimpleGame/${name}`).replace(/\/\*[\s\S]*?\*\/|\/\/[^\r\n]*|(?:u8|[LuU])?"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,'');
    const stack=[], match={')':'(',']':'[','}':'{'};
    for(const c of code) {
        if('([{'.includes(c)) stack.push(c);
        else if(')]}'.includes(c)) assert.equal(stack.pop(),match[c],name);
    }
    assert.equal(stack.length,0,name);
}
const drawTraps=cave.slice(cave.indexOf('void PrototypeWorld::BuildCaveTraps'),cave.indexOf('void PrototypeWorld::BuildCaveLoot'));
assert.ok(drawTraps.includes('m_capturingPlayer = true') && drawTraps.includes('m_capturingPlayer = previousCapture'));
console.log('Player ailments audit passed: 50% baseline/resistance bounds, independent rolls, FPS/tick/cure models, shield-free swept traps, additive black-terrain light and source contracts. C++/game not executed.');
