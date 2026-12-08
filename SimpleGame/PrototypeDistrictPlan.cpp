#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

void PrototypeWorld::SelectDistrictPlan()
{
    m_activeDistrict = 5;
    m_districtWorld = false;
    m_lodgingStudy = false;
    BuildDistrictPlan();
    m_labels = true;
    m_moving = false;
    m_stride = 0;
    DistrictPlanFocus(1);
}

void PrototypeWorld::BuildDistrictPlan()
{
    m_districtPlan = true;
    m_layoutStudy = true;
    m_marketStudy = false;
    m_scaleStudy = false;
    m_streetStudy = false;
    m_faces.clear();
    m_obstacles.clear();
    m_landmarks.clear();
    m_roads.clear();
    ResetActors();
    m_fadeBuildings.clear();
    m_buildingInstances.clear();
    m_marketLamps.clear();
    m_planLots.clear();
    m_houses = 0;

    // Reuse the approved city boundary, including the reduced imperial district.
    // Four planning units per city-map unit is magnification, NOT a metre conversion.
    DefineDistrictBoundaries();
    const int number = m_districtWorld ? m_activeDistrict : 5;
    const auto &plan = CityDistricts::Plan(number);
    const bool outer = CityDistricts::IsOuter(number), plaza = CityDistricts::HasPlaza(number);
    const bool imperialCenter = number == 1, rural = number == 6;
    const bool legacy = number == 5 || number == 7;
    const auto district = m_districts[number - 1];
    m_boundary = district.boundary;

    for (V &p : m_boundary)
    {
        p.x *= 4;
        p.z *= 4;
    }

    m_districts.clear();
    m_districts.push_back({plan.name,
                           number == 5 ? V{0, 0, 500} : V{district.center.x * 4, 0, district.center.z * 4},
                           m_boundary,
                           rural ? Color{.32f, .41f, .27f, 1} : Color{.27f, .29f, .28f, 1}});
    const auto cross = [](V a, V b, V c) { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); };

    // Exact concave outline: do not fill the imperial district's circular cutout.
    std::vector<size_t> indices;

    for (size_t i = 0; i < m_boundary.size(); ++i)
        indices.push_back(i);

    while (indices.size() > 3)
    {
        bool found = false;

        for (size_t i = 0; i < indices.size(); ++i)
        {
            const size_t ia = indices[(i + indices.size() - 1) % indices.size()];
            const size_t ib = indices[i], ic = indices[(i + 1) % indices.size()];
            const V a = m_boundary[ia], b = m_boundary[ib], c = m_boundary[ic];

            if (cross(a, b, c) <= .00001f)
                continue;

            bool occupied = false;

            for (size_t k : indices)
                if (k != ia && k != ib && k != ic && cross(a, b, m_boundary[k]) >= -.00001f &&
                    cross(b, c, m_boundary[k]) >= -.00001f && cross(c, a, m_boundary[k]) >= -.00001f)
                {
                    occupied = true;
                    break;
                }

            if (occupied)
                continue;

            Tri(a, b, c, m_districts[0].ground, false);
            indices.erase(indices.begin() + i);
            found = true;
            break;
        }

        if (!found)
            throw std::runtime_error("Invalid district plan outline");
    }

    Tri(m_boundary[indices[0]], m_boundary[indices[1]], m_boundary[indices[2]], m_districts[0].ground, false);

    constexpr float Pi = 3.14159265359f;
    const float inner = 4 * 90.f * std::sqrt(.70f);
    const auto point = [&](float t, float u) -> V {
        if (imperialCenter) return {-224.f + 448.f * u, 0, -198.f + 396.f * t};
        const float a = (plan.innerStart + (plan.innerEnd - plan.innerStart) * u) * Pi / 180;
        const float b = (plan.outerStart + (plan.outerEnd - plan.outerStart) * u) * Pi / 180;
        const float near = outer ? 700.f : inner, far = outer ? 1040.f : 700.f;
        return {near * std::cos(a) * (1 - t) + far * std::cos(b) * t, 0,
                near * std::sin(a) * (1 - t) + far * std::sin(b) * t};
    };
    const auto stroke = [&](V a, V b, float width, float y, Color color) {
        const float dx = b.x - a.x, dz = b.z - a.z, length = std::hypot(dx, dz);

        if (length < .001f)
            return;

        const float nx = -dz / length * width * .5f, nz = dx / length * width * .5f;
        Quad({a.x + nx, y, a.z + nz}, {a.x - nx, y, a.z - nz}, {b.x - nx, y, b.z - nz}, {b.x + nx, y, b.z + nz}, color,
             false);
    };

    for (size_t i = 0; i < m_boundary.size(); ++i)
        stroke(m_boundary[i], m_boundary[(i + 1) % m_boundary.size()], 2, .20f, {.69f, .66f, .53f, 1});

    const float levels[] = {.06f, .36f, .69f, .94f};
    const float seams[4][8] = {{.02f, .15f, .30f, .45f, .61f, .76f, .88f, .98f},
                               {.02f, .14f, .28f, .44f, .59f, .73f, .87f, .98f},
                               {.02f, .16f, .31f, .46f, .62f, .77f, .89f, .98f},
                               {.02f, .15f, .29f, .45f, .60f, .75f, .88f, .98f}};

    // Parcel edges shift at junctions. Interior alleys will be authored after review.
    const wchar_t *names[21] = {L"01 대로 상업", L"02 전문 점포",   L"03 길드 본점",   L"04 환전소",    L"05 혼합 상업",
                                L"06 행정·생활", L"07 중산층 주거", L"08 골목 상업",   L"09 기존 지부", L"10 여관·주점",
                                L"11 전문 상점", L"12 시장",        L"13 점포·주거",   L"14 공방 상가", L"15 외곽 혼합",
                                L"16 신전",       L"17 숙박·주거",   L"18 공용 승강장", L"19 도매·물류", L"20 여관·공방",
                                L"21 공방·주거"};
    const auto isAnchor = [](int i) { return i == 2 || i == 3 || i == 5 || i == 8 || i == 11 || i == 17 || i == 19; };
    const wchar_t *ravigionNames[21] = {
        L"01 대로 생활상가",  L"02 탐험 장비 거리", L"03 길드 본점",   L"04 환전소 거리",    L"05 시민 주거",
        L"06 행정·생활",      L"07 밀집 주거",      L"08 주거 골목",   L"09 길드 지부 골목", L"10 탐험가 여관",
        L"11 원정 준비 상가", L"12 차원광장",       L"13 시민 주거",   L"14 수선·공방",      L"15 안쪽 주거",
        L"16 신전",           L"17 숙박·주거",      L"18 공용 승강장", L"19 마탑",           L"20 여관·공방",
        L"21 낡은 주거"};

    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 7; ++col)
        {
            const int id = row * 7 + col;
            std::array<V, 4> corners = {
                point(levels[row], seams[row][col]), point(levels[row + 1], seams[row + 1][col]),
                point(levels[row + 1], seams[row + 1][col + 1]), point(levels[row], seams[row][col + 1])};

            if (cross(corners[0], corners[1], corners[2]) < 0)
                std::reverse(corners.begin(), corners.end());
            std::array<V, 4> inset{};

            for (size_t i = 0; i < 4; ++i)
            {
                const V prev = corners[(i + 3) % 4], p = corners[i], next = corners[(i + 1) % 4];
                const float ax = p.x - prev.x, az = p.z - prev.z, bx = next.x - p.x, bz = next.z - p.z;
                const float al = std::hypot(ax, az), bl = std::hypot(bx, bz), det = ax * bz - az * bx;

                if (al < .01f || bl < .01f || std::abs(det) < .001f)
                    throw std::runtime_error("Degenerate district parcel");

                // Nine planning units leave clearance around the twelve-unit main road.
                const V a = {p.x - az / al * 9, .12f, p.z + ax / al * 9};
                const V b = {p.x - bz / bl * 9, .12f, p.z + bx / bl * 9};
                const float t = ((b.x - a.x) * bz - (b.z - a.z) * bx) / det;
                inset[i] = {a.x + ax * t, .12f, a.z + az * t};
            }

            V center = {0, .3f, 0};

            for (V p : inset)
            {
                center.x += p.x * .25f;
                center.z += p.z * .25f;
            }

            const bool anchor = isAnchor(id);
            const bool hasBranch = id != 2; // D guild headquarters replaces this block's ordinary branch.
            Color color = anchor ? Color{.56f, .43f, .27f, 1} : Color{.38f, .43f, .42f, 1};

            if (!anchor && (id == 6 || id == 12 || id == 20))
                color = {.37f, .43f, .49f, 1};

            if (!anchor && (id == 15 || id == 16 || id == 18))
                color = {.44f, .37f, .33f, 1};

            if (id == 17)
                color = {.48f, .39f, .56f, 1};
            if (!plaza && id == 15)
                color = {.62f, .59f, .43f, 1};
            const wchar_t *label = outer ? ravigionNames[id] : names[id];
            if (id == 18 && number != 7) label = names[id];
            if (id == 11 && number == 14) label = L"12 시민 생활 광장";
            if (id == 11 && imperialCenter) label = L"12 왕궁 앞 광장";
            if (id == 18 && imperialCenter) label = L"19 황도 상점가";
            if (id == 11 && rural) label = L"12 농경 마을과 방앗간";
            if (id == 18 && rural) label = L"19 키아르비스 휴양지";
            if (id == 3 && number == 2) label = L"04 알미너스 중앙 거래소";
            if (id == 3 && number == 3) label = L"04 알미너스 은행";
            if (id == 11 && number == 4) label = L"12 장인 시장";
            Quad(inset[0], inset[1], inset[2], inset[3],
                 !m_districtWorld ? color : rural ? Color{.36f, .44f, .29f, 1} : Color{.30f, .32f, .31f, 1}, false);

            for (size_t i = 0; i < 4; ++i)
                stroke(inset[i], inset[(i + 1) % 4], anchor ? 1.5f : .8f, .16f,
                       m_districtWorld ? Color{.38f, .40f, .38f, 1}
                       : anchor        ? Color{.87f, .68f, .39f, 1}
                                       : Color{.53f, .57f, .54f, 1});

            // Pale diamond reserves one ordinary branch inside every non-HQ block.
            // It is a planning marker, not another generated building.
            if (hasBranch && !m_districtWorld)
            {
                Cylinder({center.x, .20f, center.z}, 4.2f, .13f, {.73f, .84f, .78f, 1}, 4);
                Cylinder({center.x, .34f, center.z}, 2.2f, .08f, {.18f, .31f, .29f, 1}, 4);
            }

            m_planLots.push_back({label, center, inset, color, anchor, hasBranch});
        }

    const auto road = [&](V a, V b, float width) {
        RoadStrip({a, b}, width, .09f,
                  m_districtWorld ? Color{.43f, .44f, .41f, 1}
                  : width > 10    ? Color{.78f, .68f, .44f, 1}
                                  : Color{.57f, .57f, .51f, 1},
                  m_planRoads, true);
    };

    for (int row = 0; row < 4; ++row)
    {
        std::vector<V> path;

        for (int col = 0; col < 7; ++col)
            for (int step = 0; step < 16; ++step)
            {
                const float a = seams[row][col], span = seams[row][col + 1] - a;
                path.push_back(point(levels[row], a + span * step / 16));
            }

        path.push_back(point(levels[row], seams[row][7]));
        RoadStrip(path, 8, .09f, m_districtWorld ? Color{.43f, .44f, .41f, 1} : Color{.57f, .57f, .51f, 1}, m_planRoads,
                  true);
    }

    for (int col = 0; col < 8; ++col)
    {
        std::vector<V> path;

        for (int row = 0; row < 4; ++row)
            path.push_back(point(levels[row], seams[row][col]));
        const float width = col == 3 ? (imperialCenter ? 16.f : 12.f) : 6.f;
        RoadStrip(path, width, .09f,
                  m_districtWorld ? Color{.43f, .44f, .41f, 1}
                  : width > 10    ? Color{.78f, .68f, .44f, 1}
                                  : Color{.57f, .57f, .51f, 1},
                  m_planRoads, true);
    }

    // Connections are to neighbouring districts, never to the outside city wall.
    if (!legacy)
    {
        road(point(0, seams[0][3]), point(levels[0], seams[0][3]), 12);
        m_districtGate = point(.035f, seams[0][3]);
        return;
    }
    const V imperial = point(0, seams[0][3]), east = point(levels[1], 0), west = point(levels[2], 1);
    const V south = point(1, seams[3][3]), southWest = point(1, seams[3][6]);
    road(imperial, point(levels[0], seams[0][3]), 12);
    road(east, point(levels[1], seams[1][0]), 8);
    road(west, point(levels[2], seams[2][7]), 8);
    if (!outer)
    {
        road(south, point(levels[3], seams[3][3]), 12);
        road(southWest, point(levels[3], seams[3][6]), 8);
    }
    m_districtGate = outer ? point(.035f, seams[0][3]) : point(.965f, seams[3][6]);
    const V entries[] = {imperial, east, west, south, southWest};
    const wchar_t *entryNames[] = {L"1구역 카르논 연결", L"6구역 노움트리 연결", L"4구역 컴멜비 연결",
                                   L"8구역 라비기온 연결", L"7구역 라비기온 연결"};
    if (outer)
    {
        entryNames[0] = L"5구역 컴멜비 연결";
        entryNames[1] = L"8구역 방향";
        entryNames[2] = L"14구역 방향";
        entryNames[3] = entryNames[4] = L"라프도니아 외성 방향";
    }

    for (int i = 0; i < 5; ++i)
    {
        const V p = entries[i];
        Cylinder({p.x, .22f, p.z}, 3.5f, .15f, {.41f, .72f, .70f, 1}, 8);
        AddLandmark({{p.x, .5f, p.z}, entryNames[i]});
    }
}

