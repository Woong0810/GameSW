#include "stdafx.h"
#include "PrototypeWorld.h"
#include "UiAssets.h"
#include "TownHospitality.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <cstdio>
#include <filesystem>
#include <utility>
#include <Windows.h>
#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")

namespace
{
constexpr int ChunkCells = 16;
constexpr int CaveMapSamples = 240, MaxCaveMapSamples = 640, MapRock = 20;
constexpr float SurveyCellSize = 6.f, SurveyRadius = 42.f;
constexpr int MinutesPerDay = 24 * 60;
using LabyrinthMonster = LabyrinthModels::Monster;

struct FieldPack
{
    LabyrinthMonster lead;
    unsigned firstDay = 1;
    LabyrinthMonster second = lead, third = lead, fourth = lead;
};

FieldPack SecondFloorPack(CrystalCaveLayout::Region biome, uint32_t seed)
{
    using Region = CrystalCaveLayout::Region;
    using Visual = LabyrinthMonster;
    // Each row is a single family. Repeated rows retain the previous biome weights.
    static constexpr FieldPack north[] = {
        {Visual::Count,4,Visual::Count,Visual::goblin_archer,Visual::goblin_swordsman}
    };
    static constexpr FieldPack east[] = {
        {Visual::Count,2,Visual::giant_blade_wolf},
        {Visual::Count,2,Visual::giant_blade_wolf},
        {Visual::wall_mole,4}, {Visual::saber_tiger}, {Visual::werewolf}, {Visual::vulkar}
    };
    static constexpr FieldPack south[] = {
        {Visual::Count,3}, {Visual::skeleton,4}, {Visual::banshee,3}, {Visual::chimera_wolf}, {Visual::deathfiend}
    };
    static constexpr FieldPack west[] = {
        {Visual::Count,1,Visual::corrupted_gnome},
        {Visual::corrupted_gnome,1,Visual::Count},
        {Visual::kobold,2,Visual::kobold_shieldbearer},
        {Visual::kobold,2,Visual::kobold_shieldbearer},
        {Visual::stone_golem}, {Visual::megalith}, {Visual::sandman}
    };
    switch (biome)
    {
    case Region::GoblinForest: return north[seed % std::size(north)];
    case Region::BeastsLair: return east[seed % std::size(east)];
    case Region::LandOfDead: return south[seed % std::size(south)];
    case Region::RockDesert: return west[seed % std::size(west)];
    }
    return {Visual::Count};
}

LabyrinthMonster FieldPackMember(const FieldPack &pack, size_t index)
{
    const LabyrinthMonster formation[] = {pack.lead,pack.second,pack.third,pack.fourth};
    return formation[index % std::size(formation)];
}

bool UsesGnomeAmbush(CrystalCaveLayout::Monster kind, LabyrinthMonster visual)
{
    return kind == CrystalCaveLayout::Monster::Gnome &&
           (visual == LabyrinthMonster::Count || visual == LabyrinthMonster::corrupted_gnome);
}

void PlayBansheeWail()
{
    static const auto path = [] {
        wchar_t module[32768]{};
        const auto length = GetModuleFileNameW(nullptr, module, static_cast<DWORD>(std::size(module)));
        return length && length < std::size(module) ?
            std::filesystem::path(module).parent_path() / LabyrinthModels::BansheeWail : std::filesystem::path{};
    }();
    if (!path.empty())
        PlaySoundW(path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT | SND_NOSTOP);
}

uint64_t TrapCell(int x, int z)
{
    return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) | static_cast<uint32_t>(z);
}
int CaveCell(float coordinate, float origin, float size)
{
    return static_cast<int>(std::floor((coordinate-origin)/size));
}
std::pair<uint64_t,uint64_t> SurveyBit(int x, int z)
{
    constexpr int width = 8; // One 48m tile packs 64 surveyed 6m cells.
    const int localX = (x % width + width) % width, localZ = (z % width + width) % width;
    return {TrapCell((x-localX)/width,(z-localZ)/width),uint64_t{1} << (localZ*width+localX)};
}
constexpr float TrapCellSize = 16.f;
constexpr float LootPickupRadius = 2.f;
constexpr float LootRevealDelay = .3f;
constexpr float LootVisualScale = 2.f;
std::wstring MinutesRemaining(double now,double deadline)
{
    const int minutes = static_cast<int>(std::ceil((std::max)(0.,deadline-now)));
    return std::to_wstring(minutes / MinutesPerDay) + L"일 " +
        std::to_wstring(minutes % MinutesPerDay / 60) + L"시간 " + std::to_wstring(minutes % 60) + L"분";
}

struct CaveVisionProfile
{
    float forward, peripheral, outerCos;
};

constexpr CaveVisionProfile VisionProfiles[] = {
    {24.f, 7.f, .05f}, {24.f, 9.f, -.1f}, {12.f, 4.f, .25f}, {28.f, 9.f, .15f}};
const wchar_t *MonsterNames[] = {L"고블린", L"노움", L"구울", L"칼날 늑대"};
const wchar_t *RegionNames[] = {L"중앙 혼합권역",  L"북쪽 고블린 권역",    L"남쪽 구울 권역",
                                L"서쪽 노움 권역", L"동쪽 칼날 늑대 권역", L"암흑지대"};
const wchar_t *PortalNames[] = {L"북 포털 · 고블린 숲", L"동 포털 · 짐승의 소굴", L"남 포털 · 망자의 땅", L"서 포털 · 바위 사막"};
const wchar_t *SecondFloorNames[] = {L"고블린 숲", L"짐승의 소굴", L"망자의 땅", L"바위 사막"};
constexpr Color SecondFloorMapColors[] = {{.38f,.65f,.42f,1},{.62f,.44f,.35f,1},
                                          {.46f,.44f,.57f,1},{.73f,.60f,.38f,1}};
constexpr CrystalCaveLayout::Point SecondFloorCrossings[] = {{28,-305},{306,-4},{-28,305},{-305,4}};
const wchar_t *SecondFloorCrossingNames[] = {L"숲길 갈림길",L"짐승의 소굴 너른 고개",L"석조 잔해 길목",L"바위 사막 길목"};

float RockNoise(float x, float z, uint32_t salt = 0)
{
    uint32_t value = static_cast<uint32_t>(static_cast<int>(std::floor(x * 17.f))) * 73856093u ^
                     static_cast<uint32_t>(static_cast<int>(std::floor(z * 17.f))) * 19349663u ^ salt;
    value = (value ^ (value >> 16)) * 0x85ebca6bu;
    value = (value ^ (value >> 13)) * 0xc2b2ae35u;
    return ((value ^ (value >> 16)) & 65535u) / 65535.f;
}
}

void PrototypeWorld::PlayCaveBansheeWail()
{
    PlayBansheeWail();
}

bool PrototypeWorld::CaveGround(float x, float z) const
{
    return m_caveLayout.Walkable(x, z);
}

void PrototypeWorld::PortalVisual(V p)
{
    ActorScope portal(*this, "Portal surface", true);
    const bool imported = PlaceRemaining(RemainingModels::Asset::city_dimension_gate,{p.x,p.y + .019f,p.z});
    const Color stone = {.27f, .33f, .39f, 1};
    for (float x : {-3.8f, 3.8f})
    {
        if (!imported) Box({p.x + x, p.y, p.z}, .8f, 1, 6.8f, stone);
        Block({p.x + x, p.y, p.z}, .8f, 1, 6.8f);
    }
    if (imported) return;
    Box({p.x, p.y + 6.5f, p.z}, 8.4f, 1, .6f, stone);
    Quad({p.x - 3.4f, p.y, p.z}, {p.x + 3.4f, p.y, p.z}, {p.x + 3.4f, p.y + 6.5f, p.z}, {p.x - 3.4f, p.y + 6.5f, p.z},
         {.17f, .65f, .86f, .65f}, false);
    for (float y : {1.f, 3.f, 5.f})
        Box({p.x, p.y + y, p.z + .03f}, 5.8f, .04f, .08f, {.60f, .87f, .93f, 1});
}

void PrototypeWorld::ClearCaveGeometry()
{
    // Geometry cache recycling is not a new expedition: retain ground rewards.
    auto loot = std::move(m_caveLoot);
    const auto inventory = m_inventory;
    const auto stats = m_playerStats;
    const auto policy = m_exchangePolicy;
    const auto messages = m_systemMessages;
    const double minutes = m_gameMinutes;
    const bool paused = m_npcPaused;
    const bool inventoryOpen = m_inventoryOpen;
    const V hitDirection = m_playerHitDirection, damagePosition = m_playerDamagePosition;
    const float hitTime = m_playerHitTime, knockbackTime = m_playerKnockbackTime;
    const float numberTime = m_playerDamageNumberTime, invulnerability = m_caveInvulnerability;
    const int lastDamage = m_playerLastDamage;
    const bool knockedBack = m_playerKnockbackThisFrame;
    const float knockbackScale = m_playerKnockbackScale, shieldResponse = m_shieldResponseTime;
    m_districtWorld = m_districtPlan = m_layoutStudy = m_marketStudy = m_streetStudy = m_lodgingStudy = false;
    m_faces.clear();
    m_obstacles.clear();
    m_buildingInstances.clear();
    m_fadeBuildings.clear();
    m_landmarks.clear();
    m_roads.clear();
    m_boundary.clear();
    m_districts.clear();
    m_planLots.clear();
    m_worldChunks.clear();
    m_loadedChunkOrder.clear();
    ResetActors();
    m_caveLoot = std::move(loot);
    for (auto &npc:m_caveExplorers) npc.profile.actor=0;
    for (auto &monster : m_caveMonsters)
    {
        monster.actor = 0;
        monster.active = false;
    }
    m_crystalCave = m_scaleStudy = true;
    m_caveBuiltChunks = 0;
    m_descentPortalActors = {};
    m_houses = 0;
    m_inventory = inventory;
    m_playerStats = stats;
    m_exchangePolicy = policy;
    m_systemMessages = messages;
    m_gameMinutes = minutes;
    m_npcPaused = paused;
    m_inventoryOpen = inventoryOpen;
    // Recycling streamed geometry must not erase a live player's hit response or immunity.
    m_playerHitDirection = hitDirection;
    m_playerDamagePosition = damagePosition;
    m_playerHitTime = hitTime;
    m_playerKnockbackTime = knockbackTime;
    m_playerDamageNumberTime = numberTime;
    m_caveInvulnerability = invulnerability;
    m_playerLastDamage = lastDamage;
    m_playerKnockbackThisFrame = knockedBack;
    m_playerKnockbackScale = knockbackScale;
    m_shieldResponseTime = shieldResponse;
    m_fieldGeometryCells.clear();
    if (!m_caveLayout.Settings().secondFloor)
        for (int z = 0; z < m_caveLayout.Settings().cells - 1; z += ChunkCells)
            for (int x = 0; x < m_caveLayout.Settings().cells - 1; x += ChunkCells)
                m_caveChunks.push_back({0, x, z});
    SyncPlayerActor();
}

PrototypeWorld::CaveMonster PrototypeWorld::MakeCaveMonster(const CrystalCaveLayout::Spawn &spawn, LabyrinthMonster visual,
                                                           bool secondFloor)
{
    CaveMonster monster;
    monster.spawn = spawn;
    monster.visual = visual;
    const auto &essence = Essence::For(Essence::MonsterKind(spawn.monster, visual));
    monster.spawn.grade = essence.grade;
    monster.stats = MonsterStatus::ForFloor(spawn.monster,secondFloor,essence.grade);
    switch (visual)
    {
    case LabyrinthMonster::goblin_archer: monster.stats.weaponPower += 3.f; break;
    case LabyrinthMonster::goblin_swordsman: monster.stats.weaponPower += 5.f; monster.stats.vitality += 16.f; break;
    case LabyrinthMonster::giant_blade_wolf: monster.stats.strength += 2.f; monster.stats.vitality += 30.f; break;
    case LabyrinthMonster::kobold_shieldbearer:
    case LabyrinthMonster::stone_golem:
    case LabyrinthMonster::megalith: monster.stats.physicalResistance += 5.f; break;
    default: break;
    }
    monster.hp = monster.stats.MaxHp();
    monster.position = {spawn.position.x,.04f,spawn.position.z};
    monster.heading = static_cast<float>(spawn.id % 1024u) * 2.399963f;
    monster.timer = .7f + static_cast<float>(spawn.id % 11) * .23f;
    monster.decision = static_cast<float>(spawn.id % 13) * .03f;
    return monster;
}

std::vector<PrototypeWorld::CaveMonster> PrototypeWorld::MakeCaveMonsters(const CrystalCaveLayout &layout)
{
    const auto population = layout.MonsterPopulation();
    std::vector<CaveMonster> monsters;
    monsters.reserve(population.size());
    for (const auto &spawn : population)
        monsters.push_back(MakeCaveMonster(spawn,LabyrinthMonster::Count));
    for (size_t begin = 0; begin < monsters.size();)
    {
        size_t end = begin + 1;
        while (end < monsters.size() && monsters[end].spawn.groupId == monsters[begin].spawn.groupId)
            ++end;
        for (size_t i = begin; i < end; ++i)
        {
            auto &monster = monsters[i];
            monster.groupBegin = begin;
            monster.groupEnd = end;
            monster.nextJudgment = static_cast<float>(monster.spawn.id % 17) * .035f;
            monster.nextGroupSample = monster.nextJudgment;
        }
        begin = end;
    }
    return monsters;
}

void PrototypeWorld::UpdateSecondFloorPopulation()
{
    constexpr float fieldCellSize = 64.f;
    constexpr int activeCells = 2;
    constexpr double lastDayIndex = LabyrinthExpedition::SecondFloorMinutes / MinutesPerDay - 1;
    const unsigned day = 1 + static_cast<unsigned>((std::clamp)(
        (m_gameMinutes - m_caveStartedAt) / MinutesPerDay, 0., lastDayIndex));
    const int centerX = CaveCell(m_player.x,0.f,fieldCellSize);
    const int centerZ = CaveCell(m_player.z,0.f,fieldCellSize);
    const uint64_t center = TrapCell(centerX,centerZ);
    if (m_fieldPopulationCenter == center && m_fieldPopulationDay == day) return;
    m_fieldPopulationCenter = center;
    m_fieldPopulationDay = day;

    std::unordered_set<uint64_t> wanted, retained;
    for (int z = centerZ-activeCells; z <= centerZ+activeCells; ++z)
        for (int x = centerX-activeCells; x <= centerX+activeCells; ++x)
            wanted.insert(TrapCell(x,z));
    const size_t missing = static_cast<size_t>(-1);
    std::vector<size_t> remap(m_caveMonsters.size(),missing);
    std::vector<CaveMonster> loaded;
    constexpr size_t cellsPerSide = 2 * activeCells + 1;
    loaded.reserve((std::max)(cellsPerSide * cellsPerSide * CavePopulation::FieldPackLimit, m_caveMonsters.size()));
    const auto clearSite = [&](CrystalCaveLayout::Point p, float clearance) {
        for (const auto portal : m_caveLayout.Portals())
            if (std::hypot(p.x-portal.x,p.z-portal.z) < clearance) return false;
        return true;
    };
    const auto seedFor = [&](int x, int z) { return Hash(x) ^ (Hash(z) * 0x9e3779b9u); };
    const auto setRange = [&](size_t first, size_t previousCount) {
        for (size_t i = first; i < loaded.size(); ++i)
        {
            auto &monster = loaded[i];
            monster.groupBegin = first;
            monster.groupEnd = loaded.size();
            if (previousCount && loaded.size() - first != previousCount) monster.judgmentDirty = true;
        }
    };
    const auto fillPack = [&](uint64_t key, SecondFloorSite &site, CrystalCaveLayout::Point point,
                              uint32_t seed, size_t first) {
        const auto region = CrystalCaveLayout::SecondFloorRegion(point);
        const auto kind = CrystalCaveLayout::SecondFloorMonster(region);
        const auto pack = SecondFloorPack(region,seed);
        const size_t current = loaded.size() - first;
        const auto appendMember = [&](size_t index) {
            const auto &member = site.members[index];
            auto monster = MakeCaveMonster({member.id,member.home,kind,9,site.members.front().id},
                FieldPackMember(pack,index),true);
            monster.fieldCell = key;
            monster.generation = member.generation;
            if (member.hp >= 0) monster.hp = (std::min)(monster.hp,member.hp);
            monster.respawnMinute = member.respawnMinute;
            monster.nextJudgment = m_caveAiTime + static_cast<float>(member.id % 17) * .035f;
            monster.nextGroupSample = monster.nextJudgment;
            loaded.push_back(std::move(monster));
        };
        for (size_t i = current; i < site.members.size(); ++i)
            appendMember(i);

        const auto wantedCount = CavePopulation::FieldPackSize(day,pack.firstDay,pack.lead == LabyrinthMonster::deathfiend);
        if (site.members.size() >= wantedCount) return;
        // Expand away from a live encounter, and don't replace fallen members ahead of their respawn.
        const auto busy = [&](const CaveMonster &monster) {
            return (monster.hp <= 0 && monster.respawnMinute > m_gameMinutes) ||
                (current && monster.hp > 0 && (monster.attackPhase || monster.memory > 0 ||
                    std::hypot(monster.position.x-m_player.x,monster.position.z-m_player.z) < 48.f));
        };
        if (std::any_of(loaded.begin()+first,loaded.end(),busy)) return;
        const float heading = static_cast<float>(seed % 6283u) * .001f;
        // Center, then three rings. Fixed candidates keep the formation stable across streaming.
        for (int slot = 0; slot < 25 && site.members.size() < wantedCount; ++slot)
        {
            const int ring = (slot+7)/8;
            const float radius = static_cast<float>(ring) * 4.3f;
            const float angle = heading + static_cast<float>((slot+7)%8) * .78539816f + static_cast<float>(ring)*.23f;
            const CrystalCaveLayout::Point home{point.x+radius*std::cos(angle),point.z+radius*std::sin(angle)};
            if (std::hypot(home.x-m_player.x,home.z-m_player.z) < 26.f ||
                !clearSite(home,45.f) || CrystalCaveLayout::SecondFloorRegion(home) != region ||
                CaveExplorerNearby({home.x,.04f,home.z},CavePopulation::WaitingNoSpawnRadius) ||
                !m_caveLayout.Walkable(home.x,home.z,1.25f) ||
                !m_caveLayout.ClearWalk(point,home,1.25f)) continue;
            if (std::any_of(loaded.begin()+first,loaded.end(),[&](const CaveMonster &member) {
                const auto p = member.spawn.position;
                return std::hypot(home.x-p.x,home.z-p.z) < 3.f ||
                    (member.hp > 0 && std::hypot(home.x-member.position.x,home.z-member.position.z) < 1.8f);
            })) continue;
            site.members.push_back({home,m_nextFieldMonsterId++});
            appendMember(site.members.size()-1);
        }
    };
    for (size_t begin = 0; begin < m_caveMonsters.size();)
    {
        size_t end = begin + 1;
        const auto key = m_caveMonsters[begin].fieldCell;
        while (end < m_caveMonsters.size() &&
            m_caveMonsters[end].spawn.groupId == m_caveMonsters[begin].spawn.groupId) ++end;
        if (key && !wanted.count(*key))
        {
            auto &site = m_fieldSites.at(*key);
            for (size_t i = begin; i < end; ++i)
            {
                const auto &monster = m_caveMonsters[i];
                auto &member = site.members[i-begin];
                member.hp = monster.hp;
                member.generation = monster.generation;
                member.respawnMinute = monster.respawnMinute;
                if (monster.actor) m_sceneGraph.Remove(monster.actor);
            }
        }
        else
        {
            const size_t first = loaded.size();
            for (size_t i = begin; i < end; ++i)
            {
                remap[i] = loaded.size();
                loaded.push_back(std::move(m_caveMonsters[i]));
            }
            if (key)
            {
                retained.insert(*key);
                auto &site = m_fieldSites.at(*key);
                const auto anchor = site.anchor;
                fillPack(*key,site,anchor,seedFor(CaveCell(anchor.x,0.f,fieldCellSize),
                    CaveCell(anchor.z,0.f,fieldCellSize)),first);
            }
            setRange(first,end-begin);
        }
        begin = end;
    }
    const auto remapIndex = [&](size_t index) { return index < remap.size() ? remap[index] : missing; };
    for (auto &npc : m_caveExplorers)
    {
        npc.preyTarget = remapIndex(npc.preyTarget);
        const auto before = npc.attackTarget;
        npc.attackTarget = remapIndex(before);
        if (before != missing && npc.attackTarget == missing && npc.skill == CaveExplorer::Skill::None)
            npc.attackPhase = 0;
    }
    for (auto &summon : EssenceEffects(Essence::Kind::Deathfiend).ghouls)
        summon.target = remapIndex(summon.target);
    m_caveRespawnCursor = 0;

    auto previousTraps = std::move(m_caveTraps);
    m_caveTraps.clear();
    m_caveTrapGrid.clear();
    for (auto &monster : loaded) monster.sleepTrap = missing;
    for (auto trap : previousTraps)
    {
        if (trap.fieldCell) continue;
        trap.owner = remapIndex(trap.owner);
        const int x = CaveCell(trap.position.x,0.f,fieldCellSize);
        const int z = CaveCell(trap.position.z,0.f,fieldCellSize);
        if (trap.owner != missing && wanted.count(TrapCell(x,z)))
            loaded[trap.owner].sleepTrap = RegisterCaveTrap(trap);
    }
    for (int z = centerZ-activeCells; z <= centerZ+activeCells; ++z)
        for (int x = centerX-activeCells; x <= centerX+activeCells; ++x)
        {
            const uint64_t key = TrapCell(x,z);
            const uint32_t seed = seedFor(x,z);
            const float baseX = (static_cast<float>(x)+.5f)*fieldCellSize;
            const float baseZ = (static_cast<float>(z)+.5f)*fieldCellSize;
            const CrystalCaveLayout::Point trap{baseX-16.f,baseZ+16.f};
            if (CrystalCaveLayout::SecondFloorRegion(trap) == CrystalCaveLayout::Region::GoblinForest &&
                seed%4u != 0 && clearSite(trap,32.f) && m_caveLayout.Walkable(trap.x,trap.z,.55f))
                RegisterCaveTrap({missing,{trap.x,.04f,trap.z},m_fieldTriggeredTraps.count(key)!=0,key,
                    m_fieldSpottedTraps.count(key)!=0});
            if (retained.count(key)) continue;
            const float jitterX = static_cast<float>(seed & 255u)*(24.f/255.f)-12.f;
            const float jitterZ = static_cast<float>((seed >> 8u) & 255u)*(24.f/255.f)-12.f;
            const CrystalCaveLayout::Point point{baseX+jitterX,baseZ+jitterZ};
            if (!clearSite(point,45.f) || !m_caveLayout.Walkable(point.x,point.z,2.f)) continue;
            auto &site = m_fieldSites[key];
            site.anchor = point;
            const size_t first = loaded.size();
            fillPack(key,site,point,seed,first);
            setRange(first,0);
        }
    m_caveMonsters.swap(loaded);
}

const wchar_t *PrototypeWorld::CaveMonsterName(const CaveMonster &monster)
{
    return monster.visual == LabyrinthMonster::Count ? MonsterNames[static_cast<int>(monster.spawn.monster)] :
        LabyrinthModels::Monsters[static_cast<unsigned>(monster.visual)].name;
}

void PrototypeWorld::DrawLabyrinthSky()
{
    if (m_caveFloor != CaveFloor::SecondFloor ||
        CrystalCaveLayout::SecondFloorRegion({m_cameraX,m_cameraZ}) != CrystalCaveLayout::Region::GoblinForest)
        return;
    const auto *sky = m_buildingLibrary.LabyrinthVisual(LabyrinthModels::Prop::forest_star_ceiling);
    if (!sky) return;
    // In the overhead view the dome is a backdrop so it cannot obscure the terrain.
    const float width = static_cast<float>(m_renderer.Width()), height = static_cast<float>(m_renderer.Height());
    const auto screen = [&](V p) -> Point {
        return {width * (.5f + p.x / 107.f), height * (.52f + (p.z*.6f - p.y*.18f) / 70.f)};
    };
    for (size_t i = 0; i < sky->mesh.faces.size(); ++i)
    {
        if (!sky->materialSlots[i]) continue;
        const auto &face = sky->mesh.faces[i];
        const Color color = Tint(face.color, .48f);
        m_renderer.Polygon({screen(face.vertices[0]),screen(face.vertices[1]),screen(face.vertices[2])}, color);
    }
}

