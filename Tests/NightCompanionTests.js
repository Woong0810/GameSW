// Production arithmetic translated to JS and bounded integration contracts; no native C++ execution.
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs');
const read=p=>fs.readFileSync(p,'utf8');
function body(src,sig) {
 const at=src.indexOf(sig);assert.ok(at>=0,sig);const start=src.indexOf('{',at);let i=start+1,depth=1;
 while(depth){if(src[i]==='{')++depth;if(src[i]==='}')--depth;++i;assert.ok(i<=src.length,sig);}
 return src.slice(start+1,i-1);
}
const h=read('SimpleGame/NightCompanion.h'),cpp=read('SimpleGame/PrototypeNightCompanion.cpp');
const clamp=(v,a,b)=>Math.max(a,Math.min(v,b));
function fn(sig,args) {
 const b=body(h,sig).replace(/std::isfinite/g,'Number.isFinite').replace(/\(std::clamp\)/g,'clamp')
 .replace(/\(std::min\)/g,'Math.min').replace(/\(std::max\)/g,'Math.max').replace(/(\d+(?:\.\d*)?)f\b/g,'$1');
 return Function('clamp',...args,b).bind(null,clamp);
}
const accept=fn('inline float Acceptance(',['affection','trust','personality','stamina','malicious']);
const allowed=fn('inline bool Accepted(',['affection','trust','score']);
const betray=fn('inline float Betrayal(',['affection','trust','opportunity']);
const clock=fn('inline double ClockStep(',['dt','multiplier','boundary']);
assert.equal(accept(0,40,8,.8,false),53);
assert.equal(accept(0,40,-10,.35,false),45);
assert.equal(accept(0,40,0,.4,false),55);
assert.equal(accept(0,40,0,.400001,false),50);
assert.equal(accept(0,40,0,.700001,false),45);
assert.equal(accept(0,40,0,.8,true),55);
assert.equal(allowed(-40,100,100),false);assert.equal(allowed(100,10,100),false);
assert.equal(allowed(-39,11,50),true);assert.equal(allowed(0,40,49.999),false);
assert.equal(betray(0,40,0),20);assert.equal(betray(0,40,25),45);
assert.equal(betray(100,100,0),0);assert.equal(betray(-100,0,25),60);
for(let a=-100;a<=100;++a)for(let t=0;t<=100;t+=5){
 assert.ok(betray(a,t,0)>=0&&betray(a,t,0)<=60);
 if(a<100)assert.ok(betray(a+1,t,0)<=betray(a,t,0));
}
for(const dt of [0,-1,NaN,Infinity])assert.equal(clock(dt,10,120),0);
assert.equal(clock(.1,10,1),1);assert.equal(clock(.1,10,-1),0);
assert.equal(clock(100,10,120),120,'long frame stops at shift boundary');
const creditBody=body(h,'bool RecordSleep(').replace(/\b(slept|expired|playerTurns|npcTurns|guildRest)\b/g,'state.$1')
 .replace('const unsigned turns','const turns')
 .replace(/std::isfinite/g,'Number.isFinite').replace(/\(std::min\)/g,'Math.min').replace(/1u/g,'1');
