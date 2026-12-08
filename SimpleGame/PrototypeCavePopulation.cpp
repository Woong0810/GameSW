#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <unordered_map>
#include <utility>

namespace
{
constexpr float RaiderSearchRadius = 8.f;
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

const PrototypeWorld::ExplorerCombatStyle &PrototypeWorld::ExplorerStyle(NpcCombatRole role)
{
    static constexpr ExplorerCombatStyle styles[] = {
        {PlayerStatus::GearId::Mace, CombatModels::Mace, {2.0f,.55f,.80f},1.7f,1.35f,.85f},
        {PlayerStatus::GearId::Sword, CombatModels::Sword, {2.65f,.85f,.96f},2.3f,1.95f,.95f},
        {PlayerStatus::GearId::Bow, CombatModels::Count, {9.f,.83f,1.12f},8.2f,7.f,.85f},
        {PlayerStatus::GearId::Count, CombatModels::Count, {8.f,.65f,1.38f},7.2f,6.2f,1.f},
        {PlayerStatus::GearId::Count, CombatModels::Sword, {1.75f,.30f,.55f},1.45f,1.15f,1.18f},
        {PlayerStatus::GearId::Count, CombatModels::Count, {1.8f,.52f,.85f},1.55f,1.25f,.85f}
    };
    switch (role)
    {
    case NpcCombatRole::Guardian: return styles[0];
    case NpcCombatRole::Ranged: return styles[2];
    case NpcCombatRole::Scout: return styles[3];
    case NpcCombatRole::Skirmisher: return styles[4];
    case NpcCombatRole::Caster: case NpcCombatRole::Support: return styles[5];
    default: return styles[1];
    }
}

bool PrototypeWorld::CaveExplorerNearby(V p,float radius) const
{
    for (const auto &npc:m_caveExplorers)
        if (npc.hp>0 && npc.waitingProtected && !npc.hostile &&
            DistanceSquared(p.x,p.z,npc.position.x,npc.position.z)<radius*radius) return true;
    return false;
}

void PrototypeWorld::RecordCaveAssault(const CaveExplorer &victim)
{
    if (std::any_of(m_caveAssaults.begin(), m_caveAssaults.end(), [&](const CaveAssault &assault) {
        return assault.victim == victim.profile.identity;
    })) return;
    CaveAssault assault{victim.profile.identity, {}, {}};
    constexpr float range = 14.f;
    for (auto &npc : m_caveExplorers)
    {
        if (&npc == &victim || npc.hp <= 0 || npc.stamina.Sleeping() ||
            DistanceSquared(m_player.x, m_player.z, npc.position.x, npc.position.z) > range * range ||
            DistanceSquared(victim.position.x, victim.position.z, npc.position.x, npc.position.z) > range * range)
            continue;
        const CrystalCaveLayout::Point view{npc.position.x, npc.position.z};
        if (m_caveLayout.ClearSight(view, {m_player.x, m_player.z}) &&
            m_caveLayout.ClearSight(view, {victim.position.x, victim.position.z}))
        {
            assault.eyewitnesses.push_back(npc.profile.identity);
            npc.relation.witnessedAssault = true;
            if (!npc.guildPartySlot || npc.hostile) continue;
            const auto personality = npc.profile.personality;
            const int trust = npc.relation.trust;
            NightRelation(npc,-12,-18);
            npc.assaultConversation = true;
            const bool defend = trust < 30 && (personality == NpcPersonality::Bold || personality == NpcPersonality::Proud);
            const bool leave = trust < 45 && (personality == NpcPersonality::Cautious || personality == NpcPersonality::Suspicious);
            if (!defend && !leave) continue;
            npc.guildPartySlot = 0;
            npc.hostile = defend;
            npc.assaultDefender = defend;
            npc.returning = !defend;
            npc.waitingProtected = false;
            npc.goal = npc.home;
            npc.lastSeenPlayer = m_player;
            npc.chaseMemory = defend ? 6.f : 0.f;
            npc.route.clear();
            npc.waypoint = 0;
            npc.routeAfter = 0;
            npc.attackPhase = 0;
            npc.skill = CaveExplorer::Skill::None;
            if (npc.profile.identity == m_night.identity)
                EndNightContract(L"동료가 선제 공격을 보고 교대 휴식을 중단했습니다.",false);
            m_systemMessages.Push(L"[파티] " + npc.profile.name + (defend ?
                L"이 선제 공격을 보고 파티를 떠나 무기를 들었습니다." : L"이 선제 공격을 보고 파티를 떠났습니다."),SystemMessageKind::Status);
        }
    }
    m_caveAssaults.push_back(std::move(assault));
}

void PrototypeWorld::RecordCaveAssaultAid(CaveExplorer &ally, const CaveExplorer &victim)
{
    if (!ally.guildPartySlot && ally.profile.identity != m_night.identity) return;
    for (auto &assault : m_caveAssaults)
        if (assault.victim == victim.profile.identity)
        {
            if (std::find(assault.accomplices.begin(),assault.accomplices.end(),ally.profile.identity) != assault.accomplices.end()) return;
            assault.accomplices.push_back(ally.profile.identity);
            ally.relation.aidedAssault = true;
            ally.assaultConversation = true;
            return;
        }
}

size_t PrototypeWorld::ReportCaveAssaults()
{
    const auto returned = [&](uint64_t identity) -> const NpcState * {
        const auto found = std::find_if(m_caveReturnees.begin(), m_caveReturnees.end(), [&](const NpcState &npc) {
            return npc.identity == identity;
        });
        return found == m_caveReturnees.end() ? nullptr : &*found;
    };
    size_t reports = 0;
    for (const auto &assault : m_caveAssaults)
    {
        const auto victim = m_caveExplorerMemory.find(assault.victim);
        if (victim == m_caveExplorerMemory.end()) continue;
        const auto *survivor = returned(assault.victim);
        const auto *reporter = survivor;
        std::vector<uint64_t> sources;
        if (survivor) sources.push_back(survivor->identity);
        for (const auto identity : assault.eyewitnesses)
        {
            if (std::find(assault.accomplices.begin(),assault.accomplices.end(),identity) != assault.accomplices.end()) continue;
            if (const auto *witness = returned(identity))
            {
                if (!reporter) reporter = witness;
                sources.push_back(witness->identity);
            }
        }
        if (reporter && m_worldHistory.ReportLabyrinthAssault(std::move(sources), victim->second.profile.name,
                reporter->name, survivor != nullptr, m_monitorClock)) ++reports;
    }
    m_caveAssaults.clear();
    return reports;
}

void PrototypeWorld::CreateCaveExplorers(const std::vector<NpcState> &profiles, const std::vector<V> &partySpawns)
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
                DistanceSquared(p.x,p.z,m_player.x,m_player.z)<16.f ||
                std::any_of(partySpawns.begin(),partySpawns.end(),[&](V spot) {
                    return DistanceSquared(p.x,p.z,spot.x,spot.z)<9.f;
                })) continue;
            bool portal=false;
            for (const auto &entry:m_caveLayout.Portals())
                portal=portal || DistanceSquared(p.x,p.z,entry.x,entry.z)<144.f;
            if (!portal) candidates.push_back(p);
        }
    for (size_t i=0;i<CavePopulation::ExplorerLimit;++i)
    {
        const bool party = i<partySpawns.size();
        V spawn;
        if (party) spawn=partySpawns[i];
        else
        {
            if (candidates.empty()) break;
            const size_t first=(m_caveLayout.Settings().seed+i*candidates.size()/CavePopulation::ExplorerLimit)%candidates.size();
            size_t chosen=candidates.size();
            for (size_t trial=0;trial<candidates.size();++trial)
            {
                const size_t index=(first+trial)%candidates.size();
                if (!CaveExplorerNearby(candidates[index],12.f)) { chosen=index; break; }
            }
            if (chosen==candidates.size()) break;
            spawn=candidates[chosen];
        }
        CaveExplorer npc;
        npc.floor = m_caveFloor;
        if (i<profiles.size()) npc.profile=profiles[i];
        else
        {
            auto &profile=npc.profile;
            size_t slot = i;
            // Returning explorers may already occupy a generated identity in the city roster.
            do
            {
                profile.appearance = static_cast<int>(slot % 8);
                profile.race = profile.appearance < 4 ? static_cast<NpcRace>(profile.appearance) : NpcRace::Beastman;
                profile.tribe = profile.appearance >= 4 ? static_cast<BeastTribe>(profile.appearance - 4) : BeastTribe::RedCat;
                profile.female = slot % 3 == 1;
                profile.outfit = static_cast<int>(slot % 4);
                NpcSimulation::AssignIdentity(profile, 7, 1000, static_cast<unsigned>(slot), &m_npcNames);
                ++slot;
            } while (std::any_of(profiles.begin(), profiles.end(), [&](const NpcState &existing) {
                         return existing.identity == profile.identity;
                     }) ||
                     std::any_of(m_caveExplorers.begin(), m_caveExplorers.end(), [&](const CaveExplorer &existing) {
                         return existing.profile.identity == profile.identity;
                     }));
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
        const bool barbarian=npc.profile.race==NpcRace::Barbarian;
        AssignExplorerCombat(npc.profile, Hash(static_cast<int>(npc.profile.identity)));
        npc.stats={barbarian ? 16.f : 11.f,10.f,8.f,barbarian ? 220.f : 160.f,12.f,5.f,12.f};
        switch (npc.profile.combatRole)
        {
        case NpcCombatRole::Guardian: npc.stats.vitality += 20.f; npc.stats.weaponPower -= 3.f; break;
        case NpcCombatRole::Scout: npc.stats.vitality -= 10.f; npc.stats.weaponPower -= 2.f; break;
        case NpcCombatRole::Ranged: npc.stats.vitality -= 15.f; npc.stats.weaponPower -= 5.f; break;
        case NpcCombatRole::Skirmisher: npc.stats.weaponPower -= 3.f; break;
        case NpcCombatRole::Support: case NpcCombatRole::Caster:
            npc.stats.vitality -= 18.f; npc.stats.weaponPower -= 8.f; break;
        default: npc.stats.weaponPower += 2.f; break;
        }
        const int veteran = (std::clamp)(9-npc.profile.explorerRank,0,2);
        npc.stats.vitality += 20.f*static_cast<float>(veteran);
        npc.stats.weaponPower += 3.f*static_cast<float>(veteran);
        npc.stats.physicalResistance += static_cast<float>(veteran);
        npc.hp=npc.stats.MaxHp();
        npc.position=spawn;
        if (party)
        {
            npc.guildPartySlot = static_cast<unsigned>(i+1);
            npc.waitingProtected = false;
            npc.profile.activity = NpcActivity::Travelling;
        }
        npc.profile.position={npc.position.x,npc.position.y,npc.position.z};
        npc.profile.yaw=static_cast<float>(npc.profile.identity%6283u)*.001f;
        npc.home=npc.goal=npc.position;
        const auto saved=m_caveExplorerMemory.find(npc.profile.identity);
        if (saved!=m_caveExplorerMemory.end())
        {
            if (saved->second.hp <= 0)
            {
                if (saved->second.floor != m_caveFloor) continue;
                npc = saved->second;
                npc.profile.actor = 0;
                npc.route.clear();
                npc.waypoint = 0;
            }
            else
            {
                npc.relation = saved->second.relation;
                npc.profile.greetings = saved->second.profile.greetings;
                npc.pack = saved->second.pack;
            }
        }
        else
        {
            const uint32_t seed = Hash(static_cast<int>(npc.profile.identity));
            const auto weapon = ExplorerStyle(npc.profile.combatRole).weapon;
            const auto *definition = PlayerStatus::GearDefinition(weapon);
            const float condition = .45f + static_cast<float>(seed % 31u) * .01f;
            if (definition) npc.pack.gear.push_back({weapon, definition->maxDurability * condition});
            if (npc.profile.combatRole == NpcCombatRole::Guardian)
            {
                const auto shield = PlayerStatus::GearId::SteelShield;
                npc.pack.gear.push_back({shield,PlayerStatus::GearDefinition(shield)->maxDurability * condition});
            }
            npc.pack.goods[static_cast<size_t>(TownGoods::Id::RockBread)] = 1u + seed % 3u;
            npc.pack.goods[static_cast<size_t>(TownGoods::Id::Jerky)] = (seed >> 8) % 2u;
            npc.pack.goods[static_cast<size_t>(TownGoods::Id::Bandage)] = (seed >> 10) % 2u;
        }
        if (!npc.relation.initialized)
        {
            npc.relation.initialized=true;
            const uint32_t seed=Hash(static_cast<int>(npc.profile.identity)^static_cast<int>(config.seed));
            npc.relation.malicious=npc.profile.race!=NpcRace::Barbarian &&
                npc.profile.personality!=NpcPersonality::Loyal && seed%100<10;
        }
        if (party) npc.relation.metPlayer = true;
        if (npc.hp > 0)
        {
            const uint32_t seed=Hash(static_cast<int>(npc.profile.identity)^static_cast<int>(config.seed));
            npc.stamina.Initialize(npc.stats.MaxStamina(),.4+(seed%4001)*.0001);
        }
        m_caveExplorers.push_back(std::move(npc));
    }
    RestoreCaveCorpses();
}

