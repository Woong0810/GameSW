#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <unordered_map>

namespace
{
float Distance(ActorVector a, ActorVector b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

const wchar_t *ActivityName(NpcActivity activity)
{
    switch (activity)
    {
    case NpcActivity::Home:
        return L"생활 거점 대기";

    case NpcActivity::Work:
        return L"일터 활동";

    case NpcActivity::Rest:
        return L"휴식";

    case NpcActivity::Travelling:
        return L"거리 이동";
    case NpcActivity::Browsing:
        return L"시설 방문";
    case NpcActivity::Chatting:
        return L"잡담 중";

    default:
        return L"경로 없음";
    }
}

const wchar_t *ActionName(const NpcState &npc)
{
    if (npc.yielding && npc.moving)
        return L"비켜가는 중";

    if (npc.waiting)
        return L"통행 대기";

    if (npc.autonomous && npc.activity == NpcActivity::Browsing)
        return NpcVisitName(npc.visiting);

    if (npc.activity == NpcActivity::Work)
        return NpcOccupationDetails(npc.occupation).workAction;

    return ActivityName(npc.activity);
}

int Pose(const NpcState &npc)
{
    if (npc.moving)
        return std::sin(npc.stride) >= 0 ? 1 : 2;

    if (npc.waiting || npc.yielding)
        return 0;

    if (npc.activity == NpcActivity::Chatting || npc.activity == NpcActivity::Browsing ||
        (npc.activity == NpcActivity::Work && npc.occupation != NpcOccupation::None))
    {
        const float phase = std::fmod(npc.actionTime + static_cast<float>(npc.actor % 7) * .37f, 3.f);
        return phase < 1.1f ? 3 : 0;
    }

    return 0;
}
}

void PrototypeWorld::BuildBlockNpcs(size_t index)
{
    if (m_npcBlocks.size() < m_worldChunks.size())
        m_npcBlocks.resize(m_worldChunks.size());
    auto &graph = m_npcBlocks[index].graph;

    if (!graph.empty())
        return;

    const auto &chunk = m_worldChunks[index];
    const auto &lot = m_planLots[chunk.lot];
    const std::vector<V> polygon(lot.boundary.begin(), lot.boundary.end());
    std::vector<Road> roads;

    for (size_t r = 0; r < m_roads.size(); ++r)
        if (r < m_mainRoadCount || r >= chunk.generatedRoadBegin)
            roads.push_back(m_roads[r]);
    std::vector<Obstacle> obstacles;
    float reachX = 0, reachZ = 0;

    for (const V p : lot.boundary)
    {
        reachX = (std::max)(reachX, std::abs(p.x - lot.center.x));
        reachZ = (std::max)(reachZ, std::abs(p.z - lot.center.z));
    }

    for (const auto &obstacle : m_obstacles)
        if (std::abs(obstacle.base.x - lot.center.x) < reachX + std::hypot(obstacle.width, obstacle.depth) &&
            std::abs(obstacle.base.z - lot.center.z) < reachZ + std::hypot(obstacle.width, obstacle.depth))
            obstacles.push_back(obstacle);
    const auto clear = [&](ActorVector p, bool requireRoad = true) {
        if (!Inside(polygon, p.x, p.z))
            return false;

        bool onRoad = false;

        for (const auto &road : roads)
        {
            const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, l2 = dx * dx + dz * dz;
            const float t =
                l2 > .0001f ? (std::clamp)(((p.x - road.a.x) * dx + (p.z - road.a.z) * dz) / l2, 0.f, 1.f) : 0;

            if (std::hypot(p.x - road.a.x - dx * t, p.z - road.a.z - dz * t) <=
                road.width * .5f - NpcCollision::NavigationRadius - .05f)
            {
                onRoad = true;
                break;
            }
        }

        if (requireRoad && !onRoad)
            return false;

        // Fixed posts may occupy a courtyard, but their whole body must remain inside the parcel.
        if (!requireRoad)
            for (size_t edge = 0; edge < polygon.size(); ++edge)
            {
                const auto a = polygon[edge], b = polygon[(edge + 1) % polygon.size()];
                const float dx = b.x - a.x, dz = b.z - a.z, length2 = dx * dx + dz * dz;
                const float t = length2 > .0001f
                    ? (std::clamp)(((p.x - a.x) * dx + (p.z - a.z) * dz) / length2, 0.f, 1.f) : 0;
                if (std::hypot(p.x - a.x - dx * t, p.z - a.z - dz * t) < NpcCollision::PostRadius + .05f)
                    return false;
            }

        for (const auto &obstacle : obstacles)
        {
            if (!obstacle.enabled)
                continue;

            const float c = std::cos(obstacle.angle), s = std::sin(obstacle.angle);
            const float dx = p.x - obstacle.base.x, dz = p.z - obstacle.base.z;

            const float radius = requireRoad ? NpcCollision::NavigationRadius : NpcCollision::PostRadius;
            if (std::abs(dx * c + dz * s) < obstacle.width * .5f + radius + .05f &&
                std::abs(-dx * s + dz * c) < obstacle.depth * .5f + radius + .05f)
                return false;
        }

        return true;
    };

    // Offset lanes keep pedestrians away from the middle of broad carriage roads.
    for (const auto &road : roads)
    {
        const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, length = std::hypot(dx, dz);

        if (length < .1f)
            continue;

        const int samples = static_cast<int>(std::ceil(length / 2.5f));

        for (int i = 0; i <= samples && graph.size() < 1000; ++i)
            for (float side : {-1.f, 1.f})
            {
                if (graph.size() >= 1000)
                    break;

                const float offset =
                    road.width > 5 ? road.width * .5f - 1.1f
                    : road.width > 3.2f
                        ? road.width * .5f - .9f
                        : (std::max)(0.f, (std::min)(.3f, road.width * .5f - NpcCollision::NavigationRadius - .1f));
                const float t = static_cast<float>(i) / samples;
                const ActorVector p = {road.a.x + dx * t - dz / length * offset * side, .04f,
                                       road.a.z + dz * t + dx / length * offset * side};

                if (!clear(p))
                    continue;

                bool duplicate = false;

                for (const auto &node : graph)
                    if (Distance(p, node.position) < .65f)
                    {
                        duplicate = true;
                        break;
                    }

                if (!duplicate)
                    graph.push_back({p, {}});
            }
    }

    const auto cell = [](int x, int z) -> std::uint64_t {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) | static_cast<std::uint32_t>(z);
    };
    std::unordered_map<std::uint64_t, std::vector<size_t>> buckets;

