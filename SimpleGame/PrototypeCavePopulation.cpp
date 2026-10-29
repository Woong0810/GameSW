#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <limits>
#include <utility>

namespace
{
float DistanceSquared(float ax, float az, float bx, float bz)
{
    const float x = ax-bx, z = az-bz;
    return x*x+z*z;
}
}

bool PrototypeWorld::CaveExplorerNearby(V p, float radius) const
{
    for (const auto &npc : m_caveExplorers)
        if (npc.hp > 0 && DistanceSquared(p.x,p.z,npc.position.x,npc.position.z) < radius*radius) return true;
    return false;
}

void PrototypeWorld::CreateCaveExplorers(const std::vector<NpcState> &profiles)
{
    m_caveExplorers.clear();
    m_caveExplorerAccumulator = 0;
    m_caveExplorerCursor = m_caveRespawnCursor = 0;
    m_caveRespawnCount = 0;
    for (size_t i=0;i<CavePopulation::ExplorerLimit;++i)
    {
        CaveExplorer npc;
        if (i < profiles.size()) npc.profile = profiles[i];
        else
        {
            auto &profile = npc.profile;
            profile.appearance = static_cast<int>(i%8);
            profile.race = profile.appearance < 4 ? static_cast<NpcRace>(profile.appearance) : NpcRace::Beastman;
            if (profile.appearance >= 4) profile.tribe = static_cast<BeastTribe>(profile.appearance-4);
            profile.female = (i%3)==1;
            profile.outfit = static_cast<int>(i%4);
            NpcSimulation::AssignIdentity(profile,7,1000,static_cast<unsigned>(i),&m_npcNames);
            NpcSimulation::ConfigureStreetLife(profile,static_cast<uint32_t>(profile.identity)^m_caveLayout.Settings().seed);
        }
        npc.profile.actor = npc.profile.socialPartner = 0;
        npc.profile.waiting=npc.profile.yielding=npc.profile.moving=false;
        npc.profile.blockedFor=0;
        npc.profile.routeCursor=0;
        npc.profile.socialSpeech.clear();
        npc.profile.visiting=NpcWorkplace::PublicSpace;
        npc.profile.role = NpcRole::Explorer;
        npc.profile.occupation = NpcOccupation::Explorer;
        npc.profile.route.clear();
        const bool barbarian = npc.profile.race == NpcRace::Barbarian;
        npc.stats = {barbarian ? 16.f : 11.f,10.f,8.f,barbarian ? 220.f : 160.f,12.f,5.f,12.f};
        npc.hp = npc.stats.MaxHp();
        // Three near the entry, the rest distributed over the real population sites.
        const V anchor = i<3 || m_caveMonsters.empty() ? m_player :
            m_caveMonsters[(i*7919u)%m_caveMonsters.size()].position;
        bool placed = false;
        for (int trial=0;trial<32;++trial)
        {
            const float angle = static_cast<float>(i)*2.399963f+trial*.392699f;
            const float radius = 8.f+static_cast<float>(trial%6)*2.f;
            const V p{anchor.x+std::cos(angle)*radius,.04f,anchor.z+std::sin(angle)*radius};
            if (!m_caveLayout.Walkable(p.x,p.z,1.25f) ||
                !m_caveLayout.ClearWalk({anchor.x,anchor.z},{p.x,p.z}) || CaveExplorerNearby(p,2.f)) continue;
            if (std::any_of(m_caveMonsters.begin(),m_caveMonsters.end(),[&](const CaveMonster &monster) {
                return monster.hp>0 && DistanceSquared(p.x,p.z,monster.position.x,monster.position.z)<6.25f;
            })) continue;
            npc.position = npc.goal = p;
            placed = true;
            break;
        }
        if (!placed) continue; // No forced placements inside walls or other characters.
        npc.profile.position = {npc.position.x,npc.position.y,npc.position.z};
        npc.decision = static_cast<float>(i)*.07f;
        m_caveExplorers.push_back(std::move(npc));
    }
}

