#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace
{
constexpr int BarbarianFare = 500;
constexpr float BoardingDistance = 3.5f;
constexpr int BoundaryCarriage = 5;
constexpr int DistrictsPerPage = 7;
constexpr int DistrictPageCount = (CityDistricts::Last + DistrictsPerPage - 1) / DistrictsPerPage;

// Separating-axis test for two ground rectangles. Touching counts as occupied.
bool Overlap(float ax, float az, float ahx, float ahz, float angleA, float bx, float bz, float bhx, float bhz,
             float angleB)
{
    const float ac = std::cos(angleA), as = std::sin(angleA);
    const float bc = std::cos(angleB), bs = std::sin(angleB);
    const float axes[4][2] = {{ac, as}, {-as, ac}, {bc, bs}, {-bs, bc}};

    for (const auto &axis : axes)
    {
        const float ra = ahx * std::abs(axis[0] * ac + axis[1] * as) + ahz * std::abs(-axis[0] * as + axis[1] * ac);
        const float rb = bhx * std::abs(axis[0] * bc + axis[1] * bs) + bhz * std::abs(-axis[0] * bs + axis[1] * bc);
        if (std::abs((bx - ax) * axis[0] + (bz - az) * axis[1]) > ra + rb)
            return false;
    }

    return true;
}
}

bool PrototypeWorld::TransportReserved(V point, float radius) const
{
    for (const auto &stop : m_transportStops)
        if (stop.actor && stop.lot != 17 && std::hypot(point.x - stop.center.x, point.z - stop.center.z) < 9.f + radius)
            return true;

    return false;
}

void PrototypeWorld::BuildTransportStop(size_t index)
{
    auto found = std::find_if(m_transportStops.begin(), m_transportStops.end(),
                              [index](const TransportStop &stop) { return stop.lot == index; });
    if (found == m_transportStops.end() || found->actor)
        return;

    const auto &lot = m_planLots[index];
    const auto &q = lot.boundary;
    const std::vector<V> polygon(q.begin(), q.end());
    V center{}, boarding{}, driver{};
    float yaw = 0;
    bool selected = false;

    if (index == CityDistricts::StationLot)
    {
        // Existing ticket attendant is authored at (178, 9), station origin (180, 0).
        const float angle = DistrictLayoutAngle(q);
        DistrictCore core;
        DistrictCoreLayout(index,core,true);
        const float scale = DistrictCoreScale(index,core);
        boarding = {lot.center.x + scale*(-2 * std::cos(angle) - 7 * std::sin(angle)), .04f,
                    lot.center.z + scale*(-2 * std::sin(angle) + 7 * std::cos(angle))};
        center = boarding;
        selected = true;
    }
    else
    {
        // Reserve a roadside bay before infill houses are placed. Keep the full team
        // outside every carriageway and validate its footprint against authored cores.
        struct Bay
        {
            V center;
            float nx, nz, tx, tz, score;
        };

        std::vector<Bay> bays;

        for (size_t r = 0; r < m_roads.size(); ++r)
        {
            if (r >= m_mainRoadCount && r < m_worldChunks[index].generatedRoadBegin)
                continue;

            const auto &road = m_roads[r];
            const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z;
            const float length = std::hypot(dx, dz);
            if (length < 18)
                continue;

            const float tx = dx / length, tz = dz / length;
            for (float along = 9; along < length - 9; along += 2)
                for (float side : {-1.f, 1.f})
                {
                    const float nx = -tz * side, nz = tx * side;
                    const float offset = road.width * .5f + 5;
                    const V p = {road.a.x + tx * along + nx * offset, 0, road.a.z + tz * along + nz * offset};
                    const float score = std::hypot(p.x - lot.center.x, p.z - lot.center.z);
                    bool fits = true;
                    for (float x : {-5.f, 3.f})
                        for (float z : {-4.f, 8.f})
                            if (!Inside(polygon, p.x + nx * x + tx * z, p.z + nz * x + tz * z))
                                fits = false;

                    if (fits)
                        bays.push_back({p, nx, nz, tx, tz, score});
                }
        }

        std::stable_sort(bays.begin(), bays.end(), [](const Bay &a, const Bay &b) { return a.score < b.score; });
        for (const auto &bay : bays)
        {
            const V p = bay.center;
            const float angle = std::atan2(bay.nz, bay.nx);
            const V footprint = {p.x - bay.nx + 2 * bay.tx, 0, p.z - bay.nz + 2 * bay.tz};
            bool clear = true;

            for (const auto &obstacle : m_obstacles)
            {
                if (obstacle.enabled && Overlap(footprint.x, footprint.z, 4, 6, angle, obstacle.base.x, obstacle.base.z,
                                                obstacle.width * .5f + .7f, obstacle.depth * .5f + .7f, obstacle.angle))
                {
                    clear = false;
                    break;
                }
            }

            // Only the team footprint must stay outside roads; passengers approach from the sidewalk.
            const V team = {p.x + 2 * bay.tx, 0, p.z + 2 * bay.tz};
            for (const auto &road : m_roads)
            {
                if (!clear)
                    break;
                const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z;
                const float length = std::hypot(dx, dz);
                if (length > .001f &&
                    Overlap(team.x, team.z, 2.5f, 5.5f, angle, (road.a.x + road.b.x) * .5f, (road.a.z + road.b.z) * .5f,
                            length * .5f, road.width * .5f + .5f, std::atan2(dz, dx)))
                    clear = false;
            }

            if (!clear)
                continue;

            center = p;
            yaw = std::atan2(-bay.tx, bay.tz);
            driver = {p.x - bay.nx * 3, 0, p.z - bay.nz * 3};
            boarding = {p.x - bay.nx * 4.5f, .04f, p.z - bay.nz * 4.5f};
            selected = true;
            break;
        }
    }

    if (!selected)
    {
        std::cerr << "[TRANSPORT] No clear bay in block " << index + 1 << '\n';
        return;
    }

    ActorScope stopActor(*this, "Carriage travel stop", true);
    found->actor = stopActor.id;
    found->center = center;
    found->boarding = boarding;

    if (index != 17)
    {
        StationCarriage(center, false, yaw);
        StationAttendant(driver, yaw, false, RafdoniaModels::LegacyNpc::Coachman);
        Block(driver, .8f, .8f, 1.8f, yaw);
        AddLandmark({{boarding.x, 3, boarding.z}, L"마부 · F 마차 이용"});
    }
    std::cout << "[TRANSPORT] block=" << index + 1 << " boarding=" << boarding.x << ',' << boarding.z << '\n';
}