    for (size_t i = 0; i < graph.size(); ++i)
    {
        const auto p = graph[i].position;
        const int x = static_cast<int>(std::floor(p.x / 4)), z = static_cast<int>(std::floor(p.z / 4));

        for (int ox = -1; ox <= 1; ++ox)
            for (int oz = -1; oz <= 1; ++oz)
            {
                const auto found = buckets.find(cell(x + ox, z + oz));

                if (found == buckets.end())
                    continue;

                for (size_t j : found->second)
                {
                    const auto q = graph[j].position;
                    const float length = Distance(p, q);

                    if (length > 3.8f)
                        continue;

                    bool walkable = true;
                    const int steps = static_cast<int>(std::ceil(length / .25f));

                    for (int step = 1; step < steps; ++step)
                    {
                        const float t = static_cast<float>(step) / steps;

                        if (!clear({p.x + (q.x - p.x) * t, .04f, p.z + (q.z - p.z) * t}))
                        {
                            walkable = false;
                            break;
                        }
                    }

                    if (walkable)
                    {
                        graph[i].neighbors.push_back(j);
                        graph[j].neighbors.push_back(i);
                    }
                }
            }

        buckets[cell(x, z)].push_back(i);
    }

    // Restrict destinations to one connected component. Never teleport across a broken path.
    std::vector<bool> visited(graph.size(), false);
    std::vector<size_t> component;

