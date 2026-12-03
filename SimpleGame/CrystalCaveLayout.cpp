#include "stdafx.h"
#include "CrystalCaveLayout.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <queue>
#include <functional>

namespace
{
float Distance(CrystalCaveLayout::Point a, CrystalCaveLayout::Point b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

float SecondFloorDensity(CrystalCaveLayout::Point p)
{
    const float angle = std::atan2(p.z, p.x), distance = Distance(p, {});
    float density = 680.f + 28.f * std::cos(3.f * angle) + 21.f * std::sin(7.f * angle) +
        9.f * std::sin(17.f * angle) - distance;
    // Detached ridges leave open ground on both sides. Trails only mark the surface.
    if (p.x > 226.f)
    {
        struct Ridge { float x, z, radius; };
        constexpr Ridge ridges[] = {{295.f,-122.f,39.f},{350.f,110.f,46.f},{446.f,-12.f,27.f}};
        for (const auto &ridge : ridges)
        {
            const float clearance = std::hypot((p.x - ridge.x) * .72f, p.z - ridge.z) - ridge.radius;
            density = (std::min)(density, clearance);
        }
    }
    return density;
}

// Explicit integer PRNG rather than implementation-dependent uniform distributions.
struct Random
{
    uint32_t state;

    uint32_t Next()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    float Unit()
    {
        return (Next() & 0xffffff) / 16777216.f;
    }

    float Range(float a, float b)
    {
        return a + (b - a) * Unit();
    }
};
}

CrystalCaveLayout::Point CrystalCaveLayout::Vertex(int x, int z) const
{
    return {Origin() + x * m_config.cellSize, Origin() + z * m_config.cellSize};
}

float CrystalCaveLayout::Density(int x, int z) const
{
    if (x < 0 || z < 0 || x >= m_config.cells || z >= m_config.cells || m_density.empty())
        return -100.f;
    return m_density[z * m_config.cells + x];
}

float CrystalCaveLayout::Sample(float x, float z) const
{
    const float gx = (x - Origin()) / m_config.cellSize, gz = (z - Origin()) / m_config.cellSize;
    const int ix = static_cast<int>(std::floor(gx)), iz = static_cast<int>(std::floor(gz));
    const float u = gx - ix, v = gz - iz;
    const float a = Density(ix, iz), b = Density(ix + 1, iz), c = Density(ix + 1, iz + 1), d = Density(ix, iz + 1);
    // Exact same diagonal and linear interpolation as the rendered clipped triangles.
    return u >= v ? a * (1 - u) + b * (u - v) + c * v : a * (1 - v) + c * u + d * (v - u);
}

bool CrystalCaveLayout::Walkable(float x, float z, float radius) const
{
    if (Sample(x, z) < radius)
        return false;
    for (int i = 0; i < 8; ++i)
    {
        const float angle = i * .785398163f;
        if (Sample(x + std::cos(angle) * radius, z + std::sin(angle) * radius) <= 0)
            return false;
    }
    if (!m_config.secondFloor && std::hypot(x, z) < 3.f + radius)
        return false; // Central monument footprint, also used by spawn validation.
    return !AnyLandmark({x-radius,z-radius},{x+radius,z+radius},[&](const Landmark &landmark) {
        const float dx = x - landmark.position.x, dz = z - landmark.position.z;
        const float clearance = landmark.radius + radius;
        return dx * dx + dz * dz < clearance * clearance;
    });
}

int CrystalCaveLayout::LandmarkCell(float coordinate) const
{
    return (std::clamp)(static_cast<int>((coordinate-Origin()) / LandmarkCellSize),0,m_landmarkCells-1);
}

void CrystalCaveLayout::IndexLandmarks()
{
    m_landmarkCells = static_cast<int>(std::ceil(-2.f*Origin() / LandmarkCellSize));
    m_landmarkBins.assign(static_cast<size_t>(m_landmarkCells * m_landmarkCells),{});
    m_landmarkRadius = 0.f;
    for (size_t i=0; i<m_landmarks.size(); ++i)
    {
        const auto &item = m_landmarks[i];
        m_landmarkRadius = (std::max)(m_landmarkRadius,item.radius);
        m_landmarkBins[LandmarkCell(item.position.z)*m_landmarkCells+LandmarkCell(item.position.x)].push_back(i);
    }
}

template <class Test>
bool CrystalCaveLayout::AnyLandmark(Point low, Point high, Test hit) const
{
    if (m_landmarkBins.empty()) return std::any_of(m_landmarks.begin(),m_landmarks.end(),hit);
    const int x0=LandmarkCell(low.x-m_landmarkRadius), x1=LandmarkCell(high.x+m_landmarkRadius);
    const int z0=LandmarkCell(low.z-m_landmarkRadius), z1=LandmarkCell(high.z+m_landmarkRadius);
    for (int z=z0; z<=z1; ++z)
        for (int x=x0; x<=x1; ++x)
            for (size_t i : m_landmarkBins[z*m_landmarkCells+x])
                if (hit(m_landmarks[i])) return true;
    return false;
}

CrystalCaveLayout::Region CrystalCaveLayout::SecondFloorRegion(Point p)
{
    const float x = p.x + 17.f*std::sin(p.z*.013f), z = p.z + 17.f*std::sin(p.x*.011f);
    return std::abs(x)>std::abs(z) ? (x>0 ? Region::BeastsLair : Region::RockDesert) :
                                     (z<0 ? Region::GoblinForest : Region::LandOfDead);
}

float CrystalCaveLayout::SecondFloorTrailDistance(Point p)
{
    const float northSouth = 31.f * std::sin(p.z * .012f) + 12.f * std::sin(p.z * .026f);
    const float eastWest = 29.f * std::sin(p.x * .011f) - 14.f * std::sin(p.x * .019f);
    const float loop = 305.f + 21.f * std::sin(p.x * .014f) * std::sin(p.z * .015f);
    return (std::min)({std::abs(p.x - northSouth), std::abs(p.z - eastWest), std::abs(Distance(p,{}) - loop)});
}

CrystalCaveLayout::Monster CrystalCaveLayout::SecondFloorMonster(Region region)
{
    constexpr Monster monsters[] = {Monster::Goblin,Monster::BladeWolf,Monster::Ghoul,Monster::Gnome};
    return monsters[static_cast<size_t>(region)];
}

void CrystalCaveLayout::Carve(Point p, float radius)
{
    const int n = m_config.cells;
    const float s = m_config.cellSize;
    const int x0 = (std::max)(1, static_cast<int>((p.x - radius - Origin()) / s) - 1);
    const int z0 = (std::max)(1, static_cast<int>((p.z - radius - Origin()) / s) - 1);
    const int x1 = (std::min)(n - 2, static_cast<int>((p.x + radius - Origin()) / s) + 2);
    const int z1 = (std::min)(n - 2, static_cast<int>((p.z + radius - Origin()) / s) + 2);
    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x)
            m_density[z * n + x] = (std::max)(m_density[z * n + x], radius - Distance(Vertex(x, z), p));
}

