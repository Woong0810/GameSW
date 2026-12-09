#include "stdafx.h"
#include "PrototypeWorld.h"
#include "UiAssets.h"
#include "TownHospitality.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr float ClockButtonWidth = 112.f;
constexpr float ClockButtonHeight = 36.f;
constexpr float FieldToolsWidth = 176.f;
constexpr float FieldToolRowHeight = 24.f;
constexpr float FieldToolsScale = 1.3f;
constexpr float LocationHeaderBottom = 96.f;

const wchar_t *CompassHeading(float facing)
{
    constexpr float turn = 6.28318530718f;
    constexpr const wchar_t *directions[] = {L"남", L"남동", L"동", L"북동", L"북", L"북서", L"서", L"남서"};
    const int index = static_cast<int>(std::lround(facing * 8.f / turn));
    return directions[(index % 8 + 8) % 8];
}
}

float PrototypeWorld::LocationHudScale() const
{
    return (std::min)(m_renderer.Width() / 1280.f, m_renderer.Height() / 800.f);
}

float PrototypeWorld::CaveHudOffset() const
{
    return (std::max)(0.f, LocationHeaderBottom * LocationHudScale() - 80.f);
}

void PrototypeWorld::DrawLocationHeader(const std::wstring &title, Color color)
{
    const float u = LocationHudScale();
    m_renderer.Rect(20*u,20*u,m_renderer.Width()-40*u,(LocationHeaderBottom-20.f)*u,{.04f,.06f,.08f,.92f});
    m_renderer.Text(36*u,36*u,title,color,32*u,FieldToolsHudRect().x-54*u);
}

bool PrototypeWorld::ClockButtonVisible() const
{
    return (m_crystalCave || m_districtWorld) && m_showHud && !m_caveMapOpen && !m_cityMapOpen &&
        !m_inventoryOpen && m_townService == TownService::None && m_transportMenu < 0;
}

InventoryUi::Rect PrototypeWorld::ClockButtonRect() const
{
    const float u = LocationHudScale();
    return {m_renderer.Width() - (34.f + ClockButtonWidth) * u, 31.f * u, ClockButtonWidth * u, ClockButtonHeight * u};
}

bool PrototypeWorld::ClockButtonClick(int x, int y)
{
    if (!ClockButtonVisible() || !ClockButtonRect().Contains(static_cast<float>(x), static_cast<float>(y)))
        return false;
    auto &setting = m_crystalCave ? m_caveClockSetting : m_cityClockSetting;
    setting = (setting + 1) % ClockRates.size();
    return true;
}

void PrototypeWorld::DrawClockButton()
{
    if (!ClockButtonVisible())
        return;
    const auto rect = ClockButtonRect();
    const float u = rect.h / ClockButtonHeight;
    const bool hover = m_pointerValid && rect.Contains(static_cast<float>(m_pointerX), static_cast<float>(m_pointerY));
    using UiAssets::Asset;
    const auto asset = hover ? (m_pointerLeftDown ? Asset::ui_button_pressed : Asset::ui_button_hover) :
        Asset::ui_button_normal;
    if (!UiAssets::Draw(m_renderer, asset, rect.x, rect.y, rect.w, rect.h, u))
        m_renderer.Rect(rect.x, rect.y, rect.w, rect.h, {.13f, .17f, .21f, 1});
    const auto setting = m_crystalCave ? m_caveClockSetting : m_cityClockSetting;
    m_renderer.Text(rect.x + 13*u, rect.y + 9*u, L"배속 ×" + std::to_wstring(ClockRates[setting]),
        {.98f, .85f, .63f, 1}, 15*u, rect.w - 26*u);
}

