// Node-only DOM stub: checks dashboard rendering without launching the game/browser.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
class Element {
 constructor(tag) { this.tag=tag;this.children=[];this.textContent=''; }
 append(...children) { this.children.push(...children); }
 replaceChildren(...children) { this.children=[...children]; }
 addEventListener() {}
}
const elements=new Map();
const document={getElementById:id=>{if(!elements.has(id))elements.set(id,new Element(id));return elements.get(id);},createElement:tag=>new Element(tag),querySelectorAll:()=>[]};
const context=vm.createContext({document,console});
const source=fs.readFileSync(path.join(__dirname,'../Tools/NpcMonitor/dist/app.js'),'utf8');
assert.match(source,/poll\(\);\s*$/);
vm.runInContext(source.replace(/poll\(\);\s*$/,''),context); // Suppress network polling, not rendering logic.
assert.ok(elements.get('event-kind').children.some(option=>option.value==='arcane_talk'&&option.textContent==='술식 연구 이야기'));
assert.ok(elements.get('event-kind').children.some(option=>option.value==='tradition_talk'));
assert.ok(elements.get('event-kind').children.some(option=>option.value==='rumor_received'));
assert.ok(!elements.get('event-kind').children.some(option=>option.value==='player_achievement')); // Major events have their own list.
const text=element=>[element.textContent,...element.children.map(text)].join(' ');
context.fixture={npcs:[],rumors:[],events:[],worldEvents:[]};
vm.runInContext('ui.state=fixture;renderRumors();',context);
assert.match(text(elements.get('rumors')),/발생한 소문이 없습니다/);
assert.match(text(elements.get('world-events')),/확정된 주요 사건 없음/);
const literal='<img src=x onerror=alert(1)>';
context.fixture={
 npcs:[{id:'10',name:'수신자',rumors:[{id:1}]}],
 rumors:[{id:1,kind:'player_achievement',origin:'guild_combat_report',causeId:'100',text:literal,sourceId:'10',transfers:1,expired:false}],
 events:[{rumorId:1,kind:'rumor_received',firstId:'10',secondId:'0',at:1},{rumorId:1,kind:'rumor_shared',firstId:'10',secondId:'20',at:2}],
 worldEvents:[{id:'100',kind:'player_achievement',origin:'guild_combat_report',text:literal,at:1}]
};
vm.runInContext('ui.state=fixture;renderRumors();',context);
const rendered=text(elements.get('rumors'));
assert.match(rendered,/플레이어 업적/);
assert.match(rendered,/원인 사건 #100/);
assert.match(rendered,/최초 수신/);
assert.ok(rendered.includes(literal));
const allTags=element=>[element.tag,...element.children.flatMap(allTags)];
assert.ok(!allTags(elements.get('rumors')).includes('img')); // Received text is never interpreted as markup.
assert.match(text(elements.get('world-events')),/길드 전과 보고/);
context.fixture.npcs.push({id:'20',name:'목격자',rumors:[{id:1}]});
Object.assign(context.fixture.rumors[0],{kind:'player_misdeed',origin:'labyrinth_victim',reporterIds:['10','20'],reputationRecipients:3});
vm.runInContext('renderRumors();',context);
assert.match(text(elements.get('rumors')),/미궁 피해자 증언.*직접 출처: 수신자, 목격자.*평판 반영 3명/);
delete context.fixture.worldEvents; // Additive schema remains safe with an older snapshot.
vm.runInContext('ui.state=fixture;renderRumors();',context);
assert.match(text(elements.get('world-events')),/확정된 주요 사건 없음/);
context.fixture={events:[{sequence:1,kind:'soulbeast_talk',text:'전승 이야기',parcel:1,at:1}],eventWindow:{first:1,last:1}};
elements.get('event-kind').value='soulbeast_talk';elements.get('event-search').value='';
vm.runInContext('ui.state=fixture;renderEvents();',context);
assert.match(text(elements.get('events')),/영혼수 전승 이야기/);
context.fixture={npcs:[{id:'cave',name:'탐험가',race:'인간',sex:'남성',job:'탐험가',combatRole:'원거리 전투',personality:'실용적',interest:'무구',
 parcel:0,action:'사냥 이동',position:{x:0,z:1},goal:null,rumors:[],hp:100,maxHp:160,kills:3,farmedStones:2,farmedValue:40}]};
vm.runInContext("ui.state=fixture;ui.selected='cave';renderDetail();",context);
assert.match(text(elements.get('detail')),/100 \/ 160/);
assert.match(text(elements.get('detail')),/전투 역할 원거리 전투/);
assert.match(text(elements.get('detail')),/3마리/);
assert.match(text(elements.get('detail')),/2개 · 감정가 합계 40 스톤/);
context.fixture.npcs[0].caveWaiting=true;
context.fixture.npcs[0].action='대기';
vm.runInContext("ui.state=fixture;renderDetail();",context);
assert.match(text(elements.get('detail')),/100 \/ 160/);
assert.ok(!text(elements.get('detail')).includes('수거한 마석'));
console.log('Monitor rumor/explorer UI tests passed (DOM stub; not browser visual QA).');
context.fixture.npcs[0].caveWaiting=false;
context.fixture.npcs[0].night={contracted:true,phase:3,playerTurns:1,npcTurns:0,requiredTurns:2,shiftRemaining:60,affection:2,trust:45,
 stamina:80,maxStamina:120,acceptanceScore:53,rejectedUntil:-1,malicious:false,betrayalPending:false,ambushPending:true};
vm.runInContext("ui.state=fixture;renderDetail();",context);
assert.match(text(elements.get('detail')),/NPC 수면 \/ 플레이어 경계/);
assert.match(text(elements.get('detail')),/2 \/ 45/);
assert.match(text(elements.get('detail')),/80 \/ 120/);
assert.match(text(elements.get('detail')),/수면 나 1\/2 · 동료 0\/2/);
context.fixture.npcs[0].night.awaitingAgreement=true;
vm.runInContext('renderDetail();',context);
assert.match(text(elements.get('detail')),/재합의 필요/);
assert.ok(!text(elements.get('detail')).includes('수거한 마석'));
context.fixture.events=[];context.fixture.nightEvents=[{sequence:1,minute:120,npc:'cave',text:'교대 완료'}];
context.fixture.eventWindow={first:0,last:0};
vm.runInContext("$('event-search').value='';$('event-kind').value='';renderEvents();",context);
assert.match(text(elements.get('events')),/교대 완료/);