void PrototypeWorld::RestoreCaveCorpses()
{
    // Restore dead identities only in the field where they died.
    for (const auto &saved : m_caveExplorerMemory)
    {
        if (saved.second.hp>0 || saved.second.floor != m_caveFloor ||
            std::any_of(m_caveExplorers.begin(),m_caveExplorers.end(),
            [&](const CaveExplorer &npc) { return npc.profile.identity==saved.first; })) continue;
        auto corpse=saved.second;
        corpse.profile.actor=0;
        corpse.profile.moving=false;
        corpse.route.clear(); corpse.waypoint=0;
        m_caveExplorers.push_back(std::move(corpse));
    }
}

void PrototypeWorld::ApplyPlayerLevelStats()
{
    const unsigned level = PlayerProgression::Level(m_playerExperience);
    m_playerStats.SetContribution(PlayerStatus::Stat::Soul,PlayerStatus::Source::Permanent,
        static_cast<float>((level-1)*PlayerProgression::SoulPerLevel));
}

void PrototypeWorld::GainPlayerExperience(unsigned amount, const std::wstring &reason)
{
    if (!amount) return;
    const unsigned previous = PlayerProgression::Level(m_playerExperience);
    m_playerExperience += amount;
    m_systemMessages.Push(L"[경험치] "+reason+L" · +"+std::to_wstring(amount)+
        L" · 누적 "+std::to_wstring(m_playerExperience),SystemMessageKind::Gain);
    const unsigned level = PlayerProgression::Level(m_playerExperience);
    if (level==previous) return;
    ApplyPlayerLevelStats();
    for (unsigned reached=previous+1; reached<=level; ++reached)
        m_systemMessages.Push(L"[레벨업] 레벨 "+std::to_wstring(reached)+L" 달성 · 영혼력 +"+
            std::to_wstring(PlayerProgression::SoulPerLevel)+L" · 정수 보유 한도 "+
            std::to_wstring(reached)+L"개",SystemMessageKind::Gain);
}

