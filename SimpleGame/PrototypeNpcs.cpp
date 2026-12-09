#include "stdafx.h"
#include "PrototypeWorld.h"
#include "TownHospitality.h"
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
    if (npc.socialPartner)
        return npc.passingChat ? L"이동 중 인사" : L"잡담 중";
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

    RegisterMonitoredServices(index);

    const auto &chunk = m_worldChunks[index];
    const auto &lot = m_planLots[index];
    const std::vector<V> polygon(lot.boundary.begin(), lot.boundary.end());
    auto &block = m_npcBlocks[index];
    std::vector<NpcWalkArea> paving;
    for (size_t f = chunk.faceBegin; f + 1 < chunk.faceEnd; ++f)
    {
        if (!m_faces[f].walkablePaving || !m_faces[f + 1].walkablePaving ||
            m_faces[f].actor != m_faces[f + 1].actor)
            continue;
        // PaveStudy emits Quad(a,b,c,d) as (a,b,c),(a,c,d). Metadata follows its transformed faces.
        const auto a = m_faces[f].vertices[0], b = m_faces[f].vertices[1], d = m_faces[f + 1].vertices[2];
        paving.push_back({{a.x, a.y, a.z}, {b.x - a.x, 0, b.z - a.z}, {d.x - a.x, 0, d.z - a.z}});
        ++f;
    }
    block.paving = paving;
    std::vector<Road> roads;

    const auto &district = CityDistrict(chunk.district);
    roads.insert(roads.end(), m_roads.begin()+district.roadBegin, m_roads.begin()+district.roadEnd);
    roads.insert(roads.end(), m_roads.begin()+chunk.generatedRoadBegin, m_roads.begin()+chunk.roadEnd);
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
    std::vector<std::pair<float, float>> obstacleAxes;
    for (const auto &obstacle : obstacles)
        obstacleAxes.push_back({std::cos(obstacle.angle), std::sin(obstacle.angle)});
    const auto clear = [&](ActorVector p, bool requireRoad = true) {
        if (!Inside(polygon, p.x, p.z))
            return false;

        bool onRoad = false;
        for (const auto &area : paving)
            if (area.Contains(p, 0))
            {
                onRoad = true;
                break;
            }

        for (const auto &road : roads)
        {
            if (onRoad)
                break;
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
                if (std::hypot(p.x - a.x - dx * t, p.z - a.z - dz * t) < NpcCollision::PlacementRadius + .05f)
                    return false;
            }

        for (size_t i = 0; i < obstacles.size(); ++i)
        {
            const auto &obstacle = obstacles[i];
            if (!obstacle.enabled || p.y >= obstacle.base.y + obstacle.height || p.y + 2.1f <= obstacle.base.y)
                continue;

            const auto axes = obstacleAxes[i];
            const float c = axes.first, s = axes.second;
            const float dx = p.x - obstacle.base.x, dz = p.z - obstacle.base.z;
            if (std::abs(dx) + std::abs(dz) > obstacle.width + obstacle.depth + 2)
                continue;

            const float radius = requireRoad ? NpcCollision::NavigationRadius : NpcCollision::PlacementRadius;
            if (std::abs(dx * c + dz * s) < obstacle.width * .5f + radius + .05f &&
                std::abs(-dx * s + dz * c) < obstacle.depth * .5f + radius + .05f)
                return false;
        }

        return true;
    };

    const auto cell = [](int x, int z) -> std::uint64_t {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) | static_cast<std::uint32_t>(z);
    };
    std::vector<std::vector<ActorVector>> batches;
    for (const auto &area : paving)
        batches.push_back(area.Samples(2.2f, NpcCollision::NavigationRadius + .1f));
    for (const auto &road : roads)
    {
        if ((std::max)(road.a.x, road.b.x) + road.width < lot.center.x - reachX ||
            (std::min)(road.a.x, road.b.x) - road.width > lot.center.x + reachX ||
            (std::max)(road.a.z, road.b.z) + road.width < lot.center.z - reachZ ||
            (std::min)(road.a.z, road.b.z) - road.width > lot.center.z + reachZ)
            continue;
        const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, length = std::hypot(dx, dz);
        if (length < .1f)
            continue;
        const int samples = static_cast<int>(std::ceil(length / 2.5f));
        const float offset = road.width > 5 ? road.width * .5f - 1.1f :
                             road.width > 3.2f ? road.width * .5f - .9f :
                             (std::max)(0.f, (std::min)(.3f, road.width * .5f - NpcCollision::NavigationRadius - .1f));
        std::vector<ActorVector> points;
        for (int i = 0; i <= samples; ++i)
            for (float side : {-1.f, 1.f})
            {
                const float t = static_cast<float>(i) / samples;
                points.push_back({road.a.x + dx * t - dz / length * offset * side, .04f,
                                   road.a.z + dz * t + dx / length * offset * side});
            }
        batches.push_back(std::move(points));
    }
    // Interleave all surfaces; main roads can no longer exhaust the node cap before alleys/courts.
    std::unordered_map<std::uint64_t, std::vector<size_t>> seedBuckets;
    for (size_t sample = 0; graph.size() < NpcCrowd::NavigationNodeLimit; ++sample)
    {
        bool more = false;
        for (const auto &batch : batches)
        {
            if (sample >= batch.size() || graph.size() >= NpcCrowd::NavigationNodeLimit)
                continue;
            more = true;
            const auto p = batch[sample];
            if (!clear(p))
                continue;
            const int x = static_cast<int>(std::floor(p.x)), z = static_cast<int>(std::floor(p.z));
            bool duplicate = false;
            for (int ox = -1; ox <= 1; ++ox)
                for (int oz = -1; oz <= 1; ++oz)
                {
                    const auto found = seedBuckets.find(cell(x + ox, z + oz));
                    if (found != seedBuckets.end())
                        for (size_t node : found->second)
                            duplicate |= Distance(p, graph[node].position) < .65f;
                }
            if (!duplicate)
            {
                seedBuckets[cell(x, z)].push_back(graph.size());
                graph.push_back({p, {}});
            }
        }
        if (!more)
            break;
    }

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
                        // Samples alone can miss a thin post between two nodes.
                        // Validate the entire edge with the same analytic box sweep used during motion.
                        const float margin = NpcCollision::NavigationRadius + .05f;
                        for (size_t o = 0; o < obstacles.size(); ++o)
                        {
                            const auto &obstacle = obstacles[o];
                            if (!obstacle.enabled || p.y >= obstacle.base.y + obstacle.height || p.y + 2.1f <= obstacle.base.y)
                                continue;
                            const auto axes = obstacleAxes[o];
                            const auto local = [&](ActorVector v) {
                                const float dx = v.x - obstacle.base.x, dz = v.z - obstacle.base.z;
                                return ActorVector{dx * axes.first + dz * axes.second, 0,
                                                   -dx * axes.second + dz * axes.first};
                            };
                            if (!NpcCollision::BoxClear(local(p), local(q), obstacle.width * .5f + margin,
                                                        obstacle.depth * .5f + margin))
                            {
                                walkable = false;
                                break;
                            }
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

    // Keep every useful connected region. Each person stays within their own region, with no teleport.
    std::vector<bool> visited(graph.size(), false);
    std::vector<size_t> component;
    size_t region = 0;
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
            ++region;
            for (size_t node : found)
                graph[node].component = region;
            if (found.size() >= 4)
            {
                component.insert(component.end(), found.begin(), found.end());
                ++block.connectedAreas;
            }
        }
    block.streets = component;
    block.roads = roads;
    block.boundary = polygon;
    if (component.empty())
        std::cout << "[NPC] block=" << chunk.lot + 1 << " no roaming region; facility posts remain independent\n";

    std::array<std::vector<size_t>, static_cast<size_t>(NpcWorkplace::Count)> workplaces;
    struct ServiceBuilding
    {
        size_t instance;
        BuildingEntrance entrance;
        ActorId actor;
    };
    std::vector<BuildingEntrance> entrances;
    struct ServiceRequest { NpcOccupation occupation; ServiceBuilding building; int female = -1; };
    std::vector<ServiceRequest> services;
    std::vector<ActorVector> innCourts;
    bool hasAppraiser = false;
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

        if (p.model.prop != InteriorProp::None || p.remainingAsset != RemainingModels::Asset::None)
            continue;

        const auto entrance = m_buildingLibrary.GetEntrance(p);
        if (entrance.halfWidth > 0)
            entrances.push_back(entrance);

        const ActorVector door = {entrance.position.x + entrance.outward.x * 1.4f, .04f,
                                  entrance.position.z + entrance.outward.z * 1.4f};
        size_t nearest = graph.size();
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

        const auto registerService = [&](NpcWorkplace workplace) {
            if (found)
            {
                append(poolFor(workplace), nearest);
                if (block.visits.size() < 128 && entrance.halfWidth > 0 &&
                    Distance({entrance.position.x, entrance.position.y, entrance.position.z}, graph[nearest].position) <= 6)
                    block.visits.push_back({nearest, workplace, m_faces[instance.faceBegin].actor,
                                            {entrance.position.x, entrance.position.y, entrance.position.z}});
            }
            if (entrance.halfWidth <= 0)
                return;
            const ServiceBuilding building = {i, entrance, m_faces[instance.faceBegin].actor};
            const auto request = [&](NpcOccupation job, int female = -1) {
                services.push_back({job, building, female});
            };
            if (p.serviceOccupation != NpcOccupation::Count && NpcOccupationIsStationary(p.serviceOccupation))
            {
                request(p.serviceOccupation);
                return;
            }
            switch (workplace)
            {
            case NpcWorkplace::Shop:
                request(NpcOccupation::Merchant);
                if (!hasAppraiser)
                {
                    request(NpcOccupation::Appraiser);
                    hasAppraiser = true;
                }
                break;
            case NpcWorkplace::Workshop:
                request(NpcOccupation::Blacksmith);
                break;
            case NpcWorkplace::Inn:
                if (p.hasServicePlaza)
                {
                    ActorVector center;
                    for (const auto corner : p.servicePlaza)
                    {
                        center.x += corner.x * .25f;
                        center.z += corner.z * .25f;
                    }
                    const float c = std::cos(p.angle), sn = std::sin(p.angle);
                    const ActorVector world = {p.position.x + center.x * p.scale.x * c - center.z * p.scale.z * sn, 0,
                                               p.position.z + center.x * p.scale.x * sn + center.z * p.scale.z * c};
                    for (const auto existing : innCourts)
                        if (Distance(existing, world) < .1f)
                            return; // Multiple wings of one inn share an owner/cook pair.
                    innCourts.push_back(world);
                }
                request(NpcOccupation::Innkeeper);
                request(NpcOccupation::Cook);
                break;
            case NpcWorkplace::Administration:
                request(NpcOccupation::Administrator);
                request(NpcOccupation::Judge);
                break;
            case NpcWorkplace::Guild:
                request(NpcOccupation::GuildClerk);
                request(NpcOccupation::Investigator);
                break;
            case NpcWorkplace::Temple:
                request(NpcOccupation::Priest, 0);
                request(NpcOccupation::Priest, 1);
                request(NpcOccupation::Paladin, 0);
                request(NpcOccupation::Paladin, 1);
                break;
            default:
                break;
            }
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
            if (found)
                append(poolFor(NpcWorkplace::SupplyPoint), nearest);
            break;
        case BuildingUse::Workshop:
            registerService(NpcWorkplace::Workshop);
            if (found)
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
            if (found)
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

    block.serviceExpected = services.size();
    const bool hasTower = !poolFor(NpcWorkplace::MageTower).empty();
    const bool dimensionPlaza = CityDistricts::HasPlaza(m_activeDistrict) && chunk.lot == CityDistricts::PlazaLot;
    const size_t baseCapacity = dimensionPlaza ? NpcCrowd::PlazaCapacity :
        m_activeDistrict == 6 ? NpcCrowd::BlockCapacity/2 : NpcCrowd::BlockCapacity;
    const size_t capacity = (std::max)(baseCapacity, services.size() + (hasTower ? 2 : 0) + 16);
    const auto population = PlanNpcPopulation(capacity, !services.empty(), hasTower, services.size());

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
                (std::min)(1.2f, road.width * .5f) + NpcCollision::PlacementRadius + .05f)
                return false; // Reserve the central through-lane, not the entire sidewalk/forecourt.
        }
        for (const auto &entrance : entrances)
        {
            const float dx = p.x - entrance.position.x, dz = p.z - entrance.position.z;
            const auto n = entrance.outward;
            const float forward = dx * n.x + dz * n.z, side = -dx * n.z + dz * n.x;
            if (forward > -NpcCollision::PlacementRadius && forward < 3 + NpcCollision::PlacementRadius &&
                std::abs(side) < entrance.halfWidth + NpcCollision::PlacementRadius + .5f)
                return false; // All doors, not just this worker's door, retain an exit corridor.
        }
        return true;
    };

    size_t created = 0, fallbacks = 0, doorPosts = 0, plazaPosts = 0;
    std::vector<size_t> reserved;
    const size_t arrivals = m_activeDistrict == m_caveReturnDistrict && dimensionPlaza ? m_caveReturnees.size() : 0;
    const auto *owner = m_sceneGraph.Find(chunk.actor);
    const auto parent = owner ? owner->WorldTransform() : ActorTransform{};
    const ActorVector playerPosition{m_player.x, m_player.y, m_player.z};
    const ActorVector arrivalPosition{district.arrival.x, district.arrival.y, district.arrival.z};
    const bool returningNow = arrivals != 0 && m_sceneTransition == SceneTransition::CaveReturn;

    // Reserve the closest available plaza nodes for the expedition before ambient spawns.
    for (size_t ordinal = 0; ordinal < capacity + arrivals; ++ordinal)
    {
        const bool isArrival = ordinal < arrivals;
        const size_t i = isArrival ? capacity + ordinal : ordinal - arrivals;
        const NpcState *arrival = isArrival ? &m_caveReturnees[ordinal] : nullptr;
        NpcState npc;
        npc.block = index;
        const size_t seed = chunk.lot * 97 + i * 29 + (i / 8) * 13;
        const bool mageProfession = i < population.mages;
        const bool facility = !mageProfession && i < population.mages + population.facilities;
        const size_t serviceOrdinal = facility ? i - population.mages : 0;
        if (arrival)
            npc.occupation = NpcOccupation::Explorer;
        else if (mageProfession)
            npc.occupation = NpcOccupation::Mage;
        else if (facility)
            npc.occupation = services[serviceOrdinal].occupation;
        else
            npc.occupation = AmbientNpcOccupation(i - population.mages - population.facilities, population);

        if (facility && npc.occupation == NpcOccupation::Merchant)
        {
            const auto &building = m_buildingInstances[services[serviceOrdinal].building.instance].placement;
            npc.shop = building.shop == ShopKind::None ? ShopKind::Food : building.shop;
        }

        if (!facility && component.empty())
            continue;
        const bool templeProfession = facility &&
            (npc.occupation == NpcOccupation::Priest || npc.occupation == NpcOccupation::Paladin);
        npc.appearance = static_cast<int>((chunk.lot * 3 + i) % 8);
        npc.female = (chunk.lot + i / 8) % 2 != 0;
        npc.outfit = static_cast<int>((chunk.lot + i / 4) % 4);
        if (templeProfession || mageProfession)
        {
            npc.appearance = 0;
            npc.female = mageProfession ? i % 2 != 0 : services[serviceOrdinal].female == 1;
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
        if (arrival)
        {
            npc.appearance = arrival->appearance;
            npc.race = arrival->race;
            npc.tribe = arrival->tribe;
            npc.female = arrival->female;
            npc.outfit = arrival->outfit;
        }
        const auto &profession = NpcOccupationDetails(npc.occupation);
        const bool stationary = NpcOccupationIsStationary(npc.occupation);
        npc.role = profession.role; // Render groups stay 0..2, independently of the job count.
        if (npc.occupation == NpcOccupation::Explorer)
            AssignExplorerCombat(npc, static_cast<uint32_t>(seed));
        else if (npc.occupation == NpcOccupation::Paladin)
            npc.combatRole = NpcCombatRole::Guardian;
        if (npc.occupation == NpcOccupation::Mage || npc.occupation == NpcOccupation::Alchemist ||
            (npc.occupation == NpcOccupation::Appraiser && seed % 2 == 0))
            npc.training = NpcTraining::Arcane;
        else if (npc.occupation == NpcOccupation::Priest || npc.occupation == NpcOccupation::Paladin)
            npc.training = NpcTraining::Divine;
        npc.speed = StudyNpcSpeed;
        const int shift = static_cast<int>((chunk.lot * 7 + i * 11) % 36);
        npc.schedule = profession.schedule;
        if (!stationary)
        {
            npc.schedule.leaveHome += shift;
            npc.schedule.leaveWork += shift;
            npc.schedule.returnHome += shift;
        }
        NpcSimulation::ConfigureStreetLife(npc, static_cast<std::uint32_t>(seed + m_activeDistrict * 1009));
        if (arrival)
        {
            npc.identity = arrival->identity;
            npc.name = arrival->name;
            npc.referenceName = arrival->referenceName;
            npc.citizen = arrival->citizen;
            npc.socialClass = arrival->socialClass;
            npc.personality = arrival->personality;
            npc.interest = arrival->interest;
            npc.combatRole = arrival->combatRole;
            npc.fieldDuty = arrival->fieldDuty;
            npc.combatTalent = arrival->combatTalent;
            npc.explorerRank = arrival->explorerRank;
            npc.training = arrival->training;
            npc.occupation = arrival->occupation;
            npc.greetings = arrival->greetings;
            npc.rumors = arrival->rumors;
        }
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
            const std::array<ServiceBuilding, 1> buildings = {services[serviceOrdinal].building};
            auto bodies = NpcBodies(true);
            bodies.erase(std::remove_if(bodies.begin(), bodies.end(),
                         [&](const NpcCollisionBody &body) { return body.actor != m_playerActor; }), bodies.end());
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
                        ? PrototypeBuildingLibrary::PlazaEdgePositions(placement, NpcCollision::PlacementRadius)
                        : PrototypeBuildingLibrary::EntranceSidePositions(building.entrance, NpcCollision::PlacementRadius);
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
                            if (Distance(p, graph[used].position) < 2 * NpcCollision::PlacementRadius + .1f)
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
                        (graph[used].neighbors.empty() ? NpcCollision::PlacementRadius : NpcCollision::Radius))
                    {
                        free = false;
                        break;
                    }

                float distance = Distance(graph[node].position, graph[npc.places[place]].position);
                if (arrival)
                {
                    const auto p = parent.Apply(graph[node].position);
                    if (Distance(p, playerPosition) < 2.5f || Distance(p, arrivalPosition) < 2.5f)
                        continue;
                    distance = Distance(p, arrivalPosition);
                }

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
            if (stationary)
                std::cout << "[NPC] MISSING SERVICE block=" << chunk.lot + 1
                          << " building=" << services[serviceOrdinal].building.actor
                          << " occupation=" << static_cast<int>(npc.occupation) << " no safe doorway/plaza post\n";
            continue;
        }

        npc.actor = m_sceneGraph.Create(
            "NPC block " + std::to_string(chunk.lot + 1) + " person " + std::to_string(i + 1), chunk.actor);
        NpcSimulation::Settle(npc, graph, stationary ? 1 : 0);
        if (!stationary)
        {
            npc.goalNode = npc.node;
            npc.activity = NpcActivity::Rest; // Start dispersed on the streets, never wait for an outing hour.
        }
        auto bodies = NpcBodies(true);
        bodies.erase(std::remove_if(bodies.begin(), bodies.end(),
                     [&](const NpcCollisionBody &body) { return body.actor != m_playerActor; }), bodies.end());
        const auto p = parent.Apply(npc.position);
        if (arrival && returningNow)
        {
            npc.yaw = std::atan2(p.x - arrivalPosition.x, arrivalPosition.z - p.z) - parent.yaw;
            npc.decisionAfter = npc.socialAfter = 3.f;
        }

        if (NpcCollision::Blocker(npc.actor, p, p,
                                  (stationary ? NpcCollision::PostRadius : NpcCollision::Radius) * parent.scale,
                                  NpcHeight(npc.appearance) * parent.scale, bodies))
        {
            if (stationary)
                std::cout << "[NPC] MISSING SERVICE block=" << chunk.lot + 1
                          << " building=" << services[serviceOrdinal].building.actor
                          << " occupation=" << static_cast<int>(npc.occupation) << " player overlaps post\n";
            m_sceneGraph.Remove(npc.actor);
            reserved.resize(reservedBegin);
            graph.resize(graphBegin); // Discard a rejected isolated fixed post; moving nodes are unchanged.
            continue;
        }

        m_sceneGraph.SetLocalTransform(npc.actor, {npc.position, npc.yaw, 1});
        if (!arrival)
            NpcSimulation::AssignIdentity(npc, static_cast<unsigned>(m_activeDistrict),
                                           static_cast<unsigned>(chunk.lot), static_cast<unsigned>(i), &m_npcNames);
        const auto caveLife=m_caveExplorerMemory.find(npc.identity);
        const bool movedToSquare = !arrival && std::any_of(m_caveReturnees.begin(), m_caveReturnees.end(),
            [&](const NpcState &returned) { return returned.identity == npc.identity; });
        if (movedToSquare || (caveLife!=m_caveExplorerMemory.end() && caveLife->second.hp<=0))
        {
            m_sceneGraph.Remove(npc.actor);
            reserved.resize(reservedBegin);
            continue; // Neither a dead explorer nor a plaza arrival gets another city actor.
        }
        if (const auto saved = m_cityNpcMemory.find(npc.identity); saved != m_cityNpcMemory.end())
        {
            npc.rumors = saved->second.rumors;
            npc.playerNewsAfter = saved->second.playerNewsAfter;
            npc.greetings = (std::max)(npc.greetings,saved->second.greetings);
        }
        m_npcs.push_back(std::move(npc));
        if (stationary)
        {
            ++(plazaPost ? plazaPosts : doorPosts);
            ++block.servicePlaced;
        }
        ++created;
    }

    std::array<size_t, 4> actual{}; // Passerby, explorer, mage, fixed facility NPC.
    for (const auto &npc : m_npcs)
    {
        if (npc.block != index)
            continue;
        ++actual[npc.occupation == NpcOccupation::None ? 0 : npc.occupation == NpcOccupation::Explorer ? 1 :
                 npc.occupation == NpcOccupation::Mage ? 2 : 3];
    }

    m_sceneGraph.Update();
    std::cout << "[NPC] block=" << chunk.lot + 1 << " population=" << created << " nav nodes=" << graph.size()
              << " connected=" << component.size() << " regions=" << block.connectedAreas << " paving=" << paving.size() << " public-point fallbacks=" << fallbacks
              << " passersby=" << actual[0] << " explorers=" << actual[1] << " mages=" << actual[2]
              << " facilities=" << actual[3] << "/" << block.serviceExpected << " door-posts=" << doorPosts << " plaza-posts=" << plazaPosts << '\n';
}

