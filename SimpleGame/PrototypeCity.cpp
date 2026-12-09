#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
constexpr float Pi = 3.14159265359f;
constexpr Color Stone = {.47f, .49f, .48f, 1}, Trim = {.61f, .60f, .54f, 1};
constexpr Color Roof = {.13f, .19f, .25f, 1}, Water = {.13f, .28f, .32f, 1};
constexpr Color Grass = {.30f, .51f, .23f, 1}, Iron = {.16f, .19f, .21f, 1};
}

bool PrototypeWorld::Inside(const std::vector<V> &polygon, float x, float z)
{
    if (polygon.size() < 3)
        return false;

    bool inside = false;

    for (size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++)
    {
        const V a = polygon[i], b = polygon[j];

        if ((a.z > z) != (b.z > z) && x < (b.x - a.x) * (z - a.z) / (b.z - a.z) + a.x)
            inside = !inside;
    }

    return inside;
}

int PrototypeWorld::DistrictAt(float x, float z) const
{
    if (!Inside(m_boundary, x, z))
        return -1;

    if (m_layoutStudy || m_districtWorld)
    {
        for (size_t i = 0; i < m_districts.size(); ++i)
            if (Inside(m_districts[i].boundary, x, z))
                return static_cast<int>(i);

        return -1;
    }

    int nearest = -1;
    float best = std::numeric_limits<float>::max();

    for (size_t i = 0; i < m_districts.size(); ++i)
    {
        const V c = m_districts[i].center;
        const float distance = (x - c.x) * (x - c.x) + (z - c.z) * (z - c.z);

        if (distance < best)
        {
            best = distance;
            nearest = static_cast<int>(i);
        }
    }

    return nearest;
}

void PrototypeWorld::Roadway(V a, V b, float width)
{
    ActorScope actor(*this, "Road", false);
    const float length = std::hypot(b.x - a.x, b.z - a.z);

    if (length < .01f)
        return;

    m_roads.push_back({a, b, width, actor.id});
    Box({(a.x + b.x) / 2, .19f, (a.z + b.z) / 2}, length, width, .08f, width >= 12 ? Trim : Color{.39f, .40f, .37f, 1},
        std::atan2(b.z - a.z, b.x - a.x));
}

bool PrototypeWorld::NearRoad(V p, float clearance) const
{
    for (const auto &road : m_roads)
    {
        const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z;
        const float t = (std::clamp)(((p.x - road.a.x) * dx + (p.z - road.a.z) * dz) / (dx * dx + dz * dz), 0.f, 1.f);

        if (std::hypot(p.x - road.a.x - t * dx, p.z - road.a.z - t * dz) < road.width * .5f + clearance)
            return true;
    }

    return false;
}

void PrototypeWorld::CityWall(V a, V b, float height)
{
    ActorScope actor(*this, "Wall", false);
    const float length = std::hypot(b.x - a.x, b.z - a.z);

    if (length < .1f)
        return;

    const float angle = std::atan2(b.z - a.z, b.x - a.x);
    const int count = (std::max)(1, static_cast<int>(std::ceil(length / 12)));

    for (int i = 0; i < count; ++i)
    {
        const float t = (i + .5f) / count;
        const V p = {a.x + (b.x - a.x) * t, 0, a.z + (b.z - a.z) * t};
        Block(p, length / count + .1f, 3.8f, height, angle);
        if (!PlaceRafdoniaProp(RafdoniaModels::Environment::CityWall,p,{length/count+.3f,height+2.4f,4.7f},angle))
        {
            Box(p, length / count + .1f, 3.8f, height, Stone, angle);
            Box({p.x, height, p.z}, length / count + .3f, 4.7f, .8f, Trim, angle);
            for (int k = 0; k < 3; ++k)
            {
                const float offset = (k - 1) * length / count / 3;
                Box({p.x + offset * std::cos(angle), height + .8f, p.z + offset * std::sin(angle)}, 1.5f, 4.2f, 1.6f,
                    Stone, angle);
            }
        }

        if (height >= 25 && i % 5 == 2)
            Tower({p.x, 0, p.z}, 7, height + 7);
    }
}