void PrototypeWorld::EnterCrystalCave()
{
    std::vector<CaveMonster> population;
    // Generate/validate before destroying the city, so invalid content leaves it intact.
    try
    {
        m_caveLayout.Generate(CrystalCaveLayout::Config{});
        population = MakeCaveMonsters(m_caveLayout);
    }
    catch (const std::exception &error)
    {
        std::printf("[CAVE] generation rejected: %s\n", error.what());
        m_systemMessages.Push(L"수정동굴 연결 검증에 실패했습니다. 도시에서 진입을 중단합니다.");
        return;
    }
    m_caveFloor = CaveFloor::CrystalCave;
    m_inactiveCaveFloor.reset();
    m_secondFloorSurveyTiles.clear();
    m_secondFloorSurveyCenter.reset();
    m_fieldSites.clear();
    m_fieldTriggeredTraps.clear();
    m_fieldSpottedTraps.clear();
    m_cavePlayerWard = 0;
    m_fieldPopulationCenter.reset();
    m_fieldPopulationDay = 0;
    m_nextFieldMonsterId = 10000;
    m_nextSummonedMonsterId = 0x40000000u;
    m_secondFloorKnownPortals = {};
    ResetCaveEssence();
    m_playerSleepBlend = 0;
    m_sleepAmbush.Cancel();
    m_sleepSpawnSerial = 0;
    m_caveScents.clear();
    m_caveHasPlayerSample = false;
    m_caveTestRegion = -1;
    m_cavePlayerHp = m_playerStats.MaxHp();
    m_caveAiTime = 0;
    m_caveInvulnerability = 0;
    CancelPlayerAttack();
    m_caveMonsters = std::move(population);
    CreateCaveTraps();
    std::printf("[CAVE] monsters=%zu traps=%zu group-size=1..3\n", m_caveMonsters.size(), m_caveTraps.size());

    static std::mt19937 entryRandom(std::random_device{}());
    const auto &entries = m_caveLayout.Entries();
    std::vector<CrystalCaveLayout::Point> safeEntries;
    for (const auto &candidate : entries)
        if (std::none_of(m_caveMonsters.begin(), m_caveMonsters.end(), [&](const CaveMonster &monster) {
                return std::hypot(candidate.x - monster.position.x, candidate.z - monster.position.z) < 45.f;
            }))
            safeEntries.push_back(candidate);
    // Dense populations can occupy all authored entries. Search nearby walkable floor instead.
    if (safeEntries.empty())
        for (int z = 2; z < m_caveLayout.Settings().cells - 2; z += 4)
            for (int x = 2; x < m_caveLayout.Settings().cells - 2; x += 4)
            {
                const auto candidate = m_caveLayout.Vertex(x, z);
                if (std::hypot(candidate.x, candidate.z) > 400.f ||
                    !m_caveLayout.Walkable(candidate.x, candidate.z, 1.25f))
                    continue;
                if (std::none_of(m_caveMonsters.begin(), m_caveMonsters.end(), [&](const CaveMonster &monster) {
                        return std::hypot(candidate.x - monster.position.x, candidate.z - monster.position.z) < 45.f;
                    }))
                    safeEntries.push_back(candidate);
            }
    // Never silently accept an unsafe spawn or reduce the monster population.
    if (safeEntries.empty())
    {
        m_caveMonsters.clear();
        m_systemMessages.Push(L"몬스터와 45m 이상 떨어진 진입 지점이 없어 입장을 취소했습니다.");
        return;
    }
    const bool bonded = GuildBondActive();
    const size_t firstEntry = std::uniform_int_distribution<size_t>(0, safeEntries.size()-1)(entryRandom);
    auto entry = safeEntries[firstEntry];
    std::vector<V> partySpawns;
    if (bonded)
    {
        for (size_t i = 0; i < safeEntries.size() && partySpawns.empty(); ++i)
        {
            entry = safeEntries[(firstEntry+i)%safeEntries.size()];
            partySpawns = GuildPartySpawns({entry.x,.04f,entry.z});
        }
        if (partySpawns.empty())
        {
            m_caveMonsters.clear();
            m_systemMessages.Push(L"[결속] 파티원 전원이 설 수 있는 입장 지점을 찾지 못했습니다.");
            return;
        }
    }
    else if (!m_guildPartyMembers.empty())
    {
        m_systemMessages.Push(L"[파티] 유효한 결속이 없어 혼자 입장합니다.");
        ClearGuildParty();
    }
    std::vector<NpcState> explorerProfiles = m_guildPartyMembers;
    for (int appearance=0;appearance<8;++appearance)
        for (const auto &npc:m_npcs)
            if (npc.occupation==NpcOccupation::Explorer && npc.appearance==appearance &&
                std::none_of(explorerProfiles.begin(),explorerProfiles.end(),
                    [&](const NpcState &profile) { return profile.identity==npc.identity; }))
            { explorerProfiles.push_back(npc); break; }
    m_caveLoot.clear();
    m_caveReturnDistrict = m_districtWorld && CityDistricts::HasPlaza(m_activeDistrict)
        ? m_activeDistrict : CityDistricts::DefaultReturn;
    ClearCaveGeometry();
    m_npcPaused = false;
    m_worldHistory.BeginExpedition();
    m_caveAssaults.clear();
    m_caveStartedAt = m_gameMinutes;
    m_caveClosesAt = LabyrinthExpedition::ClosesAt(m_caveStartedAt,m_caveFloor);
    m_caveStonesCollected = 0;
    m_caveClockSetting = 0;
    m_spentSoul = 0;
    if (!m_debugInvulnerable)
        m_inventory.RefillSatiety(); // Entry only: chunk recycling and city travel preserve hunger.
    m_player = {entry.x, .04f, entry.z};
    m_caveFollowCount = 0;
    CreateCaveExplorers(explorerProfiles,partySpawns);
    m_stride = 0;
    m_moving = false;
    CaveFocus(2);
    UpdateCaveChunks();
    UpdateCaveExplorers(0);
    UpdateCaveMonsters(0);
    SyncPlayerActor();
    SyncActors();
    std::printf("[CAVE] seed=%u version=%d extent=%.0fm spawn-sites=%zu crystals=%zu connected=YES\n",
                m_caveLayout.Settings().seed, m_caveLayout.Settings().version, -2 * m_caveLayout.Origin(),
                m_caveLayout.Spawns().size(), m_caveLayout.Crystals().size());
    m_systemMessages.Push(m_debugInvulnerable ?
        L"1층 수정동굴에 진입했습니다. 무적 모드로 포만감이 고정됩니다. 지형은 고정이며 진입 위치만 달라집니다." :
        L"1층 수정동굴에 진입했습니다. 포만감 100으로 회복. 지형은 고정이며 진입 위치만 달라집니다.");
    m_systemMessages.Push(L"[미궁] 7일이 지나면 폐쇄되며 생존자 전원이 자동 귀환합니다.");
    if (bonded)
        m_systemMessages.Push(L"[결속] 파티원 " + std::to_wstring(partySpawns.size()) + L"명과 함께 입장했습니다.",
            SystemMessageKind::Status);
}

void PrototypeWorld::BuildCaveChunk(CaveChunk &chunk)
{
    CaptureActors();
    ActorScope scope(*this, "Crystal cave streaming chunk", true);
    chunk.actor = scope.id;
    ++m_caveBuiltChunks;
    const auto &config = m_caveLayout.Settings();
    using Region = CrystalCaveLayout::Region;
    using Prop = LabyrinthModels::Prop;
    const bool secondFloor = config.secondFloor;
    const bool textured = m_renderer.PrepareLabyrinthFloor();
    const auto low = m_caveLayout.Vertex(chunk.x, chunk.z);
    const float size = ChunkCells * config.cellSize;
    const auto owns = [&](float x, float z) {
        return x >= low.x && z >= low.z && x < low.x + size && z < low.z + size;
    };
    std::vector<const CrystalCaveLayout::Landmark *> nearbyPools;
    if (textured && !secondFloor)
        for (const auto &landmark : m_caveLayout.Landmarks())
            if (landmark.kind == CrystalCaveLayout::LandmarkKind::Pool &&
                landmark.position.x >= low.x - 12 && landmark.position.x <= low.x + size + 12 &&
                landmark.position.z >= low.z - 12 && landmark.position.z <= low.z + size + 12)
                nearbyPools.push_back(&landmark);
    unsigned dressedWallEdges = 0;
    const auto rockColor = [&](float x, float z, float factor) -> Color {
        const float light = m_caveLayout.Illumination(x, z);
        if (secondFloor)
        {
            const auto region = static_cast<size_t>(CrystalCaveLayout::SecondFloorRegion({x,z}));
            constexpr Color ground[] = {{.22f,.35f,.20f,1},{.37f,.29f,.24f,1},
                                        {.23f,.21f,.25f,1},{.48f,.38f,.24f,1}};
            constexpr Color trail[] = {{.42f,.33f,.23f,1},{.43f,.35f,.29f,1},
                                       {.30f,.29f,.31f,1},{.53f,.42f,.28f,1}};
            const Color soil = CrystalCaveLayout::SecondFloorTrailDistance({x,z}) < 6.f ? trail[region] : ground[region];
            return Tint(soil,(.45f + light) * (.84f + RockNoise(x,z) * .27f) * factor);
        }
        const float ambient = 1 - m_caveLayout.Darkness(x, z);
        const float neutral = .047f * ambient;
        const float blue = light * light;
        const float grain = (.82f + RockNoise(x, z) * .34f) * 1.12f * 3.96f;
        return {(neutral * .87f + light * .16f + blue * .015f) * factor * grain,
                (neutral * .97f + light * .23f + blue * .035f) * factor * grain,
                (neutral * 1.1f + light * .32f + blue * .15f) * factor * grain, 1};
    };
    const auto floorFacet = [&](V a, V b, V c) {
        const float x = (a.x + b.x + c.x) / 3.f, z = (a.z + b.z + c.z) / 3.f;
        if (textured)
        {
            const float illumination = secondFloor ? .42f + m_caveLayout.Illumination(x,z) * .52f : 0.f;
            Tri(a, b, c, secondFloor ? Color{illumination, illumination, illumination, 1} : rockColor(x,z,1), false);
            auto &face = m_faces.back();
            face.caveFloor = true;
            for (size_t i = 0; i < face.vertices.size(); ++i)
            {
                const auto p = face.vertices[i];
                float blend = 0;
                if (secondFloor)
                    blend = (std::min)(1.f, CrystalCaveLayout::SecondFloorTrailDistance({p.x,p.z}) / 16.f);
                else
                    for (const auto *pool : nearbyPools)
                    {
                        const float distance = std::hypot(p.x - pool->position.x, p.z - pool->position.z);
                        blend = (std::max)(blend, (std::clamp)(1.f - (distance - pool->radius) / 4.f, 0.f, 1.f));
                    }
                face.caveFloorMix[i] = static_cast<uint8_t>(std::lround(blend * 255.f));
            }
            return;
        }
        const Color ground = rockColor(x,z,1);
        Tri(a, b, c, secondFloor ? ground : RemainingSurfaceColor(RemainingModels::Asset::cave_floor_repeat,ground,
                                          static_cast<int>(x * 11 + z * 251)), false);
        if (secondFloor) return;
        const float area = std::abs((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x));
        if (area < .35f || RockNoise(x, z, 21) < .58f)
            return;
        // An inset broken slab and its hairline crack stay inside the floor triangle.
        const V A{x + (a.x - x) * .68f, .012f, z + (a.z - z) * .68f};
        const V B{x + (b.x - x) * .68f, .012f, z + (b.z - z) * .68f};
        const V C{x + (c.x - x) * .68f, .012f, z + (c.z - z) * .68f};
        Tri(A, B, C, rockColor(x, z, .75f + RockNoise(x, z, 7) * .5f), false);
        const V inside{x, .018f, z};
        Tri({A.x, .018f, A.z}, {B.x, .018f, B.z},
            {B.x + (inside.x - B.x) * .045f, .018f, B.z + (inside.z - B.z) * .045f}, rockColor(x, z, .38f), false);
    };

    struct Corner
    {
        V p;
        float density;
    };

    // Clip two triangles against the signed passage field. The collision sampler
    // interpolates these SAME triangles, including their diagonal, at any chunk seam.
    const auto surface = [&](std::array<Corner, 3> input) {
        std::array<V,4> floor{};
        std::array<V,2> edge{};
        size_t floorCount = 0, edgeCount = 0;
        for (int i = 0; i < 3; ++i)
        {
            const auto &a = input[i], &b = input[(i + 1) % 3];
            if (a.density >= 0)
                floor[floorCount++] = a.p;
            if ((a.density >= 0) != (b.density >= 0))
            {
                const float t = a.density / (a.density - b.density);
                const V p{a.p.x + (b.p.x - a.p.x) * t, 0, a.p.z + (b.p.z - a.p.z) * t};
                floor[floorCount++] = p;
                edge[edgeCount++] = p;
            }
        }
        if (floorCount < 3)
            return;
        ActorScope terrain(*this, "Cave floor and rock edge", false, true);
        for (size_t i = 1; i + 1 < floorCount; ++i)
        {
            const V a = floor[0], b = floor[i], c = floor[i + 1];
            if (secondFloor)
            {
                floorFacet(a,b,c);
                continue;
            }
            const V ab{(a.x + b.x) * .5f, 0, (a.z + b.z) * .5f};
            const V bc{(b.x + c.x) * .5f, 0, (b.z + c.z) * .5f};
            const V ca{(c.x + a.x) * .5f, 0, (c.z + a.z) * .5f};
            floorFacet(a, ab, ca);
            floorFacet(ab, b, bc);
            floorFacet(ca, bc, c);
            floorFacet(ab, bc, ca);
        }
        if (edgeCount == 2)
        {
            const V a = edge[0], b = edge[1];
            const auto high = [secondFloor](V p) -> V {
                if (secondFloor)
                {
                    const bool cliff = CrystalCaveLayout::SecondFloorRegion({p.x,p.z}) == Region::BeastsLair;
                    if (std::hypot(p.x,p.z) > 550.f)
                        return {p.x, 7.f + 2.f*std::sin(p.x*.05f+p.z*.07f) +
                            1.5f*std::cos(p.z*.13f), p.z};
                    return {p.x,(cliff ? 11.f : 1.6f) + .7f*std::sin(p.x*.22f+p.z*.37f),p.z};
                }
                return {p.x, 4.8f + std::sin(p.x * .37f + p.z * .24f) * 1.2f + std::cos(p.z * .31f) * .7f, p.z};
            };
            const V A = high(a), B = high(b);
            const size_t begin = m_faces.size();
            // Uneven rock lip lies on the solid side, never across the walking strip.
            float nx = -(b.z - a.z), nz = b.x - a.x;
            const float length = std::hypot(nx, nz);
            if (length > .001f)
            {
                nx /= length;
                nz /= length;
                if (m_caveLayout.Sample((a.x + b.x) * .5f + nx, (a.z + b.z) * .5f + nz) > 0)
                {
                    nx = -nx;
                    nz = -nz;
                }
                // Layered, faceted rock mass; all relief extends into the solid side.
                const V midA{a.x + nx * .32f, A.y * .38f, a.z + nz * .32f};
                const V midB{b.x + nx * .32f, B.y * .38f, b.z + nz * .32f};
                const V ridgeA{a.x + nx * .65f, A.y * .73f, a.z + nz * .65f};
                const V ridgeB{b.x + nx * .65f, B.y * .73f, b.z + nz * .65f};
                const std::array<V, 4> left = {a, midA, ridgeA, A}, right = {b, midB, ridgeB, B};
                const float x = (a.x + b.x) * .5f, z = (a.z + b.z) * .5f;
                for (int layer = 0; layer < 3; ++layer)
                {
                    Tri(left[layer], right[layer], right[layer + 1], RemainingSurfaceColor(
                        RemainingModels::Asset::cave_wall_repeat,rockColor(x,z,.68f + layer * .09f),
                        static_cast<int>(x + z * 251) + layer), false);
                    Tri(left[layer], right[layer + 1], left[layer + 1],
                        rockColor(x + .31f, z + .17f, .96f - layer * .09f), false);
                }
                Quad(A, B, {B.x + nx * 2.5f, B.y - 1.1f, B.z + nz * 2.5f},
                     {A.x + nx * 2.5f, A.y - 1.1f, A.z + nz * 2.5f}, rockColor(x, z, .55f), false);
                const float detail = RockNoise(x, z, 17);
                if (length > 1.5f && dressedWallEdges < (secondFloor ? 4u : 2u) && detail > .82f)
                {
                    const float yaw = std::atan2(nx, -nz);
                    if (!secondFloor && PlaceLabyrinthProp(Prop::f1_wall_foot, {x,0,z},
                        {length,.78f,1.5f}, yaw, rockColor(x,z,2.4f)))
                    {
                        ++dressedWallEdges;
                        if (detail > .94f)
                            PlaceLabyrinthProp(Prop::f1_wall_pebbles, {x + nx*.32f,0,z + nz*.32f},
                                {1.15f,.17f,.64f}, yaw, rockColor(x,z,2.f));
                    }
                    else if (secondFloor && CrystalCaveLayout::SecondFloorRegion({x,z}) == Region::BeastsLair)
                    {
                        constexpr Prop rocks[] = {Prop::beast_cliff_straight, Prop::beast_cliff_curve,
                            Prop::beast_cliff_junction, Prop::beast_cave_entrance};
                        const auto index = Hash(static_cast<int>(x*31 + z*171)) % std::size(rocks);
                        const bool mouth = rocks[index] == Prop::beast_cave_entrance;
                        const V base{x + nx*1.65f, mouth ? 7.3f : 0.f, z + nz*1.65f};
                        if (PlaceLabyrinthProp(rocks[index], base, {length * 1.25f,mouth ? 5.f : 12.4f,2.8f}, yaw,
                            {.65f,.59f,.52f,1})) ++dressedWallEdges;
                    }
                }
                if (length > 1.5f && !secondFloor)
                {
                    const V rock{x + nx * .75f, 0, z + nz * .75f};
                    using Environment = RafdoniaModels::Environment;
                    constexpr Environment rocks[] = {Environment::Rock01,Environment::Rock02,Environment::Rock03};
                    const auto kind = rocks[Hash(static_cast<int>(x * 5 + z * 251)) % std::size(rocks)];
                    const float radius = .65f + RockNoise(x,z,9) * .35f;
                    const float height = .7f + RockNoise(x,z,10) * 1.1f;
                    if (!PlaceRafdoniaProp(kind,rock,{radius * 2,height,radius * 2},0,rockColor(x,z,1.4f)))
                        Cylinder(rock,radius,height,rockColor(x,z,.88f),5,.22f);
                }
            }
            RegisterFadeBuilding(begin);
        }
    };

    {
        // One terrain mesh Actor per chunk, rather than one Actor per triangle.
        ActorScope mesh(*this, "Cave chunk terrain mesh");
        const int endX = secondFloor ? chunk.x + ChunkCells : (std::min)(config.cells-1,chunk.x+ChunkCells);
        const int endZ = secondFloor ? chunk.z + ChunkCells : (std::min)(config.cells-1,chunk.z+ChunkCells);
        for (int z = chunk.z; z < endZ; ++z)
            for (int x = chunk.x; x < endX; ++x)
            {
                const auto corner = [&](int xx, int zz) -> Corner {
                    const auto p = m_caveLayout.Vertex(xx, zz);
                    return {{p.x, 0, p.z}, m_caveLayout.Density(xx, zz)};
                };
                const auto a = corner(x, z), b = corner(x + 1, z), c = corner(x + 1, z + 1), d = corner(x, z + 1);
                if ((std::max)({a.density, b.density, c.density, d.density}) < 0)
                    continue;
                surface({a, b, c});
                surface({a, c, d});
            }
    }

    for (const auto &crystal : m_caveLayout.Crystals())
        if (owns(crystal.position.x, crystal.position.z))
        {
            ActorScope actor(*this, "Luminous blue violet crystal");
            const V p{crystal.position.x, crystal.baseHeight, crystal.position.z};
            const float nx = crystal.inward.x, nz = crystal.inward.z;
            if (PlaceRemaining(RemainingModels::Asset::cave_crystal_cluster,p,
                               {.84f,crystal.height / 2.3f,.84f},std::atan2(-nx,nz),
                               {.84f + crystal.hue * .12f,.87f,1,1}))
                continue;
            // A visible stone socket joins each cluster to the wall or central bedrock.
            Cylinder({p.x, p.y - .1f, p.z}, .53f, .35f, rockColor(p.x, p.z, .85f), 5, .35f);
            constexpr float crystalBrightness = .6048f;

            for (int shard = 0; shard < 3; ++shard)
            {
                const float offset = shard == 0 ? 0.f : (shard == 1 ? -.34f : .32f);
                const float height = crystal.height * (shard == 0 ? 1.f : (shard == 1 ? .57f : .41f));
                const float radius = shard == 0 ? .28f : .16f;
                const V root{p.x - nz * offset, p.y + .18f, p.z + nx * offset};
                const V shoulder{root.x + nx * height * .16f, root.y + height * .69f, root.z + nz * height * .16f};
                const V tip{root.x + nx * height * .28f, root.y + height, root.z + nz * height * .28f};
                for (int face = 0; face < 5; ++face)
                {
                    const float a = face * 1.256637f, b = (face + 1) * 1.256637f;
                    const V lowA{root.x + std::cos(a) * radius, root.y, root.z + std::sin(a) * radius};
                    const V lowB{root.x + std::cos(b) * radius, root.y, root.z + std::sin(b) * radius};
                    const V highA{shoulder.x + std::cos(a) * radius * .85f, shoulder.y,
                                  shoulder.z + std::sin(a) * radius * .85f};
                    const V highB{shoulder.x + std::cos(b) * radius * .85f, shoulder.y,
                                  shoulder.z + std::sin(b) * radius * .85f};
                    const float highlight = ((face == 1 || face == 4) ? 1.f : .48f) * crystalBrightness;
                    const Color body{(.015f + crystal.hue * .02f) * highlight, .16f * highlight, 1.12f * highlight, 1};
                    Quad(lowA, lowB, highB, highA, body, false);
                    Tri(highA, highB, tip, {.025f * highlight, .24f * highlight, 1.55f * highlight, 1}, false);
                    if (face == 1)
                    {
                        const float ox = std::cos((a + b) * .5f) * .012f, oz = std::sin((a + b) * .5f) * .012f;
                        Tri({highA.x + ox, highA.y + .004f, highA.z + oz},
                            {highA.x + (highB.x - highA.x) * .14f + ox, highA.y + .004f,
                             highA.z + (highB.z - highA.z) * .14f + oz},
                            {tip.x + ox, tip.y + .004f, tip.z + oz},
                            {.045f * crystalBrightness, .32f * crystalBrightness, 1.85f * crystalBrightness, 1}, false);
                    }
                }
            }
        }

    const auto fieldLandmarks = secondFloor ? m_caveLayout.LandmarksIn(low,{low.x+size,low.z+size}) :
        std::vector<CrystalCaveLayout::Landmark>{};
    const auto &landmarks = secondFloor ? fieldLandmarks : m_caveLayout.Landmarks();
    for (const auto &landmark : landmarks)
        if (owns(landmark.position.x, landmark.position.z))
        {
            ActorScope actor(*this, secondFloor ? "Second floor terrain prop" : landmark.kind == CrystalCaveLayout::LandmarkKind::Pool ?
                             "Underground pool" : "Natural boulder");
            const auto p = landmark.position;
            if (landmark.kind == CrystalCaveLayout::LandmarkKind::Ruin)
            {
                const size_t begin = m_faces.size();
                const float width = landmark.radius * 1.75f;
                const float angle = RockNoise(p.x,p.z,15) * 6.2831853f;
                const float height = .9f + RockNoise(p.x,p.z,7)*2.5f;
                const bool dead = CrystalCaveLayout::SecondFloorRegion(p) == Region::LandOfDead;
                const float shape = RockNoise(p.x,p.z,32);
                const bool rubble = dead && shape > .63f;
                const Prop model = dead ? (rubble ? Prop::dead_ruin_rubble : Prop::dead_ruin_wall) :
                    (shape > .82f ? Prop::desert_rock_spire : shape > .53f ? Prop::desert_ruin_column : Prop::desert_ruin_wall);
                const Color ruinLight = dead ? Color{.56f,.55f,.62f,1} : Color{.86f,.78f,.66f,1};
                const float modelHeight = model == Prop::desert_rock_spire ? height*2.2f : rubble ? height*.48f : height;
                if (!PlaceLabyrinthProp(model,{p.x,0,p.z}, {width, modelHeight, landmark.radius*.8f},
                                        angle,ruinLight) && !PlaceRafdoniaProp(RafdoniaModels::Environment::Wall4m,{p.x,0,p.z},
                                       {width,height,landmark.radius*.8f},angle,rockColor(p.x,p.z,2.5f)))
                    Box({p.x,0,p.z},width,landmark.radius*.8f,height,rockColor(p.x,p.z,2.f),angle);
                RegisterFadeBuilding(begin);
                continue;
            }
            if (landmark.kind == CrystalCaveLayout::LandmarkKind::Tree)
            {
                using Environment = RafdoniaModels::Environment;
                const size_t begin = m_faces.size();
                const float height = 7.5f + RockNoise(p.x,p.z,4) * 4.f;
                const float light = .64f + m_caveLayout.Illumination(p.x,p.z) * .42f;
                const float angle = RockNoise(p.x,p.z,19) * 6.2831853f;
                const Prop tree = RockNoise(p.x,p.z,33) > .83f ? Prop::forest_canopy_grove : Prop::forest_canopy_tree;
                if (!PlaceLabyrinthProp(tree,{p.x,0,p.z},{height*.74f,height,height*.74f},angle,{light,light,light,1}) &&
                    !PlaceRafdoniaProp(Environment::TreeBroadleaf,{p.x,0,p.z},{height*.74f,height,height*.74f},
                                       angle,{light,light,light,1}))
                {
                    Cylinder({p.x,0,p.z},landmark.radius*.54f,height*.7f,{.24f,.17f,.12f,1},6);
                    Cylinder({p.x,height*.52f,p.z},height*.30f,height*.48f,{.16f,.32f,.17f,1},8,height*.12f);
                }
                if (RockNoise(p.x,p.z,22) > .63f)
                    PlaceLabyrinthProp(Prop::forest_underbrush,{p.x,0,p.z},
                        {landmark.radius*2.f,.65f,landmark.radius*1.6f},angle,{light,light,light,1});
                RegisterFadeBuilding(begin);
                continue;
            }
            if (landmark.kind == CrystalCaveLayout::LandmarkKind::Pool)
            {
                using Asset = RemainingModels::Asset;
                const auto *water = m_buildingLibrary.RemainingVisual(Asset::cave_pool_surface);
                const auto *bank = m_buildingLibrary.RemainingVisual(Asset::cave_pool_bank_arc);
                if (water && bank)
                {
                    const auto shape = [&](V v, float angle) -> V {
                        const float bearing = std::atan2(v.z,v.x) + angle;
                        const float radius = std::hypot(v.x,v.z);
                        const float wet = .82f + .10f * std::sin(bearing * 3 + p.x) + .05f * std::cos(bearing * 5 + p.z);
                        const float distance = landmark.radius * (radius <= 4.12f ? radius / 4.12f * wet :
                            wet + (1 - wet) * (std::min)(1.f,(radius - 4.12f) / .38f));
                        return {p.x + std::cos(bearing) * distance,v.y,p.z + std::sin(bearing) * distance};
                    };
                    const auto draw = [&](const RafdoniaAsset &mesh, float angle, Color light) {
                        for (const auto &face : mesh.mesh.faces)
                            Tri(shape(face.vertices[0],angle),shape(face.vertices[1],angle),shape(face.vertices[2],angle),
                                {face.color.r * light.r,face.color.g * light.g,face.color.b * light.b,face.color.a},false);
                    };
                    const float glow = .13f + .85f * m_caveLayout.Illumination(p.x,p.z);
                    draw(*water,0,{glow,glow,glow,1});
                    const Color stone = rockColor(p.x,p.z,1.4f);
                    for (int sector = 0; sector < 12; ++sector)
                        draw(*bank,static_cast<float>(sector) * .5235988f,stone);
                    continue;
                }
                // Keep the rocky bank inside the existing circular collision footprint.
                // An uneven waterline and locally lit ripples distinguish water from a void.
                const auto edge = [&](int index, float scale, float height) -> V {
                    const float angle = (index % 24) * .26179939f;
                    const float irregular = .82f + .10f * std::sin(angle * 3 + p.x) + .05f * std::cos(angle * 5 + p.z);
                    return {p.x + std::cos(angle) * landmark.radius * irregular * scale, height,
                            p.z + std::sin(angle) * landmark.radius * irregular * scale};
                };
                const auto waterFace = [&](V a, V b, V c, float reflection) {
                    const float x = (a.x + b.x + c.x) / 3, z = (a.z + b.z + c.z) / 3;
                    const float light = m_caveLayout.Illumination(x, z);
                    const float ambient = 1 - m_caveLayout.Darkness(x, z);
                    const float brightness = (.045f * ambient + .32f * light) * reflection * 3.96f;
                    Tri(a, b, c, {brightness * .48f, brightness * .80f, brightness * 1.4f, 1}, false);
                };

                for (int i = 0; i < 24; ++i)
                {
                    const V a = edge(i, 1, .06f), b = edge(i + 1, 1, .06f);
                    const V innerA = edge(i, .62f, .06f), innerB = edge(i + 1, .62f, .06f);
                    waterFace({p.x, .06f, p.z}, innerA, innerB, .78f);
                    waterFace(innerA, a, b, 1.05f);
                    waterFace(innerA, b, innerB, .96f);

                    const float angleA = i * .26179939f, angleB = (i + 1) * .26179939f;
                    const V bankA{p.x + std::cos(angleA) * landmark.radius, .09f,
                                  p.z + std::sin(angleA) * landmark.radius};
                    const V bankB{p.x + std::cos(angleB) * landmark.radius, .09f,
                                  p.z + std::sin(angleB) * landmark.radius};
                    Quad(a, bankA, bankB, b, rockColor(a.x, a.z, 1.25f), false);

                    if (i % 3 == 0)
                        waterFace(edge(i, .70f, .075f), edge(i + 1, .70f, .075f), edge(i + 1, .73f, .075f), 1.65f);
                }
            }
            else
            {
                const size_t begin = m_faces.size();
                using Environment = RafdoniaModels::Environment;
                constexpr Environment rocks[] = {Environment::Rock01,Environment::Rock02,Environment::Rock03};
                const auto kind = rocks[Hash(static_cast<int>(p.x)*31+static_cast<int>(p.z))%std::size(rocks)];
                const bool authored = secondFloor && PlaceLabyrinthProp(Prop::beast_cave_inner_rocks,{p.x,0,p.z},
                    {landmark.radius*1.4f,landmark.radius*.85f,landmark.radius*1.4f},0,{.74f,.67f,.55f,1});
                if (!authored && !PlaceRafdoniaProp(kind,{p.x,0,p.z},{landmark.radius*1.4f,landmark.radius*.85f,landmark.radius*1.4f},
                                       0,rockColor(p.x,p.z,1.6f)))
                    Cylinder({p.x, 0, p.z}, landmark.radius, landmark.radius * .85f, rockColor(p.x, p.z, 1.3f), 7,
                             landmark.radius * .35f);
                RegisterFadeBuilding(begin);
            }
        }

    if (secondFloor)
    {
        // One small translucent composition per eligible chunk, off the main trail.
        for (int dz = 8; dz <= 32; dz += 24)
        {
            const CrystalCaveLayout::Point p{low.x + 15.f, low.z + static_cast<float>(dz)};
            const auto region = CrystalCaveLayout::SecondFloorRegion(p);
            if ((region != Region::LandOfDead && region != Region::RockDesert) ||
                CrystalCaveLayout::SecondFloorTrailDistance(p) < 9.f || !m_caveLayout.Walkable(p.x,p.z,3.f))
                continue;
            ActorScope effect(*this, "Labyrinth ground effect");
            if (region == Region::LandOfDead)
            {
                PlaceLabyrinthProp(Prop::dead_shallow_pool, {p.x,0,p.z}, {4.f,.002f,2.1f}, 0, {.56f,.61f,.69f,.8f});
                PlaceLabyrinthProp(Prop::dead_ground_mist, {p.x,0,p.z}, {6.f,.65f,2.4f}, 0, {.68f,.72f,.79f,.55f});
            }
            else
                PlaceLabyrinthProp(Prop::desert_ground_dust, {p.x,0,p.z}, {6.f,.52f,2.4f}, 0, {.82f,.73f,.62f,.55f});
            break;
        }
    }

    if (!secondFloor && owns(0, 0))
    {
        ActorScope monument(*this, "Diflan Groundel Gavrilius monument");
        const size_t begin = m_faces.size();
        if (!PlaceRemaining(RemainingModels::Asset::cave_obelisk,{0,0,0},{1,1,1},0,rockColor(0,0,1.7f)))
        {
            Cylinder({0, 0, 0}, 3, 1.2f, rockColor(0, 0, 1.5f), 8);
            Cylinder({0, 1.2f, 0}, 1.7f, 7, rockColor(0, 0, 1.7f), 4, .9f);
            Cylinder({0, 8.2f, 0}, .9f, 2, rockColor(0, 0, 1.7f), 4, 0);
        }
        RegisterFadeBuilding(begin);
        AddLandmark({{0, 11, 0}, L"디플란 그라운델 가브릴리우스 기념비"});
    }
    const bool open = LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes);
    if (secondFloor)
        for (size_t i=0; i<std::size(SecondFloorCrossings); ++i)
        {
            const auto p = SecondFloorCrossings[i];
            if (owns(p.x,p.z)) AddLandmark({{p.x,.15f,p.z},SecondFloorCrossingNames[i]});
        }
    for (size_t i=0; i<m_caveLayout.Portals().size() && (!secondFloor || open); ++i)
    {
        const auto p = m_caveLayout.Portals()[i];
        if (!owns(p.x, p.z))
            continue;
        // A suspended portal, without an invented architectural gate or altar.
        ActorScope portal(*this, "Labyrinth floor portal", true);
        if (secondFloor) m_descentPortalActors[i] = portal.id;
        const size_t begin = m_faces.size();
        if (!PlaceRemaining(RemainingModels::Asset::cave_floor2_portal,{p.x,0,p.z}))
        {
            for (int segment = 0; segment < 24; ++segment)
            {
                const float a = segment * .2617994f, b = (segment + 1) * .2617994f;
                Quad({p.x + std::cos(a) * 2.3f, 3 + std::sin(a) * 3, p.z},
                     {p.x + std::cos(b) * 2.3f, 3 + std::sin(b) * 3, p.z},
                     {p.x + std::cos(b) * 1.9f, 3 + std::sin(b) * 2.6f, p.z},
                     {p.x + std::cos(a) * 1.9f, 3 + std::sin(a) * 2.6f, p.z}, {.18f, .52f, .85f, 1}, false);
            }
        }
        RegisterFadeBuilding(begin);
        AddLandmark({{p.x, 7.5f, p.z}, secondFloor ? L"1층 수정동굴로 내려가는 포털" : PortalNames[i]});
    }
    CaptureActors();
}