bool PrototypeWorld::AdvanceCaveAgent(V &position, V goal, float speed, float dt,
    std::vector<CrystalCaveLayout::Point> &route, size_t &waypoint, float &retry, int &pathBudget)
{
    retry = (std::max)(0.f,retry-dt);
    if (std::hypot(goal.x-position.x,goal.z-position.z)<.25f) return false;
    if (waypoint>=route.size())
    {
        if (retry>0) return false;
        retry = .75f;
        route.clear();
        waypoint = 0;
        if (m_caveLayout.ClearWalk({position.x,position.z},{goal.x,goal.z})) route.push_back({goal.x,goal.z});
        else
        {
            if (pathBudget<=0) return false;
            --pathBudget; // Shared, bounded A* (the layout itself limits each search to 1,200 visits).
            route = m_caveLayout.FindRoute({position.x,position.z},{goal.x,goal.z});
        }
    }
    if (waypoint>=route.size()) return false;
    const auto target = route[waypoint];
    const float dx=target.x-position.x,dz=target.z-position.z,length=std::hypot(dx,dz);
    if (length<.25f) { ++waypoint; return false; }
    const float step=(std::min)(speed*dt,length);
    const V next{position.x+dx/length*step,position.y,position.z+dz/length*step};
    if (!m_caveLayout.Walkable(next.x,next.z,1.25f) ||
        !m_caveLayout.ClearWalk({position.x,position.z},{next.x,next.z}))
    {
        route.clear(); waypoint=0; return false;
    }
    position=next;
    return true;
}

PrototypeWorld::V PrototypeWorld::CaveMonsterPrey(const CaveMonster &monster) const
{
    return monster.explorerTarget>=0 && static_cast<size_t>(monster.explorerTarget)<m_caveExplorers.size() ?
        m_caveExplorers[monster.explorerTarget].position : m_player;
}

bool PrototypeWorld::ThinkCaveExplorerPrey(CaveMonster &monster,float dt,int &pathBudget,int &sightBudget)
{
    const bool playerAvailable=!m_observing && m_cavePlayerHp>0 && m_caveProtection<=0;
    if (monster.sleepRaider && m_inventory.Stamina().Sleeping()) monster.explorerTarget=-1;
    else if (monster.attackPhase==0 && m_caveAiTime>=monster.nextExplorerSense && sightBudget>0)
    {
        monster.nextExplorerSense=m_caveAiTime+.6f+static_cast<float>(monster.spawn.id%7)*.03f;
        float best=playerAvailable ? DistanceSquared(monster.position.x,monster.position.z,m_player.x,m_player.z) : 256.f;
        best=(std::min)(best,256.f);
        int nearest=-1;
        for (size_t i=0;i<m_caveExplorers.size();++i)
        {
            const auto &npc=m_caveExplorers[i];
            const float d=DistanceSquared(monster.position.x,monster.position.z,npc.position.x,npc.position.z);
            if (npc.hp>0 && d<best) { best=d; nearest=static_cast<int>(i); }
        }
        if (nearest>=0)
        {
            --sightBudget;
            const V p=m_caveExplorers[nearest].position;
            if (!m_caveLayout.ClearSight({monster.position.x,monster.position.z},{p.x,p.z})) nearest=-1;
        }
        if (monster.explorerTarget!=nearest)
        {
            monster.explorerTarget=nearest;
            monster.route.clear(); monster.waypoint=0; monster.routeTimer=0;
        }
    }
    if (monster.explorerTarget<0) return false;
    if (static_cast<size_t>(monster.explorerTarget)>=m_caveExplorers.size() || m_caveExplorers[monster.explorerTarget].hp<=0)
    {
        monster.explorerTarget=-1; monster.attackPhase=0; monster.route.clear(); return false;
    }
    const V prey=CaveMonsterPrey(monster);
    monster.state=CaveMonster::State::Chase;
    monster.memory=3.f;
    if (DistanceSquared(prey.x,prey.z,monster.target.x,monster.target.z)>4.f)
    { monster.route.clear(); monster.waypoint=0; }
    monster.target=prey;
    const auto &attack=MonsterAttack::Profiles[static_cast<int>(monster.spawn.monster)];
    const float distance=std::hypot(prey.x-monster.position.x,prey.z-monster.position.z);
    monster.moving=false;
    monster.heading=std::atan2(monster.position.x-prey.x,prey.z-monster.position.z);
    if (distance>MonsterAttack::ApproachStop(attack))
    {
        const V before=monster.position;
        const float speed=monster.spawn.monster==CrystalCaveLayout::Monster::BladeWolf ? 3.5f : 2.6f;
        monster.moving=AdvanceCaveAgent(monster.position,prey,speed,dt,monster.route,monster.waypoint,
                                      monster.routeTimer,pathBudget);
        monster.stride+=std::hypot(before.x-monster.position.x,before.z-monster.position.z)*5.f;
    }
    return true;
}

