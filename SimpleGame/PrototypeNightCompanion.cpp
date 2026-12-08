#include "stdafx.h"
#include "PrototypeWorld.h"
#include "UiAssets.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <utility>

namespace
{
std::mt19937 &NightRandom()
{
    static std::mt19937 random{std::random_device{}()};
    return random;
}
float Separation(float ax,float az,float bx,float bz) { return std::hypot(ax-bx,az-bz); }
constexpr unsigned ChoiceBit(int command) { return 1u << (command-1); }
InventoryUi::Rect NightChoiceRect(float scale, float panelY, int slot)
{
    using namespace InteractionHud;
    return {(DialogueInset+slot*(ChoiceWidth+ChoiceGap))*scale,panelY+ChoiceTop*scale,
        ChoiceWidth*scale,ChoiceHeight*scale};
}
int PersonalityBonus(NpcPersonality p)
{
    constexpr int values[]={8,-5,0,5,8,-10,-15,5,-3,0,-3,-5};
    const size_t i=static_cast<size_t>(p);
    return i<12 ? values[i] : 0;
}
}

PrototypeWorld::CaveExplorer *PrototypeWorld::FindCaveExplorer(uint64_t identity)
{
    for (auto &npc:m_caveExplorers) if (npc.profile.identity==identity) return &npc;
    return nullptr;
}
PrototypeWorld::CaveExplorer *PrototypeWorld::NightPartner() { return FindCaveExplorer(m_night.identity); }
const PrototypeWorld::CaveExplorer *PrototypeWorld::NightPartner() const
{
    for (const auto &npc:m_caveExplorers) if (npc.profile.identity==m_night.identity) return &npc;
    return nullptr;
}
bool PrototypeWorld::HasCaveGuildParty() const
{
    return std::any_of(m_caveExplorers.begin(), m_caveExplorers.end(), [](const CaveExplorer &npc) {
        return npc.guildPartySlot && npc.hp > 0 && !npc.hostile;
    });
}

void PrototypeWorld::BeginGuildRest(const CaveExplorer &npc, bool playerFirst)
{
    if (!npc.guildPartySlot || npc.hp <= 0 || npc.hostile || m_night.identity) return;
    m_night.identity = npc.profile.identity;
    m_night.guildRest = true;
    m_nightThreat = false;
    BeginNightRest(playerFirst);
    if (!m_night.rest) m_night = {};
}