void PrototypeWorld::UpdateCaveChunks()
{
    if (!m_crystalCave)
        return;
    // Retain a bounded geometry cache; topology/spawn data survive cache recycling.
    // No full-map geometry generation on zoom-out.
    if (m_caveBuiltChunks > 96)
        ClearCaveGeometry();

    const float viewportDiagonal =
        std::hypot(static_cast<float>(m_renderer.Width()), static_cast<float>(m_renderer.Height()));
    const float radius =
        (std::min)(140.f,
                   viewportDiagonal / ((std::max)(.01f, Scale()) * 2.f * (std::max)(.5f, std::sin(m_pitch))) + 12.f);
    const float halfDiagonal = ChunkCells * m_caveLayout.Settings().cellSize * .707107f;
    const bool secondFloor = m_caveFloor == CaveFloor::SecondFloor;
    if (secondFloor)
    {
        if (!m_observing) UpdateSecondFloorPopulation();
        constexpr float prefetch = 112.f;
        const auto stream = [&](float x, float z, float reach) {
            const float chunkSize = ChunkCells*m_caveLayout.Settings().cellSize;
            const float origin = m_caveLayout.Origin();
            const int left = CaveCell(x-reach,origin,chunkSize), right = CaveCell(x+reach,origin,chunkSize);
            const int top = CaveCell(z-reach,origin,chunkSize), bottom = CaveCell(z+reach,origin,chunkSize);
            for (int row = top; row <= bottom; ++row)
                for (int column = left; column <= right; ++column)
                    if (m_fieldGeometryCells.insert(TrapCell(column,row)).second)
                        m_caveChunks.push_back({0,column*ChunkCells,row*ChunkCells});
        };
        stream(m_cameraX,m_cameraZ,radius);
        stream(m_player.x,m_player.z,prefetch);
        if (m_caveChunks.size() > 180)
        {
            ClearCaveGeometry();
            stream(m_cameraX,m_cameraZ,radius);
            stream(m_player.x,m_player.z,prefetch);
        }
    }
    std::vector<std::pair<float,CaveChunk *>> pending;
    for (auto &chunk : m_caveChunks)
    {
        const auto center = m_caveLayout.Vertex(chunk.x + ChunkCells / 2, chunk.z + ChunkCells / 2);
        const float x = center.x, z = center.z;
        const float playerDistance = std::hypot(x-m_player.x,z-m_player.z);
        const bool active = std::hypot(x-m_cameraX,z-m_cameraZ) < radius+halfDiagonal || playerDistance<70.f;
        if (active && !chunk.actor && (!secondFloor || playerDistance < halfDiagonal))
            BuildCaveChunk(chunk);
        else if (secondFloor && !chunk.actor && (active || playerDistance < 112.f))
            pending.emplace_back(playerDistance,&chunk);
        if (chunk.actor)
            m_sceneGraph.SetEnabled(chunk.actor, active);
    }
    const size_t buildCount = (std::min)(size_t{3},pending.size());
    std::partial_sort(pending.begin(),pending.begin()+buildCount,pending.end(),
                      [](const auto &a,const auto &b) { return a.first<b.first; });
    for (size_t i=0; i<buildCount; ++i)
    {
        auto &chunk = *pending[i].second;
        BuildCaveChunk(chunk);
        const auto p = m_caveLayout.Vertex(chunk.x+ChunkCells/2,chunk.z+ChunkCells/2);
        m_sceneGraph.SetEnabled(chunk.actor,pending[i].first < 70.f ||
                                std::hypot(p.x-m_cameraX,p.z-m_cameraZ)<radius+halfDiagonal);
    }
    if (secondFloor) DiscoverSecondFloor();
}

void PrototypeWorld::DiscoverSecondFloor()
{
    if (m_observing) return;
    const int x = CaveCell(m_player.x,0,SurveyCellSize), z = CaveCell(m_player.z,0,SurveyCellSize);
    const uint64_t center = TrapCell(x,z);
    if (m_secondFloorSurveyCenter != center)
    {
        m_secondFloorSurveyCenter = center;
        constexpr int radius = static_cast<int>(SurveyRadius / SurveyCellSize);
        for (int dz=-radius; dz<=radius; ++dz)
            for (int dx=-radius; dx<=radius; ++dx)
                if (dx*dx + dz*dz <= radius*radius)
                {
                    const auto [tile,bit] = SurveyBit(x+dx,z+dz);
                    m_secondFloorSurveyTiles[tile] |= bit;
                }
    }
    if (!LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes)) return;
    for (size_t i=0; i<m_secondFloorKnownPortals.size(); ++i)
    {
        const auto portal = m_caveLayout.Portals()[i];
        if (!m_secondFloorKnownPortals[i] && std::hypot(portal.x-m_player.x,portal.z-m_player.z)<26.f &&
            m_caveLayout.ClearSight({m_player.x,m_player.z},portal))
            m_secondFloorKnownPortals[i] = true;
    }
}

bool PrototypeWorld::SecondFloorExplored(float x, float z) const
{
    const auto [tile,bit] = SurveyBit(CaveCell(x,0,SurveyCellSize),CaveCell(z,0,SurveyCellSize));
    const auto found = m_secondFloorSurveyTiles.find(tile);
    return found != m_secondFloorSurveyTiles.end() && (found->second & bit) != 0;
}

bool PrototypeWorld::CaveInVision(const CaveMonster &monster, V target, bool playerTarget,
                                  bool ignoreArcherStealth) const
{
    const auto profile = VisionProfiles[static_cast<int>(monster.spawn.monster)];
    const float dx = target.x - monster.position.x, dz = target.z - monster.position.z;
    const float distance = std::hypot(dx, dz);
    if (playerTarget && !ignoreArcherStealth && ArcherStealthActive())
        return !ArcherHiddenFrom(monster);
    if (playerTarget && EssenceHides(target))
        return distance <= Essence::CamouflageRadius;
    const float sightScale = EssenceSightScale(playerTarget);
    if (distance < 2.5f * sightScale)
        return true;
    const float dot = (-std::sin(monster.heading) * dx + std::cos(monster.heading) * dz) / distance;
    const float darkness = m_caveLayout.Darkness(target.x, target.z);
    if (darkness >= .95f)
        return false;
    if (dot > .65f && distance < 6.f * sightScale)
        return true;
    const float centrality = (std::clamp)((dot - profile.outerCos) / (1.f - profile.outerCos), 0.f, 1.f);
    const float range = (profile.peripheral + (profile.forward - profile.peripheral) * centrality) *
                        (1.f - darkness * .55f) * (monster.memory > 0 ? 1.15f : 1.f);
    return dot > profile.outerCos && distance < range * sightScale;
}

void PrototypeWorld::BuildCaveVision()
{
    // Temporary debug geometry, discarded with the animated actor faces after rendering.
    const auto distanceSquared = [&](const CaveMonster *monster) {
        const float x = monster->position.x - m_player.x, z = monster->position.z - m_player.z;
        return x * x + z * z;
    };
    std::vector<CaveMonster *> nearby;
    for (auto &monster : m_caveMonsters)
        if (monster.hp > 0 && monster.active && distanceSquared(&monster) < 35.f * 35.f)
            nearby.push_back(&monster);
    std::partial_sort(
        nearby.begin(), nearby.begin() + (std::min)(size_t(8), nearby.size()), nearby.end(),
        [&](const CaveMonster *a, const CaveMonster *b) { return distanceSquared(a) < distanceSquared(b); });
    if (nearby.size() > 8)
        nearby.resize(8);
    const ActorId previousActor = m_currentActor;
    for (auto *monster : nearby)
    {
        m_currentActor = monster->actor;
        constexpr int segments = 48;
        auto &edge = monster->visionEdges;
        if (m_caveAiTime >= monster->nextVisionRefresh)
        {
            monster->nextVisionRefresh = m_caveAiTime + .1f;
            monster->visionOrigin = {monster->position.x, .045f, monster->position.z};
            for (int i = 0; i < segments; ++i)
            {
                const float angle = i * 6.2831853f / segments;
                const float x = std::sin(angle), z = std::cos(angle);
                edge[i] = monster->visionOrigin;
                for (float distance = .5f; distance < 33.f; distance += .5f)
                {
                    const V p{monster->position.x + x * distance, .045f, monster->position.z + z * distance};
                    if (!CaveInVision(*monster, p) || m_caveLayout.Sample(p.x, p.z) <= 0)
                        break;
                    edge[i] = p;
                }
            }
        }
        const Color color = monster->state == CaveMonster::State::Chase
                                ? Color{1.f, .15f, .08f, .13f}
                                : (monster->memory > 0 ? Color{1.f, .65f, .1f, .13f} : Color{.15f, .9f, .45f, .10f});
        for (int i = 0; i < segments; ++i)
            Tri(monster->visionOrigin, edge[i], edge[(i + 1) % segments], color, false);
    }
    m_currentActor = previousActor;
}

const wchar_t *PrototypeWorld::CaveMonsterStateName(const CaveMonster &monster) const
{
    if (monster.state == CaveMonster::State::Flee)
        return L"도주";
    if (monster.attackPhase == 1)
        return L"공격 준비";
    if (monster.attackPhase == 2)
        return L"공격 후 회복";
    using State = CaveMonster::State;
    switch (monster.state)
    {
    case State::Alert:
        return L"경계";
    case State::Stalk:
        return L"미행";
    case State::Scent:
        return L"냄새 추적";
    case State::Chase:
        return monster.spawn.monster == CrystalCaveLayout::Monster::Goblin ||
                       monster.spawn.monster == CrystalCaveLayout::Monster::Gnome
                   ? L"전투 접근"
                   : L"돌진 접근";
    case State::Hidden:
        return L"은폐 매복";
    case State::Ambush:
        return L"기습 대기";
    case State::Rally:
        return L"재정비";
    case State::Return:
        return L"복귀";
    default:
        return monster.moving ? L"배회" : L"대기";
    }
}

void PrototypeWorld::ObserveCaveDeath(CaveMonster &observer, size_t victim)
{
    if (observer.hp <= 0 || victim < observer.groupBegin || victim >= observer.groupEnd)
        return;
    const unsigned bit = 1u << static_cast<unsigned>(victim - observer.groupBegin);
    if (observer.observedDeaths & bit)
        return;
    const auto &dead = m_caveMonsters[victim];
    const float distance = std::hypot(dead.position.x - observer.position.x, dead.position.z - observer.position.z);
    if (distance > 25.f || (distance > 6.f && !CaveInVision(observer, dead.position)) ||
        !m_caveLayout.ClearSight({observer.position.x, observer.position.z}, {dead.position.x, dead.position.z}))
        return;
    observer.observedDeaths |= bit;
    observer.judgmentDirty = true;
    observer.lastDanger = m_caveAiTime;
    observer.lastAllyDeath = m_caveAiTime;
    // The victim's location is known; the unseen player's live location is not.
    if (observer.memory <= 0)
    {
        observer.dangerPosition = dead.position;
        observer.dangerNpc = 0;
    }
}

void PrototypeWorld::NoteCaveHit(CaveMonster &monster, int damage, V danger, uint64_t attacker)
{
    if (damage<=0) return;
    MonsterJudgment::Damage(monster.judgment,damage,monster.stats.MaxHp());
    monster.judgmentDirty = true;
    monster.lastDanger = m_caveAiTime;
    monster.dangerPosition = danger;
    monster.dangerNpc = attacker;
    const auto *explorer = attacker ? FindCaveExplorer(attacker) : nullptr;
    if (!attacker || (explorer && explorer->guildPartySlot && !explorer->hostile))
        MarkGuildPartyThreat(monster);
}

void PrototypeWorld::StartCaveRetreat(CaveMonster &monster)
{
    monster.state = CaveMonster::State::Flee;
    monster.retreatOrigin = monster.target = monster.position;
    monster.fleeStarted = m_caveAiTime;
    monster.nextEscape = 0;
    monster.decision = 0;
    monster.attackPhase = 0;
    monster.essenceCasting = monster.essenceDecoyTarget = false;
    monster.route.clear();
    monster.waypoint = 0;
    monster.routeTimer = 0;
    monster.moving = false;
}

void PrototypeWorld::EvaluateCaveJudgment(CaveMonster &monster)
{
    if (m_npcPaused || (!monster.judgmentDirty && m_caveAiTime < monster.nextJudgment))
        return;
    const auto &profile = MonsterJudgment::Profiles[static_cast<int>(monster.spawn.monster)];
    const float distance = std::hypot(monster.position.x - m_player.x, monster.position.z - m_player.z);
    const bool fleeing = monster.state == CaveMonster::State::Flee;
    const bool rallying = monster.state == CaveMonster::State::Rally;
    monster.judgmentInterval = distance > 45.f ? 1.f : monster.memory > 0 || fleeing || rallying ? .25f : .75f;
    monster.judgmentInterval += (monster.spawn.id % 5) * .017f;

    // Group scans are bounded by the local pack; never search the whole population.
    const bool sampleDue = m_caveAiTime >= monster.nextGroupSample;
    if (sampleDue || monster.judgmentDirty)
    {
        monster.allies = 1;
        for (size_t i = monster.groupBegin; i < monster.groupEnd; ++i)
        {
            const auto &ally = m_caveMonsters[i];
            if (&ally == &monster)
                continue;
            if (ally.hp <= 0)
                ObserveCaveDeath(monster, i);
            else if (ally.state != CaveMonster::State::Flee && ally.state != CaveMonster::State::Rally &&
                     std::hypot(ally.position.x - monster.position.x, ally.position.z - monster.position.z) <= 18.f &&
                     m_caveLayout.ClearSight({monster.position.x, monster.position.z},
                                             {ally.position.x, ally.position.z}))
                ++monster.allies;
        }
    }
    if (sampleDue)
    {
        monster.explorers = 0;
        if (monster.memory>0 || m_caveAiTime-monster.lastDanger<6.f)
        {
            if (distance<=14.f && CaveInVision(monster,m_player,true) && CaveCombatSight(monster.position,m_player))
                ++monster.explorers;
            for (const auto &npc:m_caveExplorers)
            {
                if (monster.explorers>=5) break;
                if (npc.hp<=0 || npc.hostile || npc.waitingProtected) continue;
                const float gap=std::hypot(npc.position.x-monster.position.x,npc.position.z-monster.position.z);
                if (gap<=12.f && (!EssenceHides(npc.position) || gap<=Essence::CamouflageRadius) &&
                    (gap<=4.f || CaveInVision(monster,npc.position)) && CaveCombatSight(monster.position,npc.position))
                    ++monster.explorers;
            }
        }
        monster.nextGroupSample = m_caveAiTime + .6f + (monster.spawn.id % 7) * .03f;
    }
    int deaths = 0;
    for (unsigned mask = monster.observedDeaths; mask; mask >>= 1)
        deaths += mask & 1u;
    const float safeSeconds = m_caveAiTime - monster.lastDanger;
    const bool dangerKnown = monster.memory > 0 || safeSeconds < 6.f;
    const float elapsed = (std::clamp)(m_caveAiTime - monster.lastJudgment, 0.f, 2.f);
    MonsterJudgment::Evaluate(monster.judgment, profile, monster.hp, monster.stats.MaxHp(),
                              static_cast<int>(monster.groupEnd - monster.groupBegin), deaths, monster.allies,
                              monster.explorers,dangerKnown,elapsed,m_caveAiTime-monster.lastAllyDeath);
    monster.lastJudgment = m_caveAiTime;
    monster.nextJudgment = m_caveAiTime + monster.judgmentInterval;
    monster.judgmentDirty = false;
    ++monster.judgmentCount;

    if (!fleeing && !rallying && dangerKnown && m_caveAiTime>=monster.retreatReady &&
        MonsterJudgment::EnterFlee(monster.judgment, profile))
    {
        StartCaveRetreat(monster);
        m_systemMessages.Push(std::wstring(CaveMonsterName(monster)) +
                                  L"이 공포에 질려 도주합니다.",
                              SystemMessageKind::Status);
    }
}

