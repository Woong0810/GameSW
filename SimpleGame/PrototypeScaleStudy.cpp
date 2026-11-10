#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

void PrototypeWorld::BuildScaleStudy()
{
    ResetActors();
    m_buildingInstances.clear();
    m_layoutStudy = false;
    m_scaleStudy = true;
    m_streetStudy = false;
    m_fadeBuildings.clear();
    m_faces.clear();
    m_obstacles.clear();
    m_districts.clear();
    m_roads.clear();
    m_landmarks.clear();
    m_boundary.clear();
    m_houses = 1;

    // One world unit is one review metre in this isolated test scene only.
    const Color ground = {.30f, .32f, .33f, 1}, road = {.44f, .45f, .45f, 1};
    const Color stone = {.61f, .62f, .61f, 1}, roof = {.30f, .34f, .38f, 1};
    Box({0, -.3f, 0}, 56, 60, .3f, ground);
    Box({0, 0, 0}, StudyRoadWidth, 48, .02f, road);

    for (int side : {-1, 1})
        Box({side * (StudyRoadWidth * .5f + 1), 0, 0}, 2, 48, .025f, {.52f, .53f, .52f, 1});

    // Exactly one building: 8 x 10 m footprint, 3 x 3.5 m floors, 3 m roof rise.
    // Facade faces the road (-X). No generated plots, signs, garden or street furniture.
    const size_t buildingBegin = m_faces.size();
    Box({14, 0, 0}, 8, 10, 10.5f, stone);
    Block({14, 0, 0}, 8, 10, 13.5f);
    Quad({9.6f, 10.5f, -5.4f}, {9.6f, 10.5f, 5.4f}, {14, 13.5f, 5.4f}, {14, 13.5f, -5.4f}, roof);
    Quad({14, 13.5f, -5.4f}, {14, 13.5f, 5.4f}, {18.4f, 10.5f, 5.4f}, {18.4f, 10.5f, -5.4f}, roof);
    Tri({10, 10.5f, 5}, {18, 10.5f, 5}, {14, 13.5f, 5}, stone);
    Tri({18, 10.5f, -5}, {10, 10.5f, -5}, {14, 13.5f, -5}, stone);

    for (int floor = 0; floor < 3; ++floor)
    {
        const float y = floor * 3.5f;

        if (floor > 0)
            Box({14, y - .10f, 0}, 8.10f, 10.10f, .15f, {.47f, .49f, .49f, 1});

        for (int side : {-1, 1})
        {
            const float z = side * 2.8f;
            Quad({9.98f, y + 1, z - .65f}, {9.98f, y + 2.4f, z - .65f}, {9.98f, y + 2.4f, z + .65f},
                 {9.98f, y + 1, z + .65f}, {.19f, .24f, .27f, 1}, false);
        }
    }

    Quad({9.96f, .02f, -.6f}, {9.96f, 2.2f, -.6f}, {9.96f, 2.2f, .6f}, {9.96f, .02f, .6f}, {.28f, .23f, .19f, 1},
         false);
    RegisterFadeBuilding(buildingBegin);

    // Plain wall segment, not the complete fortifications. No towers or gate yet.
    Box({0, 0, -25}, 48, 3, 30, {.48f, .51f, .52f, 1});
    Block({0, 0, -25}, 48, 3, 30);
}

void PrototypeWorld::ResetStudy()
{
    if (m_crystalCave)
        return;

    if (m_districtWorld)
    {
        const bool templeReview = TempleReviewStart && m_activeDistrict == 5;
        m_reviewCore = templeReview ? 9 : 0;
        VisitDistrictCore(templeReview ? 15 : 11);
        return;
    }

    // Map overview belongs to key 1; R only resets a walking position.
    if (m_districtPlan || m_layoutStudy)
        return;

    if (!m_scaleStudy)
    {
        FollowPlayer();
        return;
    }

    m_player = m_lodgingStudy ? V{216, .04f, 0} : m_marketStudy ? V{177, .04f, 3.8f} : V{0, .04f, 8};
    m_moving = false;
    m_stride = 0;
    m_facing = m_marketStudy ? 0 : 3.14159265f;

    if (m_lodgingStudy)
        m_facing = 1.5707963f;

    for (auto &building : m_fadeBuildings)
    {
        building.opacity = 1.f;
        building.hold = 0;
    }

    StudyFocus(2);
}

