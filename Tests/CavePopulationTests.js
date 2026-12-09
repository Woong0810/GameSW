// Production arithmetic + placement/dialogue/source contracts. No C++ build/game execution.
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
 while(depth){if(source[end]==='{')++depth;if(source[end]==='}')--depth;++end;assert.ok(end<source.length);}
 return source.slice(first+1,end-1);
}
const tuning=constants(header);
assert.equal(tuning.ExplorerLimit,12);assert.equal(tuning.RespawnMinutes,120);
assert.equal(tuning.WaitingPlacementClearance,20);assert.equal(tuning.WaitingNoSpawnRadius,16);
assert.equal(tuning.RespawnChecks,32);assert.equal(tuning.RespawnBudget,2);assert.equal(tuning.RespawnOccupancyChecks,4);
const ready=Function('hp','due','now','occupied','dust',body(header,'inline bool RespawnReady('));
for(const hp of [0,-1,1,100])for(const occupied of [false,true])for(const dust of [false,true]) {
 assert.equal(ready(hp,120,119.99,occupied,dust),false);
 assert.equal(ready(hp,120,120,occupied,dust),hp<=0&&!occupied&&!dust);
}
assert.equal(ready(0,-1,120,false,false),false);
const keyBody=body(header,'inline std::uint64_t LifeKey(')
 .replace('static_cast<std::uint64_t>(generation)','BigInt(generation)').replace('<< 32','<< 32n').replace('| spawn','| BigInt(spawn)');
const lifeKey=Function('spawn','generation',keyBody),seen=new Set();
for(const id of [1,1024,0x80000001,0xffffffff])for(let generation=0;generation<100;++generation) {
 const key=lifeKey(id,generation);assert.ok(!seen.has(key));seen.add(key);
}
const translate=s=>s.replace(/std::isfinite/g,'Number.isFinite').replace(/std::floor/g,'Math.floor').replace(/static_cast<int>/g,'');
const cell=Function('WaitingGridCell','coordinate',translate(body(header,'inline int WaitingCell('))).bind(null,tuning.WaitingGridCell);
const clear=Function('WaitingPlacementClearance','distanceSquared',translate(body(header,'inline bool WaitingSpotClear('))).bind(null,tuning.WaitingPlacementClearance);
for(const [x,expected]of [[-32.01,-2],[-32,-1],[-.001,-1],[0,0],[31.99,0],[32,1]])assert.equal(cell(x),expected);
assert.equal(clear(399.99),false);assert.equal(clear(400),true);assert.equal(clear(NaN),false);assert.equal(clear(Infinity),false);
// Spatial buckets must agree with brute force, especially across negative-cell boundaries.
let seed=17;
const random=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/2**32;};
const blockers=Array.from({length:500},()=>({x:random()*2000-1000,z:random()*2000-1000})),grid=new Map();
for(const p of blockers){const key=cell(p.x)+','+cell(p.z);if(!grid.has(key))grid.set(key,[]);grid.get(key).push(p);}
const spatialClear=p=>{
 const radius=tuning.WaitingPlacementClearance;
 for(let z=cell(p.z-radius);z<=cell(p.z+radius);++z)
  for(let x=cell(p.x-radius);x<=cell(p.x+radius);++x)
   for(const home of grid.get(x+','+z)||[])
    if(!clear((p.x-home.x)**2+(p.z-home.z)**2))return false;
 return true;
};
for(let n=0;n<1500;++n) {
 const p={x:random()*2000-1000,z:random()*2000-1000};
 assert.equal(spatialClear(p),blockers.every(home=>clear((p.x-home.x)**2+(p.z-home.z)**2)));
}
for(const cells of [65,641,1025,4097]) {
 const stride=Math.max(4,Math.floor((cells-4+159)/160));
 let samples=0;for(let x=2;x<cells-2;x+=stride)++samples;
 assert.ok(samples<=160);
}
const cpp=read('SimpleGame/PrototypeCavePopulation.cpp'),cave=read('SimpleGame/PrototypeCrystalCave.cpp');
const world=read('SimpleGame/PrototypeWorld.cpp'),dialogue=read('SimpleGame/PrototypeNpcInteraction.cpp');
const create=body(cpp,'void PrototypeWorld::CreateCaveExplorers(');
for(const check of ['blockers','monster.spawn.position','clearOfSpawns','WaitingSpotClear','m_caveLayout.Walkable',
 'config.cells-4+159','candidates.size()/CavePopulation::ExplorerLimit','CaveExplorerNearby(candidates[index],12.f)',
 'NpcSimulation::ConfigureStreetLife','npc.profile.autonomous=false','NpcActivity::Rest'])assert.ok(create.includes(check),check);
assert.ok(!create.includes('i<3'),'no forced entry-point group');
assert.ok(!create.includes('FindRoute'),'placement has no full-map path searches');
const sync=body(cpp,'void PrototypeWorld::UpdateCaveExplorers(');
for(const absent of ['FindRoute','AdvanceAttack','PhysicalDamage','m_inventory','while (','npc.position=','npc.position =','UpdateCaveCombat'])
 assert.ok(!sync.includes(absent),absent);
assert.ok(sync.includes('m_sceneGraph.Create')&&sync.includes('m_sceneGraph.SetLocalTransform'));
assert.ok(body(cpp,'void PrototypeWorld::DrawCaveExplorers(').includes('npc.profile.moving'));
const drawExplorers=body(cpp,'void PrototypeWorld::DrawCaveExplorers(');
assert.ok(sync.includes('SetEnabled(npc.profile.actor,true)'),'HP zero does not hide the corpse actor');
assert.ok(!drawExplorers.includes('if (npc.hp<=0) continue'));
assert.ok(drawExplorers.includes('const bool dead=npc.hp<=0')&&drawExplorers.includes('t=dead ? 1.f'));
assert.ok(drawExplorers.includes('if (!dead && npc.sleepBlend<=0'),'corpses use the reclined transform, not upright instancing');
assert.ok(create.includes('RestoreCaveCorpses();'));
const restoreCorpses = body(cpp, 'void PrototypeWorld::RestoreCaveCorpses(');
assert.match(restoreCorpses, /for \(const auto &saved : m_caveExplorerMemory\)[\s\S]*?saved.second.hp>0 \|\| saved.second.floor != m_caveFloor/);
assert.ok(restoreCorpses.includes('npc.profile.identity==saved.first'),'corpse restoration rejects duplicate identities');
const npcHit=body(read('SimpleGame/PrototypeNightCompanion.cpp'),'void PrototypeWorld::HitNightNpc(');
assert.ok(npcHit.includes('npc.attackPhase=0')&&npcHit.includes('npc.route.clear()'));
assert.ok(!npcHit.includes('StartCaveDeathDust')&&!npcHit.includes('DropCaveMagicStone'),'NPC death has no monster dissolve/drop');
assert.ok(body(cpp,'bool PrototypeWorld::CaveExplorerNearby(').includes('npc.waitingProtected && !npc.hostile'));
assert.ok(sync.includes('UpdateNightCompanion(dt)'),'only opt-in companion behavior is delegated');
assert.ok(!cpp.includes('ThinkCaveExplorerPrey')&&!cpp.includes('AdvanceCaveAgent'),'autonomous hunting removed');
const respawn=body(cpp,'void PrototypeWorld::UpdateCaveRespawns(');
for(const check of ['CavePopulation::RespawnBudget','CavePopulation::RespawnChecks','CavePopulation::RespawnOccupancyChecks',
 'CavePopulation::RespawnReady','CaveExplorerNearby(home,CavePopulation::WaitingNoSpawnRadius)',
 'fresh.generation=old.generation+1','++m_caveRespawnCount'])assert.ok(respawn.includes(check),check);
