#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <unordered_map>
#include <utility>

namespace
{
const wchar_t *MonitorAction(const NpcState &npc)
{
    if (npc.socialPartner) return npc.passingChat ? L"이동 중 인사" : L"잡담";
    if (npc.waiting) return L"플레이어 통행 대기";
    if (npc.moving) return npc.yielding ? L"간격 확보하며 이동" : L"이동";
    if (NpcOccupationIsStationary(npc.occupation)) return L"시설 서비스";
    if (npc.activity == NpcActivity::Browsing) return NpcVisitName(npc.visiting);
    if (npc.activity == NpcActivity::Unreachable) return L"경로 없음";
    return L"휴식";
}

long long UnixMilliseconds()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

float Finite(float value) { return std::isfinite(value) ? value : 0; }
}

void PrototypeWorld::ResetMonitor()
{
    m_newsNpcCursor = 0;
    m_newsDelay = 0;
    m_monitoredServices.clear();
    // Keep run time monotonic so scene changes cannot refresh real event lifetimes.
    m_monitorDelay = 0;
    m_monitorSequence = 0;
    m_monitorSession = std::to_string(UnixMilliseconds()) + "-" + std::to_string(++m_monitorEpoch);
}

bool PrototypeWorld::RegisterExpedition(std::uint64_t id, const std::wstring &name, unsigned renown)
{
    return m_worldHistory.RegisterExpedition(id, name, renown);
}

bool PrototypeWorld::ResolveExpedition(std::uint64_t id, WorldHistory::ExpeditionStatus status)
{
    return m_worldHistory.ResolveExpedition(id, status, m_monitorClock);
}

bool PrototypeWorld::RegisterFaction(std::uint64_t id, const std::wstring &name, int influence)
{
    return m_worldHistory.RegisterFaction(id, name, influence);
}

bool PrototypeWorld::ChangeFactionInfluence(std::uint64_t id, int influence)
{
    return m_worldHistory.ChangeFactionInfluence(id, influence, m_monitorClock);
}

bool PrototypeWorld::ConfirmPlayerMisdeed(std::uint64_t incident, WorldHistory::Misdeed deed, const std::wstring &victim)
{
    return m_worldHistory.ConfirmMisdeed(incident, deed, victim, m_monitorClock);
}

void PrototypeWorld::UpdateWorldNews(float dt)
{
    m_npcSocial.ApplyReputation(m_worldHistory);
    if (m_npcPaused || (m_crystalCave && m_caveMapOpen) || m_cityMapOpen) return;
    m_newsDelay -= dt;
    if (m_newsDelay > 0) return;
    m_newsDelay = .25f;
    for (const auto &event : m_worldHistory.Events()) // Hard bound: 128, independent of play duration.
        if (event.id > m_newsLastEvent)
        {
            m_npcSocial.Publish(event, m_monitorClock);
            m_newsLastEvent = event.id;
        }
    if (!m_districtWorld || m_crystalCave || m_npcs.empty() || m_npcSocial.Rumors().empty()) return;
    // At most 32 existing NPCs per tick; no new spatial/all-pairs searches or forced chats.
    const size_t budget = (std::min)(size_t{32}, m_npcs.size());
    for (size_t i = 0; i < budget; ++i)
    {
        auto &npc = m_npcs[m_newsNpcCursor++ % m_npcs.size()];
        if (npc.block >= m_worldChunks.size()) continue;
        const auto &chunk = m_worldChunks[npc.block];
        m_npcSocial.Seed(npc, m_monitorClock, chunk.district, static_cast<int>(chunk.lot+1),
            !chunk.active || !ActorActive(npc.actor));
    }
}