void PrototypeWorld::UpdateCaveRetreat(CaveMonster &monster, int &sightBudget)
{
    using State = CaveMonster::State;
    using Action = MonsterJudgment::RetreatAction;
    if (monster.decision>0 || sightBudget<=0) return;
    monster.decision = .22f + static_cast<float>(monster.spawn.id % 5) * .025f;
    bool seen = false;
    float closest = 12.f;
    const uint64_t known = monster.dangerNpc;
    const auto consider = [&](V position, uint64_t identity, float distance) {
        const bool recent = known==identity && m_caveAiTime-monster.lastDanger<1.25f;
        if (distance>=closest || sightBudget<=0 ||
            (distance>4.5f && !recent && !CaveInVision(monster,position,identity==0))) return;
        --sightBudget;
        if (!CaveCombatSight(monster.position,position)) return;
        closest = distance;
        seen = true;
        monster.dangerPosition = position;
        monster.dangerNpc = identity;
    };
    if (!ArcherHiddenFrom(monster))
        consider(m_player,0,std::hypot(m_player.x-monster.position.x,m_player.z-monster.position.z));
    for (const auto &npc:m_caveExplorers)
    {
        if (sightBudget<=0) break;
        if (npc.hp<=0 || npc.hostile || npc.waitingProtected) continue;
        const float distance = std::hypot(npc.position.x-monster.position.x,npc.position.z-monster.position.z);
        if (!EssenceHides(npc.position) || distance<=Essence::CamouflageRadius)
            consider(npc.position,npc.profile.identity,distance);
    }
    if (seen) monster.lastDanger = m_caveAiTime;

    const bool supported = monster.allies>=2 && monster.allies>=monster.explorers &&
        monster.hp>monster.stats.MaxHp()/3;
    const bool cornered = seen && closest<=4.5f && !monster.moving;
    const Action action = MonsterJudgment::DecideRetreat(m_caveAiTime-monster.fleeStarted,seen,closest,cornered,
        supported,std::hypot(monster.position.x-monster.retreatOrigin.x,monster.position.z-monster.retreatOrigin.z));
    if (action==Action::Counter || (monster.state==State::Rally && seen && m_caveAiTime>=monster.rallyUntil &&
        (supported || m_caveAiTime>=monster.rallyUntil+1.8f)))
    {
        monster.state = State::Chase;
        monster.target = monster.dangerPosition;
        monster.companionTarget = monster.dangerNpc;
        monster.companionSense = .4f;
        monster.memory = 4.f;
        monster.retreatReady = m_caveAiTime+7.f;
        monster.heading = std::atan2(monster.position.x-monster.target.x,monster.target.z-monster.position.z);
        m_systemMessages.Push(std::wstring(CaveMonsterName(monster)) + L"이 돌아서서 반격합니다.");
    }
    else if (monster.state==State::Flee && action==Action::Regroup)
    {
        monster.state = State::Rally;
        monster.rallyUntil = m_caveAiTime+1.4f;
        monster.moving = false;
    }
    else if (monster.state==State::Rally && !seen && m_caveAiTime>=monster.rallyUntil &&
        m_caveAiTime-monster.lastDanger>=1.2f)
    {
        monster.state = State::Return;
        monster.target = {monster.spawn.position.x, .04f, monster.spawn.position.z};
        monster.memory = 0;
        monster.companionTarget = 0;
        monster.retreatReady = m_caveAiTime+7.f;
    }
}

void PrototypeWorld::SelectCaveEscape(CaveMonster &monster, int &routeBudget)
{
    if (m_caveAiTime < monster.nextEscape)
        return;
    // Keep a selected detour until it finishes; replanning every second can strand a fleeing actor.
    if (!monster.route.empty() && monster.waypoint < monster.route.size())
        return;
    monster.nextEscape = m_caveAiTime + .8f + (monster.spawn.id % 5) * .03f;
    const CrystalCaveLayout::Point from{monster.position.x, monster.position.z};
    const auto dangerGap = [&](CrystalCaveLayout::Point point) {
        return std::hypot(point.x-monster.dangerPosition.x,point.z-monster.dangerPosition.z);
    };
    // Recover beside a nearby ally holding ground when that route also leads away from danger.
    for (size_t i=monster.groupBegin; i<monster.groupEnd; ++i)
    {
        const auto &ally = m_caveMonsters[i];
        if (&ally==&monster || ally.hp<=0 || ally.state==CaveMonster::State::Flee ||
            ally.state==CaveMonster::State::Rally) continue;
        const float gap = std::hypot(ally.position.x-from.x,ally.position.z-from.z);
        if (gap<4.f || gap>14.f) continue;
        const float progress = 1.f-2.f/gap;
        const CrystalCaveLayout::Point goal{from.x+(ally.position.x-from.x)*progress,
            from.z+(ally.position.z-from.z)*progress};
        if (dangerGap(goal)<dangerGap(from)+2.f || !m_caveLayout.ClearWalk(from,goal,1.25f)) continue;
        monster.target = {goal.x,.04f,goal.z};
        monster.route.clear();
        return;
    }
    const float away =
        std::atan2(monster.position.x - monster.dangerPosition.x, monster.position.z - monster.dangerPosition.z);
    // Sample a few escape directions. Each must gain distance and fit the body radius.
    for (float length : {12.f, 6.f, 3.f})
        for (float turn : {0.f, .55f, -.55f, 1.1f, -1.1f})
        {
            const CrystalCaveLayout::Point goal{from.x + std::sin(away + turn) * length,
                                                from.z + std::cos(away + turn) * length};
            if (!m_caveLayout.Walkable(goal.x, goal.z, 1.25f))
                continue;
            if (m_caveLayout.ClearWalk(from, goal))
            {
                monster.target = {goal.x, .04f, goal.z};
                monster.route.clear();
                return;
            }
            if (length == 12.f && routeBudget > 0)
            {
                --routeBudget;
                auto route = m_caveLayout.FindRoute(from, goal);
                if (route.empty())
                    continue;
                monster.target = {goal.x, .04f, goal.z};
                monster.route = std::move(route);
                monster.waypoint = 0;
                monster.routeTimer = 2.f;
                return;
            }
        }
    monster.target = monster.position;
    monster.route.clear();
}

void PrototypeWorld::ThinkCaveMonster(CaveMonster &monster, float dt, int &routeBudget, int &sightBudget)
{
    if (m_cavePlayerHp<=0 || m_observing) return;
    const auto &effect = EssenceEffects(Essence::Kind::CorruptedGnome);
    const bool hiddenFromMonster = ArcherHiddenFrom(monster);
    const bool taunted = !hiddenFromMonster && monster.essenceTauntedUntil > m_essenceTime;
    const bool lureActive = HasEssence(Essence::Kind::CorruptedGnome) && effect.activeUntil > m_essenceTime;
    const bool lured = lureActive && (monster.essenceDecoyTarget ||
        (std::hypot(monster.position.x - effect.decoy.x, monster.position.z - effect.decoy.z) < 12.f &&
         CaveInVision(monster, effect.decoy) && CaveCombatSight(monster.position, effect.decoy)));
    using State = CaveMonster::State;
    using Kind = CrystalCaveLayout::Monster;
    const bool gnomeAmbush = UsesGnomeAmbush(monster.spawn.monster, monster.visual);
    const auto point = [](V p) -> CrystalCaveLayout::Point { return {p.x, p.z}; };
    const float distance = std::hypot(m_player.x - monster.position.x, m_player.z - monster.position.z);
    const float homeDistance =
        std::hypot(monster.position.x - monster.spawn.position.x, monster.position.z - monster.spawn.position.z);
    monster.memory = (std::max)(0.f, monster.memory - dt);
    monster.decision -= dt;
    const State previous = monster.state;
    EvaluateCaveJudgment(monster);
    const bool retreating = monster.state==State::Flee || monster.state==State::Rally;
    monster.essenceDecoyTarget = lured && !taunted && !retreating;
    if (retreating)
        UpdateCaveRetreat(monster,sightBudget);
    else if (!taunted && !lured && ThinkNightTarget(monster,dt,routeBudget))
        return;
    else if (taunted || monster.essenceDecoyTarget)
    {
        monster.state = State::Chase;
        monster.target = monster.essenceDecoyTarget ? effect.decoy : m_player;
        monster.companionTarget = 0;
        monster.memory = 3.f;
        if (monster.essenceDecoyTarget) monster.scentId = 0;
    }
    else if (monster.decision <= 0 && sightBudget > 0)
    {
        const float interval = distance < 6.f ? .10f : .25f + (monster.spawn.id % 5) * .025f;
        monster.decision = interval;

        // Ground-plane vision cones: inexpensive direction/range checks precede
        // the single wall ray. A full camera frustum is unnecessary for ground actors.
        const auto profile = VisionProfiles[static_cast<int>(monster.spawn.monster)];
        const float facingDot = distance > .01f ? (-std::sin(monster.heading) * (m_player.x - monster.position.x) +
                                                   std::cos(monster.heading) * (m_player.z - monster.position.z)) /
                                                      distance
                                                : 1.f;
        const float centrality = (std::clamp)((facingDot - profile.outerCos) / (1.f - profile.outerCos), 0.f, 1.f);
        const float darkness = m_caveLayout.Darkness(m_player.x, m_player.z);
        const float range = (profile.peripheral + (profile.forward - profile.peripheral) * centrality) *
                            (1.f - darkness * .55f) * (monster.memory > 0 ? 1.15f : 1.f);
        const bool proximity = distance < 2.5f;
        const bool frontClose = facingDot > .65f && distance < 6.f && darkness < .95f;
        const bool archerStealth = ArcherStealthActive();
        const bool inView = CaveInVision(monster, m_player, true);
        const bool audible = !hiddenFromMonster && monster.spawn.monster == Kind::Goblin && distance < m_caveNoiseRadius;
        const bool knownNearby = !hiddenFromMonster && monster.memory > 0 && distance < profile.forward * 1.15f;
        bool visible = false;
        if (!m_observing && (inView || audible || knownNearby))
        {
            --sightBudget;
            visible = CaveCombatSight(monster.position, m_player);
        }
        const bool camouflagedWhileStill = EssenceStealthActive();
        if (!inView && !audible && (archerStealth || camouflagedWhileStill) &&
            m_essenceTime >= m_essenceStealthNoticeAt && (visible || !knownNearby) &&
            (archerStealth ? CaveInVision(monster, m_player, true, true) : CaveInVision(monster, m_player)))
        {
            // Keep feedback queries out of the AI's sight budget and bound extra wall rays.
            const bool wouldSee = visible || m_caveLayout.ClearSight(point(monster.position), point(m_player));
            m_essenceStealthNoticeAt = m_essenceTime + (wouldSee ? Essence::StealthFeedbackInterval : .2f);
            if (wouldSee)
                m_systemMessages.Push(archerStealth ?
                    L"[정수·액티브] 도둑걸음 · 몬스터의 시각 탐지를 피했습니다." :
                    L"[정수·패시브] 위장 · 몬스터의 시각 탐지 범위에서 벗어났습니다.", SystemMessageKind::Status);
        }
        if (visible && inView)
        {
            const float strength = .35f + centrality * 1.4f + (std::max)(0.f, 1.f - distance / (std::max)(1.f, range));
            monster.awareness = (std::min)(1.f, monster.awareness + interval * strength);
            if (archerStealth || proximity || frontClose)
                monster.awareness = 1.f;
        }
        else
            monster.awareness = (std::max)(0.f, monster.awareness - interval * 1.5f);
        const bool noticed = visible && inView && monster.awareness >= (monster.memory > 0 ? .15f : .55f);
        const bool vibrations = !hiddenFromMonster && !m_observing && m_moving && distance <= 6.f &&
            monster.visual == LabyrinthMonster::wall_mole && m_caveLayout.ClearWalk(point(monster.position),point(m_player));
        if ((visible && (inView || audible)) || vibrations)
            MarkGuildPartyThreat(monster);
        if (noticed || (audible && visible))
        {
            monster.lastDanger = m_caveAiTime;
            monster.dangerPosition = m_player;
            monster.dangerNpc = 0;
        }
        if (noticed && monster.visual == LabyrinthMonster::kobold && monster.state != State::Flee &&
            monster.nextMonsterAbility <= m_essenceTime && monster.essenceSilencedUntil <= m_essenceTime &&
            monster.hp > monster.stats.MaxHp()/2)
        {
            const auto groupEnd = m_caveMonsters.begin()+monster.groupEnd;
            const auto wounded = std::find_if(m_caveMonsters.begin()+monster.groupBegin,groupEnd,[&](const auto &ally) {
                return ally.hp > 0 && ally.hp <= ally.stats.MaxHp()/3 && ally.state != State::Flee && ally.state != State::Rally &&
                    m_caveAiTime>=ally.retreatReady &&
                    (ally.visual == LabyrinthMonster::kobold || ally.visual == LabyrinthMonster::kobold_shieldbearer) &&
                    std::hypot(ally.position.x-monster.position.x,ally.position.z-monster.position.z) <= 8.f &&
                    CaveCombatSight(monster.position,ally.position);
            });
            if (wounded != groupEnd)
            {
                wounded->lastDanger = m_caveAiTime;
                wounded->dangerPosition = m_player;
                wounded->dangerNpc = 0;
                StartCaveRetreat(*wounded);
                monster.nextMonsterAbility = m_essenceTime + 18.f;
                m_systemMessages.Push(L"[코볼트] 교대 신호 · 부상당한 동료를 물립니다.");
            }
        }
        if (monster.sleepRaider && !hiddenFromMonster && m_inventory.Stamina().Sleeping())
        {
            monster.target = m_player;
            monster.memory = 30.f;
            monster.state = State::Chase;
        }
        else if (gnomeAmbush)
        {
            if (noticed)
            {
                monster.memory = 6.f;
                monster.target = m_player;
                monster.state = monster.state == State::Chase || distance <= 3.f ? State::Chase : State::Hidden;
            }
            else if (monster.memory <= 0)
            {
                monster.state = homeDistance > .8f ? State::Return : State::Roam;
                monster.target = {monster.spawn.position.x, .04f, monster.spawn.position.z};
            }
            if (monster.state == State::Hidden)
            {
                monster.moving = false;
                monster.route.clear();
            }
        }
        else if (monster.spawn.monster == Kind::Goblin)
        {
            const bool sight = noticed;
            const bool heard = audible && visible;
            const float playerFacingDot = distance > .01f ? (std::sin(m_facing) * (monster.position.x - m_player.x) +
                                                             std::cos(m_facing) * (monster.position.z - m_player.z)) /
                                                                distance
                                                          : 1.f;
            const bool watched =
                !hiddenFromMonster &&
                !m_inventory.Stamina().Sleeping() && visible && playerFacingDot > .4f &&
                m_caveLayout.Darkness(monster.position.x, monster.position.z) < .9f;
            if (sight || heard || (watched && monster.memory > 0))
            {
                monster.target = m_player;
                monster.memory = 8.f;
            }
            if (sight && monster.visual == LabyrinthMonster::goblin_archer)
            {
                monster.state = State::Chase;
                if (distance > CaveAttackProfile(monster).range && monster.nextMonsterAbility <= m_essenceTime &&
                    monster.essenceSilencedUntil <= m_essenceTime)
                {
                    monster.essenceHiddenUntil = m_essenceTime + 12.f;
                    monster.nextMonsterAbility = m_essenceTime + 30.f;
                }
            }
            else if (monster.memory > 0)
                monster.state = (m_inventory.Stamina().Sleeping() || monster.state == State::Chase ||
                                 monster.allies > (std::max)(1,monster.explorers) ||
                                 (visible && (distance < 2.5f || archerStealth)))
                                    ? State::Chase
                                    : (watched ? State::Alert : State::Stalk);
        }
        else if (monster.spawn.monster == Kind::Ghoul || monster.spawn.monster == Kind::Gnome)
        {
            if (noticed)
            {
                monster.target = m_player;
                monster.memory = 3.f;
                monster.state = State::Chase;
            }
        }
        else if (noticed || vibrations)
        {
            monster.target = m_player;
            monster.memory = 7.f;
            monster.state = State::Chase;
        }
        else
        {
            if (monster.state == State::Chase)
                monster.state = State::Scent;
            // Acquire a nearby scent, then advance through newer reachable samples.
            // Neither acquisition nor following uses the player's hidden live position.
            const CaveScent *chosen = nullptr;
            float best = 1.e30f;
            for (const auto &scent : m_caveScents)
            {
                if (hiddenFromMonster || scent.id < monster.scentId)
                    continue;
                const float d =
                    std::hypot(scent.position.x - monster.position.x, scent.position.z - monster.position.z);
                const float scentRange = monster.visual == LabyrinthMonster::giant_blade_wolf &&
                    m_inventory.Ailments().Active(PlayerAilments::Kind::Bleeding) ? 24.f : 16.f;
                if (d > scentRange || (scent.id == monster.scentId && d < 2.f) ||
                    !m_caveLayout.ClearWalk(point(monster.position), point(scent.position)))
                    continue;
                const float score = monster.state == State::Scent ? static_cast<float>(scent.id - monster.scentId) : d;
                if (score < best)
                {
                    best = score;
                    chosen = &scent;
                }
            }
            if (chosen)
            {
                monster.target = chosen->position;
                monster.scentId = chosen->id;
                monster.memory = 7.f;
                monster.state = State::Scent;
            }
        }
        if (monster.state != State::Flee && !gnomeAmbush &&
            ((monster.memory <= 0 && monster.state != State::Roam) ||
             (homeDistance > 45.f && !noticed && monster.memory < 1.f)))
        {
            monster.state = State::Return;
            monster.target = {monster.spawn.position.x, .04f, monster.spawn.position.z};
        }
    }
    monster.routeTimer -= dt;
    if (monster.state != previous)
    {
        monster.route.clear();
        monster.waypoint = 0;
        monster.routeTimer = 0;
        monster.moving = false;
    }
    if (monster.state == State::Alert)
    {
        monster.moving = false;
        monster.heading = std::atan2(monster.position.x - monster.target.x, monster.target.z - monster.position.z);
        return;
    }
    if (monster.state == State::Rally)
    {
        monster.moving = false;
        monster.heading = std::atan2(monster.position.x-monster.dangerPosition.x,monster.dangerPosition.z-monster.position.z);
        return;
    }
    if (monster.state == State::Roam || monster.state == State::Hidden || monster.state == State::Ambush)
        return;
    if (monster.state == State::Flee)
        SelectCaveEscape(monster, routeBudget);

    const float targetDistance =
        std::hypot(monster.target.x - monster.position.x, monster.target.z - monster.position.z);
    float stop = 2.f;
    if (monster.state == State::Stalk)
        stop = 7.f;
    else if (monster.state == State::Chase)
        stop = MonsterAttack::ApproachStop(CaveAttackProfile(monster));
    else if (monster.state == State::Return || monster.state == State::Flee)
        stop = .8f;

    monster.moving = false;
    if (targetDistance <= stop)
    {
        if (monster.state == State::Return)
        {
            monster.state = State::Roam;
            monster.timer = .8f;
        }
        return;
    }
    CrystalCaveLayout::Point next{};
    const auto displaced = [](V a, V b) {
        const float x = a.x - b.x, z = a.z - b.z;
        return x * x + z * z > 1.f;
    };
    if (m_caveAiTime >= monster.nextDirectCheck || displaced(monster.position, monster.directFrom) ||
        displaced(monster.target, monster.directTo))
    {
        monster.directClear = m_caveLayout.ClearWalk(point(monster.position), point(monster.target));
        monster.directFrom = monster.position;
        monster.directTo = monster.target;
        monster.nextDirectCheck = m_caveAiTime + .25f + (monster.spawn.id % 5) * .01f;
    }
    if (monster.directClear)
    {
        next = point(monster.target);
        monster.route.clear();
    }
    else
    {
        if ((monster.route.empty() || monster.routeTimer <= 0) && routeBudget > 0 && monster.routeTimer <= 0 &&
            monster.state != State::Flee)
        {
            --routeBudget;
            monster.route = m_caveLayout.FindRoute(point(monster.position), point(monster.target));
            monster.waypoint = 0;
            monster.routeTimer = 1.f + (monster.spawn.id % 5) * .13f;
        }
        while (monster.waypoint < monster.route.size() &&
               std::hypot(monster.route[monster.waypoint].x - monster.position.x,
                          monster.route[monster.waypoint].z - monster.position.z) < .25f)
            ++monster.waypoint;
        if (monster.waypoint >= monster.route.size())
        {
            if (monster.state == State::Flee)
            {
                monster.route.clear();
                monster.nextEscape = 0;
            }
            return;
        }
        next = monster.route[monster.waypoint];
    }
    const float dx = next.x - monster.position.x, dz = next.z - monster.position.z;
    const float length = std::hypot(dx, dz);
    if (length < .001f)
        return;
    float speed = monster.state == State::Stalk ? .65f : 1.2f;
    if (monster.state == State::Chase)
        speed = monster.spawn.monster == Kind::BladeWolf ? 3.5f : 2.6f;
    if (monster.state == State::Scent)
        speed = targetDistance < 6.f ? 3.5f : 2.1f;
    if (monster.state == State::Flee)
        speed = monster.spawn.monster == Kind::BladeWolf ? 4.2f : 3.2f;
    float remaining=speed*dt*MovementSpeedScale*m_caveMovementScale*(monster.essencePoison > 0 ? Essence::PoisonScale : 1.f);
    for (int sample=0;sample<128 && remaining>.0001f;++sample)
    {
        if (!monster.directClear)
        {
            while (monster.waypoint<monster.route.size() && std::hypot(monster.route[monster.waypoint].x-monster.position.x,
                monster.route[monster.waypoint].z-monster.position.z)<.05f) ++monster.waypoint;
            if (monster.waypoint>=monster.route.size()) break;
            next=monster.route[monster.waypoint];
        }
        const float x=next.x-monster.position.x,z=next.z-monster.position.z,length=std::hypot(x,z);
        const float left=std::hypot(monster.target.x-monster.position.x,monster.target.z-monster.position.z)-stop;
        const float travel=(std::min)({length,remaining,(std::max)(0.f,left),.5f});
        if (length<.001f || travel<=0) break;
        const CrystalCaveLayout::Point candidate{monster.position.x+x/length*travel,monster.position.z+z/length*travel};
        if (!m_caveLayout.ClearWalk(point(monster.position),candidate))
        { monster.route.clear(); monster.routeTimer=.5f; monster.nextDirectCheck=0; break; }
        monster.position.x=candidate.x; monster.position.z=candidate.z;
        monster.heading=std::atan2(-x,z); monster.stride+=travel*5.f;
        monster.moving=true; remaining-=travel;
    }
}

bool PrototypeWorld::CavePlayerAttackHits(const CaveMonster &monster, V &contact, float bodyRadius, float bodyHeight,
                                           bool *outerThird) const
{
    if (outerThird) *outerThird = false;
    if (!m_playerAttackPathReady || m_playerAttackTo <= m_playerAttackFrom || monster.hp <= 0 ||
        monster.lastPlayerAttack == m_playerAttackId)
        return false;

    const auto &p = monster.position;
    const int type = static_cast<int>(monster.spawn.monster);
    const float radii[] = {.32f, .34f, .40f, .62f};
    const float heights[] = {CharacterDimensions::GoblinHeight, CharacterDimensions::GnomeHeight + .05f,
                            CharacterDimensions::GhoulHeight, CharacterDimensions::BladeWolfBodyTop};
    const float height=bodyHeight>0 ? bodyHeight : heights[type];
    const float radius=bodyRadius>0 ? bodyRadius : radii[type];
    const bool closeFront = PlayerAttack::InCloseRange(p.x - m_player.x, p.z - m_player.z, m_facing);
    if (closeFront)
    {
        if (!m_caveLayout.ClearSight({m_player.x, m_player.z}, {p.x, p.z}))
            return false;
        const float dx = p.x - m_player.x, dz = p.z - m_player.z, distance = std::hypot(dx, dz);
        const float nx = distance > .001f ? dx / distance : std::sin(m_facing);
        const float nz = distance > .001f ? dz / distance : std::cos(m_facing);
        contact = {p.x - nx * radius, p.y + height * .6f, p.z - nz * radius};
        if (outerThird) *outerThird = distance >= PlayerAttack::CloseRange * (2.f / 3.f);
        return true; // Close-front assist has no blade contact: use the body's facing surface.
    }

    const float tolerance = PlayerAttack::EdgeRadius * m_playerAttackEquipmentTransform.scale;
    const float reach = radius + tolerance;
    const float cap = (std::min)(radius, height * .5f);
    const PlayerAttack::Vec low{p.x, p.y + cap, p.z}, high{p.x, p.y + height - cap, p.z};
    if (p.x + reach < m_playerAttackMinimum.x || p.x - reach > m_playerAttackMaximum.x ||
        p.z + reach < m_playerAttackMinimum.z || p.z - reach > m_playerAttackMaximum.z ||
        high.y + reach < m_playerAttackMinimum.y || low.y - reach > m_playerAttackMaximum.y)
        return false; // Cheap AABB rejection before geometry and wall tests.
    if (!m_caveLayout.ClearSight({m_player.x, m_player.z}, {p.x, p.z}))
        return false;

    for (size_t i = 0; i < PlayerAttack::SweepSteps; ++i)
    {
        PlayerAttack::Blade a{}, b{};
        PlayerAttack::Vec point{};
        if (PlayerAttack::Strip(m_playerAttackPath, i, m_playerAttackFrom, m_playerAttackTo, a, b) &&
            PlayerAttack::HitsCapsule(a, b, low, high, reach, &point))
        {
            contact = {point.x, point.y, point.z};
            if (outerThird)
            {
                const auto blade = PlayerAttack::Interpolate(a, b, .5f);
                const auto edge = blade.back() - blade.front();
                *outerThird = PlayerAttack::Dot(point - blade.front(), edge) >=
                    PlayerAttack::Dot(edge, edge) * (2.f / 3.f);
            }
            return true;
        }
    }
    return false;
}

void PrototypeWorld::StartCaveHitFeedback(CaveMonster &monster, V contact, bool playerHit)
{
    const auto *companion=playerHit ? nullptr : FindCaveExplorer(monster.companionTarget);
    const V source=companion ? companion->position : m_player;
    const float dx = monster.position.x - source.x, dz = monster.position.z - source.z;
    const float distance = std::hypot(dx, dz);
    monster.hitTime = HitFeedback::RecoilDuration;
    monster.hitDirection = {distance > .001f ? dx / distance : std::sin(m_facing), 0,
                            distance > .001f ? dz / distance : std::cos(m_facing)};
    if (monster.hp <= 0 || m_caveAiTime >= monster.nextPhysicalStagger)
    {
        monster.nextPhysicalStagger = m_caveAiTime + (monster.spawn.grade == 8 ? 1.2f : .8f);
        monster.knockbackScale = 1.f;
        monster.hitStopTime = HitFeedback::HitStopDuration;
        monster.feedbackDt = 0;
        monster.knockbackTime = HitFeedback::KnockbackDuration;
        monster.knockbackThisFrame = true;
        monster.moving = false;
        monster.route.clear();
        monster.waypoint = 0;
        monster.routeTimer = monster.nextDirectCheck = 0;
    }

    if (playerHit && !m_playerAttackHitStopApplied && m_playerAttackTime > 0)
    {
        m_playerAttackHitStop = HitFeedback::HitStopDuration;
        m_playerAttackHitStopApplied = true;
    }

    auto &effect = m_caveHitEffects[m_caveHitCursor];
    m_caveHitCursor = (m_caveHitCursor + 1) % m_caveHitEffects.size();
    effect = {contact, monster.hitDirection, HitFeedback::EffectDuration,
              monster.spawn.id ^ static_cast<uint32_t>(m_playerAttackId)};
}

