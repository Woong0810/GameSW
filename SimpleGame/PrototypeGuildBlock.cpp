#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::BuildGuildBlock()
{
    ActorScope actor(*this, "Guild headquarters block", true);
    m_buildingBlock = BuildingBlock::Guild;

    // Fourth local block completes the north-east corner, X [34,98], Z [-110,-42].
    // One guild headquarters consists of a central hall and two attached wings.
    const Color stone = {.46f, .49f, .47f, 1}, trim = {.57f, .56f, .51f, 1};
    const Color wood = {.28f, .22f, .17f, 1}, roof = {.36f, .27f, .20f, 1};
    const Color iron = {.17f, .20f, .20f, 1}, cloth = {.27f, .33f, .28f, 1}, ink = {.71f, .61f, .41f, 1};
    const Color lane = {.38f, .40f, .38f, 1};
    Box({66, -.3f, -76}, 64, 68, .3f, {.30f, .32f, .31f, 1});

    // Cross street continues from the workshop junction; two side streets bypass the administration.
    PaveStudy(66, -47, 64, 8, .026f, {.46f, .46f, .42f, 1});

    for (float x : {39.f, 93.f})
        PaveStudy(x, -75, 3, 66, .024f, lane);
    PaveStudy(66, -108, 64, 3, .026f, lane);

    if (!m_districtWorld)
    {
        PaveStudy(39, -40, 3, 14, .027f, lane);
        PaveStudy(83, -40, 3, 14, .027f, lane);
    }

    PaveStudy(66, -63, 10, 32, .028f, {.47f, .46f, .42f, 1});
    PaveStudy(66, -63, 24, 20, .030f, {.49f, .48f, .43f, 1});
    PaveStudy(66, -64.5f, 60, 3, .031f, lane);

    // Flat threshold: the study's walking surface has no stairs or interior navigation.
    PaveStudy(66, -74.2f, 20, 3.6f, .033f, {.56f, .54f, .47f, 1});

    // Shared by the fallback facade and the courtyard notice boards.
    const auto panel = [&](float x, float y, float z, float w, float h, Color color) {
        Quad({x - w / 2, y, z}, {x + w / 2, y, z}, {x + w / 2, y + h, z}, {x - w / 2, y + h, z}, color, false);
    };

    const size_t hallBegin = m_faces.size();
    ++m_houses;
    Block({66, 0, -86}, 30.2f, 20.2f, 21.2f);
    const bool detailedHall = PlaceRafdoniaProp(RafdoniaModels::Environment::GuildHall,{66,0,-86},{30.2f,21.2f,20.2f});
    if (!detailedHall)
    {
        Box({66, 0, -86}, 30, 20, 14, stone);

        for (float y : {.25f, 4.5f, 9.f, 13.8f})
            Box({66, y, -86}, 30.2f, 20.2f, .20f, y == .25f ? trim : wood);

        // Broad wooden roof courses keep the large silhouette inexpensive.
        for (int slope : {-1, 1})
        {
            for (int course = 0; course < 4; ++course)
            {
                const float a = course / 4.f, b = (course + 1) / 4.f;
                const float za = -86 + slope * 10.5f * a, zb = -86 + slope * 10.5f * b;
                Quad({50.5f, 21 - 7 * a, za}, {81.5f, 21 - 7 * a, za}, {81.5f, 21 - 7 * b, zb}, {50.5f, 21 - 7 * b, zb},
                     Tint(roof, (slope == 1 ? 1.f : .8f) * (course % 2 ? .91f : 1.f)), false);
            }
        }

        for (float x : {50.9f, 81.1f})
            Tri({x, 14, -96.3f}, {x, 21, -86}, {x, 14, -75.7f}, stone, false);
        Box({66, 20.96f, -86}, 31.2f, .22f, .18f, wood);

        for (int back = 0; back < 2; ++back)
            for (int floor = 0; floor < 3; ++floor)
                for (int bay = -2; bay <= 2; ++bay)
                {
                    if (!back && bay == 0)
                        continue; // Central door and guild emblem.
                    const float x = 66 + bay * 5.3f, y = 1.3f + floor * 4.2f, z = back ? -96.13f : -75.87f;
                    const float lift = back ? -.015f : .015f;
                    panel(x, y, z, 2.2f, 2.7f, trim);
                    panel(x, y + .15f, z + lift, 1.8f, 2.4f,
                          floor == 0 ? Color{.57f, .42f, .26f, 1} : Color{.19f, .25f, .26f, 1});
                    panel(x, y + .15f, z + lift * 2, .12f, 2.4f, wood);
                    panel(x, y + 1.3f, z + lift * 2, 1.8f, .12f, wood);
                }

        panel(66, 0, -75.82f, 6, 3.2f, trim);
        panel(66, 0, -75.80f, 5.1f, 3.2f, wood);

        for (int i = 0; i < 8; ++i)
        {
            const float a = i * 3.14159265f / 8, b = (i + 1) * 3.14159265f / 8;
            Tri({66, 3.2f, -75.80f}, {66 + 2.55f * std::cos(a), 3.2f + 2.55f * std::sin(a), -75.80f},
                {66 + 2.55f * std::cos(b), 3.2f + 2.55f * std::sin(b), -75.80f}, wood, false);
            Quad({66 + 2.6f * std::cos(a), 3.2f + 2.6f * std::sin(a), -75.82f},
                 {66 + 3 * std::cos(a), 3.2f + 3 * std::sin(a), -75.82f},
                 {66 + 3 * std::cos(b), 3.2f + 3 * std::sin(b), -75.82f},
                 {66 + 2.6f * std::cos(b), 3.2f + 2.6f * std::sin(b), -75.82f}, trim, false);
        }

        panel(66, 0, -75.77f, .12f, 5.7f, iron);

        for (float y : {1.f, 2.7f})
            panel(66, y, -75.76f, 5, .16f, iron);

        // Prototype guild emblem, not a newly established lore symbol.
        panel(66, 7.4f, -75.82f, 3.5f, 4.1f, wood);
        Quad({66, 11, -75.77f}, {67.3f, 9.5f, -75.77f}, {66, 7.9f, -75.77f}, {64.7f, 9.5f, -75.77f}, ink, false);
        panel(66, 8.5f, -75.74f, .2f, 2, iron);
        panel(66, 9.2f, -75.73f, 1.5f, .2f, iron);

        for (float x : {58.f, 74.f})
        {
            panel(x, 7, -75.78f, 1.6f, 5.8f, cloth);
            panel(x, 7.6f, -75.75f, .15f, 4.7f, ink);
        }
    }

    // Porch posts leave a wide central opening and fade with the hall.
    for (float x : {56.f, 61.f, 71.f, 76.f})
    {
        if (!detailedHall)
            Box({x, 0, -73.4f}, .7f, .8f, 5.6f, trim);
        Block({x, 0, -73.4f}, .7f, .8f, 5.6f);
    }

    if (!detailedHall)
    {
        Box({66, 5.5f, -73.4f}, 21, .8f, .35f, wood);
        Quad({54, 6.7f, -76.2f}, {78, 6.7f, -76.2f}, {78, 5.7f, -71.8f}, {54, 5.7f, -71.8f}, roof, false);
    }
    RegisterFadeBuilding(hallBegin);

    // South-facing doors open onto the plaza, clear of the central hall's footprint.
    // Attached wings have independent fade bounds; the headquarters remains one facility.
    StreetBuilding({47, 0, -82}, 1, 2, -3.14159265f / 2, {3, .9f, .8f}, BuildingUse::GuildWing);
    StreetBuilding({85, 0, -82}, 1, 2, -3.14159265f / 2, {3, .9f, .8f}, BuildingUse::GuildWing);
    StreetBuilding({46, 0, -56}, -1, 0);
    StreetBuilding({86, 0, -56}, 1, 1);

    using Asset = RemainingModels::Asset;
    // Notice boards represent guild information points visually; no interaction yet.
    for (float x : {55.f, 77.f})
    {
        const size_t begin = m_faces.size();

        if (!PlaceRemainingBoard(Asset::guild_board,Asset::board_face_guild,{x,0,-59},{1,1,1},{0,1.05f,.1296f}))
        {
            for (float dx : {-1.3f, 1.3f})
                Box({x + dx, 0, -59}, .14f, .18f, 2.4f, wood);
            Box({x, 1.05f, -59}, 3, .24f, 1.4f, wood);

            for (float dx : {-.8f, 0.f, .8f})
                panel(x + dx, 1.3f, -58.85f, .55f, .9f, {.67f, .62f, .48f, 1});
        }
        Block({x, 0, -59}, 3, .3f, 2.45f);
        RegisterFadeBuilding(begin);
    }

    for (float x : {55.f, 77.f})
    {
        const size_t begin = m_faces.size();
        if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,{x,0,-67},{3,.5f,.75f},1.5707963f))
            Box({x, 0, -67}, .75f, 3, .5f, wood);
        Block({x, 0, -67}, .75f, 3, .5f);
        RegisterFadeBuilding(begin);
    }

    MarketLamp({59, 0, -51});
    MarketLamp({73, 0, -69});
    AddLandmark({{66, 12, -75.5f},
                 m_districtWorld && m_activeDistrict == 7 ? L"7구역 탐험가 길드 본점" : L"5구역 탐험가 길드 본점"});
    AddLandmark({{66, .1f, -62}, L"길드 진입 광장"});
    AddLandmark({{55, 2.7f, -59}, L"모집·공시 게시판"});
    AddLandmark({{77, 2.7f, -59}, L"현상수배 게시판"});
    AddLandmark({{39, .1f, -47}, L"시장 ↔ 길드 본점"});
    AddLandmark({{83, .1f, -43}, L"생활시설 연결 길"});
    AddLandmark({{66, .1f, -108}, L"길드 뒤편 순환로"});
}