int PrototypeWorld::NearbyTransport() const
{
    if (!m_districtWorld || m_observing || !ActorActive(m_playerActor))
        return -1;

    int nearest = -1;
    float best = BoardingDistance;
    for (size_t i = 0; i < m_transportStops.size(); ++i)
    {
        const auto &stop = m_transportStops[i];
        const auto *actor = m_sceneGraph.Find(stop.actor);
        if (!actor || !actor->Active() || !m_worldChunks[stop.lot].active)
            continue;

        const auto p = actor->WorldTransform().Apply({stop.boarding.x, stop.boarding.y, stop.boarding.z});
        const float distance = std::hypot(p.x - m_player.x, p.z - m_player.z);
        if (distance <= best && std::abs(p.y - m_player.y) < 1.5f && ClearInteractionPath({p.x, p.y, p.z}))
        {
            nearest = static_cast<int>(i);
            best = distance;
        }
    }
    return nearest;
}

void PrototypeWorld::UpdateTransport()
{
    if (m_transportMenu < 0) return;
    const bool atStop = m_transportMenu == BoundaryCarriage
        ? std::hypot(m_player.x-m_districtGate.x,m_player.z-m_districtGate.z) < 8.f
        : NearbyTransport() == m_transportMenu;
    if (!atStop)
    {
        m_transportMenu = m_transportDestination = -1;
        m_districtCarriagePage = -1;
        m_transportMessage.clear();
    }
}

void PrototypeWorld::OpenDistrictCarriage()
{
    m_transportMenu = BoundaryCarriage;
    m_transportDestination = -1;
    m_districtCarriagePage = (m_activeDistrict-1)/DistrictsPerPage;
    m_transportMessage.clear();
}

bool PrototypeWorld::InteractTransport()
{
    if (m_dialogueNpc)
        return false;

    if (m_transportMenu >= 0)
    {
        if (m_districtCarriagePage >= 0)
        {
            UpdateTransport();
            if (m_districtCarriagePage < 0 || !CityDistricts::Exists(m_transportDestination) ||
                m_transportDestination == m_activeDistrict) return true;
            if (!m_inventory.Spend(BarbarianFare))
                m_transportMessage = L"스톤이 부족합니다. 바바리안 요금은 500스톤입니다.";
            else
                TravelDistrict(m_transportDestination,m_transportMenu != BoundaryCarriage);
        }
        else if (m_transportDestination >= 0)
            TravelToStop(m_transportDestination);
        return true;
    }

    const int nearby = NearbyTransport();
    if (nearby < 0)
        return false;

    m_transportMenu = nearby;
    m_transportDestination = -1;
    m_districtCarriagePage = -1;
    m_transportMessage.clear();
    return true;
}