void PrototypeWorld::ToggleNpcTime(bool shift)
{
    if (m_crystalCave && !shift)
        return;

    m_npcPaused = !m_npcPaused;
    if (m_crystalCave)
        m_systemMessages.Push(m_npcPaused ? L"[디버그] 미궁 시뮬레이션 정지 · Shift+X로 재개"
            : L"[디버그] 미궁 시뮬레이션 재개", SystemMessageKind::Status);
}

void PrototypeWorld::ObserveNpcChat(bool requestTest)
{
    if (!m_districtWorld || m_crystalCave)
        return;
    if (requestTest)
    {
        m_npcSocialTest = !m_npcSocialTest;
        m_systemMessages.Push(m_npcSocialTest
            ? L"[NPC 테스트 대기] 근처 두 NPC가 만나면 1회 대화를 시작하고 관찰 시점으로 전환합니다. X가 정지 상태면 재개하세요."
            : L"[NPC 테스트] 대기 요청을 취소했습니다.");
        return;
    }
    const NpcState *selected = nullptr;
    float best = 1.e30f;
    for (const auto &npc : m_npcs)
    {
        const auto *actor = m_sceneGraph.Find(npc.actor);
        if (!npc.socialPartner || !actor || !actor->Active() || !m_worldChunks[npc.block].active)
            continue;
        const auto p = actor->WorldTransform().position;
        const float distance = std::hypot(p.x - m_cameraX, p.z - m_cameraZ);
        if (distance < best)
        {
            best = distance;
            selected = &npc;
        }
    }
    if (!selected)
    {
        m_systemMessages.Push(L"[NPC 관찰] 현재 대화 중인 쌍이 없습니다. 사람이 있는 거리에서 Shift+J로 1회 테스트를 요청하세요.");
        return;
    }
    const auto p = m_sceneGraph.Find(selected->actor)->WorldTransform().position;
    m_npcObserved = selected->actor;
    m_observing = true;
    m_cameraX = p.x;
    m_cameraZ = p.z;
    m_cameraHeight = p.y + 1.4f;
    m_zoom = 18;
    m_pitch = .9f;
    m_view = 0;
    m_labels = true;
    m_systemMessages.Push(L"[NPC 관찰] 말풍선·'잡담 중/이동 중 인사' 표식을 확인하세요. F1 표식, X 정지/재개, 2 플레이어 시점 복귀.");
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

        auto look = DistrictNpcLook::Standard;
        const int district = m_worldChunks[npc.block].district;
        if (district == 1 && npc.occupation == NpcOccupation::Merchant && npc.appearance == 0)
            look = DistrictNpcLook::Merchant;
        if (district == 6 && npc.occupation == NpcOccupation::None)
        {
            if (npc.appearance == 0) look = DistrictNpcLook::Farmer;
            else if (npc.appearance == 2) look = DistrictNpcLook::Miller;
            else if (npc.appearance == 4) look = DistrictNpcLook::Herder;
        }
        const auto visual = m_buildingLibrary.RafdoniaNpc(npc.appearance, npc.female,
            static_cast<int>(npc.occupation), npc.outfit, placement.model.pose, look);
        const auto &mesh = visual.mesh ? *visual.mesh : m_buildingLibrary.Get(placement.model);
        const auto model = visual.mesh ? visual.modelId : PrototypeBuildingLibrary::ModelIndex(placement.model);
        if (m_renderer.PrepareBuildingModel(model,mesh) && m_renderer.QueueBuildingMesh(model,placement,1))
            continue;

        // F9-key and unavailable GPU instancing retain the same immutable mesh and depth.
        for (const auto &face : mesh.faces)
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
    size_t posts = 0, expected = 0, pairs = 0;
    for (size_t i = 0; i < m_npcBlocks.size(); ++i)
        if (m_worldChunks[i].active)
        {
            posts += m_npcBlocks[i].servicePlaced;
            expected += m_npcBlocks[i].serviceExpected;
        }
    for (const auto &npc : m_npcs)
        if (npc.socialPartner > npc.actor && m_worldChunks[npc.block].active)
            ++pairs;
    const std::wstring text = std::wstring(m_npcPaused ? L"생활 정지" : L"생활 진행") +
                              L" | NPC " + std::to_wstring(m_visibleNpcs) +
                              L"/" + std::to_wstring(m_npcs.size()) + L" · 시설 " + std::to_wstring(posts) + L"/" +
                              std::to_wstring(expected) + L" · 대화 " + std::to_wstring(pairs) + L"쌍/누적 " +
                              std::to_wstring(m_npcChatEvents) + L" | J 관찰 · Shift+J 테스트" +
                              (m_npcSocialTest ? L" 대기 중" : L"");
    m_renderer.Rect(20 * u, 100 * u, w - 40 * u, 28 * u, {.04f, .06f, .08f, .9f});
    m_renderer.Text(36 * u, 104 * u, text, {.9f, .85f, .7f, 1}, 13 * u, w - 72 * u);

    // Fixed templates, no generated dialogue/network calls; at most six visible bubbles.
    if (m_zoom > 3)
    {
        size_t bubbles = 0;
        std::array<const NpcState *, NpcCrowd::SocialPairLimit * 2> speakers{};
        size_t speakerCount = 0;
        for (const auto &npc : m_npcs)
            if (npc.socialPartner && m_worldChunks[npc.block].active && speakerCount < speakers.size())
                speakers[speakerCount++] = &npc;
        std::stable_sort(speakers.begin(), speakers.begin() + speakerCount, [&](const NpcState *a, const NpcState *b) {
            const bool ap = a->actor == m_npcObserved || a->socialPartner == m_npcObserved;
            const bool bp = b->actor == m_npcObserved || b->socialPartner == m_npcObserved;
            return ap != bp ? ap : Distance(a->position, {m_cameraX, 0, m_cameraZ}) <
                                   Distance(b->position, {m_cameraX, 0, m_cameraZ});
        });
        for (size_t i = 0; i < speakerCount; ++i)
        {
            const auto &npc = *speakers[i];
            if (!npc.socialPartner || npc.actor == m_dialogueNpc ||
                !m_worldChunks[npc.block].active)
                continue;
            const auto *actor = m_sceneGraph.Find(npc.actor);
            if (!actor || !actor->Active())
                continue;
            const auto world = actor->WorldTransform().Apply({0, NpcHeight(npc.appearance) + .45f, 0});
            const auto p = Project({world.x, world.y, world.z});
            if (p.x < 120 * u || p.x > w - 120 * u || p.y < 160 * u || p.y > h - 150 * u)
                continue;
            const float y = p.y - 25 * u - (npc.actor > npc.socialPartner ? 26 * u : 0);
            m_renderer.Rect(p.x - 110 * u, y, 220 * u, 23 * u, {.05f, .06f, .07f, .9f});
            m_renderer.Text(p.x - 104 * u, y + 3 * u, NpcSocialLine(npc), {.95f, .92f, .82f, 1}, 12 * u, 208 * u);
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

            m_renderer.Text(p.x - 55 * u, p.y, npc.name + L" · " + NpcAncestryName(npc.appearance) + L" " +
                                                 NpcOccupationDetails(npc.occupation).name + L" · " + ActionName(npc),
                            {.93f, .85f, .65f, 1}, 12 * u, 270 * u);

            if (++count == 6)
                break;
        }
    }
}