    for (size_t start = 0; start < graph.size(); ++start)
        if (!visited[start])
        {
            std::vector<size_t> found = {start};
            visited[start] = true;

            for (size_t i = 0; i < found.size(); ++i)
                for (size_t next : graph[found[i]].neighbors)
                    if (!visited[next])
                    {
                        visited[next] = true;
                        found.push_back(next);
                    }

            if (found.size() > component.size())
                component = std::move(found);
        }

    if (component.size() < 12)
    {
        std::cout << "[NPC] block=" << chunk.lot + 1 << " no sufficiently connected pedestrian route\n";
        return;
    }
    auto &block = m_npcBlocks[index];
    block.streets = component;
    block.roads = roads;
    block.boundary = polygon;

    std::array<std::vector<size_t>, static_cast<size_t>(NpcWorkplace::Count)> workplaces;
    struct ServiceBuilding
    {
        size_t instance;
        BuildingEntrance entrance;
        ActorId actor;
    };
    std::array<std::vector<ServiceBuilding>, static_cast<size_t>(NpcWorkplace::Count)> serviceBuildings;
    std::vector<BuildingEntrance> entrances;
    const auto poolFor = [&](NpcWorkplace workplace) -> std::vector<size_t> & {
        return workplaces[static_cast<size_t>(workplace)];
    };
    const auto append = [](std::vector<size_t> &pool, size_t node) {
        if (std::find(pool.begin(), pool.end(), node) == pool.end())
            pool.push_back(node);
    };

    for (size_t i = chunk.instanceBegin; i < chunk.instanceEnd; ++i)
    {
        const auto &instance = m_buildingInstances[i];
        const auto &p = instance.placement;

        if (p.model.prop != InteriorProp::None)
            continue;

        const auto entrance = m_buildingLibrary.GetEntrance(p);
        if (entrance.halfWidth > 0)
            entrances.push_back(entrance);

        const float offset = -p.model.side * (4 * p.scale.x + 2);
        const ActorVector door = {p.position.x + offset * std::cos(p.angle), .04f,
                                  p.position.z + offset * std::sin(p.angle)};
        size_t nearest = component[0];
        float best = 18;
        bool found = false;

        for (size_t node : component)
        {
            const float d = Distance(door, graph[node].position);

            if (d < best)
            {
                best = d;
                nearest = node;
                found = true;
            }
        }

        if (!found)
            continue;

        const auto registerService = [&](NpcWorkplace workplace) {
            append(poolFor(workplace), nearest);
            if (block.visits.size() < 128 && entrance.halfWidth > 0 &&
                Distance({entrance.position.x, entrance.position.y, entrance.position.z}, graph[nearest].position) <= 6)
                block.visits.push_back({nearest, workplace, m_faces[instance.faceBegin].actor,
                                        {entrance.position.x, entrance.position.y, entrance.position.z}});
            if (entrance.halfWidth > 0)
                serviceBuildings[static_cast<size_t>(workplace)].push_back(
                    {i, entrance, m_faces[instance.faceBegin].actor});
        };
        switch (p.use)
        {
        case BuildingUse::Residence:
            break;
        case BuildingUse::Inn:
            registerService(NpcWorkplace::Inn);
            break;
        case BuildingUse::Shop:
        case BuildingUse::Wholesale:
            registerService(NpcWorkplace::Shop);
            append(poolFor(NpcWorkplace::SupplyPoint), nearest);
            break;
        case BuildingUse::Workshop:
            registerService(NpcWorkplace::Workshop);
            append(poolFor(NpcWorkplace::SupplyPoint), nearest);
            break;
        case BuildingUse::Administration:
            registerService(NpcWorkplace::Administration);
            break;
        case BuildingUse::Temple:
            registerService(NpcWorkplace::Temple);
            break;
        case BuildingUse::MageTower:
            registerService(NpcWorkplace::MageTower);
            break;
        case BuildingUse::GuildWing:
        case BuildingUse::GuildBranch:
            registerService(NpcWorkplace::Guild);
            append(poolFor(NpcWorkplace::SupplyPoint), nearest);
            break;
        default:
            break; // Fixed exchange/transport staff retain their existing services.
        }
    }
    // Explorers may prepare at a public meeting point in blocks without supply shops.
    if (poolFor(NpcWorkplace::SupplyPoint).empty())
        poolFor(NpcWorkplace::SupplyPoint) = component;
    poolFor(NpcWorkplace::PublicSpace) = component; // Public outings do not require an employer.

