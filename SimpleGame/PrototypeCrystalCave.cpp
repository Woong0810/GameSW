#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace
{
constexpr float Tile = 6.f, Origin = -84.f;
constexpr int Cells = 29, ChunkCells = 8;

struct Area
{
    int x0, z0, x1, z1;
};

// Authored rooms and corridors. These coordinates never depend on the entry RNG.
constexpr Area Areas[] = {{10, 10, 18, 18}, {11, 2, 17, 7}, {11, 21, 17, 27}, {2, 11, 7, 17},   {21, 11, 27, 17},
                          {3, 3, 7, 7},     {21, 3, 25, 7}, {3, 21, 7, 25},   {21, 21, 25, 25}, {13, 5, 15, 24},
                          {5, 13, 24, 15},  {5, 4, 23, 6},  {5, 22, 23, 24},  {4, 5, 6, 23},    {22, 5, 24, 23}};
constexpr int Entries[][2] = {{14, 14}, {5, 5}, {23, 5}, {5, 23}, {23, 23}, {14, 24}};
constexpr int Portals[][2] = {{14, 3}, {25, 14}, {14, 26}, {3, 14}};
const wchar_t *PortalNames[] = {L"북 포탈 · 2층 연결 준비 중", L"동 포탈 · 2층 연결 준비 중",
                                L"남 포탈 · 2층 연결 준비 중", L"서 포탈 · 2층 연결 준비 중"};
}

bool PrototypeWorld::CaveFloor(int x, int z)
{
    if (x < 0 || z < 0 || x >= Cells || z >= Cells)
        return false;
    for (const auto &a : Areas)
        if (x >= a.x0 && x <= a.x1 && z >= a.z0 && z <= a.z1)
            return true;
    return false;
}

