#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

namespace
{
template<class Position>
float GroundGap(Position a, Position b)
{
    return std::hypot(a.x-b.x,a.z-b.z);
}

template<class Position>
bool Between(Position point, Position from, Position to, float radius)
{
    const float dx=to.x-from.x, dz=to.z-from.z;
    const float lengthSquared=dx*dx+dz*dz;
    if (lengthSquared < .01f) return false;
    const float x=point.x-from.x, z=point.z-from.z;
    const float projection=x*dx+z*dz;
    const float cross=x*dz-z*dx;
    return projection > 0 && projection < lengthSquared && cross*cross < radius*radius*lengthSquared;
}
}

const wchar_t *PrototypeWorld::ExplorerSkillName(CaveExplorer::Skill skill)
{
    using Skill = CaveExplorer::Skill;
    switch (skill)
    {
    case Skill::IceSpear: return L"얼음창";
    case Skill::BladeStorm: return L"칼날 폭풍";
    case Skill::Corrosion: return L"부식";
    case Skill::Heal: return L"치유";
    case Skill::Purify: return L"정화";
    case Skill::Ward: return L"신성 보호막";
    case Skill::Reinforce: return L"신성 강화";
    case Skill::GoblinTrap: return L"고블린 덫 설치";
    case Skill::Summon: return L"구울 소환";
    default: return L"";
    }
}

bool PrototypeWorld::ExplorerAttackTargetValid(const CaveExplorer &npc) const
{
    if (npc.attackTarget >= m_caveMonsters.size()) return false;
    const auto &monster=m_caveMonsters[npc.attackTarget];
    return monster.active && monster.hp>0 && monster.spawn.id==npc.attackSpawn &&
        monster.generation==npc.attackGeneration;
}

bool PrototypeWorld::ExplorerShotClear(const CaveExplorer &npc, V target) const
{
    if (!CaveCombatSight(npc.position,target)) return false;
    if (!npc.hostile && GroundGap(m_player,target) > .6f && Between(m_player,npc.position,target,.65f))
        return false;
    for (const auto &ally : m_caveExplorers)
        if (&ally != &npc && ally.hp > 0 && ally.hostile == npc.hostile &&
            GroundGap(ally.position,target) > .6f && Between(ally.position,npc.position,target,.58f))
            return false;
    return true;
}