void PrototypeWorld::SaveCaveExplorers(const std::vector<CaveExplorer> &explorers)
{
    for (const auto &npc:explorers)
    {
        auto copy=npc;
        copy.profile.actor=0;
        copy.relation.hostileEncounter |= npc.hostile;
        m_caveExplorerMemory[npc.profile.identity]=std::move(copy);
    }
}
void PrototypeWorld::NightEventLog(const std::wstring &text,uint64_t identity)
{
    if (!identity) identity=m_night.identity;
    if (m_nightEvents.size()>=128) m_nightEvents.erase(m_nightEvents.begin());
    m_nightEvents.push_back({++m_nightSequence,m_gameMinutes,identity,text});
    m_systemMessages.Push((m_night.guildRest ? L"[파티 휴식] " : L"[밤친구] ")+text,SystemMessageKind::Status);
}
void PrototypeWorld::NightRelation(CaveExplorer &npc,int affection,int trust)
{
    npc.relation.affection=(std::clamp)(npc.relation.affection+affection,-100,100);
    npc.relation.trust=(std::clamp)(npc.relation.trust+trust,0,100);
    npc.relation.rejectedUntil=-1;
}
void PrototypeWorld::EndNightContract(const wchar_t *reason,bool friendly,bool wakePlayer)
{
    auto *npc=NightPartner();
    const uint64_t identity=m_night.identity;
    if (!identity) return;
    const bool clean=!m_night.guildRest && friendly && m_night.violations==0 && npc && npc->hp>0 && m_cavePlayerHp>0 &&
        (m_night.expired || m_night.dutyRewards>0);
    m_night.rest=false;
    if (npc)
    {
        npc->stamina.Wake();
        if (clean) NightRelation(*npc,2,3);
        npc->returning=!m_night.guildRest && friendly && npc->hp>0 && !npc->guildPartySlot;
        npc->waitingProtected=false;
        npc->goal=npc->home;
        // Find a nearby valid waiting floor without teleporting or granting a free safe camp.
        if (npc->returning)
        {
            npc->returning=false;
            for (int i=0;i<32;++i)
            {
                const float angle=i*2.399963f,radius=2.f+(i%8)*3.f;
                V candidate{npc->position.x+std::cos(angle)*radius,.04f,npc->position.z+std::sin(angle)*radius};
                if (!m_caveLayout.Walkable(candidate.x,candidate.z,1.25f) ||
                    !m_caveLayout.ClearWalk({npc->position.x,npc->position.z},{candidate.x,candidate.z})) continue;
                bool clear=true;
                for (const auto &other:m_caveExplorers)
                    if (other.profile.identity!=identity && other.hp>0 &&
                        Separation(candidate.x,candidate.z,other.position.x,other.position.z)<1.5f) { clear=false; break; }
                for (const auto &monster:m_caveMonsters)
                    if (Separation(candidate.x,candidate.z,monster.spawn.position.x,monster.spawn.position.z)<20.f ||
                        (monster.hp>0 && Separation(candidate.x,candidate.z,monster.position.x,monster.position.z)<20.f)) { clear=false; break; }
                if (clear) { npc->goal=candidate; npc->returning=true; break; }
            }
        }
    }
    if (wakePlayer && (m_cavePlayerHp<=0 || (npc && npc->hp>0)))
        WakePlayer(m_night.guildRest ? L"파티 휴식을 마쳤습니다." : L"밤친구 계약이 종료되었습니다.");
    NightEventLog(reason,identity);
    m_night={}; m_nightThreat=false; m_nightDialogueStep=NightDialogueStep::Choices; m_nightForceSleep=false;
}
bool PrototypeWorld::SleepThreatAt(V position) const
{
    for (const auto &enemy:m_caveExplorers)
    {
        if (enemy.hp<=0 || !enemy.hostile) continue;
        const float dx=position.x-enemy.position.x,dz=position.z-enemy.position.z;
        const float distance=std::hypot(dx,dz);
        if (distance>40.f) continue;
        const float forward=-std::sin(enemy.profile.yaw)*dx+std::cos(enemy.profile.yaw)*dz;
        if ((distance<20.f && (distance<3.f || forward>distance*.25f) &&
            CaveCombatSight(enemy.position, position)) ||
            (enemy.chaseMemory>0 && Separation(enemy.lastSeenPlayer.x,enemy.lastSeenPlayer.z,position.x,position.z)<8.f))
            return true;
    }
    for (const auto &monster:m_caveMonsters)
    {
        const bool playerTarget = position.x == m_player.x && position.z == m_player.z;
        if (monster.hp<=0 || (playerTarget && ArcherHiddenFrom(monster)) ||
            Separation(monster.position.x,monster.position.z,position.x,position.z)>50.f) continue;
        if (CaveInVision(monster,position,playerTarget) && CaveCombatSight(monster.position, position)) return true;
        using State=CaveMonster::State;
        if (monster.memory>0 && (monster.state==State::Chase || monster.state==State::Stalk ||
            monster.state==State::Scent || monster.state==State::Alert || monster.attackPhase) &&
            Separation(monster.target.x,monster.target.z,position.x,position.z)<8.f) return true;
    }
    return false;
}
bool PrototypeWorld::NightDanger()
{
    const auto *npc=NightPartner();
    if (m_night.guildRest && FindGuildPartyThreat() < m_caveMonsters.size()) return true;
    if (SleepThreatAt(m_player) || (npc && SleepThreatAt(npc->position))) return true;
    if (npc && (npc->hp<=0 || npc->hostile)) return npc->hostile;
    for (const auto &enemy:m_caveExplorers)
        if (enemy.hp>0 && enemy.hostile && Separation(enemy.position.x,enemy.position.z,m_player.x,m_player.z)<12.f &&
            m_caveLayout.ClearSight({enemy.position.x,enemy.position.z},{m_player.x,m_player.z})) return true;
    for (const auto &monster:m_caveMonsters)
    {
        if (monster.hp<=0) continue;
        const float a=ArcherHiddenFrom(monster) ? 1.e9f :
            Separation(monster.position.x,monster.position.z,m_player.x,m_player.z);
        const float b=npc ? Separation(monster.position.x,monster.position.z,npc->position.x,npc->position.z) : 1.e9f;
        if ((a<12.f || b<12.f) && m_caveLayout.ClearSight(
            {monster.position.x,monster.position.z},a<b ? CrystalCaveLayout::Point{m_player.x,m_player.z} :
            CrystalCaveLayout::Point{npc->position.x,npc->position.z})) return true;
    }
    return (npc && npc->hitTime>0) || m_playerHitTime>0;
}
void PrototypeWorld::PrepareNightFrame(float dt,bool input)
{
    if (!m_night.identity || m_npcPaused || m_observing) return;
    auto *npc=NightPartner();
    if (!npc || npc->hp<=0 || m_cavePlayerHp<=0)
    { EndNightContract(m_night.guildRest ? L"사망으로 파티 휴식이 끝났습니다." : L"사망으로 계약을 종료합니다.",false); return; }
    m_nightSenseAfter-=dt;
    if (m_nightSenseAfter<=0)
    { m_nightSenseAfter=.1f; m_nightThreat=NightDanger(); }
    // A watchman can move/attack without silently waking the sleeper and escaping the duty.
    if (input && m_night.rest) m_night.manualWatch=true;
    if (!m_night.rest && m_gameMinutes>m_night.resumeUntil)
    { m_night.ambushRolled=false; m_night.ambushPending=false; }
    if (m_nightThreat && m_night.rest && m_night.phase!=NightCompanion::Phase::Threat)
    {
        const bool playerGuard=m_night.phase==NightCompanion::Phase::NpcSleep;
        m_night.phase=NightCompanion::Phase::Threat;
        m_night.safeSeconds=0;
        npc->stamina.Wake();
        WakePlayer(L"불침번이 위험을 발견해 깨웠습니다.");
        if (m_dialogueNpc) CloseNpcDialogue();
        m_night.rescued=playerGuard;
        NightEventLog(L"위험 발견 · 가속 해제 · 두 사람 모두 기상");
    }
    if (!m_nightThreat && m_night.phase==NightCompanion::Phase::Threat && m_night.rest)
    {
        if (!m_night.guildRest && m_night.rescued && m_night.rescueRewards<2)
        { NightRelation(*npc,3,5); ++m_night.rescueRewards; }
        m_night.rescued=false;
        // A fight may move the guard away from the old bed. Revalidate beds at the
        // current position instead of silently cancelling the sleep sequence.
        m_night.safeSeconds=input ? 0.f : m_night.safeSeconds+dt;
        if (m_night.safeSeconds>=3.f && !m_inventoryOpen && !m_dialogueNpc &&
            m_playerSleepBlend<.05f && npc->sleepBlend<.05f)
        {
            m_night.safeSeconds=0;
            m_night.rest=false;
            m_night.phase=NightCompanion::Phase::Follow;
            m_night.resumeUntil=m_gameMinutes+NightCompanion::Resume; // Keep the existing ambush roll/reservation.
            BeginNightRest(m_night.nextPlayer);
            if (!m_night.rest)
            { m_night.rest=true; m_night.phase=NightCompanion::Phase::Threat; }
        }
    }
    else if (m_nightThreat) m_night.safeSeconds=0;
}
double PrototypeWorld::NightMinutes(float dt) const
{
    if (m_observing || m_cavePlayerHp<=0 || !ActorActive(m_playerActor)) return 0;
    const double testRate = ClockRates[m_caveClockSetting];
    if (!m_night.identity)
    {
        bool hostile=false;
        for (const auto &entry:m_caveExplorers)
            hostile=hostile || (entry.hp>0 && entry.hostile && Separation(entry.position.x,entry.position.z,m_player.x,m_player.z)<12.f);
        const bool sleeping=m_inventory.Stamina().Sleeping();
        const double rate = sleeping ? (hostile ? 1. : PlayerSleep::ClockMultiplier) : testRate;
        return NightCompanion::ClockStep(dt,rate,
            sleeping ? PlayerSleep::Remaining(m_inventory.Stamina().SleptMinutes()) : 1.e30);
    }
    const bool asleep=m_night.phase==NightCompanion::Phase::PlayerSleep || m_night.phase==NightCompanion::Phase::NpcSleep;
    const auto *npc=NightPartner();
    const bool settled=m_night.phase==NightCompanion::Phase::PlayerSleep ? m_playerSleepBlend>=.95f :
        m_night.phase==NightCompanion::Phase::NpcSleep && npc && npc->sleepBlend>=.95f && m_playerSleepBlend<.05f;
    const bool fast=m_night.rest && asleep && !m_night.manualWatch && !m_nightThreat && !m_inventoryOpen && !m_dialogueNpc &&
        settled;
    double boundary=1.e30;
    if (m_night.rest && asleep) boundary=(std::min)(boundary,NightCompanion::Shift-m_night.slept);
    if (m_night.betrayalPending && m_inventory.Stamina().Sleeping() && m_night.betrayalDue>m_gameMinutes)
        boundary=(std::min)(boundary,m_night.betrayalDue-m_gameMinutes);
    if (m_night.ambushPending && m_night.ambushDue>m_gameMinutes)
        boundary=(std::min)(boundary,m_night.ambushDue-m_gameMinutes);
    const double rate = m_night.rest && asleep ? (fast ? PlayerSleep::ClockMultiplier : 1.) : testRate;
    return NightCompanion::ClockStep(dt,rate,boundary);
}
void PrototypeWorld::AdvanceNightTime(double minutes)
{
    if (minutes<=0 || m_npcPaused || m_observing || m_cavePlayerHp<=0) return;
    for (auto &entry:m_caveExplorers)
        if (entry.hp>0 && (entry.profile.identity==m_night.identity || entry.guildPartySlot || entry.hostile || entry.returning))
            entry.stamina.Advance(minutes,true,entry.stats.MaxStamina(),entry.stats.endurance,
                                  entry.profile.moving,false,CaveClockAccelerated());
    auto *npc=NightPartner();
    if (!npc) return;
    const bool asleep=m_night.phase==NightCompanion::Phase::PlayerSleep || m_night.phase==NightCompanion::Phase::NpcSleep;
    if (m_night.rest && asleep)
    {
        const bool playerGuard=m_night.phase==NightCompanion::Phase::NpcSleep;
        if (m_night.RecordSleep(minutes,!playerGuard))
        {
            if (!m_night.guildRest && playerGuard && !m_night.brokeDuty && m_night.dutyRewards<4)
            { NightRelation(*npc,2,5); ++m_night.dutyRewards; }
            m_night.nextPlayer=!m_night.nextPlayer;
            m_night.phase=NightCompanion::Phase::Swap;
            npc->stamina.Wake();
            WakePlayer(L"2시간이 지나 불침번을 교대합니다.");
            m_night.slept=0; m_night.brokeDuty=false; m_night.manualWatch=false;
            NightEventLog(L"2시간 교대 완료");
        }
    }
    if (m_night.expired && !asleep && !m_nightThreat && m_playerSleepBlend<.05f && npc->sleepBlend<.05f)
    {
        EndNightContract(m_night.guildRest ? L"한 차례씩 수면을 마쳤습니다. 파티는 계속 함께 이동합니다."
            : L"각자 두 번의 수면을 마쳐 계약을 종료합니다. 다시 대화해 계약할 수 있습니다.");
        return;
    }
    const bool far=Separation(npc->position.x,npc->position.z,m_player.x,m_player.z)>12.f;
    m_night.separated=far ? m_night.separated+minutes : 0;
    if (m_night.separated>=10.)
    {
        if (m_night.guildRest)
        { EndNightContract(L"파티원과 멀어져 교대 휴식을 중단했습니다.",false); return; }
        NightRelation(*npc,-15,-25);
        EndNightContract(L"동료와 멀리 떨어져 계약을 종료했습니다.",false);
        npc->returning=!npc->guildPartySlot; npc->goal=npc->home;
    }
}
PrototypeWorld::V PrototypeWorld::CaveFollowerTarget(float gap, V follower, bool reconnect) const
{
    V from = m_player;
    V target = m_player;
    bool foundGap = false;
    const size_t count = (std::min)(m_caveFollowCount, m_caveFollowTrail.size());
    for (size_t i = 0; i < count; ++i)
    {
        const V point = m_caveFollowTrail[(m_caveFollowCount - 1 - i) % m_caveFollowTrail.size()];
        const float length = Separation(from.x,from.z,point.x,point.z);
        if (length > 6.f) break; // Discard a trail separated by a relocation.
        if (!foundGap && length >= gap)
        {
            const float t = gap / length;
            target = {from.x + (point.x-from.x)*t,.04f,from.z + (point.z-from.z)*t};
            foundGap = true;
            if (!reconnect)
                return target;
            // Interpolating between samples can cut through the inside of a turn.
            if (!m_caveLayout.Walkable(target.x,target.z,.55f))
                target = from;
            if (m_caveLayout.ClearWalk({follower.x,follower.z},{target.x,target.z},.55f))
                return target;
        }
        if (!foundGap) gap -= length;
        else
        {
            const float reach = Separation(follower.x,follower.z,point.x,point.z);
            if (reach <= .06f) break; // Don't turn back past a breadcrumb we already reached.
            if (reach <= 14.f && m_caveLayout.ClearWalk({follower.x,follower.z},{point.x,point.z},.55f))
                return point;
        }
        from = point;
    }
    return target;
}