    std::vector<NpcOccupation> serviceJobs;
    for (size_t job = 0; job < static_cast<size_t>(NpcOccupation::Count); ++job)
    {
        const auto occupation = static_cast<NpcOccupation>(job);
        if (NpcOccupationIsStationary(occupation) && !poolFor(NpcOccupationDetails(occupation).workplace).empty())
            serviceJobs.push_back(occupation);
    }
    const size_t capacity = m_activeDistrict == 7 && chunk.lot == 11
                                ? NpcCrowd::PlazaCapacity : NpcCrowd::BlockCapacity;
    const auto population = PlanNpcPopulation(capacity, !serviceJobs.empty(), !poolFor(NpcWorkplace::MageTower).empty());

    // Fixed services are bound to actual doors/courtyards, never to a nearby road sample.
    const auto postClear = [&](ActorVector p) {
        if (!clear(p, false))
            return false;
        for (const auto &road : roads)
        {
            const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, l2 = dx * dx + dz * dz;
            const float t = l2 > .0001f
                ? (std::clamp)(((p.x - road.a.x) * dx + (p.z - road.a.z) * dz) / l2, 0.f, 1.f) : 0;
            if (std::hypot(p.x - road.a.x - dx * t, p.z - road.a.z - dz * t) <
                road.width * .5f + NpcCollision::PostRadius + .05f)
                return false; // Keep the whole through-road clear, including crossings and narrow lanes.
        }
        for (const auto &entrance : entrances)
        {
            const float dx = p.x - entrance.position.x, dz = p.z - entrance.position.z;
            const auto n = entrance.outward;
            const float forward = dx * n.x + dz * n.z, side = -dx * n.z + dz * n.x;
            if (forward > -NpcCollision::PostRadius && forward < 3 + NpcCollision::PostRadius &&
                std::abs(side) < entrance.halfWidth + NpcCollision::PostRadius + .5f)
                return false; // All doors, not just this worker's door, retain an exit corridor.
        }
        return true;
    };

    size_t created = 0, fallbacks = 0, doorPosts = 0, plazaPosts = 0;
    std::vector<size_t> reserved;

