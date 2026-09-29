#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <cstdio>

namespace
{
constexpr int ChunkCells = 16;
const wchar_t *PortalNames[] = {L"북 포탈 · 2층 연결 준비 중", L"동 포탈 · 2층 연결 준비 중",
                                L"남 포탈 · 2층 연결 준비 중", L"서 포탈 · 2층 연결 준비 중"};
}

bool PrototypeWorld::CaveGround(float x, float z) const
{
    return m_caveLayout.Walkable(x, z);
}

void PrototypeWorld::PortalVisual(V p)
{
    ActorScope portal(*this, "Portal surface", true);
    const Color stone = {.27f, .33f, .39f, 1};
    for (float x : {-3.8f, 3.8f})
    {
        Box({p.x + x, p.y, p.z}, .8f, 1, 6.8f, stone);
        Block({p.x + x, p.y, p.z}, .8f, 1, 6.8f);
    }
    Box({p.x, p.y + 6.5f, p.z}, 8.4f, 1, .6f, stone);
    Quad({p.x - 3.4f, p.y, p.z}, {p.x + 3.4f, p.y, p.z}, {p.x + 3.4f, p.y + 6.5f, p.z}, {p.x - 3.4f, p.y + 6.5f, p.z},
         {.17f, .65f, .86f, .65f}, false);
    for (float y : {1.f, 3.f, 5.f})
        Box({p.x, p.y + y, p.z + .03f}, 5.8f, .04f, .08f, {.60f, .87f, .93f, 1});
}

void PrototypeWorld::ClearCaveGeometry()
{
    const auto inventory = m_inventory;
    const auto policy = m_exchangePolicy;
    const auto messages = m_systemMessages;
    const double minutes = m_gameMinutes;
    const bool paused = m_npcPaused;
    const bool inventoryOpen = m_inventoryOpen;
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
    m_crystalCave = m_scaleStudy = true;
    m_caveBuiltChunks = 0;
    m_houses = 0;
    m_inventory = inventory;
    m_exchangePolicy = policy;
    m_systemMessages = messages;
    m_gameMinutes = minutes;
    m_npcPaused = paused;
    m_inventoryOpen = inventoryOpen;
    for (int z = 0; z < m_caveLayout.Settings().cells - 1; z += ChunkCells)
        for (int x = 0; x < m_caveLayout.Settings().cells - 1; x += ChunkCells)
            m_caveChunks.push_back({0, x, z});
    SyncPlayerActor();
}

void PrototypeWorld::EnterCrystalCave()
{
    // Generate/validate before destroying the city, so invalid content leaves it intact.
    try
    {
        m_caveLayout.Generate(CrystalCaveLayout::Config{});
    }
    catch (const std::exception &error)
    {
        std::printf("[CAVE] generation rejected: %s\n", error.what());
        m_systemMessages.Push(L"수정동굴 연결 검증에 실패했습니다. 도시에서 진입을 중단합니다.");
        return;
    }
    ClearCaveGeometry();
    BuildCaveMap();

    static std::mt19937 entryRandom(std::random_device{}());
    const auto &entries = m_caveLayout.Entries();
    const auto entry = entries[std::uniform_int_distribution<size_t>(0, entries.size() - 1)(entryRandom)];
    m_player = {entry.x, .04f, entry.z};
    m_stride = 0;
    m_moving = false;
    CaveFocus(2);
    UpdateCaveChunks();
    SyncPlayerActor();
    SyncActors();
    std::printf("[CAVE] seed=%u version=%d extent=%.0fm spawn-sites=%zu crystals=%zu connected=YES\n",
                m_caveLayout.Settings().seed, m_caveLayout.Settings().version, -2 * m_caveLayout.Origin(),
                m_caveLayout.Spawns().size(), m_caveLayout.Crystals().size());
    m_systemMessages.Push(L"1층 수정동굴에 진입했습니다. 지형은 고정이며 진입 위치만 달라집니다.");
    m_systemMessages.Push(
        L"[프로토타입] R 도시 복귀 · 1 주변 관찰 · 2 보행 · 4 중앙 공동 점검. 몬스터는 스폰 데이터만 준비됐습니다.");
}