bool PrototypeWorld::MoveNightActor(V &position,V target,float distance,std::vector<CrystalCaveLayout::Point> &route,
                                  size_t &waypoint,float &after,float dt,float stop,float searchInterval,
                                  bool followMovingTarget)
{
    after-=dt;
    const auto p=CrystalCaveLayout::Point{position.x,position.z};
    const float radius = followMovingTarget ? .55f : .6f;
    const float targetDistance = Separation(position.x,position.z,target.x,target.z);
    if (targetDistance<=stop) return false;
    if (followMovingTarget && targetDistance < 16.f && m_caveLayout.ClearWalk(p,{target.x,target.z},radius))
    {
        after = .5f;
        route.assign(1,{target.x,target.z});
        waypoint = 0;
    }
    else if (after<=0)
    {
        if (m_caveLayout.ClearWalk(p,{target.x,target.z},radius))
        {
            after=.5f;
            route.assign(1,{target.x,target.z});
            waypoint=0;
        }
        else if (m_nightPathAfter<=0)
        {
            after=searchInterval;
            route=m_caveLayout.FindRoute(p,{target.x,target.z},512,radius); m_nightPathAfter=.5f; ++m_caveExplorerPaths;
            waypoint=0;
        }
        else after=.1f; // Keep the usable portion of the current route while waiting for the shared search.
    }
    bool moved=false;
    // Consume the distance across waypoints with bounded collision sweeps, not extra AI ticks.
    for (int sample=0;sample<128 && distance>.0001f;++sample)
    {
        while (waypoint<route.size() && Separation(position.x,position.z,route[waypoint].x,route[waypoint].z)<.05f) ++waypoint;
        if (waypoint>=route.size()) break;
        const float left=Separation(position.x,position.z,target.x,target.z)-stop;
        if (left<=0) break;
        const auto next=route[waypoint];
        const float length=Separation(position.x,position.z,next.x,next.z);
        const float step=(std::min)({distance,length,left,.5f});
        if (length<.001f || step<=0) break;
        const float x=position.x+(next.x-position.x)*step/length,z=position.z+(next.z-position.z)*step/length;
        if (!m_caveLayout.ClearWalk({position.x,position.z},{x,z},radius))
        { route.clear(); waypoint=0; after=0; break; }
        position.x=x; position.z=z; distance-=step; moved=true;
    }
    return moved;
}
void PrototypeWorld::BeginNightRest(bool playerFirst, bool agreed)
{
    auto *npc=NightPartner();
    if (m_night.rest) { NightEventLog(L"이미 교대 휴식 중입니다. B 또는 대화에서 중단할 수 있습니다."); return; }
    if (m_night.awaitingAgreement && !agreed)
    { NightEventLog(L"경계 약속을 어겼습니다. 동료에게 F로 말하고 [3]으로 남은 수면을 지켜주겠다고 합의하세요."); return; }
    bool nextPlayer=m_night.slept>0 || m_night.awaitingAgreement ? m_night.nextPlayer : playerFirst;
    if (m_night.playerTurns>=NightCompanion::SleepTurns) nextPlayer=false;
    if (m_night.npcTurns>=NightCompanion::SleepTurns) nextPlayer=true;
    if (!npc || npc->hp<=0 || npc->hostile || m_npcPaused || m_observing ||
        m_night.expired || m_nightThreat || NightDanger() ||
        m_caveInvulnerability>0 || m_playerHitTime>0 || m_playerAttackTime>0 || m_playerSleepBlend>.05f ||
        (nextPlayer ? !npc->stamina.CanMove(npc->stats.MaxStamina()) :
            !m_inventory.Stamina().CanMove(m_playerStats.MaxStamina())))
    { NightEventLog(L"위험/전투/탈진 상태에서는 교대 휴식을 시작할 수 없습니다."); return; }
    if (Separation(npc->position.x,npc->position.z,m_player.x,m_player.z)>8.f)
    { NightEventLog(L"동료가 가까이 올 때까지 기다려 주세요."); return; }
    V bed{}; bool found=false;
    for (int i=0;i<16;++i)
    {
        const float angle=i*.392699082f;
        bed=i==0 && !npc->stamina.CanMove(npc->stats.MaxStamina()) ? npc->position :
            V{m_player.x+std::cos(angle)*2.f,.04f,m_player.z+std::sin(angle)*2.f};
        if (Separation(bed.x,bed.z,m_player.x,m_player.z)<1.5f ||
            (!npc->stamina.CanMove(npc->stats.MaxStamina()) && Separation(bed.x,bed.z,npc->position.x,npc->position.z)>.4f)) continue;
        if (!m_caveLayout.Walkable(bed.x,bed.z,1.25f) || CaveExplorerNearby(bed,16.f) ||
            CaveExplorerNearby(m_player,16.f) || !m_caveLayout.ClearWalk({m_player.x,m_player.z},{bed.x,bed.z})) continue;
        if (m_night.guildRest && !m_caveLayout.ClearWalk({npc->position.x,npc->position.z},{bed.x,bed.z},.6f)) continue;
        bool invalid=false;
        if (LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes))
            for (const auto &portal:m_caveLayout.Portals())
                invalid=invalid || Separation(bed.x,bed.z,portal.x,portal.z)<7.f;
        for (const auto &trap:m_caveTraps)
            invalid=invalid || (!trap.triggered && Separation(bed.x,bed.z,trap.position.x,trap.position.z)<2.f) ||
                (!trap.triggered && Separation(m_player.x,m_player.z,trap.position.x,trap.position.z)<2.f);
        if (!invalid) { found=true; break; }
    }
    if (!found) { NightEventLog(L"벽/덫/포탈/미합류 NPC에서 떨어진 잠자리를 찾아 주세요."); return; }
    if (!m_night.ambushRolled || m_gameMinutes>m_night.resumeUntil)
    {
        m_night.ambushRolled=false; m_night.ambushPending=false;
    }
    m_night.nextPlayer=nextPlayer;
    m_night.awaitingAgreement=false; // Clear only after all safety/bed checks succeed.
    m_nightPlayerBed=m_player; m_nightNpcBed=bed;
    npc->routeAfter=0;
    m_night.phase=NightCompanion::Phase::Prepare; m_night.rest=true;
    m_night.manualWatch=false;
    CloseNpcDialogue();
    NightEventLog(L"잠자리를 준비합니다. 두 시간마다 교대합니다.");
}
void PrototypeWorld::StopNightRest(const wchar_t *reason)
{
    auto *npc=NightPartner();
    if (!npc || !m_night.rest) return;
    if (m_night.guildRest) { EndNightContract(reason); return; }
    m_night.rest=false; m_night.phase=NightCompanion::Phase::Follow;
    m_nightForceSleep=false;
    m_night.resumeUntil=m_gameMinutes+NightCompanion::Resume;
    npc->stamina.Wake();
    WakePlayer(reason);
    NightEventLog(reason);
}
void PrototypeWorld::UpdateNightSleep()
{
    auto *npc=NightPartner();
    if (!npc || !m_night.rest) return;
    using Phase=NightCompanion::Phase;
    if (m_night.phase==Phase::Prepare && Separation(npc->position.x,npc->position.z,m_nightNpcBed.x,m_nightNpcBed.z)<.45f)
        m_night.phase=Phase::Swap;
    if (m_night.phase!=Phase::Swap || m_nightThreat || m_playerSleepBlend>.05f || npc->sleepBlend>.05f) return;
    if (Separation(m_player.x,m_player.z,m_nightPlayerBed.x,m_nightPlayerBed.z)>.6f)
    { StopNightRest(L"잠자리에서 이동하여 교대 휴식을 마쳤습니다."); return; }
    if (m_night.expired)
    {
        EndNightContract(m_night.guildRest ? L"한 차례씩 수면을 마쳤습니다. 파티는 계속 함께 이동합니다."
            : L"각자 두 번의 수면 완료 · 계약을 종료합니다.");
        return;
    }
    if (SleepThreatAt(m_player) || SleepThreatAt(npc->position))
    { m_night.phase=Phase::Threat; m_nightThreat=true; m_night.safeSeconds=0;
      NightEventLog(L"잠자리 준비 중 적에게 발견되어 수면을 보류합니다."); return; }
    if (m_night.playerTurns>=NightCompanion::SleepTurns) m_night.nextPlayer=false;
    if (m_night.npcTurns>=NightCompanion::SleepTurns) m_night.nextPlayer=true;
    if (m_night.nextPlayer)
    {
        m_night.phase=Phase::PlayerSleep;
        m_inventory.BeginSleep(); CancelPlayerAttack();
    }
    else { m_night.phase=Phase::NpcSleep; npc->stamina.BeginSleep(); }
    if (!m_night.ambushRolled)
    {
        m_night.ambushRolled=true;
        PlayerSleep::Ambush event;
        event.Begin(std::uniform_int_distribution<int>(0,99)(NightRandom()),
            std::uniform_real_distribution<double>(0.,1.)(NightRandom()));
        m_night.ambushPending=event.pending;
        m_night.ambushDue=m_gameMinutes+event.dueMinutes;
        m_night.ambushRetry=m_gameMinutes;
    }
    if (!m_night.guildRest && m_night.nextPlayer && !m_night.betrayalRolled)
    {
        m_night.betrayalRolled=true;
        const int opportunity=m_cavePlayerHp<m_playerStats.MaxHp()*.5f ? 15 : 0;
        const auto roll=std::uniform_int_distribution<int>(0,9999)(NightRandom());
        m_night.betrayalPending=npc->relation.malicious && (roll%10000)*.01f<
            NightCompanion::Betrayal(npc->relation.affection,npc->relation.trust,opportunity);
        m_night.betrayalDue=m_gameMinutes+std::uniform_real_distribution<double>(30.,110.)(NightRandom());
    }
    NightEventLog(m_night.nextPlayer ? L"플레이어 수면 · 동료가 경계합니다." : L"동료 수면 · 플레이어가 경계합니다.");
}
bool PrototypeWorld::NightSleepKey()
{
    auto *npc=NightPartner();
    if (!npc)
    {
        if (!HasCaveGuildParty()) return false;
        const CaveExplorer *partner = nullptr;
        float nearest = 8.f;
        for (const auto &member : m_caveExplorers)
        {
            if (!member.guildPartySlot || member.hp<=0 || member.hostile ||
                !member.stamina.CanMove(member.stats.MaxStamina())) continue;
            const float distance=Separation(m_player.x,m_player.z,member.position.x,member.position.z);
            if (distance<nearest) { nearest=distance; partner=&member; }
        }
        if (partner) BeginGuildRest(*partner,true);
        else m_systemMessages.Push(L"[파티 휴식] 경계할 수 있는 파티원이 가까이 와야 합니다.");
        return true;
    }
    if (m_night.guildRest)
    {
        StopNightRest(L"파티의 교대 휴식을 중단했습니다.");
        return true;
    }
    if (m_night.phase==NightCompanion::Phase::NpcSleep)
    {
        if (!m_nightForceSleep || m_time>m_nightForceUntil)
        { m_nightForceSleep=true; m_nightForceUntil=m_time+3.f;
          NightEventLog(L"지금은 경계 차례입니다. 3초 안에 B를 다시 누르면 상대를 깨우며 신뢰가 하락합니다."); return true; }
        m_nightForceSleep=false;
        NightRelation(*npc,-8,-15); ++m_night.violations; m_night.brokeDuty=true;
        StopNightRest(L"경계 의무 위반으로 공동 휴식이 중단되었습니다.");
        m_night.awaitingAgreement=true;
        m_night.nextPlayer=false; // The interrupted NPC turn remains owed, including its elapsed minutes.
        if (m_night.violations>=2) EndNightContract(L"반복된 경계 의무 위반으로 계약을 종료합니다.",false);
        return true;
    }
    if (!m_night.rest) { BeginNightRest(m_night.nextPlayer); return true; }
    StopNightRest(L"교대 휴식을 중단했습니다."); return true;
}

