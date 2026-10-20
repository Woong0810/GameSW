// Audits actual C++ policy TABLE DATA and selection order, without compiling or running the game.
'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const root=path.join(__dirname,'..');
const header=fs.readFileSync(path.join(root,'SimpleGame/NpcSimulation.h'),'utf8');
const source=fs.readFileSync(path.join(root,'SimpleGame/NpcSimulation.cpp'),'utf8');
function names(name){const match=header.match(new RegExp(`enum class ${name}\\s*\\{([^}]+)\\}`));assert.ok(match);return match[1].split(',').map(s=>s.trim()).filter(s=>s&&s!=='Count');}
const interests=names('NpcInterest'),personalities=names('NpcPersonality'),races=names('NpcRace');
assert.equal(interests.length,16);assert.equal(personalities.length,12);assert.equal(races.length,5);
function table(name,rows){const match=source.match(new RegExp(`constexpr unsigned ${name}\\[\\]\\[[^\\n]+\\] = \\{([\\s\\S]*?)\\};`));assert.ok(match,`missing ${name}`);const clean=match[1].replace(/\/\/[^\n]*/g,'');const data=[...clean.matchAll(/\{([\d,\s]+)\}/g)].map(m=>m[1].split(',').map(Number));assert.equal(data.length,rows);for(const row of data)assert.equal(row.length,interests.length);return data;}
const raceTable=table('RaceInterests',5),affinities=table('PersonalityInterests',12);
const report=fs.readFileSync(path.join(root,'NPC_INTEREST_RULES.md'),'utf8');
const reportBlock=report.match(/```text\s*\n열:[^\n]*\n([\s\S]*?)```/);assert.ok(reportBlock,'review report matrix missing');
const reportRows=reportBlock[1].trim().split('\n').map(line=>(line.match(/\b[0-4]\b/g)||[]).map(Number));
assert.deepEqual(reportRows,affinities,'human review report must exactly match C++ policy data');
const everyday=['Shopping','Food','Leisure','Earnings','Trade'];
const expedition=['Equipment','Supplies','Fellowship','Training','Materials','Exploration'];
const expected={Human:[...everyday,...expedition,'Faith','Arcane'],Barbarian:['Equipment','Fellowship','Training','Food','Tradition'],Dwarf:[...expedition,'Tradition','Earnings','Trade'],Elf:[...everyday,...expedition,'Spirits'],Beastman:[...everyday,...expedition,'SoulBeasts']};
for(const[r,race]of races.entries())for(const[i,interest]of interests.entries())assert.equal(raceTable[r][i],Number(expected[race].includes(interest)),`${race}/${interest}`);
assert.deepEqual(races.map((_,r)=>raceTable[r].reduce((a,b)=>a+b,0)),[13,5,9,12,12]);
const zeros={Bold:['Shopping','Earnings','Leisure','Trade'],Suspicious:['Fellowship'],Ambitious:['Shopping','Leisure'],Proud:['Shopping','Leisure']};
const preferred={Sociable:['Fellowship'],Reserved:[],Curious:['Arcane','Materials','Exploration','Spirits','SoulBeasts'],Practical:['Equipment','Supplies','Earnings','Materials','Trade'],Bold:['Food','Fellowship','Training'],Cautious:['Equipment','Supplies','Exploration'],Suspicious:['Supplies','Earnings','Exploration'],Loyal:['Fellowship','Tradition'],Ambitious:['Equipment','Arcane','Earnings','Training','Trade','Exploration'],Frugal:['Shopping','Equipment','Supplies','Earnings','Materials','Trade'],Meticulous:['Equipment','Arcane','Supplies','Materials','Trade','Exploration'],Proud:['Equipment','Arcane','Training','Tradition','Spirits','SoulBeasts']};
for(const[p,personality]of personalities.entries()){
 const row=affinities[p];assert.ok(row.every(n=>Number.isInteger(n)&&n>=0&&n<=4));
 assert.deepEqual(interests.filter((_,i)=>!row[i]).sort(),(zeros[personality]||[]).slice().sort(),`${personality} exclusions`);
 assert.deepEqual(interests.filter((_,i)=>row[i]===4).sort(),preferred[personality].slice().sort(),`${personality} preferences`);
}
let combinations=0;
for(const[r,race]of races.entries())for(const[p,personality]of personalities.entries())for(const job of ['Explorer','Mage','Other']){
 const candidates=interests.filter((interest,i)=>raceTable[r][i]&&affinities[p][i]&&(interest!=='Arcane'||job==='Mage')&&(!['Training','Exploration'].includes(interest)||job==='Explorer'));
 assert.ok(candidates.length,`${race}/${personality}/${job} has no candidates`);
 if(job!=='Mage')assert.ok(!candidates.includes('Arcane'));
 if(job!=='Explorer')assert.ok(!candidates.includes('Training')&&!candidates.includes('Exploration'));
 if(race==='Barbarian')assert.ok(candidates.every(i=>expected.Barbarian.includes(i)));
 combinations+=interests.length;
}
const configure=source.slice(source.indexOf('void NpcSimulation::ConfigureStreetLife'),source.indexOf('unsigned NpcSimulation::PersonalityWeight'));
const allowed=source.slice(source.indexOf('bool NpcSimulation::InterestAllowed'),source.indexOf('unsigned NpcSimulation::InterestAffinity'));
assert.match(allowed,/interest == NpcInterest::Training \|\| interest == NpcInterest::Exploration/);
assert.match(allowed,/npc\.occupation != NpcOccupation::Explorer\) return false/);
assert.ok(configure.indexOf('npc.personality =')<configure.indexOf('interests[i] = InterestWeight'));
assert.ok(configure.indexOf('interests[i] = InterestWeight')<configure.indexOf('npc.interest ='));
assert.ok(configure.includes('if (!total) return weights.size()'));
const weight=source.slice(source.indexOf('unsigned NpcSimulation::InterestWeight'),source.indexOf('bool NpcSimulation::CanVisit'));
assert.ok(weight.indexOf('if (!InterestAllowed')<weight.indexOf('switch (npc.occupation)'));
assert.ok(weight.indexOf('if (!affinity)')<weight.indexOf('switch (npc.occupation)'));
assert.ok(weight.includes('return w * affinity'));
console.log(`NPC interest table audit passed: exact race pools, 12x16 affinity matrix, ${combinations} candidate cells and selection order (not C++ execution).`);