bool PrototypeWorld::TransportKey(unsigned char key)
{
    if (m_transportMenu < 0)
        return false;

    if (key == 27 || key == 8)
    {
        m_transportMenu = m_transportDestination = -1;
        m_districtCarriagePage = -1;
        m_transportMessage.clear();
    }
    else if (key == 'd' && m_transportMenu != BoundaryCarriage &&
             m_transportStops[m_transportMenu].lot == CityDistricts::StationLot)
    {
        m_districtCarriagePage = m_districtCarriagePage < 0 ? (m_activeDistrict-1)/DistrictsPerPage : -1;
        m_transportDestination = -1;
        m_transportMessage.clear();
    }
    else if (m_districtCarriagePage >= 0)
    {
        if (key == 'q' || key == 'e')
        {
            m_districtCarriagePage = (m_districtCarriagePage + (key == 'q' ? -1 : 1) + DistrictPageCount)
                % DistrictPageCount;
            m_transportDestination = -1;
            m_transportMessage.clear();
        }
        else if (key >= '1' && key <= '7')
        {
            const int district = m_districtCarriagePage * DistrictsPerPage + key - '0';
            if (CityDistricts::Exists(district) && district != m_activeDistrict)
            {
                m_transportDestination = district;
                m_transportMessage = L"F · 탑승하고 500스톤 지불";
            }
        }
        else if (key == 'f')
            InteractTransport();
    }
    else if (key >= '1' && key <= '4')
    {
        int option = 0;
        for (size_t i = 0; i < m_transportStops.size(); ++i)
            if (static_cast<int>(i) != m_transportMenu && ++option == key - '0')
            {
                m_transportDestination = static_cast<int>(i);
                m_transportMessage = L"목적지를 선택했습니다. F를 누르면 500스톤을 지불하고 이동합니다.";
                break;
            }
    }
    else if (key == 'f')
        InteractTransport();

    // Consume scene shortcuts while the travel panel is open.
    return true;
}

void PrototypeWorld::TravelToStop(int destination)
{
    if (m_transportMenu < 0 || NearbyTransport() != m_transportMenu)
    {
        UpdateTransport();
        return;
    }

    if (destination < 0 || destination >= static_cast<int>(m_transportStops.size()) || destination == m_transportMenu)
        return;

    if (m_inventory.Stones() < BarbarianFare)
    {
        m_transportMessage = L"스톤이 부족합니다. 바바리안 요금은 500스톤입니다.";
        m_systemMessages.Push(m_transportMessage);
        return;
    }

    const auto lot = m_transportStops[destination].lot;
    m_worldChunks[lot].active = true;
    LoadDistrictChunk(lot);
    SyncActors();
    const auto &stop = m_transportStops[destination];
    const auto *actor = m_sceneGraph.Find(stop.actor);
    if (!actor || !actor->Active())
    {
        m_transportMessage = L"도착 지점을 사용할 수 없습니다. 요금은 차감되지 않았습니다.";
        return;
    }

    const auto p = actor->WorldTransform().Apply({stop.boarding.x, stop.boarding.y, stop.boarding.z});
    const auto &boundary = m_planLots[lot].boundary;
    const std::vector<V> polygon(boundary.begin(), boundary.end());
    const V before = m_player;
    bool arrived = false;
    for (float radius : {0.f, 1.f, 2.f, 3.f})
    {
        for (int direction = 0; direction < 8; ++direction)
        {
            const float angle = direction * .78539816339f;
            V candidate = {p.x + radius * std::cos(angle), p.y, p.z + radius * std::sin(angle)};
            if (!Inside(polygon, candidate.x, candidate.z) || !Ground(candidate.x, candidate.z, candidate.y))
                continue;

            // Arrival is a point test, not a sweep through the entire city.
            m_player = candidate;
            if (CanStand(candidate) && ClearInteractionPath({p.x, p.y, p.z}))
            {
                arrived = true;
                break;
            }
            m_player = before;
        }
        if (arrived)
            break;
    }

    if (!arrived)
    {
        m_player = before;
        m_transportMessage = L"도착 지점이 혼잡합니다. 잠시 뒤 다시 이용해 주세요. 요금은 차감되지 않았습니다.";
        return;
    }

    if (!m_inventory.Spend(BarbarianFare))
    {
        m_player = before;
        return;
    }
    m_systemMessages.Push(L"[소비] 마차 이용료 500스톤을 지불했습니다.", SystemMessageKind::Loss);
    m_moving = false;
    m_stride = 0;
    m_transportMenu = m_transportDestination = -1;
    m_transportMessage.clear();
    CloseNpcDialogue();
    SyncPlayerActor();
    FollowPlayer();
    UpdateDistrictChunks();
    SyncActors();
    UpdateNpcInteraction();
}

