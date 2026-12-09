#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

float PrototypeWorld::DistrictLayoutAngle(const std::array<V, 4> &q)
{
    constexpr float Pi = 3.14159265359f;
    float angle = std::atan2(q[2].z - q[1].z + q[3].z - q[0].z, q[2].x - q[1].x + q[3].x - q[0].x);
    // Parcel tangent has two equivalent directions. Local +Z is the authored
    // facility forecourt: choose the direction facing the default yaw (0.4).
    if (std::cos(angle + .4f) < 0)
        angle += Pi;
    return std::remainder(angle, 2 * Pi);
}

void PrototypeWorld::OrientDistrictFrontages(size_t instanceBegin, size_t labelBegin, float blockAngle)
{
    constexpr float Pi = 3.14159265359f;
    // Record label ownership before any rotations. Freestanding street labels
    // stay in place; labels close to the original facade follow that facade.
    std::vector<size_t> owners(m_landmarks.size() - labelBegin, m_buildingInstances.size());
    for (size_t l = labelBegin; l < m_landmarks.size(); ++l)
    {
        float nearest = 3.f;
        for (size_t i = instanceBegin; i < m_buildingInstances.size(); ++i)
        {
            const auto &p = m_buildingInstances[i].placement;
            if (p.remainingAsset != RemainingModels::Asset::None) continue;
            const float front = -p.model.side * 4.25f * p.scale.x;
            const float x = p.position.x + front * std::cos(p.angle);
            const float z = p.position.z + front * std::sin(p.angle);
            const float distance = std::hypot(m_landmarks[l].position.x - x, m_landmarks[l].position.z - z);
            if (distance < nearest)
            {
                nearest = distance;
                owners[l - labelBegin] = i;
            }
        }
    }

    for (size_t i = instanceBegin; i < m_buildingInstances.size(); ++i)
    {
        auto &instance = m_buildingInstances[i];
        auto &p = instance.placement;
        // Dedicated facilities keep their hand-authored portal and forecourt paths together.
        if (p.use == BuildingUse::Temple || p.use == BuildingUse::MageTower ||
            p.use == BuildingUse::Residence || p.use == BuildingUse::Unassigned ||
            p.model.prop != InteriorProp::None ||
            p.model.npc >= 0 || -p.model.side * std::sin(p.angle + blockAngle + .4f) >= 0)
            continue;

        const auto flip = [&](V point) -> V {
            return {2 * p.position.x - point.x, point.y, 2 * p.position.z - point.z};
        };
        for (size_t f = instance.faceBegin; f < instance.faceEnd; ++f)
            for (V &point : m_faces[f].vertices)
                point = flip(point);
        for (size_t o = instance.obstacleBegin; o < instance.obstacleEnd; ++o)
        {
            m_obstacles[o].base = flip(m_obstacles[o].base);
            m_obstacles[o].angle += Pi;
        }
        for (size_t l = labelBegin; l < m_landmarks.size(); ++l)
            if (owners[l - labelBegin] == i)
                m_landmarks[l].position = flip(m_landmarks[l].position);
        p.angle += Pi;
        // The courtyard belongs to the block, not the facade's camera-facing flip.
        for (auto &corner : p.servicePlaza)
        {
            corner.x = -corner.x;
            corner.z = -corner.z;
        }
    }
}