float CrystalCaveLayout::Darkness(float x, float z) const
{
    if (m_config.secondFloor)
    {
        constexpr float shade[] = {.32f,.53f,.76f,.47f};
        const float variation = .5f + .5f*std::sin(x*.027f+z*.016f)*std::cos(z*.031f);
        return shade[static_cast<size_t>(SecondFloorRegion({x,z}))]+.15f*variation;
    }
    // Broad, irregular outer belt. No dependence on monster direction/region.
    const float extent = -Origin();
    const float edge = (std::max)(std::abs(x), std::abs(z));
    const float ripple = std::sin(x * .008f + z * .003f) * 55 + std::cos(z * .011f) * 30;
    float dark = (std::clamp)((edge + ripple - extent * .66f) / (extent * .18f), 0.f, 1.f);
    for (const auto &patch : m_darkPatches)
        dark = (std::max)(dark, (std::clamp)((patch.radius + patch.transition - Distance({x, z}, patch.position)) /
                                                 patch.transition,
                                             0.f, 1.f));
    return dark;
}

float CrystalCaveLayout::Illumination(float x, float z) const
{
    if (m_light.empty())
        return 0;
    const float gx = (x - Origin()) / m_config.cellSize, gz = (z - Origin()) / m_config.cellSize;
    const int ix = (std::clamp)(static_cast<int>(gx), 0, m_config.cells - 2);
    const int iz = (std::clamp)(static_cast<int>(gz), 0, m_config.cells - 2);
    const float u = (std::clamp)(gx - ix, 0.f, 1.f), v = (std::clamp)(gz - iz, 0.f, 1.f);
    const int i = iz * m_config.cells + ix;
    return (m_light[i] * (1 - u) + m_light[i + 1] * u) * (1 - v) +
           (m_light[i + m_config.cells] * (1 - u) + m_light[i + m_config.cells + 1] * u) * v;
}

