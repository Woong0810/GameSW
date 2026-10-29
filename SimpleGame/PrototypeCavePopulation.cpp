#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <unordered_map>
#include <utility>

namespace
{
float DistanceSquared(float ax,float az,float bx,float bz)
{
    const float x=ax-bx,z=az-bz;
    return x*x+z*z;
}
uint64_t WaitingCellKey(int x,int z)
{
    return (static_cast<uint64_t>(static_cast<uint32_t>(x))<<32)|static_cast<uint32_t>(z);
}
}

bool PrototypeWorld::CaveExplorerNearby(V p,float radius) const
{
    for (const auto &npc:m_caveExplorers)
        if (npc.hp>0 && DistanceSquared(p.x,p.z,npc.position.x,npc.position.z)<radius*radius) return true;
    return false;
}

void PrototypeWorld::CreateCaveExplorers(const std::vector<NpcState> &profiles)
{
    m_caveExplorers.clear();
    m_caveRespawnCursor=0;
    m_caveRespawnCount=0;
    // One bounded placement pass on entry. Never search all monsters per frame.
    std::unordered_map<uint64_t,std::vector<V>> blockers;
    const auto addBlocker=[&](V p) {
        blockers[WaitingCellKey(CavePopulation::WaitingCell(p.x),CavePopulation::WaitingCell(p.z))].push_back(p);
    };
    for (const auto &monster:m_caveMonsters)
    {
        addBlocker({monster.spawn.position.x,.04f,monster.spawn.position.z});
        if (monster.hp>0) addBlocker(monster.position);
    }
    const auto clearOfSpawns=[&](V p) {
        const float clearance=CavePopulation::WaitingPlacementClearance;
        const int x0=CavePopulation::WaitingCell(p.x-clearance),x1=CavePopulation::WaitingCell(p.x+clearance);
        const int z0=CavePopulation::WaitingCell(p.z-clearance),z1=CavePopulation::WaitingCell(p.z+clearance);
        for (int z=z0;z<=z1;++z)
            for (int x=x0;x<=x1;++x)
            {
                const auto cell=blockers.find(WaitingCellKey(x,z));
                if (cell==blockers.end()) continue;
                for (V home:cell->second)
                    if (!CavePopulation::WaitingSpotClear(DistanceSquared(p.x,p.z,home.x,home.z))) return false;
            }
        return true;
    };
    std::vector<V> candidates;
    const auto &config=m_caveLayout.Settings();
    const int stride=(std::max)(4,(config.cells-4+159)/160); // At most 160 x 160 floor samples.
    for (int z=2;z<config.cells-2;z+=stride)
        for (int x=2;x<config.cells-2;x+=stride)
        {
            const auto point=m_caveLayout.Vertex(x,z);
            const V p{point.x,.04f,point.z};
            if (!m_caveLayout.Walkable(p.x,p.z,1.25f) || !clearOfSpawns(p) ||
                DistanceSquared(p.x,p.z,m_player.x,m_player.z)<16.f) continue;
            bool portal=false;
            for (const auto &entry:m_caveLayout.Portals())
                portal=portal || DistanceSquared(p.x,p.z,entry.x,entry.z)<144.f;
            if (!portal) candidates.push_back(p);
        }
    for (size_t i=0;i<CavePopulation::ExplorerLimit && !candidates.empty();++i)
    {
        const size_t first=(m_caveLayout.Settings().seed+i*candidates.size()/CavePopulation::ExplorerLimit)%candidates.size();
        size_t chosen=candidates.size();
        for (size_t trial=0;trial<candidates.size();++trial)
        {
            const size_t index=(first+trial)%candidates.size();
            if (!CaveExplorerNearby(candidates[index],12.f)) { chosen=index; break; }
        }
        if (chosen==candidates.size()) break;
        CaveExplorer npc;
        if (i<profiles.size()) npc.profile=profiles[i];
        else
        {
            auto &profile=npc.profile;
            profile.appearance=static_cast<int>(i%8);
            profile.race=profile.appearance<4 ? static_cast<NpcRace>(profile.appearance) : NpcRace::Beastman;
            if (profile.appearance>=4) profile.tribe=static_cast<BeastTribe>(profile.appearance-4);
            profile.female=(i%3)==1;
            profile.outfit=static_cast<int>(i%4);
            NpcSimulation::AssignIdentity(profile,7,1000,static_cast<unsigned>(i),&m_npcNames);
            NpcSimulation::ConfigureStreetLife(profile,static_cast<uint32_t>(profile.identity)^m_caveLayout.Settings().seed);
        }
        npc.profile.actor=npc.profile.socialPartner=0;
        npc.profile.waiting=npc.profile.yielding=npc.profile.moving=false;
        npc.profile.autonomous=false;
        npc.profile.blockedFor=0;
        npc.profile.routeCursor=0;
        npc.profile.route.clear();
        npc.profile.socialSpeech.clear();
        npc.profile.visiting=NpcWorkplace::PublicSpace;
        npc.profile.activity=NpcActivity::Rest;
        npc.profile.role=NpcRole::Explorer;
        npc.profile.occupation=NpcOccupation::Explorer;
        const bool barbarian=npc.profile.race==NpcRace::Barbarian;
        npc.stats={barbarian ? 16.f : 11.f,10.f,8.f,barbarian ? 220.f : 160.f,12.f,5.f,12.f};
        npc.hp=npc.stats.MaxHp();
        npc.position=candidates[chosen];
        npc.profile.position={npc.position.x,npc.position.y,npc.position.z};
        npc.profile.yaw=static_cast<float>(npc.profile.identity%6283u)*.001f;
        m_caveExplorers.push_back(std::move(npc));
    }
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
            CaveExplorerNearby(home,CavePopulation::WaitingNoSpawnRadius);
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

void PrototypeWorld::UpdateCaveExplorers(float)
{
    // Standing dialogue NPCs: synchronize presentation only; no AI ticks, routes, combat or farming.
    const auto started=std::chrono::steady_clock::now();
    m_caveExplorerPaths=0;
    for (auto &npc:m_caveExplorers)
    {
        if (!npc.profile.actor)
            npc.profile.actor=m_sceneGraph.Create("Waiting cave explorer "+std::to_string(npc.profile.identity),m_actorRoot);
        m_sceneGraph.SetEnabled(npc.profile.actor,npc.hp>0);
        ActorTransform transform;
        transform.position={npc.position.x,npc.position.y,npc.position.z};
        transform.yaw=npc.profile.yaw;
        m_sceneGraph.SetLocalTransform(npc.profile.actor,transform);
    }
    m_caveExplorerMs=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-started).count();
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
        const int pose=0; // Waiting explorers have no locomotion or attack simulation.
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