void PrototypeWorld::FinishCaveMonsterDeath(CaveMonster &monster, bool playerKill, CaveExplorer *collector)
{
    if (monster.hp!=0 || monster.respawnMinute>=0) return;
    monster.respawnMinute=m_gameMinutes+CavePopulation::RespawnMinutes;
    monster.attackPhase=0;
    StartCaveDeathDust(monster);
    if (monster.summonedBy) return;
    if (playerKill || (collector && collector->guildPartySlot && !collector->hostile))
    {
        const auto kind = Essence::MonsterKind(monster.spawn.monster,monster.visual);
        auto &firstKillRecorded = m_firstMonsterKills[static_cast<size_t>(kind)];
        if (!firstKillRecorded)
        {
            firstKillRecorded = true;
            GainPlayerExperience(PlayerProgression::FirstKillExperience(monster.spawn.grade),
                std::wstring(CaveMonsterName(monster))+L" 최초 처치");
        }
    }
    if (playerKill)
    {
        m_worldHistory.MonsterDefeated(monster.spawn.id,monster.generation);
        OnEssenceKill();
    }
    DropCaveMagicStone(monster, collector);
    DropCaveEssence(monster);
    const size_t victim=static_cast<size_t>(&monster-m_caveMonsters.data());
    for (size_t i=monster.groupBegin;i<monster.groupEnd;++i)
        if (i!=victim) ObserveCaveDeath(m_caveMonsters[i],victim);
}