void PrototypeWorld::BuildCaveChunk(CaveChunk &chunk)
{
    CaptureActors();
    ActorScope scope(*this, "Crystal cave streaming chunk", true);
    chunk.actor = scope.id;
    ++m_caveBuiltChunks;
    const auto &config = m_caveLayout.Settings();
    const auto owns = [&](float x, float z) {
        const auto low = m_caveLayout.Vertex(chunk.x, chunk.z);
        return x >= low.x && z >= low.z && x < low.x + ChunkCells * config.cellSize &&
               z < low.z + ChunkCells * config.cellSize;
    };
    const auto rockColor = [&](float x, float z, float factor) -> Color {
        const float light = m_caveLayout.Illumination(x, z);
        const float ambient = 1 - m_caveLayout.Darkness(x, z);
        return {(.009f * ambient + light * .25f) * factor, (.012f * ambient + light * .43f) * factor,
                (.02f * ambient + light * .65f) * factor, 1};
    };

    struct Corner
    {
        V p;
        float density;
    };

    // Clip two triangles against the signed passage field. The collision sampler
    // interpolates these SAME triangles, including their diagonal, at any chunk seam.
    const auto surface = [&](std::array<Corner, 3> input) {
        std::vector<V> floor, edge;
        for (int i = 0; i < 3; ++i)
        {
            const auto &a = input[i], &b = input[(i + 1) % 3];
            if (a.density >= 0)
                floor.push_back(a.p);
            if ((a.density >= 0) != (b.density >= 0))
            {
                const float t = a.density / (a.density - b.density);
                const V p{a.p.x + (b.p.x - a.p.x) * t, 0, a.p.z + (b.p.z - a.p.z) * t};
                floor.push_back(p);
                edge.push_back(p);
            }
        }
        if (floor.size() < 3)
            return;
        ActorScope terrain(*this, "Cave floor and rock edge", false, true);
        for (size_t i = 1; i + 1 < floor.size(); ++i)
        {
            const float x = (floor[0].x + floor[i].x + floor[i + 1].x) / 3,
                        z = (floor[0].z + floor[i].z + floor[i + 1].z) / 3;
            Tri(floor[0], floor[i], floor[i + 1], rockColor(x, z, 1), false);
        }
        if (edge.size() == 2)
        {
            const V a = edge[0], b = edge[1];
            const auto high = [](V p) -> V {
                return {p.x, 4.8f + std::sin(p.x * .37f + p.z * .24f) * 1.2f + std::cos(p.z * .31f) * .7f, p.z};
            };
            const V A = high(a), B = high(b);
            const size_t begin = m_faces.size();
            Quad(a, b, B, A, rockColor((a.x + b.x) * .5f, (a.z + b.z) * .5f, 1.35f), false);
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
                Quad(A, B, {B.x + nx * 2, B.y - .7f, B.z + nz * 2}, {A.x + nx * 2, A.y - .7f, A.z + nz * 2},
                     rockColor(a.x, a.z, .95f), false);
            }
            RegisterFadeBuilding(begin);
        }
    };

    {
        // One terrain mesh Actor per chunk, rather than one Actor per triangle.
        ActorScope mesh(*this, "Cave chunk terrain mesh");
        for (int z = chunk.z; z < (std::min)(config.cells - 1, chunk.z + ChunkCells); ++z)
            for (int x = chunk.x; x < (std::min)(config.cells - 1, chunk.x + ChunkCells); ++x)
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
            const V p{crystal.position.x, .3f, crystal.position.z};
            const Color color{.35f + crystal.hue * .14f, .85f - crystal.hue * .12f, 1.65f, 1};
            for (int i = 0; i < 5; ++i)
            {
                const float a = i * 1.256637f, b = (i + 1) * 1.256637f;
                Tri({p.x + std::cos(a) * .55f, p.y, p.z + std::sin(a) * .55f},
                    {p.x + std::cos(b) * .55f, p.y, p.z + std::sin(b) * .55f},
                    {p.x + .25f, p.y + crystal.height, p.z - .15f}, color, false);
            }
        }

    for (const auto &landmark : m_caveLayout.Landmarks())
        if (owns(landmark.position.x, landmark.position.z))
        {
            ActorScope actor(*this, landmark.kind == CrystalCaveLayout::LandmarkKind::Pool ? "Underground pool"
                                                                                           : "Natural boulder");
            const auto p = landmark.position;
            if (landmark.kind == CrystalCaveLayout::LandmarkKind::Pool)
            {
                const float light = m_caveLayout.Illumination(p.x, p.z);
                const Color water{.012f + light * .09f, .018f + light * .15f, .028f + light * .20f, 1};
                for (int i = 0; i < 18; ++i)
                {
                    const float a = i * .34906585f, b = (i + 1) * .34906585f;
                    Tri({p.x, .025f, p.z},
                        {p.x + std::cos(a) * landmark.radius, .025f, p.z + std::sin(a) * landmark.radius},
                        {p.x + std::cos(b) * landmark.radius, .025f, p.z + std::sin(b) * landmark.radius}, water,
                        false);
                }
            }
            else
            {
                const size_t begin = m_faces.size();
                Cylinder({p.x, 0, p.z}, landmark.radius, landmark.radius * .85f, rockColor(p.x, p.z, 1.3f), 7,
                         landmark.radius * .35f);
                RegisterFadeBuilding(begin);
            }
        }

    if (owns(0, 0))
    {
        ActorScope monument(*this, "Diflan Groundel Gavrilius monument");
        const size_t begin = m_faces.size();
        Cylinder({0, 0, 0}, 3, 1.2f, rockColor(0, 0, 1.5f), 8);
        Cylinder({0, 1.2f, 0}, 1.7f, 7, rockColor(0, 0, 1.7f), 4, .9f);
        Cylinder({0, 8.2f, 0}, .9f, 2, rockColor(0, 0, 1.7f), 4, 0);
        RegisterFadeBuilding(begin);
        AddLandmark({{0, 11, 0}, L"디플란 그라운델 가브릴리우스 기념비"});
    }
    for (int i = 0; i < 4; ++i)
    {
        const auto p = m_caveLayout.Portals()[i];
        if (!owns(p.x, p.z))
            continue;
        // A suspended portal, without an invented architectural gate or altar.
        ActorScope portal(*this, "Floor two portal reservation");
        for (int segment = 0; segment < 24; ++segment)
        {
            const float a = segment * .2617994f, b = (segment + 1) * .2617994f;
            Quad({p.x + std::cos(a) * 2.3f, 3 + std::sin(a) * 3, p.z},
                 {p.x + std::cos(b) * 2.3f, 3 + std::sin(b) * 3, p.z},
                 {p.x + std::cos(b) * 1.9f, 3 + std::sin(b) * 2.6f, p.z},
                 {p.x + std::cos(a) * 1.9f, 3 + std::sin(a) * 2.6f, p.z}, {.18f, .52f, .85f, 1}, false);
        }
        AddLandmark({{p.x, 7.5f, p.z}, PortalNames[i]});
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
    for (auto &chunk : m_caveChunks)
    {
        const auto center = m_caveLayout.Vertex(chunk.x + ChunkCells / 2, chunk.z + ChunkCells / 2);
        const float x = center.x, z = center.z;
        const bool active = std::hypot(x - m_cameraX, z - m_cameraZ) < radius + halfDiagonal ||
                            std::hypot(x - m_player.x, z - m_player.z) < 70;
        if (active && !chunk.actor)
            BuildCaveChunk(chunk);
        if (chunk.actor)
            m_sceneGraph.SetEnabled(chunk.actor, active);
    }
}