void PrototypeWorld::UpdateExplorerTalent(CaveExplorer &npc, float dt)
{
    npc.skillReady=(std::max)(0.f,npc.skillReady-dt);
    npc.skillEffectTime=(std::max)(0.f,npc.skillEffectTime-dt);
    npc.wardTime=(std::max)(0.f,npc.wardTime-dt);
    npc.reinforceTime=(std::max)(0.f,npc.reinforceTime-dt);
    if (npc.skill==CaveExplorer::Skill::None && npc.profile.combatTalent!=NpcCombatTalent::None)
        npc.reserves=(std::min)(100.f,npc.reserves+2.5f*dt);
    if (!npc.hostile && npc.profile.fieldDuty==NpcFieldDuty::Scout && !npc.stamina.Sleeping())
    {
        npc.scoutAfter-=dt;
        if (npc.scoutAfter<=0)
        {
            npc.scoutAfter=.65f;
            ScoutNearbyTraps(npc);
        }
    }
    if (npc.essenceTrapTime>0)
    {
        npc.essenceTrapTime-=dt;
        if (npc.hostile)
        {
            if (!m_debugInvulnerable && GroundGap(m_player,npc.essenceTrap)<=Essence::TrapRadius)
            {
                npc.essenceTrapTime=0;
                m_inventory.InflictAilment(PlayerAilments::Kind::ParalyticPoison,{},0);
                m_systemMessages.Push(L"[정수·덫] "+npc.profile.name+L"의 덫에 걸려 마비독에 노출됐습니다.",
                    SystemMessageKind::Loss);
            }
        }
        else if (npc.essenceTrapTime>0)
        {
            for (auto &monster:m_caveMonsters)
                if (monster.hp>0 && monster.active && GroundGap(monster.position,npc.essenceTrap)<=Essence::TrapRadius)
                {
                    npc.essenceTrapTime=0;
                    ApplyEssencePoison(monster);
                    npc.skillEffect=CaveExplorer::Skill::GoblinTrap;
                    npc.skillEffectTime=.7f;
                    npc.skillPoint=monster.position;
                    m_systemMessages.Push(L"[정수·덫] "+npc.profile.name+L"의 덫이 발동했습니다.");
                    break;
                }
        }
    }
    auto &summon=npc.summon;
    if (summon.remaining<=0) return;
    summon.remaining-=dt;
    summon.strikeAfter-=dt;
    if (summon.hp<=0 || summon.remaining<=0)
    {
        summon.remaining=0;
        return;
    }
    const auto index=npc.preyTarget;
    CaveMonster *prey=!npc.hostile && index<m_caveMonsters.size() ? &m_caveMonsters[index] : nullptr;
    if (prey && (!prey->active || prey->hp<=0 || GroundGap(prey->position,npc.position)>15.f)) prey=nullptr;
    const bool huntPlayer=npc.hostile && npc.chaseMemory>0;
    const V goal=prey ? prey->position : huntPlayer ? npc.lastSeenPlayer : npc.position;
    const float gap=GroundGap(summon.position,goal);
    if (gap<.05f) return;
    const float dx=(goal.x-summon.position.x)/gap, dz=(goal.z-summon.position.z)/gap;
    summon.heading=std::atan2(-dx,dz);
    if (prey && gap<=1.55f && summon.strikeAfter<=0 && CaveCombatSight(summon.position,goal))
    {
        summon.strikeAfter=1.15f;
        HitMonsterByExplorer(npc,*prey,CombatStats::PhysicalDamage(MonsterStatus::AlliedGhoul,prey->stats));
        return;
    }
    if (huntPlayer && summon.strikeAfter<=0 && m_caveInvulnerability<=0 &&
        GroundGap(summon.position,m_player)<=1.55f && CaveCombatSight(summon.position,m_player))
    {
        CaveMonster swing;
        swing.spawn.monster=CrystalCaveLayout::Monster::Ghoul;
        swing.position=summon.position;
        swing.stats=MonsterStatus::AlliedGhoul;
        swing.heading=summon.heading;
        swing.explorerSummoner=npc.profile.identity;
        ReceiveMonsterAttack(swing,true,false);
        summon.strikeAfter=1.15f;
        return;
    }
    const float step=(std::min)(4.f*dt*m_caveMovementScale,gap-(prey || huntPlayer ? 1.4f : 1.8f));
    if (step<=0) return;
    const V next{summon.position.x+step*dx,summon.position.y,summon.position.z+step*dz};
    if (m_caveLayout.ClearWalk({summon.position.x,summon.position.z},{next.x,next.z},.48f))
        summon.position=next;
}

bool PrototypeWorld::TryExplorerSummonCover(const CaveMonster &monster, V protectedPosition)
{
    for (auto &npc:m_caveExplorers)
    {
        auto &summon=npc.summon;
        if (npc.hp<=0 || npc.hostile || summon.remaining<=0 || summon.hp<=0 ||
            GroundGap(monster.position,summon.position)>2.7f ||
            !Between(summon.position,monster.position,protectedPosition,.70f) ||
            !CaveCombatSight(monster.position,summon.position)) continue;
        m_systemMessages.Push(L"[소환수] 구울이 공격을 대신 받았습니다.");
        HitExplorerSummon(npc,CombatStats::PhysicalDamage(monster.stats,MonsterStatus::AlliedGhoul));
        return true;
    }
    return false;
}

void PrototypeWorld::HitExplorerSummon(CaveExplorer &npc, int damage)
{
    npc.summon.hp=(std::max)(0,npc.summon.hp-damage);
    if (npc.summon.hp>0) return;
    npc.summon.remaining=0;
    m_systemMessages.Push(L"[소환수] 구울이 타격을 받고 소멸했습니다.");
}