bool PrototypeWorld::CaveExplorer::Pack::Empty() const
{
    return gear.empty() && magicStones.empty() &&
        std::none_of(goods.begin(), goods.end(), [](unsigned count) { return count != 0; });
}

size_t PrototypeWorld::NearbyCaveCorpse(V position, float reach, const CaveExplorer *looter) const
{
    if (!looter && (m_observing || m_cavePlayerHp <= 0 || m_caveMapOpen || m_inventoryOpen ||
        m_dialogueNpc || m_playerAttackTime > 0 || m_inventory.Stamina().Sleeping() ||
        m_playerSleepBlend > .05f || m_essenceDashRemaining > 0 || !ActorActive(m_playerActor)))
        return m_caveExplorers.size();

    size_t nearest = m_caveExplorers.size();
    float best = reach * reach;
    for (size_t i = 0; i < m_caveExplorers.size(); ++i)
    {
        const auto &corpse = m_caveExplorers[i];
        if (corpse.hp > 0 || corpse.pack.Empty())
            continue;
        if (looter)
        {
            const auto &bag = looter->pack;
            bool fits = (!corpse.pack.gear.empty() && bag.gear.size() < PlayerStatus::GearCapacity) ||
                (!corpse.pack.magicStones.empty() && bag.magicStones.size() < ExplorerStoneCapacity);
            for (size_t good = 0; !fits && good < bag.goods.size(); ++good)
                fits = corpse.pack.goods[good] && bag.goods[good] < TownGoods::StackLimit;
            if (!fits)
                continue;
        }
        const float distance = DistanceSquared(position.x, position.z, corpse.position.x, corpse.position.z);
        if (distance <= best && m_caveLayout.ClearSight({position.x, position.z}, {corpse.position.x, corpse.position.z}))
        {
            best = distance;
            nearest = i;
        }
    }
    return nearest;
}