void CrystalCaveLayout::Generate(const Config &config)
{
    if (config.secondFloor || config.cells < 129 || config.cells > 1025 || config.cells % 2 == 0 || !std::isfinite(config.cellSize) ||
        config.cellSize < 2 || config.cellSize > 8 || config.nodeRows < 7 || config.nodeRows > 45 ||
        config.nodeRows % 2 == 0 || !std::isfinite(config.centralRadius) || config.centralRadius < 16 ||
        !std::isfinite(config.loopChance) || config.loopChance < 0 || config.loopChance > 1)
        throw std::invalid_argument("Invalid crystal cave content recipe");
    m_config = config;
    m_density.assign(config.cells * config.cells, -100.f);
    m_light.assign(m_density.size(), 0.f);
    m_crystals.clear();
    m_landmarks.clear();
    m_landmarkBins.clear();
    m_forestTraps.clear();
    m_spawns.clear();
    m_entries.clear();
    m_darkPatches = {{{-145, 85}, 36, 65}, {{180, -230}, 65, 80}, {{-340, -110}, 48, 70}};
    Random rng{config.seed ? config.seed : 1};

    const int rows = config.nodeRows, middle = rows / 2;
    const float extent = -Origin() * .9f, spacing = 2 * extent / (rows - 1);
    std::vector<Point> nodes;
    for (int z = 0; z < rows; ++z)
        for (int x = 0; x < rows; ++x)
        {
            Point p{-extent + x * spacing + rng.Range(-.32f, .32f) * spacing,
                    -extent + z * spacing + rng.Range(-.32f, .32f) * spacing};
            if (x == middle && z == middle)
                p = {0, 0};
            nodes.push_back(p);
            Carve(p, rng.Range(8, 20));
        }

    const auto connect = [&](Point a, Point b) {
        const float length = Distance(a, b);
        const float nx = -(b.z - a.z) / length, nz = (b.x - a.x) / length;
        const float bend = rng.Range(-.3f, .3f) * length;
        const float width = rng.Range(5.5f, 11.f), phase = rng.Range(0, 6.28f);
        const int steps = static_cast<int>(length / 1.5f) + 1;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float>(i) / steps;
            const float offset = std::sin(t * 3.14159265f) * bend + std::sin(t * 6.2831853f) * bend * .25f;
            Carve({a.x + (b.x - a.x) * t + nx * offset, a.z + (b.z - a.z) * t + nz * offset},
                  width + std::sin(t * 15 + phase) * 1.3f);
        }
    };

    // A connected spanning backbone, additional cycles and diagonal connections.
    // Jittered nodes and curved edges avoid a visible grid or fourfold symmetry.
    for (int z = 0; z < rows; ++z)
        for (int x = 0; x < rows; ++x)
        {
            const int i = z * rows + x;
            if (!i)
                continue;
            const bool left = x > 0 && (z == 0 || rng.Unit() < .5f);
            connect(nodes[i], nodes[left ? i - 1 : i - rows]);
            if (x > 0 && z > 0 && rng.Unit() < config.loopChance)
                connect(nodes[i], nodes[left ? i - rows : i - 1]);
            if (x > 0 && z > 0 && rng.Unit() < .16f)
                connect(nodes[i], nodes[i - rows - 1]);
        }

    Carve({0, 0}, config.centralRadius);
    const int portalIndices[] = {middle - 2, (middle + 1) * rows + rows - 1, (rows - 1) * rows + middle + 3,
                                 (middle - 2) * rows};
    for (int i = 0; i < 4; ++i)
    {
        m_portals[i] = nodes[portalIndices[i]];
        Carve(m_portals[i], 18);
    }

    // Water and boulders sit inside side alcoves, never used as route color codes.
    for (size_t i = 8; i < nodes.size(); i += 9)
    {
        if (Distance(nodes[i], {0, 0}) < 65)
            continue;
        const float a = rng.Range(0, 6.2831853f);
        Point p{nodes[i].x + std::cos(a) * 20, nodes[i].z + std::sin(a) * 20};
        connect(nodes[i], p);
        Carve(p, 13);
        m_landmarks.push_back({p, rng.Range(3.f, 6.f), i % 2 ? LandmarkKind::Pool : LandmarkKind::Boulder});
    }

    m_connected = ValidateConnections(nodes);
    if (!m_connected)
    {
        // Obstacle placement must not invalidate the traversable backbone.
        m_landmarks.clear();
        m_connected = ValidateConnections(nodes);
    }
    if (!m_connected)
        throw std::runtime_error("Crystal cave passage connectivity validation failed");

    m_entries.push_back({0, 12});
    for (const auto &p : nodes)
        if (Distance(p, {0, 0}) > 80 && Distance(p, {0, 0}) < 350 && Walkable(p.x, p.z))
            m_entries.push_back(p);

    // A few natural crystal clusters illuminate the central memorial, not a new altar.
    for (int i = 0; i < 5; ++i)
        m_crystals.push_back({{std::cos(i * 1.256637f) * 7, std::sin(i * 1.256637f) * 7}, 2.3f, i * .19f});

    // Anchor clusters on the exact clipped wall contour, not negative-density grid
    // vertices outside the floor. This uses the renderer's same two triangles.
    const auto wallCluster = [&](const std::array<Point, 3> &points, const std::array<float, 3> &density) {
        std::array<Point, 2> crossings{};
        int count = 0;
        for (int i = 0; i < 3; ++i)
        {
            const int j = (i + 1) % 3;
            if ((density[i] >= 0) == (density[j] >= 0))
                continue;
            const float t = density[i] / (density[i] - density[j]);
            crossings[count++] = {points[i].x + (points[j].x - points[i].x) * t,
                                  points[i].z + (points[j].z - points[i].z) * t};
        }
        if (count != 2 || Distance(crossings[0], crossings[1]) < 1.2f)
            return;
        const float t = rng.Range(.25f, .75f);
        const Point p{crossings[0].x + (crossings[1].x - crossings[0].x) * t,
                      crossings[0].z + (crossings[1].z - crossings[0].z) * t};
        if (rng.Unit() >= .22f * (1 - Darkness(p.x, p.z)))
            return;
        Point inward{-(crossings[1].z - crossings[0].z), crossings[1].x - crossings[0].x};
        const float length = std::hypot(inward.x, inward.z);
        inward.x /= length;
        inward.z /= length;
        if (Sample(p.x + inward.x * .3f, p.z + inward.z * .3f) < 0)
        {
            inward.x = -inward.x;
            inward.z = -inward.z;
        }
        const Point root{p.x + inward.x * .18f, p.z + inward.z * .18f};
        if (Sample(root.x, root.z) <= 0)
            return;
        m_crystals.push_back({root, rng.Range(1.2f, 2.9f), rng.Unit(), inward, rng.Range(.25f, 1.2f)});
    };
    for (int z = 0; z < config.cells - 1; ++z)
        for (int x = 0; x < config.cells - 1; ++x)
        {
            const Point a = Vertex(x, z), b = Vertex(x + 1, z), c = Vertex(x + 1, z + 1), d = Vertex(x, z + 1);
            const float da = Density(x, z), db = Density(x + 1, z), dc = Density(x + 1, z + 1), dd = Density(x, z + 1);
            wallCluster({a, b, c}, {da, db, dc});
            wallCluster({a, c, d}, {da, dc, dd});
        }
    for (const auto &crystal : m_crystals)
    {
        const int x = static_cast<int>(std::round((crystal.position.x - Origin()) / config.cellSize));
        const int z = static_cast<int>(std::round((crystal.position.z - Origin()) / config.cellSize));
        const int reach = static_cast<int>(36.f / config.cellSize);
        for (int dz = -reach; dz <= reach; ++dz)
            for (int dx = -reach; dx <= reach; ++dx)
            {
                if (x + dx < 0 || z + dz < 0 || x + dx >= config.cells || z + dz >= config.cells)
                    continue;
                auto &value = m_light[(z + dz) * config.cells + x + dx];
                const auto target = Vertex(x + dx, z + dz);
                const float distance = Distance(target, crystal.position);
                const float broad = (std::max)(0.f, 1 - distance / 36.f);
                const float core = (std::max)(0.f, 1 - distance / 14.f);
                const float darknessFade = 1.f - Darkness(target.x, target.z);
                // Dominant local light preserves pools of blue and dark gaps even
                // where multiple clusters are close together.
                const float light = (.22f * broad * broad + .95f * core * core) * darknessFade;
                value = (std::max)(value, (std::min)(1.f, light));
            }
    }

    uint32_t spawnId = 1;
    for (const auto &p : nodes)
    {
        if (!Walkable(p.x, p.z) || Distance(p, {0, 0}) < 45)
            continue;
        const Monster type = BiomeMonster(p.x, p.z, spawnId - 1);
        m_spawns.push_back({spawnId++, p, type});
    }
    // All four species have explicit sites inside the central mixed territory.
    for (int i = 0; i < 4; ++i)
    {
        const Point p{std::cos(i * 1.57f + .4f) * 21, std::sin(i * 1.57f + .4f) * 21};
        if (Walkable(p.x, p.z))
            m_spawns.push_back({spawnId++, p, static_cast<Monster>(i)});
    }
}