void PrototypeWorld::RegisterMonitoredServices(size_t block)
{
    if (block >= m_worldChunks.size()) return;
    const auto &chunk = m_worldChunks[block];
    std::unordered_set<ActorId> found;
    unsigned slot = 900000; // Separate stable slot range, never a simulated-crowd ordinal.
    for (size_t f = chunk.faceBegin; f < chunk.faceEnd; ++f)
    {
        const auto id = m_faces[f].actor;
        const auto *actor = m_sceneGraph.Find(id);
        if (!actor || (actor->Name() != "Attendant" && actor->Name() != "Carriage driver") || !found.insert(id).second)
            continue;
        const auto *parent = m_sceneGraph.Find(actor->Parent());
        const bool exchange = parent && parent->Name() == "Exchange clerk";
        const bool driver = actor->Name() == "Carriage driver" || (parent && parent->Name() == "Carriage travel stop");
        NpcState profile;
        profile.actor = id;
        profile.block = block;
        profile.race = NpcRace::Human;
        profile.occupation = NpcOccupation::None;
        profile.activity = NpcActivity::Work;
        profile.position = actor->WorldTransform().position;
        NpcSimulation::AssignIdentity(profile, static_cast<unsigned>(m_activeDistrict),
            static_cast<unsigned>(chunk.lot), slot++, &m_npcNames);
        if (std::any_of(m_monitoredServices.begin(), m_monitoredServices.end(),
            [&](const MonitoredService &service) { return service.profile.actor == id; }))
            continue;
        m_monitoredServices.push_back({std::move(profile), exchange ? L"환전소 직원" : driver ? L"마부" : L"승강장 담당자"});
    }
}