    for (size_t i = 0; i < capacity; ++i)
    {
        NpcState npc;
        npc.block = index;
        const size_t seed = chunk.lot * 97 + i * 29 + (i / 8) * 13;
        const bool mageProfession = i < population.mages;
        const bool facility = !mageProfession && i < population.mages + population.facilities;
        const size_t serviceOrdinal = facility ? i - population.mages : 0;
        const bool templeProfession = facility && !poolFor(NpcWorkplace::Temple).empty();
        if (mageProfession)
            npc.occupation = NpcOccupation::Mage; // The only mage slots: one man and one woman at the tower.
        else if (templeProfession)
            npc.occupation = serviceOrdinal < 2 ? NpcOccupation::Priest : NpcOccupation::Paladin;
        else if (facility)
            npc.occupation = serviceJobs[(chunk.lot + serviceOrdinal) % serviceJobs.size()];
        else
            npc.occupation = AmbientNpcOccupation(i - population.mages - population.facilities, population);

        npc.appearance = static_cast<int>((chunk.lot * 3 + i) % 8);
        npc.female = (chunk.lot + i / 8) % 2 != 0;
        npc.outfit = static_cast<int>((chunk.lot + i / 4) % 4);
        if (templeProfession || mageProfession)
        {
            npc.appearance = 0;
            npc.female = (mageProfession ? i : serviceOrdinal) % 2 != 0;
            npc.outfit = 1;
        }
        else if (facility)
        {
            // Select the occupation first, then an eligible appearance. No non-human public staff.
            std::vector<int> appearances;
            for (int appearance = 0; appearance < 8; ++appearance)
            {
                const auto race = appearance < 4 ? static_cast<NpcRace>(appearance) : NpcRace::Beastman;
                if (!NpcOccupationAllowed(race, npc.occupation))
                    continue;
                appearances.push_back(appearance);
                if (npc.occupation == NpcOccupation::Cook && appearance == 5)
                    appearances.push_back(appearance); // Keep the black-bear cook preference.
            }
            if (appearances.empty())
                continue; // A future restricted job must not create an invalid race or divide by zero.
            npc.appearance = appearances[seed % appearances.size()];
        }
        else if (npc.occupation == NpcOccupation::None)
        {
            // Barbarians retain the explorer-only rule. Other races may be unspecified civilian passersby.
            constexpr int civilianAppearances[] = {0, 2, 3, 4, 5, 6, 7};
            npc.appearance = civilianAppearances[seed % (sizeof(civilianAppearances) / sizeof(civilianAppearances[0]))];
        }
        npc.race = npc.appearance < 4 ? static_cast<NpcRace>(npc.appearance) : NpcRace::Beastman;
        if (npc.race == NpcRace::Barbarian)
            npc.outfit = 0; // Dedicated tribal costume; never assign civilian clothing.
        if (npc.race == NpcRace::Beastman)
            npc.tribe = static_cast<BeastTribe>(npc.appearance - 4);
        const auto &profession = NpcOccupationDetails(npc.occupation);
        const bool stationary = NpcOccupationIsStationary(npc.occupation);
        npc.role = profession.role; // Render groups stay 0..2, independently of the job count.
        if (npc.occupation == NpcOccupation::Explorer)
            npc.combatRole = static_cast<NpcCombatRole>(1 + seed % (npc.race == NpcRace::Barbarian ? 2 : 4));
        else if (npc.occupation == NpcOccupation::Paladin)
            npc.combatRole = NpcCombatRole::Guardian; // Profile only; does not add combat AI.
        if (npc.occupation == NpcOccupation::Mage || npc.occupation == NpcOccupation::Alchemist ||
            (npc.occupation == NpcOccupation::Appraiser && seed % 2 == 0))
            npc.training = NpcTraining::Arcane;
        else if (npc.occupation == NpcOccupation::Priest || npc.occupation == NpcOccupation::Paladin)
            npc.training = NpcTraining::Divine;
        npc.speed = 1.25f + static_cast<float>(i % 4) * .1f;
        const int shift = static_cast<int>((chunk.lot * 7 + i * 11) % 36);
        npc.schedule = profession.schedule;
        if (!stationary)
        {
            npc.schedule.leaveHome += shift;
            npc.schedule.leaveWork += shift;
            npc.schedule.returnHome += shift;
        }
        NpcSimulation::ConfigureStreetLife(npc, static_cast<std::uint32_t>(seed + m_activeDistrict * 1009));
        const auto choose = [&](const std::vector<size_t> &pool, size_t destinationSeed) {
            if (pool.empty())
            {
                ++fallbacks;
                return component[destinationSeed % component.size()];
            }

            return pool[destinationSeed % pool.size()];
        };
        if (!stationary)
        {
            const size_t work = choose(poolFor(profession.workplace), i * 31 + 5);
            npc.places = {mageProfession ? work : component[(seed * 17 + i * 31) % component.size()], work, 0};
        }

        // Nearby destinations are valid; do not replace them with an unrelated far-away point.

        // Spread outdoor waiting positions so several households do not share one point.
        bool space = true;
        bool plazaPost = false;
        const size_t reservedBegin = reserved.size();

        const size_t graphBegin = graph.size();
        if (stationary)
        {
            const auto &buildings = serviceBuildings[static_cast<size_t>(profession.workplace)];
            const auto bodies = NpcBodies(true);
            const auto *owner = m_sceneGraph.Find(chunk.actor);
            const auto parent = owner ? owner->WorldTransform() : ActorTransform{};
            bool found = false;
            // Prefer a genuine courtyard; fall back only to the sides of this facility's actual doors.
            for (bool plaza : {true, false})
            {
                for (size_t b = 0; b < buildings.size() && !found; ++b)
                {
                    const auto &building = buildings[(seed + b) % buildings.size()];
                    const auto &placement = m_buildingInstances[building.instance].placement;
                    auto candidates = plaza
                        ? PrototypeBuildingLibrary::PlazaEdgePositions(placement, NpcCollision::PostRadius)
                        : PrototypeBuildingLibrary::EntranceSidePositions(building.entrance, NpcCollision::PostRadius);
                    const ActorVector door = {building.entrance.position.x, building.entrance.position.y,
                                              building.entrance.position.z};
                    std::stable_sort(candidates.begin(), candidates.end(), [&](V a, V b) {
                        return Distance({a.x, a.y, a.z}, door) < Distance({b.x, b.y, b.z}, door);
                    });
                    for (const auto candidate : candidates)
                    {
                        const ActorVector p = {candidate.x, candidate.y, candidate.z};
                        if (!postClear(p))
                            continue;
                        bool free = true;
                        for (size_t used : reserved)
                            if (Distance(p, graph[used].position) < 2 * NpcCollision::PostRadius + .1f)
                                free = false;
                        const auto world = parent.Apply(p);
                        if (!free || NpcCollision::Blocker(0, world, world, NpcCollision::PostRadius * parent.scale,
                                                          NpcHeight(npc.appearance) * parent.scale, bodies))
                            continue;
                        auto facing = building.entrance.outward;
                        if (plaza)
                        {
                            // Face into the court, leaving space to approach for F interaction.
                            BuildingVector center = {};
                            for (const auto corner : placement.servicePlaza)
                            {
                                center.x += corner.x * .25f;
                                center.z += corner.z * .25f;
                            }
                            const float c = std::cos(placement.angle), s = std::sin(placement.angle);
                            const float x = center.x * placement.scale.x, z = center.z * placement.scale.z;
                            facing = {placement.position.x + x * c - z * s - p.x, 0,
                                      placement.position.z + x * s + z * c - p.z};
                            const float length = std::hypot(facing.x, facing.z);
                            facing.x /= length;
                            facing.z /= length;
                        }
                        // A clear standing post alone is insufficient if the customer cannot stand in front.
                        for (float step : {.35f, .7f, 1.05f, 1.4f})
                            if (!clear({p.x + facing.x * step, p.y, p.z + facing.z * step}, false))
                                free = false;
                        if (!free)
                            continue;
                        const size_t node = graph.size();
                        graph.push_back({p, {}}); // Isolated post: never add a roaming destination/path edge.
                        npc.places.fill(node);
                        npc.yaw = -std::atan2(facing.x, facing.z);
                        npc.workplaceActor = building.actor;
                        plazaPost = plaza;
                        reserved.push_back(node);
                        found = true;
                        break;
                    }
                }
                if (found)
                    break;
            }
            space = found;
        }
        for (size_t place = 0; !stationary && place < 1; ++place)
        {
            size_t selected = graph.size();
            float best = 1.e30f;

            for (size_t node : component)
            {
                bool free = true;

                for (size_t used : reserved)
                    if (Distance(graph[node].position, graph[used].position) < NpcCollision::Radius + .1f +
                        (graph[used].neighbors.empty() ? NpcCollision::PostRadius : NpcCollision::Radius))
                    {
                        free = false;
                        break;
                    }

                float distance = Distance(graph[node].position, graph[npc.places[place]].position);

                if (free && distance < best)
                {
                    best = distance;
                    selected = node;
                }
            }

            if (selected == graph.size() || (place == 1 && best > 8))
            {
                space = false;
                break;
            }

            if (best > 8)
                ++fallbacks;
            npc.places[place] = selected;
            reserved.push_back(selected);
        }

        if (!space)
        {
            reserved.resize(reservedBegin);
            continue; // Another job/home may still fit; do not relocate this worker far from the facility.
        }

        npc.actor = m_sceneGraph.Create(
            "NPC block " + std::to_string(chunk.lot + 1) + " person " + std::to_string(i + 1), chunk.actor);
        NpcSimulation::Settle(npc, graph, stationary ? 1 : 0);
        if (!stationary)
        {
            npc.goalNode = npc.node;
            npc.activity = NpcActivity::Rest; // Start dispersed on the streets, never wait for an outing hour.
        }
        const auto *owner = m_sceneGraph.Find(chunk.actor);
        const auto parent = owner ? owner->WorldTransform() : ActorTransform{};
        const auto bodies = NpcBodies(true);
        const auto p = parent.Apply(npc.position);

        if (NpcCollision::Blocker(npc.actor, p, p,
                                  (stationary ? NpcCollision::PostRadius : NpcCollision::Radius) * parent.scale,
                                  NpcHeight(npc.appearance) * parent.scale, bodies))
        {
            m_sceneGraph.Remove(npc.actor);
            reserved.resize(reservedBegin);
            graph.resize(graphBegin); // Discard a rejected isolated fixed post; moving nodes are unchanged.
            continue;
        }

        m_sceneGraph.SetLocalTransform(npc.actor, {npc.position, npc.yaw, 1});
        m_npcs.push_back(std::move(npc));
        if (stationary)
            ++(plazaPost ? plazaPosts : doorPosts);
        ++created;
    }