void CrystalCaveLayout::GenerateSecondFloor()
{
    m_config = {};
    m_config.seed = 270103;
    m_config.version = 4;
    m_config.cells = 513;
    m_config.cellSize = 3.f;
    m_config.secondFloor = true;
    const int cells = m_config.cells;
    m_density.resize(cells * cells);
    m_light.resize(cells * cells);
    m_crystals.clear();
    m_darkPatches.clear();
    m_landmarks.clear();
    m_spawns.clear();
    m_forestTraps.clear();
    m_portals = {{{0,-381},{381,0},{0,381},{-381,0}}};
    m_entries.assign(m_portals.begin(),m_portals.end());

    for (int z = 0; z < cells; ++z)
        for (int x = 0; x < cells; ++x)
        {
            const auto p = Vertex(x,z);
            m_density[z*cells+x] = SecondFloorDensity(p);
            m_light[z*cells+x] = .14f+.39f*(1.f-Darkness(p.x,p.z));
        }

    const auto nearPortal = [&](Point p,float distance) {
        return std::any_of(m_portals.begin(),m_portals.end(),[&](Point portal) {
            return Distance(p,portal)<distance;
        });
    };
    Random rng{m_config.seed};
    for (int z = -720; z <= 720; z += 21)
        for (int x = -720; x <= 720; x += 21)
        {
            const Point p{static_cast<float>(x)+rng.Range(-8,8),static_cast<float>(z)+rng.Range(-8,8)};
            if (nearPortal(p,26.f) || SecondFloorTrailDistance(p)<7.f || Sample(p.x,p.z)<6.f) continue;
            const auto region = SecondFloorRegion(p);
            if (region == Region::GoblinForest)
            {
                const float grove = .68f + .26f * std::sin(p.x * .022f) * std::cos(p.z * .021f);
                if (rng.Unit() < grove)
                    m_landmarks.push_back({p,rng.Range(.7f,1.25f),LandmarkKind::Tree});
            }
            else if (rng.Unit() < (region == Region::BeastsLair ? .12f : .28f))
                m_landmarks.push_back({p,rng.Range(1.25f,3.5f),
                    region == Region::LandOfDead || region == Region::RockDesert ?
                        LandmarkKind::Ruin : LandmarkKind::Boulder});
        }
    IndexLandmarks();

    // Thin the forest candidates independently of the monster spawn stream.
    constexpr float minimumForestTrapSpacing = 54.f;
    for (int z = -480; z < -35; z += 27)
        for (int x = -330; x <= 330; x += 27)
        {
            const Point p{static_cast<float>(x)+rng.Range(-10,10),static_cast<float>(z)+rng.Range(-10,10)};
            if (SecondFloorRegion(p)==Region::GoblinForest && !nearPortal(p,22.f) &&
                Walkable(p.x,p.z,.55f) && rng.Unit()<.67f && !nearPortal(p,32.f) &&
                std::none_of(m_forestTraps.begin(),m_forestTraps.end(),[&](Point other) {
                    const float dx = p.x - other.x, dz = p.z - other.z;
                    return dx * dx + dz * dz < minimumForestTrapSpacing * minimumForestTrapSpacing;
                }))
                m_forestTraps.push_back(p);
        }

    std::vector<Point> routes(m_entries);
    routes.push_back({0,12});
    // Sample a staggered grid with jitter and reject near neighbors. IDs
    // cycle each region's species independently and remain stable on respawn.
    constexpr int siteStep = 64;
    constexpr int siteStart = -700;
    constexpr float minimumSiteSpacing = 39.f;
    std::array<uint32_t,4> regionSites{};
    Random spawnRandom{m_config.seed ^ 0x7566fbafu};
    for (int z = siteStart; z <= -siteStart; z += siteStep)
        for (int x = siteStart; x <= -siteStart; x += siteStep)
        {
            const float stagger = ((z - siteStart) / siteStep) % 2 ? siteStep * .5f : 0.f;
            const Point p{static_cast<float>(x) + stagger + spawnRandom.Range(-17.f,17.f),
                          static_cast<float>(z) + spawnRandom.Range(-17.f,17.f)};
            if (nearPortal(p,45.f) || Distance(p,{})<24.f || !Walkable(p.x,p.z,3.f)) continue;
            if (std::any_of(m_spawns.begin(),m_spawns.end(),[&](const Spawn &other) {
                    const float dx = p.x - other.position.x, dz = p.z - other.position.z;
                    return dx*dx + dz*dz < minimumSiteSpacing*minimumSiteSpacing;
                })) continue;
            const auto region = SecondFloorRegion(p);
            const auto index = static_cast<size_t>(region);
            const uint32_t id = 10080u + static_cast<uint32_t>(index) * 420u + regionSites[index]++;
            m_spawns.push_back({id,p,SecondFloorMonster(region),9,id});
            routes.push_back(p);
        }
    m_connected = !m_spawns.empty() && ValidateConnections(routes);
    if (!m_connected)
        throw std::runtime_error("Second floor passage connectivity validation failed");
}

