#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::SelectMarketStudy()
{
    m_districtWorld = false;
    m_lodgingStudy = false;
    m_districtPlan = false;
    BuildMarketStudy();
    m_labels = false;
    ResetStudy();
}

void PrototypeWorld::PaveStudy(float x, float z, float width, float depth, float y, Color color, bool walkable)
{
    ActorScope actor(*this, "Paving", false);

    if (m_districtWorld)
    {
        // Large city views reuse broad paving surfaces with the baked tile colors.
        const size_t begin = m_faces.size();
        const auto surface = walkable ? RemainingSurfaceColor(RemainingModels::Asset::city_plaza_tile, color,
                                                               static_cast<int>(x + z * 251)) : color;
        Quad({x - width / 2, y, z - depth / 2}, {x - width / 2, y, z + depth / 2}, {x + width / 2, y, z + depth / 2},
             {x + width / 2, y, z - depth / 2}, surface, false);
        for (size_t i = begin; i < m_faces.size(); ++i)
            m_faces[i].walkablePaving = walkable;
        return;
    }

    const int cols = static_cast<int>(std::ceil(width / 2)), rows = static_cast<int>(std::ceil(depth / 2));
    const float dx = width / cols, dz = depth / rows;
    Quad({x - width / 2, y - .002f, z - depth / 2}, {x - width / 2, y - .002f, z + depth / 2},
         {x + width / 2, y - .002f, z + depth / 2}, {x + width / 2, y - .002f, z - depth / 2}, Tint(color, .75f),
         false);

    for (int row = 0; row < rows; ++row)
        for (int col = 0; col < cols; ++col)
        {
            const float a = x - width / 2 + col * dx + .025f, b = z - depth / 2 + row * dz + .025f;
            const Color stone = Tint(color, .95f + (Hash(row * cols + col) % 7) * .012f);
            Quad({a, y, b}, {a, y, b + dz - .05f}, {a + dx - .05f, y, b + dz - .05f}, {a + dx - .05f, y, b}, stone,
                 false);
        }
}

void PrototypeWorld::BuildMarketStudy()
{
    ResetActors();
    m_buildingInstances.clear();
    m_buildingBlock = BuildingBlock::Market;
    m_marketStudy = true;
    m_scaleStudy = true;
    m_streetStudy = false;
    m_layoutStudy = false;
    m_faces.clear();
    m_obstacles.clear();
    m_districts.clear();
    m_roads.clear();
    m_landmarks.clear();
    m_boundary.clear();
    m_fadeBuildings.clear();
    m_marketLamps.clear();
    m_houses = 0;

    // Western market/workshops; service and guild blocks complete the eastern half.
    Box({0, -.3f, -34}, 68, 152, .3f, {.30f, .32f, .31f, 1});
    BuildMarketBlock();
    BuildWorkshopBlock();
    BuildServiceBlock();
    BuildGuildBlock();
    BuildExchangeBlock();
    BuildBranchBlock();
    BuildStationBlock();
}

