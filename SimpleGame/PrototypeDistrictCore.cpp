#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

bool PrototypeWorld::DistrictCoreLayout(size_t lot, DistrictCore &core)
{
    core = {};

    switch (lot)
    {
    case 11: // A market
        core.half = {34, 0, 42};
        core.review = {0, 0, 30};
        core.exits = {V{0, 0, -41}, V{0, 0, 41}};
        core.exitsAlongZ = true;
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

    case 16:
        core.origin = {108, 0, 0};
        core.half = {38, 0, 42};
        core.hasBranch = true;
        core.exits = {V{-38, 0, 0}, V{38, 0, 0}};
        break;

    case 17:
        core.origin = {180, 0, 0};
        core.half = {34, 0, 42};
        core.hasBranch = true;
        core.exits = {V{-34, 0, 0}, V{34, 0, 0}};
        break;

    case 18:
        core.origin = {252, 0, 0};
        core.half = {38, 0, 42};
        core.hasBranch = true;
        core.exits = {V{-38, 0, 0}, V{38, 0, 0}};
        break;

    default:
        return false;
    }

    return true;
}

void PrototypeWorld::VisitDistrictCore(size_t index)
{
    if (!m_districtWorld)
        return;

    DistrictCore core;

    if (!DistrictCoreLayout(index, core))
        return;

    const auto &lot = m_planLots[index];
    const auto &q = lot.boundary;
    const float angle = std::atan2(q[2].z - q[1].z + q[3].z - q[0].z, q[2].x - q[1].x + q[3].x - q[0].x);
    const float x = core.review.x + core.offset.x, z = core.review.z + core.offset.z;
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

    constexpr size_t order[] = {11, 19, 5, 2, 3, 8, 17, 16, 18};
    m_reviewCore = (m_reviewCore + 1) % 9;
    VisitDistrictCore(order[m_reviewCore]);
}