void PrototypeWorld::StartCaveDeathDust(CaveMonster &monster)
{
    monster.deathDustSlot = m_caveDeathDustCursor;
    if (++m_caveDeathDustToken == 0)
        ++m_caveDeathDustToken;
    monster.deathDustToken = m_caveDeathDustToken;
    auto &effect = m_caveDeathDust[m_caveDeathDustCursor];
    m_caveDeathDustCursor = (m_caveDeathDustCursor + 1) % m_caveDeathDust.size();
    effect = {};
    effect.position = monster.position;
    effect.direction = monster.hitDirection;
    effect.remaining = HitFeedback::DeathDustDuration;
    effect.seed = monster.spawn.id ^ static_cast<uint32_t>(m_playerAttackId);
    effect.token = monster.deathDustToken;
}

void PrototypeWorld::CaptureCaveDeathDust(const CaveMonster &monster, size_t begin, size_t end)
{
    if (monster.hp > 0 || !monster.deathDustToken)
        return;
    auto &effect = m_caveDeathDust[monster.deathDustSlot];
    if (effect.token != monster.deathDustToken || effect.remaining <= 0 || effect.captured)
        return; // A wrapped pool slot must never capture a different corpse's mesh.

    const auto area = [&](size_t i) {
        const auto &v = m_faces[i].vertices;
        const V a{v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z};
        const V b{v[2].x - v[0].x, v[2].y - v[0].y, v[2].z - v[0].z};
        const V cross{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
        return std::sqrt(cross.x * cross.x + cross.y * cross.y + cross.z * cross.z) * .5f;
    };
    const auto random = [&](size_t particle, uint32_t salt) {
        return (Hash(static_cast<int>(effect.seed ^ (static_cast<uint32_t>(particle) * 7919u) ^ salt)) & 65535u) /
               65535.f;
    };
    float total = 0;
    for (size_t i = begin; i < end; ++i)
        total += area(i);
    effect.origins.fill(effect.position);
    size_t particle = 0;
    float cumulative = 0;
    // Stratified, area-weighted points on the currently rendered surface.
    // Two linear face passes; no per-particle Actor, mesh copy or heap allocation.
    for (size_t i = begin; i < end && particle < effect.origins.size(); ++i)
    {
        const float size = area(i);
        if (size <= 1e-9f)
            continue;
        cumulative += size;
        while (particle < effect.origins.size())
        {
            const float target = (static_cast<float>(particle) + random(particle, 17u)) * total /
                                 static_cast<float>(effect.origins.size());
            if (target > cumulative)
                break;
            const float u = std::sqrt(random(particle, 31u)), v = random(particle, 47u);
            const float a = 1.f - u, b = u * (1.f - v), c = u * v;
            const auto &vertices = m_faces[i].vertices;
            effect.origins[particle] = {vertices[0].x * a + vertices[1].x * b + vertices[2].x * c,
                                       vertices[0].y * a + vertices[1].y * b + vertices[2].y * c,
                                       vertices[0].z * a + vertices[1].z * b + vertices[2].z * c};
            ++particle;
        }
    }
    effect.captured = true;
}

void PrototypeWorld::UpdateCaveKnockback(CaveMonster &monster, float dt)
{
    if (monster.knockbackTime <= 0 || dt <= 0)
        return;

    const float previous = monster.knockbackTime;
    monster.knockbackTime = HitFeedback::Advance(previous, dt);
    const float distance = monster.knockbackScale * HitFeedback::KnockbackDistance[static_cast<int>(monster.spawn.monster)] *
                           (HitFeedback::KnockbackProgress(monster.knockbackTime) -
                            HitFeedback::KnockbackProgress(previous));
    const int steps = (std::max)(1, static_cast<int>(std::ceil(distance / HitFeedback::KnockbackStep)));
    const float travel = distance / steps;
    const auto from = [&]() -> CrystalCaveLayout::Point { return {monster.position.x, monster.position.z}; };
    const auto destination = [&](float amount) -> CrystalCaveLayout::Point {
        return {monster.position.x + monster.hitDirection.x * amount,
                monster.position.z + monster.hitDirection.z * amount};
    };

    // Never jump straight to the final destination or slide/bounce around a wall.
    // Each <=5cm substep uses the existing body-clearance traversal test.
    for (int i = 0; i < steps; ++i)
    {
        float allowed = travel;
        const bool blocked = !m_caveLayout.ClearWalk(from(), destination(travel), HitFeedback::MonsterWalkRadius);
        if (blocked)
        {
            float low = 0, high = travel;
            for (int search = 0; search < 8; ++search)
            {
                const float mid = (low + high) * .5f;
                if (m_caveLayout.ClearWalk(from(), destination(mid), HitFeedback::MonsterWalkRadius))
                    low = mid;
                else
                    high = mid;
            }
            allowed = low;
        }
        const auto next = destination(allowed);
        monster.position.x = next.x;
        monster.position.z = next.z;
        if (blocked)
        {
            monster.knockbackTime = 0; // Discard blocked distance; no stored impulse at the wall.
            break;
        }
    }
    monster.nextAttackRangeRefresh = monster.nextVisionRefresh = monster.nextDirectCheck = 0;
}

void PrototypeWorld::UpdateCaveHitFeedback(float dt)
{
    // Age BEFORE accepting new hits so even a long frame shows a fresh response.
    // Full dt minus local hitstop, not the AI's capped step. The map pauses combat.
    for (auto &monster : m_caveMonsters)
    {
        monster.feedbackDt = HitFeedback::ConsumePause(monster.hitStopTime, dt);
        monster.knockbackThisFrame = monster.knockbackTime > 0;
        if (monster.hitTime > 0)
            monster.hitTime = HitFeedback::Advance(monster.hitTime, monster.feedbackDt);
        UpdateCaveKnockback(monster, monster.feedbackDt);
    }
    for (auto &effect : m_caveHitEffects)
        effect.remaining = HitFeedback::Advance(effect.remaining, dt);
    for (auto &effect : m_caveDeathDust)
        effect.remaining = HitFeedback::Advance(effect.remaining, dt);
}

void PrototypeWorld::ClearCaveHitFeedback()
{
    ClearPlayerHitResponse();
    m_caveHitEffects = {};
    m_caveHitCursor = 0;
    m_caveDeathDust = {};
    m_caveDeathDustCursor = 0;
    m_caveDeathDustToken = 0;
    m_playerAttackHitStop = 0;
    m_playerAttackHitStopApplied = false;
    for (auto &monster : m_caveMonsters)
    {
        monster.hitTime = 0;
        monster.hitStopTime = monster.feedbackDt = monster.knockbackTime = 0;
        monster.knockbackThisFrame = false;
        monster.deathDustToken = 0;
        monster.nextAttackRangeRefresh = 0;
        monster.displayedAttackPhase = -1;
    }
}

void PrototypeWorld::DropCaveMagicStone(CaveMonster &monster, CaveExplorer *collector)
{
    if (monster.hp!=0 || monster.lootDropped) return;
    if (monster.spawn.grade != 9 && monster.spawn.grade != 8)
        return;
    const uint32_t seed = m_caveLayout.Settings().seed ^ monster.spawn.id;
    const StoneAmount base = monster.spawn.grade == 8 ? 98 : 18;
    const MagicStoneItem item{monster.spawn.grade,base + static_cast<StoneAmount>(Hash(static_cast<int>(seed)) % 5u)};
    // Guild party kills use the shared ground pickup path. Solo night contracts keep separate loot.
    if (collector && !collector->guildPartySlot && collector->hp > 0 &&
        collector->pack.magicStones.size() < ExplorerStoneCapacity)
    {
        collector->pack.magicStones.push_back(item);
        monster.lootDropped = true;
        return;
    }
    size_t free=m_caveLoot.size(), merge=m_caveLoot.size();
    float nearest=1.e30f;
    for (size_t i=0;i<m_caveLoot.size();++i)
    {
        const auto &loot=m_caveLoot[i];
        if ((!loot.dropped || loot.collected) && free==m_caveLoot.size()) free=i;
        if (loot.dropped && !loot.collected && loot.item.grade==item.grade && loot.item.assessedValue==item.assessedValue)
        {
            const float distance=std::hypot(loot.position.x-monster.position.x,loot.position.z-monster.position.z);
            if (distance<nearest) { nearest=distance; merge=i; }
        }
    }
    if (free==m_caveLoot.size() && merge==m_caveLoot.size() && m_caveLoot.size()>=CavePopulation::LootLimit)
    {
        std::array<size_t,10> first;
        first.fill(m_caveLoot.size());
        for (size_t i=0;i<m_caveLoot.size();++i)
        {
            auto &pile=m_caveLoot[i];
            if (pile.item.grade != 8 && pile.item.grade != 9) continue;
            const bool highGrade = pile.item.grade == 8;
            const StoneAmount category = pile.item.assessedValue - (highGrade ? 98 : 18);
            if (category < 0 || category >= 5) continue;
            auto &same = first[static_cast<size_t>(category) + (highGrade ? 5 : 0)];
            if (same<m_caveLoot.size())
            { m_caveLoot[same].count+=pile.count; pile.collected=true; free=i; break; }
            same=i;
        }
    }
    // Ordinary deaths keep their actual location. At the finite pile limit, add
    // to the nearest identical-value pile rather than deleting an existing reward.
    if (merge<m_caveLoot.size() && (nearest<1.5f || (free==m_caveLoot.size() && m_caveLoot.size()>=CavePopulation::LootLimit)))
        ++m_caveLoot[merge].count;
    else
    {
        CaveLoot loot;
        loot.position=monster.position; loot.item=item; loot.delay=LootRevealDelay; loot.dropped=true;
        if (free<m_caveLoot.size()) m_caveLoot[free]=loot;
        else m_caveLoot.push_back(loot);
    }
    monster.lootDropped=true;
}

void PrototypeWorld::UpdateCaveLoot(float dt)
{
    for (auto &loot : m_caveLoot)
        if (loot.dropped && !loot.collected)
            loot.delay = (std::max)(0.f, loot.delay - (std::max)(0.f, dt));
}

size_t PrototypeWorld::NearestCaveLoot() const
{
    size_t nearest = m_caveLoot.size();
    if (!m_crystalCave || m_observing || m_caveMapOpen || m_inventoryOpen ||
        m_cavePlayerHp <= 0 || m_playerAttackTime > 0 || !ActorActive(m_playerActor))
        return nearest;

    float best = LootPickupRadius * LootPickupRadius;
    for (size_t i = 0; i < m_caveLoot.size(); ++i)
    {
        const auto &loot = m_caveLoot[i];
        if (!loot.dropped || loot.collected || loot.delay > 0)
            continue;

        const float dx = loot.position.x - m_player.x, dz = loot.position.z - m_player.z;
        const float distance = dx * dx + dz * dz;
        if (distance > best || std::abs(loot.position.y - m_player.y) > 1.f)
            continue;

        if (!m_caveLayout.ClearSight({m_player.x, m_player.z}, {loot.position.x, loot.position.z}))
            continue; // Never collect through a wall, even if the planar distance is short.

        best = distance;
        nearest = i;
    }
    return nearest;
}

void PrototypeWorld::CollectCaveLoot()
{
    const size_t index = NearestCaveLoot(); // Revalidate on the key press, not from a HUD cache.
    if (index >= m_caveLoot.size())
        return;

    auto &loot = m_caveLoot[index];
    const auto limit = CarryLoad::Check(CarryLoad::Current(m_inventory, m_playerStats),
        CarryLoad::Capacity(m_inventory, m_playerStats), CarryLoad::MagicStone);
    if (limit != CarryLoad::Limit::None)
    {
        m_systemMessages.Push(CarryLoad::Message(limit), SystemMessageKind::Status);
        return;
    }
    if (!m_inventory.AddMagicStone(loot.item))
        return; // Failed deposits leave the ground item intact.

    ++m_caveStonesCollected;
    if (--loot.count==0) loot.collected = true;
    m_systemMessages.Push(L"[획득] " + std::to_wstring(loot.item.grade) + L"등급 마석 1개를 주웠습니다.",
                          SystemMessageKind::Gain);
}

float PrototypeWorld::TorchIllumination(float x, float z) const
{
    if (!m_crystalCave || m_observing || m_cavePlayerHp <= 0 || !ActorActive(m_playerActor) || !m_inventory.TorchLit())
        return 0;
    const float dx = x - m_player.x, dz = z - m_player.z;
    const float falloff = (std::max)(0.f, 1.f - (dx * dx + dz * dz) /
        (TownGoods::TorchRadius * TownGoods::TorchRadius));
    return .46f * falloff * falloff;
}

void PrototypeWorld::CreateCaveTraps()
{
    m_caveTraps.clear();
    m_caveTrapGrid.clear();
    if (m_caveLayout.Settings().secondFloor) return;
    for (size_t owner = 0; owner < m_caveMonsters.size(); ++owner)
    {
        auto &monster = m_caveMonsters[owner];
        if (owner == monster.groupBegin && monster.spawn.monster == CrystalCaveLayout::Monster::Goblin)
            monster.sleepTrap = AddCaveTrap(owner);
    }
}

size_t PrototypeWorld::AddCaveTrap(size_t owner, size_t reuse)
{
    const auto &monster = m_caveMonsters[owner];
    constexpr float spacing = 10.f;
    const auto hasRoom = [&](V candidate) {
        const int x0 = static_cast<int>(std::floor((candidate.x - spacing) / TrapCellSize));
        const int x1 = static_cast<int>(std::floor((candidate.x + spacing) / TrapCellSize));
        const int z0 = static_cast<int>(std::floor((candidate.z - spacing) / TrapCellSize));
        const int z1 = static_cast<int>(std::floor((candidate.z + spacing) / TrapCellSize));
        for (int z = z0; z <= z1; ++z)
            for (int x = x0; x <= x1; ++x)
            {
                const auto cell = m_caveTrapGrid.find(TrapCell(x, z));
                if (cell == m_caveTrapGrid.end()) continue;
                for (const size_t index : cell->second)
                {
                    if (index == reuse) continue;
                    const V other = m_caveTraps[index].position;
                    const float dx = candidate.x - other.x, dz = candidate.z - other.z;
                    if (dx * dx + dz * dz < spacing * spacing) return false;
                }
            }
        return true;
    };
    for (int trial = 0; trial < 24; ++trial)
    {
        const float angle = (monster.spawn.id % 65521u) * 2.399963f + (trial % 8) * .785398f;
        const float radius = 4.f + (trial / 8) * 2.f;
        const V position{monster.position.x + std::cos(angle) * radius, .04f,
                          monster.position.z + std::sin(angle) * radius};
        if (hasRoom(position) && m_caveLayout.Walkable(position.x, position.z, .55f) &&
            m_caveLayout.ClearWalk({monster.position.x, monster.position.z}, {position.x, position.z}, .55f))
            return RegisterCaveTrap({owner,position},reuse);
    }
    return reuse; // Leave a spent trap alone if the current site has no clear placement.
}

size_t PrototypeWorld::RegisterCaveTrap(CaveTrap trap, size_t reuse)
{
    const V position = trap.position;
    const size_t index = reuse < m_caveTraps.size() ? reuse : m_caveTraps.size();
    if (index < m_caveTraps.size())
    {
        const V old = m_caveTraps[index].position;
        const uint64_t key = TrapCell(static_cast<int>(std::floor(old.x/TrapCellSize)),
                                      static_cast<int>(std::floor(old.z/TrapCellSize)));
        const auto cell = m_caveTrapGrid.find(key);
        if (cell != m_caveTrapGrid.end())
        {
            auto &indices = cell->second;
            indices.erase(std::remove(indices.begin(), indices.end(), index), indices.end());
            if (indices.empty()) m_caveTrapGrid.erase(cell);
        }
        m_caveTraps[index] = trap;
    }
    else
        m_caveTraps.push_back(trap);
    const int x = static_cast<int>(std::floor(position.x/TrapCellSize));
    const int z = static_cast<int>(std::floor(position.z/TrapCellSize));
    m_caveTrapGrid[TrapCell(x, z)].push_back(index);
    return index;
}

void PrototypeWorld::UpdateCaveTraps(V from, V to)
{
    // Foot contact ignores facing, shields and shield-created hit immunity. No equipment wear.
    constexpr float radius = .65f;
    const int x0 = static_cast<int>(std::floor(((std::min)(from.x, to.x) - radius) / TrapCellSize));
    const int x1 = static_cast<int>(std::floor(((std::max)(from.x, to.x) + radius) / TrapCellSize));
    const int z0 = static_cast<int>(std::floor(((std::min)(from.z, to.z) - radius) / TrapCellSize));
    const int z1 = static_cast<int>(std::floor(((std::max)(from.z, to.z) + radius) / TrapCellSize));
    const float dx = to.x - from.x, dz = to.z - from.z, length2 = dx * dx + dz * dz;
    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x)
        {
            const auto cell = m_caveTrapGrid.find(TrapCell(x, z));
            if (cell == m_caveTrapGrid.end()) continue;
            for (const size_t index : cell->second)
            {
                auto &trap = m_caveTraps[index];
                if (trap.triggered || m_cavePlayerHp <= 0) continue;
                const float t = length2 > .000001f ? (std::clamp)(
                    ((trap.position.x - from.x) * dx + (trap.position.z - from.z) * dz) / length2, 0.f, 1.f) : 0.f;
                const float px = from.x + dx * t - trap.position.x, pz = from.z + dz * t - trap.position.z;
                if (px * px + pz * pz > radius * radius || !m_caveLayout.ClearSight(
                    {from.x + dx * t, from.z + dz * t}, {trap.position.x, trap.position.z})) continue;
                trap.triggered = true;
                if (trap.fieldCell) m_fieldTriggeredTraps.insert(*trap.fieldCell);
                if (m_debugInvulnerable) continue;
                CaveMonster forestTrap;
                forestTrap.spawn.monster = CrystalCaveLayout::Monster::Goblin;
                forestTrap.stats = MonsterStatus::ForFloor(forestTrap.spawn.monster,true,9);
                forestTrap.position = trap.position;
                const auto &owner = trap.owner < m_caveMonsters.size() ? m_caveMonsters[trap.owner] : forestTrap;
                const int damage = (std::min)(m_cavePlayerHp, CombatStats::PhysicalDamage(owner.stats, m_playerStats.Combat()));
                const int received = EssenceIncomingDamage(damage);
                m_cavePlayerHp -= received;
                StartPlayerHitResponse(owner, received);
                m_playerKnockbackTime = 0;
                ApplyPlayerAilments(owner);
                m_systemMessages.Push(L"[고블린 덫] " + std::to_wstring(received) + L" 피해 · 발밑 덫이 작동했습니다.", SystemMessageKind::Loss);
            }
        }
}

void PrototypeWorld::ScoutNearbyTraps(const CaveExplorer &npc)
{
    constexpr float reach=9.f;
    const int x0=static_cast<int>(std::floor((npc.position.x-reach)/TrapCellSize));
    const int x1=static_cast<int>(std::floor((npc.position.x+reach)/TrapCellSize));
    const int z0=static_cast<int>(std::floor((npc.position.z-reach)/TrapCellSize));
    const int z1=static_cast<int>(std::floor((npc.position.z+reach)/TrapCellSize));
    unsigned found=0;
    for (int z=z0;z<=z1;++z)
        for (int x=x0;x<=x1;++x)
        {
            const auto cell=m_caveTrapGrid.find(TrapCell(x,z));
            if (cell==m_caveTrapGrid.end()) continue;
            for (const size_t index : cell->second)
            {
                auto &trap=m_caveTraps[index];
                if (trap.triggered || trap.spotted ||
                    std::hypot(trap.position.x-npc.position.x,trap.position.z-npc.position.z)>reach ||
                    !CaveCombatSight(npc.position,trap.position)) continue;
                trap.spotted=true;
                if (trap.fieldCell) m_fieldSpottedTraps.insert(*trap.fieldCell);
                ++found;
            }
        }
    if (found)
        m_systemMessages.Push(L"[탐색] "+npc.profile.name+L" · 근처에서 덫 "+
            std::to_wstring(found)+L"개를 발견했습니다.");
}

void PrototypeWorld::BuildCaveTraps()
{
    const ActorId previousActor = m_currentActor;
    const bool previousCapture = m_capturingPlayer;
    m_capturingPlayer = true; // Transient boxes must not allocate/capture Actor geometry every frame.
    m_currentActor = m_playerActor;
    for (const auto &trap : m_caveTraps)
    {
        const V p = trap.position;
        if (std::abs(p.x - m_cameraX) > 110.f || std::abs(p.z - m_cameraZ) > 110.f) continue;
        const Point screen = Project(p);
        const float margin = Scale();
        if (screen.x < -margin || screen.x > m_renderer.Width() + margin ||
            screen.y < -margin || screen.y > m_renderer.Height() + margin) continue;
        const float brightness = (std::min)(1.f, .08f + m_caveLayout.Illumination(p.x, p.z) + TorchIllumination(p.x, p.z));
        if (!trap.triggered && !trap.spotted && m_caveLayout.Settings().secondFloor &&
            CrystalCaveLayout::SecondFloorRegion({p.x,p.z}) == CrystalCaveLayout::Region::GoblinForest)
            PlaceLabyrinthProp(LabyrinthModels::Prop::forest_trap_leaf_cover, p,
                {.94f,.064f,.73f}, 0, {brightness,brightness,brightness,1});
        using Asset = RemainingModels::Asset;
        if (PlaceRemaining(trap.triggered ? Asset::cave_goblin_trap_triggered : Asset::cave_goblin_trap,
                           p,{1,1,1},0,{brightness,brightness,brightness,1}))
            continue;
        const Color metal{.60f * brightness, .49f * brightness, .35f * brightness, 1};
        const float jaw = trap.triggered ? .22f : .03f;
        Box({p.x, .045f, p.z}, .9f, .75f, .06f, metal);
        for (int side : {-1, 1})
        {
            Box({p.x + side * .34f, .08f, p.z}, .10f, .72f, jaw + .08f, metal);
            for (int tooth = -1; tooth <= 1; ++tooth)
                Box({p.x + side * .24f, jaw + .08f, p.z + tooth * .22f}, .16f, .09f, .09f, metal);
        }
    }
    for (const auto &npc:m_caveExplorers)
        if (npc.hp>0 && npc.essenceTrapTime>0)
        {
            const V p=npc.essenceTrap;
            if (std::abs(p.x-m_cameraX)>110.f || std::abs(p.z-m_cameraZ)>110.f) continue;
            if (!PlaceRemaining(RemainingModels::Asset::cave_goblin_trap,p,{1,1,1},0,{.65f,.85f,.56f,1}))
                Box(p,.9f,.75f,.08f,{.45f,.60f,.28f,1});
        }
    m_currentActor = previousActor;
    m_capturingPlayer = previousCapture;
}

void PrototypeWorld::BuildCaveLoot()
{
    // A shared eight-triangle shape; no drop Actors, physics or per-drop mesh allocations.
    const V vertices[] = {{0, .38f, 0}, {0, 0, 0}, {.18f, .16f, 0},
                          {0, .16f, .18f}, {-.18f, .16f, 0}, {0, .16f, -.18f}};
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const ActorId previousActor = m_currentActor;
    m_currentActor = m_playerActor; // Transient world-space faces, not geometry captured in chunk Actors.

    for (const auto &loot : m_caveLoot)
    {
        if (!loot.dropped || loot.collected || loot.delay > 0)
            continue;
        const Point p = Project(loot.position);
        const float margin = Scale() * .5f * LootVisualScale;
        if (p.x < -margin || p.x > w + margin || p.y < -margin || p.y > h + margin)
            continue;

        const float brightness = (std::clamp)(.3f + m_caveLayout.Illumination(loot.position.x, loot.position.z),
                                              .3f, 1.f);
        if (PlaceRemaining(RemainingModels::Asset::cave_magic_stone,
                           {loot.position.x,loot.position.y + .015f,loot.position.z}, {1,1,1},0,
                           {brightness,brightness,brightness,1}))
            continue;
        const auto at = [&](int index) -> V {
            const auto &v = vertices[index];
            return {loot.position.x + v.x * LootVisualScale,
                    loot.position.y + .015f + v.y * LootVisualScale, loot.position.z + v.z * LootVisualScale};
        };
        for (int side = 0; side < 4; ++side)
        {
            const int a = side + 2, b = (side + 1) % 4 + 2;
            const float facet = brightness * (.8f + side * .05f);
            const Color top = Tint(MagicStoneColor, facet);
            const Color bottom{top.r * .65f, top.g * .65f, top.b * .65f, 1};
            Tri(at(0), at(a), at(b), top, false);
            Tri(at(1), at(b), at(a), bottom, false);
        }
    }
    m_currentActor = previousActor;
}

void PrototypeWorld::DamageCaveMonster(CaveMonster &monster, int damage, V contact)
{
    const int receivedDamage = (std::min)(monster.hp, damage);
    monster.hp -= receivedDamage;
    if (receivedDamage > 0) OnCaveMonsterDamaged(monster);
    StartCaveHitFeedback(monster, contact);
    NoteCaveHit(monster,receivedDamage,m_player,0);
    m_systemMessages.Push(
        std::wstring(CaveMonsterName(monster)) +
        (monster.hp == 0 ? L" 처치." : L"에게 " + std::to_wstring(receivedDamage) + L" 피해."));
    if (monster.state != CaveMonster::State::Flee && monster.state != CaveMonster::State::Rally)
    {
        monster.state = CaveMonster::State::Chase;
        monster.target = m_player;
    }
    monster.memory = 8.f;
    if (monster.hp == 0)
        FinishCaveMonsterDeath(monster, true);
}