    std::array<size_t, 4> actual{}; // Passerby, explorer, mage, fixed facility NPC.
    for (const auto &npc : m_npcs)
    {
        if (npc.block != index)
            continue;
        ++actual[npc.occupation == NpcOccupation::None ? 0 : npc.occupation == NpcOccupation::Explorer ? 1 :
                 npc.occupation == NpcOccupation::Mage ? 2 : 3];
        for (int pose = 0; pose < 4; ++pose)
        {
            const BuildingModelKey key = {1, 0, InteriorProp::None, static_cast<int>(npc.role), pose,
                                          npc.appearance, npc.female, npc.outfit};
            m_renderer.PrepareBuildingModel(PrototypeBuildingLibrary::ModelIndex(key), m_buildingLibrary.Get(key));
        }
    }

    m_sceneGraph.Update();
    std::cout << "[NPC] block=" << chunk.lot + 1 << " population=" << created << " nav nodes=" << graph.size()
              << " connected=" << component.size() << " public-point fallbacks=" << fallbacks
              << " passersby=" << actual[0] << " explorers=" << actual[1] << " mages=" << actual[2]
              << " facilities=" << actual[3] << " door-posts=" << doorPosts << " plaza-posts=" << plazaPosts << '\n';
}

void PrototypeWorld::SkipNpcTime()
{
    if (m_districtWorld)
        m_gameMinutes += 240;
}