void PrototypeWorld::DrawTransportHud()
{
    if (!m_districtWorld)
        return;

    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    m_renderer.Text(480 * u, 138 * u, L"보유 " + std::to_wstring(m_inventory.Stones()) + L" 스톤",
                    {.95f, .83f, .55f, 1}, 14 * u, 260 * u);

    if (m_transportMenu < 0)
    {
        if (NearbyTransport() >= 0 && !m_dialogueNpc)
            m_renderer.Text(32 * u, 173 * u, L"F 마차 이용 · 바바리안 500스톤", {1, .85f, .5f, 1}, 18 * u, 500 * u);
        return;
    }

    const float y = 205 * u;
    if (m_districtCarriagePage >= 0)
    {
        m_renderer.Rect(24 * u, y, 550 * u, 296 * u, {.035f, .045f, .06f, .97f});
        m_renderer.Text(40 * u, y + 12 * u, L"구역 간 마차", {1, .8f, .45f, 1}, 21 * u, 510 * u);
        for (int row = 0; row < DistrictsPerPage; ++row)
        {
            const int district = m_districtCarriagePage * DistrictsPerPage + row + 1;
            if (!CityDistricts::Exists(district)) break;
            const bool here = district == m_activeDistrict;
            const std::wstring label = std::to_wstring(row+1) + L". " + CityDistricts::Plan(district).name +
                (here ? L" · 현재 구역" : district == m_transportDestination ? L" · 선택" : L"");
            m_renderer.Text(40*u,y+(49+25*row)*u,label,here ? Color{.65f,.66f,.63f,1} : Color{.94f,.91f,.8f,1},
                17*u,510*u);
        }
        m_renderer.Text(40*u,y+231*u,L"1~7 선택 · Q/E 페이지 · F 탑승 · Esc 닫기 · 500스톤",
            {.85f,.85f,.75f,1},15*u,510*u);
        m_renderer.Text(40*u,y+266*u,m_transportMessage,{1,.78f,.5f,1},14*u,510*u);
        return;
    }
    m_renderer.Rect(24 * u, y, w - 48 * u, 240 * u, {.035f, .045f, .06f, .97f});
    m_renderer.Text(40 * u, y + 12 * u,
                    L"마차 이용 · " + std::wstring(m_planLots[m_transportStops[m_transportMenu].lot].name),
                    {1, .8f, .45f, 1}, 21 * u, w - 80 * u);
    int option = 0;
    for (size_t i = 0; i < m_transportStops.size(); ++i)
    {
        if (static_cast<int>(i) == m_transportMenu)
            continue;
        ++option;
        const std::wstring line = std::to_wstring(option) + L". " + m_planLots[m_transportStops[i].lot].name +
                                  (static_cast<int>(i) == m_transportDestination ? L"  [선택]" : L"");
        m_renderer.Text(40 * u, y + (25 + option * 27) * u, line, {.94f, .91f, .8f, 1}, 17 * u, w - 80 * u);
    }
    m_renderer.Text(40 * u, y + 165 * u, m_transportStops[m_transportMenu].lot == CityDistricts::StationLot
                    ? L"1~4 목적지 · F 탑승 · D 다른 구역 · Esc 닫기 · 500스톤"
                    : L"1~4 목적지 선택 · F 탑승 · Esc 닫기 · 요금 500스톤",
                    {.85f, .85f, .75f, 1}, 15 * u, w - 80 * u);
    m_renderer.Text(40 * u, y + 201 * u, m_transportMessage, {1, .78f, .5f, 1}, 14 * u, w - 80 * u);
}