void PrototypeWorld::CollectCaveCorpse(CaveExplorer &corpse)
{
    auto &pack = corpse.pack;
    auto load = CarryLoad::Current(m_inventory, m_playerStats);
    auto capacity = CarryLoad::Capacity(m_inventory, m_playerStats);
    const auto fits = [&](CarryLoad::Load item) {
        return CarryLoad::Check(load, capacity, item) == CarryLoad::Limit::None;
    };
    const size_t gearBefore = pack.gear.size(), stonesBefore = pack.magicStones.size();
    pack.gear.erase(std::remove_if(pack.gear.begin(), pack.gear.end(), [&](const CaveExplorer::Gear &gear) {
        const auto item = CarryLoad::Gear(gear.id);
        if (!fits(item) || !m_playerStats.AddEquipment(gear.id, gear.durability))
            return false;
        load.Add(item);
        return true;
    }), pack.gear.end());
    pack.magicStones.erase(std::remove_if(pack.magicStones.begin(), pack.magicStones.end(),
        [&](MagicStoneItem stone) {
            if (!fits(CarryLoad::MagicStone) || !m_inventory.AddMagicStone(stone))
                return false;
            load.Add(CarryLoad::MagicStone);
            return true;
        }), pack.magicStones.end());
    const size_t stones = stonesBefore - pack.magicStones.size();
    m_caveStonesCollected += stones;
    unsigned goods = 0;
    for (const auto &entry : TownGoods::Catalog)
    {
        auto &count = pack.goods[static_cast<size_t>(entry.id)];
        const auto item = CarryLoad::Good(entry.id);
        while (count && fits(item) && m_inventory.AddGoods(entry.id, 1))
        {
            --count;
            ++goods;
            load.Add(item);
            if (entry.id == TownGoods::Id::Backpack)
                capacity.deciliters += CarryLoad::BackpackStorage;
        }
    }
    const size_t gear = gearBefore - pack.gear.size();
    if (gear || stones || goods)
        m_systemMessages.Push(L"[시체 수색] " + corpse.profile.name + L" · 장비 " + std::to_wstring(gear) +
            L"개 · 소모품 " + std::to_wstring(goods) + L"개 · 마석 " + std::to_wstring(stones) + L"개",
            SystemMessageKind::Gain);
    if (!pack.Empty())
        m_systemMessages.Push(L"[시체 수색] 소지 한도를 넘는 물건은 시체에 남겨뒀습니다.", SystemMessageKind::Status);
}

bool PrototypeWorld::UpdateRaiderLoot(CaveExplorer &npc, V &target, float dt)
{
    npc.corpseSearchAfter -= dt;
    auto *corpse = npc.corpseTarget ? FindCaveExplorer(npc.corpseTarget) : nullptr;
    if (npc.corpseSearchAfter <= 0)
    {
        npc.corpseSearchAfter = .5f;
        const size_t index = NearbyCaveCorpse(npc.position, RaiderSearchRadius, &npc);
        corpse = index < m_caveExplorers.size() ? &m_caveExplorers[index] : nullptr;
        const uint64_t nextTarget = corpse ? corpse->profile.identity : 0;
        if (npc.corpseTarget != nextTarget)
            npc.routeAfter = 0;
        npc.corpseTarget = nextTarget;
    }
    if (!corpse || corpse->hp > 0 || corpse->pack.Empty())
        return false;
    target = corpse->position;
    if (DistanceSquared(npc.position.x, npc.position.z, target.x, target.z) > CaveCorpseReach * CaveCorpseReach ||
        !m_caveLayout.ClearSight({npc.position.x, npc.position.z}, {target.x, target.z}))
        return true;

    auto &source = corpse->pack;
    auto &bag = npc.pack;
    const size_t gear = (std::min)(source.gear.size(), PlayerStatus::GearCapacity - bag.gear.size());
    bag.gear.insert(bag.gear.end(), source.gear.begin(), source.gear.begin() + gear);
    source.gear.erase(source.gear.begin(), source.gear.begin() + gear);
    const size_t stones = (std::min)(source.magicStones.size(), ExplorerStoneCapacity - bag.magicStones.size());
    bag.magicStones.insert(bag.magicStones.end(), source.magicStones.begin(), source.magicStones.begin() + stones);
    source.magicStones.erase(source.magicStones.begin(), source.magicStones.begin() + stones);
    unsigned goods = 0;
    for (size_t i = 0; i < source.goods.size(); ++i)
    {
        const unsigned amount = (std::min)(source.goods[i], TownGoods::StackLimit - bag.goods[i]);
        bag.goods[i] += amount;
        source.goods[i] -= amount;
        goods += amount;
    }
    if (gear || stones || goods)
        NightEventLog(npc.profile.name + L" · " + corpse->profile.name + L"의 소지품 " +
            std::to_wstring(gear + stones + goods) + L"개 회수", npc.profile.identity);
    npc.corpseTarget = 0;
    return false;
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
        if (old.summonedBy || old.hp>0 || old.respawnMinute<0 || m_gameMinutes<old.respawnMinute) continue;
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
        fresh.visual=old.visual;
        fresh.fieldCell=old.fieldCell;
        fresh.sleepRaider=old.sleepRaider; fresh.sleepTrap=old.sleepTrap;
        fresh.groupBegin=old.groupBegin; fresh.groupEnd=old.groupEnd;
        fresh.position=home; fresh.stats=old.stats; fresh.hp=fresh.stats.MaxHp();
        fresh.heading=static_cast<float>(fresh.spawn.id%1024u)*.006135923f;
        fresh.timer=1.f;
        old=std::move(fresh);
        if (old.sleepTrap < m_caveTraps.size())
        {
            m_caveTraps[old.sleepTrap].triggered = true;
            if (old.spawn.monster == CrystalCaveLayout::Monster::Goblin)
                old.sleepTrap = AddCaveTrap(index, old.sleepTrap);
        }
        // Reviving a member invalidates cached group counts and observed-death bits.
        const unsigned bit=1u<<static_cast<unsigned>(index-old.groupBegin);
        for (size_t i=old.groupBegin;i<old.groupEnd;++i)
        { m_caveMonsters[i].observedDeaths&=~bit; m_caveMonsters[i].judgmentDirty=true; }
        --budget; ++m_caveRespawnCount;
    }
}