bool PrototypeWorld::DistrictCoreLayout(size_t index, DistrictCore &core, bool cameraFacing) const
{
    core = {};
    const auto &chunk = m_worldChunks[index];
    const size_t lot = chunk.lot;
    const int district = chunk.district;

    switch (lot)
    {
    case 11: // A market
        core.half = {34, 0, 42};
        core.review = {0, 0, 30};
        core.exits = {V{0, 0, -41}, V{0, 0, 41}};
        core.exitsAlongZ = true;
        core.hasBranch = CityDistricts::HasPlaza(district);
        break;

    case 19: // B inn / workshops
        core.origin = {0, 0, -75};
        core.half = {34, 0, 35};
        core.review = {0, 0, 28};
        core.exits = {V{0, 0, -34}, V{0, 0, 34}};
        core.exitsAlongZ = true;
        break;

    case 5: // C administration: small offset fits the narrow trapezoid, no scaling.
        core.origin = {66, 0, 0};
        core.offset = {3, 0, 0};
        core.half = {32, 0, 42};
        core.review = {-4, 0, 28};
        core.exits = {V{-4, 0, -39}, V{-4, 0, 39}};
        core.exitWidth = 4;
        core.exitsAlongZ = true;
        break;

    case 2: // D headquarters, no ordinary branch
        core.origin = {66, 0, -76};
        core.half = {32, 0, 34};
        core.review = {0, 0, 29};
        core.exits = {V{-32, 0, 29}, V{32, 0, 29}};
        core.exitWidth = 8;
        break;

    case 3: // E exchange, separate from the guild
        core.origin = {122, 0, -76};
        core.half = {26, 0, 34};
        core.review = {0, 0, 29};
        core.exits = {V{-24, 0, 29}, V{24, 0, 29}};
        core.exitWidth = 8;
        break;

    case 8: // F branch alley, use the existing detailed branch only
        core.origin = {122, 0, 0};
        core.half = {24, 0, 42};
        core.review = {-8.5f, 0, 20};
        core.exits = {V{-8.5f, 0, -42}, V{-8.5f, 0, 42}};
        core.exitWidth = 4;
        core.hasBranch = true;
        core.exitsAlongZ = true;
        break;

    case 15: // Temple replaces district 5 loading / district 7 communal storage.
        core.half = {40, 0, 34}; // Reserve a wider empty margin on both sides of the temple.
        core.review = {0, 0, 21};
        core.exits = {V{-40, 0, 21}, V{40, 0, 21}};
        core.exitWidth = 8;
        core.hasBranch = false; // One branch is placed in this parcel's outer streets, not the forecourt.
        break;

    case 16:
        core.origin = {108, 0, 0};
        core.half = {38, 0, 42};
        core.hasBranch = true;
        core.exits = {V{-38, 0, 0}, V{38, 0, 0}};
        break;

    case 17:
        core.origin = {180, 0, 0};
        core.half = {34, 0, 42};
        core.review = {-2, 0, 7};
        core.hasBranch = true;
        core.exits = {V{-34, 0, 0}, V{34, 0, 0}};
        break;

    case 18:
        if (district == 1 || district == 6)
        {
            core.half = {31, 0, 34};
            core.review = {0, 0, 25};
            core.exits = {V{0, 0, -34}, V{0, 0, 34}};
            core.exitsAlongZ = true;
            break;
        }
        if (district == 7)
        {
            core.half = {38, 0, 42};
            core.review = {0, 0, 24};
            core.exits = {V{-38, 0, 24}, V{38, 0, 24}};
            core.exitWidth = 10;
            core.hasBranch = false;
            break;
        }
        core.origin = {252, 0, 0};
        core.half = {38, 0, 42};
        core.hasBranch = true;
        core.exits = {V{-38, 0, 0}, V{38, 0, 0}};
        break;

    default:
        return false;
    }

    // Preserve the original world-space fitting offset when the parcel basis
    // reverses. The asymmetric administration parcel needs this small shift.
    const auto &q = m_planLots[index].boundary;
    const float original = std::atan2(q[2].z - q[1].z + q[3].z - q[0].z, q[2].x - q[1].x + q[3].x - q[0].x);
    if (cameraFacing && std::cos(original + .4f) < 0)
    {
        core.offset.x = -core.offset.x;
        core.offset.z = -core.offset.z;
    }

    return true;
}

float PrototypeWorld::DistrictCoreScale(size_t index, const DistrictCore &core) const
{
    const int district = m_worldChunks[index].district;
    if (district == 5 || district == 7) return 1.f;
    const auto &q = m_planLots[index].boundary;
    const V center = m_planLots[index].center;
    const float angle = DistrictLayoutAngle(q), c = std::cos(angle), s = std::sin(angle);
    float scale = 1.f;
    // Fit the largest centered template within the four parcel half-planes.
    for (size_t i = 0; i < q.size(); ++i)
    {
        const V a = q[i], b = q[(i+1)%q.size()];
        const float dx = b.x-a.x, dz = b.z-a.z;
        const float available = dx*(center.z-a.z)-dz*(center.x-a.x);
        const float needed = std::abs(dx*s-dz*c)*(core.half.x+std::abs(core.offset.x)+3.f) +
            std::abs(dx*c+dz*s)*(core.half.z+std::abs(core.offset.z)+3.f);
        if (needed > 0) scale = (std::min)(scale,available/needed);
    }
    return scale;
}

void PrototypeWorld::VisitDistrictCore(size_t localLot)
{
    if (!m_districtWorld)
        return;

    DistrictCore core;
    const size_t index = CityDistricts::Block(m_activeDistrict,localLot);

    if (!DistrictCoreLayout(index, core, true))
        return;

    const auto &lot = m_planLots[index];
    const auto &q = lot.boundary;
    const float angle = DistrictLayoutAngle(q);
    const bool returning = m_sceneTransition == SceneTransition::CaveReturn &&
        CityDistricts::HasPlaza(m_activeDistrict) && localLot == CityDistricts::PlazaLot;
    const float scale = DistrictCoreScale(index,core);
    const float x = (core.review.x + core.offset.x) * scale;
    const float z = ((returning ? PlazaArrivalDepth : core.review.z) + core.offset.z) * scale;
    m_player = {lot.center.x + x * std::cos(angle) - z * std::sin(angle), .04f,
                lot.center.z + x * std::sin(angle) + z * std::cos(angle)};
    m_stride = 0;
    m_moving = false;
    m_facing = -angle;

    for (auto &building : m_fadeBuildings)
    {
        building.opacity = 1;
        building.hold = 0;
    }

    DistrictWorldFocus(2); // Loads collision at the destination before the next movement.
}

void PrototypeWorld::NextDistrictFacility()
{
    if (!m_districtWorld)
        return;

    const auto &order = CityDistricts::FacilityTour;
    m_reviewCore = (m_reviewCore + 1) % order.size();
    VisitDistrictCore(order[m_reviewCore]);
    if (order[m_reviewCore] == CityDistricts::StationLot)
        m_systemMessages.Push(L"공용 승강장 · F 마차 이용 · D 구역 간 목적지");
    if (order[m_reviewCore] == 15)
        m_systemMessages.Push(std::to_wstring(m_activeDistrict) + L"구역 · 16 신전 앞마당");
    else if (m_activeDistrict == 7 && order[m_reviewCore] == 18)
        m_systemMessages.Push(L"7구역 · 19 마탑 앞 광장");
}