void PrototypeWorld::StudyFocus(int view)
{
    // N is the sole station shortcut in the lodging sample.
    if (m_lodgingStudy && view == 6)
        return;

    if (m_lodgingStudy && view != 2 && view != 3)
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = view;
        m_cameraHeight = 4;
        m_yaw = .12f;
        m_pitch = 1.05f;
        m_cameraX = 180;
        m_cameraZ = 0;
        m_zoom = 1.6f;

        if (view == 4)
        {
            m_cameraX = 89;
            m_cameraZ = -18;
            m_zoom = 5;
        }

        if (view == 5)
        {
            m_cameraX = 107;
            m_cameraZ = 23;
            m_zoom = 4;
        }

        if (view == 11)
        {
            m_cameraX = 180;
            m_zoom = 3.2f;
        }

        if (view == 7)
        {
            m_cameraX = 252;
            m_zoom = 3.2f;
        }

        if (view == 10)
        {
            m_cameraX = 225;
            m_cameraZ = 16;
            m_zoom = 5;
        }

        return;
    }

    if (view == 11 && m_marketStudy)
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = 11;
        m_cameraX = 180;
        m_cameraZ = 0;
        m_cameraHeight = 4;
        m_yaw = .15f;
        m_pitch = 1.05f;
        m_zoom = 3.2f;
        return;
    }

    if (view == 10 && m_marketStudy)
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = 10;
        m_cameraX = 122;
        m_cameraZ = 0;
        m_cameraHeight = 5;
        m_yaw = .15f;
        m_pitch = 1.05f;
        m_zoom = 3.4f;
        return;
    }

    if (view == 7 && m_marketStudy)
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = 7;
        m_cameraX = 122;
        m_cameraZ = -76;
        m_cameraHeight = 5;
        m_yaw = .15f;
        m_pitch = 1.05f;
        m_zoom = 3.4f;
        return;
    }

    if (view == 6 && m_marketStudy)
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = 6;
        m_cameraX = 66;
        m_cameraZ = -76;
        m_cameraHeight = 6;
        m_yaw = .15f;
        m_pitch = 1.05f;
        m_zoom = 3.4f;
        return;
    }

    if (view == 5 && m_marketStudy)
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = 5;
        m_cameraX = 66;
        m_cameraZ = 0;
        m_cameraHeight = 6;
        m_yaw = .15f;
        m_pitch = 1.05f;
        m_zoom = 3.f;
        return;
    }

    if (view == 4 && m_marketStudy)
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = 4;
        m_cameraX = 0;
        m_cameraZ = -74;
        m_cameraHeight = 6;
        m_yaw = .15f;
        m_pitch = 1.05f;
        m_zoom = 3.4f;
        return;
    }

    if (view < 1 || view > 3)
        return;

    if (view == 1)
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = 1;
        m_cameraX = 0;
        m_cameraZ = -5;
        m_cameraHeight = 9;
        m_yaw = .4f;
        m_pitch = .8f;
        m_zoom = 3.6f;

        if (m_marketStudy)
        {
            m_cameraX = 90;
            m_cameraZ = -34;
            m_cameraHeight = 5;
            m_yaw = .1f;
            m_pitch = 1.05f;
            m_zoom = 1.3f;
        }

        return;
    }

    // Repeatable A/B camera presets; switching them never teleports the player.
    m_walkZoom = 10.f;
    m_yaw = .4f;
    m_pitch = view == 2 ? .7f : 1.05f;
    FollowPlayer();
    m_view = view;
}