void PrototypeWorld::DrawNpcs()
{
    m_visibleNpcs = 0;
    const float scale = Scale(), w = static_cast<float>(m_renderer.Width()),
                h = static_cast<float>(m_renderer.Height());

    for (const auto &npc : m_npcs)
    {
        const auto *actor = m_sceneGraph.Find(npc.actor);

        if (!actor || !actor->Active() || !m_worldChunks[npc.block].active)
            continue;

        const auto &transform = actor->WorldTransform();
        const V center = {transform.position.x, transform.position.y, transform.position.z};
        const Point screen = Project(center);
        const float margin = 3 * scale * transform.scale;

        if (screen.x < -margin || screen.x > w + margin || screen.y < -margin || screen.y > h + margin)
            continue;

        ++m_visibleNpcs;
        const BuildingPlacement placement = {
            {1, 0, InteriorProp::None, static_cast<int>(npc.role), npc.actor == m_dialogueNpc ? 0 : Pose(npc),
             npc.appearance, npc.female, npc.outfit},
            center,
            transform.yaw,
            {transform.scale, transform.scale, transform.scale}};

        if (m_renderer.QueueBuildingInstance(placement, 1))
            continue;

        // F9-key and unavailable GPU instancing retain the same immutable mesh and depth.
        for (const auto &face : m_buildingLibrary.Get(placement.model).faces)
        {
            Point points[3];
            float depths[3];

            for (size_t i = 0; i < 3; ++i)
            {
                const auto p = face.vertices[i];
                const auto world = transform.Apply({p.x, p.y, p.z});
                const auto v = View({world.x, world.y, world.z});
                points[i] = {w * .5f + v.x * scale, h * .5f + v.y * scale};
                depths[i] = -v.z / 1200.f;
            }

            m_renderer.DepthTriangle(points[0], points[1], points[2], depths[0], depths[1], depths[2], face.color);
        }
    }
}