void PrototypeWorld::CaveFocus(int view)
{
    if (view < 1 || view > 4)
        return;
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
            m_player = {0, .04f, 12};
        m_walkZoom = 10;
        FollowPlayer();
    }
    m_view = view;
}

void PrototypeWorld::ReturnFromCrystalCave()
{
    const auto inventory = m_inventory;
    const auto policy = m_exchangePolicy;
    const auto messages = m_systemMessages;
    const double minutes = m_gameMinutes;
    const bool paused = m_npcPaused;
    SelectDistrictWorld(7);
    m_inventory = inventory;
    m_exchangePolicy = policy;
    m_systemMessages = messages;
    m_gameMinutes = minutes;
    m_npcPaused = paused;
    m_systemMessages.Push(L"[테스트 이동] 7구역 차원광장으로 복귀했습니다. 정식 귀환 규칙은 추후 구현합니다.");
}

bool PrototypeWorld::LabyrinthKey(unsigned char key)
{
    if (!m_crystalCave)
        return false;
    if (key == '\t')
    {
        m_caveMapOpen = !m_caveMapOpen;
        m_inventoryOpen = false;
        return true;
    }
    if (m_caveMapOpen)
        return true;
    if (key == 'r')
    {
        ReturnFromCrystalCave();
        return true;
    }
    if (key == 'f')
    {
        for (int i = 0; i < 4; ++i)
            if (std::hypot(m_player.x - m_caveLayout.Portals()[i].x, m_player.z - m_caveLayout.Portals()[i].z) < 7)
            {
                m_systemMessages.Push(std::wstring(PortalNames[i]) + L". 연결할 2층 필드는 아직 구현하지 않았습니다.");
                return true;
            }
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
    m_renderer.Rect(20, 20, w - 40, 68, {.025f, .04f, .07f, .94f});
    m_renderer.Text(36, 29, L"미궁 1층 · 수정동굴", {.75f, .91f, .96f, 1}, 23, w - 72);
    m_renderer.Text(36, 60, L"거대 고정 통로망 · 수정빛과 암흑지대 · 몬스터 스폰 데이터 준비 / 전투·2층 미구현",
                    {.7f, .77f, .81f, 1}, 13, w - 72);
    m_renderer.Text(
        30, h - 151,
        L"WASD 이동 · Shift 달리기 · -/+ 속도 · I 소지품 · Tab 전체 지도 · 1 주변 · 2 보행 · 4 중앙 · R 복귀",
        {.85f, .89f, .91f, 1}, 13, w - 60);
    for (const auto &label : m_landmarks)
        if (ActorActive(label.actor))
        {
            const Point p = Project(label.position);
            if (p.x > 20 && p.x < w - 180 && p.y > 95 && p.y < h - 180)
                m_renderer.Text(p.x, p.y, label.name, {.61f, .85f, .94f, 1}, 12, 220);
        }
}

void PrototypeWorld::BuildCaveMap()
{
    m_caveMapSpans.clear();
    const auto &config = m_caveLayout.Settings();
    for (int z = 0; z < config.cells - 1; ++z)
    {
        int start = -1;
        for (int x = 0; x < config.cells; ++x)
        {
            const auto p = m_caveLayout.Vertex(x, z);
            const bool floor = x < config.cells - 1 &&
                               m_caveLayout.Sample(p.x + config.cellSize * .5f, p.z + config.cellSize * .5f) >= 0;
            if (floor && start < 0)
                start = x;
            if (!floor && start >= 0)
            {
                m_caveMapSpans.push_back({start, z, x - start});
                start = -1;
            }
        }
    }
}

void PrototypeWorld::DrawCaveMap()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float side = (std::max)(1.f, (std::min)(w - 60.f, h - 130.f));
    const float left = (w - side) * .5f, top = 75.f;
    const float cells = static_cast<float>(m_caveLayout.Settings().cells - 1), pixel = side / cells;
    const float extent = -2.f * m_caveLayout.Origin();
    const auto project = [&](float x, float z) -> Point {
        return {left + (x - m_caveLayout.Origin()) / extent * side, top + (z - m_caveLayout.Origin()) / extent * side};
    };
    m_renderer.Rect(0, 0, w, h, {.008f, .014f, .025f, 1});
    m_renderer.Text(25, 18, L"미궁 1층 · 전체 지도", {.75f, .89f, 1, 1}, 24, w - 50);
    m_renderer.Text(25, 48, L"Tab 닫기 · 지도 확인 중 이동/시간 정지 · 위쪽이 북쪽", {.65f, .75f, .86f, 1}, 14, w - 50);
    m_renderer.Rect(left, top, side, side, {.015f, .024f, .038f, 1});
    for (const auto &span : m_caveMapSpans)
        m_renderer.Rect(left + span.x * pixel, top + span.z * pixel, span.length * pixel, pixel, {.32f, .48f, .61f, 1});
    const wchar_t *names[] = {L"북 포탈", L"동 포탈", L"남 포탈", L"서 포탈"};
    for (int i = 0; i < 4; ++i)
    {
        const auto location = m_caveLayout.Portals()[i];
        const Point p = project(location.x, location.z);
        m_renderer.Ellipse(p, 4, 4, {.25f, .7f, 1, 1});
        m_renderer.Text(p.x - 22, p.y - 22, names[i], {.55f, .81f, 1, 1}, 13, 70);
    }
    const Point center = project(0, 0), player = project(m_player.x, m_player.z);
    m_renderer.Rect(center.x - 3, center.y - 3, 6, 6, {.85f, .85f, .9f, 1});
    m_renderer.Text(center.x + 7, center.y - 17, L"중앙 기념비", {.87f, .88f, .93f, 1}, 13, 100);
    m_renderer.Ellipse(player, 5, 5, {1, .77f, .24f, 1});
    m_renderer.Text(player.x + 8, player.y + 4, L"현재 위치", {1, .82f, .4f, 1}, 13, 85);
    const float scaleWidth = 500.f / extent * side;
    m_renderer.Line({left, top + side + 15}, {left + scaleWidth, top + side + 15}, 2, {.7f, .8f, .9f, 1});
    m_renderer.Text(left + scaleWidth + 8, top + side + 5, L"500m", {.7f, .8f, .9f, 1}, 13, 55);
}
