#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::BuildLogisticsBlock()
{
    ActorScope actor(*this, "Logistics block", true);

    // Third local block: X [214,290], Z [-42,42]. Keep the avenue continuous.
    m_buildingBlock = BuildingBlock::Logistics;
    constexpr float Pi = 3.14159265f;
    const Color stone = {.44f, .44f, .40f, 1}, lane = {.36f, .38f, .36f, 1};
    const Color wood = {.32f, .24f, .16f, 1}, iron = {.18f, .20f, .19f, 1}, mark = {.64f, .55f, .39f, 1};
    Box({252, -.3f, 0}, 76, 84, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(252, 0, 76, 12, .023f, {.41f, .42f, .39f, 1});

    for (float z : {-8.f, 8.f, -39.f, 39.f})
        PaveStudy(252, z, 76, 4, .026f, stone);

    for (float x : {216.f, 288.f})
        PaveStudy(x, 0, 4, 78, .027f, lane);

    // Broad loading apron: large surfaces avoid multiplying individual paving tiles.
    Quad({218, .024f, -21}, {218, .024f, -10}, {286, .024f, -10}, {286, .024f, -21}, stone, false);

    for (float x : {240.f, 264.f})
        PaveStudy(x, -23.5f, 4, 31, .027f, lane);

    for (float x : {234.f, 252.f, 270.f})
        PaveStudy(x, 24, 4, 30, .028f, lane);
    PaveStudy(252, 23.5f, 76, 4, .029f, lane);

    const auto warehouse = [&](float x, float z, bool large) {
        const float direction = large ? 1.f : -1.f;
        StreetBuilding({x, 0, z}, 1, 2, large ? -Pi / 2 : Pi / 2, large ? V{1.4f, .68f, 1.8f} : V{1, .72f, 1},
                       BuildingUse::Warehouse);

        // Wide twin freight doors and iron bands distinguish shared warehouse modules.
        const float front = z + direction * (large ? 6.f : 4.3f);

        for (float side : {-1.f, 1.f})
            Box({x + side * 1.25f, .08f, front}, 2.45f, .10f, 3.35f, wood);

        for (float y : {.65f, 2.65f})
            Box({x, y, front + direction * .06f}, 4.9f, .035f, .13f, iron);
        Box({x, 3.55f, front}, 5.4f, .16f, .22f, wood);
        FinishBuildingAttachments();
    };

    for (float x : {228.f, 252.f, 276.f})
        warehouse(x, -28, true);

    for (int col = 0; col < 4; ++col)
    {
        const float x = 225 + 18.f * col;
        const bool branch = col == 0;
        StreetBuilding({x, 0, 16}, 1, branch ? 2 : col % 3, Pi / 2, {1, 1, 1},
                       branch ? BuildingUse::GuildBranch : BuildingUse::Wholesale);

        if (branch)
            GuildBranchSign({x, 0, 16}, Pi / 2);

        if (col == 0 || col == 3)
            warehouse(x, 31.5f, false);
        else
            StreetBuilding({x, 0, 31.5f}, 1, col % 3, Pi / 2, {1, .9f, 1}, BuildingUse::Workshop);
    }

    using Asset = RemainingModels::Asset;
    using Environment = RafdoniaModels::Environment;
    // Three cargo stacks, each with its own fade/culling range and collision.
    for (float x : {224.f, 248.f, 272.f})
    {
        const size_t begin = m_faces.size();
        const bool detailed = m_buildingLibrary.EnvironmentVisual(Environment::Crate) &&
            PlaceRemaining(Asset::cargo_pallet,{x,0,-20});
        if (detailed)
        {
            for (float dx : {-1.2f,0.f,1.2f})
                PlaceRafdoniaProp(Environment::Crate,{x + dx,.16f,-20},{1.08f,1.1f,1.35f});
            PlaceRafdoniaProp(Environment::Crate,{x,1.26f,-20},{1.08f,.8f,1.35f});
        }
        else
        {
            Box({x, 0, -20}, 3.8f, 1.6f, .16f, wood);

            for (float dx : {-1.2f, 0.f, 1.2f})
            {
                Box({x + dx, .16f, -20}, 1.08f, 1.35f, 1.1f, wood);
                for (float y : {.38f, .96f})
                    Box({x + dx, y, -19.31f}, 1.1f, .04f, .10f, iron);
            }
            Box({x, .16f + 1.1f, -20}, 1.08f, 1.35f, .8f, Tint(wood, 1.12f));
        }
        Block({x, 0, -20}, 3.8f, 1.6f, 2.06f);
        RegisterFadeBuilding(begin);

        for (float dx : {-4.f, 4.f})
            Box({x + dx, .03f, -17}, .10f, 5, .01f, mark);
    }

    // Two stationary handcarts in loading bays, clear of the 12 m through road.
    for (float x : {231.f, 279.f})
    {
        const size_t begin = m_faces.size();
        if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Handcart,{x+.65f,0,-14},{1.8f,1.7f,3.7f},-Pi/2))
        {
            Box({x, .65f, -14}, 2.2f, 1.3f, .18f, wood);
            Box({x, .83f, -14}, 1.5f, 1.05f, .85f, Tint(wood, 1.1f));

            for (float dz : {-.53f, .53f})
            {
                Box({x + 1.65f, .75f, -14 + dz}, 1.5f, .10f, .12f, wood);
                const float z = -14 + dz * 1.5f;
                for (int i = 0; i < 10; ++i)
                {
                    const float a = 2 * Pi * i / 10, b = 2 * Pi * (i + 1) / 10;
                    Tri({x, .48f, z}, {x + .46f * std::cos(a), .48f + .46f * std::sin(a), z},
                        {x + .46f * std::cos(b), .48f + .46f * std::sin(b), z}, iron, false);
                }
            }
        }

        Block({x + .65f, 0, -14}, 3.7f, 1.8f, 1.7f);
        RegisterFadeBuilding(begin);
    }

    for (V p : {V{219, 0, 9}, V{263, 0, -9}, V{285, 0, 26}})
        MarketLamp(p);
    AddLandmark({{216, .1f, 0}, L"19 도매·물류 진입 · 시작 위치"});
    AddLandmark({{254, 7, -28}, L"공동 물류 창고 · 화물 출입문"});
    AddLandmark({{254, .1f, -15}, L"하역 마당 · 대로와 분리"});
    AddLandmark({{225, 6, 11.5f}, L"도매·물류 블록 · 일반 지부"});
    AddLandmark({{261, 5, 11.5f}, L"도매 점포 거리"});
    AddLandmark({{252, .1f, 23.5f}, L"포장·수리 공방 연결 골목"});
    AddLandmark({{286, .1f, 0}, L"동쪽 검토 경계"});
}
