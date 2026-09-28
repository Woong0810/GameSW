#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

void PrototypeWorld::SelectStudy(bool layout)
{
    m_districtWorld = false;
    m_lodgingStudy = false;
    m_districtPlan = false;
    m_marketStudy = false;
    m_layoutStudy = layout;
    m_moving = false;
    m_stride = 0;

    if (layout)
    {
        BuildLayoutStudy();
        m_labels = true;
        LayoutFocus(2);
    }
    else
    {
        BuildStreetStudy();
        m_labels = false;
        ResetStudy();
    }
}

void PrototypeWorld::DefineDistrictBoundaries()
{
    m_boundary.clear();

    // Compressed planning coordinates, NOT metres or a walkable city simulation.
    m_districts = {{L"1 황도 · 카르논", {0, 0, 0}, {}, {.65f, .59f, .44f, 1}},
                   {L"2 컴멜비", {72, 0, -113}, {}, {.50f, .44f, .36f, 1}},
                   {L"3 컴멜비", {-88, 0, -109}, {}, {.55f, .48f, .39f, 1}},
                   {L"4 컴멜비", {-135, 0, 18}, {}, {.51f, .45f, .37f, 1}},
                   {L"5 컴멜비", {0, 0, 135}, {}, {.57f, .50f, .40f, 1}},
                   {L"6 노움트리", {125, 0, 20}, {}, {.27f, .52f, .25f, 1}},
                   {L"7 라비기온", {-142, 0, 178}, {}, {.39f, .43f, .46f, 1}},
                   {L"8 라비기온", {30, 0, 220}, {}, {.43f, .46f, .49f, 1}},
                   {L"9 라비기온", {190, 0, 135}, {}, {.38f, .42f, .44f, 1}},
                   {L"10 라비기온", {228, 0, -35}, {}, {.44f, .47f, .49f, 1}},
                   {L"11 라비기온", {125, 0, -185}, {}, {.40f, .44f, .47f, 1}},
                   {L"12 라비기온", {-65, 0, -215}, {}, {.44f, .48f, .50f, 1}},
                   {L"13 라비기온", {-193, 0, -110}, {}, {.38f, .42f, .46f, 1}},
                   {L"14 구역 · 추후 확정", {-226, 0, 35}, {}, {.33f, .34f, .35f, 1}}};

    // Authored from the supplied diagram: core disk, inner band, outer band.
    // Shared 1-degree samples keep adjoining arcs identical, including at the seam.
    const auto polar = [](float radius, int degree) -> V {
        const float angle = ((degree % 360 + 360) % 360) * 3.14159265359f / 180;
        return {radius * std::cos(angle), 0, radius * std::sin(angle)};
    };
    const auto arc = [&](std::vector<V> &poly, float radius, int first, int last) {
        const int step = first <= last ? 1 : -1;

        for (int a = first;; a += step)
        {
            poly.push_back(polar(radius, a));

            if (a == last)
                break;
        }
    };
    const auto band = [&](int number, int innerStart, int innerEnd, int outerStart, int outerEnd, float innerRadius,
                          float outerRadius) {
        auto &poly = m_districts[number - 1].boundary;
        arc(poly, outerRadius, outerStart, outerEnd);
        arc(poly, innerRadius, innerEnd, innerStart);
    };

    // Scale area, not diameter: keep 70% of the previous 90-unit-radius core.
    const float coreRadius = 90.f * std::sqrt(.70f);
    arc(m_boundary, 260, 0, 359);
    arc(m_districts[0].boundary, coreRadius, 0, 359);
    band(2, -92, -27, -94, -28, coreRadius, 175);
    band(3, 194, 268, 196, 266, coreRadius, 175);
    band(4, 124, 194, 125, 196, coreRadius, 175);
    band(5, 58, 124, 54, 125, coreRadius, 175);

    // The ring arc is the actual district boundary; the chord is an internal line.
    band(6, -27, 58, -28, 54, coreRadius, 175);
    band(7, 100, 146, 99, 147, 175, 260);
    band(8, 54, 100, 56, 99, 175, 260);
    band(9, 12, 54, 11, 56, 175, 260);
    band(10, -38, 12, -38, 11, 175, 260);
    band(11, -86, -38, -86, -38, 175, 260);
    band(12, -124, -86, -124, -86, 175, 260);
    band(13, -170, -124, -169, -124, 175, 260);
    band(14, 146, 190, 147, 191, 175, 260);
}

void PrototypeWorld::ToggleLayoutRoads()
{
    if (m_districtPlan)
    {
        m_planRoads = !m_planRoads;
        BuildDistrictPlan();
    }
    else if (m_layoutStudy)
    {
        m_layoutRoads = !m_layoutRoads;
        BuildLayoutStudy();
    }
}