std::vector<CrystalCaveLayout::Spawn> CrystalCaveLayout::MonsterPopulation() const
{
    std::vector<Spawn> population;
    for (const auto &spawn : m_spawns)
        if (Walkable(spawn.position.x, spawn.position.z, 1.25f))
            population.push_back(spawn);
    if (m_config.secondFloor)
        return population;

    const size_t originalCount = population.size();
    uint32_t nextId = 1;
    for (const auto &spawn : m_spawns)
        nextId = (std::max)(nextId, spawn.id + 1);

    for (size_t i = 0; i < originalCount; ++i)
    {
        population[i].groupId = population[i].id;
        if (population[i].monster != Monster::Goblin || population[i].id % 3 != 0)
            continue;
        const int companions = population[i].id % 9 == 0 ? 2 : 1;
        for (int member = 0; member < companions; ++member)
        {
            Spawn companion = population[i];
            bool placed = false;
            for (float radius = 5.6f; radius <= 18.f && !placed; radius += 1.4f)
                for (int direction = 0; direction < 32; ++direction)
                {
                    const float angle = direction * .19634954f;
                    const Point p{population[i].position.x + std::cos(angle) * radius,
                                  population[i].position.z + std::sin(angle) * radius};
                    if (!Walkable(p.x, p.z, 1.25f))
                        continue;
                    bool clear = true;
                    for (const auto &other : population)
                        if (Distance(p, other.position) < 5.f)
                            clear = false;
                    // Keep the new individual in the same passage as its source site.
                    for (float t = .1f; t < 1.f && clear; t += .1f)
                        if (!Walkable(population[i].position.x + (p.x - population[i].position.x) * t,
                                      population[i].position.z + (p.z - population[i].position.z) * t, 1.25f))
                            clear = false;
                    if (clear)
                    {
                        companion.position = p;
                        placed = true;
                        break;
                    }
                }
            if (!placed)
                break;
            companion.id = nextId++;
            population.push_back(companion);
        }
    }
    std::sort(population.begin(), population.end(), [](const Spawn &a, const Spawn &b) {
        return a.groupId != b.groupId ? a.groupId < b.groupId : a.id < b.id;
    });
    return population;
}