bool PrototypeWorld::CaveGround(float x, float z) const
{
    for (float dx : {-.45f, .45f})
        for (float dz : {-.45f, .45f})
            if (!CaveFloor(static_cast<int>(std::floor((x + dx - Origin) / Tile + .5f)),
                           static_cast<int>(std::floor((z + dz - Origin) / Tile + .5f))))
                return false;
    return true;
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

void PrototypeWorld::EnterCrystalCave()
{
    const auto inventory = m_inventory;
    const auto policy = m_exchangePolicy;
    const auto messages = m_systemMessages;
    const double minutes = m_gameMinutes;
    const bool paused = m_npcPaused;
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
    m_houses = 0;
    m_inventory = inventory;
    m_exchangePolicy = policy;
    m_systemMessages = messages;
    m_gameMinutes = minutes;
    m_npcPaused = paused;
    for (int z = 0; z < Cells; z += ChunkCells)
        for (int x = 0; x < Cells; x += ChunkCells)
            m_caveChunks.push_back({0, x, z});

    static std::mt19937 entryRandom(std::random_device{}());
    const int entry = std::uniform_int_distribution<int>(0, 5)(entryRandom);
    m_player = {Origin + Entries[entry][0] * Tile, .04f, Origin + Entries[entry][1] * Tile};
    m_stride = 0;
    m_moving = false;
    CaveFocus(2);
    UpdateCaveChunks();
    SyncPlayerActor();
    SyncActors();
    m_systemMessages.Push(L"1층 수정동굴에 진입했습니다. 지형은 고정이며 진입 위치만 달라집니다.");
    m_systemMessages.Push(L"[프로토타입] R 도시 복귀 · 1 전체 지도 · 2 보행. 2층과 전투는 아직 미구현입니다.");
}

void PrototypeWorld::BuildCaveChunk(CaveChunk &chunk)
{
    CaptureActors();
    ActorScope scope(*this, "Crystal cave streaming chunk", true);
    chunk.actor = scope.id;
    for (int z = chunk.z; z < (std::min)(Cells, chunk.z + ChunkCells); ++z)
        for (int x = chunk.x; x < (std::min)(Cells, chunk.x + ChunkCells); ++x)
        {
            const V p = {Origin + x * Tile, 0, Origin + z * Tile};
            if (CaveFloor(x, z))
            {
                const float tone = .22f + ((x * 7 + z * 3) % 4) * .015f;
                Quad({p.x - 3, 0, p.z - 3}, {p.x + 3, 0, p.z - 3}, {p.x + 3, 0, p.z + 3}, {p.x - 3, 0, p.z + 3},
                     {tone, tone + .04f, tone + .07f, 1}, false);
            }
            else if (CaveFloor(x - 1, z) || CaveFloor(x + 1, z) || CaveFloor(x, z - 1) || CaveFloor(x, z + 1))
            {
                const size_t begin = m_faces.size();
                const float height = 3.5f + ((x + z * 3) % 3) * .6f;
                Box(p, 6, 6, height, {.19f, .24f, .29f, 1});
                Block(p, 6, 6, height);
                if ((x + z) % 3 == 0)
                {
                    Cylinder({p.x, height, p.z}, .8f, 2.6f, {.25f, .65f, .77f, 1}, 5, 0);
                    Cylinder({p.x + 1.2f, height, p.z - .7f}, .5f, 1.5f, {.39f, .76f, .82f, 1}, 5, 0);
                }
                RegisterFadeBuilding(begin);
            }
            for (int i = 0; i < 4; ++i)
                if (x == Portals[i][0] && z == Portals[i][1])
                {
                    PortalVisual({p.x, .04f, p.z});
                    AddLandmark({{p.x, 7.5f, p.z}, PortalNames[i]});
                }
        }
    CaptureActors();
}

void PrototypeWorld::UpdateCaveChunks()
{
    if (!m_crystalCave)
        return;
    const float radius = std::hypot(m_renderer.Width(), m_renderer.Height()) /
                             ((std::max)(.01f, Scale()) * 2 * (std::max)(.5f, std::sin(m_pitch))) +
                         18;
    for (auto &chunk : m_caveChunks)
    {
        const float x = Origin + (chunk.x + 3.5f) * Tile, z = Origin + (chunk.z + 3.5f) * Tile;
        const bool active =
            std::hypot(x - m_cameraX, z - m_cameraZ) < radius + 34 || std::hypot(x - m_player.x, z - m_player.z) < 55;
        if (active && !chunk.actor)
            BuildCaveChunk(chunk);
        if (chunk.actor)
            m_sceneGraph.SetEnabled(chunk.actor, active);
    }
}

void PrototypeWorld::CaveFocus(int view)
{
    if (view != 1 && view != 2 && view != 3)
        return;
    m_yaw = .4f;
    m_pitch = view == 2 ? .85f : 1.3f;
    if (view == 1)
    {
        m_observing = true;
        m_cameraX = m_cameraZ = m_cameraHeight = 0;
        m_zoom = 1.1f;
    }
    else
    {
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
    if (key == 'r')
    {
        ReturnFromCrystalCave();
        return true;
    }
    if (key == 'f')
    {
        for (int i = 0; i < 4; ++i)
            if (std::hypot(m_player.x - Origin - Portals[i][0] * Tile, m_player.z - Origin - Portals[i][1] * Tile) < 7)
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
    m_renderer.Text(36, 60, L"고정 맵 · 분기와 순환 통로 · 동/서/남/북 포탈은 2층 연결 준비 중", {.7f, .77f, .81f, 1},
                    13, w - 72);
    m_renderer.Text(30, h - 151,
                    L"WASD 이동 · LeftShift 달리기 · -/+ 속도 · I 소지품 · 1 지도 · 2 보행 · R 테스트 도시 복귀",
                    {.85f, .89f, .91f, 1}, 13, w - 60);
    for (const auto &label : m_landmarks)
        if (ActorActive(label.actor))
        {
            const Point p = Project(label.position);
            if (p.x > 20 && p.x < w - 180 && p.y > 95 && p.y < h - 180)
                m_renderer.Text(p.x, p.y, label.name, {.61f, .85f, .94f, 1}, 12, 220);
        }
}