assert.ok(!respawn.includes('m_caveLoot'),'respawn leaves independent ground piles intact');
assert.ok(read('SimpleGame/PrototypePlayerHit.cpp').includes('CaveExplorerNearby(spawn,CavePopulation::WaitingNoSpawnRadius)'));
assert.ok(!cave.includes('explorerTarget')&&!cave.includes('CaveMonsterPrey'),'waiting explorers are not monster targets');
assert.ok(!cave.includes('CaveExplorerNearby(leader.position'),'waiting NPCs do not activate distant monster AI');
assert.ok(cave.includes('for (auto &npc:m_caveExplorers) npc.profile.actor=0'),'geometry reload invalidates native actor IDs');
assert.ok(cave.includes('UpdateCaveExplorers(0)'),'entry creates dialogue actors before first frame');
const talk=body(dialogue,'bool PrototypeWorld::CanTalkTo(');
for(const check of ['TalkDistance','m_caveLayout.ClearSight','!m_inventoryOpen','!m_caveMapOpen','!m_inventory.Stamina().Sleeping()'])
 assert.ok(talk.includes(check),check);
assert.match(dialogue,/TalkDistance = 3\.5f/);
const interaction=body(dialogue,'void PrototypeWorld::InteractNpc(');
const waitingBranch=interaction.slice(interaction.indexOf('if (m_crystalCave)'),interaction.indexOf('const auto found'));
for(const check of ['CanTalkTo(explorer->profile)','m_dialogueNpc=target','CaveGreeting','NightDialogueHelp(*explorer)','CloseNpcDialogue()'])
 assert.ok(waitingBranch.includes(check),check);