void PrototypeWorld::BuildMarketBlock()
{
    ActorScope actor(*this, "Market block", true);
    m_buildingBlock = BuildingBlock::Market;

    if (m_districtWorld)
        Box({0, -.3f, 0}, 68, 84, .3f, {.30f, .32f, .31f, 1});
    const auto pave = [&](float x, float z, float width, float depth, float y, Color color) {
        PaveStudy(x, z, width, depth, y, color);
    };
    pave(0, 0, 12, 82, .022f, {.43f, .44f, .42f, 1});

    for (int side : {-1, 1})
    {
        pave(side * 8.f, 0, 4, 82, .024f, {.51f, .51f, .48f, 1});
        pave(side * 20.f, 0, 3.8f, 82, .024f, {.37f, .39f, .38f, 1});
        pave(side * 33.f, 0, 2, 82, .024f, {.34f, .36f, .35f, 1});

        // 13 m spacing minus a 10.2 m footprint gives 2.8 m cross alleys.
        for (float z : {-27.5f, -14.5f, -1.5f, 11.5f, 24.5f})
            pave(side * 20.f, z, 28, 2.8f, .026f, {.42f, .43f, .40f, 1});
        pave(side * 20.f, -41, 28, 2, .026f, {.42f, .43f, .40f, 1});
        pave(side * 20.f, 40, 28, 4, .026f, {.42f, .43f, .40f, 1});

        // Only one shop-sized opening in each frontage becomes the small market.
        int variant = side == 1 ? 1 : 0;

        for (float z : {-34.f, -21.f, 5.f, 18.f, 31.f})
            StreetBuilding({side * 14.f, 0, z}, side, (variant++) % 3, 0, {1, 1, 1},
                           side == 1 && z == 31.f ? BuildingUse::Inn : BuildingUse::Shop);

        for (float z : {-34.f, -21.f, -8.f, 5.f, 18.f, 31.f})
            StreetBuilding({side * 26.f, 0, z}, side, (variant++) % 3, 0, {1, 1, 1},
                           side == -1 && z == 18.f ? BuildingUse::Workshop : BuildingUse::Shop);
    }

    // A compact trading pocket, not a monumental civic square.
    pave(0, -8, 22, 15, .029f, {.48f, .47f, .42f, 1});

    for (int side : {-1, 1})
        pave(side * 15.5f, -8, 9, 15, .027f, {.40f, .41f, .38f, 1});

    for (int side : {-1, 1})
        for (int row = 0; row < 2; ++row)
        {
            const V p = {side * 9.f, 0, -12.f + row * 7.f};
            const size_t begin = m_faces.size();
            const Color wood = {.29f, .23f, .17f, 1};
            const Color cloth = side < 0 ? Color{.43f, .29f, .22f, 1} : Color{.32f, .37f, .29f, 1};
            using Asset = RemainingModels::Asset;
            constexpr Asset goods[] = {Asset::produce_apples,Asset::produce_bread,Asset::produce_herbs};
            const bool detailed = m_buildingLibrary.RemainingVisual(Asset::market_stall_counter) &&
                m_buildingLibrary.RemainingVisual(Asset::market_stall_canopy) &&
                m_buildingLibrary.RemainingVisual(goods[0]) && m_buildingLibrary.RemainingVisual(goods[1]) &&
                m_buildingLibrary.RemainingVisual(goods[2]);
            if (detailed)
            {
                PlaceRemainingInstance(Asset::market_stall_counter,p);
                PlaceRemainingInstance(Asset::market_stall_canopy,p);
                for (int i = 0; i < 3; ++i)
                    PlaceRemainingInstance(goods[i],{p.x + static_cast<float>(i - 1) * .94f,1.14f,p.z});
            }
            else
            {
                Box({p.x, .2f, p.z}, 3.2f, 2.4f, .82f, wood);
                Box({p.x, 1.02f, p.z}, 3.5f, 2.7f, .12f, {.43f, .34f, .23f, 1});

                for (int a : {-1, 1})
                    for (int b : {-1, 1})
                        Box({p.x + a * 1.55f, 0, p.z + b * 1.12f}, .10f, .10f, 2.5f, wood);
                Quad({p.x - 1.85f, 2.5f, p.z - 1.4f}, {p.x - 1.85f, 2.5f, p.z + 1.4f}, {p.x, 2.9f, p.z + 1.4f},
                     {p.x, 2.9f, p.z - 1.4f}, cloth, false);
                Quad({p.x, 2.9f, p.z - 1.4f}, {p.x, 2.9f, p.z + 1.4f}, {p.x + 1.85f, 2.5f, p.z + 1.4f},
                     {p.x + 1.85f, 2.5f, p.z - 1.4f}, Tint(cloth, .85f), false);

                for (int crate = -1; crate <= 1; ++crate)
                {
                    Box({p.x + crate * .94f, 1.14f, p.z}, .78f, 1.4f, .22f, Tint(wood, 1.2f));

                    // One colored produce mass instead of individually modelled items.
                    Box({p.x + crate * .94f, 1.36f, p.z}, .46f, 1.1f, .18f,
                        row == 0 ? Color{.56f, .43f, .24f, 1} : Color{.39f, .43f, .28f, 1});
                }
            }

            Block(p, 3.5f, 2.7f, 2.9f);
            RegisterFadeBuilding(begin);
        }

    // Street furniture stays outside the twelve-metre central route.
    for (int side : {-1, 1})
    {
        const V p = {side * 19.f, 0, -8};
        MarketLamp(p);
        if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,{side * 16.f,0,-8},
                               {2.8f,.52f,.8f},1.5707963f))
            Box({side * 16.f, 0, -8}, .8f, 2.8f, .52f, {.32f, .26f, .18f, 1});
        Block({side * 16.f, 0, -8}, .8f, 2.8f, .52f);
    }

    for (int i = 0; i < 3; ++i)
    {
        const V p = {-31, 0, 20 + i * 1.3f};
        if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Barrel,p,{.9f,.95f,.9f}))
        {
            Cylinder(p, .42f, .95f, {.36f, .28f, .18f, 1}, 8);
            Cylinder({p.x, .20f, p.z}, .44f, .09f, {.20f, .22f, .21f, 1}, 8);
            Cylinder({p.x, .72f, p.z}, .44f, .09f, {.20f, .22f, .21f, 1}, 8);
        }
        Block(p, .9f, .9f, .95f);
    }

    const Landmark labels[] = {{{0, .1f, 38}, L"시장 진입 대로"},        {{0, .1f, -8}, L"컴멜비 노점 소광장"},
                               {{14, 11, 31}, L"여관 · 외관"},           {{-26, 11, 18}, L"공방 · 외관"},
                               {{-20, .1f, 24.5f}, L"상점 뒤편 골목"},   {{20, .1f, 11.5f}, L"상업 연결 골목"},
                               {{0, .1f, -45}, L"시장 ↔ 여관·공방 거리"}};

    for (const auto &label : labels)
        AddLandmark(label);
}