InventoryUi::Rect PrototypeWorld::FieldToolsHudRect() const
{
    const auto button = ClockButtonRect();
    const bool watch = m_inventory.FieldToolActive(TownGoods::Id::PocketWatch);
    const bool compass = m_inventory.FieldToolActive(TownGoods::Id::Compass);
    if (!watch && !compass) return {button.x, button.y, 0, 0};
    const float hudScale = button.h / ClockButtonHeight;
    const float u = (std::min)(hudScale * FieldToolsScale, m_renderer.Width() / 680.f);
    return {button.x - (FieldToolsWidth + 10.f) * u, button.y - 5.f * u, FieldToolsWidth * u,
        FieldToolRowHeight * u * ((watch && compass) ? 2.f : 1.f)};
}

void PrototypeWorld::DrawFieldToolsHud()
{
    if (!m_showHud || m_observing || (m_crystalCave && (m_caveMapOpen || m_cavePlayerHp <= 0))) return;
    const auto rect = FieldToolsHudRect();
    if (rect.w <= 0) return;
    const float u = rect.w / FieldToolsWidth;
    float y = rect.y;
    const auto row = [&](TownGoods::Id id, const std::wstring &label) {
        UiAssets::Draw(m_renderer, UiAssets::GoodIcon(id), rect.x + 6*u, y + 3*u, 18*u, 18*u, u);
        m_renderer.Text(rect.x + 30*u, y + 4*u, label, {.93f, .86f, .68f, 1}, 14*u, rect.w - 36*u);
        y += FieldToolRowHeight * u;
    };
    if (m_inventory.FieldToolActive(TownGoods::Id::PocketWatch))
        row(TownGoods::Id::PocketWatch, TownHospitality::DateTime(m_gameMinutes));
    if (m_inventory.FieldToolActive(TownGoods::Id::Compass))
        row(TownGoods::Id::Compass, std::wstring(L"방위 · ") + CompassHeading(m_facing));
}

bool PrototypeWorld::CityMapKey(unsigned char key)
{
    if (!m_districtWorld || m_crystalCave)
        return false;
    if (m_cityMapOpen)
    {
        if (key == 'm' || key == 27)
            m_cityMapOpen = false;
        return key != '\t';
    }
    if (key != 'm')
        return false;
    if (m_dialogueNpc || m_townService != TownService::None || m_exchangeOpen ||
        m_transportMenu >= 0 || m_townMealTime > 0)
        return true;
    m_inventoryOpen = false;
    m_cityMapOpen = true;
    return true;
}