void PrototypeWorld::BuildCity()
{
    ResetActors();
    m_buildingInstances.clear();
    m_layoutStudy = false;
    m_scaleStudy = false;
    m_streetStudy = false;
    m_fadeBuildings.clear();
    m_faces.clear();
    m_obstacles.clear();
    m_landmarks.clear();
    m_roads.clear();
    m_houses = 0;
    m_faces.reserve(260000);

    // Irregular convex enclosure. District outlines are clipped nearest-centre cells,
    // not equal wedges or concentric rings. Coordinates remain a compressed blockout.
    m_boundary = {{-300, 0, -90}, {-235, 0, -220}, {-60, 0, -255}, {135, 0, -235}, {285, 0, -125}, {305, 0, 70},
                  {245, 0, 205},  {100, 0, 265},   {-100, 0, 265}, {-255, 0, 205}, {-305, 0, 70}};
    m_districts = {{L"1구역 카르논", {0, 0, -20}, {}, {.40f, .42f, .40f, 1}},
                   {L"2구역 컴멜비", {-92, 0, -80}, {}, {.35f, .35f, .32f, 1}},
                   {L"3구역 컴멜비", {-100, 0, 20}, {}, {.37f, .36f, .32f, 1}},
                   {L"4구역 컴멜비", {-55, 0, 90}, {}, {.34f, .34f, .31f, 1}},
                   {L"5구역 컴멜비", {65, 0, 75}, {}, {.37f, .37f, .33f, 1}},
                   {L"6구역 노움트리", {180, 0, -15}, {}, Grass},
                   {L"7구역 라비기온", {-175, 0, -145}, {}, {.30f, .32f, .30f, 1}},
                   {L"8구역 라비기온", {-210, 0, -20}, {}, {.28f, .30f, .29f, 1}},
                   {L"9구역 라비기온", {-175, 0, 110}, {}, {.31f, .32f, .29f, 1}},
                   {L"10구역 라비기온", {-85, 0, 195}, {}, {.29f, .31f, .29f, 1}},
                   {L"11구역 라비기온", {30, 0, 193}, {}, {.32f, .33f, .30f, 1}},
                   {L"12구역 라비기온", {95, 0, -155}, {}, {.30f, .31f, .30f, 1}},
                   {L"13구역 라비기온", {-10, 0, -178}, {}, {.28f, .30f, .29f, 1}},
                   {L"14구역 비프론", {-228, 0, 178}, {}, {.24f, .23f, .21f, 1}}};

    for (size_t i = 0; i < m_districts.size(); ++i)
    {
        auto poly = m_boundary;
        const V c = m_districts[i].center;

        for (size_t j = 0; j < m_districts.size(); ++j)
        {
            if (i == j || poly.empty())
                continue;

            const V d = m_districts[j].center;
            const float nx = d.x - c.x, nz = d.z - c.z;
            const float limit = (d.x * d.x + d.z * d.z - c.x * c.x - c.z * c.z) * .5f;
            std::vector<V> clipped;

            for (size_t k = 0; k < poly.size(); ++k)
            {
                const V a = poly[k], b = poly[(k + 1) % poly.size()];
                const float fa = a.x * nx + a.z * nz - limit, fb = b.x * nx + b.z * nz - limit;

                if (fa <= 0)
                    clipped.push_back(a);

                if ((fa <= 0) != (fb <= 0))
                {
                    const float t = fa / (fa - fb);
                    clipped.push_back({a.x + (b.x - a.x) * t, 0, a.z + (b.z - a.z) * t});
                }
            }

            poly = clipped;
        }

        m_districts[i].boundary = poly;

        for (size_t k = 1; k + 1 < poly.size(); ++k)
        {
            V a = poly[0], b = poly[k], d = poly[k + 1];
            a.y = b.y = d.y = .12f;
            Tri(a, b, d, m_districts[i].ground, false);
        }

        AddLandmark({{c.x, 20, c.z}, m_districts[i].name});
    }

    // Solid city foundation and cold surrounding moat.
    Cylinder({0, -20, 0}, 370, 1, Water, 144);

    for (size_t i = 0; i < m_boundary.size(); ++i)
    {
        const V a = m_boundary[i], b = m_boundary[(i + 1) % m_boundary.size()];
        Quad({a.x, -19, a.z}, {a.x, 0, a.z}, {b.x, 0, b.z}, {b.x, -19, b.z}, {.25f, .28f, .28f, 1});

        if (a.z == 265 && b.z == 265)
        {
            CityWall(a, {14, 0, 265}, 30);
            CityWall({-14, 0, 265}, b, 30);
        }
        else
            CityWall(a, b, 30);
    }

    // Mechanical front gate, held raised for this walking prototype.
    Arch({0, 0, 265}, 28, 30, 6);
    Tower({-19, 0, 265}, 9, 39);
    Tower({19, 0, 265}, 9, 39);

    for (int x = -12; x <= 12; x += 3)
        Box({static_cast<float>(x), 22, 265}, .5f, .65f, 9, Iron);

    for (int y = 23; y <= 30; y += 3)
        Box({0, static_cast<float>(y), 265}, 25, .7f, .5f, Iron);

    for (int side : {-1, 1})
    {
        Box({side * 14.f, 8, 269}, .35f, .4f, 29, Iron);
        const float cx = side * 19.f, cy = 32;

        for (int j = 0; j < 16; ++j)
        {
            const float a = j * 2 * Pi / 16, b = (j + 1) * 2 * Pi / 16;
            Quad({cx + 3 * std::cos(a), cy + 3 * std::sin(a), 270},
                 {cx + 4.5f * std::cos(a), cy + 4.5f * std::sin(a), 270},
                 {cx + 4.5f * std::cos(b), cy + 4.5f * std::sin(b), 270},
                 {cx + 3 * std::cos(b), cy + 3 * std::sin(b), 270}, Iron, false);
            Box({cx + 4.8f * std::cos(a), cy + 4.8f * std::sin(a) - .4f, 270}, .8f, .7f, .8f, Iron);
        }

        Box({side * 19.f, 9, 270}, 3, .2f, 15, {.26f, .10f, .10f, 1});
    }

    Box({0, .15f, 287}, 16, 48, .12f, Trim);

    for (int i = 0; i < 4; ++i)
        Arch({0, -19, 270 + i * 12.f}, 10, 16, 16, Pi / 2);

    for (int side : {-1, 1})
        Box({side * 8.f, .4f, 287}, .7f, 48, 2, Stone);
    AddLandmark({{0, 40, 265}, L"기계식 대성문"});

    // Connected street graph with bends. Reservation is shared by housing and scenery.
    Roadway({0, 0, 265}, {0, 0, 0}, 18);
    const int links[][2] = {{0, 1}, {0, 2},  {0, 3},  {0, 4},  {1, 2}, {2, 3}, {3, 4}, {1, 6},  {2, 7},   {3, 8},
                            {3, 9}, {4, 10}, {0, 11}, {1, 12}, {6, 7}, {7, 8}, {8, 9}, {9, 10}, {11, 12}, {12, 6}};

    for (const auto &link : links)
    {
        const V a = m_districts[link[0]].center, b = m_districts[link[1]].center;
        V bend = {(a.x + b.x) * .5f + 7, 0, (a.z + b.z) * .5f - 4};

        if (link[0] == 0 && link[1] == 1)
            bend = {-60, 0, -20};

        if (link[0] == 0 && link[1] == 11)
            bend = {60, 0, -35};
        Roadway(a, bend, link[1] < 5 ? 13.f : 10.f);
        Roadway(bend, b, link[1] < 5 ? 13.f : 10.f);
    }

    Roadway({0, 0, 0}, {280, 0, 0}, 14);
    Roadway({180, 0, -15}, {180, 0, 105}, 8);

    // Separate Bifron by a masonry boundary with one deliberate access point.
    const auto &exile = m_districts[13].boundary;
    size_t gateEdge = 0;
    float best = std::numeric_limits<float>::max();

    for (size_t i = 0; i < exile.size(); ++i)
    {
        const V a = exile[i], b = exile[(i + 1) % exile.size()];
        const float dist = std::hypot((a.x + b.x) / 2 + 175, (a.z + b.z) / 2 - 110);

        if (dist < best)
        {
            best = dist;
            gateEdge = i;
        }
    }

    for (size_t i = 0; i < exile.size(); ++i)
    {
        const V a = exile[i], b = exile[(i + 1) % exile.size()];

        if (i != gateEdge)
        {
            CityWall(a, b, 11);
            continue;
        }

        const float length = std::hypot(b.x - a.x, b.z - a.z);
        const V mid = {(a.x + b.x) / 2, 0, (a.z + b.z) / 2};
        const V p = {mid.x - (b.x - a.x) * 6 / length, 0, mid.z - (b.z - a.z) * 6 / length};
        const V q = {mid.x + (b.x - a.x) * 6 / length, 0, mid.z + (b.z - a.z) * 6 / length};
        CityWall(a, p, 11);
        CityWall(q, b, 11);
        Arch(mid, 10, 12, 3, std::atan2(b.z - a.z, b.x - a.x));
        Roadway(m_districts[8].center, mid, 7);
        Roadway(mid, m_districts[13].center, 7);
    }

    // Seven large, inactive portal gathering plazas; no labyrinth travel is enabled.
    for (int i = 6; i <= 12; ++i)
    {
        const V c = m_districts[i].center;
        Cylinder({c.x, .14f, c.z}, 20, .12f, Trim, 40);
        const V portal = {c.x + 11, .3f, c.z};
        Cylinder(portal, 4, .15f, {.28f, .37f, .41f, 1}, 24);
        Arch(portal, 5, 8, 1.4f);
        Block(portal, 7, 3, 10);

        // Dark blue stone, not an open active portal.
        Box({portal.x, .5f, portal.z}, 4, .3f, 6, {.14f, .22f, .28f, 1});

        for (int side : {-1, 1})
            Tower({c.x + side * 16, .3f, c.z - 11}, 2, 10);
    }

    // Palace and formal high-status blocks, placed away from the central road junction.
    Box({0, .3f, -58}, 30, 34, 30, Trim);
    Block({0, .3f, -58}, 30, 34, 30);
    Box({0, .3f, -58}, 52, 14, 22, Stone);
    Block({0, .3f, -58}, 52, 14, 22);

    for (int side : {-1, 1})
    {
        Tower({side * 20.f, .3f, -42}, 7, 43);
        Tower({side * 20.f, .3f, -73}, 6, 36);

        for (int j = 0; j < 4; ++j)
            Tower({side * 14.f, 25, -72 + j * 9.f}, 2.5f, 16);
    }

    Cylinder({0, 30, -58}, 15, 15, Roof, 4, 0);
    Tower({0, 31, -58}, 8, 38);
    Arch({0, .3f, -40}, 9, 16, 3);
    Fountain({22, .3f, -20}, 5);
    AddLandmark({{0, 78, -58}, L"카르논 왕성"});

    const wchar_t *businesses[] = {L"시장", L"공방 거리", L"여관", L"교역 상가"};

    for (int i = 1; i <= 4; ++i)
    {
        const V c = m_districts[i].center;
        Cylinder({c.x, .13f, c.z}, 23, .04f, {.41f, .40f, .35f, 1}, 32);
        V shop = {};
        bool shopPlaced = false;

        for (int candidate = 0; candidate < 24; ++candidate)
        {
            const float a = candidate * 2 * Pi / 24;
            const V p = {c.x + 29 * std::cos(a), .3f, c.z + 29 * std::sin(a)};

            if (DistrictAt(p.x, p.z) != i || NearRoad(p, 10))
                continue;

            shop = p;
            shopPlaced = true;
            break;
        }

        if (!shopPlaced)
            continue;

        House(shop, 10, 9, 10.2f, Roof, 0, 1.f);
        AddLandmark({{shop.x, 17, shop.z}, businesses[i - 1]});

        if (i == 2)
        {
            Box({shop.x + 3, 10.5f, shop.z - 2}, 1.8f, 1.8f, 8, Stone);
            Box({shop.x - 3, .3f, shop.z + 7}, 3, 2, 1.5f, Iron);
            Block({shop.x - 3, .3f, shop.z + 7}, 3, 2, 1.5f);
        }
        else
            for (int j = 0; j < 3; ++j)
            {
                const V stall = {c.x - 17 + j * 6.f, .3f, c.z + 17};

                // Keep the square's road junction free of market stalls.
                if (NearRoad(stall, 3))
                    continue;

                Box(stall, 4, 2.5f, 1.2f, {.35f, .27f, .18f, 1});
                Block(stall, 4, 2.5f, 3);
                Box({stall.x, 2.8f, stall.z}, 4.5f, 3, .2f, {.39f, .23f, .18f, 1});
            }
    }

    // Jittered, differently oriented blocks replace the former housing rings.
    int serial = 0;

    for (int district = 0; district < 14; ++district)
    {
        if (district == 5)
            continue;

        const float spacing = district == 0 ? 23.f : district < 5 ? 16.f : district == 13 ? 19.f : 12.f;

        for (float z = -242; z < 252; z += spacing)
            for (float x = -290; x < 295; x += spacing)
            {
                const auto hash = Hash(++serial);
                const V p = {x + (static_cast<int>(hash % 7) - 3) * .6f, .3f,
                             z + (static_cast<int>((hash >> 4) % 7) - 3) * .6f};

                if (DistrictAt(p.x, p.z) != district)
                    continue;

                const float w = district == 0 ? 12.f : 6.f + (hash % 3);
                const float d = district == 0 ? 10.f : 7.f + ((hash >> 3) % 3);
                const float clearance = std::hypot(w, d) * .5f + 1.7f;
                bool fits = true;

                for (int sx : {-1, 1})
                    for (int sz : {-1, 1})
                        if (DistrictAt(p.x + sx * clearance, p.z + sz * clearance) != district)
                            fits = false;
                const V c = m_districts[district].center;

                if (!fits || NearRoad(p, clearance))
                    continue;

                if (district >= 6 && district <= 12 && std::hypot(p.x - c.x, p.z - c.z) < 26 + clearance)
                    continue;

                if (district >= 1 && district <= 4 && std::hypot(p.x - c.x, p.z - c.z) < 32 + clearance)
                    continue;

                if (district == 0 && std::abs(p.x) < 35 && p.z < -5)
                    continue;

                if (district == 13 && hash % 3 == 0)
                {
                    Box(p, w, .9f, 3.f + static_cast<float>(hash % 4), Tint(Stone, .6f));
                    Block(p, w, 1, 7);
                    Box({p.x - w / 2, .3f, p.z + 3}, 1, 6, 4, Tint(Stone, .55f));
                    Block({p.x - w / 2, .3f, p.z + 3}, 1, 6, 4);
                    continue;
                }

                const bool avenue = NearRoad(p, clearance + 7);
                const float condition = district == 0    ? 1.16f
                                        : district < 5   ? .96f
                                        : district == 13 ? .57f
                                        : avenue         ? .9f
                                                         : .70f;
                const int floors = district == 0            ? 4
                                   : district == 13         ? 1 + hash % 2
                                   : avenue || district < 5 ? 3 + hash % 2
                                                            : 2 + hash % 2;
                const float angle = (district % 4 - 1) * .12f + (static_cast<int>((hash >> 8) % 5) - 2) * .025f;
                House(p, w, d, floors * 3.4f, Tint(Roof, district == 13 ? .70f : 1.f), angle, condition);

                if (district > 0 && district < 5 && avenue)
                {
                    const V stall = {p.x, .3f, p.z + d * .5f + 1};
                    Box({stall.x, 2.1f, stall.z}, w, .95f, .25f, {.36f, .22f, .17f, 1});
                    Block(stall, w, 1, 2.5f);
                }
            }
    }

    BuildNoumtree();
}

