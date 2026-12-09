#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

void PrototypeWorld::FillDistrictChunk(size_t index)
{
    const auto &chunk = m_worldChunks[index];
    auto &lot = m_planLots[index];
    const auto &q = lot.boundary;
    constexpr float Pi = 3.14159265359f;
    const float angle = std::atan2(q[2].z - q[1].z + q[3].z - q[0].z, q[2].x - q[1].x + q[3].x - q[0].x);
    const float c = std::cos(angle), s = std::sin(angle);
    const auto world = [&](V p) -> V {
        return {lot.center.x + p.x * c - p.z * s, p.y, lot.center.z + p.x * s + p.z * c};
    };
    const auto local = [&](V p) -> V {
        const float x = p.x - lot.center.x, z = p.z - lot.center.z;
        return {x * c + z * s, p.y, -x * s + z * c};
    };
    std::array<V, 4> boundary;
    V low = {1.e30f, 0, 1.e30f}, high = {-1.e30f, 0, -1.e30f};

    for (size_t i = 0; i < 4; ++i)
    {
        boundary[i] = local(q[i]);
        low.x = (std::min)(low.x, boundary[i].x);
        high.x = (std::max)(high.x, boundary[i].x);
        low.z = (std::min)(low.z, boundary[i].z);
        high.z = (std::max)(high.z, boundary[i].z);
    }

    const size_t id = chunk.lot;
    const bool temple = id == 15;
    const bool mageTower = m_activeDistrict == 7 && id == 18;
    DistrictCore core;
    const bool hasCore = DistrictCoreLayout(index, core, true);
    const float coreScale = hasCore ? DistrictCoreScale(index,core) : 1.f;
    const V offset = core.offset;
    core.offset = {offset.x * coreScale, 0, offset.z * coreScale};
    if (std::cos(angle+.4f) < 0)
        core.offset = {-core.offset.x,0,-core.offset.z};
    const float keepX = hasCore ? core.half.x * coreScale + 4 : 0;
    const float keepZ = hasCore ? core.half.z * coreScale + 4 : 0;
    const bool needsBranch = lot.hasBranch && !core.hasBranch;
    enum class Kind
    {
        Commerce,
        Workshop,
        Lodging,
        Residential,
        Warehouse
    };
    Kind kind = Kind::Commerce;

    if (id == 6 || id == 12 || id == 20)
        kind = Kind::Residential;

    if (id == 9 || id == 16 || id == 17)
        kind = Kind::Lodging;

    if (id == 13 || id == 19)
        kind = Kind::Workshop;

    if (id == 15 || id == 18)
        kind = Kind::Warehouse;
    if (temple || mageTower)
        kind = Kind::Residential; // Dedicated facilities replace the old loading yards and warehouse infill.
    const bool residential = m_activeDistrict == 9 || m_activeDistrict >= 13;
    const bool rural = m_activeDistrict == 6;
    const bool legacy = m_activeDistrict == 5 || m_activeDistrict == 7;
    if (CityDistricts::IsOuter(m_activeDistrict) &&
        (id == 4 || id == 6 || id == 7 || id == 12 || id == 14 || id == 20))
        kind = Kind::Residential;
    if (!hasCore)
    {
        if (rural || residential || m_activeDistrict == 1) kind = Kind::Residential;
        if (m_activeDistrict == 4 || m_activeDistrict == 10) kind = Kind::Workshop;
        if (m_activeDistrict == 8 || m_activeDistrict == 11) kind = Kind::Lodging;
    }
    const float stepX = rural ? 30.f : m_activeDistrict == 1 ? 24.f :
                        kind == Kind::Warehouse     ? 26.f
                        : kind == Kind::Workshop    ? 20.f
                        : kind == Kind::Residential ? 18.f
                                                    : 16.f;
    const float stepZ = rural ? 34.f : m_activeDistrict == 1 ? 26.f :
                        kind == Kind::Warehouse     ? 26.f
                        : kind == Kind::Workshop    ? 22.f
                        : kind == Kind::Residential ? 20.f
                                                    : 18.f;

    // Slab intersection in the parcel's local axes, also used to reserve road width.
    const auto intersects = [](V a, V b, float x0, float x1, float z0, float z1, float &first, float &last) {
        first = 0;
        last = 1;
        const auto axis = [&](float start, float delta, float minimum, float maximum) {
            if (std::abs(delta) < .00001f)
                return start >= minimum && start <= maximum;

            float enter = (minimum - start) / delta, leave = (maximum - start) / delta;

            if (enter > leave)
                std::swap(enter, leave);
            first = (std::max)(first, enter);
            last = (std::min)(last, leave);
            return first <= last;
        };
        return axis(a.x, b.x - a.x, x0, x1) && axis(a.z, b.z - a.z, z0, z1);
    };
    const auto mix = [](V a, V b, float t) -> V { return {a.x + (b.x - a.x) * t, 0, a.z + (b.z - a.z) * t}; };
    std::vector<Road> lanes;

    // The original facility connectors also remain clear of infill buildings.
    for (size_t r = chunk.entryRoadBegin; r < chunk.entryRoadEnd; ++r)
        lanes.push_back({local(m_roads[r].a), local(m_roads[r].b), m_roads[r].width});

    // Only these roads are known to reach the common road network. Do not
    // attach to arbitrary unfinished alleys, which could create isolated loops.
    std::vector<Road> access = lanes;
    const auto project = [&](V p, const Road &road) -> V {
        const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, length = dx * dx + dz * dz;

        if (length < .001f)
            return road.a;

        return mix(road.a, road.b, (std::clamp)(((p.x - road.a.x) * dx + (p.z - road.a.z) * dz) / length, 0.f, 1.f));
    };
    const auto emit = [&](V a, V b, float width, bool shareParallel = true) {
        if (std::hypot(b.x - a.x, b.z - a.z) < .1f)
            return;

        for (const auto &existing : access)
        {
            if (!shareParallel)
                break;

            if (existing.width < width)
                continue;

            const float dx = b.x - a.x, dz = b.z - a.z, ex = existing.b.x - existing.a.x,
                        ez = existing.b.z - existing.a.z;
            const float length = std::hypot(dx, dz), extent = std::hypot(ex, ez);

            if (extent < .1f || std::abs(dx * ex + dz * ez) < .985f * length * extent)
                continue;

            const V pa = project(a, existing), pb = project(b, existing);

            // Reuse only a covered longitudinal interval; endpoint projection
            // must not collapse a longer alley into a short unrelated road.
            if (std::hypot(pb.x - pa.x, pb.z - pa.z) < length * .98f)
                continue;

            if (std::hypot(a.x - pa.x, a.z - pa.z) > (existing.width + width) * .5f + 2.f ||
                std::hypot(b.x - pb.x, b.z - pb.z) > (existing.width + width) * .5f + 2.f)
                continue;

            float enter, leave;
            const auto blocked = [&](V p, V q) {
                return hasCore && intersects(p, q, core.offset.x - keepX - width * .5f,
                                             core.offset.x + keepX + width * .5f, core.offset.z - keepZ - width * .5f,
                                             core.offset.z + keepZ + width * .5f, enter, leave);
            };

            if (blocked(a, pa) || blocked(b, pb))
                continue;

            for (const Road feeder : {Road{a, pa, width}, Road{b, pb, width}})
                if (std::hypot(feeder.b.x - feeder.a.x, feeder.b.z - feeder.a.z) > .1f)
                {
                    lanes.push_back(feeder);
                    DistrictLink(world(feeder.a), world(feeder.b), width);
                }

            return;
        }

        // A fully covered segment needs no second surface or junction patches.
        for (const auto &existing : lanes)
        {
            if (existing.width < width)
                continue;

            const V pa = project(a, existing), pb = project(b, existing);
            const float margin = (existing.width - width) * .5f + .01f;

            if (std::hypot(a.x - pa.x, a.z - pa.z) <= margin && std::hypot(b.x - pb.x, b.z - pb.z) <= margin)
                return;
        }

        lanes.push_back({a, b, width});
        DistrictLink(world(a), world(b), width);
    };
    const auto connect = [&](V a, float width) {
        const V start = world(a);
        V best{};
        float distance = 1.e30f;

        const auto &district = CityDistrict(chunk.district);
        for (size_t r = district.roadBegin; r < district.roadEnd; ++r)
        {
            const auto &road = m_roads[r];
            const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, length = dx * dx + dz * dz;

            if (length < .001f)
                continue;

            const float t = (std::clamp)(((start.x - road.a.x) * dx + (start.z - road.a.z) * dz) / length, 0.f, 1.f);
            const V p = {road.a.x + t * dx, 0, road.a.z + t * dz};
            const float d = std::hypot(p.x - start.x, p.z - start.z);

            if (d < distance)
            {
                distance = d;
                best = p;
            }
        }

        V destination = local(best);

        // Prefer a short feeder into an existing access road. This replaces
        // near-parallel independent runs to the boulevard with a shared exit.
        for (const auto &existing : access)
        {
            if (existing.width + 0.01f < width)
                continue;

            const V p = project(a, existing);
            const float d = std::hypot(p.x - a.x, p.z - a.z);

            if (d >= distance || d > (existing.width + width) * .5f + 8.f)
                continue;

            float enter, leave;

            if (hasCore &&
                intersects(a, p, core.offset.x - keepX - width * .5f, core.offset.x + keepX + width * .5f,
                           core.offset.z - keepZ - width * .5f, core.offset.z + keepZ + width * .5f, enter, leave))
                continue;

            distance = d;
            destination = p;
        }

        emit(a, destination, width, false);

        if (std::hypot(destination.x - a.x, destination.z - a.z) > .1f)
            access.push_back({a, destination, width});
    };
    const auto street = [&](V a, V b, float width) {
        // Clip the full strip to the convex parcel with an extra edge clearance.
        float first = 0, last = 1;

        for (size_t e = 0; e < 4; ++e)
        {
            const V p = boundary[e], n = boundary[(e + 1) % 4];
            const float dx = n.x - p.x, dz = n.z - p.z;
            const float start = dx * (a.z - p.z) - dz * (a.x - p.x) - (width * .5f + 1) * std::hypot(dx, dz);
            const float delta = dx * (b.z - a.z) - dz * (b.x - a.x);

            if (std::abs(delta) < .00001f)
            {
                if (start < 0)
                    return;
            }
            else if (delta > 0)
                first = (std::max)(first, -start / delta);
            else
                last = (std::min)(last, -start / delta);
        }

        if (first >= last)
            return;

        const V begin = mix(a, b, first), end = mix(a, b, last);
        float enter = 0, leave = 1;

        if (hasCore && intersects(begin, end, core.offset.x - keepX - width, core.offset.x + keepX + width,
                                  core.offset.z - keepZ - width, core.offset.z + keepZ + width, enter, leave))
        {
            emit(begin, mix(begin, end, enter), width);
            emit(mix(begin, end, leave), end, width);
        }
        else
            emit(begin, end, width);
        connect(begin, width);
        connect(end, width);
    };

    // Long lanes partition each parcel into pairs of building rows. There are
    // no individual paving tiles or per-house lights in the batch-generated area.
    for (int row = static_cast<int>(std::floor(low.z / (stepZ * 2)));
         row <= static_cast<int>(std::ceil(high.z / (stepZ * 2))); ++row)
        street({low.x - 1, 0, row * stepZ * 2}, {high.x + 1, 0, row * stepZ * 2}, row == 0 ? 12.f : 4.f);

    for (int col = static_cast<int>(std::floor(low.x / (stepX * 2)));
         col <= static_cast<int>(std::ceil(high.x / (stepX * 2))); ++col)
        street({col * stepX * 2, 0, low.z - 1}, {col * stepX * 2, 0, high.z + 1}, 3.f);

    // Bounds come from the actual shared model, including awnings and roof eaves.
    std::array<V, 3> extent{};

    for (int variant = 0; variant < 3; ++variant)
        for (const auto &face : m_buildingLibrary.Get({1, variant}).faces)
            for (V p : face.vertices)
            {
                extent[variant].x = (std::max)(extent[variant].x, std::abs(p.x));
                extent[variant].y = (std::max)(extent[variant].y, p.y);
                extent[variant].z = (std::max)(extent[variant].z, std::abs(p.z));
            }

    BuildTransportStop(index);

    struct Candidate
    {
        V local, scale;
        float angle;
        int variant;
        BuildingUse use;
        float halfX, halfZ;
    };

    std::vector<Candidate> buildings;

    // Keep the original grid first; then fit full-sized buildings into remaining
    // gaps on a half-cell grid. Never remove a first-pass building for density.
    for (int pass = 0; pass < 2; ++pass)
    {
        if (rural && pass == 1 && !buildings.empty()) break;
        const float gridX = pass == 0 ? stepX : stepX * .5f;
        const float gridZ = pass == 0 ? stepZ : stepZ * .5f;
        for (int row = static_cast<int>(std::floor(low.z / gridZ)); row <= static_cast<int>(std::ceil(high.z / gridZ));
             ++row)
            for (int col = static_cast<int>(std::floor(low.x / gridX));
                 col <= static_cast<int>(std::ceil(high.x / gridX)); ++col)
            {
                const unsigned seed = Hash(static_cast<int>(id) * 7919 + (row + 128) * 193 + col + 128 +
                    (legacy ? 0 : m_activeDistrict * 17387));
                const int variant = kind == Kind::Warehouse || (legacy && kind == Kind::Residential) ? 2 :
                    kind == Kind::Residential && m_activeDistrict == 13 ? 1 : static_cast<int>(seed % 3);
                V scale = {.96f + (seed % 3) * .035f, .94f + ((seed / 3) % 4) * .045f, .94f + ((seed / 13) % 3) * .04f};
                BuildingUse use = BuildingUse::Shop;

                if (kind == Kind::Residential)
                    use = BuildingUse::Residence;

                if (kind == Kind::Workshop)
                {
                    use = BuildingUse::Workshop;
                    scale.x = 1.15f;
                    scale.z = 1.18f;
                }

                if (kind == Kind::Warehouse)
                {
                    use = BuildingUse::Warehouse;
                    scale = {1.45f, .72f, 1.55f};
                }

                if (kind == Kind::Lodging)
                    use = seed % 4 == 0 ? BuildingUse::Inn : seed % 3 == 0 ? BuildingUse::Shop : BuildingUse::Residence;
                const V p = {(col + .5f) * gridX, 0, (row + .5f) * gridZ};

                // Also fit the unscaled branch which may replace the first candidate.
                const float hx = extent[variant].z * (std::max)(1.f, scale.z) + .35f;
                const float hz = extent[variant].x * (std::max)(1.f, scale.x) + .35f;
                bool valid = true;

                for (float x : {-hx, hx})
                    for (float z : {-hz, hz})
                        for (size_t e = 0; e < 4; ++e)
                        {
                            const V a = boundary[e], b = boundary[(e + 1) % 4];
                            const float dx = b.x - a.x, dz = b.z - a.z;

                            if (dx * (p.z + z - a.z) - dz * (p.x + x - a.x) < std::hypot(dx, dz) * 1.5f)
                                valid = false;
                        }

                if (hasCore && std::abs(p.x - core.offset.x) < keepX + hx && std::abs(p.z - core.offset.z) < keepZ + hz)
                    valid = false;

                for (const auto &lane : lanes)
                {
                    float enter, leave;
                    const float pad = lane.width * .5f + .35f;

                    if (intersects(lane.a, lane.b, p.x - hx - pad, p.x + hx + pad, p.z - hz - pad, p.z + hz + pad,
                                   enter, leave))
                    {
                        valid = false;
                        break;
                    }
                }

                if (!valid)
                    continue;

                for (const auto &existing : buildings)
                    if (std::abs(p.x - existing.local.x) < hx + existing.halfX + 1.f &&
                        std::abs(p.z - existing.local.z) < hz + existing.halfZ + 1.f)
                    {
                        valid = false;
                        break;
                    }
                if (!valid)
                    continue;

                // New filler must not take the view corridor of a main facility.
                // This does not discard any building accepted on the original grid.
                if (pass == 1 && hasCore)
                {
                    const float length = (std::max)(0.f, extent[variant].y * scale.y - 1.f) / std::tan(.7f) + 2.f;
                    for (size_t i = chunk.instanceBegin; i < m_buildingInstances.size(); ++i)
                    {
                        const auto &main = m_buildingInstances[i].placement;
                        if (main.model.prop != InteriorProp::None || main.model.npc >= 0 ||
                            main.use == BuildingUse::Residence || main.use == BuildingUse::Unassigned)
                            continue;

                        const float front = -main.model.side * (4.25f * main.scale.x + 2.f);
                        const V entrance = local({main.position.x + front * std::cos(main.angle), 0,
                                                  main.position.z + front * std::sin(main.angle)});
                        const V end = {entrance.x + std::sin(angle + .4f) * length, 0,
                                       entrance.z + std::cos(angle + .4f) * length};
                        float enter, leave;
                        if (intersects(entrance, end, p.x - hx - 1.f, p.x + hx + 1.f, p.z - hz - 1.f, p.z + hz + 1.f,
                                       enter, leave))
                        {
                            valid = false;
                            break;
                        }
                    }
                }
                if (!valid)
                    continue;

                const float facing = row % 2 == 0 ? Pi / 2 : -Pi / 2;
                if (TransportReserved(world(p), std::hypot(hx, hz)))
                    continue;

                buildings.push_back({p, scale, angle + facing, variant, use, hx, hz});
            }
    }

    std::stable_sort(buildings.begin(), buildings.end(), [&](const Candidate &a, const Candidate &b) {
        if ((temple || mageTower) && needsBranch)
        {
            // Local axes may be reversed relative to the camera-facing authored core.
            // Prefer a back street for the one relocated branch; never refill the side lawns.
            const float front = std::cos(angle + .4f) >= 0 ? 1.f : -1.f;
            const bool backA = a.local.z * front < -keepZ, backB = b.local.z * front < -keepZ;
            if (backA != backB)
                return backA;
            if (!backA)
                return std::hypot(a.local.x, a.local.z) > std::hypot(b.local.x, b.local.z);
        }
        return std::hypot(a.local.x, a.local.z) < std::hypot(b.local.x, b.local.z);
    });

    if (needsBranch && buildings.empty())
    {
        if (legacy) throw std::runtime_error("No frontage available for guild branch");
        lot.hasBranch = false;
    }
    m_buildingBlock = BuildingBlock::DistrictInfill;
    size_t decoratedShops = 0;

    for (size_t i = 0; i < buildings.size(); ++i)
    {
        auto p = buildings[i];
        const bool branch = needsBranch && i == 0;

        if (branch)
        {
            p.use = BuildingUse::GuildBranch;
            p.scale = {1, 1, 1};
            if (-std::sin(p.angle + .4f) < 0)
                p.angle += Pi;
        }

        const V position = world(p.local);
        const BuildingPlacement placement = {
            {1, p.variant},      position, p.angle, p.scale, m_activeDistrict, BuildingBlock::DistrictInfill, p.use,
            static_cast<int>(id)};
        PlaceBuilding(placement);

        if (p.use == BuildingUse::Shop && p.variant != 2 && decoratedShops < 6 && i % 2 == 0)
        {
            AddShopfrontDetails(placement, Hash(static_cast<int>(id * 131 + i)));
            ++decoratedShops;
        }

        if (branch)
        {
            GuildBranchSign(position, p.angle);
            AddLandmark({{position.x, 4, position.z},
                         temple ? L"탐험가 길드 · 신전 블록 외곽 지부"
                         : mageTower ? L"탐험가 길드 · 마탑 블록 외곽 지부"
                                     : L"탐험가 길드 · 일반 지부"});
        }
    }
}