void PrototypeWorld::UpdateCaveCombat(float dt)
{
    const auto playerStats = m_playerStats.AttackCombat(m_playerAttackKind);
    m_cavePlayerHp = (std::min)(m_cavePlayerHp, playerStats.MaxHp());
    const auto visible = [&](V a, V b) { return CaveCombatSight(a, b); };
    if (m_playerAttackTo > m_playerAttackFrom && m_cavePlayerHp > 0)
    {
        for (auto &monster : m_caveMonsters)
        {
            V contact{};
            bool outerThird = false;
            if (monster.hp > 0 && monster.afterimageUntil > m_essenceTime)
            {
                CaveMonster decoy;
                decoy.hp = 1;
                decoy.spawn.monster = monster.spawn.monster;
                decoy.position = monster.afterimage;
                decoy.lastPlayerAttack = monster.lastPlayerAttack;
                if (CavePlayerAttackHits(decoy,contact))
                {
                    monster.afterimageUntil = 0;
                    monster.lastPlayerAttack = m_playerAttackId;
                    m_systemMessages.Push(L"[타락한 노움] 타격을 받은 돌가루 허상이 사라졌습니다.");
                    continue;
                }
            }
            if (!CavePlayerAttackHits(monster, contact, 0, 0, HasEssence(Essence::Kind::GoblinSwordsman) ? &outerThird : nullptr))
                continue;
            monster.lastPlayerAttack = m_playerAttackId;
            const int receivedDamage = (std::min)(monster.hp, EssenceMeleeDamage(
                CombatStats::PhysicalDamage(playerStats, monster.stats), outerThird,
                monster.memory <= 0 && monster.attackPhase == 0, monster.spawn.id, monster.generation, 0));
            const bool shieldStrike = m_playerAttackKind == PlayerStatus::EquipmentKind::Shield;
            const int attackSlot = shieldStrike ? PlayerStatus::OffHandSlot : PlayerStatus::MainHandSlot;
            if (m_playerStats.Wear(attackSlot, .25f + receivedDamage * .02f))
                m_systemMessages.Push(shieldStrike ? L"[내구도] 방패 내구도 0 · 방어 기능을 잃었습니다." :
                                      L"[내구도] 무기 내구도 0 · 무기 공격력 보너스를 잃었습니다.", SystemMessageKind::Status);
            const int damage = MitigateCaveMonsterDamage(monster,receivedDamage,m_player,true);
            DamageCaveMonster(monster, damage, contact);
            ApplyEssenceOnHit(monster);
        }
    }
    // Shared swing geometry also hits the actual ancestry-sized NPC capsule once per swing.
    if (m_playerAttackTo>m_playerAttackFrom && m_cavePlayerHp>0)
        for (auto &npc:m_caveExplorers)
        {
            auto &summon=npc.summon;
            if (npc.hostile && summon.remaining>0 && summon.hp>0)
            {
                CaveMonster summonedBody;
                summonedBody.position=summon.position;
                summonedBody.hp=summon.hp;
                summonedBody.lastPlayerAttack=summon.lastPlayerAttack;
                summonedBody.spawn.monster=CrystalCaveLayout::Monster::Ghoul;
                V contact{};
                if (CavePlayerAttackHits(summonedBody,contact))
                {
                    summon.lastPlayerAttack=m_playerAttackId;
                    HitExplorerSummon(npc,CombatStats::PhysicalDamage(playerStats,MonsterStatus::AlliedGhoul));
                }
            }
            if (!npc.hostile && !m_playerFriendlyFire) continue;
            CaveMonster body; body.position=npc.position; body.hp=npc.hp; body.lastPlayerAttack=npc.lastPlayerAttack;
            body.spawn.monster=CrystalCaveLayout::Monster::Ghoul;
            V contact{};
            bool outerThird = false;
            if (!CavePlayerAttackHits(body, contact, .30f, NpcHeight(npc.profile.appearance),
                                     HasEssence(Essence::Kind::GoblinSwordsman) ? &outerThird : nullptr)) continue;
            npc.lastPlayerAttack=m_playerAttackId;
            const int damage = EssenceMeleeDamage(CombatStats::PhysicalDamage(playerStats,npc.stats),
                outerThird, npc.chaseMemory <= 0 && npc.attackPhase == 0, 0, 0, npc.profile.identity);
            HitNightNpc(npc, damage, true, &m_player);
            auto &tiger = EssenceEffects(Essence::Kind::SaberTiger);
            if (m_playerAttackKind != PlayerStatus::EquipmentKind::Shield && HasEssence(Essence::Kind::SaberTiger) &&
                tiger.activeUntil > m_essenceTime)
            {
                tiger.activeUntil = 0;
                if (npc.hp > 0 && npc.essenceBleedTicks == 0)
                {
                    npc.essenceBleedTicks = Essence::BleedTicks;
                    npc.essenceBleedTick = 1.f;
                    m_systemMessages.Push(L"[정수·액티브] 깊은 상처 · 출혈.");
                }
            }
        }
    for (auto &monster : m_caveMonsters)
    {
        if (monster.hp <= 0)
            continue;
        if (!m_npcPaused && (monster.essencePoison > 0 || monster.essenceBleedTicks > 0))
        {
            AdvanceMonsterEssence(monster, dt);
            if (monster.hp <= 0)
                continue;
        }
        if (m_cavePlayerHp <= 0 || m_observing)
        {
            monster.attackPhase = 0;
            monster.memory = monster.awareness = 0;
            monster.state = CaveMonster::State::Roam;
            continue;
        }
        if (!monster.active || monster.essenceDisabledUntil > m_essenceTime)
            continue;
        auto &decoy = EssenceEffects(Essence::Kind::CorruptedGnome);
        if (monster.essenceDecoyTarget && decoy.activeUntil <= m_essenceTime)
        {
            monster.essenceDecoyTarget = false;
            monster.essenceCasting = false;
            monster.attackPhase = 0;
            monster.decision = 0;
            monster.memory = 0;
        }
        EvaluateCaveJudgment(monster);
        if (monster.state == CaveMonster::State::Flee || monster.state == CaveMonster::State::Rally)
        {
            monster.attackPhase = 0;
            continue;
        }
        const auto kind = Essence::MonsterKind(monster.spawn.monster, monster.visual);
        if (!m_npcPaused && kind == Essence::Kind::Deathfiend && monster.hp < monster.stats.MaxHp() &&
            m_essenceTime >= monster.essenceLastHit + 6.f)
        {
            monster.essenceRecovery += dt * monster.stats.MaxHp() * .005f;
            const int healed = static_cast<int>(monster.essenceRecovery);
            monster.hp = (std::min)(monster.stats.MaxHp(),monster.hp + healed);
            monster.essenceRecovery -= static_cast<float>(healed);
        }
        const float actionDt = (std::min)(dt, monster.feedbackDt) * (monster.essencePoison <= 0 ? 1.f :
            kind == Essence::Kind::Skeleton ? .65f : Essence::PoisonScale);
        if (actionDt <= 0)
            continue; // Local hitstop only; other monsters/global protection clocks keep running.
        const auto normal = CaveAttackProfile(monster);
        const auto ability = CaveMonsterAbilityProfile(monster);
        auto *companion=FindCaveExplorer(monster.companionTarget);
        if (monster.companionTarget && (!companion || companion->hp<=0 || companion->waitingProtected || companion->hostile))
        { monster.companionTarget=0; monster.attackPhase=0; continue; }
        const V prey = monster.essenceDecoyTarget ? decoy.decoy : companion ? companion->position : m_player;
        const float dx = prey.x - monster.position.x, dz = prey.z - monster.position.z;
        const float distance = std::hypot(dx, dz);
        if (!companion && !monster.essenceDecoyTarget && ArcherHiddenFrom(monster))
        {
            if (monster.attackPhase == 1) monster.attackPhase = 0;
            monster.essenceCasting = false;
            if (monster.attackPhase == 0) continue;
        }
        if (monster.attackPhase == 0)
        {
            const bool ready = !monster.essenceDecoyTarget && monster.essenceSilencedUntil <= m_essenceTime &&
                monster.nextMonsterAbility <= m_essenceTime;
            const bool cast = ready && ability.range > 0 && distance <= ability.range &&
                (kind != Essence::Kind::Banshee || !companion);
            const auto attack = cast ? ability : normal;
            if ((monster.state == CaveMonster::State::Chase || monster.state == CaveMonster::State::Hidden) &&
                distance <= attack.range && visible(monster.position, prey))
            {
                if (!monster.essenceDecoyTarget && (!companion || companion->guildPartySlot))
                    MarkGuildPartyThreat(monster);
                monster.state = CaveMonster::State::Chase;
                monster.heading = std::atan2(-dx, dz);
                monster.attackPhase = 1;
                monster.attackTime = attack.windup;
                monster.essenceCasting = false;
                if (cast) StartCaveMonsterAbility(monster);
                else if (ready && kind == Essence::Kind::Skeleton)
                {
                    monster.essenceDefenseUntil = m_essenceTime + 6.f;
                    monster.nextMonsterAbility = m_essenceTime + 18.f;
                }
                monster.moving = false;
                if (cast && kind == Essence::Kind::Banshee &&
                    std::hypot(monster.position.x-m_player.x, monster.position.z-m_player.z) <= 18.f &&
                    visible(monster.position, m_player))
                    PlayBansheeWail();
            }
            continue;
        }
        monster.attackTime -= actionDt;
        if (monster.attackTime > 0)
            continue;
        if (monster.attackPhase == 1)
        {
            const auto attack = monster.essenceCasting ? ability : normal;
            if (monster.visual == LabyrinthMonster::goblin_archer && !monster.essenceCasting && visible(monster.position,prey))
            {
                monster.arrowEnd = prey;
                monster.arrowUntil = m_essenceTime + .22f;
            }
            // Locked facing and fresh wall/range checks allow the player to dodge the windup.
            const bool inRange = monster.essenceCasting && kind == Essence::Kind::Megalith ?
                distance <= attack.range : MonsterAttack::InRange(dx, dz, monster.heading, attack);
            if (inRange &&
                visible(monster.position, prey) &&
                (monster.essenceDecoyTarget || (monster.essenceCasting && kind == Essence::Kind::Deathfiend) ||
                    (companion ? companion->hitTime<=0 : m_caveInvulnerability<=0)))
            {
                if (monster.essenceDecoyTarget)
                {
                    decoy.activeUntil = 0;
                    m_systemMessages.Push(L"[정수·액티브] 돌가루 허상 · 공격을 받아 사라졌습니다.");
                }
                else if (monster.essenceCasting) ResolveCaveMonsterAbility(monster, companion);
                else if (companion)
                {
                    if (!TryExplorerSummonCover(monster,companion->position) && !TryEssenceCover(*companion, monster) &&
                        !TryCaveGuardianCover(monster,companion->position,companion))
                    {
                        HitNightNpc(*companion, CombatStats::PhysicalDamage(monster.stats, companion->stats), false, &monster.position);
                        if (companion->hp > 0 && companion->essenceBleedTicks == 0 &&
                            monster.spawn.monster == CrystalCaveLayout::Monster::BladeWolf)
                        {
                            companion->essenceBleedTicks = Essence::BleedTicks;
                            companion->essenceBleedTick = 1.f;
                        }
                    }
                }
                else if (m_debugInvulnerable || (!TryExplorerSummonCover(monster,m_player) && !TryCaveGuardianCover(monster,m_player)))
                    ReceiveMonsterAttack(monster, monster.visual != LabyrinthMonster::goblin_archer);
            }
            monster.essenceCasting = false;
            if (monster.hp > 0)
            {
                monster.attackPhase = 2;
                monster.attackTime = attack.recovery * (kind == Essence::Kind::Werewolf ? .8f : 1.f);
            }
        }
        else
            monster.attackPhase = 0;
    }
    UpdateCaveMonsterSummons();
}

void PrototypeWorld::UpdateCaveMonsters(float dt)
{
    const float stepTime = (std::clamp)(dt, 0.f, .1f);
    int routeBudget = 2;
    int sightBudget = 24;
    if (stepTime > 0)
    {
        m_caveAiTime += stepTime;
        const float moved =
            m_caveHasPlayerSample ? std::hypot(m_player.x - m_caveLastPlayer.x, m_player.z - m_caveLastPlayer.z) : 0;
        if (moved > 12.f)
        {
            WakePlayer(L"위치가 바뀌어 수면을 종료했습니다.");
            CancelPlayerAttack();
            ClearCaveHitFeedback();
            m_caveScents.clear(); // Debug teleport must not leave a scent across walls.
            m_inspectedEssence = 0;
            EndEssenceCamouflage();
            for (auto &monster : m_caveMonsters)
            {
                monster.memory = 0;
                monster.partyThreatUntil = 0;
                monster.nextPartySense = 0;
                monster.attackPhase = 0;
                monster.route.clear();
                monster.state = monster.spawn.monster == CrystalCaveLayout::Monster::Gnome ? CaveMonster::State::Roam
                                                                                           : CaveMonster::State::Return;
            }
        }
        m_caveNoiseRadius = !m_observing && moved > .001f && moved <= 12.f ?
            (moved / stepTime > 3.f * MovementSpeedScale ? 14.f : 7.f) : 0;
        if (!m_observing && m_cavePlayerHp > 0)
            UpdateCaveTraps(m_caveHasPlayerSample && moved <= 12.f ? m_caveLastPlayer : m_player, m_player);
        m_caveLastPlayer = m_player;
        m_caveHasPlayerSample = true;
        for (auto &scent : m_caveScents)
            scent.age += stepTime;
        m_caveScents.erase(std::remove_if(m_caveScents.begin(), m_caveScents.end(),
                                          [](const CaveScent &scent) { return scent.age > 45.f; }),
                           m_caveScents.end());
        if (!m_observing && !ArcherStealthActive() && (m_caveScents.empty() || std::hypot(m_player.x - m_caveScents.back().position.x,
                                                                m_player.z - m_caveScents.back().position.z) > 1.f))
        {
            m_caveScents.push_back({m_player, 0, ++m_caveScentId});
            if (m_caveScents.size() > 256)
                m_caveScents.erase(m_caveScents.begin());
        }
        else if (!m_observing && !ArcherStealthActive() && !m_caveScents.empty())
            m_caveScents.back().age = 0; // A stationary player continues to leave scent here.
    }
    if (m_cavePlayerHp <= 0)
    {
        m_caveScents.clear();
        m_caveNoiseRadius = 0;
    }
    if (stepTime > 0)
        UpdateCaveCombat(stepTime);
    const bool shareThreats = stepTime > 0 && !m_npcPaused && !m_observing &&
        m_cavePlayerHp > 0 && HasCaveGuildParty();
    for (size_t begin = 0; begin < m_caveMonsters.size();)
    {
        auto &leader = m_caveMonsters[begin];
        size_t end = begin + 1;
        while (end < m_caveMonsters.size() && m_caveMonsters[end].spawn.groupId == leader.spawn.groupId)
            ++end;
        bool active = false;
        for (size_t i = begin; i < end; ++i)
            if (std::hypot(m_caveMonsters[i].position.x - m_player.x, m_caveMonsters[i].position.z - m_player.z) < 90.f)
                active = true;

        for (size_t i = begin; i < end; ++i)
        {
            auto &monster = m_caveMonsters[i];
            monster.active = active && (monster.hp > 0 || monster.hitTime > 0);
            if (monster.hp <= 0 && monster.hitTime <= 0)
            {
                if (monster.actor)
                    m_sceneGraph.SetEnabled(monster.actor, false);
                continue;
            }
            const float monsterStep = (std::min)(stepTime, monster.feedbackDt);
            const V beforeEssenceStep = monster.position;
            const bool reacting = monster.knockbackThisFrame || monster.knockbackTime > 0 ||
                monster.essenceDisabledUntil > m_essenceTime;
            if (monster.essenceDisabledUntil > m_essenceTime) monster.moving = false;
            if (monster.hp > 0 && active && monsterStep > 0 && !reacting && monster.attackPhase == 0 &&
                !m_npcPaused)
                ThinkCaveMonster(monster, monsterStep, routeBudget, sightBudget);
            if (shareThreats && active && monster.hp > 0 && !reacting)
                SenseGuildPartyThreat(monster, sightBudget);
            // Groups share activation only; each individual owns its patrol decisions.
            if (monster.hp > 0 && active && monsterStep > 0 && !reacting && monster.attackPhase == 0 &&
                monster.state == CaveMonster::State::Roam)
            {
                monster.timer -= monsterStep;
                if (monster.timer <= 0)
                {
                    monster.moving = !monster.moving;
                    const float variation = RockNoise(monster.position.x, monster.position.z, monster.spawn.id);
                    monster.timer = monster.moving ? 1.5f + variation * 2.5f : .6f + variation * 1.8f;
                    monster.heading += .65f + variation * 4.9f;
                    if (std::hypot(monster.position.x - monster.spawn.position.x,
                                   monster.position.z - monster.spawn.position.z) > 5.f)
                        monster.heading = std::atan2(monster.position.x - monster.spawn.position.x,
                                                     monster.spawn.position.z - monster.position.z);
                }
                if (monster.moving)
                {
                    const float distance =
                        monsterStep * MovementSpeedScale * m_caveMovementScale *
                        (monster.spawn.monster == CrystalCaveLayout::Monster::BladeWolf ? 1.8f : .85f) *
                        (monster.essencePoison > 0 ? Essence::PoisonScale : 1.f);
                    const float x = monster.position.x - std::sin(monster.heading) * distance;
                    const float z = monster.position.z + std::cos(monster.heading) * distance;
                    if (m_caveLayout.ClearWalk({monster.position.x,monster.position.z},{x,z},1.25f) &&
                        std::hypot(x - monster.spawn.position.x, z - monster.spawn.position.z) < 7.f)
                    {
                        monster.position.x = x;
                        monster.position.z = z;
                        monster.stride += distance * 5;
                    }
                    else
                    {
                        monster.heading += 1.3f + (monster.spawn.id % 7) * .23f;
                        monster.moving = false;
                        monster.timer = .3f + (monster.spawn.id % 5) * .17f;
                    }
                }
            }
            if (monster.hp > 0 && active && monsterStep > 0 && !m_npcPaused &&
                (m_essenceTrap || HasEssence(Essence::Kind::BladeWolf)))
                UpdateMonsterEssenceTrail(monster, beforeEssenceStep);
            const bool inView=active && std::abs(monster.position.x-m_cameraX)<120.f &&
                std::abs(monster.position.z-m_cameraZ)<120.f;
            if (inView && !monster.actor)
                monster.actor = m_sceneGraph.Create("Cave monster " + std::to_string(monster.spawn.id), m_actorRoot);
            if (!monster.actor)
                continue;
            m_sceneGraph.SetEnabled(monster.actor, inView);
            if (!inView)
                continue;
            ActorTransform transform;
            transform.position = {monster.position.x, monster.position.y, monster.position.z};
            transform.yaw = monster.heading;
            m_sceneGraph.SetLocalTransform(monster.actor, transform);
        }
        begin = end;
    }
    m_sceneGraph.Update();
}

void PrototypeWorld::BuildCaveMonsters()
{
    using Monster = CrystalCaveLayout::Monster;
    static_assert(static_cast<size_t>(Monster::Goblin) == CombatModels::Goblin &&
                  static_cast<size_t>(Monster::Gnome) == CombatModels::Gnome &&
                  static_cast<size_t>(Monster::Ghoul) == CombatModels::Ghoul &&
                  static_cast<size_t>(Monster::BladeWolf) == CombatModels::BladeWolf);
    const ActorId previousActor = m_currentActor;
    const bool previousCapture = m_capturingPlayer;
    const float width = static_cast<float>(m_renderer.Width()), height = static_cast<float>(m_renderer.Height());
    const float screenScale = Scale();
    m_capturingPlayer = true;
    for (const auto &monster : m_caveMonsters)
    {
        if (!monster.active || !ActorActive(monster.actor))
            continue;
        if (monster.hp <= 0 && monster.hitTime <= 0)
            continue;
        const Point screen = Project(monster.position);
        const auto &transform = m_sceneGraph.Find(monster.actor)->WorldTransform();
        const float margin = 3.f * screenScale * transform.scale;
        if (screen.x < -margin || screen.x > width + margin || screen.y < -margin || screen.y > height + margin)
            continue;
        const float torch = TorchIllumination(monster.position.x, monster.position.z);
        if (CaveArcherConcealed(monster) ||
            (monster.state == CaveMonster::State::Hidden && monster.hitTime <= 0 && torch < .06f))
            continue;
        if (monster.summonedBy && monster.hp > 0 && monster.summonUntil-m_essenceTime > 19.4f)
        {
            const float glow = (monster.summonUntil-m_essenceTime-19.4f)/.6f;
            m_currentActor = monster.actor;
            Cylinder({monster.position.x,monster.position.y+.026f,monster.position.z},
                      1.4f-.6f*glow,.035f,{.54f,.32f,.94f,.48f*glow},16);
        }
        const int type = static_cast<int>(monster.spawn.monster);
        const auto asset = static_cast<CombatModels::Id>(type);
        const auto pose = MonsterAttack::Sample(type, monster.hp > 0 ? monster.attackPhase : 0, monster.attackTime);
        const float swing = monster.moving && monster.attackPhase == 0 ? std::sin(monster.stride) * .15f : 0;
        const float light = (std::max)(m_caveLayout.Illumination(monster.position.x, monster.position.z), torch);
        const float brightness =
            (.055f * (1 - m_caveLayout.Darkness(monster.position.x, monster.position.z)) + .85f * light) * 3.96f;
        const float recoil = HitFeedback::Recoil(monster.hitTime);
        const float flash = HitFeedback::Flash(monster.hitTime) * .75f;
        CombatModels::Instance instance{
             transform.position.x, transform.position.y, transform.position.z, transform.scale,
             std::cos(transform.yaw), std::sin(transform.yaw),
             {pose.lean, pose.crouch, pose.twist, swing * 1.8f},
             {pose.leftPitch, pose.rightPitch, pose.leftRoll, pose.rightRoll},
             {brightness, flash, recoil, pose.jaw},
             {monster.hitDirection.x, monster.hitDirection.z, monster.attackPhase == 1 ? 1.f : 0.f}};
        if (monster.hp > 0 && monster.visual != LabyrinthMonster::Count)
        {
            const auto &visual = LabyrinthModels::Monsters[static_cast<unsigned>(monster.visual)];
            auto clip = visual.idle;
            const float offset = static_cast<float>(monster.spawn.id % 31) * .13f;
            float fraction = std::fmod(m_caveAiTime + offset, clip.seconds) / clip.seconds;
            if (monster.attackPhase)
            {
                clip = visual.attack;
                const auto attack = monster.essenceCasting ? CaveMonsterAbilityProfile(monster) : CaveAttackProfile(monster);
                // Place the visual strike around the existing windup/recovery boundary.
                fraction = monster.attackPhase == 1 ? .5f * (1.f - monster.attackTime / attack.windup) :
                    .5f + .5f * (1.f - monster.attackTime / attack.recovery);
            }
            else if (monster.moving)
            {
                clip = visual.alternate.count && monster.state == CaveMonster::State::Return ? visual.alternate : visual.move;
                fraction = std::fmod(std::abs(monster.stride) * .13f, 1.f);
            }
            const float frame = (std::clamp)(fraction, 0.f, 1.f) * static_cast<float>(clip.count - 1);
            const auto first = static_cast<unsigned>(frame);
            instance.poseFrames = {static_cast<float>(clip.first + first),
                static_cast<float>(clip.first + (std::min)(first + 1, clip.count - 1)),
                frame - static_cast<float>(first), 0.f};
            if (monster.afterimageUntil > m_essenceTime)
            {
                auto afterimage = instance;
                afterimage.x = monster.afterimage.x;
                afterimage.y = monster.afterimage.y;
                afterimage.z = monster.afterimage.z;
                m_renderer.QueueCombatMonster(CombatModels::LabyrinthId(monster.visual),afterimage);
            }
            if (m_renderer.QueueCombatMonster(CombatModels::LabyrinthId(monster.visual), instance))
                continue;
        }
        if (monster.hp > 0 && m_renderer.QueueCombatMonster(asset, instance))
            continue;

        m_currentActor = monster.actor;
        const size_t begin = m_faces.size();
        const Color colors[] = {
            {.32f, .58f, .22f, 1}, {.52f, .39f, .24f, 1}, {.53f, .59f, .57f, 1}, {.40f, .46f, .55f, 1}};
        const Color skin = monster.attackPhase == 1 ? Color{.85f, .35f, .22f, 1} : colors[type];
        const Color cloth{.25f, .20f, .16f, 1}, blade{.70f, .77f, .86f, 1};
        const auto rotatePart = [&](size_t firstFace, V pivot, float pitch, float roll) {
            const float cp = std::cos(pitch), sp = std::sin(pitch), cr = std::cos(roll), sr = std::sin(roll);
            for (size_t i = firstFace; i < m_faces.size(); ++i)
                for (auto &v : m_faces[i].vertices)
                {
                    const float x = v.x - pivot.x, y = v.y - pivot.y, z = v.z - pivot.z;
                    const float py = y * cp - z * sp, pz = y * sp + z * cp;
                    v = {pivot.x + x * cr - py * sr, pivot.y + x * sr + py * cr, pivot.z + pz};
                }
        };

        const auto *corpse = monster.hp <= 0 ? &m_renderer.CombatMesh(asset) : nullptr;
        if (corpse && !corpse->empty())
        {
            // The short translucent death phase needs the CPU face order and dust sampler.
            const auto point = [](const CombatModels::Vertex &vertex) -> V {
                return {vertex.position[0], vertex.position[1], vertex.position[2]};
            };
            for (size_t i = 0; i < corpse->size(); i += 3)
            {
                const auto &vertex = (*corpse)[i];
                const auto &rgba = vertex.color;
                Tri(point(vertex), point((*corpse)[i+1]), point((*corpse)[i+2]), {rgba[0], rgba[1], rgba[2], rgba[3]}, false);
            }
        }
        else if (type == 3)
        {
            Box({0, .55f, 0}, .65f, 1.25f, CharacterDimensions::BladeWolfBodyTop - .55f, skin);
            const size_t headBegin = m_faces.size();
            Box({0, .85f, .65f}, .48f, .52f, .45f, skin);
            Box({0, .88f, .98f}, .30f, .4f, .22f, skin);
            Box({0, .83f - pose.jaw * .13f, .99f}, .28f, .36f, .06f, skin);
            for (int side : {-1, 1})
                Box({side * .19f, 1.22f, .59f}, .13f, .18f, .23f, skin);
            rotatePart(headBegin, {0, .90f, .5f}, pose.rightPitch, 0);

            for (int side : {-1, 1})
            {
                Box({side * .23f, .04f, .43f + side * swing}, .16f, .20f, .60f, skin);
                Box({side * .23f, .04f, -.43f - side * swing}, .16f, .20f, .60f, skin);
            }
            // Blade-shaped dorsal ridge makes the quadruped recognizable at prototype scale.
            Tri({0, 1.f, -.5f}, {0, CharacterDimensions::BladeWolfBladeTop, -.05f}, {0, 1.f, .5f}, blade);
            Box({0, .67f, -.85f}, .12f, .60f, .14f, skin);
        }
        else
        {
            const float height = type == 0 ? CharacterDimensions::GoblinHeight
                                : type == 1 ? CharacterDimensions::GnomeHeight
                                            : CharacterDimensions::GhoulHeight;
            const float width = type == 1 ? .75f : .52f;
            Box({0, height * .35f, 0}, width, .38f, height * .37f, skin);
            Box({0, height * .72f, .06f}, .43f, .42f, height * .28f, skin);
            for (int side : {-1, 1})
            {
                Box({side * width * .28f, 0, side * swing}, .19f, .22f, height * .38f, cloth);
                const size_t armBegin = m_faces.size();
                Box({side * (width * .5f + .12f), height * .32f, -side * swing}, .18f, .20f, height * .36f, skin);
                if (type == 0 && side == 1)
                    Box({.50f, .35f, .10f}, .10f, .12f, .58f, blade);
                rotatePart(armBegin, {side * (width * .5f + .12f), height * .68f, 0},
                           side < 0 ? pose.leftPitch : pose.rightPitch,
                           side < 0 ? pose.leftRoll : pose.rightRoll);
            }
            if (type == 0)
            {
                Box({-.31f, height * .83f, 0}, .24f, .13f, .12f, skin);
                Box({.31f, height * .83f, 0}, .24f, .13f, .12f, skin);
            }
            if (type == 1)
                Cylinder({0, height, .06f}, .30f, .23f, cloth, 6, .05f);
        }
        const float ct = std::cos(pose.twist), st = std::sin(pose.twist);
        for (size_t i = begin; i < m_faces.size(); ++i)
        {
            for (V &v : m_faces[i].vertices)
            {
                // Local attack pose only: never translate the simulation/capsule.
                const float x = v.x, z = v.z;
                const float weight = (std::clamp)(v.y / .65f, 0.f, 1.f);
                v.x += (x * ct - z * st - x) * weight;
                v.z += (x * st + z * ct - z) * weight + (std::max)(0.f, v.y) * pose.lean;
                v.y *= 1.f - pose.crouch;
                const auto point = transform.Apply({v.x, v.y, v.z});
                v = {point.x, point.y, point.z};
                // Upper-body shear/squash gives the temporary boxes a readable
                // recoil relative to the collision-checked knockback position.
                // Recoil alone never shifts ground vertices or the collider.
                const float aboveGround = (std::max)(0.f, v.y - monster.position.y);
                v.x += monster.hitDirection.x * aboveGround * .18f * recoil;
                v.z += monster.hitDirection.z * aboveGround * .18f * recoil;
                v.y -= aboveGround * .05f * recoil;
            }
            auto &color = m_faces[i].color;
            color.r *= brightness * .82f;
            color.g *= brightness * .95f;
            color.b *= brightness * 1.08f;
            color.r = color.r * (1 - flash) + flash;
            color.g = color.g * (1 - flash) + flash * .88f;
            color.b = color.b * (1 - flash) + flash * .62f;
            if (monster.hp <= 0)
            {
                const float whitening = .45f + .55f * (std::clamp)(
                    (HitFeedback::RecoilDuration - monster.hitTime) / .08f, 0.f, 1.f);
                color.r = color.r * (1.f - whitening) + whitening;
                color.g = color.g * (1.f - whitening) + whitening;
                color.b = color.b * (1.f - whitening) + whitening;
                color.a *= HitFeedback::DeathOpacity(monster.hitTime);
            }
        }
        CaptureCaveDeathDust(monster, begin, m_faces.size());
        if (monster.hp > 0)
            m_renderer.ReportCombatModelDraw(asset, false);
    }
    m_currentActor = previousActor;
    m_capturingPlayer = previousCapture;
}

