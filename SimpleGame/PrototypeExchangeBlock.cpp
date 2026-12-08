#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::BuildExchangeBlock()
{
    ActorScope actor(*this, "Exchange block", true);
    m_buildingBlock = BuildingBlock::Exchange;
    using Asset = RemainingModels::Asset;

    // Fifth local block, east of the guild: X [98,146], Z [-110,-42].
    // Transactions and inventory are controlled by PrototypeEconomy.cpp.
    constexpr float Pi = 3.14159265f;
    const Color paving = {.43f, .44f, .41f, 1}, lane = {.37f, .39f, .37f, 1};
    const Color stone = {.48f, .49f, .46f, 1}, wood = {.29f, .23f, .17f, 1};
    const Color iron = {.17f, .19f, .18f, 1}, gold = {.69f, .55f, .31f, 1};
    Box({122, -.3f, -76}, 48, 68, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(122, -47, 48, 8, .026f, paving);
    PaveStudy(122, -108, 48, 3, .026f, lane);

    // The guild's cross passage ends at X=96; overlap it to avoid a bare seam.
    PaveStudy(121, -64.5f, 50, 3, .027f, paving);

    for (float x : {100.5f, 143.5f})
        PaveStudy(x, -76, 2.8f, 64, .025f, lane);
    PaveStudy(122, -61, 8, 28, .028f, paving);
    PaveStudy(122, -75, 16, 12, .030f, {.49f, .47f, .41f, 1});
    PaveStudy(122, -95.1f, 48, 2.8f, .028f, lane);
    PaveStudy(122, -70, 48, 3, .029f, lane);

    // Narrow passages connect the forecourt to the rear lane beside the exchange.
    for (float x : {113.f, 131.f})
        PaveStudy(x, -87, 1.6f, 18, .031f, lane);

    StreetBuilding({122, 0, -88}, 1, 2, -Pi / 2, {1.3f, 1.05f, 1.6f}, BuildingUse::Exchange);
    const auto panel = [&](float x, float y, float z, float w, float h, Color color) {
        Quad({x - w / 2, y, z}, {x + w / 2, y, z}, {x + w / 2, y + h, z}, {x - w / 2, y + h, z}, color, false);
    };

    // Iron-framed counting windows and a low stone counter distinguish the frontage.
    for (float x : {117.f, 127.f})
    {
        if (!PlaceRemaining(Asset::exchange_counter,{x,0,-82}))
        {
            panel(x, 1.05f, -82.43f, 2.6f, 1.8f, wood);
            panel(x, 1.20f, -82.40f, 2.3f, 1.5f, {.24f, .27f, .23f, 1});

            for (float dx : {-.75f, 0.f, .75f})
                panel(x + dx, 1.20f, -82.36f, .09f, 1.5f, iron);
            panel(x, 1.88f, -82.35f, 2.3f, .10f, iron);
            Box({x, .8f, -82}, 2.6f, .8f, .25f, stone);
        }
        Block({x, 0, -82}, 2.6f, .8f, 1.05f);
    }

    if (!PlaceRemaining(Asset::exchange_awning,{122,0,-81.6f}))
    {
        Quad({113.5f, 3.8f, -82.7f}, {130.5f, 3.8f, -82.7f}, {130.5f, 3.2f, -80.5f}, {113.5f, 3.2f, -80.5f},
             {.32f, .29f, .22f, 1}, false);
        Box({122, 3.1f, -80.5f}, 17, .12f, .15f, wood);

    }
    // Flat magic-stone / coin pictogram; no new currency denomination or exchange rate.
    panel(122, 4.55f, -82.40f, 4.8f, 1.6f, wood);
    Quad({120.5f, 5.9f, -82.35f}, {121, 5.35f, -82.35f}, {120.5f, 4.8f, -82.35f}, {120, 5.35f, -82.35f},
         MagicStoneColor, false);

    for (int i = 0; i < 10; ++i)
    {
        const float a = 2 * Pi * i / 10, b = 2 * Pi * (i + 1) / 10;
        Tri({123.5f, 5.35f, -82.35f}, {123.5f + .5f * std::cos(a), 5.35f + .5f * std::sin(a), -82.35f},
            {123.5f + .5f * std::cos(b), 5.35f + .5f * std::sin(b), -82.35f}, gold, false);
    }

    panel(122, 5.3f, -82.33f, .8f, .1f, gold);
    Tri({122.5f, 5.35f, -82.33f}, {122.2f, 5.6f, -82.33f}, {122.2f, 5.1f, -82.33f}, gold, false);
    FinishBuildingAttachments();

    // Six compact shops frame the exchange without occupying its approach or side alleys.
    for (int side : {-1, 1})
        for (float z : {-102.f, -81.f, -57.f})
            StreetBuilding({122 + side * 14.f, 0, z}, side, z == -102.f ? 2 : side < 0 ? 0 : 1);

    // A rate board is a visual placeholder, with no invented prices or interaction.
    const size_t noticeBegin = m_faces.size();

    if (!PlaceRemainingBoard(Asset::guild_board,Asset::board_face_guild,{128.5f,0,-73.5f},
                             {.65f,.935f,1},{0,1,.1296f},{.68f,.90f,1}))
    {
        for (float x : {127.7f, 129.3f})
            Box({x, 0, -73.5f}, .14f, .18f, 2.2f, wood);
        Box({128.5f, 1, -73.5f}, 2, .25f, 1.3f, wood);
        panel(128.5f, 1.15f, -73.35f, 1.7f, 1, {.63f, .58f, .44f, 1});
    }
    Block({128.5f, 0, -73.5f}, 2, .3f, 2.3f);
    RegisterFadeBuilding(noticeBegin);
    const size_t benchBegin = m_faces.size();
    if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,{115,0,-74},{2.5f,.5f,.7f},Pi/2))
        Box({115, 0, -74}, .7f, 2.5f, .5f, wood);
    Block({115, 0, -74}, .7f, 2.5f, .5f);
    RegisterFadeBuilding(benchBegin);
    MarketLamp({117, 0, -66.5f});
    MarketLamp({133, 0, -92.5f});
    const auto name = m_districtWorld && m_activeDistrict == 2 ? L"알미너스 중앙 거래소" :
        m_districtWorld && m_activeDistrict == 3 ? L"알미너스 은행" : L"마석·스톤 환전소";
    AddLandmark({{122, 6.6f, -81.7f}, name});
    AddLandmark({{122, .1f, -70}, L"환전소 앞 대기 공간"});
    AddLandmark({{99, .1f, -64.5f}, L"길드 ↔ 환전소 거리"});
    AddLandmark({{128.5f, 2.6f, -73.5f}, L"환전 안내판 · 외관"});
    AddLandmark({{122, .1f, -95.1f}, L"환전소 뒤편 골목"});

    ActorScope clerk(*this, "Exchange clerk", true);
    m_exchangeActor = clerk.id;
    m_exchangeApproach = {122, .04f, -74.5f};
    StationAttendant({122, 0, -77}, 0, false, RafdoniaModels::LegacyNpc::Exchanger);
    Block({122, 0, -77}, .85f, .8f, 1.8f);
    AddLandmark({{122, 2.6f, -77}, L"환전소 직원 · F 마석 환전"});
}
