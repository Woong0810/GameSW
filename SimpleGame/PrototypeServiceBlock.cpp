#include "stdafx.h"
#include "PrototypeWorld.h"

void PrototypeWorld::BuildServiceBlock()
{
    ActorScope actor(*this, "Administration block", true);
    m_buildingBlock = BuildingBlock::Services;

    // Third local block: east of the market, X [34,98], Z [-42,42].
    // BuildGuildBlock connects along this block's northern edge.
    constexpr float Pi = 3.14159265f;
    const Color paving = {.43f, .44f, .42f, 1}, lane = {.37f, .39f, .38f, 1};
    const Color wood = {.29f, .23f, .18f, 1}, stone = {.48f, .49f, .47f, 1};
    const Color ink = {.78f, .68f, .46f, 1};
    Box({66, -.3f, 0}, 64, 84, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(62, 7, 8, 62, .022f, paving);

    for (float x : {56.5f, 67.5f})
        PaveStudy(x, 6, 3, 64, .024f, {.49f, .49f, .46f, 1});

    // Keep two different entries: a narrow northern turn and the southern shop lane.
    PaveStudy(42, -27.5f, 16, 2.8f, .026f, lane);
    PaveStudy(50, -26.25f, 2.8f, 5.3f, .027f, lane);
    PaveStudy(56, -25, 12, 3.2f, .028f, paving);
    PaveStudy(66, 24.5f, 64, 3.2f, .026f, lane);

    for (float z : {-39.f, 39.f})
        PaveStudy(66, z, 64, 4, .026f, lane);

    for (float x : {39.f, 83.f, 96.f})
        PaveStudy(x, 0, 2.8f, 78, .025f, lane);

    for (float z : {-10.5f, 2.5f, 16.f})
        PaveStudy(66, z, 60, 2.8f, .027f, lane);

    // Administrative forecourt remains small enough to read as part of a dense district.
    PaveStudy(62, -20, 14, 10, .030f, {.48f, .46f, .41f, 1});

    enum class Sign
    {
        Sword,
        Bread,
        Goods,
        Mug,
        Crystal,
        Flask
    };
    const auto shop = [&](V p, int side, int variant, const wchar_t *name, Sign symbol) {
        StreetBuilding(p, side, variant, 0, {1, 1, 1},
                       symbol == Sign::Flask ? BuildingUse::Workshop :
                       symbol == Sign::Mug ? BuildingUse::Inn : BuildingUse::Shop);
        if (symbol == Sign::Flask)
            m_buildingInstances.back().placement.serviceOccupation = NpcOccupation::Alchemist;
        m_buildingInstances.back().placement.shop = symbol == Sign::Sword ? ShopKind::Equipment :
            symbol == Sign::Bread ? ShopKind::Food : symbol == Sign::Crystal ? ShopKind::Magic :
            symbol == Sign::Goods ? ShopKind::Supplies : ShopKind::None;
        const float faceX = p.x - side * 4.25f;
        const auto panel = [&](float u, float y, float width, float height, Color color, float lift = 0.f) {
            const float x = faceX - side * lift;
            Quad({x, y, p.z + u - width / 2}, {x, y, p.z + u + width / 2}, {x, y + height, p.z + u + width / 2},
                 {x, y + height, p.z + u - width / 2}, color, false);
        };
        panel(0, 3.85f, 2.7f, 1.15f, wood);

        if (symbol == Sign::Sword)
        {
            panel(0, 3.96f, .13f, .85f, ink, .015f);
            panel(0, 4.22f, .75f, .12f, ink, .016f);
        }
        else if (symbol == Sign::Bread)
        {
            panel(0, 4.15f, 1.2f, .56f, {.78f, .53f, .26f, 1}, .015f);
            for (float u : {-.35f, 0.f, .35f})
                panel(u, 4.46f, .10f, .20f, wood, .025f);
        }
        else if (symbol == Sign::Crystal)
        {
            const float x = faceX - side * .015f;
            Quad({x, 4.87f, p.z}, {x, 4.43f, p.z + .37f}, {x, 3.99f, p.z}, {x, 4.43f, p.z - .37f},
                 {.58f, .51f, .68f, 1}, false);
        }
        else if (symbol == Sign::Flask)
        {
            panel(0, 4.06f, .8f, .48f, {.39f, .62f, .55f, 1}, .015f);
            panel(0, 4.54f, .23f, .30f, ink, .015f);
        }
        else if (symbol == Sign::Mug)
        {
            panel(-.10f, 4.08f, .66f, .65f, ink, .015f);
            panel(.34f, 4.23f, .35f, .37f, ink, .015f);
            panel(.35f, 4.31f, .17f, .20f, wood, .025f);
        }
        else
        {
            panel(0, 4.10f, .95f, .62f, ink, .015f);
            panel(0, 4.10f, .12f, .62f, wood, .025f);
            panel(0, 4.37f, .95f, .10f, wood, .025f);
        }

        FinishBuildingAttachments();
        AddLandmark({{p.x - side * 5.3f, 3.8f, p.z}, name});
    };

    // Shop fronts face the 8 m service street; rear lanes serve upper-floor homes.
    // Reuse the duplicate equipment frontage for food; positions and NPC count stay unchanged.
    shop({48, 0, -17}, -1, 0, L"장비 상점", Sign::Sword);
    shop({48, 0, -4}, -1, 1, L"식료품점", Sign::Bread);
    shop({48, 0, 9}, -1, 0, L"잡화점", Sign::Goods);
    // Put the magic storefront on the near end instead of behind the workshop roof.
    shop({48, 0, 32}, -1, 0, L"마법 상점", Sign::Crystal);
    shop({76, 0, -17}, 1, 1, L"주점", Sign::Mug);
    shop({76, 0, -4}, 1, 1, L"연금술·마법 공방", Sign::Flask);
    StreetBuilding({76, 0, 9}, 1, 2, 0, {1, 1, 1}, BuildingUse::Residence);
    StreetBuilding({76, 0, 32}, 1, 2, 0, {1, 1, 1}, BuildingUse::Residence);

    for (float z : {-17.f, -4.f, 9.f, 32.f})
        StreetBuilding({89, 0, z}, 1, 2, 0, {1, 1, 1}, BuildingUse::Residence);

    // Broad, slightly taller stone frontage and restrained banners mark the administration.
    StreetBuilding({62, 0, -31}, 1, 2, -Pi / 2, {1.05f, 1.18f, 1.8f}, BuildingUse::Administration);

    for (float x : {55.4f, 68.6f})
    {
        Box({x, 0, -26.1f}, .5f, .6f, 5.8f, stone);
        Block({x, 0, -26.1f}, .5f, .6f, 5.8f);
    }

    Box({62, 5.8f, -26.1f}, 13.7f, .6f, .4f, stone);

    for (float x : {57.f, 67.f})
    {
        Quad({x - .5f, 5.9f, -26.65f}, {x + .5f, 5.9f, -26.65f}, {x + .5f, 9.3f, -26.65f}, {x - .5f, 9.3f, -26.65f},
             {.37f, .24f, .24f, 1}, false);
        Quad({x - .06f, 6.4f, -26.63f}, {x + .06f, 6.4f, -26.63f}, {x + .06f, 8.8f, -26.63f}, {x - .06f, 8.8f, -26.63f},
             ink, false);
    }

    FinishBuildingAttachments();
    AddLandmark({{62, 6.5f, -25.5f}, m_districtWorld && m_activeDistrict == 7 ? L"7구역 행정청" : L"5구역 행정청"});

    // Former placeholder stop is now a civic rest shelter. The district's one
    // carriage station has moved to BuildStationBlock, with room for waiting teams.
    // Low paving stays walkable; only the bench, posts and notice board block movement.
    PaveStudy(68, -13, 3.6f, 8, .033f, {.51f, .48f, .40f, 1});
    using Asset = RemainingModels::Asset;
    const size_t stopBegin = m_faces.size();
    const bool detailed = PlaceRemaining(Asset::civic_shelter,{68,0,-13});

    for (float x : {66.6f, 69.4f})
        for (float z : {-16.5f, -9.5f})
        {
            if (!detailed) Box({x, 0, z}, .14f, .14f, 2.8f, wood);
            Block({x, 0, z}, .16f, .16f, 2.8f);
        }

    if (!detailed)
        Quad({66.3f, 2.8f, -17}, {69.7f, 3.1f, -17}, {69.7f, 3.1f, -9}, {66.3f, 2.8f, -9}, wood, false);
    if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,{69,0,-13},{3.4f,.5f,.65f},Pi/2))
        Box({69, 0, -13}, .65f, 3.4f, .5f, wood);
    Block({69, 0, -13}, .65f, 3.4f, .5f);
    if (!PlaceRemaining(Asset::notice_stand,{68,0,-18},{.45f,1,.72f}))
    {
        Box({68, 0, -18}, .18f, .18f, 2.5f, wood);
        Box({68, 1.6f, -18}, 1.35f, .16f, .75f, stone);
    }
    Block({68, 0, -18}, .3f, .3f, 2.5f);
    RegisterFadeBuilding(stopBegin);
    AddLandmark({{68, 3.5f, -13}, L"행정청 앞 쉼터"});

    // Tavern-side furniture leaves the cross street open.
    for (float z : {30.f, 34.f})
    {
        Box({54, 0, z}, 1, 1, .8f, wood);
        Block({54, 0, z}, 1, 1, .8f);
    }

    MarketLamp({57, 0, -13});
    MarketLamp({67, 0, 20});
    AddLandmark({{38, .1f, 24.5f}, L"시장 ↔ 생활시설 거리"});
    AddLandmark({{84, .1f, 16}, L"중산층 주거 · 후면 골목"});
}