void PrototypeWorld::BuildLayoutStudy()
{
    ResetActors();
    m_buildingInstances.clear();
    m_districtPlan = false;
    m_layoutStudy = true;
    m_scaleStudy = false;
    m_streetStudy = false;
    m_faces.clear();
    m_obstacles.clear();
    m_landmarks.clear();
    m_roads.clear();
    m_fadeBuildings.clear();
    m_houses = 0;
    DefineDistrictBoundaries();
    const auto polar = [](float radius, int degree) -> V {
        const float angle = ((degree % 360 + 360) % 360) * 3.14159265359f / 180;
        return {radius * std::cos(angle), 0, radius * std::sin(angle)};
    };

    // Annular and bent regions are concave. A triangle fan would paint across
    // the core/adjacent districts, so triangulate actual boundaries with ear clipping.
    const auto cross = [](V a, V b, V c) { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); };

    for (auto &district : m_districts)
    {
        const auto &poly = district.boundary;
        std::vector<size_t> remaining;

        for (size_t k = 0; k < poly.size(); ++k)
            remaining.push_back(k);

        while (remaining.size() > 3)
        {
            bool found = false;

            for (size_t k = 0; k < remaining.size(); ++k)
            {
                const size_t ia = remaining[(k + remaining.size() - 1) % remaining.size()];
                const size_t ib = remaining[k], ic = remaining[(k + 1) % remaining.size()];
                const V a = poly[ia], b = poly[ib], c = poly[ic];

                if (cross(a, b, c) <= .00001f)
                    continue;

                bool occupied = false;

                for (size_t index : remaining)
                {
                    if (index == ia || index == ib || index == ic)
                        continue;

                    const V p = poly[index];

                    if (cross(a, b, p) >= -.00001f && cross(b, c, p) >= -.00001f && cross(c, a, p) >= -.00001f)
                    {
                        occupied = true;
                        break;
                    }
                }

                if (occupied)
                    continue;

                Tri(a, b, c, district.ground, false);
                remaining.erase(remaining.begin() + k);
                found = true;
                break;
            }

            if (!found)
                throw std::runtime_error("Invalid authored district boundary");
        }

        Tri(poly[remaining[0]], poly[remaining[1]], poly[remaining[2]], district.ground, false);
    }

    const auto edge = [&](V a, V b, float width, Color color) {
        const float length = std::hypot(b.x - a.x, b.z - a.z);

        if (length < .01f)
            return;

        Box({(a.x + b.x) / 2, .03f, (a.z + b.z) / 2}, length, width, .04f, color, std::atan2(b.z - a.z, b.x - a.x));
    };

    for (size_t i = 0; i < m_districts.size(); ++i)
    {
        const auto &poly = m_districts[i].boundary;

        for (size_t k = 0; k < poly.size(); ++k)
            edge(poly[k], poly[(k + 1) % poly.size()], i == 13 ? 4.f : 1.4f,
                 i == 13 ? Color{.72f, .42f, .32f, 1} : Color{.19f, .23f, .25f, 1});
    }

    for (size_t k = 0; k < m_boundary.size(); ++k)
        edge(m_boundary[k], m_boundary[(k + 1) % m_boundary.size()], 4, {.69f, .70f, .66f, 1});

    // Diagonal outer-rim lines visible in the reference are structural lines,
    // not extra numbered districts. Keep them within 7, 11 and 13 respectively.
    for (const auto &ends : {std::array<int, 2>{99, 147}, {-86, -38}, {-169, -124}})
        edge(polar(260, ends[0]), polar(260, ends[1]), 1.2f, {.25f, .27f, .26f, 1});

    // Preserve the reference's slanted line without cutting away the green arc.
    edge(polar(175, -28), polar(175, 41), 1.2f, {.25f, .27f, .26f, 1});

    // Roads are provisional, not supplied by the district diagram. Follow adjacency.
    const int links[][2] = {{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5},  {1, 2},  {2, 3},  {3, 4}, {4, 5},
                            {3, 6}, {4, 7}, {5, 8}, {8, 9}, {1, 10}, {2, 11}, {2, 12}, {3, 13}};

    if (m_layoutRoads)
    {
        for (const auto &link : links)
            Roadway(m_districts[link[0]].center, m_districts[link[1]].center, link[1] == 13 ? 4.f : 8.f);
        Roadway({0, 0, 260}, m_districts[4].center, 12);
        Roadway({116, 0, -35}, {116, 0, 65}, 7);
    }

    Box({0, .28f, 256}, 24, 9, .2f, {.77f, .68f, .46f, 1}); // Gate remains a provisional location.
    Box({0, .3f, 0}, 27, 24, .5f, {.76f, .68f, .50f, 1});

    // Portal plaza reservations are squares, not fountains or active portals.
    for (size_t i = 6; i <= 12; ++i)
    {
        const V c = m_districts[i].center;
        Box({c.x, .30f, c.z}, 23, 23, .10f, {.33f, .70f, .72f, 1});
        Box({c.x, .41f, c.z}, 17, 17, .10f, {.19f, .29f, .32f, 1});
    }

    // Straight agricultural spine and a garden reservation within green district 6.
    Box({125, .30f, 38}, 22, 28, .10f, {.51f, .65f, .32f, 1});
    Box({125, .41f, 38}, 16, 22, .10f, {.32f, .46f, .25f, 1});
}