void PrototypeWorld::DrawCityMap()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = LocationHudScale();
    const float side = (std::min)(w-52*u,h-130*u);
    const float left = (w-side)*.5f, top = 80*u;
    const Point center{w*.5f,top+side*.5f};
    const float scale = side / (2.f*(CityDistricts::WorldRadius+150.f));
    const auto project = [&](V point) -> Point {
        return {center.x+point.x*scale,center.y+point.z*scale};
    };
    constexpr Color ink{.90f,.91f,.86f,1}, gold{1.f,.80f,.38f,1}, subdued{.65f,.72f,.73f,1};
    constexpr Color wall{.18f,.21f,.22f,1}, roads{.74f,.74f,.62f,.48f};
    m_renderer.Rect(0,0,w,h,{.018f,.025f,.034f,1});
    m_renderer.Text(left,16*u,L"라프도니아 전체 지도",ink,27*u,w-left-16*u);
    m_renderer.Text(left,50*u,L"M / Esc 닫기",subdued,14*u,side);
    const float rim = 9*u;
    UiAssets::Draw(m_renderer,UiAssets::Asset::ui_map_frame,left-rim,top-rim,side+2*rim,side+2*rim,u);
    m_renderer.Rect(left,top,side,side,{.048f,.071f,.084f,1});

    // Reuse the district ground and permanent road geometry, including unloaded blocks.
    for (int number = CityDistricts::First; number <= CityDistricts::Last; ++number)
    {
        const auto &district = m_districts[number-CityDistricts::First];
        const auto &runtime = CityDistrict(number);
        const Color fill = number == m_activeDistrict ? Color{.41f,.36f,.22f,1} : district.ground;
        for (size_t i = runtime.groundFaceBegin; i < runtime.groundFillEnd; ++i)
        {
            const auto &v = m_faces[i].vertices;
            m_renderer.Polygon({project(v[0]),project(v[1]),project(v[2])},fill);
        }
    }
    for (const auto &district : m_districts)
        for (size_t i = 0; i < district.boundary.size(); ++i)
            m_renderer.Line(project(district.boundary[i]),project(district.boundary[(i+1)%district.boundary.size()]),1.6f*u,wall);
    for (size_t i = 0; i < m_cityMapRoadCount; ++i)
    {
        const auto &road = m_roads[i];
        m_renderer.Line(project(road.a),project(road.b),(std::max)(.65f*u,road.width*scale),roads);
    }
    for (int number = CityDistricts::First; number <= CityDistricts::Last; ++number)
    {
        const Point p = project(m_districts[number-CityDistricts::First].center);
        m_renderer.Ellipse(p,11*u,11*u,{.055f,.075f,.08f,1});
        m_renderer.Text(p.x-(number < 10 ? 4.f : 8.f)*u,p.y-7*u,std::to_wstring(number),
            number == m_activeDistrict ? gold : ink,14*u,19*u);
    }

    const Point player = project(m_player);
    const float dx = std::sin(m_facing), dy = std::cos(m_facing);
    m_renderer.Ellipse(player,7*u,7*u,{.055f,.075f,.08f,1});
    m_renderer.Polygon({{player.x+dx*11*u,player.y+dy*11*u},
                        {player.x+(-dx+dy)*5*u,player.y+(-dy-dx)*5*u},
                        {player.x+(-dx-dy)*5*u,player.y+(-dy+dx)*5*u}},gold);
    m_renderer.Text(left+12*u,top+10*u,L"↑ 북",ink,15*u,55*u);
    m_renderer.Text(left,top+side+15*u,
        std::wstring(L"내 위치  ·  ")+CityDistricts::Plan(m_activeDistrict).name,gold,16*u,side);
}

void PrototypeWorld::DrawCaveGuideHint()
{
    if (m_observing || m_cavePlayerHp<=0 || m_playerSleepBlend>.05f ||
        !LabyrinthExpedition::FirstFloorOpen(m_caveStartedAt,m_gameMinutes)) return;
    for (const auto &guide:m_caveExplorers)
    {
        if (guide.hp<=0 || guide.hostile || guide.stamina.Sleeping() ||
            (!guide.guildPartySlot && guide.profile.identity!=m_night.identity) ||
            guide.profile.fieldDuty!=NpcFieldDuty::Guide ||
            std::hypot(guide.position.x-m_player.x,guide.position.z-m_player.z)>12.f) continue;
        float distance=200.f;
        float bearing=0;
        for (const auto &portal:m_caveLayout.Portals())
        {
            const float dx=portal.x-m_player.x, dz=portal.z-m_player.z;
            const float gap=std::hypot(dx,dz);
            if (gap>=distance) continue;
            distance=gap;
            bearing=std::atan2(dx,dz);
        }
        if (distance>=200.f) return;
        const float w=static_cast<float>(m_renderer.Width());
        const bool descending=m_caveFloor==CaveFloor::SecondFloor;
        m_renderer.Text(36,87+CaveHudOffset(),guide.profile.name+L" · "+
            (descending ? L"하행 포털은 " : L"상행 포털은 ")+CompassHeading(bearing)+L"쪽",
            {.70f,.95f,.81f,1},13,w-72);
        return;
    }
}

void PrototypeWorld::DrawHud()
{
    if (m_crystalCave)
    {
        DrawCaveHud();
        DrawClockButton();
        DrawFieldToolsHud();
        return;
    }
    if (m_districtWorld)
    {
        DrawDistrictWorldHud();
        DrawClockButton();
        DrawFieldToolsHud();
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