bool CrystalCaveLayout::ClearSight(Point from, Point to) const
{
    if (m_config.secondFloor)
    {
        const float x = to.x-from.x, z = to.z-from.z, lengthSquared = x*x+z*z;
        if (lengthSquared>0.f &&
            AnyLandmark({(std::min)(from.x,to.x),(std::min)(from.z,to.z)},
                        {(std::max)(from.x,to.x),(std::max)(from.z,to.z)},[&](const Landmark &obstacle) {
                            const float dx = obstacle.position.x-from.x, dz = obstacle.position.z-from.z;
                            const float along = dx*x+dz*z, across = dx*z-dz*x;
                            return along>0.f && along<lengthSquared &&
                                across*across<obstacle.radius*obstacle.radius*lengthSquared;
                        }))
            return false;
    }
    const int steps = (std::max)(1, static_cast<int>(std::ceil(Distance(from, to) / .5f)));
    for (int i = 0; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / steps;
        if (Sample(from.x + (to.x - from.x) * t, from.z + (to.z - from.z) * t) <= 0)
            return false;
    }
    return true;
}

bool CrystalCaveLayout::ClearWalk(Point from, Point to, float radius) const
{
    const int steps = (std::max)(1, static_cast<int>(std::ceil(Distance(from, to) / .4f)));
    for (int i = 0; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / steps;
        if (!Walkable(from.x + (to.x - from.x) * t, from.z + (to.z - from.z) * t, radius))
            return false;
    }
    return true;
}