void PrototypeWorld::FinishCaveMonsterDeath(CaveMonster &monster,bool playerKill)
{
    if (monster.hp!=0 || monster.respawnMinute>=0) return;
    monster.respawnMinute=m_gameMinutes+CavePopulation::RespawnMinutes;
    if (playerKill) m_worldHistory.MonsterDefeated(monster.spawn.id,monster.generation);
    monster.attackPhase=0;
    StartCaveDeathDust(monster);
    DropCaveMagicStone(monster);
    const size_t victim=static_cast<size_t>(&monster-m_caveMonsters.data());
    for (size_t i=monster.groupBegin;i<monster.groupEnd;++i)
        if (i!=victim) ObserveCaveDeath(m_caveMonsters[i],victim);
}

void PrototypeWorld::UpdateCaveRespawns()
{
    if (!m_crystalCave || m_npcPaused || m_caveMonsters.empty()) return;
    int budget=CavePopulation::RespawnBudget;
    int occupancyBudget=CavePopulation::RespawnOccupancyChecks;
    const size_t checks=(std::min)(m_caveMonsters.size(),static_cast<size_t>(CavePopulation::RespawnChecks));
    for (size_t n=0;n<checks && budget>0;++n)
    {
        const size_t index=m_caveRespawnCursor++%m_caveMonsters.size();
        auto &old=m_caveMonsters[index];
        if (old.hp>0 || old.respawnMinute<0 || m_gameMinutes<old.respawnMinute) continue;
        const V home{old.spawn.position.x,.04f,old.spawn.position.z};
        const bool dust=old.deathDustToken && m_caveDeathDust[old.deathDustSlot].token==old.deathDustToken &&
            m_caveDeathDust[old.deathDustSlot].remaining>0;
        bool occupied=(!m_observing && m_cavePlayerHp>0 && DistanceSquared(home.x,home.z,m_player.x,m_player.z)<36.f) ||
            CaveExplorerNearby(home,2.5f);
        if (!CavePopulation::RespawnReady(old.hp,old.respawnMinute,m_gameMinutes,occupied,dust) ||
            !m_caveLayout.Walkable(home.x,home.z,1.25f)) continue;
        if (occupancyBudget<=0) break;
        --occupancyBudget;
        for (size_t i=0;i<m_caveMonsters.size();++i)
            if (i!=index && m_caveMonsters[i].hp>0 && DistanceSquared(home.x,home.z,
                m_caveMonsters[i].position.x,m_caveMonsters[i].position.z)<2.25f) { occupied=true; break; }
        if (occupied) continue;
        CaveMonster fresh;
        fresh.actor=old.actor; fresh.spawn=old.spawn; fresh.generation=old.generation+1;
        fresh.sleepRaider=old.sleepRaider; fresh.sleepTrap=old.sleepTrap;
        fresh.groupBegin=old.groupBegin; fresh.groupEnd=old.groupEnd;
        fresh.position=home; fresh.stats=MonsterStatus::For(fresh.spawn.monster); fresh.hp=fresh.stats.MaxHp();
        fresh.heading=static_cast<float>(fresh.spawn.id%1024u)*.006135923f;
        fresh.timer=1.f;
        old=std::move(fresh);
        if (old.sleepTrap<m_caveTraps.size()) m_caveTraps[old.sleepTrap].triggered=true;
        if (old.spawn.monster==CrystalCaveLayout::Monster::Goblin) old.sleepTrap=AddCaveTrap(index,old.sleepTrap);
        // Reviving a member invalidates cached group counts and observed-death bits.
        const unsigned bit=1u<<static_cast<unsigned>(index-old.groupBegin);
        for (size_t i=old.groupBegin;i<old.groupEnd;++i)
        { m_caveMonsters[i].observedDeaths&=~bit; m_caveMonsters[i].judgmentDirty=true; }
        --budget; ++m_caveRespawnCount;
    }
}