void PrototypeWorld::BuildExplorerSkillAssets()
{
    using Skill = CaveExplorer::Skill;
    const float reachSquared = 65.f*65.f;
    for (const auto &npc : m_caveExplorers)
    {
        const float dx = npc.position.x-m_player.x, dz = npc.position.z-m_player.z;
        if (npc.hp<=0 || dx*dx+dz*dz > reachSquared || (EssenceHides(npc.position) && !npc.hostile)) continue;
        if (npc.arrowFlash > 0)
        {
            const float t = 1.f-npc.arrowFlash/(npc.spiritShot ? .42f : .23f);
            const V start{npc.position.x,npc.position.y+1.14f,npc.position.z};
            const V end{npc.arrowEnd.x,npc.arrowEnd.y+1.14f,npc.arrowEnd.z};
            BuildArrowFlight(npc.spiritShot ? CombatModels::SpiritArrowFx :
                npc.profile.combatRole == NpcCombatRole::Scout ? CombatModels::CrossbowBolt : CombatModels::CommonArrow,start,end,t,.85f);
        }
        if (npc.summon.remaining > 15.3f && npc.summon.remaining <= 16.f)
            BuildCombatProp(CombatModels::GhoulSummonFx,npc.summon.position,npc.profile.yaw,1.f,
                (npc.summon.remaining-15.3f)/.7f);
        if (npc.essenceTrapTime > 0.f)
            PlaceRemaining(RemainingModels::Asset::player_goblin_essence_trap,npc.essenceTrap);
        if (npc.skillEffectTime <= 0.f) continue;
        CombatModels::Id id = CombatModels::Count;
        switch (npc.skillEffect)
        {
        case Skill::IceSpear: id=CombatModels::IceSpearFx; break;
        case Skill::BladeStorm: id=CombatModels::BladeStormFx; break;
        case Skill::Corrosion: id=CombatModels::CorrosionFx; break;
        case Skill::Heal: id=CombatModels::DivineHealFx; break;
        case Skill::Purify: id=CombatModels::DivinePurifyFx; break;
        case Skill::Ward: id=CombatModels::DivineWardFx; break;
        case Skill::Reinforce: id=CombatModels::DivineReinforceFx; break;
        default: break;
        }
        const float fade = (std::clamp)(npc.skillEffectTime/.85f,0.f,1.f);
        if (id == CombatModels::IceSpearFx)
            BuildArrowFlight(id,{npc.position.x,npc.position.y+1.15f,npc.position.z},
                {npc.skillPoint.x,npc.skillPoint.y+1.15f,npc.skillPoint.z},1.f-fade,1.f);
        else if (id != CombatModels::Count)
            BuildCombatProp(id,npc.skillPoint,-npc.profile.yaw,.84f+.16f*(1.f-fade),fade);
    }
}

void PrototypeWorld::DrawExplorerCombatEffects(const CaveExplorer &npc)
{
    using Skill = CaveExplorer::Skill;
    const float width=static_cast<float>(m_renderer.Width()), height=static_cast<float>(m_renderer.Height());
    const auto &summon=npc.summon;
    if (npc.hp>0 && summon.remaining>0 && summon.hp>0)
    {
        const auto pose=MonsterAttack::Sample(2,summon.strikeAfter>.82f ? 2 : 0,summon.strikeAfter);
        const CombatModels::Instance instance{summon.position.x,summon.position.y,summon.position.z,.85f,
            std::cos(summon.heading),std::sin(summon.heading),{pose.lean,pose.crouch,pose.twist,0},
            {pose.leftPitch,pose.rightPitch,pose.leftRoll,pose.rightRoll},{.8f,0,0,0},{}};
        const Point p=Project(summon.position);
        if (p.x>=0 && p.y>=0 && p.x<=width && p.y<=height &&
            CaveCombatSight(m_player,summon.position))
        {
            m_renderer.QueueCombatMonster(CombatModels::Ghoul,instance);
            DrawEssenceSign({summon.position.x,summon.position.y+1.55f,summon.position.z},L"소환 구울",
                npc.hostile ? Color{1,.52f,.34f,1} : Color{.55f,.9f,1,1});
        }
    }
    if (npc.hp<=0 || (npc.skill==Skill::None && npc.skillEffectTime<=0)) return;
    const bool casting=npc.skill!=Skill::None;
    const Skill skill=casting ? npc.skill : npc.skillEffect;
    const bool divine=skill==Skill::Heal || skill==Skill::Ward || skill==Skill::Purify || skill==Skill::Reinforce;
    Color color=divine ? Color{1,.85f,.40f,.95f} : skill==Skill::GoblinTrap || skill==Skill::Corrosion ?
        Color{.59f,1,.32f,.94f} : Color{.52f,.87f,1,.94f};
    const V center=casting && skill!=Skill::BladeStorm ? npc.position : casting ? npc.attackAim : npc.skillPoint;
    const Point p=Project(center);
    if (p.x<0 || p.y<0 || p.x>width || p.y>height ||
        !CaveCombatSight(m_player,center)) return;
    const float fade=casting ? .65f+.29f*std::sin(npc.attackTime*19.f) : npc.skillEffectTime/.85f;
    color.a*=fade;
    const float radius=skill==Skill::BladeStorm ? 2.8f : casting ? .75f : .85f+(1.f-fade)*.55f;
    for (int slice=0;slice<16;++slice)
    {
        const float a=static_cast<float>(slice)*.3926991f, b=a+.3926991f;
        m_renderer.Line(Project({center.x+radius*std::cos(a),center.y+.07f,center.z+radius*std::sin(a)}),
            Project({center.x+radius*std::cos(b),center.y+.07f,center.z+radius*std::sin(b)}),2.2f,color);
    }
    if (!casting && (skill==Skill::IceSpear || divine))
        m_renderer.Line(Project({npc.position.x,npc.position.y+1.1f,npc.position.z}),
            Project({center.x,center.y+.8f,center.z}),skill==Skill::IceSpear ? 4.f : 2.f,color);
    DrawEssenceSign({center.x,center.y+1.8f,center.z},ExplorerSkillName(skill),color);
}