void PrototypeWorld::BuildNoumtree()
{
    // The entire clipped district already has green ground, not just scattered trees.
    for (float z = -165; z < 180; z += 30)
        for (float x = 110; x < 285; x += 30)
        {
            bool fits = true;

            for (int sx : {-1, 1})
                for (int sz : {-1, 1})
                    if (DistrictAt(x + sx * 13, z + sz * 12) != 5)
                        fits = false;

            if (!fits || NearRoad({x, 0, z}, 15) || std::abs(x - 239) < 17 ||
                (std::abs(x - 180) < 48 && std::abs(z) < 65))
                continue;

            const int type = static_cast<int>(Hash(static_cast<int>(x * 13 + z)) % 3);
            Box({x, .16f, z}, 25, 23, .04f, type == 0 ? Color{.34f, .46f, .20f, 1} : Grass);

            if (type == 0)
                for (int row = -4; row <= 4; ++row)
                {
                    const V bed{x + row*2.5f,.22f,z};
                    if (!PlaceRafdoniaProp(RafdoniaModels::Environment::CropPatch,bed,{1.1f,.15f,21}))
                        Box(bed, 1.1f, 21, .15f, {.37f, .57f, .22f, 1});
                }
            else if (type == 1)
                for (int a : {-1, 0, 1})
                    for (int b : {-1, 1})
                        Tree({x + a * 7, .3f, z + b * 6}, 5.5f);
            else
            {
                for (int side : {-1, 1})
                {
                    Box({x + side * 12, .4f, z}, .3f, 23, 1.2f, {.35f, .28f, .19f, 1});
                    Block({x + side * 12, .3f, z}, .3f, 23, 1.4f);
                }

                Box({x, .5f, z}, 2.5f, 1, 1, {.41f, .30f, .19f, 1}); // Feeding trough.
            }
        }

    // Kiarvis: formal garden paths, estate, hot spring, riding ground and fishing pond.
    Box({180, .16f, 0}, 78, 100, .02f, {.33f, .55f, .27f, 1});
    Roadway({140, 0, 0}, {220, 0, 0}, 14);
    Roadway({180, 0, -15}, {180, 0, 50}, 8);
    House({180, .3f, -34}, 22, 16, 14, Roof, 0, 1.18f);

    for (int side : {-1, 1})
    {
        for (int j = 0; j < 4; ++j)
            Tree({180 + side * 30.f, .3f, -35 + j * 22.f}, 6);
        Box({180 + side * 19.f, .3f, 19}, 13, 10, .25f, {.25f, .48f, .23f, 1});
    }

    Cylinder({153, .17f, -22}, 8, .10f, Trim, 32);
    Cylinder({153, .28f, -22}, 6, .08f, {.27f, .46f, .45f, 1}, 32);
    Block({153, 0, -22}, 16, 16, 1);
    Box({204, .17f, 34}, 22, 26, .05f, {.40f, .36f, .24f, 1});

    for (int side : {-1, 1})
    {
        Box({204 + side * 11.f, .3f, 34}, .3f, 26, 1.3f, {.39f, .31f, .22f, 1});
        Block({204 + side * 11.f, .3f, 34}, .3f, 26, 1.3f);
    }

    Cylinder({153, .18f, 39}, 10, .06f, Water, 32);
    Block({153, 0, 39}, 20, 20, 1);
    Box({165, .24f, 39}, 6, 3, .12f, Trim);
    AddLandmark({{180, 22, -34}, L"키아르비스 휴양지"});
    AddLandmark({{153, 3, -22}, L"온천"});
    AddLandmark({{204, 3, 34}, L"승마장"});
    AddLandmark({{153, 3, 39}, L"낚시터"});

    // Irrigation channel, split at the straight avenue so the crossing stays walkable.
    for (const auto &span : std::array<std::array<float, 2>, 2>{{{{-95, -9}}, {{9, 95}}}})
    {
        const float mid = (span[0] + span[1]) / 2, length = span[1] - span[0];
        Box({239, .17f, mid}, 2.3f, length, .08f, Water);
        Block({239, 0, mid}, 2.3f, length, 1);
    }

    Box({239, .27f, 0}, 6, 17, .1f, Trim);

    // Windmill and watermill silhouettes, without external art.
    for (V p : {V{263, .3f, 62}, V{257, .3f, -73}})
    {
        Cylinder(p, 4, 12, Stone, 12, 3);
        Block(p, 8, 8, 14);
        Cylinder({p.x, 12.3f, p.z}, 4, 5, Roof, 8, 0);

        for (int i = 0; i < 4; ++i)
        {
            const float a = Pi * .25f + i * Pi / 2;
            const V c = {p.x, 10, p.z + 4.1f};
            Quad({c.x + std::cos(a), c.y + std::sin(a), c.z}, {c.x + 10 * std::cos(a), c.y + 10 * std::sin(a), c.z},
                 {c.x + 10 * std::cos(a) - 2 * std::sin(a), c.y + 10 * std::sin(a) + 2 * std::cos(a), c.z},
                 {c.x + std::cos(a) - std::sin(a), c.y + std::sin(a) + std::cos(a), c.z}, Trim, false);
        }
    }

    House({247, .3f, -25}, 9, 10, 7, Roof, 0, .9f);

    for (int i = 0; i < 12; ++i)
    {
        const float a = i * 2 * Pi / 12, b = (i + 1) * 2 * Pi / 12;
        Quad({240, 4 + 3 * std::sin(a), -25 + 3 * std::cos(a)}, {240, 4 + 4 * std::sin(a), -25 + 4 * std::cos(a)},
             {240, 4 + 4 * std::sin(b), -25 + 4 * std::cos(b)}, {240, 4 + 3 * std::sin(b), -25 + 3 * std::cos(b)},
             {.38f, .28f, .16f, 1});
    }
}

