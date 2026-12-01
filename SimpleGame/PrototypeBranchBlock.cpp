#include "stdafx.h"
#include "PrototypeWorld.h"

void PrototypeWorld::BuildBranchBlock()
{
    ActorScope actor(*this, "Guild branch block", true);
    m_buildingBlock = BuildingBlock::Branch;

    // Sixth local block fills the south-east gap: X [98,146], Z [-42,42].
    // One ordinary guild branch and thirteen shops, not another headquarters.
    const Color lane = {.37f, .39f, .37f, 1}, paving = {.43f, .44f, .41f, 1};
    const Color wood = {.28f, .22f, .17f, 1}, cloth = {.27f, .33f, .28f, 1};
    const Color ink = {.71f, .61f, .41f, 1}, iron = {.17f, .20f, .20f, 1};
    Box({122, -.3f, 0}, 48, 84, .3f, {.30f, .32f, .31f, 1});

    // Both cross streets overlap the service block; northern lanes join the exchange.
    for (float z : {-39.f, 39.f})
        PaveStudy(m_districtWorld ? 122.f : 120.f, z, m_districtWorld ? 48.f : 52.f, 4, .026f, paving);

    for (float x : {100.5f, 143.5f})
        PaveStudy(x, m_districtWorld ? 0.f : -3.5f, 2.8f, m_districtWorld ? 84.f : 85.f, .025f, lane);

    for (float x : {113.5f, 128.5f})
        PaveStudy(x, m_districtWorld ? 0.f : -3.5f, 4, m_districtWorld ? 84.f : 85.f, .027f, lane);

    // Five close-set rows leave 4.8 m between their collision footprints.
    for (float z : {-24.5f, -9.5f, 5.5f, 20.5f})
        PaveStudy(122, z, 48, 4.8f, .028f, lane);

    // Remove one middle shop plot for a modest meeting pocket opposite the branch.
    PaveStudy(124, -2, 15, 10.2f, .030f, {.46f, .45f, .40f, 1});
    PaveStudy(130, -2, 4, 3, .031f, paving);

    for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 5; ++row)
        {
            if (row == 2 && col != 0)
                continue; // Meeting pocket and separate branch below.
            const float x = 106 + col * 15.f, z = -32 + row * 15.f;

            // Slight height changes keep the frontage readable without extra geometry.
            StreetBuilding({x, 0, z}, col == 0 ? -1 : 1, (col + row) % 3, 0, {1, .94f + .03f * ((col + row) % 3), 1},
                           BuildingUse::Shop);
        }

    StreetBuilding({136, 0, -2}, 1, 2, 0, {1, 1, 1}, BuildingUse::GuildBranch);

    // Match the headquarters' temporary emblem on a shop-sized stone frontage.
    const auto panel = [&](float z, float y, float width, float height, float x, Color color) {
        Quad({x, y, z - width / 2}, {x, y, z + width / 2}, {x, y + height, z + width / 2},
             {x, y + height, z - width / 2}, color, false);
    };
    panel(-2, 3.65f, 2.4f, 2.3f, 131.72f, wood);
    Quad({131.69f, 5.7f, -2}, {131.69f, 4.8f, -1.1f}, {131.69f, 3.9f, -2}, {131.69f, 4.8f, -2.9f}, ink, false);
    panel(-2, 4.25f, .13f, 1.15f, 131.67f, iron);
    panel(-2, 4.65f, .95f, .13f, 131.65f, iron);
    panel(2, 3.9f, 1.1f, 3.1f, 131.72f, cloth);
    panel(2, 4.25f, .10f, 2.3f, 131.69f, ink);

    // Flat wall notices do not consume the narrow walkable approach.
    for (float z : {-5.f, 1.f})
    {
        panel(z, .9f, 1.65f, 1.5f, 131.72f, wood);

        for (float offset : {-.4f, .4f})
            panel(z + offset, 1.1f, .6f, 1.05f, 131.69f, {.64f, .59f, .46f, 1});
    }

    FinishBuildingAttachments();

    // A single board and bench stay inside the vacant plot, clear of every through lane.
    using Asset = RemainingModels::Asset;
    const size_t boardBegin = m_faces.size();

    if (!PlaceRemainingBoard(Asset::guild_board,Asset::board_face_guild,{121,0,-5.7f},
                             {.844f,.98f,1},{0,1.03f,.1296f},{.86f,.95f,1}))
    {
        for (float x : {119.9f, 122.1f})
            Box({x, 0, -5.7f}, .14f, .18f, 2.3f, wood);
        Box({121, 1, -5.7f}, 2.6f, .24f, 1.4f, wood);

        for (float x : {120.2f, 121.f, 121.8f})
            Quad({x - .28f, 1.2f, -5.55f}, {x + .28f, 1.2f, -5.55f}, {x + .28f, 2.15f, -5.55f}, {x - .28f, 2.15f, -5.55f},
                 {.64f, .59f, .46f, 1}, false);
    }
    Block({121, 0, -5.7f}, 2.6f, .3f, 2.4f);
    RegisterFadeBuilding(boardBegin);
    const size_t benchBegin = m_faces.size();
    if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,{118,0,1},{2.8f,.5f,.65f},1.5707963f))
        Box({118, 0, 1}, .65f, 2.8f, .5f, wood);
    Block({118, 0, 1}, .65f, 2.8f, .5f);
    RegisterFadeBuilding(benchBegin);
    MarketLamp({124, 0, 1.8f});
    MarketLamp({141.5f, 0, 36});
    AddLandmark({{131.5f, 6.5f, -2}, L"탐험가 길드 일반 지부"});
    AddLandmark({{128.5f, .1f, -2}, L"일반 지부 앞"});
    AddLandmark({{121, 2.8f, -5.7f}, L"모집·공시 게시판 · 외관"});
    AddLandmark({{113.5f, .1f, 13}, L"밀집 상업 골목"});
    AddLandmark({{128.5f, .1f, -42}, L"환전소 연결 골목"});
    AddLandmark({{99, .1f, 39}, L"생활시설 ↔ 상업 골목"});
}