void PrototypeWorld::LayoutFocus(int view)
{
    if (view < 1 || view > 7)
        return;

    m_observing = true;
    m_view = view;
    m_cameraX = 0;
    m_cameraZ = 5;
    m_cameraHeight = 0;
    m_yaw = 0;
    m_pitch = view == 2 ? 1.5707963f : 1.05f;
    m_zoom = view == 2 ? .43f : .49f;

    if (view >= 3)
    {
        const int indices[] = {0, 8, 2, 5, 13};
        const V c = m_districts[indices[view - 3]].center;
        m_cameraX = c.x;
        m_cameraZ = c.z;
        m_pitch = 1.3f;
        m_zoom = 1.f;
    }
}

void PrototypeWorld::DrawLayoutHud()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const Color ink = {.05f, .07f, .09f, .92f}, white = {.92f, .92f, .88f, 1}, muted = {.74f, .79f, .80f, 1};

    if (m_labels)
        for (const auto &district : m_districts)
        {
            const Point p = Project(district.center);

            if (p.x < 52 * u || p.x > w - 52 * u || p.y < 130 * u || p.y > h - 110 * u)
                continue;

            m_renderer.Rect(p.x - 51 * u, p.y - 28 * u, 102 * u, 22 * u, ink);
            m_renderer.Text(p.x - 46 * u, p.y - 26 * u, std::wstring(district.name), white, 12 * u, 94 * u);
        }

    if (!m_showHud)
        return;

    m_renderer.Rect(20 * u, 18 * u, w - 40 * u, 96 * u, ink);
    m_renderer.Text(36 * u, 28 * u, L"3단계 · 참조 도식 기반 14구역", white, 22 * u, w - 72 * u);
    m_renderer.Text(36 * u, 60 * u,
                    L"황토: 왕가·상업 / 녹색: 노움트리 / 회색: 주거·14구역 / 청록 사각형: 포탈 광장 7곳", muted, 13 * u,
                    w - 72 * u);
    std::array<float, 5> area = {};

    for (size_t i = 0; i < m_districts.size(); ++i)
    {
        float sum = 0;
        const auto &poly = m_districts[i].boundary;

        for (size_t k = 0; k < poly.size(); ++k)
        {
            const V a = poly[k], b = poly[(k + 1) % poly.size()];
            sum += a.x * b.z - b.x * a.z;
        }

        const size_t group = i == 0 ? 0 : i < 5 ? 1 : i == 5 ? 2 : i < 13 ? 3 : 4;
        area[group] += std::abs(sum) * .5f;
    }

    float total = 0;

    for (float value : area)
        total += value;
    std::wostringstream ratios;
    ratios << std::fixed << std::setprecision(1) << L"면적 비율(인구 아님): ";
    const wchar_t *names[] = {L"카르논", L"컴멜비", L"노움트리", L"라비기온", L"14구역"};

    for (size_t i = 0; i < area.size(); ++i)
        ratios << names[i] << L" " << (total > 0 ? area[i] * 100 / total : 0) << L"%  ";
    m_renderer.Text(36 * u, 86 * u, ratios.str(), muted, 12 * u, w - 72 * u);
    m_renderer.Rect(20 * u, h - 213 * u, w - 40 * u, 83 * u, ink);
    m_renderer.Text(36 * u, h - 203 * u,
                    L"WASD 지도 이동 · 휠 확대 · Q/E 회전 · V 각도 · 1 전체 · 2 평면 · 9 거리 샘플 · 8 배치도", white,
                    13 * u, w - 72 * u);
    m_renderer.Text(36 * u, h - 178 * u,
                    L"3 카르논 · 4 주거 · 5 상업 · 6 노움트리 · 7 14구역 / 0 시장 거리 · L 도로 · F1 구역명 · H 안내",
                    muted, 13 * u, w - 72 * u);
    m_renderer.Text(36 * u, h - 153 * u,
                    L"축약 배치 검토용: 실제 크기·도보 시간 아님 / 성문·왕성·키아르비스는 자리만 표시 / 세부 건물 없음",
                    muted, 12 * u, w - 72 * u);
}