unsigned PrototypeWorld::NightDialogueOptions(const CaveExplorer &npc) const
{
    if (npc.hp<=0 || npc.hostile || npc.stamina.Sleeping() || m_night.expired ||
        m_nightDialogueStep==NightDialogueStep::Accepted || npc.assaultConversation) return 0;
    if (HasCaveGuildParty())
    {
        if (!npc.guildPartySlot) return 0;
        if (m_night.rest)
            return m_night.guildRest && !m_nightThreat ? ChoiceBit(1) : 0;
        if (m_night.identity || m_nightThreat || npc.sleepBlend>.05f || m_playerSleepBlend>.05f ||
            m_caveInvulnerability>0) return 0;
        return (npc.stamina.CanMove(npc.stats.MaxStamina()) ? ChoiceBit(2) : 0u) |
            (m_inventory.Stamina().CanMove(m_playerStats.MaxStamina()) ? ChoiceBit(3) : 0u);
    }
    if (!m_night.identity)
        return m_gameMinutes>=npc.relation.rejectedUntil ? ChoiceBit(1) : 0;
    if (npc.profile.identity!=m_night.identity) return 0;
    if (m_night.rest) return m_nightThreat ? 0 : ChoiceBit(1);
    if (m_nightThreat || npc.sleepBlend>.05f || m_playerSleepBlend>.05f) return 0;
    unsigned options=ChoiceBit(4);
    if (m_nightDialogueStep==NightDialogueStep::ConfirmEnd || m_caveInvulnerability>0)
        return options;
    const bool resume=m_night.slept>0 || m_night.awaitingAgreement;
    if ((!resume || m_night.nextPlayer) && m_night.playerTurns<NightCompanion::SleepTurns &&
        npc.stamina.CanMove(npc.stats.MaxStamina())) options|=ChoiceBit(2);
    if ((!resume || !m_night.nextPlayer) && m_night.npcTurns<NightCompanion::SleepTurns &&
        m_inventory.Stamina().CanMove(m_playerStats.MaxStamina())) options|=ChoiceBit(3);
    return options;
}

void PrototypeWorld::NightDialogueHelp(const CaveExplorer &npc)
{
    const unsigned options=NightDialogueOptions(npc);
    if (m_nightTestMode && !HasCaveGuildParty())
        m_systemMessages.Push(L"[검사 모드] 5 수락 조건 · 6 배신 예약(동료) · 7 수면 완료(동료)");
    if (m_night.awaitingAgreement && (options & ChoiceBit(3)))
        m_systemMessages.Push(L"[밤친구] 3번 또는 해당 버튼으로 NPC의 남은 수면을 보장하세요. F / Esc 닫기.");
    else if (!m_night.identity && !HasCaveGuildParty() && m_gameMinutes<npc.relation.rejectedUntil)
        m_systemMessages.Push(L"[밤친구] 거절 후 2게임시간이 지나면 다시 제안할 수 있습니다. F / Esc 닫기.");
    else if (options)
        m_systemMessages.Push(L"[대화] 표시된 숫자키 또는 버튼으로 선택합니다. F / Esc 닫기.");
    else
        m_systemMessages.Push(L"[대화] F / Esc 닫기.");
}