void PrototypeWorld::DrawStudyMeasures()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());

    if (m_marketStudy)
    {
        for (const auto &landmark : m_landmarks)
        {
            if (!ActorActive(landmark.actor))
                continue;

            const Point p = Project(landmark.position);

            if (p.x < 75 || p.x > w - 75 || p.y < 110 || p.y > h - 120)
                continue;

            m_renderer.Rect(p.x - 72, p.y - 12, 144, 24, {.05f, .07f, .09f, .92f});
            m_renderer.Text(p.x - 66, p.y - 10, std::wstring(landmark.name), {.92f, .86f, .68f, 1}, 13, 132);
        }

        return;
    }

    const Color ink = {.84f, .73f, .46f, 1};
    const auto ruler = [&](V a, V b, const wchar_t *caption) {
        const Point p = Project(a), q = Project(b);
        m_renderer.Line(p, q, 1.5f, ink);

        for (Point end : {p, q})
            m_renderer.Line({end.x - 4, end.y - 3}, {end.x + 4, end.y + 3}, 1.5f, ink);
        const Point label = {(p.x + q.x) * .5f + 8, (p.y + q.y) * .5f};

        if (label.x < 8 || label.x > w - 160 || label.y < 110 || label.y > h - 110)
            return;

        m_renderer.Rect(label.x - 4, label.y - 3, 152, 24, {.07f, .09f, .10f, .9f});
        m_renderer.Text(label.x, label.y, std::wstring(caption), ink, 13, 144);
    };
    ruler({-StudyRoadWidth / 2, .05f, 14}, {StudyRoadWidth / 2, .05f, 14}, L"도로 폭 12 m");
    ruler({-24, 0, -23.4f}, {-24, 30, -23.4f}, L"성벽 높이 30 m");
    ruler({19, 0, 5.5f}, {19, 10.5f, 5.5f}, L"3층 외벽 10.5 m");

    // Reference ticks measure five-metre walking intervals, not a decorated road surface.
    for (int z = -15; z <= 20; z += 5)
    {
        const Point a = Project({-5.8f, .04f, static_cast<float>(z)});
        const Point b = Project({-4.8f, .04f, static_cast<float>(z)});
        m_renderer.Line(a, b, 1, ink);
    }
}