void PrototypeWorld::CycleCaveTestRegion()
{
    const bool secondFloor = m_caveFloor == CaveFloor::SecondFloor;
    if (secondFloor && !LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes))
    {
        m_systemMessages.Push(L"[테스트 이동] 1층으로 내려가는 포털이 닫혔습니다.");
        return;
    }
    const int first = secondFloor ? 6 : 0;
    const int region = m_caveTestRegion < first || m_caveTestRegion >= 9 ? first : m_caveTestRegion + 1;
    const CrystalCaveLayout::Point targets[] = {{0, 0}, {0, -500}, {0, 500}, {-500, 0}, {500, 0}};
    bool found = false;
    V destination{};
    float best = 1.e30f;
    if (region >= 6)
    {
        const auto portal = m_caveLayout.Portals()[region - 6];
        for (int i = 0; i < 16; ++i)
        {
            const float angle = static_cast<float>(i) * .3926991f;
            const V spot{portal.x + std::sin(angle) * 4.f,.04f,portal.z + std::cos(angle) * 4.f};
            if (!m_caveLayout.Walkable(spot.x,spot.z,1.25f) || !m_caveLayout.ClearWalk(portal,{spot.x,spot.z}))
                continue;
            destination = spot;
            found = true;
            break;
        }
    }
    else if (region == 5)
    {
        // Find an actual dark, walkable passage independently of monster spawn sites.
        const int cells = m_caveLayout.Settings().cells;
        for (int z = 1; z < cells - 1; ++z)
            for (int x = 1; x < cells - 1; ++x)
            {
                const auto p = m_caveLayout.Vertex(x, z);
                const float distance = std::hypot(p.x, p.z);
                if (distance >= best || m_caveLayout.Darkness(p.x, p.z) < .99f ||
                    m_caveLayout.Illumination(p.x, p.z) > .001f || !m_caveLayout.Walkable(p.x, p.z, 1.25f))
                    continue;
                bool clear = true;
                for (const auto &monster : m_caveMonsters)
                    if (std::hypot(p.x - monster.position.x, p.z - monster.position.z) < 3.f)
                        clear = false;
                if (clear)
                {
                    destination = {p.x, .04f, p.z};
                    best = distance;
                    found = true;
                }
            }
    }
    else
        for (const auto &monster : m_caveMonsters)
        {
            if (monster.hp <= 0)
                continue;
            const auto p = monster.spawn.position;
            const float radius = std::hypot(p.x, p.z);
            const int quadrant = std::abs(p.x) > std::abs(p.z) ? (p.x < 0 ? 3 : 4) : (p.z < 0 ? 1 : 2);
            if (region == 0 ? radius > 100 : (radius < 300 || quadrant != region))
                continue;
            int livingMembers = 0;
            for (size_t i = monster.groupBegin; i < monster.groupEnd; ++i)
                if (m_caveMonsters[i].hp > 0)
                    ++livingMembers;
            const float score = std::hypot(p.x - targets[region].x, p.z - targets[region].z) +
                                (1 - m_caveLayout.Illumination(p.x, p.z)) * 150.f +
                (region == 1 && livingMembers < 2 ? 500.f : 0.f);
            if (score >= best)
                continue;
            for (int i = 0; i < 16; ++i)
            {
                const float angle = i * .39269908f;
                const float x = monster.position.x + std::cos(angle) * 4;
                const float z = monster.position.z + std::sin(angle) * 4;
                bool clear = true;
                for (int step = 0; step <= 8; ++step)
                {
                    const float t = step / 8.f;
                    if (!m_caveLayout.Walkable(monster.position.x + (x - monster.position.x) * t,
                                               monster.position.z + (z - monster.position.z) * t, .9f))
                        clear = false;
                }
                for (const auto &other : m_caveMonsters)
                    if (std::hypot(x - other.position.x, z - other.position.z) < 2)
                        clear = false;
                if (clear)
                {
                    found = true;
                    destination = {x, .04f, z};
                    best = score;
                    break;
                }
            }
        }
    if (!found)
    {
        m_systemMessages.Push(L"[테스트 이동] 해당 권역에서 안전한 도착 지점을 찾지 못했습니다.");
        return;
    }
    m_caveTestRegion = region;
    CancelPlayerAttack();
    ClearCaveHitFeedback();
    m_inventoryOpen = false;
    m_player = destination;
    m_caveFollowCount = 0;
    m_stride = 0;
    m_moving = false;
    CaveFocus(2);
    UpdateCaveChunks();
    UpdateCaveMonsters(0);
    SyncPlayerActor();
    m_systemMessages.Push(region >= 6 ? std::wstring(L"[테스트 이동] ") + PortalNames[region - 6] + L" 앞 · F로 이용" :
        std::wstring(L"[테스트 이동] ") + RegionNames[region] + L" · G로 다음 권역 이동");
}

void PrototypeWorld::CaveFocus(int view)
{
    if (view < 1 || view > 4)
        return;
    WakePlayer(L"시점·위치 변경으로 수면을 종료했습니다.");
    m_yaw = .4f;
    m_pitch = view == 2 ? .85f : 1.3f;
    if (view == 1)
    {
        m_observing = true;
        m_cameraX = m_player.x;
        m_cameraZ = m_player.z;
        m_cameraHeight = 0;
        m_zoom = 4;
    }
    else
    {
        if (view == 4)
        {
            m_player = {0, .04f, 12};
            m_caveFollowCount = 0;
        }
        m_walkZoom = 10;
        FollowPlayer();
    }
    m_view = view;
}

void PrototypeWorld::ReturnFromCrystalCave()
{
    EndNightContract(m_night.guildRest ? L"도시로 귀환해 파티 휴식을 마쳤습니다." :
        L"도시 복귀로 밤친구 계약을 종료했습니다.");
    SaveCaveExplorers(m_caveExplorers);
    WakePlayer(L"도시 복귀로 수면을 종료했습니다.");
    m_playerSleepBlend = 0;
    m_playerHitTime = m_playerKnockbackTime = m_playerDamageNumberTime = m_shieldResponseTime = 0;
    m_playerKnockbackThisFrame = false;
    m_caveReturnees.clear();
    for (const auto &npc : m_caveExplorers)
        if (npc.hp > 0)
            m_caveReturnees.push_back(npc.profile);
    if (m_inactiveCaveFloor)
    {
        SaveCaveExplorers(m_inactiveCaveFloor->explorers);
        for (const auto &npc : m_inactiveCaveFloor->explorers)
            if (npc.hp > 0)
                m_caveReturnees.push_back(npc.profile);
        m_inactiveCaveFloor.reset();
    }
    const size_t assaultReports = ReportCaveAssaults();
    std::stable_partition(m_caveReturnees.begin(), m_caveReturnees.end(), [&](const NpcState &npc) {
        return m_caveExplorerMemory.at(npc.identity).relation.metPlayer;
    });
    std::stable_partition(m_caveReturnees.begin(), m_caveReturnees.end(), [&](const NpcState &npc) {
        return m_caveExplorerMemory.at(npc.identity).guildPartySlot != 0;
    });
    ClearGuildParty();
    const size_t returned = m_caveReturnees.size();
    m_caveExplorers.clear();
    m_cavePlayerWard = 0;
    m_caveTraps.clear();
    m_caveTrapGrid.clear();
    m_caveMonsters.clear();
    ResetCaveEssence();
    const auto inventory = m_inventory;
    const auto stats = m_playerStats;
    const auto policy = m_exchangePolicy;
    const auto messages = m_systemMessages;
    const double minutes = LabyrinthExpedition::CityReturnMinute(m_caveStartedAt);
    const bool fromSecondFloor = m_caveFloor == CaveFloor::SecondFloor;
    if (fromSecondFloor)
        m_survivedSecondFloor = true;
    const bool paused = m_npcPaused;
    SelectDistrictWorld(m_caveReturnDistrict);
    m_inventory = inventory;
    m_playerStats = stats;
    m_exchangePolicy = policy;
    m_systemMessages = messages;
    m_gameMinutes = minutes;
    m_npcPaused = paused;
    m_systemMessages.Push(std::wstring(fromSecondFloor ? L"[2층 폐쇄] 10일 탐사 종료. 탐험가 " : L"[1층 폐쇄] 7일 탐사 종료. 탐험가 ") +
        std::to_wstring(returned) +
        L"명과 차원광장으로 귀환했습니다. 회수한 마석 " + std::to_wstring(m_caveStonesCollected) + L"개.",
        SystemMessageKind::Gain);
    if (m_inventory.FieldToolActive(TownGoods::Id::PocketWatch))
        m_systemMessages.Push(L"[귀환] 도시 시각 " + TownHospitality::DateTime(minutes));
    if (assaultReports)
        m_systemMessages.Push(L"[길드 조사] 미궁 선제 공격 신고 " + std::to_wstring(assaultReports) +
            L"건 접수 · 길드 조사관에게 사건을 확인할 수 있습니다.", SystemMessageKind::Status);
    m_systemMessages.Push(L"[미궁] 다음 개방은 " + TownHospitality::DateTime(TownHospitality::NextOpening(minutes)) + L"입니다.");
    UpdateGuildInvestigations();
    m_returnCheckpointReady = true;
}

int PrototypeWorld::NearbyCavePortal() const
{
    if (!LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes)) return -1;
    for (int i = 0; i < 4; ++i)
    {
        const auto portal = m_caveLayout.Portals()[i];
        if (std::hypot(m_player.x - portal.x,m_player.z - portal.z) < 7.f &&
            m_caveLayout.ClearSight({m_player.x,m_player.z},portal))
            return i;
    }
    return -1;
}

void PrototypeWorld::UpdateCaveFloorClosure(double previousMinute)
{
    if (m_caveFloor != CaveFloor::SecondFloor ||
        !LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,previousMinute) ||
        LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes)) return;
    for (const ActorId portal : m_descentPortalActors)
        if (portal) m_sceneGraph.SetEnabled(portal,false);
    m_systemMessages.Push(L"[1층 폐쇄] 1층으로 이어지는 모든 포털이 사라졌습니다. 2층 폐쇄 시 도시로 귀환합니다.",
                          SystemMessageKind::Status);
}

void PrototypeWorld::ChangeCaveFloor()
{
    if (!LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes)) return;
    const int portalIndex = NearbyCavePortal();
    if (portalIndex < 0) return;
    const bool ascending = m_caveFloor == CaveFloor::CrystalCave;
    const auto destinationFloor = ascending ? CaveFloor::SecondFloor : CaveFloor::CrystalCave;
    const bool firstVisit = !m_inactiveCaveFloor;
    StoredCaveFloor newField;
    if (firstVisit)
    {
        try
        {
            newField.layout.GenerateSecondFloor();
        }
        catch (const std::exception &error)
        {
            std::printf("[CAVE] second-floor generation rejected: %s\n", error.what());
            m_systemMessages.Push(L"2층 통로를 확인하지 못해 이동을 취소했습니다.");
            return;
        }
    }
    auto &destination = firstVisit ? newField : *m_inactiveCaveFloor;
    const auto follows = [&](const CaveExplorer &npc) {
        return npc.hp > 0 && !npc.hostile && (npc.guildPartySlot || npc.profile.identity == m_night.identity);
    };
    const size_t travellers = 1 + static_cast<size_t>(std::count_if(m_caveExplorers.begin(),m_caveExplorers.end(),follows));
    const auto portal = destination.layout.Portals()[portalIndex];
    std::vector<V> landing;
    for (float radius : {4.f, 6.f, 8.f})
        for (int i = 0; i < 16 && landing.size() < travellers; ++i)
        {
            const float angle = static_cast<float>(i) * .3926991f;
            const V position{portal.x + radius * std::sin(angle), .04f, portal.z + radius * std::cos(angle)};
            const CrystalCaveLayout::Point point{position.x,position.z};
            if (!destination.layout.Walkable(point.x,point.z,1.25f) || !destination.layout.ClearWalk(portal,point) ||
                std::any_of(landing.begin(),landing.end(),[&](V p) {
                    return std::hypot(p.x-point.x,p.z-point.z) < 1.8f;
                }) || std::any_of(destination.explorers.begin(),destination.explorers.end(),[&](const CaveExplorer &npc) {
                    return npc.hp > 0 && std::hypot(npc.position.x-point.x,npc.position.z-point.z) < 1.8f;
                }) || std::any_of(destination.monsters.begin(),destination.monsters.end(),[&](const CaveMonster &monster) {
                    return monster.hp > 0 && std::hypot(monster.position.x-point.x,monster.position.z-point.z) < 1.8f;
                })) continue;
            landing.push_back(position);
        }
    if (landing.size() != travellers)
    {
        m_systemMessages.Push(L"포털 반대편에 일행이 설 수 있는 공간이 부족합니다.");
        return;
    }

    StopNightRest(L"층을 이동해 교대 휴식을 중단했습니다.");
    m_sleepAmbush.Cancel();
    m_night.ambushRolled = m_night.ambushPending = false;
    m_nightThreat = false;
    m_nightSenseAfter = m_nightPathAfter = 0.f;
    if (m_essenceCamouflaged) EndEssenceCamouflage();
    m_essenceDashRemaining = 0;
    ResetCaveEssenceEffects(true);
    m_cavePlayerDisabledUntil = 0;
    m_cavePlayerSilencedUntil = 0;
    m_triggeredEssenceTrapUntil = 0;
    m_cavePlayerBreakOnDamage = false;
    m_essenceTracks = {};
    m_essenceTrackCursor = 0;
    m_inspectedEssence = 0;
    m_caveScents.clear();
    m_caveHasPlayerSample = false;
    m_caveNoiseRadius = 0;
    m_caveTestRegion = -1;
    m_player = landing.front();
    m_caveFollowCount = 0;
    m_stride = 0;

    size_t slot = 1;
    const auto firstFollower = std::stable_partition(m_caveExplorers.begin(),m_caveExplorers.end(),
        [&](const CaveExplorer &npc) { return !follows(npc); });
    for (auto npc = firstFollower; npc != m_caveExplorers.end(); ++npc)
    {
        npc->floor = destinationFloor;
        npc->home = npc->goal = npc->position = landing[slot++];
        npc->profile.position = {npc->position.x,npc->position.y,npc->position.z};
        npc->profile.moving = false;
        npc->route.clear();
        npc->waypoint = 0;
        npc->routeAfter = npc->senseAfter = npc->attackTime = npc->sleepBlend = 0;
        npc->attackPhase = 0;
        npc->skill = npc->skillEffect = CaveExplorer::Skill::None;
        npc->essenceTrapTime = npc->summon.remaining = npc->skillEffectTime = npc->arrowFlash = 0;
        npc->attackTarget = npc->preyTarget = static_cast<size_t>(-1);
        npc->preyNpc = npc->attackNpc = npc->corpseTarget = 0;
        destination.explorers.push_back(std::move(*npc));
    }
    m_caveExplorers.erase(firstFollower,m_caveExplorers.end());

    // Only the active field is rendered and simulated. The other field retains its own ground items and creatures.
    using std::swap;
    swap(m_caveLayout,destination.layout);
    swap(m_caveMonsters,destination.monsters);
    swap(m_caveExplorers,destination.explorers);
    swap(m_caveLoot,destination.loot);
    swap(m_groundEssences,destination.essences);
    swap(m_essenceTrap,destination.essenceTrap);
    swap(m_caveTraps,destination.traps);
    swap(m_caveTrapGrid,destination.trapGrid);
    swap(m_caveRespawnCursor,destination.respawnCursor);
    swap(m_caveAiTime,destination.aiTime);
    for (auto &monster : m_caveMonsters)
        monster.partyThreatUntil = monster.nextPartySense = 0;
    m_caveFloor = destinationFloor;
    m_fieldPopulationCenter.reset();
    m_caveClosesAt = LabyrinthExpedition::ClosesAt(m_caveStartedAt,m_caveFloor);
    if (firstVisit)
    {
        m_inactiveCaveFloor.emplace(std::move(newField));
        CreateCaveTraps();
        RestoreCaveCorpses();
    }
    m_groundEssences.erase(std::remove_if(m_groundEssences.begin(),m_groundEssences.end(),
        [&](const GroundEssence &drop) { return drop.expires <= m_essenceTime; }),m_groundEssences.end());
    ClearCaveGeometry();
    CaveFocus(2);
    UpdateCaveChunks();
    UpdateCaveExplorers(0);
    UpdateCaveMonsters(0);
    SyncPlayerActor();
    SyncActors();
    m_secondFloorKnownPortals[portalIndex] = true;
    m_systemMessages.Push(ascending ? std::wstring(L"[층 이동] 2층 ") + SecondFloorNames[portalIndex] +
        L". 1층 폐쇄 전까지 하행 포털을 이용할 수 있습니다." : std::wstring(L"[층 이동] 1층 수정동굴 · ") +
        PortalNames[portalIndex] + L" 앞으로 돌아왔습니다.", SystemMessageKind::Status);
    if (ascending && !m_reachedSecondFloor)
    {
        m_reachedSecondFloor = true;
        GainPlayerExperience(LabyrinthExpedition::FirstFloorAscentExperience,L"미궁 2층 최초 도달");
    }
}

bool PrototypeWorld::LabyrinthKey(unsigned char key, bool control)
{
    if (!m_crystalCave)
        return false;
    if (key == 'm' || (key == 27 && m_caveMapOpen))
    {
        m_caveMapOpen = !m_caveMapOpen;
        if (m_caveMapOpen)
        {
            m_caveMapZoom = m_caveFloor == CaveFloor::SecondFloor ? 6.f : 1.f;
            m_caveMapCenter = {m_player.x,m_player.z};
            m_caveMapDirty = true;
        }
        m_inventoryOpen = false;
        return true;
    }
    if (m_caveMapOpen)
    {
        if (key == '+' || key == '=') Zoom(1);
        if (key == '-' || key == '_') Zoom(-1);
        const float step = -m_caveLayout.Origin() * .44f / m_caveMapZoom;
        const bool openField = m_caveFloor == CaveFloor::SecondFloor;
        if ((openField || m_caveMapZoom > 1.f) && (key == 'a' || key == 'd' || key == 'w' || key == 's'))
        {
            m_caveMapCenter.x += key == 'a' ? -step : key == 'd' ? step : 0.f;
            m_caveMapCenter.z += key == 'w' ? -step : key == 's' ? step : 0.f;
            if (!openField)
            {
                const float limit = -m_caveLayout.Origin() * (1.f - 1.f / m_caveMapZoom);
                m_caveMapCenter.x = (std::clamp)(m_caveMapCenter.x,-limit,limit);
                m_caveMapCenter.z = (std::clamp)(m_caveMapCenter.z,-limit,limit);
            }
            m_caveMapDirty = true;
        }
        if (key == ' ')
        {
            m_caveMapCenter = {m_player.x,m_player.z};
            m_caveMapDirty = true;
        }
        return true;
    }
    if (key == 'c')
    {
        m_showCaveVision = !m_showCaveVision;
        m_systemMessages.Push(m_showCaveVision ? L"[디버그] 시야 표시 ON · 주변 최대 8마리 · 은폐 개체도 표시"
                                               : L"[디버그] 시야 표시 OFF");
        return true;
    }
    if (key == 'g')
    {
        if (m_cavePlayerHp > 0)
            CycleCaveTestRegion();
        return true;
    }
    if (key == 'z')
    {
        CollectCaveLoot();
        return true;
    }
    if (key == 't')
    {
        InspectCaveEssence();
        return true;
    }
    for (size_t slot = 0; slot < m_absorbedEssences.size(); ++slot)
        if (key == EssenceSlotKeys[slot] && (slot < 3 ? !control : control))
        {
            UseEssenceSkill(slot);
            return true;
        }
    if (key == 'f')
    {
        const size_t corpse = NearbyCaveCorpse(m_player);
        if (corpse < m_caveExplorers.size())
        {
            CollectCaveCorpse(m_caveExplorers[corpse]);
            return true;
        }
        UpdateNpcInteraction();
        if (m_dialogueNpc || m_nearbyNpc)
        {
            InteractNpc();
            return true;
        }
        const int portal = NearbyCavePortal();
        if (portal >= 0 && !m_observing && m_playerSleepBlend <= .05f && !CavePlayerActionBlocked() &&
            LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes))
            BeginSceneTransition(SceneTransition::CaveFloorChange);
        return true;
    }
    // Scene-rebuild shortcuts must not discard the expedition inventory.
    return key == 'k' || key == 'p' || key == 'j' || key == '0' || key == '8' || key == '9';
}