void PrototypeWorld::DistrictPlanFocus(int view)
{
    // Station and branch use N/B consistently; numeric aliases are unbound.
    if (view == 6 || view == 7)
        return;

    if (view == 11)
        view = 6; // N: same station shortcut as the walking prototype.
    if (view == 10)
        view = 7; // B: ordinary branch.
    if (view < 1 || view > 7)
        return;

    m_observing = true;
    m_view = view;
    m_cameraX = 0;
    m_cameraZ = 435;
    m_cameraHeight = 0;
    m_yaw = 0;
    m_pitch = view == 2 ? 1.05f : 1.5707963f;
    m_zoom = .43f;

    if (view >= 3)
    {
        const int lots[] = {11, 2, 5, 17, 8}; // Market, HQ/exchange, civic, station, branch.
        const V p = m_planLots[lots[view - 3]].center;
        m_cameraX = p.x;
        m_cameraZ = p.z;
        m_zoom = 1.1f;
    }
}

void PrototypeWorld::DrawDistrictPlanHud()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const Color ink = {.04f, .06f, .08f, .92f}, white = {.94f, .91f, .83f, 1}, muted = {.74f, .79f, .78f, 1};

    if (m_labels)
    {
        for (const auto &lot : m_planLots)
        {
            const Point p = Project(lot.center);

            if (p.x < 55 * u || p.x > w - 55 * u || p.y < 120 * u || p.y > h - 120 * u)
                continue;

            std::wstring name = lot.name;
            const bool detail = m_zoom >= .75f;

            if (!detail)
                name = name.substr(0, name.find(L' '));
            else if (lot.hasBranch)
                name += L" · 지부";
            const float width = (detail ? 126.f : 30.f) * u;
            m_renderer.Rect(p.x - width * .5f, p.y - 11 * u, width, 22 * u, ink);
            m_renderer.Text(p.x - width * .5f + 4 * u, p.y - 9 * u, name,
                            lot.anchor ? Color{1.f, .78f, .43f, 1} : white, 12 * u, width - 8 * u);
        }

        for (const auto &entry : m_landmarks)
        {
            if (!ActorActive(entry.actor))
                continue;

            const Point p = Project(entry.position);

            if (p.x < 65 * u || p.x > w - 65 * u || p.y < 120 * u || p.y > h - 113 * u)
                continue;

            m_renderer.Rect(p.x - 61 * u, p.y - 10 * u, 122 * u, 20 * u, ink);
            m_renderer.Text(p.x - 57 * u, p.y - 8 * u, std::wstring(entry.name), {.56f, .89f, .86f, 1}, 11 * u,
                            114 * u);
        }
    }

    if (!m_showHud)
        return;

    m_renderer.Rect(20 * u, 18 * u, w - 40 * u, 82 * u, ink);
    m_renderer.Text(36 * u, 27 * u, L"5구역 컴멜비 · 주요 도로와 블록 분산 배치안", white, 22 * u, w - 72 * u);
    m_renderer.Text(36 * u, 56 * u,
                    L"12 시장 · 20 여관/공방 · 06 행정/생활 · 03 본점 · 04 환전소 · 09 지부 · 18 승강장 · 16 신전", white, 13 * u,
                    w - 72 * u);
    m_renderer.Text(36 * u, 79 * u, L"마름모: 일반 지부 20곳(03 본점 제외) / 01~21 블록 / 청록: 구역 연결점 5곳", muted,
                    12 * u, w - 72 * u);
    m_renderer.Rect(20 * u, h - 213 * u, w - 40 * u, 83 * u, ink);
    m_renderer.Text(36 * u, h - 204 * u, L"1 전체 · 2 사선 · 3 시장 · 4 본점/환전 · 5 행정 · N 승강장 · B 지부", white,
                    13 * u, w - 72 * u);
    m_renderer.Text(36 * u, h - 179 * u,
                    L"WASD 지도 이동 · 휠 확대 · Q/E 회전 · V 각도 · L 도로 · F1 명칭 · F10 성능 · H 안내", muted,
                    13 * u, w - 72 * u);
    m_renderer.Text(36 * u, h - 154 * u,
                    L"K 5구역 전체 보행 · J 세 블록 샘플 · P 이 배치안 · 0 기존 블록 · 8 도시 구역도 · 9 거리", muted,
                    12 * u, w - 72 * u);
}