const credit=Function('state','minutes','player','Shift','SleepTurns',creditBody);
for(const guildRest of [false,true])for(const firstPlayer of [true,false])for(const fps of [10,30,60,144]) {
 const state={slept:0,expired:false,playerTurns:0,npcTurns:0,guildRest};let sleeper=firstPlayer,total=0,interruptions=0;
 while(!state.expired) {
  const delta=clock(1/fps,10,120-state.slept);total+=delta;
  if(credit(state,delta,sleeper,120,2))sleeper=!sleeper;
  if(state.slept>40&&interruptions<3){
   const before={...state};
   // Threat/recovery frames credit no sleep; the same sleeper resumes the partial turn.
   for(let i=0;i<fps*5;++i)assert.deepEqual(state,before);
   ++interruptions;
  }
 }
 const turns=guildRest ? 1 : 2;
 assert.deepEqual([state.playerTurns,state.npcTurns],[turns,turns]);assert.ok(Math.abs(total-240*turns)<1e-6);
 assert.equal(credit(state,120,true,120,2),false,'completed rest cannot credit an extra turn');
}
const recovery=body(cpp,'void PrototypeWorld::PrepareNightFrame(');
assert.ok(recovery.includes('BeginNightRest(m_night.nextPlayer)')&&recovery.includes('m_night.safeSeconds>=3.f'));
assert.ok(recovery.includes('m_night.resumeUntil=m_gameMinutes+NightCompanion::Resume'),'automatic retry preserves ambush roll');
assert.ok(!cpp.includes('m_night.expires')&&!cpp.includes('두 사람 모두 회복하여'));
const pursuit=body(cpp,'void PrototypeWorld::UpdateNightCompanion(');
// Exercise the production B-key branch with world side effects stubbed out.
const sleepKeyBody=body(cpp,'bool PrototypeWorld::NightSleepKey(')
 .replace(/if \(!npc\)\s*\{[\s\S]*?\n    \}/,'if (!npc) return false;')
 .replace('auto *npc=NightPartner();','const npc=NightPartner();')
 .replace(/NightCompanion::Phase::(\w+)/g,'"$1"').replace(/L"/g,'"')
 .replace(/(\d+(?:\.\d*)?)f\b/g,'$1').replace('NightRelation(*npc,','NightRelation(npc,')
 .replace(/\bm_night\b/g,'state.night').replace(/\bm_nightForceSleep\b/g,'state.force')
 .replace(/\bm_nightForceUntil\b/g,'state.until').replace(/\bm_time\b/g,'state.time');
const bKey=Function('state','NightPartner','NightEventLog','NightRelation','StopNightRest','EndNightContract','BeginNightRest',sleepKeyBody);
const violation={night:{identity:7,phase:'NpcSleep',rest:true,nextPlayer:false,slept:70,violations:0},
 force:false,time:0,until:0,stops:0,ends:0};
const actor={affection:0,trust:40};
const press=()=>bKey(violation,()=>actor,()=>{},(n,a,t)=>{n.affection+=a;n.trust+=t;},
 ()=>{violation.stops++;violation.night.rest=false;violation.night.phase='Follow';violation.force=false;},
 ()=>{violation.ends++;violation.night.identity=0;},()=>assert.fail('B must not start sleep before renegotiation'));
assert.equal(press(),true);assert.equal(violation.stops,0);assert.equal(violation.night.violations,0);
violation.time=1;press();
assert.equal(violation.night.awaitingAgreement,true);assert.equal(violation.night.nextPlayer,false);
assert.equal(violation.night.rest,false);assert.equal(violation.night.slept,70);
assert.deepEqual([actor.affection,actor.trust],[-8,25]);assert.equal(violation.ends,0);
// Simulate a successful dialogue restart, then a second violation in the same contract.
violation.night.phase='NpcSleep';violation.night.rest=true;violation.night.awaitingAgreement=false;
press();violation.time=2;press();assert.equal(violation.ends,1);
const camp={...violation,night:{guildRest:true,phase:'NpcSleep',rest:true,violations:0}};
assert.equal(bKey(camp,()=>actor,()=>{},()=>assert.fail('Party rest has no contract penalty'),
 ()=>{camp.night.rest=false;},()=>assert.fail('B should stop only the rest'),()=>{}),true);
assert.equal(camp.night.rest,false);
const beginRest=body(cpp,'void PrototypeWorld::BeginNightRest(');
assert.ok(beginRest.indexOf('m_night.awaitingAgreement && !agreed')<beginRest.indexOf('m_night.rest=true'));
assert.ok(beginRest.indexOf('m_night.awaitingAgreement=false')>beginRest.indexOf('if (!found)'));
assert.ok(!body(cpp,'bool PrototypeWorld::NightSleepKey(').includes('m_night.slept=0'));
assert.ok(cpp.includes('m_night.slept>0 || m_night.awaitingAgreement')&&cpp.includes('BeginNightRest(command==2,true)'));
assert.ok(pursuit.indexOf('CaveCombatSight(npc.position, m_player)')<pursuit.indexOf('npc.lastSeenPlayer=m_player'));
assert.ok(pursuit.includes('target=pursuing ? npc.lastSeenPlayer : npc.position'));
assert.ok(pursuit.includes('npc.chaseMemory-dt')&&pursuit.includes('npc.senseAfter=.2f'));
assert.ok(pursuit.includes('speed = StudyNpcSpeed * (npc.essencePoison > 0 ? Essence::PoisonScale : 1.f)')&&pursuit.includes('speed*dt*m_caveMovementScale'));
assert.match(pursuit, /const bool canFollow = !combat && !resting && !npc.hostile && !npc.returning;/);
assert.match(pursuit, /const bool following = canFollow && !m_night.rest;/);
assert.match(pursuit, /if \(canFollow\) target=CaveFollowerTarget\(followGap,npc.position,npc.routeAfter <= dt\)/);
assert.match(pursuit, /following \? m_companionMoveBudget : combat \? combatStep : speed\*dt\*m_caveMovementScale/);
assert.match(pursuit, /if \(m_dialogueNpc && npc.profile.actor==m_dialogueNpc\) continue;/);
assert.match(pursuit, /const bool followPlayerDirect = [\s\S]*?ClearWalk\([\s\S]*?const float followStop = followPlayerDirect \? followGap : \.05f;/);
assert.match(pursuit, /monster.attackPhase == 0 &&\s*monster.state != CaveMonster::State::Chase\) continue/);
assert.match(read('SimpleGame/PrototypeWorld.cpp'), /m_companionMoveBudget = m_crystalCave && !m_observing \? speed : 0.f;[\s\S]*?m_companionMoveBudget = distance;/);
const followTransition = Function('npc','combat','resting','m_night','AdvanceExplorerSkill','dt',
    pursuit.slice(pursuit.indexOf('const bool canFollow'),pursuit.indexOf('        if (npc.attackPhase)')).replaceAll('const bool ','const ')
        .replace('npc.route.clear();','npc.route.length=0;').replace('static_cast<size_t>(-1)','-1')
        .replace('if (AdvanceExplorerSkill(npc,dt)) continue;','if (AdvanceExplorerSkill(npc,dt)) return;') + 'return following;');
const regrouping = {followingPlayer:true,route:[4,6],waypoint:1,routeAfter:.5,attackPhase:1,attackTime:.3,attackTarget:6,attackNpc:0};
assert.equal(followTransition(regrouping,true,false,{rest:false},()=>false,.016),false);
assert.deepEqual(regrouping.route,[],'discard formation path even when the companion will attack this frame');
assert.equal(regrouping.attackPhase,1);
regrouping.route = [7,8];
regrouping.routeAfter = .5;
assert.equal(followTransition(regrouping,false,false,{rest:false},()=>false,.016),true);
assert.deepEqual([regrouping.route,regrouping.waypoint,regrouping.routeAfter,regrouping.attackPhase,regrouping.attackTime,regrouping.attackTarget],
    [[],0,0,0,0,-1],'discard an abandoned strike and route when the last enemy dies');
const followPoint = Function('m_player','m_caveFollowCount','m_caveFollowTrail','Separation','gap','follower','reconnect','ClearWalk','Walkable=()=>true',
    body(cpp,'PrototypeWorld::V PrototypeWorld::CaveFollowerTarget(').replace(/const (?:V|float|size_t)/g, 'const')
        .replace(/\bV (from|target)\b|\bbool (foundGap)\b/g,(_, a, b) => 'let ' + (a || b)).replace(/\bsize_t i\b/,'let i')
        .replace(/\(std::min\)/g,'Math.min').replace(/m_caveFollowTrail\.size\(\)/g,'m_caveFollowTrail.length')
        .replace(/(\d+\.\d*|\.\d+)f\b/g,'$1')
        .replace(/target = \{([^,]+),([^,]+),([^}]+)\};/,'target = {x:$1,y:$2,z:$3};')
        .replace('m_caveLayout.Walkable(target.x,target.z,.55)','Walkable(target)')
        .replace(/m_caveLayout\.ClearWalk\(\{follower.x,follower.z\},\{(target|point).x,\1.z\},.55\)/g,'ClearWalk(follower,$1)'));