void PrototypeWorld::UpdateCaveExplorers(float dt)
{
    m_caveExplorerMs=0; m_caveExplorerPaths=0;
    if (!m_crystalCave || m_npcPaused || m_caveExplorers.empty()) return;
    const auto started=std::chrono::steady_clock::now();
    m_caveExplorerAccumulator=(std::min)(.3f,m_caveExplorerAccumulator+(std::max)(0.f,dt));
    int pathBudget=1;
    while (m_caveExplorerAccumulator>=CavePopulation::ExplorerTick)
    {
        m_caveExplorerAccumulator-=CavePopulation::ExplorerTick;
        const float step=CavePopulation::ExplorerTick;
        int decisions=2;
        const size_t first=m_caveExplorerCursor++%m_caveExplorers.size();
        for (size_t ordinal=0;ordinal<m_caveExplorers.size();++ordinal)
        {
            const size_t index=(first+ordinal)%m_caveExplorers.size();
            auto &npc=m_caveExplorers[index];
            npc.profile.moving=false;
            npc.hitTime=(std::max)(0.f,npc.hitTime-step);
            if (npc.hp<=0) continue;
            const V before=npc.position;
            const bool avoiding=AvoidCaveExplorerOverlap(index,step);
            npc.profile.position={npc.position.x,npc.position.y,npc.position.z};
            npc.decision-=step;
            if (npc.target<m_caveMonsters.size() && (m_caveMonsters[npc.target].hp<=0 ||
                m_caveMonsters[npc.target].generation!=npc.targetGeneration))
            { npc.target=CavePopulation::NoTarget; npc.attackPhase=0; npc.route.clear(); npc.decision=0; }
            if (npc.attackPhase>0)
            {
                if (CavePopulation::AdvanceAttack(npc.attackPhase,npc.attackTime,step))
                {
                    if (npc.target<m_caveMonsters.size())
                    {
                        auto &monster=m_caveMonsters[npc.target];
                        if (monster.hp>0 && monster.generation==npc.targetGeneration &&
                            DistanceSquared(npc.position.x,npc.position.z,monster.position.x,monster.position.z)<=
                            CavePopulation::MeleeRange*CavePopulation::MeleeRange &&
                            m_caveLayout.ClearSight({npc.position.x,npc.position.z},{monster.position.x,monster.position.z}))
                        {
                            const int damage=(std::min)(monster.hp,CombatStats::PhysicalDamage(npc.stats,monster.stats));
                            monster.hp-=damage;
                            const float dx=monster.position.x-npc.position.x,dz=monster.position.z-npc.position.z;
                            const float length=(std::max)(.001f,std::hypot(dx,dz));
                            monster.hitDirection={dx/length,0,dz/length};
                            monster.hitTime=HitFeedback::RecoilDuration;
                            MonsterJudgment::Damage(monster.judgment,damage,monster.stats.MaxHp());
                            monster.judgmentDirty=true;
                            if (monster.attackPhase==0) monster.explorerTarget=static_cast<int>(index);
                            if (monster.hp==0) { ++npc.kills; FinishCaveMonsterDeath(monster,false); }
                        }
                    }
                }
                npc.profile.activity=NpcActivity::Work;
                continue;
            }
            if (npc.decision<=0 && decisions>0)
            {
                --decisions; npc.decision=.6f;
                const size_t previousTarget=npc.target,previousLoot=npc.lootTarget;
                const V previousGoal=npc.goal;
                npc.target=npc.lootTarget=CavePopulation::NoTarget;
                float bestLoot=100.f;
                for (size_t i=0;i<m_caveLoot.size();++i)
                {
                    const auto &loot=m_caveLoot[i];
                    if (!loot.dropped || loot.collected || loot.delay>0) continue;
                    const float d=DistanceSquared(npc.position.x,npc.position.z,loot.position.x,loot.position.z);
                    if (d<bestLoot) { bestLoot=d; npc.lootTarget=i; }
                }
                float best=CavePopulation::HuntRadius*CavePopulation::HuntRadius;
                if (npc.lootTarget<m_caveLoot.size())
                {
                    const V p=m_caveLoot[npc.lootTarget].position;
                    if (!m_caveLayout.ClearSight({npc.position.x,npc.position.z},{p.x,p.z})) npc.lootTarget=CavePopulation::NoTarget;
                }
                for (size_t i=0;i<m_caveMonsters.size();++i)
                {
                    const auto &monster=m_caveMonsters[i];
                    bool avoided=false;
                    for (size_t a=0;a<npc.avoided.size();++a)
                        avoided=avoided || (npc.avoided[a]==i && m_caveAiTime<npc.avoidUntil[a]);
                    const float d=DistanceSquared(npc.position.x,npc.position.z,monster.position.x,monster.position.z);
                    if (!avoided && monster.hp>0 && d<best) { best=d; npc.target=i; }
                }
                if (npc.target<m_caveMonsters.size() && (best<16.f || npc.lootTarget==CavePopulation::NoTarget))
                {
                    npc.lootTarget=CavePopulation::NoTarget;
                    npc.targetGeneration=m_caveMonsters[npc.target].generation;
                    npc.goal=m_caveMonsters[npc.target].position;
                }
                else if (npc.lootTarget<m_caveLoot.size())
                { npc.target=CavePopulation::NoTarget; npc.goal=m_caveLoot[npc.lootTarget].position; }
                else
                {
                    npc.target=CavePopulation::NoTarget;
                    for (int attempt=0;attempt<8 && (npc.route.empty() || DistanceSquared(npc.goal.x,npc.goal.z,npc.position.x,npc.position.z)<1.f);++attempt)
                    {
                        const unsigned random=NpcSimulation::Random(npc.profile);
                        const float angle=static_cast<float>(random%6283u)*.001f;
                        V goal{npc.position.x+std::cos(angle)*12.f,.04f,npc.position.z+std::sin(angle)*12.f};
                        if (m_caveLayout.Walkable(goal.x,goal.z,1.25f) &&
                            m_caveLayout.ClearWalk({npc.position.x,npc.position.z},{goal.x,goal.z})) { npc.goal=goal; break; }
                    }
                }
                if (previousTarget!=npc.target || previousLoot!=npc.lootTarget ||
                    DistanceSquared(previousGoal.x,previousGoal.z,npc.goal.x,npc.goal.z)>4.f)
                { npc.route.clear(); npc.waypoint=0; }
            }
            if (npc.lootTarget<m_caveLoot.size())
            {
                auto &loot=m_caveLoot[npc.lootTarget];
                if (loot.collected || DistanceSquared(npc.position.x,npc.position.z,loot.position.x,loot.position.z)>144.f)
                { npc.lootTarget=CavePopulation::NoTarget; npc.decision=0; }
                else if (loot.delay<=0 && DistanceSquared(npc.position.x,npc.position.z,loot.position.x,loot.position.z)<2.25f &&
                    m_caveLayout.ClearSight({npc.position.x,npc.position.z},{loot.position.x,loot.position.z}))
                {
                    ++npc.stones;
                    npc.lootValue+=loot.item.assessedValue;
                    if (--loot.count==0) loot.collected=true;
                    npc.lootTarget=CavePopulation::NoTarget; npc.decision=0;
                }
            }
            if (npc.target<m_caveMonsters.size())
            {
                auto &monster=m_caveMonsters[npc.target];
                const float distance=std::hypot(monster.position.x-npc.position.x,monster.position.z-npc.position.z);
                npc.profile.yaw=std::atan2(npc.position.x-monster.position.x,monster.position.z-npc.position.z);
                if (distance<=CavePopulation::MeleeRange && m_caveLayout.ClearSight(
                    {npc.position.x,npc.position.z},{monster.position.x,monster.position.z}))
                { npc.attackPhase=1; npc.attackTime=CavePopulation::Windup; continue; }
                const float angle=static_cast<float>(index)*2.399963f;
                const V goal{monster.position.x+std::cos(angle)*.8f,.04f,monster.position.z+std::sin(angle)*.8f};
                if (DistanceSquared(goal.x,goal.z,npc.goal.x,npc.goal.z)>4.f) { npc.route.clear(); npc.waypoint=0; }
                npc.goal=goal;
            }
            const int budgetBefore=pathBudget;
            npc.profile.moving=AdvanceCaveAgent(npc.position,npc.goal,1.8f,step,npc.route,npc.waypoint,npc.routeAfter,pathBudget);
            npc.profile.moving=npc.profile.moving || avoiding;
            if (!npc.profile.moving && npc.route.empty() && pathBudget<budgetBefore)
            {
                const size_t a=npc.avoidCursor++%npc.avoided.size();
                npc.avoided[a]=npc.target; npc.avoidUntil[a]=m_caveAiTime+10.f;
                npc.target=npc.lootTarget=CavePopulation::NoTarget; npc.goal=npc.position; npc.decision=0;
            }
            if (npc.profile.moving)
            {
                npc.profile.yaw=std::atan2(before.x-npc.position.x,npc.position.z-before.z);
                npc.profile.stride+=std::hypot(before.x-npc.position.x,before.z-npc.position.z)*5.f;
            }
            npc.profile.position={npc.position.x,npc.position.y,npc.position.z};
            npc.profile.activity=npc.profile.moving ? NpcActivity::Travelling : NpcActivity::Rest;
        }
    }
    m_caveExplorerPaths=static_cast<unsigned>(1-pathBudget);
    m_caveExplorerMs=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-started).count();
}

