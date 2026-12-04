'use strict';
const $ = id => document.getElementById(id);
const ui = {state:null, envelope:null, selected:null, tab:'npcs', page:0, session:null, lastEvent:0, missed:0};
const PAGE = 40;
const nightPhases=['동행','잠자리 준비','플레이어 수면 / NPC 경계','NPC 수면 / 플레이어 경계','위협 대응','교대'];
const kinds = {greeting:'이동 중 인사',small_talk:'잡담',expedition_talk:'원정 이야기',food_talk:'식사 이야기',facility_visit:'시설 방문',rumor_received:'최초 소식 수신',rumor_shared:'소문 전달',player_achievement:'플레이어 업적',player_misdeed:'플레이어 악행',expedition_result:'탐험대 결과',faction_change:'세력 변화'};
Object.assign(kinds,{money_talk:'수입·세금 이야기',equipment_talk:'무구 손질 이야기',supplies_talk:'원정 보급 이야기',companions_talk:'동료·원정대 이야기',training_talk:'전투 수련 이야기',tradition_talk:'동족·전통 이야기',faith_talk:'신전 신앙 이야기',arcane_talk:'술식 연구 이야기',materials_talk:'제작·재료 이야기',spirits_talk:'정령·세계수 이야기',soulbeast_talk:'영혼수 전승 이야기',trade_talk:'거래·시세 이야기',exploration_talk:'미궁 정보 이야기'});
const origins = {guild_combat_report:'길드 전과 보고',confirmed_crime:'확인된 범죄 사건',labyrinth_victim:'미궁 피해자 증언',labyrinth_witness:'미궁 목격자 증언',expedition_status_change:'탐험대 상태 변경',faction_influence_change:'세력 영향력 변경'};
function node(tag, text, cls) { const n=document.createElement(tag); if(text!==undefined)n.textContent=String(text); if(cls)n.className=cls; return n; }
function empty(container,text) { container.replaceChildren(node('p',text,'muted')); }
function name(id) { return ui.state?.npcs.find(n=>n.id===id)?.name || (id==='0'?'외부/초기 출처':`ID ${id}`); }
function select(id) { ui.selected=id; renderNpcs(); renderDetail(); drawMap(); }
function number(value) { return value===null||value===undefined?'미집계':Number(value).toLocaleString('ko-KR'); }
function sec(value) { return `${Number(value).toFixed(1)}초`; }
function options(id,values,label) { const s=$(id),old=s.value; const list=[node('option',label)];list[0].value=''; for(const v of values){const o=node('option',v);o.value=v;list.push(o);}s.replaceChildren(...list);s.value=values.includes(old)?old:''; }
function filtered() { if(!ui.state)return []; const q=$('search').value.trim().toLowerCase();return ui.state.npcs.filter(n=>(!q||`${n.name} ${n.id} ${n.action} ${n.rumors.map(k=>'#'+k.id).join(' ')}`.toLowerCase().includes(q))&&(!$('race').value||n.race===$('race').value)&&(!$('job').value||n.job===$('job').value)&&(!$('parcel').value||String(n.parcel)===$('parcel').value)&&(!$('active').checked||n.active)); }
function renderNpcs() {
 if(!ui.state)return;const all=filtered();ui.page=Math.min(ui.page,Math.max(0,Math.ceil(all.length/PAGE)-1));const rows=[];
 for(const n of all.slice(ui.page*PAGE,(ui.page+1)*PAGE)){const tr=node('tr');if(n.id===ui.selected)tr.className='selected';const td=node('td'),b=node('button',n.name,'name-btn');b.onclick=()=>select(n.id);td.append(b,node('small',n.id));tr.append(td,node('td',`${n.race} · ${n.job}`),node('td',n.parcel),node('td',n.action));rows.push(tr);}
 $('npc-rows').replaceChildren(...rows);$('result-count').textContent=`검색 ${all.length}명 / 생성 ${ui.state.npcs.length}명`;$('page').textContent=`${ui.page+1} / ${Math.max(1,Math.ceil(all.length/PAGE))}`;$('prev').disabled=ui.page===0;$('next').disabled=(ui.page+1)*PAGE>=all.length;
}
function renderDetail() {
 if(!ui.state)return;const n=ui.state.npcs.find(n=>n.id===ui.selected),box=$('detail');if(!n){empty(box,'목록에서 이름을 선택하세요.');return;}
 const title=node('h3',n.name),info=node('p',n.id,'muted'),dl=node('dl');
 for(const [k,v]of [['종족 / 성별',`${n.race} / ${n.sex}`],['직업',n.job],['성격 / 관심사',`${n.personality} / ${n.interest}`],['블록 / 상태',`${n.parcel} / ${n.action}`],['위치',`X ${n.position.x.toFixed(1)} / Z ${n.position.z.toFixed(1)}`],['목적지',n.goal?`${n.destination} · X ${n.goal.x.toFixed(1)} / Z ${n.goal.z.toFixed(1)}`:'이동 목적지 없음'],['대화 상대',n.partnerId?name(n.partnerId):'없음']])dl.append(node('dt',k),node('dd',v));
 if(n.combatRole)dl.append(node('dt','전투 역할'),node('dd',n.combatRole));
 if(n.fieldDuty)dl.append(node('dt','탐사 역할'),node('dd',n.fieldDuty));
 if(n.combatTalent)dl.append(node('dt','전투 기술'),node('dd',n.combatTalent));
 if(n.casting)dl.append(node('dt','시전 중'),node('dd',n.casting));
 if(n.combatTalent&&Number.isFinite(n.combatReserve))dl.append(node('dt','전투 자원'),node('dd',`${n.combatReserve} / 100`));
 if(Number.isFinite(n.hp))dl.append(node('dt','HP'),node('dd',`${n.hp} / ${n.maxHp}`));
 if(Number.isFinite(n.hp)&&!n.caveWaiting&&!n.night)for(const [k,v]of [['미궁 처치',`${n.kills}마리`],['수거한 마석',`${n.farmedStones}개 · 감정가 합계 ${n.farmedValue} 스톤`]])dl.append(node('dt',k),node('dd',v));
 if(n.night){
  const night=n.night;
  const turns=Number.isFinite(night.requiredTurns)?`수면 나 ${night.playerTurns}/${night.requiredTurns} · 동료 ${night.npcTurns}/${night.requiredTurns}`:`만료 ${number(night.expires)}게임분`;
  const rest=night.contracted||night.guildRest
   ? `${night.awaitingAgreement?'휴식 중단 / 재합의 필요':nightPhases[night.phase]} · ${turns} · 교대 잔여 ${number(night.shiftRemaining)}분`
   : '미계약';
  for(const [k,v]of [[night.guildRest?'파티 휴식':'밤친구',rest],['호감 / 신뢰',`${night.affection} / ${night.trust}`],
   ['NPC 기력',`${number(night.stamina)} / ${night.maxStamina}`],['수락 평가',`${number(night.acceptanceScore)} · 재제안 시각 ${number(night.rejectedUntil)}`],
   ['개발용 숨김 정보',`약탈 의도 ${night.malicious?'있음':'없음'} · 배신 예약 ${!!night.betrayalPending} · 습격 예약 ${!!night.ambushPending}`]])
   dl.append(node('dt',k),node('dd',v));
 }
 const children=[title,info,dl];if(n.speech)children.push(node('p',n.speech,'speech'));children.push(node('h4','알고 있는 소문'));const ul=node('ul');for(const k of n.rumors){const r=ui.state.rumors.find(r=>r.id===k.id);ul.append(node('li',`#${k.id} ${r?.text||'기록 없음'} — 출처 ${name(k.sourceId)}, ${k.hops}단계, ${sec(k.learned)}`));}if(!n.rumors.length)ul.append(node('li','현재 유효한 소문 없음'));children.push(ul);box.replaceChildren(...children);
}
function renderEvents() {
 if(!ui.state)return;const q=$('event-search').value.trim().toLowerCase(),kind=$('event-kind').value;const events=ui.state.events.filter(e=>(!kind||e.kind===kind)&&(!q||`${e.text} ${e.parcel}`.toLowerCase().includes(q))).slice().reverse();
 const rows=events.map(e=>{const row=node('article',undefined,'event');row.append(node('time',`#${e.sequence} · ${sec(e.at)} · ${e.parcel}블록`));const text=node('div');text.append(node('strong',kinds[e.kind]||e.kind),node('p',e.text));row.append(text);return row;});
 if(!kind)for(const e of (ui.state.nightEvents||[]).slice().reverse()){if(q&&!`${e.text} ${name(e.npc)}`.toLowerCase().includes(q))continue;const row=node('article',undefined,'event');row.append(node('time',`밤친구 #${e.sequence} · 게임 ${number(e.minute)}분`),node('strong',name(e.npc)),node('p',e.text));rows.unshift(row);}
 $('events').replaceChildren(...rows);if(!rows.length)empty($('events'),'선택 조건에 해당하는 사건이 아직 없습니다.');
 $('event-window').textContent=`보관 #${ui.state.eventWindow.first}~${ui.state.eventWindow.last}${ui.missed?` · 관측 사이 누락 ${ui.missed}건`:''}`;
}
function renderRumors() {
 if(!ui.state)return;
 const rows=ui.state.rumors.map(r=>{
  const card=node('article',undefined,`rumor${r.expired?' expired':''}`);
  const holders=ui.state.npcs.filter(n=>n.rumors.some(k=>k.id===r.id));
  card.append(node('span',kinds[r.kind]||'구버전 소문 · 재빌드 필요','chip'),node('h3',`#${r.id} ${r.text}`),node('p',`${r.expired?'기간 만료 · ':''}현재 보유 ${holders.length}명 / 누적 전달 ${r.transfers}회`,'muted'));
  card.append(node('p',`원인 사건 #${r.causeId||'—'} · ${origins[r.origin]||r.origin}`,'hint'));
  if(holders.length)card.append(node('p',`보유자: ${holders.slice(0,8).map(n=>n.name).join(', ')}${holders.length>8?' 외 '+(holders.length-8)+'명':''}`,'hint'));
  if(r.reporterIds?.length)card.append(node('p',`직접 출처: ${r.reporterIds.map(name).join(', ')}`,'hint'));
  else if(r.sourceId!=='0')card.append(node('p',`최초 소식 수신자: ${name(r.sourceId)}`,'hint'));
  if(r.reputationRecipients)card.append(node('p',`평판 반영 ${r.reputationRecipients}명`,'hint'));
  const ol=node('ol');
  for(const e of ui.state.events.filter(e=>e.rumorId===r.id))ol.append(node('li',`${sec(e.at)} · ${e.kind==='rumor_received'?`${name(e.firstId)} · 최초 수신`:`${name(e.firstId)} → ${name(e.secondId)}`}`));
  if(!ol.children.length)ol.append(node('li','최근 보관 범위에 전달 기록 없음'));
  card.append(ol);return card;
 });
 $('rumors').replaceChildren(...rows);
 if(!rows.length)empty($('rumors'),'발생한 소문이 없습니다. 길드 전과 보고, 미궁 생존자 증언, 실제 세계 사건에서 소문이 시작됩니다.');
 const events=(ui.state.worldEvents||[]).slice().reverse().map(e=>{
  const row=node('article',undefined,'event');row.append(node('time',`사건 #${e.id} · ${sec(e.at)}`));
  const body=node('div');body.append(node('strong',kinds[e.kind]||e.kind),node('p',e.text),node('span',origins[e.origin]||e.origin,'muted'));row.append(body);return row;
 });
 $('world-events').replaceChildren(...events);
 if(!events.length)empty($('world-events'),'확정된 주요 사건 없음. 자동으로 가상의 실종·세력 변화를 생성하지 않습니다.');
}
function drawMap() {
 const canvas=$('map'),ctx=canvas.getContext('2d');ctx.clearRect(0,0,canvas.width,canvas.height);if(!ui.state?.npcs.length){ctx.fillStyle='#9caeae';ctx.font='14px sans-serif';ctx.fillText('현재 장면에 NPC 데이터가 없습니다.',25,45);return;}
 const all=ui.state.npcs,selected=all.find(n=>n.id===ui.selected);let minX=Infinity,maxX=-Infinity,minZ=Infinity,maxZ=-Infinity;for(const n of all){minX=Math.min(minX,n.position.x);maxX=Math.max(maxX,n.position.x);minZ=Math.min(minZ,n.position.z);maxZ=Math.max(maxZ,n.position.z);}const scale=Math.min((canvas.width-40)/Math.max(1,maxX-minX),(canvas.height-40)/Math.max(1,maxZ-minZ));const pos=p=>[canvas.width/2+(p.x-(minX+maxX)/2)*scale,canvas.height/2+(p.z-(minZ+maxZ)/2)*scale];
 for(const n of all){const[x,y]=pos(n.position);ctx.beginPath();ctx.arc(x,y,n.active?2.7:1.4,0,Math.PI*2);ctx.fillStyle=n.active?'#82d4b6':'#4c6067';ctx.fill();}if(selected){const[x,y]=pos(selected.position);ctx.strokeStyle='#e9be79';ctx.lineWidth=2;ctx.beginPath();ctx.arc(x,y,6,0,Math.PI*2);ctx.stroke();if(selected.goal){const[a,b]=pos(selected.goal);ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(a,b);ctx.stroke();}}
}
function render() {
 const s=ui.state;if(!s)return;const pairs=s.npcs.filter(n=>n.active&&n.partnerId).length/2;const items=[['생성 NPC',s.npcGenerated,`활성 ${s.npcActive} · 생활 ${s.npcSimulated} / 고정 모델 ${s.npcAuthored}`],['살아 있는 몬스터',s.monsters.alive,`생성 ${number(s.monsters.generated)} · 활성 ${number(s.monsters.active)}`],['진행 중 상호작용',pairs,'대화·이동 중 인사 쌍'],['기록된 사건',s.eventWindow.last,`최근 ${s.events.length}건 보관`],['소문 전달',s.rumors.reduce((n,r)=>n+r.transfers,0),`등록 소문 ${s.rumors.length}개`],['플레이어 명성',s.player?.fame,s.player?`처치 ${s.player.kills} / 보고 ${s.player.reportedKills} · 보고 단위 ${s.player.rumorThreshold}`:''],['플레이어 악명',s.player?.infamy,s.player?`확정 악행 ${s.player.confirmedMisdeeds}건`:'']];
 $('cards').replaceChildren(...items.map(([label,value,hint])=>{const c=node('article',undefined,'card');c.append(node('p',label),node('strong',number(value)),node('span',hint));return c;}));$('coverage').textContent=s.mode==='city'?`${s.district}구역 / 현재 생성 범위`:s.mode==='cave'?'수정동굴':'외형 검토 장면';
 $('districts').replaceChildren(...s.districts.map(d=>node('span',`${d.id}구역 · ${d.sampled?`${d.mood} · 생성 ${d.npcGenerated} / 활성 ${d.npcActive}명`:'미집계'}`,'chip')));$('regions').replaceChildren(...s.regions.map(r=>{const tr=node('tr');for(const v of [r.parcel,r.mood,`${number(r.npcGenerated)} / ${r.npcActive}`,`${r.moving} / ${r.visiting}`,r.pairs,`${r.staffPlaced} / ${r.staffRequired}`])tr.append(node('td',v));return tr;}));
 const unique=key=>[...new Set(s.npcs.map(n=>String(n[key])))].sort((a,b)=>a.localeCompare(b,'ko',{numeric:true}));options('race',unique('race'),'모든 종족');options('job',unique('job'),'모든 직업');options('parcel',unique('parcel'),'모든 블록');
 const caveArea=['고블린 숲','짐승의 소굴','망자의 땅','바위 사막'][s.caveRegion];
 const minute=Math.floor(s.gameMinutes)%1440;$('clock').textContent=`${s.mode==='cave'?(s.caveFloor===2?`2층 ${caveArea||'미궁'}`:'1층 수정동굴'):`${s.district}구역`} · ${String(Math.floor(minute/60)).padStart(2,'0')}:${String(minute%60).padStart(2,'0')} · ${s.paused?'NPC 정지':'진행'} · 스냅샷 #${s.sequence}`;
 $('performance').textContent=`NPC 갱신 ${s.performance.npcUpdateMs.toFixed(2)}ms / 직전 JSON 생성 ${s.performance.previousExportMs.toFixed(2)}ms / 경로 ${s.performance.paths} · 사회 검사 ${s.performance.socialChecks}`;
 renderNpcs();renderDetail();if(ui.tab==='events')renderEvents();if(ui.tab==='rumors')renderRumors();drawMap();$('download').disabled=false;
}
async function poll(){try{const response=await fetch('/api/state',{cache:'no-store',signal:AbortSignal.timeout(4000)});if(!response.ok)throw new Error(`HTTP ${response.status}`);const envelope=await response.json();ui.envelope=envelope;if(!envelope.available){$('connection').textContent='게임 JSON 대기';$('notice').textContent=envelope.message;return;}const s=envelope.state;if(ui.session!==s.session){ui.session=s.session;ui.selected=null;ui.lastEvent=0;ui.missed=0;}if(ui.lastEvent&&s.eventWindow.first>ui.lastEvent+1)ui.missed+=s.eventWindow.first-ui.lastEvent-1;ui.lastEvent=s.eventWindow.last;ui.state=s;$('connection').textContent=envelope.stale?`갱신 지연 · ${envelope.ageSeconds}초 전`:'게임 연결됨 · JSON 수신 중';$('notice').textContent=envelope.stale?'게임이 종료·중단되었거나 내보내기가 지연됐습니다. 아래는 마지막 수신 상태입니다.':`현재 장면의 생성 데이터만 표시합니다. 미생성 지역·다른 장면의 몬스터는 미집계입니다. ${envelope.dataFile}`;render();}catch(error){$('connection').textContent='로컬 서버 연결 끊김';$('notice').textContent=`서버 실행 여부를 확인하세요. 마지막 화면은 실시간 상태가 아닐 수 있습니다. ${error.message}`;}finally{setTimeout(poll,document.hidden?5000:1000);}}
const interactionOptions=[node('option','모든 종류')];interactionOptions[0].value='';
for(const [key,label] of Object.entries(kinds).filter(([key])=>key==='greeting'||key.endsWith('_talk')||key==='facility_visit'||key.startsWith('rumor_'))){const option=node('option',label);option.value=key;interactionOptions.push(option);}
$('event-kind').replaceChildren(...interactionOptions);
for(const id of ['search','race','job','parcel','active'])$(id).addEventListener('input',()=>{ui.page=0;renderNpcs();});for(const id of ['event-search','event-kind'])$(id).addEventListener('input',renderEvents);$('prev').onclick=()=>{ui.page--;renderNpcs();};$('next').onclick=()=>{ui.page++;renderNpcs();};
document.querySelectorAll('[data-tab]').forEach(b=>b.onclick=()=>{ui.tab=b.dataset.tab;document.querySelectorAll('[data-tab]').forEach(x=>x.setAttribute('aria-pressed',String(x===b)));for(const id of ['npcs','events','rumors'])$('tab-'+id).hidden=id!==ui.tab;if(ui.tab==='events')renderEvents();if(ui.tab==='rumors')renderRumors();});
$('download').onclick=()=>{if(!ui.state)return;const url=URL.createObjectURL(new Blob([JSON.stringify(ui.state,null,2)],{type:'application/json'}));const link=node('a');link.href=url;link.download=`world-${ui.state.session}-${ui.state.sequence}.json`;link.click();setTimeout(()=>URL.revokeObjectURL(url),1000);};
poll();