const mark = (x,z) => ({x,y:.04,z});
const distance2d = (ax,az,bx,bz) => Math.hypot(ax-bx,az-bz);
const corner = [mark(-2,0),mark(-1,0),mark(0,0),mark(0,1),mark(0,2)];
assert.deepEqual(followPoint(mark(0,2.5),corner.length,corner,distance2d,3), mark(-.5,0));
assert.deepEqual(followPoint(mark(18,2.5),corner.length,corner,distance2d,3), mark(18,2.5));
const detour = [mark(-3,0),mark(-2,0),mark(-1,0),mark(0,0),mark(0,1),mark(0,2),mark(0,3)];
assert.deepEqual(followPoint(mark(0,3.5),detour.length,detour,distance2d,2,mark(-3,0),true,
    (_, to) => to.z === 0),mark(0,0), 'reconnect to a clear breadcrumb at the bend');
assert.deepEqual(followPoint(mark(0,3.5),detour.length,detour,distance2d,2,mark(-3,0),true,
    () => false),mark(0,1.5), 'retain the formation goal for pathfinding when no breadcrumb is reachable');
assert.deepEqual(followPoint(mark(0,3.5),detour.length,detour,distance2d,2,mark(-3,0),true,
    () => false, point => point.z !== 1.5),mark(0,2), 'pathfind to a real sample when the interpolated point is inside an obstacle');