void PrototypeWorld::HitMonsterByExplorer(CaveExplorer &npc, CaveMonster &monster, int damage)
{
    const int received=(std::min)(damage,monster.hp);
    if (received<=0) return;
    monster.hp-=received;
    OnCaveMonsterDamaged(monster);
    NoteCaveHit(monster,received,npc.position,npc.profile.identity);
    monster.companionTarget=npc.profile.identity;
    StartCaveHitFeedback(monster,monster.position,false);
    if (monster.hp==0) FinishCaveMonsterDeath(monster,false,&npc);
}

bool PrototypeWorld::BeginExplorerSkill(CaveExplorer &npc, size_t monster, uint64_t hostile, V target)
{
    using Skill = CaveExplorer::Skill;
    using Talent = NpcCombatTalent;
    const Talent talent=npc.profile.combatTalent;
    if (npc.skillReady>0 || talent==Talent::None || talent==Talent::SpiritArrow) return false;
    Skill skill=Skill::None;
    float cost=0, windup=0;
    uint64_t allyId=0;
    const bool threat=monster<m_caveMonsters.size() || hostile || npc.hostile;
    const auto reachable=[&](V point, float range) {
        return GroundGap(point,npc.position)<=range && CaveCombatSight(npc.position,point);
    };
    if (!npc.hostile && (talent==Talent::DivineHealing || talent==Talent::DivineWard))
    {
        float priority=0;
        const auto consider=[&](uint64_t identity, V point, int hp, int maximum, bool afflicted, float ward) {
            if (hp<=0 || !reachable(point,10.f)) return;
            const float missing=1.f-static_cast<float>(hp)/static_cast<float>(maximum);
            Skill aid=Skill::None;
            float score=0;
            if (talent==Talent::DivineHealing)
            {
                if (missing>=.30f) { aid=Skill::Heal; score=missing; }
                if (afflicted && missing<.65f && npc.reserves>=18.f) { aid=Skill::Purify; score=.63f; }
            }
            else if (threat && missing>=.40f && ward<=0 && identity!=npc.profile.identity)
            {
                aid=Skill::Ward;
                score=missing;
            }
            if (score<=priority) return;
            priority=score;
            skill=aid;
            allyId=identity;
            target=point;
        };
        consider(0,m_player,m_cavePlayerHp,m_playerStats.Combat().MaxHp(),
            m_inventory.Ailments().poison>0 || m_inventory.Ailments().bleeding>0,m_cavePlayerWard);
        for (const auto &ally:m_caveExplorers)
            if (!ally.hostile && (ally.guildPartySlot || ally.profile.identity==m_night.identity))
                consider(ally.profile.identity,ally.position,ally.hp,ally.stats.MaxHp(),
                    ally.essencePoison>0 || ally.essenceBleedTicks>0,ally.wardTime);
        if (skill==Skill::None && talent==Talent::DivineWard && threat && npc.reinforceTime<=0 &&
            npc.hp*5 <= npc.stats.MaxHp()*3)
        {
            skill=Skill::Reinforce;
            allyId=npc.profile.identity;
            target=npc.position;
        }
        cost=skill==Skill::Purify ? 18.f : 27.f;
        windup=skill==Skill::Heal ? .85f : .65f;
    }
    else if (threat && reachable(target,12.f))
    {
        if (talent==Talent::IceAndCorrosion)
        {
            unsigned clustered=0;
            if (monster<m_caveMonsters.size() && npc.reserves>=34.f)
                for (const auto &nearby:m_caveMonsters)
                    if (nearby.hp>0 && nearby.active && GroundGap(nearby.position,target)<2.8f &&
                        CaveCombatSight(target,nearby.position) && ++clustered>=3) break;
            if (clustered>=3) { skill=Skill::BladeStorm; cost=34; windup=1.15f; }
            else if (monster<m_caveMonsters.size() && npc.reserves>=23.f &&
                m_caveMonsters[monster].stats.physicalResistance>=12.f &&
                m_caveMonsters[monster].corrosionUntil<=m_essenceTime)
            { skill=Skill::Corrosion; cost=23; windup=.85f; }
            else if (ExplorerShotClear(npc,target)) { skill=Skill::IceSpear; cost=16; windup=.75f; }
        }
        else if (talent==Talent::GoblinVenom && npc.essenceTrapTime<=0 && GroundGap(target,npc.position)<=4.f)
        {
            skill=Skill::GoblinTrap; cost=18; windup=.55f;
        }
        else if (talent==Talent::CallGhoul && npc.summon.remaining<=0)
        {
            skill=Skill::Summon; cost=42; windup=1.25f; target=npc.position;
        }
    }
    if (skill==Skill::None || npc.reserves<cost)
    {
        npc.skillReady=.35f;
        return false;
    }
    npc.reserves-=cost;
    npc.skill=skill;
    npc.skillTarget=allyId;
    npc.attackTarget=monster;
    npc.attackNpc=hostile;
    if (monster<m_caveMonsters.size())
    {
        npc.attackSpawn=m_caveMonsters[monster].spawn.id;
        npc.attackGeneration=m_caveMonsters[monster].generation;
    }
    npc.attackAim=target;
    npc.attackPhase=1;
    npc.attackTime=windup;
    npc.attackRanged=false;
    if (GroundGap(npc.position,target)>.05f)
        npc.profile.yaw=std::atan2(npc.position.x-target.x,target.z-npc.position.z);
    return true;
}