bool PrototypeWorld::NightCommand(int command)
{
    CaveExplorer *npc=nullptr;
    for (auto &entry:m_caveExplorers) if (entry.profile.actor==m_dialogueNpc) npc=&entry;
    if (!npc || npc->hp<=0 || npc->hostile || !CanTalkTo(npc->profile)) return false;
    if (!(NightDialogueOptions(*npc) & ChoiceBit(command))) return true;
    if (npc->guildPartySlot)
    {
        if (command==1) StopNightRest(L"파티의 교대 휴식을 중단했습니다.");
        if (command==2 || command==3) BeginGuildRest(*npc,command==2);
        return true;
    }
    if (command==1 && m_night.identity!=npc->profile.identity)
    {
        auto &r=npc->relation;
        if (m_nightDialogueStep!=NightDialogueStep::ConfirmProposal)
        {
            m_nightDialogueStep=NightDialogueStep::ConfirmProposal;
            m_dialogueText=NightSpeech(npc->profile, NightLine::ProposalTerms);
            m_systemMessages.Push(L"[밤친구] 전리품은 각자 챙깁니다. 제안하려면 1번 또는 확인 버튼을 누르세요.");
            return true;
        }
        m_nightDialogueStep=NightDialogueStep::Choices;
        const int standing = m_npcSocial.PlayerStanding(npc->profile,m_monitorClock);
        const int reputation = standing < 0 || m_worldHistory.Infamy() >= WorldHistory::KnownInfamy ? -20 :
            standing > 0 || m_worldHistory.Fame() >= WorldHistory::KnownFame ? 10 : 0;
        r.lastScore=NightCompanion::Acceptance(r.affection,r.trust,PersonalityBonus(npc->profile.personality) + reputation,
            npc->stamina.Ratio(npc->stats.MaxStamina()),r.malicious);
        if (NightDanger() || m_playerAttackTime>0 || m_playerHitTime>0 ||
            (!npc->stamina.CanMove(npc->stats.MaxStamina()) && !m_inventory.Stamina().CanMove(m_playerStats.MaxStamina())))
        { m_systemMessages.Push(L"[밤친구] 전투 중이거나 탈진 상태에서는 계약할 수 없습니다."); return true; }
        if (!NightCompanion::Accepted(r.affection,r.trust,r.lastScore))
        { r.rejectedUntil=m_gameMinutes+120.; m_dialogueText=NightSpeech(npc->profile, NightLine::Refused);
          NightEventLog(L"밤친구 제안 거절",npc->profile.identity);
          NightDialogueHelp(*npc); return true; }
        m_night={}; m_night.identity=npc->profile.identity;
        ++r.contracts; npc->waitingProtected=false; npc->returning=false; npc->routeAfter=0;
        m_nightForceSleep=false; m_nightThreat=false;
        m_nightDialogueStep=NightDialogueStep::Accepted;
        m_dialogueText=NightSpeech(npc->profile, NightLine::Accepted);
        NightEventLog(L"각자 두 번 수면하는 밤친구 계약 체결"); return true;
    }
    if (npc->profile.identity!=m_night.identity) return true;
    if (command==1) { StopNightRest(L"대화로 공동 휴식을 중단했습니다."); return true; }
    if (command==2 || command==3)
    {
        BeginNightRest(command==2,true); return true;
    }
    if (command==4)
    {
        if (m_nightDialogueStep!=NightDialogueStep::ConfirmEnd)
        {
            m_nightDialogueStep=NightDialogueStep::ConfirmEnd;
            m_dialogueText=NightSpeech(npc->profile, NightLine::ConfirmEnd);
            m_systemMessages.Push(L"[밤친구] 계약을 끝내려면 4번 또는 확인 버튼을 누르세요.");
            return true;
        }
        EndNightContract(L"합의하여 계약을 종료했습니다."); CloseNpcDialogue(); return true;
    }
    return true;
}
bool PrototypeWorld::NightDialogueKey(unsigned char key)
{
    if (!m_crystalCave || !m_dialogueNpc) return false;
    if (m_nightTestMode && !HasCaveGuildParty() && key>='5' && key<='7')
    {
        CaveExplorer *npc=nullptr;
        for (auto &entry:m_caveExplorers) if (entry.profile.actor==m_dialogueNpc) npc=&entry;
        if (!npc) return true;
        if (key=='5')
        { npc->relation.affection=50; npc->relation.trust=70; npc->relation.rejectedUntil=-1;
          m_systemMessages.Push(L"[검사 전용] 호감 50 / 신뢰 70. 1번으로 제안을 진행하세요."); }
        if (key=='6' && npc->profile.identity==m_night.identity)
        { m_night.betrayalRolled=m_night.betrayalPending=true; m_night.betrayalDue=m_gameMinutes+1.;
          m_systemMessages.Push(L"[검사 전용] 다음 플레이어 수면 때 배신합니다. 먼저 수면을 선택하세요."); }
        if (key=='7' && npc->profile.identity==m_night.identity)
        { m_night.playerTurns=m_night.npcTurns=NightCompanion::SleepTurns; m_night.expired=true;
          m_night.phase=NightCompanion::Phase::Swap; npc->stamina.Wake();
          WakePlayer(L"검사 전용 수면 완료");
          m_systemMessages.Push(L"[검사 전용] 양쪽 수면 완료. 안전하게 기상한 뒤 계약을 종료합니다."); }
        NightEventLog(L"검사 옵션에서 관계/예약을 변경했습니다.",npc->profile.identity);
        return true;
    }
    if (key>='1' && key<='4') { NightCommand(key-'0'); return true; }
    return false;
}
bool PrototypeWorld::NightDialogueClick(int x,int y)
{
    if (!m_crystalCave || !m_dialogueNpc) return false;
    const auto npc=std::find_if(m_caveExplorers.begin(),m_caveExplorers.end(),
        [&](const CaveExplorer &entry) { return entry.profile.actor==m_dialogueNpc; });
    if (npc==m_caveExplorers.end()) return true;
    const unsigned options=NightDialogueOptions(*npc);
    const float u=(std::min)(m_renderer.Width()/1280.f,m_renderer.Height()/800.f);
    const float panelY=m_renderer.Height()-(InteractionHud::DialogueBottom+InteractionHud::DialogueHeight)*u;
    const float pointerX = static_cast<float>(x), pointerY = static_cast<float>(y);
    int slot=0;
    for (int command=1;command<=4;++command)
        if ((options & ChoiceBit(command)) && NightChoiceRect(u,panelY,slot++).Contains(pointerX,pointerY))
        { NightCommand(command); break; }
    return true;
}
void PrototypeWorld::DrawNightDialogue(float u,float y)
{
    const auto npc=std::find_if(m_caveExplorers.begin(),m_caveExplorers.end(),
        [&](const CaveExplorer &entry) { return entry.profile.actor==m_dialogueNpc; });
    if (npc==m_caveExplorers.end()) return;
    const unsigned options=NightDialogueOptions(*npc);
    const wchar_t *labels[]={
        m_night.rest ? L"1 휴식 중단" : m_nightDialogueStep==NightDialogueStep::ConfirmProposal ? L"1 제안 확인" : L"1 밤친구 제안",
        npc->guildPartySlot ? L"2 쉬자 · 내가 먼저 수면" : L"2 먼저 수면",
        npc->guildPartySlot ? L"3 쉬자 · 내가 먼저 경계" : m_night.awaitingAgreement ? L"3 수면 보장 약속" : L"3 먼저 경계",
        m_nightDialogueStep==NightDialogueStep::ConfirmEnd ? L"4 종료 확인" : L"4 계약 종료"};
    const float pointerX = static_cast<float>(m_pointerX), pointerY = static_cast<float>(m_pointerY);
    int slot=0;
    for (int command=1;command<=4;++command)
    {
        if (!(options & ChoiceBit(command))) continue;
        const auto rect=NightChoiceRect(u,y,slot++);
        const bool hover=m_pointerValid && rect.Contains(pointerX,pointerY);
        const auto asset=hover && m_pointerLeftDown ? UiAssets::Asset::ui_button_pressed :
            hover ? UiAssets::Asset::ui_button_hover : UiAssets::Asset::ui_button_normal;
        if (!UiAssets::Draw(m_renderer,asset,rect.x,rect.y,rect.w,rect.h,u))
            m_renderer.Rect(rect.x,rect.y,rect.w,rect.h,{.12f,.15f,.18f,1});
        m_renderer.Text(rect.x+14*u,rect.y+6*u,labels[command-1],{1,.85f,.6f,1},13*u,rect.w-28*u);
    }
}
void PrototypeWorld::DrawNightHud()
{
    const auto *npc=NightPartner();
    if (!npc || !m_showHud) return;
    const float u=(std::min)(m_renderer.Width()/1280.f,m_renderer.Height()/800.f);
    const float w=(std::min)(360.f,m_renderer.Width()/u-40.f),x=m_renderer.Width()-(w+20)*u,y=96*u;
    m_renderer.Rect(x,y,w*u,95*u,{.025f,.045f,.06f,.92f});
    const wchar_t *state=m_night.awaitingAgreement ? L"휴식 중단 · 재합의 필요" :
        m_night.phase==NightCompanion::Phase::PlayerSleep ? L"동료 경계" :
        m_night.phase==NightCompanion::Phase::NpcSleep ? L"플레이어 경계" : m_nightThreat ? L"위험 대응" : L"동행";
    const std::wstring turns = m_night.guildRest ? L"/1" : L"/2";
    m_renderer.Text(x+8*u,y+5*u,(m_night.guildRest ? L"파티 휴식 · " : L"밤친구 · ")+npc->profile.name,{.65f,1,.8f,1},15*u,(w-16)*u);
    m_renderer.Text(x+8*u,y+28*u,std::wstring(state)+L" · 나 "+std::to_wstring(m_night.playerTurns)+turns+L" · 동료 "+
        std::to_wstring(m_night.npcTurns)+turns+L" · 교대 "+std::to_wstring(static_cast<int>(120-m_night.slept))+L"분",{.9f,.9f,.8f,1},12*u,(w-16)*u);
    m_renderer.Text(x+8*u,y+49*u,L"HP "+std::to_wstring(npc->hp)+L"/"+std::to_wstring(npc->stats.MaxHp())+
        L" · 기력 "+std::to_wstring(static_cast<int>(npc->stamina.Current(npc->stats.MaxStamina()))),{.9f,.85f,.7f,1},12*u,(w-16)*u);
    m_renderer.Text(x+8*u,y+70*u,m_night.guildRest ? L"F 파티원 대화 · B 휴식 중단 · 위험 시 가속 해제" :
        L"F 계약 메뉴 · B 휴식/중단 · 위험 시 가속 해제",{.7f,.85f,.85f,1},12*u,(w-16)*u);
}

void PrototypeWorld::HitNightNpc(CaveExplorer &npc,int damage,bool player,const V *attacker)
{
    if (npc.hp<=0 || damage<=0) return;
    if (player && !npc.hostile) RecordCaveAssault(npc);
    if (npc.skill != CaveExplorer::Skill::None)
    {
        m_systemMessages.Push(L"[시전 중단] "+npc.profile.name+L" · "+ExplorerSkillName(npc.skill),
            SystemMessageKind::Status);
        npc.skill=CaveExplorer::Skill::None;
        npc.attackPhase=0;
        npc.skillReady=3.f;
    }
    if (npc.wardTime>0)
    {
        npc.wardTime=0;
        damage=(std::max)(1,(damage+1)/2);
        m_systemMessages.Push(L"[신성 보호막] "+npc.profile.name+L"의 피해를 줄였습니다.");
    }
    if (npc.reinforceTime>0) damage=(std::max)(1,damage-4);
    if (npc.essenceBreaksOnDamage)
    {
        npc.essenceBreaksOnDamage = false;
        npc.essenceDisabledUntil = 0;
    }
    bool blocked = false;
    if (attacker && npc.profile.combatRole == NpcCombatRole::Guardian && !npc.stamina.Sleeping() &&
        npc.attackPhase != 1 && npc.essenceDisabledUntil <= m_essenceTime &&
        ShieldDefense::InFront(attacker->x-npc.position.x,attacker->z-npc.position.z,-npc.profile.yaw))
    {
        const auto shield = std::find_if(npc.pack.gear.begin(),npc.pack.gear.end(),[](const auto &gear) {
            return gear.id == PlayerStatus::GearId::SteelShield && gear.durability > 0;
        });
        if (shield != npc.pack.gear.end())
        {
            const auto guard = ShieldDefense::Resolve(damage,ShieldDefense::Material::Steel);
            damage = (std::max)((damage+1)/2,guard.damage);
            shield->durability = (std::max)(0.f,shield->durability-guard.wear);
            npc.guardFlash = ShieldDefense::ResponseDuration;
            blocked = guard.prevented > 0;
        }
    }
    npc.hp=(std::max)(0,npc.hp-damage); npc.hitTime=blocked ? .12f : .35f;
    npc.stamina.Wake();
    if (npc.hp>0 && npc.profile.identity==m_night.identity && m_night.rest)
    { m_night.phase=NightCompanion::Phase::Threat; m_nightThreat=true; WakePlayer(L"동료가 공격받아 잠에서 깼습니다."); }
    if (player)
    {
        if (!npc.hostile)
        {
            npc.attackPhase = 0;
            npc.senseAfter = 0;
            npc.route.clear();
            npc.waypoint = 0;
            npc.routeAfter = 0;
        }
        npc.relation.affection=(std::min)(npc.relation.affection,-60); npc.relation.trust=0;
        npc.relation.metPlayer=true;
        npc.hostile=true; npc.waitingProtected=false; npc.returning=false;
        npc.essenceTrapTime=npc.summon.remaining=npc.wardTime=0;
        if (npc.guildPartySlot)
        {
            npc.guildPartySlot=0;
            m_systemMessages.Push(L"[파티] " + npc.profile.name + L"이 공격을 받고 파티를 떠났습니다.",SystemMessageKind::Status);
        }
        if (npc.profile.identity==m_night.identity)
            EndNightContract(m_night.guildRest ? L"파티원을 공격해 교대 휴식이 중단되었습니다." :
                L"동료를 공격해 계약이 파기되었습니다.",false);
    }
    if (npc.hp<=0)
    {
        npc.attackPhase=0; npc.attackTime=0; npc.profile.moving=false;
        npc.essenceTrapTime=npc.summon.remaining=0;
        npc.route.clear(); npc.waypoint=0; npc.waitingProtected=false; npc.returning=false;
        NightEventLog(npc.profile.name+L" 사망 · 시체가 남습니다.",npc.profile.identity);
        if (npc.profile.identity==m_night.identity) EndNightContract(L"동료 사망",false);
    }
}
bool PrototypeWorld::TryCaveGuardianCover(const CaveMonster &monster,V protectedPosition,const CaveExplorer *protectedNpc)
{
    for (auto &guard : m_caveExplorers)
    {
        if (&guard == protectedNpc || guard.hp <= 0 || guard.hostile || guard.waitingProtected ||
            (!guard.guildPartySlot && guard.profile.identity != m_night.identity) ||
            guard.profile.combatRole != NpcCombatRole::Guardian || guard.coverAfter > 0 || guard.hitTime > 0 ||
            guard.attackPhase == 1 || guard.stamina.Sleeping() || guard.essenceDisabledUntil > m_essenceTime ||
            Separation(guard.position.x,guard.position.z,protectedPosition.x,protectedPosition.z) > 2.2f)
            continue;
        const float dx = monster.position.x-guard.position.x, dz = monster.position.z-guard.position.z;
        const float spanX = protectedPosition.x-monster.position.x, spanZ = protectedPosition.z-monster.position.z;
        const float span = std::hypot(spanX,spanZ);
        const float along = -dx*spanX-dz*spanZ;
        if (span < .05f || along <= 0 || along >= span*span || std::abs(dx*spanZ-dz*spanX) > .9f*span ||
            std::hypot(dx,dz) > 3.f ||
            !ShieldDefense::InFront(dx,dz,-guard.profile.yaw) ||
            !CaveCombatSight(monster.position,guard.position) ||
            !std::any_of(guard.pack.gear.begin(),guard.pack.gear.end(),[](const auto &gear) {
                return gear.id == PlayerStatus::GearId::SteelShield && gear.durability > 0;
            })) continue;
        guard.coverAfter = 2.5f;
        HitNightNpc(guard,CombatStats::PhysicalDamage(monster.stats,guard.stats),false,&monster.position);
        m_systemMessages.Push(L"[방패 엄호] " + guard.profile.name +
            (protectedNpc ? L" · " + protectedNpc->profile.name : L" · 플레이어") + L" 대신 공격을 받았습니다.");
        return true;
    }
    return false;
}