assert.deepEqual(followPoint(mark(0,3.5),detour.length,detour,distance2d,2,mark(-.2,0),true,
    (_, to) => to.z === 0),mark(0,0), 'finish approaching the bend even from inside the old 0.25 m stop radius');
assert.deepEqual(followPoint(mark(0,3.5),detour.length,detour,distance2d,2,mark(-.05,0),true,
    (_, to) => to.z === 0),mark(0,1.5), 'pathfind ahead after reaching the bend instead of going back along the trail');
const routing=read('SimpleGame/CrystalCaveLayout.cpp');
assert.match(routing,/if \(Distance\(p, to\) < 2.5f && ClearWalk\(p, to, radius\)\)/);
assert.ok(!pursuit.includes('m_playerSpeedMultiplier'));
const cityMotion=read('SimpleGame/PrototypeNpcMovement.cpp');
assert.ok(cityMotion.includes('npc.speed=StudyNpcSpeed/(std::max)(.001f,transform.scale)'));
assert.ok(!cityMotion.includes('m_playerSpeedMultiplier'));
// Integrate only to the production boundary, then change sleepers. No time is credited twice.
for(const fps of [10,30,60,144]) {
 let minute=0,shift=0,turns=0,recovered=0;
 while(turns<8){const delta=clock(1/fps,10,120-shift);minute+=delta;shift+=delta;
  if(turns%2===0)recovered+=delta*(.03+10*.002)*(25/6);
  if(shift>=120-1e-7){++turns;shift=0;}
 }
 assert.ok(Math.abs(minute-960)<1e-6);assert.ok(Math.abs(recovered-100)<1e-6);
}
const world=read('SimpleGame/PrototypeWorld.cpp'),cave=read('SimpleGame/PrototypeCrystalCave.cpp');
const population=read('SimpleGame/PrototypeCavePopulation.cpp'),hit=read('SimpleGame/PrototypePlayerHit.cpp');
for(const text of ['m_night.violations>=2','r.rejectedUntil=m_gameMinutes+120.','m_night.RecordSleep(minutes,!playerGuard)',
 'm_night.phase=NightCompanion::Phase::Threat','m_night.betrayalRolled=true','npc->stamina.Wake()',
 'm_night.expired && !asleep','m_night.phase=NightCompanion::Phase::Swap',
 'm_night.ambushRolled=true','m_night.resumeUntil','npc.relation.trust=0','npc.waitingProtected=false',
 'm_nightPathAfter=.5f','FindRoute(p,{target.x,target.z},512,radius)','npc.senseAfter=nightPartner ? .1f : .25f','EndNightContract(L"배신으로 계약 파기",false,false)',
 'MonsterAttack::InRange','ReceiveMonsterAttack(source,!ranged,false)','npc->hitTime>0','m_night.manualWatch=true'])assert.ok(cpp.includes(text),text);