bool PrototypeWorld::AdvanceExplorerSkill(CaveExplorer &npc, float dt)
{
    using Skill = CaveExplorer::Skill;
    const Skill skill=npc.skill;
    if (skill==Skill::None) return false;
    if (npc.attackPhase!=1)
    {
        npc.skill=Skill::None;
        npc.skillReady=3.f;
        return true;
    }
    npc.attackTime-=dt*(npc.essencePoison>0 ? Essence::PoisonScale : 1.f);
    if (npc.attackTime>0) return true;
    npc.skill=Skill::None;
    npc.attackPhase=2;
    npc.attackTime=.5f;
    npc.skillReady=skill==Skill::Summon ? 24.f : skill==Skill::GoblinTrap ? Essence::TrapCooldown :
        skill==Skill::Ward || skill==Skill::Reinforce ? 9.f : skill==Skill::Heal || skill==Skill::Purify ? 6.f : 2.8f;
    V point=npc.attackAim;
    bool landed=false;
    if (skill==Skill::Heal || skill==Skill::Purify || skill==Skill::Ward || skill==Skill::Reinforce)
    {
        auto *ally=FindCaveExplorer(npc.skillTarget);
        if (npc.skillTarget && (!ally || ally->hostile || ally->waitingProtected)) return true;
        int &hp=ally ? ally->hp : m_cavePlayerHp;
        const int maxHp=ally ? ally->stats.MaxHp() : m_playerStats.Combat().MaxHp();
        point=ally ? ally->position : m_player;
        if (hp<=0 || GroundGap(npc.position,point)>11.f || !CaveCombatSight(npc.position,point)) return true;
        if (skill==Skill::Heal || skill==Skill::Reinforce)
        {
            const int healed=(std::min)(maxHp-hp,skill==Skill::Heal ? 36 : 20);
            hp+=healed;
            if (skill==Skill::Reinforce) npc.reinforceTime=8.f;
            landed=healed>0 || skill==Skill::Reinforce;
        }
        else if (skill==Skill::Ward)
        {
            (ally ? ally->wardTime : m_cavePlayerWard)=6.f;
            landed=true;
        }
        else if (ally)
        {
            landed=ally->essenceBleedTicks>0 || ally->essencePoison>0;
            ally->essencePoison=ally->essenceBleedTick=0;
            ally->essenceBleedTicks=0;
        }
        else
        {
            landed=m_inventory.Ailments().poison>0 || m_inventory.Ailments().bleeding>0;
            if (landed) m_inventory.ClearAilments();
        }
        if (landed)
            m_systemMessages.Push(L"[신성력] " + npc.profile.name+L" → "+
                (ally ? ally->profile.name : L"플레이어")+L" · "+ExplorerSkillName(skill),SystemMessageKind::Gain);
    }
    else if (skill==Skill::Summon)
    {
        npc.summon={npc.position,16.f,.65f,npc.profile.yaw,44};
        landed=true;
    }
    else if (skill==Skill::GoblinTrap)
    {
        if (!m_caveLayout.Walkable(point.x,point.z,.45f) || !CaveCombatSight(npc.position,point)) return true;
        npc.essenceTrap=point;
        npc.essenceTrapTime=12.f;
        landed=true;
    }
    else if (skill==Skill::BladeStorm)
    {
        if (!CaveCombatSight(npc.position,point)) return true;
        unsigned hits=0;
        for (auto &monster:m_caveMonsters)
        {
            if (monster.hp<=0 || !monster.active || GroundGap(monster.position,point)>2.8f ||
                !CaveCombatSight(point,monster.position)) continue;
            HitMonsterByExplorer(npc,monster,(std::max)(1,25-static_cast<int>(monster.stats.magicResistance)));
            if (++hits==6) break;
        }
        landed=true;
    }
    else if (ExplorerAttackTargetValid(npc))
    {
        auto &monster=m_caveMonsters[npc.attackTarget];
        point=monster.position;
        if (GroundGap(npc.position,point)>12.f ||
            (skill==Skill::IceSpear ? !ExplorerShotClear(npc,point) : !CaveCombatSight(npc.position,point))) return true;
        if (skill==Skill::Corrosion) monster.corrosionUntil=m_essenceTime+8.f;
        HitMonsterByExplorer(npc,monster,(std::max)(1,(skill==Skill::IceSpear ? 28 : 10)-
            static_cast<int>(monster.stats.magicResistance)));
        landed=true;
    }
    else if (skill==Skill::IceSpear && npc.attackNpc)
    {
        auto *enemy=FindCaveExplorer(npc.attackNpc);
        if (!enemy || enemy->hp<=0 || !enemy->hostile) return true;
        point=enemy->position;
        if (GroundGap(npc.position,point)>12.f || !ExplorerShotClear(npc,point)) return true;
        RecordCaveAssaultAid(npc,*enemy);
        HitNightNpc(*enemy,26,false);
        landed=true;
    }
    else if (skill==Skill::IceSpear && npc.hostile)
    {
        if (GroundGap(m_player,point)>1.25f || GroundGap(npc.position,m_player)>12.f ||
            !ExplorerShotClear(npc,m_player)) return true;
        point=m_player;
        HitNightPlayer(npc,true);
        landed=true;
    }
    if (landed)
    {
        npc.skillEffect=skill;
        npc.skillPoint=point;
        npc.skillEffectTime=.85f;
        if (skill!=Skill::Heal && skill!=Skill::Purify && skill!=Skill::Ward && skill!=Skill::Reinforce)
            m_systemMessages.Push(L"[전투] " + npc.profile.name+L" · "+ExplorerSkillName(skill),SystemMessageKind::Status);
    }
    return true;
}