void PrototypeWorld::HitNightPlayer(CaveExplorer &npc,bool ranged)
{
    if (m_debugInvulnerable || m_cavePlayerHp<=0) return;
    const bool sleeping=m_inventory.Stamina().Sleeping();
    if (!sleeping && m_caveInvulnerability>0) return;
    const int before=m_cavePlayerHp;
    CaveMonster source; source.position=npc.position; source.heading=npc.profile.yaw;
    source.stats=npc.stats; source.companionTarget=npc.profile.identity; source.spawn.monster=CrystalCaveLayout::Monster::Ghoul;
    if (sleeping)
    {
        m_cavePlayerHp=0; // The caller already validated the NPC strike's range, angle and line of sight.
        StartPlayerHitResponse(source,before);
        NightEventLog(npc.profile.name+L"의 수면 기습 · 즉사",npc.profile.identity);
    }
    else ReceiveMonsterAttack(source,!ranged,false);
    const int damage=before-m_cavePlayerHp;
    NightEventLog(npc.profile.name+L"의 공격 · 피해 "+std::to_wstring(damage),npc.profile.identity);
    if (m_cavePlayerHp<=0) { CancelPlayerAttack(); EndNightContract(L"플레이어 사망",false); }
}

bool PrototypeWorld::StepExplorerAroundEnemy(CaveExplorer &npc,V enemy,float distance,bool retreat)
{
    const float dx = npc.position.x-enemy.x, dz = npc.position.z-enemy.z;
    const float length = std::hypot(dx,dz);
    distance = (std::min)(distance,.4f);
    if (length < .001f || distance <= .001f) return false;
    const float side = npc.profile.identity % 2 ? 1.f : -1.f;
    for (const float turn : {side,-side})
    {
        const float x = retreat ? .87f*dx-.49f*turn*dz : -turn*dz;
        const float z = retreat ? .87f*dz+.49f*turn*dx : turn*dx;
        const V next{npc.position.x+x*distance/length,npc.position.y,npc.position.z+z*distance/length};
        if (!m_caveLayout.ClearWalk({npc.position.x,npc.position.z},{next.x,next.z},.6f) ||
            !CaveCombatSight(next,enemy)) continue;
        npc.position = next;
        npc.profile.moving = true;
        npc.profile.stride += distance*5.f;
        npc.profile.yaw = std::atan2(next.x-enemy.x,enemy.z-next.z);
        npc.route.clear();
        npc.waypoint = 0;
        npc.routeAfter = 0;
        return true;
    }
    return false;
}

void PrototypeWorld::MarkGuildPartyThreat(CaveMonster &monster)
{
    monster.partyThreatUntil = m_caveAiTime + 4.f;
}

void PrototypeWorld::SenseGuildPartyThreat(CaveMonster &monster, int &sightBudget)
{
    if (sightBudget <= 0 || monster.nextPartySense > m_caveAiTime ||
        monster.partyThreatUntil > m_caveAiTime + 3.5f)
        return;
    monster.nextPartySense = m_caveAiTime + .2f + static_cast<float>(monster.spawn.id % 5) * .02f;
    const auto sees = [&](V target, bool player) {
        const float distance = Separation(monster.position.x,monster.position.z,target.x,target.z);
        if (sightBudget <= 0 || distance > 34.f ||
            (!player && distance > Essence::CamouflageRadius && EssenceHides(target)) ||
            !CaveInVision(monster,target,player))
            return false;
        --sightBudget;
        return CaveCombatSight(monster.position,target);
    };
    if (sees(m_player,true) || std::any_of(m_caveExplorers.begin(),m_caveExplorers.end(),[&](const auto &npc) {
        return npc.guildPartySlot && npc.hp > 0 && !npc.hostile && !npc.waitingProtected && sees(npc.position,false);
    }))
        MarkGuildPartyThreat(monster);
}

size_t PrototypeWorld::FindGuildPartyThreat() const
{
    size_t target = m_caveMonsters.size();
    if (!HasCaveGuildParty())
        return target;
    float best = (std::numeric_limits<float>::max)();
    for (size_t i = 0; i < m_caveMonsters.size(); ++i)
    {
        const auto &monster = m_caveMonsters[i];
        if (!monster.active || monster.hp <= 0 || monster.partyThreatUntil <= m_caveAiTime)
            continue;
        const float dx = m_player.x - monster.position.x, dz = m_player.z - monster.position.z;
        const float distance = dx*dx + dz*dz;
        if (distance < best)
        {
            target = i;
            best = distance;
        }
    }
    return target;
}