std::vector<CrystalCaveLayout::Point> CrystalCaveLayout::FindRoute(Point from, Point to, int expansionLimit) const
{
    if (ClearWalk(from, to))
        return {to};
    // Bounded local A*: 2m nodes, checked edges and no diagonal corner cutting.
    constexpr int width = 65, middle = width / 2, count = width * width;
    const auto point = [&](int id) -> Point {
        return {from.x + (id % width - middle) * 2.f, from.z + (id / width - middle) * 2.f};
    };
    std::vector<float> cost(count, 1.e30f);
    std::vector<int> parent(count, -1);
    std::vector<bool> closed(count, false);
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    const int start = middle * width + middle;
    cost[start] = 0;
    open.push({Distance(from, to), start});
    int finish = -1, visits = 0;
    while (!open.empty() && visits < (std::clamp)(expansionLimit, 0, 1200))
    {
        const int id = open.top().second;
        open.pop();
        if (closed[id])
            continue;
        closed[id] = true;
        ++visits;
        const Point p = point(id);
        if (Distance(p, to) < 2.5f && ClearSight(p, to))
        {
            finish = id;
            break;
        }
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx)
            {
                const int x = id % width + dx, z = id / width + dz;
                if ((!dx && !dz) || x < 0 || z < 0 || x >= width || z >= width)
                    continue;
                const int next = z * width + x;
                const Point q = point(next);
                const float candidate = cost[id] + Distance(p, q);
                if (closed[next] || candidate >= cost[next] || !ClearWalk(p, q))
                    continue;
                parent[next] = id;
                cost[next] = candidate;
                open.push({candidate + Distance(q, to), next});
            }
    }
    std::vector<Point> result;
    if (finish < 0)
        return result;
    for (int id = finish; id != start; id = parent[id])
        result.push_back(point(id));
    std::reverse(result.begin(), result.end());
    return result;
}

bool CrystalCaveLayout::ValidateConnections(const std::vector<Point> &nodes) const
{
    const int n = m_config.cells;
    std::vector<unsigned char> seen(n * n, 0);
    std::vector<int> pending;
    const auto index = [&](Point p) {
        return static_cast<int>(std::round((p.z - Origin()) / m_config.cellSize)) * n +
               static_cast<int>(std::round((p.x - Origin()) / m_config.cellSize));
    };
    const int start = index({0, 12});
    seen[start] = 1;
    pending.push_back(start);
    for (size_t read = 0; read < pending.size(); ++read)
    {
        const int id = pending[read], x = id % n, z = id / n;
        const int dx[] = {-1, 1, 0, 0}, dz[] = {0, 0, -1, 1};
        for (int k = 0; k < 4; ++k)
        {
            const int xx = x + dx[k], zz = z + dz[k];
            if (xx < 1 || zz < 1 || xx >= n - 1 || zz >= n - 1 || seen[zz * n + xx])
                continue;
            const Point p = Vertex(xx, zz), previous = Vertex(x, z);
            if (!Walkable(p.x, p.z) || !Walkable((p.x + previous.x) * .5f, (p.z + previous.z) * .5f))
                continue;
            seen[zz * n + xx] = 1;
            pending.push_back(zz * n + xx);
        }
    }
    for (const auto &p : nodes)
        if (Distance(p, {0, 0}) > 5 && !seen[index(p)])
            return false;
    for (const auto &p : m_portals)
        if (!seen[index(p)])
            return false;
    return true;
}
