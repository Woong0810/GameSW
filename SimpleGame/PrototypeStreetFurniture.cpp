#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <iostream>

void PrototypeWorld::DressDistrictChunk(size_t index)
{
    const auto &chunk = m_worldChunks[index];
    const size_t lot = chunk.lot;
    const V center = m_planLots[index].center;
    const auto &boundary = m_planLots[index].boundary;
    const std::vector<V> polygon(boundary.begin(), boundary.end());

    struct Site
    {
        V p;
        float angle, distance;
        ActorId road;
    };

    std::vector<Site> sites;

    const auto &district = CityDistrict(chunk.district);
    const size_t firstLot = CityDistricts::Block(chunk.district,0);
    std::vector<Road> roads(m_roads.begin()+district.roadBegin,m_roads.begin()+district.roadEnd);
    roads.insert(roads.end(),m_roads.begin()+chunk.generatedRoadBegin,m_roads.end());
    for (size_t i = 0; i < roads.size(); ++i)
    {
        const bool main = i < district.roadEnd-district.roadBegin;
        const auto &road = roads[i];
        const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, length = std::hypot(dx, dz);

        if (length < .01f)
            continue;

        const float nx = -dz / length, nz = dx / length;
        const int samples = (std::max)(1, static_cast<int>(std::ceil(length / 3.f)));

        for (int k = 0; k < samples; ++k)
            for (float side : {-1.f, 1.f})
            {
                const float t = (k + .5f) / samples;
                const V middle = {road.a.x + dx * t, 0, road.a.z + dz * t};

                if (main && side * ((center.x - middle.x) * nx + (center.z - middle.z) * nz) < 0)
                    continue;

                // Outside edge of the sidewalk or local alley, leaving its center open.
                const float offset = road.width * .5f - .4f;
                const V p = {middle.x + nx * side * offset, road.surfaceY + .002f, middle.z + nz * side * offset};
                // The square, temple and mage tower have hand-authored furniture layouts.
                // Automatic street dressing is restricted to their outside.
                if ((CityDistricts::HasPlaza(m_activeDistrict) && lot == CityDistricts::PlazaLot) ||
                    (m_activeDistrict == 7 && lot == 18) || lot == 15)
                {
                    const float angle = DistrictLayoutAngle(boundary);
                    const float dx = p.x - center.x, dz = p.z - center.z;
                    const float x = dx * std::cos(angle) + dz * std::sin(angle);
                    const float z = -dx * std::sin(angle) + dz * std::cos(angle);
                    const bool temple = lot == 15, mageTower = m_activeDistrict == 7 && lot == 18;
                    if (std::abs(x) < (temple ? 42.f : mageTower ? 40.f : 36.f) &&
                        std::abs(z) < (temple ? 36.f : 44.f))
                        continue;
                }
                const float distance = std::hypot(p.x - center.x, p.z - center.z);
                bool owned = main || Inside(polygon, p.x, p.z);

                for (size_t j = firstLot; main && j < firstLot+CityDistricts::LotsPerDistrict; ++j)
                    if (j != index)
                    {
                        const auto q = m_planLots[j].center;
                        const float d = std::hypot(p.x - q.x, p.z - q.z);

                        if (d < distance - .001f || (std::abs(d - distance) <= .001f && j < index))
                        {
                            owned = false;
                            break;
                        }
                    }

                if (owned)
                    sites.push_back({p, std::atan2(dz, dx) + (side < 0 ? 3.14159265f : 0.f), distance, road.actor});
            }
    }

    std::stable_sort(sites.begin(), sites.end(), [](const Site &a, const Site &b) { return a.distance < b.distance; });

    // Clearance is independent of the furniture type: calculate it only once.
    sites.erase(std::remove_if(
                    sites.begin(), sites.end(),
                    [&](const Site &site) {
                        bool clear = !TransportReserved(site.p, 1.2f);

                        for (const auto &road : roads)
                            if (road.actor != site.road)
                            {
                                const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, l2 = dx * dx + dz * dz;

                                if (l2 < .001f)
                                    continue;

                                const float t =
                                    (std::clamp)(((site.p.x - road.a.x) * dx + (site.p.z - road.a.z) * dz) / l2, 0.f,
                                                 1.f);

                                if (std::hypot(site.p.x - road.a.x - t * dx, site.p.z - road.a.z - t * dz) <
                                    road.width * .5f + 2.f)
                                {
                                    clear = false;
                                    break;
                                }
                            }

                        for (const auto &obstacle : m_obstacles)
                        {
                            if (!clear)
                                break;

                            const float dx = site.p.x - obstacle.base.x, dz = site.p.z - obstacle.base.z;
                            const float c = std::cos(obstacle.angle), s = std::sin(obstacle.angle);

                            if (std::abs(dx * c + dz * s) < obstacle.width * .5f + 1.2f &&
                                std::abs(-dx * s + dz * c) < obstacle.depth * .5f + 1.2f)
                            {
                                clear = false;
                                break;
                            }
                        }

                        return !clear;
                    }),
                sites.end());
    constexpr size_t targets[] = {30, 10, 3}; // Lamps, benches, notice boards.
    size_t counts[3] = {};

    struct Placed
    {
        V p;
        size_t kind;
    };

    std::vector<Placed> placed;

    // Interleave kinds so one type cannot consume all suitable frontage first.
    for (size_t request = 0; request < 43; ++request)
    {
        size_t kind = request < 40 ? (request % 4 == 3 ? 1 : 0) : 2;

        if (counts[kind] >= targets[kind])
            continue;

        size_t selected = sites.size();
        float best = -1;

        for (size_t i = 0; i < sites.size(); ++i)
        {
            float spacing = 1.e6f;
            bool clear = true;

            for (const auto &item : placed)
            {
                const float d = std::hypot(item.p.x - sites[i].p.x, item.p.z - sites[i].p.z);
                const float minimum = item.kind == kind ? (kind == 0 ? 6.f : 8.f) : 2.5f;

                if (d < minimum)
                {
                    clear = false;
                    break;
                }

                spacing = (std::min)(spacing, d);
            }

            // Prefer spread-out positions; first placement stays near the block.
            const float score = placed.empty() ? 1.f / (1.f + sites[i].distance) : spacing;

            if (clear && score > best)
            {
                best = score;
                selected = i;
            }
        }

        if (selected == sites.size())
            continue; // Never force props into an entrance.
        const Site site = sites[selected];
        const float c = std::cos(site.angle), s = std::sin(site.angle);
        const auto at = [&](float x, float y, float z) -> V {
            return {site.p.x + x * c - z * s, site.p.y + y, site.p.z + x * s + z * c};
        };
        const Color wood = {.32f, .24f, .16f, 1}, iron = {.18f, .20f, .19f, 1};

        if (kind == 0)
            MarketLamp(site.p); // Reuses the existing two-light selection budget.
        else if (kind == 1)
        {
            ActorScope actor(*this, "Street bench");
            if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,site.p,{1.8f,1.06f,.5f},site.angle))
            {
                Box(at(0, .45f, 0), 1.8f, .45f, .12f, wood, site.angle);
                Box(at(0, .63f, .18f), 1.8f, .10f, .43f, wood, site.angle);
                for (float x : {-.65f, .65f})
                    Box(at(x, 0, 0), .12f, .38f, .45f, iron, site.angle);
            }
            Block(site.p, 1.8f, .5f, 1.06f, site.angle);
        }
        else
        {
            ActorScope actor(*this, "Street notice board");
            Box(at(0, 0, 0), .13f, .13f, 1.95f, wood, site.angle);
            Box(at(0, 1.25f, 0), 1.1f, .14f, .65f, wood, site.angle);

            // Pale notices on both faces: readable from either walking direction.
            for (float side : {-1.f, 1.f})
                for (float x : {-.25f, .23f})
                    Box(at(x, 1.35f, side * .075f), .34f, .01f, .40f, {.65f, .60f, .48f, 1}, site.angle);
            Block(site.p, 1.1f, .2f, 1.95f, site.angle);
        }

        placed.push_back({site.p, kind});
        ++counts[kind];
    }

    std::cout << "[STREET] block=" << lot + 1 << " lamps=" << counts[0] << "/30 benches=" << counts[1]
              << "/10 boards=" << counts[2] << "/3\n";
}