bool PrototypeWorld::Ground(float x, float z, float &height) const
{
    if (m_crystalCave)
    {
        height = .04f;
        return CaveGround(x, z);
    }
    const Actor *ground = m_sceneGraph.Find(m_groundActor);

    if (!ground || !ground->Active())
        return false;

    const auto &transform = ground->WorldTransform();
    const auto local = transform.Inverse({x, transform.position.y, z});
    x = local.x;
    z = local.z;

    if (m_districtWorld)
    {
        height = transform.position.y + .04f * transform.scale;
        for (const auto &bridge : m_districtBridges)
        {
            const float dx = x-bridge.center.x, dz = z-bridge.center.z;
            const float c = std::cos(bridge.angle), s = std::sin(bridge.angle);
            const float across = std::abs(dx*c+dz*s), along = std::abs(-dx*s+dz*c);
            if (along <= bridge.halfWidth && across <= bridge.halfDeck+bridge.ramp)
                height += bridge.rise*(std::min)(1.f,(bridge.halfDeck+bridge.ramp-across)/bridge.ramp);
        }

        // The ground is continuous across districts. Wall collision is handled by CanStand.
        constexpr float interior = CityDistricts::WorldRadius-1.f;
        if (x*x + z*z < interior*interior) return true;
        return Inside(m_boundary, x - .4f, z) && Inside(m_boundary, x + .4f, z) && Inside(m_boundary, x, z - .4f) &&
               Inside(m_boundary, x, z + .4f);
    }

    if (m_lodgingStudy)
    {
        height = transform.position.y + .04f * transform.scale;
        return x >= 70.5f && x <= 289.5f && z >= -41.5f && z <= 41.5f;
    }

    if (m_marketStudy)
    {
        height = transform.position.y + .04f * transform.scale;
        const bool original = x >= -33.5f && x <= 145.5f && z >= -109.5f && z <= 41.5f;
        const bool station = x >= 145.f && x <= 213.5f && z >= -41.5f && z <= 41.5f;
        return original || station;
    }

    if (m_scaleStudy)
    {
        height = transform.position.y + .04f * transform.scale;
        return x >= -27.5f && x <= 27.5f && z >= -29.5f && z <= 29.5f;
    }

    // Flat connected city streets. Old circular terrace/stair tests must not survive this map.
    height = transform.position.y + .4f * transform.scale;
    return Inside(m_boundary, x, z) || (std::abs(x) <= 7.1f && z >= 264 && z <= 310.2f);
}
