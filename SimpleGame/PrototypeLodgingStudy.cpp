#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::GuildBranchSign(V base, float angle)
{
    // Attach to the last placed building so signs fade and cull with its facade.
    const float c = std::cos(angle), s = std::sin(angle);
    const auto at = [&](float x, float y, float z) -> V {
        return {base.x + x * c - z * s, base.y + y, base.z + x * s + z * c};
    };
    if (PlaceRemaining(RemainingModels::Asset::guild_sign,at(-4.28f,3.3f,0),{1,1,1},angle + 1.5707963f))
    {
        FinishBuildingAttachments();
        return;
    }
    const Color wood = {.28f, .22f, .17f, 1}, ink = {.71f, .61f, .41f, 1};
    Box(at(-4.28f, 3.7f, 0), .12f, 2.4f, 2.2f, wood, angle);
    Quad(at(-4.36f, 5.7f, 0), at(-4.36f, 4.8f, .9f), at(-4.36f, 3.9f, 0), at(-4.36f, 4.8f, -.9f), ink, false);
    Box(at(-4.39f, 4.25f, 0), .035f, .13f, 1.15f, wood, angle);
    Box(at(-4.4f, 4.65f, 0), .035f, .95f, .13f, wood, angle);

    for (float z : {-3.f, 3.f})
    {
        Box(at(-4.28f, .9f, z), .12f, 1.7f, 1.5f, wood, angle);

        for (float offset : {-.4f, .4f})
            Quad(at(-4.36f, 1.1f, z + offset - .28f), at(-4.36f, 2.15f, z + offset - .28f),
                 at(-4.36f, 2.15f, z + offset + .28f), at(-4.36f, 1.1f, z + offset + .28f), {.64f, .59f, .46f, 1},
                 false);
    }

    FinishBuildingAttachments();
}

void PrototypeWorld::SelectLodgingStudy()
{
    m_districtWorld = false;
    m_lodgingStudy = true;
    m_districtPlan = false;
    m_layoutStudy = false;
    m_scaleStudy = true;
    m_marketStudy = true;
    m_streetStudy = false;
    m_faces.clear();
    m_obstacles.clear();
    m_landmarks.clear();
    m_roads.clear();
    m_boundary.clear();
    m_districts.clear();
    m_planLots.clear();
    ResetActors();
    m_fadeBuildings.clear();
    m_buildingInstances.clear();
    m_marketLamps.clear();
    m_houses = 0;

    // Local metre-scale review of adjacent 12, G and 13. District plan coordinates
    // remain a separate schematic; this is not a conversion of the entire city.
    BuildStationBlock();
    BuildLodgingBlock();
    BuildLogisticsBlock();
    m_labels = true;
    ResetStudy();
}

void PrototypeWorld::BuildLodgingBlock()
{
    ActorScope actor(*this, "Lodging block", true);
    m_buildingBlock = BuildingBlock::Lodging;
    constexpr float Pi = 3.14159265f;
    const Color ground = {.30f, .32f, .31f, 1}, paving = {.46f, .46f, .42f, 1};
    const Color lane = {.37f, .39f, .37f, 1}, wood = {.30f, .23f, .17f, 1};
    Box({108, -.3f, 0}, 76, 84, .3f, ground);

    // Twelve-metre avenue joins the station lane without a height discontinuity.
    PaveStudy(107, 0, 74, 12, .023f, {.41f, .42f, .39f, 1});

    for (float z : {-8.f, 8.f})
        PaveStudy(108, z, 76, 4, .026f, paving);

    for (float z : {-39.f, 39.f})
        PaveStudy(108, z, 76, 4, .026f, paving);

    for (float x : {72.f, 107.f, 125.f, 144.f})
        PaveStudy(x, 0, 4, 78, .027f, lane);
    PaveStudy(108, 23, 76, 4, .029f, lane);
    PaveStudy(125, -22.5f, 38, 4, .029f, lane);
    PaveStudy(89, 25, 4, 28, .029f, lane);

    // U-shaped inn: a long rear wing and two side wings opening to the avenue.
    PaveStudy(89, -18, 9, 14, .030f, paving);
    PaveStudy(89, -8, 9, 8, .031f, paving);
    StreetBuilding({89, 0, -30}, 1, 0, -Pi / 2, {1, 1.06f, 2}, BuildingUse::Inn);
    SetBuildingServicePlaza({89, 0, -18}, 9, 14);
    StreetBuilding({80, 0, -17}, -1, 1, 0, {1, 1, 1}, BuildingUse::Inn);
    SetBuildingServicePlaza({89, 0, -18}, 9, 14);
    StreetBuilding({98, 0, -17}, 1, 1, 0, {1, 1, 1}, BuildingUse::Inn);
    SetBuildingServicePlaza({89, 0, -18}, 9, 14);

    for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 2; ++col)
        {
            const V p = {116 + 18.f * col, 0, -30 + 15.f * row};
            const bool branch = col == 1 && row == 1;
            StreetBuilding(p, 1, (row + col) % 3, 0, {1, 1, 1},
                           branch ? BuildingUse::GuildBranch : BuildingUse::Residence);

            if (branch)
                GuildBranchSign(p);
        }

    // Dense southern housing: two rows with a cross alley, shops facing the avenue.
    for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 4; ++col)
        {
            const bool shop = row == 0 && col >= 2;
            StreetBuilding({80 + 18.f * col, 0, 15.5f + 15.f * row}, col % 2 ? 1 : -1, (row + col) % 3, 0,
                           {1, .94f + .03f * (col % 3), 1}, shop ? BuildingUse::Shop : BuildingUse::Residence);
        }

    // Small furnishings live against the court edges, leaving a direct central path.
    const size_t furniture = m_faces.size();

    for (float x : {85.f, 93.f})
    {
        if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,{x,0,-19},{2.4f,.5f,.6f},Pi/2))
            Box({x, 0, -19}, .6f, 2.4f, .5f, wood);
        Block({x, 0, -19}, .6f, 2.4f, .5f);
    }

    if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Crate,{86,0,27},{1,.8f,1}))
        Box({86, 0, 27}, 1, 1, .8f, wood);
    Block({86, 0, 27}, 1, 1, .8f);
    RegisterFadeBuilding(furniture);

    for (V p : {V{102, 0, -9}, V{139, 0, 9}, V{110, 0, 26}, V{75, 0, -8}})
        MarketLamp(p);
    AddLandmark({{89, 4, -24}, L"17 숙박·주거 · 안뜰 여관"});
    AddLandmark({{89, .1f, -12}, L"여관 안뜰 진입"});
    AddLandmark({{129.5f, 6, -15}, L"숙박·주거 블록 · 일반 지부"});
    AddLandmark({{107, .1f, 23}, L"중산층 주거 · 순환 골목"});
    AddLandmark({{116, 5, 15}, L"여행용품 점포 · 상층 주거"});
    AddLandmark({{143, .1f, 0}, L"승강장 ↔ 숙박 연결로"});
    AddLandmark({{107, .1f, 0}, L"승강장 ↔ 숙박 거리 · 폭 12m"});
}