void PrototypeWorld::UpdateMonitor(float dt)
{
    if (!m_npcPaused && !(m_crystalCave && m_caveMapOpen) && !m_cityMapOpen) m_monitorClock += dt;
    UpdateWorldNews(dt); // Gameplay works even when JSON/HTTP monitoring is disabled.
    if (!m_monitorExport->Enabled()) return;
    m_monitorDelay -= dt;
    if (m_monitorDelay > 0) return;
    m_monitorDelay = 1.f; // Real-time rate independent of game clock, player speed and NPC pause.
    const auto started = std::chrono::steady_clock::now();
    using MonitorJson::Quote;
    struct Region { size_t npcs = 0, active = 0, moving = 0, visiting = 0, pairs = 0, recent = 0; };
    std::vector<Region> regions(m_districtWorld && !m_crystalCave ? m_worldChunks.size() : 0);
    std::unordered_map<ActorId, std::uint64_t> identities;
    identities.reserve(m_npcs.size());
    size_t activeNpcs = 0;
    for (const auto &npc : m_npcs)
    {
        identities.emplace(npc.actor, npc.identity);
        if (npc.block >= regions.size()) continue;
        auto &r = regions[npc.block];
        ++r.npcs;
        if (m_worldChunks[npc.block].active && ActorActive(npc.actor))
        {
            ++r.active; ++activeNpcs;
            r.moving += npc.moving;
            r.visiting += npc.activity == NpcActivity::Browsing;
            r.pairs += npc.socialPartner > npc.actor;
        }
    }
    for (const auto &service : m_monitoredServices)
    {
        const auto &npc = service.profile;
        identities.emplace(npc.actor, npc.identity);
        if (npc.block >= regions.size()) continue;
        ++regions[npc.block].npcs;
        if (m_worldChunks[npc.block].active && ActorActive(npc.actor))
        {
            ++regions[npc.block].active;
            ++activeNpcs;
        }
    }
    for (const auto &event : m_npcSocial.Events())
        if (m_monitorClock - event.at < 60)
            if (CityDistricts::Exists(event.district) && event.parcel > 0 &&
                event.parcel <= static_cast<int>(CityDistricts::LotsPerDistrict))
            {
                const size_t block = CityDistricts::Block(event.district,static_cast<size_t>(event.parcel-1));
                if (block < regions.size()) ++regions[block].recent;
            }
    size_t alive = 0, activeMonsters = 0;
    std::array<size_t, 4> monsterTypes{};
    if (m_crystalCave)
        for (const auto &monster : m_caveMonsters)
            if (monster.hp > 0)
            {
                ++alive;
                activeMonsters += monster.active;
                const auto type = static_cast<size_t>(monster.spawn.monster);
                if (type < monsterTypes.size()) ++monsterTypes[type];
            }
    std::ostringstream out;
    const size_t caveCount=m_crystalCave ? m_caveExplorers.size() : 0;
    if (m_crystalCave)
        activeNpcs+=static_cast<size_t>(std::count_if(m_caveExplorers.begin(),m_caveExplorers.end(),
            [](const CaveExplorer &npc) { return npc.hp>0; }));
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(3)
        << "{\"schemaVersion\":1,\"session\":" << Quote(m_monitorSession)
        << ",\"sequence\":" << ++m_monitorSequence << ",\"unixMs\":" << UnixMilliseconds()
        << ",\"simulationSeconds\":" << m_monitorClock << ",\"gameMinutes\":" << m_gameMinutes
        << ",\"paused\":" << (m_npcPaused || (m_crystalCave && m_caveMapOpen) || m_cityMapOpen ? "true" : "false")
        << ",\"mode\":" << Quote(m_crystalCave ? "cave" : m_districtWorld ? "city" : "study")
        << ",\"caveFloor\":" << (m_crystalCave ? (m_caveFloor == CaveFloor::SecondFloor ? 2 : 1) : 0)
        << ",\"caveRegion\":" << (m_crystalCave && m_caveFloor == CaveFloor::SecondFloor ?
            static_cast<int>(CrystalCaveLayout::SecondFloorRegion({m_player.x,m_player.z})) : -1)
        << ",\"expeditionElapsedMinutes\":" << (m_crystalCave ? m_gameMinutes - m_caveStartedAt : 0.)
        << ",\"district\":" << m_activeDistrict
        << ",\"player\":{\"name\":" << Quote(L"바바리안") << ",\"fame\":" << m_worldHistory.Fame() << ",\"infamy\":" << m_worldHistory.Infamy()
        << ",\"explorerRank\":" << m_explorerRank << ",\"experience\":" << m_playerExperience
        << ",\"level\":" << PlayerProgression::Level(m_playerExperience)
        << ",\"rumorThreshold\":" << WorldHistory::FameThreshold << ",\"kills\":" << m_worldHistory.Kills()
        << ",\"reportedKills\":" << m_worldHistory.ReportedKills() << ",\"confirmedMisdeeds\":" << m_worldHistory.Misdeeds() << '}'
        << ",\"coverage\":\"current_scene_generated_entities_only\",\"npcGenerated\":" << m_npcs.size() + m_monitoredServices.size()+caveCount
        << ",\"npcSimulated\":" << m_npcs.size()+(m_crystalCave ? static_cast<size_t>(std::count_if(m_caveExplorers.begin(),m_caveExplorers.end(),[&](const CaveExplorer &npc) {
            return npc.hp>0 && (npc.profile.identity==m_night.identity || npc.guildPartySlot || npc.hostile || npc.returning); })) : 0)
        << ",\"npcAuthored\":" << m_monitoredServices.size()
        << ",\"npcActive\":" << activeNpcs << ",\"npcVisible\":" << (m_crystalCave ? m_visibleCaveExplorers : m_visibleNpcs)
        << ",\"dungeonRespawns\":" << m_caveRespawnCount
        << ",\"performance\":{\"npcUpdateMs\":" << Finite(m_crystalCave ? m_caveExplorerMs : m_npcUpdateMs)
        << ",\"previousExportMs\":" << Finite(m_monitorCostMs)
        << ",\"paths\":" << (m_crystalCave ? m_caveExplorerPaths : m_npcPathSearches) << ",\"socialChecks\":" << m_npcSocialChecks
        << ",\"bodyCandidates\":" << m_npcCollisionGrid.Candidates() << "},\"districts\":[";
    for (int district = CityDistricts::First; district <= CityDistricts::Last; ++district)
    {
        if (district != CityDistricts::First) out << ',';
        bool sampled = false;
        size_t activeBlocks = 0, conversations = 0, recent = 0, districtNpcs = 0, districtActive = 0;
        const size_t start = CityDistricts::Block(district,0);
        for (size_t i = start; i < regions.size() && i < start+CityDistricts::LotsPerDistrict; ++i)
        {
            sampled |= m_worldChunks[i].loaded;
            activeBlocks += m_worldChunks[i].active && m_worldChunks[i].loaded;
            conversations += regions[i].pairs;
            recent += regions[i].recent;
            districtNpcs += regions[i].npcs;
            districtActive += regions[i].active;
        }
        const wchar_t *mood = !sampled ? L"미집계" : conversations >= 3 ? L"교류 활발" :
            recent >= 20 ? L"활기" : districtActive >= 200 ? L"붐빔" : L"일상";
        out << "{\"id\":" << district << ",\"sampled\":" << (sampled ? "true" : "false")
            << ",\"npcGenerated\":" << (sampled ? std::to_string(districtNpcs) : "null")
            << ",\"npcActive\":" << (sampled ? std::to_string(districtActive) : "null")
            << ",\"activeBlocks\":" << (sampled ? std::to_string(activeBlocks) : "null")
            << ",\"pairs\":" << (sampled ? std::to_string(conversations) : "null")
            << ",\"mood\":" << Quote(mood) << ",\"moodSource\":\"derived_active_blocks_only\"}";
    }
    out << "],\"monsters\":{\"sampled\":" << (m_crystalCave ? "true" : "false")
        << ",\"generated\":" << (m_crystalCave ? std::to_string(m_caveMonsters.size()) : "null")
        << ",\"alive\":" << (m_crystalCave ? std::to_string(alive) : "null")
        << ",\"active\":" << (m_crystalCave ? std::to_string(activeMonsters) : "null") << ",\"types\":[";
    const wchar_t *types[] = {L"고블린", L"노움", L"구울", L"칼날 늑대"};
    for (size_t i = 0; i < monsterTypes.size(); ++i)
    {
        if (i) out << ',';
        out << "{\"name\":" << Quote(types[i]) << ",\"alive\":"
            << (m_crystalCave ? std::to_string(monsterTypes[i]) : "null") << '}';
    }
    out << "]},\"regions\":[";
    const size_t first = regions.empty() ? 0 : CityDistricts::Block(m_activeDistrict,0);
    for (size_t i = first; i < regions.size() && i < first+CityDistricts::LotsPerDistrict; ++i)
    {
        if (i != first) out << ',';
        const auto &chunk = m_worldChunks[i];
        const auto &r = regions[i];
        const bool known = chunk.loaded;
        const NpcBlock *block = i < m_npcBlocks.size() ? &m_npcBlocks[i] : nullptr;
        const wchar_t *mood = !known ? L"미집계" : !chunk.active ? L"비활성·동결" :
                              r.pairs >= 2 ? L"교류 활발" : r.recent >= 8 ? L"활기" :
                              r.active >= 40 ? L"붐빔" : r.active >= 12 ? L"일상" : L"한산";
        out << "{\"parcel\":" << chunk.lot + 1 << ",\"loaded\":" << (known ? "true" : "false")
            << ",\"active\":" << (chunk.active ? "true" : "false") << ",\"npcGenerated\":"
            << (known ? std::to_string(r.npcs) : "null") << ",\"npcActive\":" << r.active
            << ",\"moving\":" << r.moving << ",\"visiting\":" << r.visiting << ",\"pairs\":" << r.pairs
            << ",\"recentEvents\":" << r.recent << ",\"mood\":" << Quote(mood)
            << ",\"moodSource\":\"derived_activity_not_emotion\",\"staffPlaced\":" << (block ? block->servicePlaced : 0)
            << ",\"staffRequired\":" << (block ? block->serviceExpected : 0) << '}';
    }
    out << "],\"npcs\":[";
    bool comma = false;
    const auto emitNpc = [&](const NpcState &npc, const std::wstring *serviceJob, const CaveExplorer *explorer=nullptr) {
        if (comma) out << ',';
        comma = true;
        const auto *actor = m_sceneGraph.Find(npc.actor);
        const auto p = actor ? actor->WorldTransform().position : npc.position;
        const bool active = explorer ? explorer->hp>0 : actor && actor->Active() && npc.block < m_worldChunks.size() && m_worldChunks[npc.block].active;
        const auto partner = identities.find(npc.socialPartner);
        out << "{\"id\":" << Quote(std::to_string(npc.identity)) << ",\"actor\":" << Quote(std::to_string(npc.actor))
            << ",\"name\":" << Quote(npc.name) << ",\"race\":" << Quote(NpcAncestryName(npc.appearance))
            << ",\"nameOrigin\":" << Quote(npc.referenceName ? "original-reference" : "created")
            << ",\"sex\":" << Quote(npc.female ? L"여성" : L"남성")
            << ",\"job\":" << (serviceJob ? Quote(*serviceJob) : Quote(NpcOccupationDetails(npc.occupation).name))
            << ",\"combatRole\":" << Quote(npc.combatRole == NpcCombatRole::None ? L"" : NpcCombatRoleName(npc.combatRole))
            << ",\"fieldDuty\":" << Quote(NpcFieldDutyName(npc.fieldDuty))
            << ",\"combatTalent\":" << Quote(NpcCombatTalentName(npc.combatTalent))
            << ",\"authoredService\":" << (serviceJob ? "true" : "false")
            << ",\"personality\":" << Quote(serviceJob ? L"미설정 (고정 모델)" : NpcPersonalityName(npc.personality))
            << ",\"interest\":" << Quote(serviceJob ? L"미설정" : NpcInterestName(npc.interest))
            << ",\"parcel\":" << (npc.block < m_worldChunks.size() ? m_worldChunks[npc.block].lot + 1 : 0)
            << ",\"active\":" << (active ? "true" : "false") << ",\"action\":"
            << Quote(explorer ? (explorer->hp<=0 ? L"사망" : explorer->hostile ? L"적대" : explorer->stamina.Sleeping() ? L"수면" :
                npc.actor==m_dialogueNpc ? L"플레이어와 대화" :
                explorer->guardFlash>0 ? L"방패 방어" :
                explorer->attackPhase==1 ? (explorer->attackRanged ? L"활 조준" : L"공격 준비") :
                npc.identity==m_night.identity ? (m_night.guildRest ? L"파티 교대 휴식" : L"밤친구") :
                explorer->guildPartySlot ? L"원정대 동행" : explorer->returning ? L"대기 장소 이동" : L"대기") :
                !active ? L"비활성·동결" : serviceJob ? L"고정 서비스" : MonitorAction(npc))
            << ",\"moving\":" << (active && npc.moving ? "true" : "false")
            << ",\"blockedSeconds\":" << Finite(npc.blockedFor)
            << ",\"routeCursor\":" << npc.routeCursor
            << ",\"routeLength\":" << npc.route.size()
            << ",\"position\":{\"x\":" << Finite(p.x) << ",\"y\":" << Finite(p.y) << ",\"z\":" << Finite(p.z)
            << "},\"destination\":" << Quote(explorer ? (explorer->guildPartySlot ? L"플레이어 동행" : L"현재 위치 대기") :
                NpcVisitName(npc.visiting)) << ",\"goal\":";
        if (!explorer && npc.activity == NpcActivity::Travelling && npc.block < m_npcBlocks.size() &&
            npc.goalNode < m_npcBlocks[npc.block].graph.size())
        {
            const auto *parent = actor ? m_sceneGraph.Find(actor->Parent()) : nullptr;
            const auto local = m_npcBlocks[npc.block].graph[npc.goalNode].position;
            const auto target = parent ? parent->WorldTransform().Apply(local) : local;
            out << "{\"x\":" << Finite(target.x) << ",\"z\":" << Finite(target.z) << '}';
        }
        else out << "null";
        out << ",\"partnerId\":" << (partner == identities.end() ? "null" : Quote(std::to_string(partner->second)))
            << ",\"speech\":" << Quote(npc.socialPartner ? NpcSocialLine(npc) : L"") << ",\"rumors\":[";
        bool knowledgeComma = false;
        for (const auto &known : npc.rumors)
            if (m_npcSocial.Current(known, m_monitorClock))
            {
                if (knowledgeComma) out << ',';
                knowledgeComma = true;
                out << "{\"id\":" << known.rumor << ",\"sourceId\":" << Quote(std::to_string(known.source))
                    << ",\"learned\":" << known.learned << ",\"hops\":" << known.hops << '}';
            }
        out << ']';
        if (explorer)
            out << ",\"caveWaiting\":" << (explorer->waitingProtected ? "true" : "false")
                << ",\"guildPartySlot\":" << explorer->guildPartySlot
                << ",\"casting\":" << Quote(ExplorerSkillName(explorer->skill))
                << ",\"combatReserve\":" << static_cast<int>(explorer->reserves)
                << ",\"hp\":" << explorer->hp << ",\"maxHp\":" << explorer->stats.MaxHp()
                << ",\"kills\":0,\"farmedStones\":0,\"farmedValue\":0,\"night\":{\"contracted\":"
                << (npc.identity==m_night.identity && !m_night.guildRest ? "true" : "false")
                << ",\"guildRest\":" << (npc.identity==m_night.identity && m_night.guildRest ? "true" : "false")
                << ",\"affection\":" << explorer->relation.affection
                << ",\"trust\":" << explorer->relation.trust << ",\"malicious\":" << (explorer->relation.malicious ? "true" : "false")
                << ",\"acceptanceScore\":" << explorer->relation.lastScore << ",\"rejectedUntil\":" << explorer->relation.rejectedUntil
                << ",\"stamina\":" << explorer->stamina.Current(explorer->stats.MaxStamina())
                << ",\"maxStamina\":" << explorer->stats.MaxStamina() << ",\"phase\":" << static_cast<int>(m_night.phase)
                << ",\"playerTurns\":" << (npc.identity==m_night.identity ? m_night.playerTurns : 0)
                << ",\"npcTurns\":" << (npc.identity==m_night.identity ? m_night.npcTurns : 0)
                << ",\"requiredTurns\":" << (npc.identity==m_night.identity && m_night.guildRest ? 1u : NightCompanion::SleepTurns)
                << ",\"awaitingAgreement\":" << (npc.identity==m_night.identity && m_night.awaitingAgreement ? "true" : "false")
                << ",\"shiftRemaining\":" << (npc.identity==m_night.identity ? 120.-m_night.slept : 0)
                << ",\"betrayalPending\":" << (npc.identity==m_night.identity && m_night.betrayalPending ? "true" : "false")
                << ",\"ambushPending\":" << (npc.identity==m_night.identity && m_night.ambushPending ? "true" : "false") << '}';
        out << '}';
    };
    for (const auto &npc : m_npcs) emitNpc(npc, nullptr);
    for (const auto &service : m_monitoredServices) emitNpc(service.profile, &service.job);
    if (m_crystalCave) for (const auto &explorer:m_caveExplorers) emitNpc(explorer.profile,nullptr,&explorer);
    out << "],\"nightEvents\":[";
    for (size_t i=0;i<m_nightEvents.size();++i)
    {
        if (i) out << ',';
        const auto &event=m_nightEvents[i];
        out << "{\"sequence\":" << event.sequence << ",\"minute\":" << event.minute << ",\"npc\":"
            << Quote(std::to_string(event.npc)) << ",\"text\":" << Quote(event.text) << '}';
    }
    out << "],\"eventWindow\":{\"first\":" << (m_npcSocial.Events().empty() ? 0 : m_npcSocial.Events().front().sequence)
        << ",\"last\":" << m_npcSocial.LastSequence() << ",\"capacity\":" << NpcSocialLedger::EventLimit
        << "},\"events\":[";
    comma = false;
    for (const auto &event : m_npcSocial.Events())
    {
        if (comma) out << ',';
        comma = true;
        out << "{\"sequence\":" << event.sequence << ",\"at\":" << event.at << ",\"district\":" << event.district
            << ",\"parcel\":" << event.parcel << ",\"kind\":" << Quote(event.kind)
            << ",\"firstId\":" << Quote(std::to_string(event.first)) << ",\"secondId\":" << Quote(std::to_string(event.second))
            << ",\"sourceId\":" << Quote(std::to_string(event.source)) << ",\"rumorId\":" << event.rumor
            << ",\"text\":" << Quote(event.text) << '}';
    }
    out << "],\"rumors\":[";
    comma = false;
    for (const auto &rumor : m_npcSocial.Rumors())
    {
        if (comma) out << ',';
        comma = true;
        out << "{\"id\":" << rumor.id << ",\"text\":" << Quote(rumor.text) << ",\"origin\":" << Quote(rumor.origin)
            << ",\"causeId\":" << Quote(std::to_string(rumor.cause)) << ",\"kind\":" << Quote(rumor.kind)
            << ",\"sourceId\":" << Quote(std::to_string(rumor.source)) << ",\"created\":" << rumor.created
            << ",\"transfers\":" << rumor.transfers << ",\"reputationRecipients\":" << rumor.reputationRecipients.size()
            << ",\"reporterIds\":[";
        for (size_t i=0; i<rumor.sources.size(); ++i)
        {
            if (i) out << ',';
            out << Quote(std::to_string(rumor.sources[i]));
        }
        out << "],\"expired\":"
            << (m_monitorClock - rumor.created >= NpcSocialLedger::RumorSeconds ? "true" : "false") << '}';
    }
    out << "],\"worldEvents\":[";
    comma = false;
    for (const auto &event : m_worldHistory.Events())
    {
        if (comma) out << ',';
        comma = true;
        out << "{\"id\":" << Quote(std::to_string(event.id)) << ",\"at\":" << event.at
            << ",\"kind\":" << Quote(event.kind) << ",\"origin\":" << Quote(event.origin)
            << ",\"playerRelated\":" << (event.playerRelated ? "true" : "false")
            << ",\"witnessId\":" << (event.witness ? Quote(std::to_string(event.witness)) : "null")
            << ",\"text\":" << Quote(event.text) << '}';
    }
    out << "]}";
    m_monitorExport->Publish(out.str());
    m_monitorCostMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - started).count();
}