void PrototypeWorld::DrawCaveHud()
{
    if (!m_showHud)
        return;
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const bool secondFloor = m_caveFloor == CaveFloor::SecondFloor;
    DrawNightHud();
    for (const auto &monster : m_caveMonsters)
    {
        if (m_playerSleepBlend > .05f) break; // Sleeping view shows silhouettes, not floating diagnostic labels.
        const bool torchRevealed = TorchIllumination(monster.position.x, monster.position.z) >= .06f;
        if (monster.hp <= 0 || !monster.active || CaveArcherConcealed(monster) ||
            (monster.state == CaveMonster::State::Hidden && !torchRevealed) ||
            std::hypot(monster.position.x - m_player.x, monster.position.z - m_player.z) > 24.f ||
            (m_caveLayout.Darkness(monster.position.x, monster.position.z) > .9f && !torchRevealed))
            continue;
        const Point p = Project({monster.position.x, 2.4f, monster.position.z});
        if (p.x > 20 && p.x < w - 130 && p.y > 95 && p.y < h - 180)
            m_renderer.Text(p.x, p.y,
                            std::wstring(CaveMonsterName(monster)) + L" · " +
                                (monster.summonedBy ? L"소환 · " : L"") +
                                (monster.essenceCasting ? std::wstring(Essence::For(
                                    Essence::MonsterKind(monster.spawn.monster,monster.visual)).active) + L" · " : L"") +
                                std::to_wstring(monster.spawn.grade) + L"등급" +
                                Essence::FamilyName(Essence::For(Essence::MonsterKind(monster.spawn.monster, monster.visual)).family) + L" · " +
                                CaveMonsterStateName(monster) + L" HP " + std::to_wstring(monster.hp) + L"/" +
                                std::to_wstring(monster.stats.MaxHp()) +
                                (monster.essencePoison > 0 ? L" · 마비독" : L"") +
                                (monster.essenceBleedTicks > 0 ? L" · 출혈" : L"") +
                                (monster.essenceDisabledUntil > m_essenceTime ? L" · 행동 불가" : L"") +
                                (monster.essenceSilencedUntil > m_essenceTime ? L" · 이능 봉인" : L"") +
                                (m_showCaveVision && monster.spawn.monster == CrystalCaveLayout::Monster::Goblin
                                     ? L" [무리 " + std::to_wstring(monster.allies) + L" : 탐험가 " +
                                           std::to_wstring(monster.explorers) + L"]"
                                     : L""),
                            {.75f, .78f, .85f, 1}, 12, 320);
        if (m_showCaveVision && p.x > 20 && p.x < w - 130 && p.y > 95 && p.y < h - 215)
        {
            const auto &profile = MonsterJudgment::Profiles[static_cast<int>(monster.spawn.monster)];
            int deaths = 0;
            for (unsigned mask = monster.observedDeaths; mask; mask >>= 1)
                deaths += mask & 1u;
            m_renderer.Text(p.x, p.y + 15,
                            L"Fear " + std::to_wstring(static_cast<int>(monster.judgment.fear)) + L" / " +
                                std::to_wstring(static_cast<int>(profile.fleeThreshold)) + L" · I " +
                                std::to_wstring(static_cast<int>(profile.intelligence)) + L" · Threat " +
                                std::to_wstring(static_cast<int>(monster.judgment.estimatedThreat)) + L" · 동료 사망 " +
                                std::to_wstring(deaths) + L" / " +
                                std::to_wstring(monster.groupEnd - monster.groupBegin - 1),
                            {.95f, .75f, .5f, 1}, 11, 440);
            m_renderer.Text(p.x, p.y + 29,
                            L"판단 " + std::to_wstring(monster.judgmentCount) + L" · 주기 " +
                                std::to_wstring(static_cast<int>(monster.judgmentInterval * 1000)) + L"ms" +
                                L" · 마지막 " +
                                std::to_wstring(static_cast<int>((m_caveAiTime - monster.lastJudgment) * 4) * 250) +
                                L"ms 전" + L" · 주변 아군 " + std::to_wstring(monster.allies) + L" · 최근 손실 " +
                                std::to_wstring(m_caveAiTime - monster.lastAllyDeath <= 12.f ? deaths : 0),
                            {.8f, .75f, .6f, 1}, 10, 440);
        }
    }
    m_renderer.Rect(20, 20, w - 40, 60, {.025f, .04f, .07f, .94f});
    const float headerTextWidth = FieldToolsHudRect().x - 54.f;
    const bool watch = m_inventory.FieldToolActive(TownGoods::Id::PocketWatch);
    const auto area = CrystalCaveLayout::SecondFloorRegion({m_player.x,m_player.z});
    const std::wstring title = secondFloor ? std::wstring(L"미궁 2층 · ") + SecondFloorNames[static_cast<size_t>(area)] :
        L"미궁 1층 · 수정동굴";
    m_renderer.Text(36,29,watch ? title + L" · 폐쇄까지 " + MinutesRemaining(m_gameMinutes,m_caveClosesAt) : title,
                    {.75f,.91f,.96f,1},23,headerTextWidth);
    const auto lowerClosesAt = LabyrinthExpedition::ClosesAt(m_caveStartedAt,CaveFloor::CrystalCave);
    std::wstring floorHint = L"G 권역 및 포털 순환";
    if (secondFloor && m_gameMinutes >= lowerClosesAt)
        floorHint = L"1층 포털 폐쇄됨";
    else if (secondFloor && watch)
        floorHint = L"1층 포털 폐쇄까지 " + MinutesRemaining(m_gameMinutes,lowerClosesAt);
    m_renderer.Text(36, 60,
                    m_npcPaused ? std::wstring(L"미궁 시뮬레이션 정지 · Shift+X로 재개") :
                    std::wstring(m_debugInvulnerable ? L"[무적] " : L"") +
                        L"공격력 " + std::to_wstring(m_playerStats.PhysicalAttack(m_playerAttackTime>0 ?
                        m_playerAttackKind : PlayerStatus::EquipmentKind::None)) + L" · 탐험가 " + std::to_wstring(std::count_if(m_caveExplorers.begin(),m_caveExplorers.end(),
                        [](const CaveExplorer &npc) { return npc.hp>0; })) + L"명 대기 · 몬스터 리스폰 " +
                        std::to_wstring(m_caveRespawnCount) + L"회 · " + floorHint,
                    m_npcPaused ? Color{1.f, .74f, .42f, 1} : Color{.7f, .77f, .81f, 1}, 13, headerTextWidth);
    const size_t nearbyLoot = NearestCaveLoot();
    const size_t nearbyCorpse = NearbyCaveCorpse(m_player);
    std::wstring lootHint;
    if (nearbyLoot < m_caveLoot.size())
        lootHint = L"Z · " + std::to_wstring(m_caveLoot[nearbyLoot].item.grade) +
                        L"등급 마석 1개 줍기 · 남은 " + std::to_wstring(m_caveLoot[nearbyLoot].count) + L"개";
    if (nearbyCorpse < m_caveExplorers.size())
    {
        if (!lootHint.empty())
            lootHint += L"   /   ";
        lootHint += L"F · " + m_caveExplorers[nearbyCorpse].profile.name + L"의 시체 수색";
    }
    const int portal = NearbyCavePortal();
    if (!m_observing && m_playerSleepBlend <= .05f && portal >= 0)
    {
        if (!lootHint.empty()) lootHint += L"   /   ";
        lootHint += secondFloor ? L"F · 1층 수정동굴로 이동" :
            std::wstring(L"F · 2층 ") + SecondFloorNames[portal] + L"으로 이동";
    }
    if (!lootHint.empty())
        m_renderer.Text(36, CaveHud::LootY, lootHint, {.75f, .95f, .71f, 1}, 14, w - 72);
    DrawCaveEssenceHud();
    DrawCaveGuideHint();
    if (m_playerSleepBlend<.05f)
        for (const auto &trap:m_caveTraps)
            if (trap.spotted && !trap.triggered &&
                std::hypot(trap.position.x-m_player.x,trap.position.z-m_player.z)<13.f &&
                CaveCombatSight(m_player,trap.position))
                DrawEssenceSign({trap.position.x,trap.position.y+.2f,trap.position.z},L"덫",{1,.66f,.22f,1});
    if (m_playerSleepBlend<.05f)
        for (const auto &npc:m_caveExplorers)
        {
            if (std::hypot(npc.position.x-(m_observing ? m_cameraX : m_player.x),
                npc.position.z-(m_observing ? m_cameraZ : m_player.z))>40.f) continue;
            const Point p=Project({npc.position.x,npc.position.y+(npc.hp<=0 ? .35f : NpcHeight(npc.profile.appearance)+.25f),npc.position.z});
            if (p.x<20 || p.x>w-240 || p.y<95 || p.y>h-180) continue;
            m_renderer.Text((std::max)(24.f,p.x-220.f),p.y,npc.profile.name+
                (npc.hp<=0 ? (npc.pack.Empty() ? L" · 시체 (비어 있음)" : L" · 시체") :
                 npc.raider ? L" · 약탈자" : npc.hostile ? L" · 적대" : npc.stamina.Sleeping() ? L" · 수면" :
                 npc.guildPartySlot ? L" · 파티원" : npc.profile.identity==m_night.identity ? L" · 밤친구" : npc.returning ? L" · 대기 장소 이동" :
                 npc.profile.actor==m_dialogueNpc ? L" · 대화 중" : L" · 탐험가 대기"),
                npc.hp<=0 ? Color{.65f,.65f,.65f,1} : npc.hostile ? Color{1,.4f,.3f,1} : Color{.65f,.95f,.77f,1},12,210);
        }
    m_renderer.Text(
        30, h - 151,
        L"WASD 이동 · 마우스 조준 · Shift 달리기 · -/+ 이동속도 · 좌클릭 주무기 · 우클릭 보조무기 · 1~3 정수 · Z 줍기 · B 수면 · Tab 소지품 · M 지도 · G 권역 · C 시야 · H 범위 · Ctrl+1 주변 · Ctrl+2 보행",
        {.85f, .89f, .91f, 1}, 12, w - 60);
    for (const auto &label : m_landmarks)
        if (m_playerSleepBlend < .05f && ActorActive(label.actor))
        {
            const Point p = Project(label.position);
            if (p.x > 20 && p.x < w - 180 && p.y > 95 && p.y < h - 180)
                m_renderer.Text(p.x, p.y, label.name, {.61f, .85f, .94f, 1}, 12, 220);
        }
}

void PrototypeWorld::BuildCaveMap(CrystalCaveLayout::Point center, float meters)
{
    m_caveMapSpans.clear();
    const bool secondFloor = m_caveFloor == CaveFloor::SecondFloor;
    const int resolution = secondFloor ? CaveMapSamples : (std::clamp)(
        static_cast<int>(std::ceil(meters / m_caveLayout.Settings().cellSize)),CaveMapSamples,MaxCaveMapSamples);
    const float step = meters / resolution;
    const CrystalCaveLayout::Point low{center.x - meters * .5f, center.z - meters * .5f};
    const auto terrainAt = [&](float x, float z) {
        if (secondFloor && !SecondFloorExplored(x,z)) return -1;
        const float density = m_caveLayout.Sample(x,z);
        if (density <= 0.f) return secondFloor ? MapRock : -1;
        const auto point = CrystalCaveLayout::Point{x,z};
        const bool trail = secondFloor && CrystalCaveLayout::SecondFloorTrailDistance(point) < 6.f;
        const int surface = trail ? 3 : density < 3.f ? 0 : density < 8.f ? 1 : 2;
        const int region = secondFloor ? static_cast<int>(CrystalCaveLayout::SecondFloorRegion(point)) :
            std::hypot(x,z) < 250.f ? 0 : std::abs(x)>std::abs(z) ? (x<0 ? 2 : 4) : (z<0 ? 1 : 3);
        return region * 4 + surface;
    };
    for (int z = 0; z < resolution; ++z)
    {
        const float worldZ = low.z + (z + .5f) * step;
        int start = 0, terrain = -1;
        for (int x = 0; x <= resolution; ++x)
        {
            const int next = x < resolution ? terrainAt(low.x + (x + .5f) * step,worldZ) : -1;
            if (next == terrain) continue;
            if (terrain >= 0)
                m_caveMapSpans.push_back({start,z,x-start,terrain});
            start = x;
            terrain = next;
        }
    }
    m_caveMapLandmarks.clear();
    if (!secondFloor || meters <= 540.f)
        m_caveMapLandmarks = m_caveLayout.LandmarksIn(low,{low.x+meters,low.z+meters});
    m_caveMapResolution = resolution;
    m_caveMapDirty = false;
}

void PrototypeWorld::DrawCaveMap()
{
    const bool secondFloor = m_caveFloor == CaveFloor::SecondFloor;
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::clamp)((std::min)(w/1200.f,h/820.f),.6f,1.3f);
    const bool wide = w > h + 170.f*u;
    const float top = 88.f*u;
    const float side = (std::min)(w - (wide ? 330.f : 40.f)*u, h - (wide ? 134.f : 218.f)*u);
    if (side < 80.f) return;
    const float left = (w - side - (wide ? 274.f*u : 0.f)) * .5f;
    const float right = left + side, bottom = top + side;
    const float extent = -2.f * m_caveLayout.Origin(), meters = extent / m_caveMapZoom;
    const float limit = (extent - meters) * .5f;
    const auto center = secondFloor ? m_caveMapCenter : CrystalCaveLayout::Point{
        (std::clamp)(m_caveMapCenter.x,-limit,limit),(std::clamp)(m_caveMapCenter.z,-limit,limit)};
    if (m_caveMapDirty) BuildCaveMap(center,meters);
    const float pixelsPerMeter = side / meters, sample = side / m_caveMapResolution;
    const auto project = [&](float x, float z) -> Point {
        return {left + side*.5f + (x-center.x)*pixelsPerMeter,top + side*.5f + (z-center.z)*pixelsPerMeter};
    };
    const auto inside = [&](Point p, float margin) {
        return p.x >= left+margin && p.x <= right-margin && p.y >= top+margin && p.y <= bottom-margin;
    };
    const auto visible = [&](CrystalCaveLayout::Point position) {
        return !secondFloor || SecondFloorExplored(position.x,position.z);
    };
    constexpr Color ink{.84f,.88f,.87f,1}, muted{.54f,.64f,.67f,1}, brass{.92f,.72f,.39f,1};
    constexpr Color ally{.53f,.93f,.77f,1}, neutral{.75f,.79f,.81f,1}, portal{.39f,.78f,1,1};
    constexpr Color trail{.57f,.47f,.30f,1}, fog{.042f,.06f,.072f,1}, rock{.15f,.16f,.18f,1};
    constexpr Color firstFloorColors[] = {{.40f,.49f,.62f,1},{.32f,.51f,.44f,1},{.49f,.43f,.36f,1},
                                          {.45f,.39f,.55f,1},{.36f,.48f,.57f,1}};
    constexpr float groundShades[] = {.31f,.53f,.69f};
    const auto palette = secondFloor ? SecondFloorMapColors : firstFloorColors;
    m_renderer.Rect(0,0,w,h,{.018f,.025f,.034f,1});
    const auto region = static_cast<size_t>(CrystalCaveLayout::SecondFloorRegion({m_player.x,m_player.z}));
    const std::wstring title = secondFloor ? std::wstring(L"미궁 2층  ·  ") + SecondFloorNames[region] : L"미궁 1층  ·  수정동굴";
    m_renderer.Text(left,19*u,title,ink,25*u,w-left-15*u);
    m_renderer.Text(left,50*u,L"M / Esc 닫기   ·   휠 / − + 확대·축소   ·   WASD 지도 이동   ·   Space 현재 위치",
                    muted,13*u,w-left-15*u);
    const float rim = 13.f*u;
    UiAssets::Draw(m_renderer,UiAssets::Asset::ui_map_frame,left-rim,top-rim,side+2*rim,side+2*rim,u);
    m_renderer.Rect(left,top,side,side,fog);
    for (const auto &span : m_caveMapSpans)
    {
        const int surface = span.terrain % 4;
        const Color ground = span.terrain == MapRock ? rock :
            surface == 3 ? trail : Tint(palette[span.terrain / 4],groundShades[surface]);
        m_renderer.Rect(left + span.x*sample,top + span.z*sample,span.length*sample,sample,ground);
    }

    constexpr int scaleChoices[] = {10,20,25,50,100,200,250,500};
    const int gridMeters = *std::lower_bound(std::begin(scaleChoices),std::end(scaleChoices)-1,meters/7.f);
    const float grid = static_cast<float>(gridMeters);
    const float lowX = center.x-meters*.5f, lowZ = center.z-meters*.5f;
    const Color gridColor{.72f,.82f,.83f,.14f};
    for (float x = std::ceil(lowX/grid)*grid; x < lowX+meters; x+=grid)
    {
        const float screenX = project(x,center.z).x;
        m_renderer.Line({screenX,top},{screenX,bottom},1.f,gridColor);
    }
    for (float z = std::ceil(lowZ/grid)*grid; z < lowZ+meters; z+=grid)
    {
        const float screenY = project(center.x,z).y;
        m_renderer.Line({left,screenY},{right,screenY},1.f,gridColor);
    }
    const float scaleY = bottom + 24.f*u, scaleRight = left + grid*pixelsPerMeter;
    m_renderer.Line({left,scaleY},{scaleRight,scaleY},1.5f*u,muted);
    for (float x : {left,scaleRight})
        m_renderer.Line({x,scaleY-4*u},{x,scaleY+4*u},1.5f*u,muted);
    m_renderer.Text(scaleRight+8*u,scaleY-8*u,std::to_wstring(gridMeters)+L" m",muted,13*u,90*u);

    const auto diamond = [&](Point p, float radius, Color color) {
        m_renderer.Polygon({{p.x,p.y-radius},{p.x+radius,p.y},{p.x,p.y+radius},{p.x-radius,p.y}},color);
    };
    std::wstring hovered;
    float hoverDistance = 13.f*u;
    const auto hover = [&](Point p, const std::wstring &label) {
        if (!m_pointerValid) return;
        const float distance = std::hypot(p.x-m_pointerX,p.y-m_pointerY);
        if (distance < hoverDistance)
        {
            hoverDistance = distance;
            hovered = label;
        }
    };
    const auto markerLabel = [&](Point p, const std::wstring &label, Color color) {
        const float labelWidth = (std::min)(175.f*u,side-12*u);
        const float labelX = (std::clamp)(p.x+9*u,left+6*u,right-labelWidth-6*u);
        const float labelY = (std::clamp)(p.y-8*u,top+4*u,bottom-19*u);
        m_renderer.Text(labelX+1,labelY+1,label,{.02f,.027f,.034f,1},12*u,labelWidth);
        m_renderer.Text(labelX,labelY,label,color,12*u,labelWidth);
    };
    for (const auto &landmark : m_caveMapLandmarks)
    {
        const Point p = project(landmark.position.x,landmark.position.z);
        if (!inside(p,7*u) || !visible(landmark.position)) continue;
        const float r = (std::clamp)(landmark.radius*pixelsPerMeter,2.f*u,7.f*u);
        switch (landmark.kind)
        {
        case CrystalCaveLayout::LandmarkKind::Tree:
            m_renderer.Polygon({{p.x,p.y-r},{p.x+r,p.y+r},{p.x-r,p.y+r}},{.15f,.25f,.17f,1});
            break;
        case CrystalCaveLayout::LandmarkKind::Pool:
            m_renderer.Ellipse(p,r,r*.68f,{.22f,.56f,.69f,1});
            break;
        case CrystalCaveLayout::LandmarkKind::Boulder:
            diamond(p,r,{.53f,.54f,.53f,1});
            break;
        case CrystalCaveLayout::LandmarkKind::Ruin:
            m_renderer.Rect(p.x-r,p.y-r,r*2,r*2,{.63f,.56f,.46f,1});
            m_renderer.Rect(p.x-r*.45f,p.y-r*.45f,r*.9f,r*.9f,fog);
            break;
        }
    }
    if (secondFloor)
        for (size_t i=0; i<std::size(SecondFloorCrossings); ++i)
        {
            const auto location = SecondFloorCrossings[i];
            const Point p = project(location.x,location.z);
            if (!visible(location) || !inside(p,8*u)) continue;
            diamond(p,4*u,brass);
            markerLabel(p,SecondFloorCrossingNames[i],ink);
        }
    if (!secondFloor)
    {
        const Point monument = project(0,0);
        if (inside(monument,8*u))
        {
            diamond(monument,5*u,ink);
            markerLabel(monument,L"중앙 기념비",ink);
        }
    }

    const bool descentOpen = LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes);
    for (size_t i=0; i<m_caveLayout.Portals().size(); ++i)
    {
        if (secondFloor && !m_secondFloorKnownPortals[i]) continue;
        const auto location = m_caveLayout.Portals()[i];
        const Point p = project(location.x,location.z);
        if (!inside(p,8*u)) continue;
        const bool closed = secondFloor && !descentOpen;
        const Color tint = closed ? muted : portal;
        diamond(p,7*u,tint);
        diamond(p,4*u,fog);
        const std::wstring text = secondFloor ? std::wstring(SecondFloorNames[i]) +
            (closed ? L" 하행 포털 (닫힘)" : L" 하행 포털") : PortalNames[i];
        markerLabel(p,text,tint);
        hover(p,text);
    }
    for (const auto &npc : m_caveExplorers)
    {
        const auto position = CrystalCaveLayout::Point{npc.position.x,npc.position.z};
        const Point p = project(position.x,position.z);
        const bool companion = npc.guildPartySlot || npc.profile.identity == m_night.identity;
        if (npc.hp<=0 || !inside(p,8*u) || (!companion && !visible(position))) continue;
        if (companion)
        {
            diamond(p,6*u,fog);
            diamond(p,4.5f*u,ally);
        }
        else
            m_renderer.Ellipse(p,2.8f*u,2.8f*u,neutral);
        hover(p,npc.profile.name + (companion ? (npc.guildPartySlot ? L" · 파티원" : L" · 밤친구") : L" · 탐험가"));
    }
    const Point player = project(m_player.x,m_player.z);
    if (inside(player,11*u))
    {
        const float x = std::sin(m_facing), y = std::cos(m_facing);
        m_renderer.Ellipse(player,10*u,10*u,fog);
        m_renderer.Polygon({{player.x+x*9*u,player.y+y*9*u},
                             {player.x+(-x-y*.7f)*6*u,player.y+(-y+x*.7f)*6*u},
                             {player.x-x*3*u,player.y-y*3*u},
                             {player.x+(-x+y*.7f)*6*u,player.y+(-y-x*.7f)*6*u}},brass);
        hover(player,L"현재 위치");
    }

    const Point north{right-27*u,top+37*u};
    m_renderer.Ellipse(north,17*u,17*u,{.027f,.04f,.052f,.93f});
    m_renderer.Polygon({{north.x,north.y-10*u},{north.x-5*u,north.y+6*u},{north.x,north.y+3*u},
                       {north.x+5*u,north.y+6*u}},brass);
    m_renderer.Text(north.x-5*u,north.y-34*u,L"N",ink,12*u,15*u);

    const float keyX = wide ? right+26*u : left, keyY = wide ? top+12*u : bottom+45*u;
    if (wide)
    {
        const float panel = 235*u;
        UiAssets::Draw(m_renderer,UiAssets::Asset::ui_hud_status_panel,keyX-9*u,top-4*u,panel,330.f*u,u);
        m_renderer.Text(keyX+8*u,keyY,L"지도 범례",brass,18*u,panel-30*u);
    }
    struct MapKey { const wchar_t *text; Color color; };
    const MapKey keys[] = {{L"현재 위치",brass},{L"동행 NPC",ally},{L"탐험가",neutral},{L"포털",portal},
                           {L"길",trail},{L"미탐사",muted}};
    const size_t count = secondFloor ? std::size(keys) : 4;
    const float keyStart = keyY + (wide ? 38.f*u : 0.f);
    for (size_t i=0; i<count; ++i)
    {
        const float x = keyX+8*u + (wide ? 0.f : static_cast<float>(i%3)*side/3.f);
        const float y = keyStart+(wide ? static_cast<float>(i) : static_cast<float>(i/3))*24*u;
        diamond({x+6*u,y+7*u},4*u,i==5 ? fog : keys[i].color);
        if (i==5) m_renderer.Line({x+2*u,y+11*u},{x+10*u,y+11*u},1*u,muted);
        m_renderer.Text(x+18*u,y,keys[i].text,ink,13*u,wide ? 175*u : side/3.f-25*u);
    }
    const wchar_t *firstFloorNames[] = {L"중앙 혼합권역", L"북쪽 고블린", L"서쪽 노움", L"남쪽 구울", L"동쪽 칼날 늑대"};
    const auto names = secondFloor ? SecondFloorNames : firstFloorNames;
    const size_t regions = secondFloor ? std::size(SecondFloorNames) : std::size(firstFloorNames);
    const float legendColumn = side / static_cast<float>(regions);
    for (size_t i=0; i<regions; ++i)
    {
        const float x = keyX+8*u+(wide ? 0.f : static_cast<float>(i)*legendColumn);
        const float y = wide ? keyStart+(static_cast<float>(count)*24.f+12.f+static_cast<float>(i)*22.f)*u : keyStart+49*u;
        m_renderer.Rect(x,y+3*u,8*u,8*u,palette[i]);
        m_renderer.Text(x+14*u,y,names[i],muted,12*u,wide ? 175*u : legendColumn-20*u);
    }

    if (!hovered.empty())
    {
        const float width = (std::min)(246.f*u,side-14*u);
        const float x = (std::clamp)(m_pointerX+12*u,left+4*u,right-width-4*u);
        const float y = (std::clamp)(m_pointerY+12*u,top+4*u,bottom-32*u);
        m_renderer.Rect(x,y,width,26*u,{.021f,.04f,.054f,.97f});
        m_renderer.Text(x+8*u,y+5*u,hovered,ink,13*u,width-16*u);
    }
}