void PrototypeWorld::UpdateCaveExplorers(float dt)
{
    // Only party members and the existing active explorers move.
    const auto started=std::chrono::steady_clock::now();
    m_caveExplorerPaths=0;
    UpdateNightCompanion(dt);
    for (auto &npc:m_caveExplorers)
    {
        if (dt > 0 && !m_npcPaused && npc.hp > 0)
        {
            npc.essencePoison = (std::max)(0.f, npc.essencePoison - dt);
            if (npc.essenceBleedTicks > 0)
            {
                npc.essenceBleedTick -= dt;
                if (npc.essenceBleedTick <= 0)
                {
                    const int ticks = (std::min)(npc.essenceBleedTicks,
                        1 + static_cast<int>((std::min)(4.f, -npc.essenceBleedTick)));
                    npc.essenceBleedTicks -= ticks;
                    npc.essenceBleedTick += static_cast<float>(ticks);
                    if (npc.hp > ticks) npc.hp -= ticks;
                    else HitNightNpc(npc, ticks, false);
                }
            }
        }
        if (!npc.profile.actor)
            npc.profile.actor=m_sceneGraph.Create("Waiting cave explorer "+std::to_string(npc.profile.identity),m_actorRoot);
        m_sceneGraph.SetEnabled(npc.profile.actor,true); // Dead bodies remain visible; HP gates all interactions/AI.
        ActorTransform transform;
        transform.position={npc.position.x,npc.position.y,npc.position.z};
        transform.yaw=npc.profile.yaw;
        npc.profile.position=transform.position;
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
        const bool dead=npc.hp<=0;
        const bool companion = npc.guildPartySlot || npc.profile.identity == m_night.identity;
        const bool camouflaged = !dead && !npc.hostile && companion &&
            EssenceHides(npc.position);
        if (!camouflaged) DrawExplorerCombatEffects(npc);
        const Point p=Project(npc.position);
        const float margin=3.f*scale;
        if (p.x<-margin || p.x>w+margin || p.y<-margin || p.y>h+margin) continue;
        ++m_visibleCaveExplorers;
        const bool movingPose = npc.profile.moving &&
            (!npc.attackPhase || (npc.attackPhase==2 && npc.profile.combatRole==NpcCombatRole::Skirmisher));
        const int pose = dead ? 0 : movingPose ? 1+static_cast<int>(npc.profile.stride)%2 : npc.attackPhase ? 3 : 0;
        const BuildingPlacement placement={{1,0,InteriorProp::None,static_cast<int>(NpcRole::Explorer),pose,
            npc.profile.appearance,npc.profile.female,npc.profile.outfit},npc.position,npc.profile.yaw,{1,1,1}};
        const auto visual = m_buildingLibrary.RafdoniaNpc(npc.profile.appearance, npc.profile.female,
            static_cast<int>(npc.profile.occupation), npc.profile.outfit, pose);
        const auto &mesh = visual.mesh ? *visual.mesh : m_buildingLibrary.Get(placement.model);
        const auto model = visual.mesh ? visual.modelId : PrototypeBuildingLibrary::ModelIndex(placement.model);
        // The CPU path also transforms held weapons with the sleeping or fallen body.
        if (!dead && npc.sleepBlend<=0 && !npc.hostile && !companion &&
            m_renderer.PrepareBuildingModel(model,mesh) && m_renderer.QueueBuildingMesh(model,placement,1)) continue;
        ActorTransform transform;
        transform.position={npc.position.x,npc.position.y,npc.position.z};
        transform.yaw=npc.profile.yaw;
        const auto projectLocal=[&](BuildingVector local) {
            const float t=dead ? 1.f : PlayerSleep::Ease(npc.sleepBlend),a=t*1.570796327f;
            const float y=local.y*std::cos(a)+local.z*std::sin(a)+.12f*std::sin(a);
            const float z=-local.y*std::sin(a)+local.z*std::cos(a)+.42f*t;
            const auto world=transform.Apply({local.x,y,z});
            return View({world.x,world.y,world.z});
        };
        const auto triangle=[&](BuildingVector a,BuildingVector b,BuildingVector c,Color color) {
            const V va=projectLocal(a),vb=projectLocal(b),vc=projectLocal(c);
            if (!dead && npc.hitTime>0) { color.g*=.5f; color.b*=.5f; }
            const Point pa{w*.5f+va.x*scale,h*.5f+va.y*scale},
                        pb{w*.5f+vb.x*scale,h*.5f+vb.y*scale}, pc{w*.5f+vc.x*scale,h*.5f+vc.y*scale};
            const float da = -va.z/1200.f, db = -vb.z/1200.f, dc = -vc.z/1200.f;
            if (camouflaged)
            {
                color.a *= Essence::CamouflageOpacity;
                m_transparentFaces.push_back({{pa, pb, pc}, {da, db, dc}, color, va.z + vb.z + vc.z});
            }
            else
                m_renderer.DepthTriangle(pa, pb, pc, da, db, dc, color);
        };
        for (const auto &face:mesh.faces)
        {
            triangle(face.vertices[0],face.vertices[1],face.vertices[2],face.color);
        }
        if (companion || npc.hostile || npc.returning)
        {
            const auto &style = ExplorerStyle(npc.profile.combatRole);
            const float height=NpcHeight(npc.profile.appearance);
            const V grip=visual.mesh ? visual.weaponGrip : V{.28f*height,.43f*height,.06f};
            const bool spear = style.weapon == PlayerStatus::GearId::Spear;
            const float tilt = dead ? .1f : spear ? (npc.attackPhase==2 ? 1.42f : 1.03f) :
                npc.attackPhase==1 ? -1.1f : npc.attackPhase==2 ? .8f : .1f;
            const auto weapon=[&](BuildingVector v) -> BuildingVector {
                return {grip.x+v.x,grip.y+v.y*std::cos(tilt)-v.z*std::sin(tilt),
                    grip.z+v.y*std::sin(tilt)+v.z*std::cos(tilt)};
            };
            const float relativeHeight = height / NpcHeight(0);
            const auto drawGear = [&](CombatModels::Id id,const auto &at) {
                const auto &gear = m_renderer.CombatMesh(id);
                for (size_t i = 0; i + 2 < gear.size(); i += 3)
                {
                    const auto &c = gear[i].color;
                    triangle(at(gear[i]),at(gear[i+1]),at(gear[i+2]),{c[0],c[1],c[2],c[3]});
                }
                return !gear.empty();
            };
            const bool crossbow=npc.profile.combatRole==NpcCombatRole::Scout;
            if (style.weapon == PlayerStatus::GearId::Bow || crossbow)
            {
                const float lift = !dead && npc.attackPhase==1 ? .10f*height : 0.f;
                const bool aiming = !dead && npc.attackPhase==1 && npc.attackRanged;
                const auto mounting = [&](const auto &v) -> BuildingVector {
                    return {grip.x+v.position[0]*relativeHeight,grip.y+lift+(v.position[1]+(crossbow ? .082f : 0.f))*relativeHeight,
                        grip.z+.15f+(v.position[2]+(crossbow ? .06f : 0.f))*relativeHeight};
                };
                if (drawGear(crossbow ? (aiming ? CombatModels::ScoutCrossbowDrawn : CombatModels::ScoutCrossbow) :
                    (aiming ? CombatModels::HuntingBowDrawn : CombatModels::HuntingBow),mounting))
                {
                    drawGear(CombatModels::ExplorerQuiver,[&](const auto &v) -> BuildingVector {
                        return {(.21f+v.position[0])*relativeHeight,.69f*height+v.position[1]*relativeHeight,
                            (-.28f+v.position[2])*relativeHeight};
                    });
                    if (aiming)
                        drawGear(crossbow ? CombatModels::CrossbowBolt : CombatModels::CommonArrow,[&](const auto &v) -> BuildingVector {
                            return {grip.x+v.position[0]*relativeHeight,grip.y+lift+(v.position[1]+(crossbow ? .156f : .035f))*relativeHeight,
                                grip.z+.15f+(v.position[2]-(crossbow ? .003f : .41f))*relativeHeight};
                        });
                    continue;
                }
                const float stringDraw = !dead && npc.attackPhase==1 ? -.26f*height : -.10f*height;
                const auto point = [&](float y,float z) -> BuildingVector {
                    if (crossbow) return {grip.x+y*height,grip.y+lift,grip.z+.15f+z*height};
                    return {grip.x,grip.y+lift+y*height,grip.z+.15f+z*height};
                };
                const BuildingVector bow[] = {point(-.33f,-.09f),point(-.20f,-.01f),point(0,.03f),
                                              point(.20f,-.01f),point(.33f,-.09f)};
                const auto ribbon = [&](BuildingVector a, BuildingVector b, float width, Color color) {
                    const BuildingVector outerA=crossbow ? BuildingVector{a.x,a.y+width,a.z} : BuildingVector{a.x+width,a.y,a.z};
                    const BuildingVector outerB=crossbow ? BuildingVector{b.x,b.y+width,b.z} : BuildingVector{b.x+width,b.y,b.z};
                    triangle(a,outerA,b,color);
                    triangle(b,outerA,outerB,color);
                };
                for (size_t i=1;i<std::size(bow);++i)
                    ribbon(bow[i-1],bow[i],.065f*relativeHeight,{.64f,.38f,.17f,1});
                const BuildingVector nock=point(0,stringDraw/height);
                ribbon(bow[0],nock,.016f,{.94f,.86f,.67f,1});
                ribbon(nock,bow[4],.016f,{.94f,.86f,.67f,1});
                if (crossbow) ribbon(point(0,-.24f),point(0,.22f),.08f,{.43f,.27f,.12f,1});
                if (!dead && npc.attackPhase==1 && npc.attackRanged)
                    ribbon(nock,point(0,.20f),.025f,{.88f,.91f,.96f,1});
                if (!dead && npc.arrowFlash > 0)
                {
                    const auto endpoint = transform.Inverse({npc.arrowEnd.x,npc.arrowEnd.y+.55f*height,npc.arrowEnd.z});
                    const BuildingVector start = point(0,.10f);
                    const auto flight = [&](float t) -> BuildingVector {
                        return {start.x+(endpoint.x-start.x)*t,start.y+(endpoint.y-start.y)*t,start.z+(endpoint.z-start.z)*t};
                    };
                    const float progress = (std::clamp)(1.f-npc.arrowFlash/(npc.spiritShot ? .42f : .23f),0.f,1.f);
                    const Color shot=npc.spiritShot ? Color{.56f,1,.68f,1} : Color{.96f,.80f,.41f,1};
                    ribbon(flight((std::max)(0.f,progress-.31f)),flight(progress),npc.spiritShot ? .10f : .052f,shot);
                }
                continue;
            }
            if (npc.profile.combatRole == NpcCombatRole::Caster || npc.profile.combatRole == NpcCombatRole::Support)
            {
                const auto staff = [&](const auto &v, float y) {
                    return weapon({v.position[0]*relativeHeight,(v.position[1]+y)*relativeHeight,v.position[2]*relativeHeight});
                };
                if (drawGear(CombatModels::ExplorerStaff,[&](const auto &v){ return staff(v,0.f); }))
                {
                    const bool divine = npc.profile.training == NpcTraining::Divine ||
                        npc.profile.combatTalent == NpcCombatTalent::DivineHealing || npc.profile.combatTalent == NpcCombatTalent::DivineWard;
                    drawGear(divine ? CombatModels::DivineHead : CombatModels::ArcaneHead,[&](const auto &v){ return staff(v,.755f); });
                    continue;
                }
            }
            const bool drawn = drawGear(style.mesh,[&](const auto &v) {
                const float length=npc.profile.combatRole==NpcCombatRole::Skirmisher ? .39f :
                    npc.profile.combatRole==NpcCombatRole::Melee ? 1.17f : .68f;
                return weapon({v.position[0] * .76f * relativeHeight,v.position[1] * length * relativeHeight,
                               v.position[2] * .76f * relativeHeight});
            });
            if (npc.profile.combatRole == NpcCombatRole::Guardian)
            {
                const bool raised = npc.guardFlash > 0 || (!npc.attackPhase &&
                    (npc.preyNpc || npc.preyTarget<m_caveMonsters.size()));
                drawGear(CombatModels::SteelShield,[&](const auto &v) -> BuildingVector {
                    return {-.27f*height+v.position[0]*relativeHeight,.42f*height+v.position[1]*relativeHeight+
                            (raised ? .18f : 0.f),.19f+v.position[2]*relativeHeight+(raised ? .19f : 0.f)};
                });
            }
            if (drawn) continue;
            const auto box=[&](float y,float width,float length,Color color) {
                BuildingVector v[8];
                for (int i=0;i<8;++i) v[i]=weapon({(i&1 ? .5f : -.5f)*width,
                    y+(i&2 ? length : 0),(i&4 ? .5f : -.5f)*width});
                constexpr int faces[12][3]={{0,2,3},{0,3,1},{4,5,7},{4,7,6},{0,1,5},{0,5,4},
                    {2,6,7},{2,7,3},{0,4,6},{0,6,2},{1,3,7},{1,7,5}};
                for (const auto &f:faces) triangle(v[f[0]],v[f[1]],v[f[2]],color);
            };
            const bool staff=npc.profile.combatRole==NpcCombatRole::Caster || npc.profile.combatRole==NpcCombatRole::Support;
            box(-.1f,.055f,staff || spear ? 1.35f : .65f,{.25f,.13f,.07f,1});
            box(staff || spear ? 1.22f : .45f,spear ? .095f : .18f,.23f,
                staff ? Color{.46f,.72f,.85f,1} : Color{.48f,.5f,.53f,1});
        }
    }
}