void PrototypeWorld::DrawNpcHud()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const int minute = static_cast<int>(std::fmod(m_gameMinutes, 1440.0));
    const auto two = [](int value) { return (value < 10 ? L"0" : L"") + std::to_wstring(value); };
    const std::wstring text = L"생활 시간 " + two(minute / 60) + L":" + two(minute % 60) +
                              (m_npcPaused ? L" · 정지" : L" · 진행") + L" | NPC " + std::to_wstring(m_visibleNpcs) +
                              L"/" + std::to_wstring(m_npcs.size()) + L" · 통행 대기 " +
                              std::to_wstring(WaitingNpcCount()) + L" | M +4시간 · X NPC 행동 정지";
    m_renderer.Rect(20 * u, 100 * u, w - 40 * u, 28 * u, {.04f, .06f, .08f, .9f});
    m_renderer.Text(36 * u, 104 * u, text, {.9f, .85f, .7f, 1}, 13 * u, w - 72 * u);

    // Fixed templates, no generated dialogue/network calls; at most six visible bubbles.
    if (m_zoom > 3)
    {
        size_t bubbles = 0;
        for (const auto &npc : m_npcs)
        {
            if (npc.activity != NpcActivity::Chatting || npc.actor == m_dialogueNpc ||
                !m_worldChunks[npc.block].active)
                continue;
            const auto *actor = m_sceneGraph.Find(npc.actor);
            if (!actor || !actor->Active())
                continue;
            const auto world = actor->WorldTransform().Apply({0, NpcHeight(npc.appearance) + .45f, 0});
            const auto p = Project({world.x, world.y, world.z});
            if (p.x < 120 * u || p.x > w - 120 * u || p.y < 160 * u || p.y > h - 150 * u)
                continue;
            m_renderer.Rect(p.x - 110 * u, p.y, 220 * u, 23 * u, {.05f, .06f, .07f, .9f});
            m_renderer.Text(p.x - 104 * u, p.y + 3 * u, NpcSocialLine(npc), {.95f, .92f, .82f, 1}, 12 * u, 208 * u);
            if (++bubbles == 6)
                break;
        }
    }

    if (m_labels && m_zoom > 3)
    {
        size_t count = 0;

        for (const auto &npc : m_npcs)
        {
            const auto *actor = m_sceneGraph.Find(npc.actor);

            if (!actor || !actor->Active() || !m_worldChunks[npc.block].active)
                continue;

            const auto world = actor->WorldTransform().Apply({0, NpcHeight(npc.appearance) + .2f, 0});
            const auto p = Project({world.x, world.y, world.z});

            if (p.x < 80 * u || p.x > w - 80 * u || p.y < 155 * u || p.y > h - 130 * u)
                continue;

            m_renderer.Text(p.x - 55 * u, p.y, std::wstring(NpcAncestryName(npc.appearance)) + L" " +
                                                 NpcOccupationDetails(npc.occupation).name + L" · " + ActionName(npc),
                            {.93f, .85f, .65f, 1}, 12 * u, 270 * u);

            if (++count == 6)
                break;
        }
    }
}