void PrototypeWorld::DrawStudyHud()
{
    if (!m_showHud)
        return;

    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const Color panel = {.05f, .07f, .09f, .92f}, white = {.91f, .92f, .90f, 1}, muted = {.69f, .75f, .77f, 1};
    m_renderer.Rect(20 * u, 20 * u, 312 * u, 73 * u, panel);
    const bool northBlock = m_marketStudy && (m_observing ? m_cameraZ : m_player.z) < -42;
    const bool eastBlock = m_marketStudy && (m_observing ? m_cameraX : m_player.x) > 34;
    const bool exchangeBlock = m_marketStudy && (m_observing ? m_cameraX : m_player.x) > 98;
    const bool logisticsBlock = m_lodgingStudy && (m_observing ? m_cameraX : m_player.x) >= 214;
    const bool stationBlock = m_marketStudy && !logisticsBlock && (m_observing ? m_cameraX : m_player.x) > 146;
    const wchar_t *marketTitle = m_lodgingStudy  ? (logisticsBlock ? L"19 · 도매·물류 거리"
                                                    : stationBlock ? L"18 · 공용 승강장"
                                                                   : L"17 · 숙박·주거 거리")
                                 : stationBlock  ? L"5구역 · 공용 승강장"
                                 : exchangeBlock ? (northBlock ? L"5구역 · 환전소 거리" : L"5구역 · 지부 골목")
                                 : eastBlock     ? (northBlock ? L"5구역 · 탐험가 길드 본점" : L"5구역 · 생활시설 거리")
                                 : northBlock    ? L"5구역 · 여관과 공방 거리"
                                                 : L"5구역 · 컴멜비 시장 거리";
    m_renderer.Text(36 * u, 30 * u,
                    m_marketStudy   ? marketTitle
                    : m_streetStudy ? L"2단계 · 성벽 안쪽 거리"
                                    : L"1단계 · 크기와 카메라",
                    white, 23 * u, 286 * u);
    const std::wstring summary = m_lodgingStudy ? L"세 블록 / 건물 " + std::to_wstring(m_houses) + L"동 · 일반 지부 3곳"
                                 : m_marketStudy
                                     ? L"연결된 일곱 블록 / 건물 " + std::to_wstring(m_houses) + L"동 · 노점 4개"
                                 : m_streetStudy ? L"건물 6채 / 골목 4곳 / 자동 반투명"
                                                 : L"건물 자동 반투명 · 항상 적용";
    m_renderer.Text(36 * u, 66 * u, summary, muted, 13 * u, 286 * u);
    const wchar_t *mode = m_observing ? L"전체 비율 관찰" : L"플레이어 보행";
    std::wostringstream camera;
    camera << L"각도 " << static_cast<int>(m_pitch * 180 / 3.14159265f) << L"°  ·  화면 폭 " << std::fixed
           << std::setprecision(1) << w / Scale() << L" m";
    m_renderer.Rect(w - 320 * u, 20 * u, 300 * u, 73 * u, panel);
    m_renderer.Text(w - 304 * u, 31 * u, std::wstring(mode), white, 18 * u, 270 * u);
    m_renderer.Text(w - 304 * u, 63 * u, camera.str(), muted, 13 * u, 270 * u);

    if (stationBlock)
    {
        m_renderer.Rect(w - 332 * u, 104 * u, 312 * u, 111 * u, panel);
        m_renderer.Text(w - 320 * u, 112 * u, L"대기 마차: 일반 3대 · 귀족칸 1대", white, 15 * u, 290 * u);
        m_renderer.Text(w - 320 * u, 139 * u, L"일반 250스톤 / 바바리안 500스톤", muted, 14 * u, 290 * u);
        m_renderer.Text(w - 320 * u, 164 * u, L"귀족칸: 평민 이용 불가", muted, 14 * u, 290 * u);
        m_renderer.Text(w - 320 * u, 190 * u, L"외관 검토 중 · 매표와 출발은 추후 구현", muted, 12 * u, 290 * u);
    }

    m_renderer.Rect(20 * u, h - 215 * u, w - 40 * u, 85 * u, panel);
    m_renderer.Text(36 * u, h - 204 * u, L"WASD 이동 · LeftShift 달리기 · 휠 확대 · Q/E 회전 · V 각도 · R 시작 위치",
                    white, 14 * u, w - 72 * u);
    m_renderer.Text(
        36 * u, h - 178 * u,
        m_lodgingStudy ? L"1 전체  2 보행  3 높은 보행  4 여관  5 주거  N 승강장  7 도매·물류  B 물류 지부"
        : m_marketStudy
            ? L"1 전체  2 보행  3 높은 보행  4 여관·공방  5 생활시설  6 본점  7 환전소  B 지부  N 승강장  0 초기화  8 배치도  9 거리"
            : L"1 전체   2 기본 보행   3 높은 보행   0 시장 거리   8 배치도   9 거리 샘플   F1 장소/치수   H 안내",
        muted, 13 * u, w - 72 * u);
    m_renderer.Text(
        36 * u, h - 153 * u,
        m_lodgingStudy
            ? L"K 전체 보행 · J 세 블록 샘플 · R 연결로 · P 배치안 · 0 기존 장면 · F1 장소 · F10 성능 · F9 GPU 비교"
        : m_marketStudy ? L"K 전체 보행 · J 세 블록 샘플 · P 배치안 · R 승강장 앞 · F1 장소 · F10 성능 · F9 GPU 비교"
                        : L"검토 기준: 캐릭터 2 m / 도로 12 m / 층고 3.5 m / 성벽 30 m / F9 GPU 인스턴싱 비교",
        muted, 12 * u, w - 72 * u);
}