bool PrototypeWorld::AvoidCaveExplorerOverlap(size_t index,float dt)
{
    auto &npc=m_caveExplorers[index];
    V push{};
    const auto separate=[&](V other,float side) {
        float dx=npc.position.x-other.x,dz=npc.position.z-other.z;
        float distance=std::hypot(dx,dz);
        if (distance>=1.1f) return;
        if (distance<.001f) { dx=side; dz=0; distance=1.f; }
        const float strength=1.1f-distance;
        push.x+=dx/distance*strength;
        push.z+=dz/distance*strength;
    };
    for (size_t i=0;i<m_caveExplorers.size();++i)
        if (i!=index && m_caveExplorers[i].hp>0) separate(m_caveExplorers[i].position,index<i ? -1.f : 1.f);
    if (!m_observing && m_cavePlayerHp>0) separate(m_player,index%2 ? -1.f : 1.f);
    const float length=std::hypot(push.x,push.z);
    if (length<.001f) return false;
    const float amount=(std::min)(length,.8f*dt);
    const V next{npc.position.x+push.x/length*amount,npc.position.y,npc.position.z+push.z/length*amount};
    if (!m_caveLayout.Walkable(next.x,next.z,1.25f) ||
        !m_caveLayout.ClearWalk({npc.position.x,npc.position.z},{next.x,next.z})) return false;
    npc.position=next;
    return true; // No hard collision, waiting state, destination change or extra path search.
}