assert.ok(world.indexOf('PrepareNightFrame(')<world.indexOf('m_gameMinutes + NightMinutes(dt)'));
assert.ok(world.indexOf('m_inventory.AdvanceStamina(')<world.indexOf('AdvanceNightTime('),'credit old sleeper before shift switch');
assert.ok(cave.includes('ThinkNightTarget(monster,dt,routeBudget)'));
assert.ok(cave.includes('HitNightNpc(*companion, CombatStats::PhysicalDamage'));
assert.match(cave,/!TryExplorerSummonCover\(monster,companion->position\) && !TryEssenceCover\(\*companion, monster\) &&\s*!TryCaveGuardianCover\(monster,companion->position,companion\)/);
assert.match(pursuit,/npc.attackRanged \|\| std::abs\(side\) <= .65f[\s\S]*?ExplorerShotClear\(npc,target\) : CaveCombatSight\(npc.position,target\)/);
assert.match(pursuit,/backline && \(!npc\.hostile \|\| ranged\) && enemyDistance < 3.5f[\s\S]*?StepExplorerAroundEnemy\(npc,target,combatStep,true\)/);
assert.match(pursuit,/npc.attackPhase == 2 && skirmisher && combat[\s\S]*?StepExplorerAroundEnemy\(npc,target,combatStep\*\.55f,false\)/);
const style = body(population,'const PrototypeWorld::ExplorerCombatStyle &PrototypeWorld::ExplorerStyle(');
const roles = [...style.matchAll(/GearId::(\w+), CombatModels::\w+, \{([\d.]+)f,([\d.]+)f,([\d.]+)f\},([\d.]+)f,([\d.]+)f,([\d.]+)f/g)];
assert.deepEqual(roles.map(row=>row[1]),['Mace','Sword','Bow','Count','Count','Count']);
for(const [,role,range,windup,recovery,start,hold,speed] of roles) {
    assert.ok(+hold<+start && +start<=+range, role+' can approach and enter attack range');
    assert.ok(+windup>0 && +recovery>0 && +speed>0);
}
assert.ok(+roles[2][2] > +roles[3][2] && +roles[3][2] > +roles[1][2]);
assert.ok(+roles[1][3] > +roles[4][3] && +roles[1][2] > +roles[4][2], 'greatsword is slower and longer than a dagger');
assert.match(population,/drawGear\(CombatModels::SteelShield/);
const skillCode=read('SimpleGame/PrototypeExplorerCombat.cpp');
assert.match(skillCode,/monster\.spawn\.id==npc\.attackSpawn &&\s*monster\.generation==npc\.attackGeneration/);
assert.match(skillCode,/if \(hp<=0 \|\| GroundGap\(npc.position,point\)>11.f \|\| !CaveCombatSight/);
assert.match(skillCode,/if \(\+\+hits==6\) break;/);
assert.match(skillCode,/npc.summon=\{npc.position,16.f,[^\n]*\}/);
assert.match(skillCode,/if \(skill==Skill::None \|\| npc\.reserves<cost\)[\s\S]*?npc\.reserves-=cost;/);
assert.match(cpp,/\[시전 중단\][\s\S]*?npc\.skill=CaveExplorer::Skill::None;\s*npc\.attackPhase=0;/);
const bodyBlock=skillCode.match(/bool Between\(Position point, Position from, Position to, float radius\)\s*\{([^}]+)\}/)[1];
const between=new Function('point','from','to','radius',bodyBlock.replaceAll('const float ','const ').replaceAll('.01f','.01'));
const origin={x:0,z:0}, target={x:0,z:8};
assert.equal(between({x:.35,z:3},origin,target,.65),true,'ally in the firing line');
assert.equal(between({x:.9,z:3},origin,target,.65),false,'ally off to the side');
assert.equal(between({x:0,z:9},origin,target,.65),false,'ally past the target');
assert.equal(between(target,origin,target,.65),false,'the target endpoint is not an interposer');
assert.ok(cave.includes('CavePlayerAttackHits(body, contact, .30f, NpcHeight'));
assert.ok(cave.includes('if (!npc.hostile && !m_playerFriendlyFire) continue;'),'ordinary area strikes do not betray allies accidentally');
assert.match(cave,/SaveCaveExplorers\(m_caveExplorers\);[\s\S]*?m_caveExplorers\.clear\(\);/,'return preserves identities/deaths');
assert.ok(read('SimpleGame/PrototypeNpcs.cpp').includes('caveLife->second.hp<=0'),'a dead cave identity does not respawn as a city copy');
for(const text of ['m_caveExplorerMemory.find','npc = saved->second','npc.relation = saved->second.relation','npc.profile.actor = 0','npc.stamina.Initialize',
 'NpcRace::Barbarian','NpcPersonality::Loyal','seed%100<10','npc.waitingProtected && !npc.hostile','PlayerSleep::Ease(npc.sleepBlend)'])
 assert.ok(population.includes(text),text);
assert.ok(hit.includes('NightSleepKey()')&&hit.includes('if (shared) m_night.ambushPending=false'));
for(const signature of ['void PrototypeWorld::DrawNightDialogue(','bool PrototypeWorld::NightDialogueClick(']) {
 const dialogue=body(cpp,signature);
 assert.ok(dialogue.includes('NightDialogueOptions(*npc)') && dialogue.includes('NightChoiceRect(') && dialogue.includes('slot++'),
   'drawing and hit testing share the available choices and compacted slots');
}
assert.ok(body(cpp,'bool PrototypeWorld::NightCommand(').includes('NightDialogueOptions(*npc) & ChoiceBit(command)'));
for(const path of ['SimpleGame/NightCompanion.h','SimpleGame/PrototypeNightCompanion.cpp','SimpleGame/PrototypeCavePopulation.cpp',
 'SimpleGame/PrototypeWorld.h','SimpleGame/PrototypeCrystalCave.cpp','SimpleGame/PrototypeMonitor.cpp','SimpleGame/PrototypeExplorerCombat.cpp']) {
 const stripped=read(path).replace(/\/\*[\s\S]*?\*\/|\/\/[^\r\n]*|(?:u8|[LuU])?"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,'');
 const stack=[],pairs={')':'(',']':'[','}':'{'};
 for(const c of stripped){if('([{'.includes(c))stack.push(c);else if(')]}'.includes(c))assert.equal(stack.pop(),pairs[c],path);}
 assert.equal(stack.length,0,path);
}
assert.ok(read('SimpleGame/SimpleGame.vcxproj').includes('PrototypeNightCompanion.cpp'));
assert.ok(cpp.includes('m_nightTestMode && !HasCaveGuildParty() && key>=\'5\' && key<=\'7\''),'test injection requires an opt-in solo expedition');
const options=body(cpp,'unsigned PrototypeWorld::NightDialogueOptions(');
assert.match(options,/if \(HasCaveGuildParty\(\)\)[\s\S]*?if \(!npc\.guildPartySlot\) return 0;/);
assert.ok(cpp.includes('if (!m_night.guildRest && m_night.nextPlayer && !m_night.betrayalRolled)'));
assert.ok(read('SimpleGame/SimpleGame.cpp').includes('"--night-companion-test"'));
assert.ok(cpp.includes('(m_night.expired || m_night.dutyRewards>0)'),'immediate contract churn does not farm relationship');
assert.ok(cave.includes('if (playerHit && !m_playerAttackHitStopApplied'),'NPC blows never freeze a player swing');
assert.ok(cpp.includes('npc.profile.actor==m_dialogueNpc) continue'),'talking companion stands still');
console.log('Night companion arithmetic/boundary/integration checks passed; no C++ build or game execution.');
