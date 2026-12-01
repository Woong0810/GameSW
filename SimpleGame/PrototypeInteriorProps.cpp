#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <iostream>

size_t PrototypeWorld::InteriorPropCount() const
{
    size_t count = 0;

    for (const auto &instance : m_buildingInstances)
        if (instance.placement.model.prop != InteriorProp::None)
            ++count;
    return count;
}

void PrototypeWorld::FillInteriorProps(size_t index)
{
    const auto &chunk = m_worldChunks[index];
    const auto &lot = m_planLots[chunk.lot];
    const auto &q = lot.boundary;
    const std::vector<V> polygon(q.begin(), q.end());
    const float angle = std::atan2(q[2].z - q[1].z + q[3].z - q[0].z, q[2].x - q[1].x + q[3].x - q[0].x);
    const float c = std::cos(angle), s = std::sin(angle);
    DistrictCore core;
    const bool hasCore = DistrictCoreLayout(chunk.lot, core);
    const bool temple = chunk.lot == 15;
    const bool mageTower = m_activeDistrict == 7 && chunk.lot == 18;
    const bool residential = temple || mageTower ||
        chunk.lot == 6 || chunk.lot == 9 || chunk.lot == 12 || chunk.lot == 16 || chunk.lot == 17 || chunk.lot == 20;
    const bool workshop = chunk.lot == 13 || chunk.lot == 19;
    const bool warehouse = !temple && !mageTower && (chunk.lot == 15 || chunk.lot == 18);

    // Snapshot authored buildings: adding prop instances must not invalidate this list.
    std::vector<BuildingPlacement> buildings;

    for (size_t i = chunk.instanceBegin; i < m_buildingInstances.size(); ++i)
        if (m_buildingInstances[i].placement.model.prop == InteriorProp::None &&
            m_buildingInstances[i].placement.remainingAsset == RemainingModels::Asset::None)
            buildings.push_back(m_buildingInstances[i].placement);
    const auto distanceToSegment = [](V p, V a, V b) {
        const float dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz;
        const float t = l2 > .00001f ? (std::clamp)(((p.x - a.x) * dx + (p.z - a.z) * dz) / l2, 0.f, 1.f) : 0.f;
        return std::hypot(p.x - a.x - dx * t, p.z - a.z - dz * t);
    };
    size_t placed = 0;

    // A bounded, deterministic number of clusters, tied to side/back walls rather
    // than a uniform grid. No per-frame generation or per-prop light is needed.
    for (size_t i = 0; i < buildings.size() && placed < 24; ++i)
    {
        const auto &building = buildings[i];

        if (building.use == BuildingUse::GuildBranch || building.use == BuildingUse::Administration ||
            building.use == BuildingUse::GuildWing || building.use == BuildingUse::Exchange ||
            building.use == BuildingUse::Temple || building.use == BuildingUse::MageTower)
            continue;

        const unsigned seed = static_cast<unsigned>(chunk.lot * 131 + i * 47);
        const InteriorProp kind = residential ? (seed % 3 == 0 ? InteriorProp::Timber : InteriorProp::Laundry)
                                  : workshop  ? (seed % 2 ? InteriorProp::Timber : InteriorProp::Workbench)
                                  : warehouse ? (seed % 4 == 0 ? InteriorProp::Timber : InteriorProp::Crates)
                                              : InteriorProp::Crates;
        const BuildingModelKey key = {1, 0, kind};
        float radius = 0;

        for (const auto &face : m_buildingLibrary.Get(key).faces)
            for (const V p : face.vertices)
                radius = (std::max)(radius, std::hypot(p.x, p.z));

        for (const auto &obstacle : m_buildingLibrary.Get(key).obstacles)
            radius = (std::max)(radius, std::hypot(std::abs(obstacle.base.x) + obstacle.width * .5f,
                                                   std::abs(obstacle.base.z) + obstacle.depth * .5f));

        // Full mesh extents include awnings and roof overhang, not just collision boxes.
        float extentX = 0, extentZ = 0;

        for (const auto &face : m_buildingLibrary.Get(building.model).faces)
            for (const V p : face.vertices)
            {
                extentX = (std::max)(extentX, std::abs(p.x * building.scale.x));
                extentZ = (std::max)(extentZ, std::abs(p.z * building.scale.z));
            }

        const float bc = std::cos(building.angle), bs = std::sin(building.angle);
        const V offsets[] = {{building.model.side * (extentX + radius + 1.5f), 0, 0},
                             {0, 0, extentZ + radius + 1.5f},
                             {0, 0, -extentZ - radius - 1.5f},
                             {building.model.side * (extentX + radius + 1.5f), 0, extentZ * .6f},
                             {building.model.side * (extentX + radius + 1.5f), 0, -extentZ * .6f},
                             {building.model.side * extentX * .6f, 0, extentZ + radius + 1.5f},
                             {building.model.side * extentX * .6f, 0, -extentZ - radius - 1.5f}};

        for (size_t attempt = 0; attempt < 7; ++attempt)
        {
            const V offset = offsets[(attempt + seed % 7) % 7];
            const V p = {building.position.x + offset.x * bc - offset.z * bs, .04f,
                         building.position.z + offset.x * bs + offset.z * bc};
            bool clear = Inside(polygon, p.x, p.z) && !TransportReserved(p, radius);

            for (size_t edge = 0; clear && edge < 4; ++edge)
                if (distanceToSegment(p, q[edge], q[(edge + 1) % 4]) < radius + 1.5f)
                    clear = false;
            const float dx = p.x - lot.center.x, dz = p.z - lot.center.z;

            if (hasCore && std::abs(dx * c + dz * s - core.offset.x) < core.half.x + radius + 3 &&
                std::abs(-dx * s + dz * c - core.offset.z) < core.half.z + radius + 3)
                clear = false;

            for (const auto &road : m_roads)
                if (clear && distanceToSegment(p, road.a, road.b) < road.width * .5f + radius + 1.2f)
                    clear = false;

            for (const auto &obstacle : m_obstacles)
            {
                if (!clear)
                    break;

                const float ox = p.x - obstacle.base.x, oz = p.z - obstacle.base.z;
                const float oc = std::cos(obstacle.angle), os = std::sin(obstacle.angle);

                if (std::abs(ox * oc + oz * os) < obstacle.width * .5f + radius + 1.2f &&
                    std::abs(-ox * os + oz * oc) < obstacle.depth * .5f + radius + 1.2f)
                    clear = false;
            }

            // Preserve a broad access corridor along every building's front.
            for (const auto &neighbor : buildings)
            {
                if (!clear)
                    break;

                const float nc = std::cos(neighbor.angle), ns = std::sin(neighbor.angle);
                const float nx = p.x - neighbor.position.x, nz = p.z - neighbor.position.z;
                const float front = -(nx * nc + nz * ns) * neighbor.model.side;

                if (front > 0 && front < 4 * neighbor.scale.x + 8 + radius &&
                    std::abs(-nx * ns + nz * nc) < 2 * neighbor.scale.z + radius)
                    clear = false;
            }

            if (!clear)
                continue;

            PlaceBuilding({key,
                           p,
                           building.angle,
                           {1, 1, 1},
                           5,
                           BuildingBlock::DistrictInfill,
                           BuildingUse::Unassigned,
                           static_cast<int>(chunk.lot)});
            ++placed;
            break;
        }
    }

    std::cout << "[PROPS] block=" << chunk.lot + 1 << " interior clusters=" << placed << "/24\n";
}