void PrototypeWorld::DrawCaveExplorers()
{
    m_visibleCaveExplorers=0;
    const float scale=Scale(),w=static_cast<float>(m_renderer.Width()),h=static_cast<float>(m_renderer.Height());
    for (const auto &npc:m_caveExplorers)
    {
        if (npc.hp<=0) continue;
        const Point p=Project(npc.position);
        const float margin=3.f*scale;
        if (p.x<-margin || p.x>w+margin || p.y<-margin || p.y>h+margin) continue;
        ++m_visibleCaveExplorers;
        const int pose=npc.attackPhase==1 ? 3 : npc.profile.moving ? (std::sin(npc.profile.stride)>=0 ? 1 : 2) : 0;
        const BuildingPlacement placement={{1,0,InteriorProp::None,static_cast<int>(NpcRole::Explorer),pose,
            npc.profile.appearance,npc.profile.female,npc.profile.outfit},npc.position,npc.profile.yaw,{1,1,1}};
        if (m_renderer.QueueBuildingInstance(placement,1)) continue;
        ActorTransform transform;
        transform.position={npc.position.x,npc.position.y,npc.position.z};
        transform.yaw=npc.profile.yaw;
        for (const auto &face:m_buildingLibrary.Get(placement.model).faces)
        {
            Point points[3]; float depths[3];
            for (size_t i=0;i<3;++i)
            {
                const auto local=face.vertices[i];
                const auto world=transform.Apply({local.x,local.y,local.z});
                const auto v=View({world.x,world.y,world.z});
                points[i]={w*.5f+v.x*scale,h*.5f+v.y*scale}; depths[i]=-v.z/1200.f;
            }
            m_renderer.DepthTriangle(points[0],points[1],points[2],depths[0],depths[1],depths[2],face.color);
        }
    }
}
