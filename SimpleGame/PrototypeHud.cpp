#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

void PrototypeWorld::DrawHud()
{
    if (m_crystalCave)
    {
        DrawCaveHud();
        return;
    }
    if (m_districtWorld)
    {
        DrawDistrictWorldHud();
        return;
    }

    if (m_districtPlan)
    {
        DrawDistrictPlanHud();
        return;
    }

    if (m_layoutStudy)
    {
        DrawLayoutHud();
        return;
    }

    if (m_scaleStudy)
    {
        DrawStudyHud();
        return;
    }

    if (!m_showHud)
        return;

    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const Color ink = {.055f, .085f, .105f, .91f}, ivory = {.94f, .90f, .78f, 1}, muted = {.69f, .76f, .76f, 1},
                gold = {.84f, .68f, .40f, 1};
    auto text = [&](float x, float y, const std::wstring &value, Color c, float size, float width) {
        m_renderer.Text(x * u, y * u, value, c, size * u, width * u);
    };
    m_renderer.Rect(22 * u, 20 * u, 354 * u, 82 * u, ink);
    m_renderer.Rect(22 * u, 20 * u, 3 * u, 82 * u, gold);
    text(40, 31, L"라프도니아", ivory, 29, 310);
    const int district = DistrictAt(m_player.x, m_player.z);
    text(41, 73, district >= 0 ? m_districts[district].name : L"대성문 진입 교량", muted, 13, 310);
    const wchar_t *view = m_observing ? L"자유 관찰" : L"바바리안 · 도시 탐색";

    if (m_view == 1)
        view = L"도시 전체";

    if (m_view == 2)
        view = L"기계식 대성문";

    if (m_view == 3)
        view = L"카르논 · 왕성";

    if (m_view == 4)
        view = L"라비기온 · 포탈 광장";

    if (m_view == 5)
        view = L"컴멜비 · 상업지구";

    if (m_view == 6)
        view = L"노움트리 · 키아르비스";

    if (m_view == 7)
        view = L"비프론 · 격리 구역";
    m_renderer.Rect(w - 240 * u, 20 * u, 218 * u, 73 * u, ink);
    m_renderer.Text(w - 224 * u, 32 * u, std::wstring(view), ivory, 17 * u, 184 * u);
    m_renderer.Text(w - 224 * u, 60 * u,
                    L"확대 " + std::to_wstring(static_cast<int>(m_zoom * 100)) + L"%  /  " +
                        (m_pitch > .8f ? L"높은 시점" : L"사선 시점"),
                    muted, 13 * u, 190 * u);

    m_renderer.Rect(22 * u, h - 202 * u, w - 44 * u, 70 * u, ink);
    m_renderer.Text(40 * u, h - 190 * u,
                    m_observing
                        ? L"관찰 모드 | WASD 카메라 이동   휠 확대   Q / E 회전   V 시점 높이   R 플레이어 복귀"
                        : L"WASD 이동   왼쪽 Shift 달리기   휠 확대   Q / E 회전   V 시점 높이   1 도시 관찰   R 추적",
                    ivory, 15 * u, w - 80 * u);
    m_renderer.Text(
        40 * u, h - 162 * u,
        L"관찰: 1 전체  2 성문  3 왕성  4 주거  5 상업  6 노움트리  7 비프론 | F1 구역명  F3 후처리  H 안내", muted,
        13 * u, w - 80 * u);

    if (m_labels)
    {
        m_renderer.Rect(22 * u, 115 * u, 354 * u, 85 * u, ink);
        text(40, 128, L"14구역 / 포탈 광장 7개 / 프로토타입 06", ivory, 14, 314);
        text(40, 153, L"건물 " + std::to_wstring(m_houses) + L"동 · 압축 축척의 임시 지도", muted, 12, 314);
        text(40, 176, L"성문 개방 고정 / 미궁 이동·건물 실내 없음", muted, 12, 314);
    }
}