void PrototypeWorld::UpdateNightCompanion(float dt)
{
    if (m_observing || m_npcPaused || m_cavePlayerHp<=0) return;
    m_cavePlayerWard=(std::max)(0.f,m_cavePlayerWard-dt);
    m_nightPathAfter=(std::max)(0.f,m_nightPathAfter-dt);
    UpdateNightSleep();
    const size_t partyThreat = FindGuildPartyThreat();
    if (partyThreat < m_caveMonsters.size() && m_dialogueNpc)
        CloseNpcDialogue();
    auto *partner=NightPartner();
    if (partner && !m_night.guildRest && m_night.betrayalPending && m_inventory.Stamina().Sleeping() && m_gameMinutes>=m_night.betrayalDue)
    {
        partner->hostile=true; partner->waitingProtected=false;
        partner->guildPartySlot=0;
        partner->raider = true;
        NightEventLog(partner->profile.name+L"이 무기를 들고 다가옵니다. 배신!");
        // End contract without waking the victim; approach/windup remain real, dodgeable actions.
        EndNightContract(L"배신으로 계약 파기",false,false);
    }
    for (auto &npc:m_caveExplorers)
    {
        npc.hitTime=(std::max)(0.f,npc.hitTime-dt);
        npc.guardFlash=(std::max)(0.f,npc.guardFlash-dt);
        npc.coverAfter=(std::max)(0.f,npc.coverAfter-dt);
        npc.arrowFlash=(std::max)(0.f,npc.arrowFlash-dt);
        npc.sleepBlend=PlayerSleep::AdvanceBlend(npc.sleepBlend,npc.stamina.Sleeping(),dt);
        npc.profile.moving=false;
        const bool nightPartner = npc.profile.identity==m_night.identity;
        const bool guildMember = npc.guildPartySlot != 0;
        if (npc.hp<=0 || (!nightPartner && !guildMember && !npc.hostile && !npc.returning)) continue;
        if (m_dialogueNpc && npc.profile.actor==m_dialogueNpc) continue;
        const auto &style = ExplorerStyle(npc.profile.combatRole);
        const bool ranger = npc.profile.combatRole == NpcCombatRole::Ranged || npc.profile.combatRole == NpcCombatRole::Scout;
        const bool skirmisher = npc.profile.combatRole == NpcCombatRole::Skirmisher;
        const bool guardian = npc.profile.combatRole == NpcCombatRole::Guardian;
        const bool backline = ranger || npc.profile.combatRole==NpcCombatRole::Caster ||
            npc.profile.combatRole==NpcCombatRole::Support;
        const bool ranged = ranger && !(npc.hostile && m_inventory.Stamina().Sleeping());
        const auto attack = ranger && !ranged ? MonsterAttack::Profile{1.8f,.50f,.70f} : style.attack;
        const float attackStart = ranger && !ranged ? 1.65f : style.startRange;
        const float speed = StudyNpcSpeed * (npc.essencePoison > 0 ? Essence::PoisonScale : 1.f);
        const float combatStep = speed*dt*m_caveMovementScale*style.movement;
        V target=npc.position;
        size_t prey=static_cast<size_t>(-1);
        uint64_t preyNpc=0;
        bool seesPlayer=false, pursuing=false;
        const bool resting = nightPartner && m_night.rest && m_night.phase!=NightCompanion::Phase::Threat;
        const float followGap = guildMember ? 2.f + 1.65f * static_cast<float>(npc.guildPartySlot - 1) : 2.f;
        if (npc.hostile)
        {
            npc.chaseMemory=(std::max)(0.f,npc.chaseMemory-dt);
            npc.senseAfter-=dt;
            if (npc.senseAfter<=0)
            {
                npc.senseAfter=.2f;
                const float dx=m_player.x-npc.position.x,dz=m_player.z-npc.position.z;
                const float distance=std::hypot(dx,dz);
                const float forward=-std::sin(npc.profile.yaw)*dx+std::cos(npc.profile.yaw)*dz;
                const float sight = EssenceSightScale(true);
                if (distance<20.f * sight && (distance<3.f || forward>distance*.25f) &&
                    CaveCombatSight(npc.position, m_player))
                { npc.lastSeenPlayer=m_player; npc.chaseMemory=6.f; }
            }
            pursuing=npc.chaseMemory>0;
            target=pursuing ? npc.lastSeenPlayer : npc.position;
            // Validate attacks against the real target, never against a remembered point.
            if (Separation(npc.position.x,npc.position.z,m_player.x,m_player.z)<=attack.range)
                seesPlayer=CaveCombatSight(npc.position, m_player);
            if ((pursuing || seesPlayer) && npc.corpseTarget)
            {
                npc.corpseTarget = 0;
                npc.corpseSearchAfter = 0;
                npc.routeAfter = 0;
            }
        }
        else if (npc.returning) target=npc.goal;
        else
        {
            if (resting) target=m_nightNpcBed;
            if (guildMember && partyThreat < m_caveMonsters.size())
            {
                prey = partyThreat;
                target = m_caveMonsters[prey].position;
                npc.senseAfter = 0;
            }
            else if (m_nightThreat || (!m_night.rest && (nightPartner || guildMember)))
            {
                npc.senseAfter-=dt;
                if (npc.senseAfter<=0)
                {
                    npc.senseAfter=nightPartner ? .1f : .25f;
                    npc.preyTarget=static_cast<size_t>(-1); npc.preyNpc=0;
                    const float awareness = backline ? 14.f : 8.f;
                    float best=awareness;
                    for (size_t i=0;i<m_caveMonsters.size();++i)
                    {
                        const auto &monster=m_caveMonsters[i];
                        if (monster.hp<=0 || !monster.active) continue;
                        if (!m_nightThreat && m_playerAttackTime <= 0 && monster.attackPhase == 0 &&
                            monster.state != CaveMonster::State::Chase) continue;
                        const float d=Separation(monster.position.x,monster.position.z,npc.position.x,npc.position.z);
                        const float score = guardian && monster.companionTarget == 0 ? d-2.f : d;
                        if (d<awareness && score<best &&
                            Separation(monster.position.x,monster.position.z,m_player.x,m_player.z)<10.f &&
                            m_caveLayout.ClearSight({npc.position.x,npc.position.z},{monster.position.x,monster.position.z}))
                        { best=score; npc.preyTarget=i; }
                    }
                    for (const auto &enemy:m_caveExplorers)
                    {
                        if (enemy.assaultDefender) continue;
                        const float d=Separation(enemy.position.x,enemy.position.z,npc.position.x,npc.position.z);
                        if (enemy.hp>0 && enemy.hostile && d<best &&
                            (m_nightThreat || m_playerAttackTime>0 || enemy.chaseMemory>0 || enemy.attackPhase>0) &&
                            (nightPartner || Separation(enemy.position.x,enemy.position.z,m_player.x,m_player.z)<10.f) && m_caveLayout.ClearSight(
                            {npc.position.x,npc.position.z},{enemy.position.x,enemy.position.z}))
                        { best=d; npc.preyNpc=enemy.profile.identity; npc.preyTarget=static_cast<size_t>(-1); }
                    }
                }
                prey=npc.preyTarget;
                if (prey<m_caveMonsters.size() && m_caveMonsters[prey].hp>0 && m_caveMonsters[prey].active)
                    target=m_caveMonsters[prey].position;
                else prey=static_cast<size_t>(-1);
                const auto *enemy=FindCaveExplorer(npc.preyNpc);
                if (enemy && enemy->hp>0 && enemy->hostile) { preyNpc=enemy->profile.identity; target=enemy->position; }
            }
        }
        UpdateExplorerTalent(npc,dt);
        if (npc.stamina.Sleeping() || npc.sleepBlend>.05f || npc.hitTime>0 || npc.essenceDisabledUntil > m_essenceTime)
        {
            if (npc.skill != CaveExplorer::Skill::None)
            {
                npc.skill = CaveExplorer::Skill::None;
                npc.attackPhase = 0;
                npc.skillReady = 3.f;
            }
            continue;
        }
        if (npc.hostile && !pursuing && !seesPlayer && !npc.attackPhase)
        {
            if (!(npc.raider && npc.stamina.CanMove(npc.stats.MaxStamina()) && UpdateRaiderLoot(npc, target, dt)))
            {
                target = npc.position;
                npc.route.clear();
                npc.waypoint = 0;
            }
        }
        const bool combat=(npc.hostile && pursuing) || preyNpc || prey!=static_cast<size_t>(-1);
        const bool canFollow = !combat && !resting && !npc.hostile && !npc.returning;
        const bool following = canFollow && !m_night.rest;
        if (npc.followingPlayer != following)
        {
            npc.followingPlayer = following;
            npc.route.clear();
            npc.waypoint = 0;
            npc.routeAfter = 0;
        }
        if (AdvanceExplorerSkill(npc,dt)) continue;
        if (following && npc.attackPhase)
        {
            // No threat to fight. Discard the old strike before regrouping.
            npc.attackPhase=0;
            npc.attackTime=0;
            npc.attackTarget=static_cast<size_t>(-1);
            npc.attackNpc=0;
        }
        if (npc.attackPhase)
        {
            if (!npc.hostile)
            {
                prey=npc.attackTarget;
                if (ExplorerAttackTargetValid(npc)) target=m_caveMonsters[prey].position;
                else prey=static_cast<size_t>(-1);
                preyNpc=0;
                const auto *enemy=FindCaveExplorer(npc.attackNpc);
                if (enemy && enemy->hp>0 && enemy->hostile) { preyNpc=enemy->profile.identity; target=enemy->position; }
            }
            npc.attackTime -= dt * (npc.essencePoison > 0 ? Essence::PoisonScale : 1.f);
            if (npc.attackTime<=0)
            {
                if (npc.attackPhase==1)
                {
                    if (npc.hostile) target=m_player; // Strike-time range/LOS only; does not update pursuit memory.
                    const float dx = target.x-npc.position.x, dz = target.z-npc.position.z;
                    const auto strike = ranger && !npc.attackRanged ? MonsterAttack::Profile{1.8f,.50f,.70f} : style.attack;
                    const float side = dx*std::cos(npc.profile.yaw)+dz*std::sin(npc.profile.yaw);
                    if (npc.attackRanged)
                    {
                        npc.arrowEnd = npc.attackAim;
                        npc.arrowFlash = .23f;
                        npc.spiritShot = false;
                    }
                    const bool validPlayerTarget = npc.hostile && (npc.attackRanged ?
                        !m_inventory.Stamina().Sleeping() : seesPlayer);
                    if ((validPlayerTarget || (!npc.hostile && (preyNpc || prey!=static_cast<size_t>(-1)))) &&
                        (!npc.attackRanged || std::abs(side) <= .65f) &&
                        MonsterAttack::InRange(dx,dz,npc.profile.yaw,strike) &&
                        (npc.attackRanged ? ExplorerShotClear(npc,target) : CaveCombatSight(npc.position,target)))
                    {
                        if (npc.attackRanged) npc.arrowEnd = target;
                        if (npc.hostile) HitNightPlayer(npc,npc.attackRanged);
                        else if (preyNpc)
                        {
                            auto *enemy=FindCaveExplorer(preyNpc);
                            if (enemy)
                            {
                                RecordCaveAssaultAid(npc,*enemy);
                                HitNightNpc(*enemy,CombatStats::PhysicalDamage(npc.stats,enemy->stats),false,&npc.position);
                            }
                        }
                        else if (prey<m_caveMonsters.size())
                        {
                            auto &monster=m_caveMonsters[prey];
                            const float rear = dx*std::sin(monster.heading)-dz*std::cos(monster.heading);
                            const int base = CombatStats::PhysicalDamage(npc.stats,monster.stats);
                            const bool flank=skirmisher && rear < .35f*std::hypot(dx,dz);
                            const bool spirit=npc.attackRanged && npc.profile.combatTalent==NpcCombatTalent::SpiritArrow &&
                                npc.reserves>=16.f && npc.skillReady<=0;
                            if (spirit)
                            {
                                npc.reserves-=16.f;
                                npc.skillReady=5.f;
                                npc.arrowFlash=.42f;
                                npc.spiritShot=true;
                                m_systemMessages.Push(L"[정령 화살] "+npc.profile.name+L"의 화살이 적중했습니다.");
                            }
                            const int bonus=(flank ? base/3 : 0)+(npc.profile.combatRole==NpcCombatRole::Melee ? 10 : 0)+
                                (npc.reinforceTime>0 ? 6 : 0)+(spirit ? 11 : 0);
                            const int damage=MitigateCaveMonsterDamage(monster,base+bonus,npc.position,!npc.attackRanged);
                            if (npc.profile.combatTalent==NpcCombatTalent::GoblinVenom) ApplyEssencePoison(monster);
                            HitMonsterByExplorer(npc,monster,damage);
                        }
                    }
                    npc.attackPhase=2; npc.attackTime=strike.recovery;
                }
                else npc.attackPhase=0;
            }
            else if (npc.attackPhase == 2 && skirmisher && combat &&
                Separation(npc.position.x,npc.position.z,target.x,target.z) < 4.f &&
                npc.stamina.CanMove(npc.stats.MaxStamina()))
                StepExplorerAroundEnemy(npc,target,combatStep*.55f,false);
            continue;
        }
        const float enemyDistance = Separation(target.x,target.z,npc.position.x,npc.position.z);
        if ((!resting || combat) && !npc.returning && (!npc.hostile || (pursuing && !m_inventory.Stamina().Sleeping())))
        {
            if (BeginExplorerSkill(npc,prey,preyNpc,target)) continue;
        }
        if (combat && backline && (!npc.hostile || ranged) && enemyDistance < 3.5f && npc.stamina.CanMove(npc.stats.MaxStamina()) &&
            StepExplorerAroundEnemy(npc,target,combatStep,true)) continue;
        const bool toShoot = combat && ((ranged && enemyDistance<=attackStart) ||
            (npc.profile.combatTalent==NpcCombatTalent::IceAndCorrosion && npc.reserves>=16.f && enemyDistance<=12.f));
        const bool shotClear = !toShoot || ExplorerShotClear(npc,target);
        if (!shotClear && npc.stamina.CanMove(npc.stats.MaxStamina()) &&
            StepExplorerAroundEnemy(npc,target,combatStep,false)) continue;
        if (combat && !npc.hostile && skirmisher && prey<m_caveMonsters.size() &&
            enemyDistance<3.7f && npc.stamina.CanMove(npc.stats.MaxStamina()))
        {
            const auto &monster=m_caveMonsters[prey];
            const float front=(npc.position.z-target.z)*std::cos(monster.heading)-
                (npc.position.x-target.x)*std::sin(monster.heading);
            if (monster.companionTarget!=npc.profile.identity && front>.48f*enemyDistance &&
                StepExplorerAroundEnemy(npc,target,combatStep,false)) continue;
        }
        const auto *threat=guardian && !npc.hostile && prey<m_caveMonsters.size() ? &m_caveMonsters[prey] : nullptr;
        if (threat && threat->attackPhase==1 && enemyDistance<3.f &&
            (threat->companionTarget==npc.profile.identity || enemyDistance<2.2f))
        {
            npc.profile.yaw=std::atan2(npc.position.x-target.x,target.z-npc.position.z);
            npc.guardFlash=.15f;
            continue;
        }
        if (combat && shotClear && (!npc.hostile || seesPlayer) && enemyDistance<=attackStart && CaveCombatSight(npc.position,target) &&
            npc.stamina.TryAttack(npc.stats.MaxStamina(),CaveClockAccelerated()))
        {
            npc.attackPhase=1;
            npc.attackTarget=prey;
            npc.attackNpc=preyNpc;
            npc.attackTime=attack.windup;
            if (prey<m_caveMonsters.size())
            {
                npc.attackSpawn=m_caveMonsters[prey].spawn.id;
                npc.attackGeneration=m_caveMonsters[prey].generation;
            }
            npc.attackRanged=ranged;
            npc.attackAim=target;
            npc.profile.yaw=std::atan2(npc.position.x-target.x,target.z-npc.position.z);
            continue;
        }
        float holdRange=ranger && !ranged ? 1.3f : style.holdRange;
        if (combat && !npc.hostile && !ranger && backline && npc.reserves>=16.f) holdRange=7.f;
        if (guildMember && prey == partyThreat && prey < m_caveMonsters.size() &&
            enemyDistance <= holdRange && (!shotClear || !CaveCombatSight(npc.position,target)))
            holdRange = .4f; // Route around cover until the shared threat is actually in reach.
        if (threat && threat->companionTarget!=npc.profile.identity)
        {
            const auto *ally=FindCaveExplorer(threat->companionTarget);
            const V behind=ally && ally->hp>0 && !ally->hostile ? ally->position : m_player;
            const float gap=Separation(target.x,target.z,behind.x,behind.z);
            if (gap>1.3f && gap<9.f)
            {
                const float fraction=(std::min)(.6f,1.6f/gap);
                const V intercept{behind.x+(target.x-behind.x)*fraction,target.y,
                    behind.z+(target.z-behind.z)*fraction};
                if (m_caveLayout.Walkable(intercept.x,intercept.z,.6f) &&
                    CaveCombatSight(intercept,target))
                {
                    const float toIntercept=Separation(npc.position.x,npc.position.z,intercept.x,intercept.z);
                    if (toIntercept<.65f)
                    {
                        npc.profile.yaw=std::atan2(npc.position.x-target.x,target.z-npc.position.z);
                        continue;
                    }
                    target=intercept;
                    holdRange=.35f;
                }
            }
        }
        const V before=npc.position;
        if (canFollow) target=CaveFollowerTarget(followGap,npc.position,npc.routeAfter <= dt);
        const float moveBudget = following ? m_companionMoveBudget : combat ? combatStep : speed*dt*m_caveMovementScale;
        const bool followPlayerDirect = following && target.x==m_player.x && target.z==m_player.z &&
            Separation(npc.position.x,npc.position.z,target.x,target.z) <= followGap + moveBudget &&
            m_caveLayout.ClearWalk({npc.position.x,npc.position.z},{target.x,target.z},.55f);
        const float followStop = followPlayerDirect ? followGap : .05f;
        if (npc.stamina.CanMove(npc.stats.MaxStamina()))
            npc.profile.moving=MoveNightActor(npc.position,target,moveBudget,npc.route,npc.waypoint,
                npc.routeAfter,dt,combat ? holdRange : following ? followStop : .4f,
                .5f,following || combat);
        if (npc.profile.moving)
        { npc.profile.yaw=std::atan2(before.x-npc.position.x,npc.position.z-before.z);
          npc.profile.stride+=Separation(before.x,before.z,npc.position.x,npc.position.z)*5.f; }
        if (npc.returning && Separation(npc.position.x,npc.position.z,npc.goal.x,npc.goal.z)<.5f)
        {
            bool safe=true;
            for (const auto &monster:m_caveMonsters)
                if (Separation(npc.position.x,npc.position.z,monster.spawn.position.x,monster.spawn.position.z)<20.f ||
                    (monster.hp>0 && Separation(npc.position.x,npc.position.z,monster.position.x,monster.position.z)<20.f)) { safe=false; break; }
            npc.waitingProtected=safe; npc.returning=false;
        }
    }
}