assert.ok(!/position\s*=|party\s*=|m_inventory\.|m_townService\s*=/.test(waitingBranch),'conversation does not join/move/trade');
assert.ok(body(dialogue,'void PrototypeWorld::UpdateNpcInteraction(').includes('explorer.profile'));
const cityGreeting=dialogue.slice(dialogue.indexOf('const wchar_t *StreetDisposition('),dialogue.indexOf('const wchar_t *CaveGreeting('));
assert.ok(cityGreeting.includes('L"네, 무슨 일이세요?"'));
assert.ok(cityGreeting.includes('case NpcPersonality::Suspicious:') && cityGreeting.includes('case NpcOccupation::Blacksmith:'));
assert.doesNotMatch(cityGreeting,/잠깐 앉아|쉬고 있었|일하던 참/);
assert.ok(dialogue.includes('(npc.identity + npc.greetings) % lines.size()'));
assert.ok(interaction.includes('++found->greetings') && waitingBranch.includes('++explorer->profile.greetings'));
assert.match(interaction,/found->moving = false;\s*m_moving = false;\s*\}\s*else\s*CloseNpcDialogue\(\);\s*$/);
assert.doesNotMatch(dialogue,/m_dialoguePage|인물 정보|std::wstring Information\(/);
assert.match(waitingBranch, /relation\.metPlayer\s*\? CaveAcquaintance[\s\S]*?CaveGreeting[\s\S]*?relation\.metPlayer = true/);
assert.match(interaction, /m_caveExplorerMemory\.find\(found->identity\)[\s\S]*?relation\.metPlayer \|\| hostile\)\s*\? CaveAcquaintance/);
assert.match(interaction, /if \(hostile\) m_dialogueRole \+= L" · 관계: 적대"/);
assert.match(npcHit, /if \(player && !npc\.hostile\) RecordCaveAssault\(npc\)/);
const report=body(read('SimpleGame/PrototypeCavePopulation.cpp'),'size_t PrototypeWorld::ReportCaveAssaults(');
assert.match(report, /returned\(assault\.victim\)[\s\S]*?sources.push_back\(survivor->identity\)[\s\S]*?assault\.eyewitnesses[\s\S]*?sources.push_back\(witness->identity\)[\s\S]*?if \(reporter && m_worldHistory\.ReportLabyrinthAssault\(std::move\(sources\)/);
assert.match(cave, /m_inactiveCaveFloor->explorers[\s\S]*?ReportCaveAssaults\(\)/);
const history=read('SimpleGame/WorldHistory.h');
const reviewBody=signature=>body(history,signature).replace('auto &entry','const entry')
    .replaceAll('.size()', '.length').replaceAll('GuildFinding::','GuildFinding.');
const reviewMinutes=Function('return '+history.match(/GuildReviewMinutes = ([^;]+);/)[1])();
assert.equal(reviewMinutes,1440);
const startReview=Function('m_guildCases','index','now','ValidTime','GuildReviewMinutes',reviewBody('bool StartGuildReview('));
const review=Function('m_guildCases','ApplyRumorReputation','m_misdeeds','index','now','ValidTime','GuildFinding','GuildAssaultInfamy',
    reviewBody('bool ResolveGuildReview(').replace('++m_misdeeds;', '++m_misdeeds.value;')
        .replace('m_guildWarrant = true;', 'm_misdeeds.warrant = true;'));
const canRequest=Function('finding','verdictAt','GuildFinding',reviewBody('bool CanRequestReview('));
const findings={Pending:0,Insufficient:1,Corroborated:2,Legacy:3};
const cases=[[0,[1]],[0,[1,2]],[3,[3,4]],[0,[5,6]]].map(([finding,witnesses])=>({
    finding,witnesses,verdictAt:-1,CanRequestReview(){return canRequest(this.finding,this.verdictAt,findings);}
}));
const misdeeds={value:0,warrant:false};
let infamy=0;
const validTime=now=>Number.isFinite(now)&&now>=0;
const request=(index,now)=>startReview(cases,index,now,validTime,reviewMinutes);
const investigate=(index,now)=>review(cases,(_,points)=>{infamy+=points;},misdeeds,index,now,validTime,findings,4);
assert.equal(investigate(0,9999),false);
assert.equal(request(2,100),false);
assert.equal(request(0,100.5),true);
assert.equal(request(1,160.5),true);
assert.equal(request(0,110),false);
assert.equal(cases[0].verdictAt,1540.5);
assert.equal(investigate(0,1540.499),false);
assert.equal(investigate(0,1540.5),true);
assert.equal(cases[0].finding,findings.Insufficient);
assert.equal(cases[0].verdictAt,-1);
assert.deepEqual([misdeeds.value,infamy,misdeeds.warrant],[0,0,false]);
assert.equal(investigate(1,1540.5),false);
assert.equal(investigate(1,1900),true);
assert.equal(cases[1].finding,findings.Corroborated);
assert.equal(investigate(1,2000),false);
assert.equal(investigate(2,2000),false);
assert.equal(investigate(3,2000),false);
assert.deepEqual([misdeeds.value,infamy,misdeeds.warrant],[1,4,true]);
assert.match(report,/for \(const auto identity : assault.eyewitnesses\)[\s\S]*?assault.accomplices.end\(\)\) continue;\s*if \(const auto \*witness = returned\(identity\)/);
assert.match(interaction,/if \(explorer->assaultConversation\)\s*m_dialogueText=AssaultSpeech[\s\S]*?if \(firsthand\) m_dialogueText = AssaultSpeech/);
const guards=read('SimpleGame/PrototypeRavigion.cpp');
assert.match(body(guards,'bool PrototypeWorld::InteractDistrict('),/if \(m_worldHistory.GuildWarrant\(\)\)[\s\S]*?return true;\s*\}[\s\S]*?EnterCrystalCave\(\)/);
assert.match(body(guards,'void PrototypeWorld::UpdateCityGuards('),/guard.attack = -1.15f;[\s\S]*?distance > 2.5f \|\| m_debugInvulnerable[\s\S]*?if \(!clear\) continue;[\s\S]*?m_cavePlayerHp = \(std::max\)/);
assert.doesNotMatch(body(history,'bool ReportLabyrinthAssault('),/\+\+m_misdeeds|ApplyRumorReputation/);
assert.match(interaction,/NpcOccupation::Investigator\)\s*\{\s*m_guildInvestigationDialogue = true;[\s\S]*?ShowGuildCase\(\);/);
const guildKey=body(dialogue,'bool PrototypeWorld::GuildInvestigationKey(');
assert.match(guildKey,/UpdateNpcInteraction\(\)[\s\S]*?m_worldHistory.StartGuildReview\(m_guildCase, m_gameMinutes\)/);
assert.doesNotMatch(guildKey,/ResolveGuildReview|GuildFinding::Corroborated/);
assert.match(body(dialogue,'void PrototypeWorld::UpdateGuildInvestigations('),/ResolveGuildReview\(i, m_gameMinutes\)[\s\S]*?m_systemMessages.Push[\s\S]*?ShowGuildCase\(\)/);
assert.match(body(dialogue,'void PrototypeWorld::DrawInteractionHud('),/CanRequestReview\(\)\)\s*controls \+= L"F 조사 요청/);
assert.match(create, /npc\.relation = saved->second\.relation;\s*npc\.profile\.greetings = saved->second\.profile\.greetings;/);
assert.match(create, /existing\.identity == profile\.identity[\s\S]*?existing\.profile\.identity == profile\.identity/);
assert.ok(read('SimpleGame/NpcSimulation.h').includes('npc.race != NpcRace::Barbarian && (npc.female || npc.race == NpcRace::Human)'));
assert.ok(cave.includes('if (m_dialogueNpc || m_nearbyNpc)'));
const economy=read('SimpleGame/PrototypeEconomy.cpp');
assert.ok(body(economy,'bool PrototypeWorld::EconomyKey(').includes('if (key==27 && m_dialogueNpc)'));
assert.ok(read('SimpleGame/PrototypePlayerHit.cpp').includes('if (m_dialogueNpc) CloseNpcDialogue()'));
assert.ok(world.includes('m_dialogueNpc || m_transportMenu >= 0 || m_inventoryOpen'),'dialogue retains existing movement lock');
const death=body(cpp,'void PrototypeWorld::FinishCaveMonsterDeath(');
assert.ok(death.includes('monster.respawnMinute>=0')&&death.includes('MonsterDefeated(monster.spawn.id,monster.generation)'));
assert.ok(cave.includes('monster.lootDropped')&&cave.includes('--loot.count'));
const packs = body(cpp, 'void PrototypeWorld::CreateCaveExplorers(');
assert.match(packs, /npc\.pack = saved->second\.pack;[\s\S]*?else\s*\{[\s\S]*?npc\.pack\.gear\.push_back/,
    'only a newly seen identity receives starter supplies');
const stone = body(cave, 'void PrototypeWorld::DropCaveMagicStone(');
const partyStrike = body(read('SimpleGame/PrototypeExplorerCombat.cpp'), 'void PrototypeWorld::HitMonsterByExplorer(');
assert.match(partyStrike, /NoteCaveHit\(monster,received,npc.position,npc.profile.identity\)[\s\S]*?if \(monster.hp==0\) FinishCaveMonsterDeath\(monster,false,&npc\);/);
assert.match(death, /if \(monster.summonedBy\) return;[\s\S]*?DropCaveMagicStone\(monster, collector\);/);
assert.match(death, /if \(monster.summonedBy\) return;\s*if \(playerKill \|\| \(collector && collector->guildPartySlot && !collector->hostile\)\)/);
assert.match(death, /MonsterKind\(monster.spawn.monster,monster.visual\);[\s\S]*?if \(!firstKillRecorded\)\s*\{\s*firstKillRecorded = true;\s*GainPlayerExperience\(PlayerProgression::FirstKillExperience/);
const storesInBag = stone.match(/if \((collector && [\s\S]*?ExplorerStoneCapacity)\)\s*\{/)[1];
const npcBag = Function('collector','ExplorerStoneCapacity','return Boolean(' +
    storesInBag.replaceAll('->','.').replace('magicStones.size()','magicStones.length') + ');');
assert.equal(npcBag(null,128),false,'player kills drop into the world');
assert.equal(npcBag({guildPartySlot:1,hp:80,pack:{magicStones:[]}},128),false,'guild party kills drop into the world');
assert.equal(npcBag({guildPartySlot:0,hp:80,pack:{magicStones:[]}},128),true,'solo night companion claims their share');
assert.equal(npcBag({guildPartySlot:0,hp:80,pack:{magicStones:Array(128)}},128),false,'a full bag falls back to world loot');
assert.match(stone, /collector->pack\.magicStones\.push_back\(item\);[\s\S]*?return;\s*}\s*size_t free[\s\S]*?loot.position=monster.position/);
assert.match(body(cave,'bool PrototypeWorld::LabyrinthKey('), /key == 'z'\)\s*\{\s*CollectCaveLoot\(\);/);
assert.match(body(cave,'void PrototypeWorld::CollectCaveLoot('), /m_inventory.AddMagicStone\(loot.item\)[\s\S]*?--loot.count/);
assert.equal([...cave.matchAll(/(?<!::)\bCollectCaveLoot\(\);/g)].length,1,'ground pickup is only invoked by player input');
assert.match(stone, /collector->pack\.magicStones\.push_back\(item\);\s*monster\.lootDropped = true;\s*return;/,
    'a stone deposited into the explorer pack cannot also become a ground drop');
const corpse = body(cpp, 'void PrototypeWorld::CollectCaveCorpse(');
assert.match(corpse, /!fits\(item\) \|\| !m_playerStats.AddEquipment\(gear.id, gear.durability\)/);
assert.match(corpse, /count && fits\(item\) && m_inventory.AddGoods\(entry.id, 1\)\)\s*\{\s*--count;/);
assert.match(body(cave, 'bool PrototypeWorld::LabyrinthKey('), /key == 'f'[\s\S]*?NearbyCaveCorpse\(m_player\)[\s\S]*?CollectCaveCorpse/);
const raider = body(cpp, 'bool PrototypeWorld::UpdateRaiderLoot(');
assert.match(raider, /if \(DistanceSquared[\s\S]*?!m_caveLayout\.ClearSight[\s\S]*?return true;[\s\S]*?source\.gear\.erase/);
const bagCode = body(read('SimpleGame/PlayerInventory.cpp'), 'unsigned PlayerInventory::AddGoods(');
const addGoods = new Function('count', 'quantity', 'limit',
    bagCode.slice(bagCode.indexOf('const unsigned added')).replace('const unsigned', 'const')
        .replace('(std::min)', 'Math.min').replace('TownGoods::StackLimit', 'limit')
        .replace('return added;', 'return [count, quantity - added];'));
const stackLimit = Number(read('SimpleGame/TownGoods.h').match(/StackLimit = (\d+)/)[1]);
const [fullBag, remaining] = addGoods(stackLimit - 1, 3, stackLimit);
assert.deepEqual([fullBag, remaining], [stackLimit, 2]);
assert.deepEqual(addGoods(fullBag, remaining, stackLimit), [stackLimit, 2]);
assert.deepEqual(addGoods(fullBag - 2, remaining, stackLimit), [stackLimit, 0]);
const monitor=read('SimpleGame/PrototypeMonitor.cpp');
assert.ok(monitor.includes('caveWaiting')&&monitor.includes('L"플레이어와 대화"')&&monitor.includes('L"대기"'));
assert.ok(!monitor.includes('explorer->kills')&&!monitor.includes('explorer->goal'));

// Use the production duration and rate table to model a deadline crossed mid-frame.
assert.match(cave, /MinutesPerDay = 24 \* 60/);
const expeditionHeader = read('SimpleGame/LabyrinthExpedition.h');
const duration = +expeditionHeader.match(/FirstFloorMinutes = (\d+) \* 60/)[1] * 60;
const forestDuration = +expeditionHeader.match(/SecondFloorMinutes = (\d+) \* 60/)[1] * 60;
const worldHeader = read('SimpleGame/PrototypeWorld.h');
const rates = worldHeader.match(/ClockRates\{([^}]+)\}/)[1].split(',').map(Number);
assert.equal(duration, 10080);
assert.equal(forestDuration, 14400);
assert.deepEqual(rates, [1, 5, 20, 60, 120, 240]);
for (const rate of rates) for (const floorDuration of [duration, forestDuration]) {
    const deadline = 410 + floorDuration;
    const step = 2 * rate / 30;
    assert.ok(Math.min(deadline, deadline - 2 * step + step) < deadline);
    assert.equal(Math.min(deadline, deadline - step / 2 + step), deadline);
}
const entryMinute = 410;
const forestEntry = entryMinute + 40 * 60;
const closesAt = (floor) => entryMinute + floor;
assert.equal(closesAt(forestDuration) - forestEntry, 200 * 60);
assert.equal(closesAt(duration) - forestEntry, 128 * 60);
const firstFloorOpen = (minute) => minute < closesAt(duration);
assert.equal(firstFloorOpen(closesAt(duration) - .001), true);
assert.equal(firstFloorOpen(closesAt(duration)), false);
assert.equal(closesAt(forestDuration) - closesAt(duration), 72 * 60);
assert.match(expeditionHeader, /return \(std::floor\(started \/ day\) \+ 1\) \* day \+ 12 \* 60/);
assert.equal((Math.floor(entryMinute / 1440) + 1) * 1440 + 12 * 60, 2160);
const update = body(world, 'void PrototypeWorld::Update(');
assert.match(update,/if \(m_districtWorld\)\s*\{\s*UpdatePlayerDistrict\(\);\s*UpdateNpcs\(dt\);\s*UpdateGuildInvestigations\(\);\s*UpdateCityGuards\(dt\);/);
assert.match(body(world,'void PrototypeWorld::UpdateSceneTransition('),/m_gameMinutes = m_lodgingWakeMinute;[\s\S]*?UpdateGuildInvestigations\(\)/);
const close = update.indexOf('BeginSceneTransition(SceneTransition::CaveReturn)');
assert.ok(update.includes('(std::min)(m_caveClosesAt, m_gameMinutes + NightMinutes(dt))'));
const deathAfterAilments = update.indexOf('if (ExpeditionFailed())', update.indexOf('UpdatePlayerAilments(dt)'));
assert.ok(deathAfterAilments >= 0 && deathAfterAilments < close);
assert.ok(close < update.indexOf('UpdateCaveMonsters(dt)'));
assert.match(body(cave, 'void PrototypeWorld::EnterCrystalCave('), /m_caveStartedAt = m_gameMinutes;\s*m_caveClosesAt = LabyrinthExpedition::ClosesAt/);
const floorChange = body(cave, 'void PrototypeWorld::ChangeCaveFloor(');
const firstAscentXp = Number(expeditionHeader.match(/FirstFloorAscentExperience = (\d+)/)[1]);
const grant = Function('ascending','m_reachedSecondFloor','m_playerExperience','FirstFloorAscentExperience',
    (floorChange.match(/if \(ascending && !m_reachedSecondFloor\)[\s\S]*?GainPlayerExperience\(LabyrinthExpedition::FirstFloorAscentExperience,[^;]+;/)[0]
        .replace(/GainPlayerExperience\(LabyrinthExpedition::FirstFloorAscentExperience,[^;]+;/,
            'm_playerExperience += FirstFloorAscentExperience;'))+'} return {m_reachedSecondFloor,m_playerExperience};');
assert.equal(firstAscentXp,2);
assert.deepEqual(grant(false,false,0,firstAscentXp),{m_reachedSecondFloor:false,m_playerExperience:0});
assert.deepEqual(grant(true,false,7,firstAscentXp),{m_reachedSecondFloor:true,m_playerExperience:9});
assert.deepEqual(grant(true,true,9,firstAscentXp),{m_reachedSecondFloor:true,m_playerExperience:9});
assert.match(floorChange,/if \(landing.size\(\) != travellers\)[\s\S]*?return;[\s\S]*?m_caveFloor = destinationFloor;[\s\S]*?GainPlayerExperience\(/);
assert.doesNotMatch(body(cave,'void PrototypeWorld::EnterCrystalCave('),/m_playerExperience|m_reachedSecondFloor/);
const progression = read('SimpleGame/PlayerProgression.h');
const thresholds = progression.match(/LevelThresholds\{([^}]+)\}/)[1].split(',').map(Number);
const step = source => Function('experience','LevelThresholds',source
    .replace('unsigned level','let level').replace('unsigned threshold : LevelThresholds','const threshold of LevelThresholds'));
const level = step(body(progression,'inline constexpr unsigned Level('));
const target = step(body(progression,'inline constexpr unsigned NextThreshold('));
assert.deepEqual(thresholds,[6,30,150]);
for (const [xp,current,next] of [[0,1,6],[5,1,6],[6,2,30],[29,2,30],[30,3,150],[149,3,150],[150,4,0],[151,4,0]]) {
    assert.equal(level(xp,thresholds),current);
    assert.equal(target(xp,thresholds),next);
}
const firstKillXP = Function('grade', body(progression,'inline constexpr unsigned FirstKillExperience(')
    .replace('static_cast<unsigned>(10 - grade)','10 - grade'));
assert.deepEqual([9,8,7,0,10].map(firstKillXP),[1,2,3,0,0]);
const gainExperience = body(cpp,'void PrototypeWorld::GainPlayerExperience(');
assert.match(gainExperience,/if \(!amount\) return;[\s\S]*?m_playerExperience \+= amount;[\s\S]*?\[경험치\][\s\S]*?if \(level==previous\) return;[\s\S]*?\[레벨업\]/);
assert.match(body(read('SimpleGame/PrototypeActors.cpp'),'void PrototypeWorld::ResetActors('),
    /m_playerStats.ResetPrototype\(\);\s*ApplyPlayerLevelStats\(\);/);
assert.match(floorChange, /FirstFloorOpen\(m_caveStartedAt,m_gameMinutes\)[\s\S]*?GenerateSecondFloor/);
assert.match(floorChange, /const int portalIndex = NearbyCavePortal\(\);[\s\S]*?destination\.layout\.Portals\(\)\[portalIndex\]/);
assert.match(body(cave,'int PrototypeWorld::NearbyCavePortal('), /for \(int i = 0; i < 4; \+\+i\)/);
for (const state of ['Layout', 'Monsters', 'Explorers', 'Loot', 'Traps', 'TrapGrid', 'RespawnCursor']) {
    assert.ok(floorChange.includes(`swap(m_cave${state},destination.`), state);
}
assert.match(floorChange, /npc.hp > 0 && !npc.hostile && \(npc.guildPartySlot \|\| npc.profile.identity == m_night.identity\)/);
assert.doesNotMatch(floorChange, /RefillSatiety|ResetCaveEssence\(|BeginExpedition|CreateCaveExplorers/);
assert.match(body(cave, 'void PrototypeWorld::UpdateCaveFloorClosure('), /for \(const ActorId portal : m_descentPortalActors\)\s*if \(portal\) m_sceneGraph.SetEnabled\(portal,false\)/);
const layoutSource = read('SimpleGame/CrystalCaveLayout.cpp');
const secondLayout = body(layoutSource,'void CrystalCaveLayout::GenerateSecondFloor(');
assert.match(secondLayout,/m_config.version = 5;\s*m_config.cells = 513;[^\n]*\s*m_config.cellSize = 3.f;/);
assert.match(secondLayout,/m_portals = \{\{\{0,-381\},\{381,0\},\{0,381\},\{-381,0\}\}\}/);
assert.match(secondLayout,/std::all_of\(m_portals.begin\(\),m_portals.end\(\)[\s\S]*?Walkable\(portal.x,portal.z,1.25f\)/);
const density = Function('p', 'Distance', body(layoutSource, 'float SecondFloorDensity(')
    .replace(/(\d+\.\d*|\.\d+)f\b/g, '$1').replace(/std::(abs|atan2|cos|sin|hypot)/g, 'Math.$1')
    .replace(/const float/g, 'const').replace('float density', 'let density')
    .replace(/struct Ridge \{ [^}]+\};\s*/, '')
    .replace(/constexpr Ridge ridges\[\] = \{(.*)\};/, (_, list) =>
        'const ridges = [' + list.replace(/\{([^}]+)\}/g, (_, values) => {
            const [x,z,radius] = values.split(',');
            return `{x:${x},z:${z},radius:${radius}}`;
        }) + '];')
    .replace('for (const auto &ridge : ridges)', 'for (const ridge of ridges)')
    .replace('(std::min)', 'Math.min'));
const surface = (x, z) => density({x,z}, p => Math.hypot(p.x,p.z));
for (const [x,z] of [[0,-381],[381,0],[0,381],[-381,0]])
    assert.ok(surface(x,z) > 10, 'portal approaches have clear ground');
for (const z of [-55,0,55])
    for (let x = 175; x <= 395; x += 3)
        assert.ok(surface(x,z) >= 3, `open east approach ${x}, ${z}`);
for (const [x,z] of [[295,-122],[350,110],[446,-12]])
    assert.ok(surface(x,z) < 0, 'each ridge stays solid');
for (const radius of [768, 960, 1536, 10_000, 30_000])
    for (const [x,z] of [[radius,0],[-radius,0],[0,radius],[0,-radius],[radius,-radius],[-radius,radius]])
        assert.ok(surface(x,z) > 3, 'walkable ground continues beyond the old map in every direction');
assert.match(body(layoutSource, 'float CrystalCaveLayout::Density('),
    /if \(m_config.secondFloor\)\s*return SecondFloorDensity\(Vertex\(x,z\)\);\s*if \(x < 0/);
assert.match(body(read('SimpleGame/PrototypeScene.cpp'),'void PrototypeWorld::DrawBackdrop('),
    /CaveFloor::SecondFloor[\s\S]*?SecondFloorRegion[\s\S]*?BlendColor/);
const stream = body(cave, 'void PrototypeWorld::UpdateSecondFloorPopulation(');
assert.match(stream, /fieldCellSize = 64.f;\s*constexpr int activeCells = 2;/);
assert.ok(stream.includes('CaveCell(m_player.x,0.f,fieldCellSize)') &&
          stream.includes('CaveCell(m_player.z,0.f,fieldCellSize)') &&
          stream.includes('CaveCell(trap.position.x,0.f,fieldCellSize)') &&
          stream.includes('CaveCell(trap.position.z,0.f,fieldCellSize)'));
assert.match(stream, /!wanted.count\(\*key\)[\s\S]*?site.members\[i-begin\];[\s\S]*?member.hp = monster.hp;\s*member.generation = monster.generation;\s*member.respawnMinute = monster.respawnMinute;/);
assert.match(stream, /SecondFloorPack\(region,seed\)[\s\S]*?const auto &member = site.members\[index\];[\s\S]*?MakeCaveMonster\(\{member.id,member.home,kind,9,site.members.front\(\).id\},\s*FieldPackMember\(pack,index\),true\)[\s\S]*?monster.fieldCell = key;\s*monster.generation = member.generation;[\s\S]*?monster.respawnMinute = member.respawnMinute;/);
assert.match(stream, /for \(size_t i = current; i < site.members.size\(\); \+\+i\)\s*appendMember\(i\);/);
assert.match(stream, /site.members.push_back\(\{home,m_nextFieldMonsterId\+\+\}\);\s*appendMember\(site.members.size\(\)-1\);/);
assert.match(stream, /m_fieldPopulationCenter == center && m_fieldPopulationDay == day/);
assert.match(stream, /respawnMinute > m_gameMinutes[\s\S]*?< 48.f[\s\S]*?std::any_of\(loaded.begin\(\)\+first,loaded.end\(\),busy\)/);
assert.match(stream, /!clearSite\(home,45.f\)[\s\S]*?SecondFloorRegion\(home\) != region[\s\S]*?!m_caveLayout.ClearWalk\(point,home,1.25f\)/);
assert.match(stream, /monster.groupBegin = first;\s*monster.groupEnd = loaded.size\(\);/);
assert.match(stream, /remap\[i\] = loaded.size\(\);\s*loaded.push_back[\s\S]*?fillPack\(\*key,site,anchor,[\s\S]*?setRange\(first,end-begin\);/);
assert.match(stream, /npc.attackTarget = remapIndex\(before\);[\s\S]*?loaded\[trap.owner\].sleepTrap = RegisterCaveTrap\(trap\);[\s\S]*?fillPack\(key,site,point,seed,first\);\s*setRange\(first,0\);\s*}\s*m_caveMonsters.swap\(loaded\)/);

const packCatalog = body(cave,'FieldPack SecondFloorPack(');
const packsByBiome = Object.fromEntries([...packCatalog.matchAll(/FieldPack (\w+)\[\] = \{([\s\S]*?)\};/g)]
    .map(([,biome,entries])=>[biome,[...entries.matchAll(/\{([^{}]+)\}/g)].map(([,row])=>{
        const [lead,firstDay='1',second=lead,third=lead,fourth=lead]=row.replaceAll('Visual::','').split(',').map(v=>v.trim());
        return {lead,firstDay:Number(firstDay),second,third,fourth};
    })]));
const selectPack = Function('biome','seed','catalog',packCatalog.slice(packCatalog.indexOf('switch'))
    .replaceAll('Region::GoblinForest',"'GoblinForest'").replaceAll('Region::BeastsLair',"'BeastsLair'")
    .replaceAll('Region::LandOfDead',"'LandOfDead'").replaceAll('Region::RockDesert',"'RockDesert'")
    .replace(/(north|east|south|west)\[seed % std::size\(\1\)\]/g,'catalog.$1[seed % catalog.$1.length]')
    .replace('return {Visual::Count};','return undefined;'));
const formPack = Function('pack','index',body(cave,'LabyrinthMonster FieldPackMember(')
    .replace('const LabyrinthMonster formation[] = {pack.lead,pack.second,pack.third,pack.fourth}',
        'const formation = [pack.lead,pack.second,pack.third,pack.fourth]')
    .replace('std::size(formation)','formation.length'));
const lineup = (pack,count)=>Array.from({length:count},(_,i)=>formPack(pack,i));
const packLimit = Number(header.match(/FieldPackLimit = (\d+)/)[1]);
const packSize = Function('day','firstDay','deathfiend','FieldPackLimit',body(header,'inline constexpr unsigned FieldPackSize(')
    .replace('const unsigned', 'const').replace('(std::max)(1u, day)', 'Math.max(1, day)')
    .replace('day / 2','Math.floor(day / 2)').replace('(Math.max(1, day) - 1) / 2','Math.floor((Math.max(1, day) - 1) / 2)')
    .replace('(std::min)','Math.min'));
for (const [biome,direction,allowed] of [
    ['GoblinForest','north',['Count,goblin_archer,goblin_swordsman']],
    ['BeastsLair','east',['Count,giant_blade_wolf','wall_mole','saber_tiger','werewolf','vulkar']],
    ['LandOfDead','south',['Count','skeleton','banshee','chimera_wolf','deathfiend']],
    ['RockDesert','west',['Count,corrupted_gnome','kobold,kobold_shieldbearer','stone_golem','megalith','sandman']]
]) {
    const observed=new Set();
    for (let seed=0;seed<packsByBiome[direction].length;seed++) {
        const pack=selectPack(biome,seed,packsByBiome), base=pack.firstDay;
        const deathfiend=pack.lead==='deathfiend';
        const sizes=Array.from({length:10},(_,i)=>packSize(i+1,base,deathfiend,packLimit));
        assert.deepEqual(sizes, deathfiend ? [1,2,2,3,3,4,4,5,5,6] :
            [base,base,base+1,base+1,base+2,base+2,base+3,base+3,base+4,base+4]);
        assert.ok(sizes.every(n=>n<=packLimit));
        const late=lineup(pack,sizes.at(-1));
        assert.deepEqual(late.slice(0,base),lineup(pack,base),'growth keeps existing slots and visual IDs');
        observed.add([...new Set(late)].sort().join(','));
    }
    assert.deepEqual([...observed].sort(),allowed.sort(),biome+' only shares a pack within each family');
}
assert.deepEqual(lineup(selectPack('GoblinForest',1234,packsByBiome),4),
    ['Count','Count','goblin_archer','goblin_swordsman']);
assert.equal(packSize(0,4,false,packLimit),4);
assert.equal(packSize(100,4,false,packLimit),8);
const gridCell = Function('coordinate', 'origin', 'size',
    body(cave,'int CaveCell(').replace('static_cast<int>(std::floor((coordinate-origin)/size))', 'Math.floor((coordinate-origin)/size)'));
for (const [coordinate,index] of [[-816.01,-2],[-816,-1],[-768.01,-1],[-768,0],[768,32],[3072,80]])
    assert.equal(gridCell(coordinate,-768,48),index);
for (const [coordinate,index] of [[-64.01,-2],[-64,-1],[-.01,-1],[0,0],[63.99,0],[64,1]])
    assert.equal(gridCell(coordinate,0,64),index);
assert.match(body(layoutSource, 'CrystalCaveLayout::MonsterPopulation('),
    /if \(m_config.secondFloor\)\s*return population;[\s\S]*?monster != Monster::Goblin \|\| population\[i\].id % 3 != 0/);
assert.doesNotMatch(body(cave, 'PrototypeWorld::MakeCaveMonsters('), /deathfiend|Monster::Ghoul/);
const caveMap = body(cave, 'void PrototypeWorld::DrawCaveMap(');
assert.match(caveMap, /SecondFloorExplored[\s\S]*?!m_secondFloorKnownPortals\[i\]/);
const portalMarkers = caveMap.slice(caveMap.indexOf('const bool descentOpen'),caveMap.indexOf('for (const auto &npc'));
assert.match(portalMarkers,/if \(!inside\(p,8\*u\)\) continue;[\s\S]*?closed = secondFloor && !descentOpen/);
assert.match(caveMap,/npc\.hp<=0 \|\| !inside\(p,8\*u\) \|\| \(!companion && !visible\(position\)\)/);
const clip = caveMap.match(/const auto inside = [^\n]+\{\s*return ([^;]+);/)[1];
const insideMap = Function('p','left','top','right','bottom','margin','return ' + clip);
for (const side of [450, 590, 950, 1310]) {
    const left = 80, top = 75;
    for (const [x, z] of [[.05,.5], [.95,.5], [.5,.05], [.5,.95]])
        assert.equal(insideMap({x:left+side*x, y:top+side*z},left,top,left+side,top+side,8),true);
    assert.equal(insideMap({x:left+side+1, y:top+side*.5},left,top,left+side,top+side,8),false);
}
assert.match(caveMap,/labelX = \(std::clamp\)\(p.x\+9\*u,left\+6\*u,right-labelWidth-6\*u\)/);
assert.match(caveMap,/if \(m_caveMapDirty\) BuildCaveMap\(center,meters\)/);
const terrainMap = body(cave,'void PrototypeWorld::BuildCaveMap(');
assert.match(terrainMap,/if \(secondFloor && !SecondFloorExplored\(x,z\)\) return -1;\s*const float density = m_caveLayout.Sample\(x,z\)/);
assert.match(terrainMap,/density <= 0.f\) return secondFloor \? MapRock : -1/);
assert.match(terrainMap,/secondFloor && CrystalCaveLayout::SecondFloorTrailDistance\(point\) < 6.f/);
assert.match(terrainMap,/terrain >= 0\)\s*m_caveMapSpans.push_back\(\{start,z,x-start,terrain\}\)/);
const mapKeys = body(cave,'bool PrototypeWorld::LabyrinthKey(');
assert.match(mapKeys,/SecondFloor \? 6.f : 1.f;[\s\S]*?m_caveMapCenter = \{m_player.x,m_player.z\}/);
assert.match(mapKeys,/if \(key == ' '\)\s*\{\s*m_caveMapCenter = \{m_player.x,m_player.z\}/);
assert.match(body(economy,'bool PrototypeWorld::EconomyScroll('),/if \(m_caveMapOpen\) return false;/);
assert.match(body(read('SimpleGame/SimpleGame.cpp'),'void KeyDown('),/\(lower == 'm' \|\| lower == 27\).*LabyrinthKey\(lower\)[\s\S]*?EconomyKey/);
const surveyBit = Function('x','z','TrapCell',body(cave,'std::pair<uint64_t,uint64_t> SurveyBit(')
    .replace(/(?:constexpr|const) int /g,'const ')
    .replace(/return \{(.+),uint64_t\{1\} << \((.+)\)\};/,'return [$1,1n << BigInt($2)];'));
const bitAt = (x,z) => surveyBit(x,z,(tx,tz) => `${tx},${tz}`);
assert.deepEqual(bitAt(0,0),['0,0',1n]);
assert.deepEqual(bitAt(-1,-1),['-1,-1',1n<<63n]);
assert.deepEqual(bitAt(-8,7),['-1,0',1n<<56n]);
assert.deepEqual(bitAt(-9,8),['-2,1',1n<<7n]);
const survey = body(cave,'void PrototypeWorld::DiscoverSecondFloor(');
assert.match(survey,/if \(m_secondFloorSurveyCenter != center\)[\s\S]*?dx\*dx \+ dz\*dz <= radius\*radius[\s\S]*?m_secondFloorSurveyTiles\[tile\] \|= bit/);
assert.match(survey,/!m_secondFloorKnownPortals\[i\][^\n]*<26.f &&\s*m_caveLayout.ClearSight/);
const monsterDecision = body(cave, 'void PrototypeWorld::ThinkCaveMonster(');
const judgment = read('SimpleGame/MonsterJudgment.h');
const jsRule = code => code.replace(/static_cast<float>\(\(std::max\)\(([^)]+)\)\)/g,'(std::max)($1)')
    .replace(/static_cast<float>\((\w+)\)/g,'$1').replaceAll('const float','const')
    .replace(/(\d+(?:\.\d*)?|\.\d+)f\b/g,'$1').replace('(std::clamp)((18. - secondsSinceLoss) / 12., 0., 1.)',
        'Math.min(1,Math.max(0,(18 - secondsSinceLoss) / 12))')
    .replace('(std::clamp)(loss + injury + pressure + state.experiencedDamage - support, 0., 100.)',
        'Math.min(100,Math.max(0,loss + injury + pressure + state.experiencedDamage - support))')
    .replaceAll('(std::max)','Math.max').replaceAll('(std::min)','Math.min').replace(/RetreatAction::(\w+)/g,"'$1'");
const lossThreat = Function('profile','originalGroupSize','observedDeaths',jsRule(body(judgment,'inline float LossThreat(')));
const evaluate = Function('state','profile','hp','maxHp','groupSize','observedDeaths','nearbyAllies','perceivedEnemies',
    'dangerKnown','elapsed','secondsSinceLoss','LossThreat',jsRule(body(judgment,'inline void Evaluate(')));
const retreat = Function('fleeingSeconds','enemySeen','enemyDistance','blocked','supported','distanceGained',
    jsRule(body(judgment,'inline RetreatAction DecideRetreat(')));
const [intelligence,fleeThreshold] = judgment.match(/Profiles\[\] = \{\{(\d+), (\d+)\}/).slice(1).map(Number);
const goblin = {intelligence,fleeThreshold};
const fear = (hp,experiencedDamage,foes,secondsSinceLoss=0) => {
    const state = {fear:0,estimatedThreat:0,experiencedDamage};
    evaluate(state,goblin,hp,60,4,2,2,foes,true,0,secondsSinceLoss,lossThreat);
    return state.fear;
};
assert.ok(fear(60,0,4)>=goblin.fleeThreshold,'can withdraw with two survivors against a larger party');
assert.ok(fear(60,0,1)<goblin.fleeThreshold,'holds ground with support against one foe');
assert.ok(fear(20,24,1)>=goblin.fleeThreshold,'injury and witnessed losses can trigger early withdrawal');
assert.ok(fear(60,0,4,18)<goblin.fleeThreshold,'old losses do not trigger endless withdrawal');
assert.equal(retreat(1,true,3,true,false,0),'Withdraw');
assert.equal(retreat(1.5,true,3,true,false,0),'Counter');
assert.equal(retreat(2.5,true,7,false,true,5),'Counter');
assert.equal(retreat(4.5,true,7,false,false,3),'Counter');
assert.equal(retreat(2.5,false,3,true,true,6),'Regroup','proximity alone does not permit counterattacks through walls');
assert.equal(retreat(4.5,false,12,false,false,3),'Regroup','withdrawal can end without a distant escape route');
assert.match(monsterDecision, /if \(retreating\)\s*UpdateCaveRetreat\(monster,sightBudget\);\s*else if \(!taunted && !lured && ThinkNightTarget/);
assert.match(body(cave,'void PrototypeWorld::UpdateCaveRetreat('),
    /--sightBudget;\s*if \(!CaveCombatSight\(monster.position,position\)\) return;[\s\S]*?monster.retreatReady = m_caveAiTime\+7.f;/);
assert.match(body(cave, 'bool UsesGnomeAmbush('),
    /^\s*return kind == CrystalCaveLayout::Monster::Gnome &&\s*\(visual == LabyrinthMonster::Count \|\| visual == LabyrinthMonster::corrupted_gnome\);\s*$/);
assert.match(monsterDecision, /else if \(gnomeAmbush\)[\s\S]*?distance <= 3.f \? State::Chase : State::Hidden/);
assert.match(monsterDecision, /else if \(monster.spawn.monster == Kind::Ghoul \|\| monster.spawn.monster == Kind::Gnome\)\s*\{\s*if \(noticed\)[\s\S]*?monster.state = State::Chase/);
assert.doesNotMatch(body(cave,'void PrototypeWorld::ClearCaveGeometry('),/m_secondFloorExploredChunks|m_secondFloorKnownPortals/);
assert.ok(!body(cave, 'bool PrototypeWorld::LabyrinthKey(').includes("key == 'r'"));
assert.match(body(read('SimpleGame/PrototypeScaleStudy.cpp'), 'void PrototypeWorld::ResetStudy('),
    /^\s*if \(m_crystalCave\)\s*return;/);
const returnTrip = body(cave, 'void PrototypeWorld::ReturnFromCrystalCave(');
assert.match(returnTrip,/if \(fromSecondFloor\)\s*m_survivedSecondFloor = true;/);
assert.doesNotMatch(returnTrip,/m_playerExperience|m_reachedSecondFloor/);
assert.match(returnTrip, /if \(npc.hp > 0\)\s*m_caveReturnees.push_back\(npc.profile\)/);
const returnScene = returnTrip.indexOf('SelectDistrictWorld(m_caveReturnDistrict)');
assert.ok(returnScene > returnTrip.indexOf('m_caveReturnees.push_back'));
assert.ok(returnScene < returnTrip.indexOf('m_inventory = inventory'));
assert.match(returnTrip, /SaveCaveExplorers\(m_inactiveCaveFloor->explorers\)[\s\S]*?CityReturnMinute\(m_caveStartedAt\)/);
assert.match(returnTrip, /std::stable_partition\(m_caveReturnees\.begin\(\), m_caveReturnees\.end\(\),[\s\S]*?\.relation\.metPlayer/);
const cityNpcs = read('SimpleGame/PrototypeNpcs.cpp');
assert.ok(cityNpcs.includes('ordinal < capacity + arrivals') && cityNpcs.includes('returned.identity == npc.identity'));
assert.match(cityNpcs, /ordinal < arrivals;\s*const size_t i = isArrival \? capacity \+ ordinal : ordinal - arrivals;/);
assert.match(cityNpcs, /Distance\(p, arrivalPosition\) < 2\.5f[\s\S]*?distance = Distance\(p, arrivalPosition\);/);
assert.match(read('SimpleGame/PrototypeDistrictWorld.cpp'), /district\.arrival = transform\(\{0, \.04f, PlazaArrivalDepth\}\)/);
assert.match(read('SimpleGame/PrototypeDistrictCore.cpp'), /returning \? PlazaArrivalDepth : core\.review\.z/);

const transition = body(world, 'void PrototypeWorld::UpdateSceneTransition(');
assert.match(transition, /previous < SceneFadeOut && m_sceneTransitionTime >= SceneFadeOut[\s\S]*?ReturnFromCrystalCave\(\)/);
assert.match(update, /if \(InSceneTransition\(\)\)\s*\{\s*UpdateSceneTransition\(dt\);\s*UpdateMonitor\(dt\);\s*return;/);
const timing = worldHeader.match(/SceneFadeOut = ([\d.]+)f, SceneReveal = ([\d.]+)f, SceneTransitionEnd = ([\d.]+)f/);
const [, fadeOut, reveal, end] = timing.map(Number);
assert.ok(0 < fadeOut && fadeOut < reveal && reveal < end);
for (const fps of [20, 30, 60, 144]) {
    let elapsed = 0, changes = 0;
    while (elapsed < end) {
        const previous = elapsed;
        elapsed += 1 / fps;
        if (previous < fadeOut && elapsed >= fadeOut) {
            assert.ok(elapsed < reveal, 'scene change happens during blackout');
            ++changes;
        }
    }
    assert.equal(changes, 1);
}
assert.match(read('SimpleGame/PrototypeScene.cpp'),
    /if \(InSceneTransition\(\)\)\s*\{\s*DrawSceneTransition\(\);\s*m_renderer\.Flush\(false\);\s*return;/);
const app = read('SimpleGame/SimpleGame.cpp').replace(/\r\n/g, '\n');
assert.match(body(app, 'void Tick(float dt)\n'),
    /if \(world->ExpeditionFailed\(\)\)[\s\S]*?citySave->Invalidate\(\)[\s\S]*?world\.reset\(\)[\s\S]*?TitleScreen::Mode::GameOver[\s\S]*?return;/);
assert.ok(body(economy, 'bool PrototypeWorld::EconomyClick(').includes('if (ClockButtonClick(x, y)) return true;'));
const hud = read('SimpleGame/PrototypeHud.cpp');
assert.match(body(hud, 'void PrototypeWorld::DrawHud('), /DrawCaveHud\(\);\s*DrawClockButton\(\)/);
assert.match(body(hud, 'void PrototypeWorld::DrawHud('), /DrawDistrictWorldHud\(\);\s*DrawClockButton\(\)/);
assert.match(body(hud, 'bool PrototypeWorld::ClockButtonClick('), /m_crystalCave \? m_caveClockSetting : m_cityClockSetting/);
assert.match(read('SimpleGame/PrototypeNpcMovement.cpp'),
    /if \(!m_npcPaused\)\s*m_gameMinutes \+= dt \* 2\.0 \* ClockRates\[m_cityClockSetting\]/);
assert.doesNotMatch(app, /SkipNpcTime|skipNpcTime/);

for(const path of ['SimpleGame/PrototypeCavePopulation.cpp','SimpleGame/CavePopulation.h','SimpleGame/PrototypeNpcInteraction.cpp',
 'SimpleGame/PrototypeWorld.h','SimpleGame/PrototypeMonitor.cpp','SimpleGame/WorldHistory.h']) {
 const text=read(path).replace(/\/\*[\s\S]*?\*\/|\/\/[^\r\n]*|(?:u8|[LuU])?"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,'');
 const stack=[],pairs={')':'(',']':'[','}':'{'};
 for(const c of text){if('([{'.includes(c))stack.push(c);else if(')]}'.includes(c))assert.equal(stack.pop(),pairs[c],path);}
 assert.equal(stack.length,0,path);
}
console.log('Cave population audit passed: 120-minute respawn/life keys, spatial buckets vs brute force, bounded waiting placement/protection, opt-in companion delegation, F/escape/LOS/native-actor dialogue, loot and monitor contracts. C++/game not executed.');