bool PrototypeWorld::ThinkNightTarget(CaveMonster &monster,float dt,int &routeBudget)
{
    monster.companionSense-=dt;
    if (monster.companionSense<=0 && monster.attackPhase==0)
    {
        monster.companionSense=.2f;
        uint64_t chosen=0;
        float best=Separation(monster.position.x,monster.position.z,m_player.x,m_player.z);
        best=(std::min)(best,8.f);
        for (const auto &npc:m_caveExplorers)
        {
            if (npc.hp<=0 || npc.waitingProtected || npc.hostile) continue;
            const float distance=Separation(monster.position.x,monster.position.z,npc.position.x,npc.position.z);
            if ((distance<best || (monster.companionTarget==npc.profile.identity && distance<8.f)) &&
                ((!npc.guildPartySlot && npc.profile.identity != m_night.identity) || !EssenceHides(npc.position) ||
                 distance <= Essence::CamouflageRadius) &&
                CaveCombatSight(monster.position, npc.position))
            { best=distance; chosen=npc.profile.identity; }
        }
        monster.companionTarget=chosen;
        if (const auto *noticed = FindCaveExplorer(chosen))
        {
            monster.lastDanger = m_caveAiTime;
            monster.dangerPosition = noticed->position;
            monster.dangerNpc = chosen;
            if (noticed->guildPartySlot)
                MarkGuildPartyThreat(monster);
        }
    }
    auto *npc=FindCaveExplorer(monster.companionTarget);
    if (!npc || npc->hp<=0 || npc->waitingProtected || npc->hostile || monster.state==CaveMonster::State::Flee)
    { monster.companionTarget=0; return false; }
    monster.state=CaveMonster::State::Chase; monster.target=npc->position; monster.memory=3.f;
    monster.moving=false;
    const V before=monster.position;
    const auto profile = CaveAttackProfile(monster);
    if (routeBudget>0 || monster.routeTimer>0)
    {
        const bool search=monster.routeTimer<=0;
        const float speed = 1.6f * (monster.essencePoison > 0 ? Essence::PoisonScale : 1.f);
        monster.moving=MoveNightActor(monster.position,npc->position,dt*speed*MovementSpeedScale*m_caveMovementScale,monster.route,monster.waypoint,
            monster.routeTimer,dt,MonsterAttack::ApproachStop(profile));
        if (search) --routeBudget;
    }
    if (monster.moving) monster.heading=std::atan2(before.x-monster.position.x,monster.position.z-before.z);
    return true;
}
