#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

// Static, metre-scale blockout props. Generate once when the scene is built;

// each team is one culling/fade group, independent of the building GPU catalog.
void PrototypeWorld::StationAttendant(V p, float angle, bool seated, RafdoniaModels::LegacyNpc visualOccupation)
{
    // Human-only service/guard geometry, excluded from random ancestry assignment.
    ActorScope actor(*this, seated ? "Carriage driver" : "Attendant", false);
    const float c = std::cos(angle), s = std::sin(angle);
    const auto at = [&](float x, float y, float z) -> V { return {p.x + x * c - z * s, p.y + y, p.z + x * s + z * c}; };
    const auto job = seated ? RafdoniaModels::LegacyNpc::Coachman : visualOccupation;
    const auto look = m_activeDistrict == 1 && job == RafdoniaModels::LegacyNpc::Guard
        ? DistrictNpcLook::Guard : DistrictNpcLook::Standard;
    const auto visual = m_buildingLibrary.RafdoniaNpc(0,false,static_cast<int>(job),0,0,look);
    if (visual.mesh)
    {
        const auto place = [&](V v) {
            if (seated)
            {
                v.z += (std::clamp)((.72f-v.y)*1.1f,0.f,.45f);
                v.y -= (std::clamp)(v.y*.4f,0.f,.28f);
            }
            return at(v.x,v.y,v.z);
        };
        for (const auto &face : visual.mesh->faces)
            Tri(place(face.vertices[0]),place(face.vertices[1]),place(face.vertices[2]),face.color,false);
        return;
    }
    const auto box = [&](V q, float w, float d, float h, Color color) {
        Box(at(q.x, q.y, q.z), w, d, h, color, angle);
    };
    const Color coat = {.28f, .33f, .29f, 1}, skin = {.66f, .48f, .34f, 1}, leather = {.22f, .17f, .13f, 1};

    for (int side : {-1, 1})
    {
        box({side * .14f, 0, .08f}, .22f, .38f, .16f, leather);
        box({side * .14f, .16f, 0}, .19f, .22f, seated ? .37f : .63f, leather);

        if (seated)
            box({side * .14f, .43f, -.16f}, .22f, .52f, .18f, coat);
        box({side * .34f, seated ? .7f : .98f, .1f}, .16f, .25f, .42f, coat);
        box({side * .34f, seated ? .65f : .9f, .18f}, .14f, .17f, .16f, skin);
    }

    const float torso = seated ? .53f : .77f;
    box({0, torso, -.08f}, .51f, .34f, .56f, coat);
    box({0, torso + .57f, -.03f}, .32f, .32f, .34f, skin);
    box({0, torso + .88f, -.04f}, .41f, .39f, .1f, leather);
    box({0, torso + .76f, .137f}, .21f, .015f, .035f, leather);

    if (!seated)
        box({.37f, .96f, .3f}, .18f, .035f, .22f, {.79f, .72f, .54f, 1});
}

void PrototypeWorld::StationCarriage(V p, bool noble, float angle)
{
    ActorScope actor(*this, "Carriage", false);
    constexpr float Pi = 3.14159265f;
    const size_t begin = m_faces.size();
    const float c = std::cos(angle), s = std::sin(angle), half = noble ? 1.35f : 1.1f;
    const auto at = [&](float x, float y, float z) -> V { return {p.x + x * c - z * s, p.y + y, p.z + x * s + z * c}; };
    const auto box = [&](V q, float w, float d, float h, Color color) {
        Box(at(q.x, q.y, q.z), w, d, h, color, angle);
    };
    const auto quad = [&](V a, V b, V d, V e, Color color) {
        Quad(at(a.x, a.y, a.z), at(b.x, b.y, b.z), at(d.x, d.y, d.z), at(e.x, e.y, e.z), color);
    };
    const Color wood = {.39f, .27f, .17f, 1}, iron = {.17f, .18f, .17f, 1}, trim = {.63f, .49f, .26f, 1};
    const Color body = noble ? Color{.23f, .16f, .19f, 1} : wood;

    using Asset = RemainingModels::Asset;
    const auto carriage = noble ? Asset::carriage_noble : Asset::carriage_ordinary;
    const bool detailed = m_buildingLibrary.RemainingVisual(carriage) &&
        m_buildingLibrary.RemainingVisual(Asset::carriage_horse) &&
        m_buildingLibrary.RemainingVisual(Asset::carriage_harness);
    if (detailed)
        PlaceRemainingInstance(carriage,p,{1,1,1},angle);

    if (!detailed)
    {
        // Four open-spoked wheels with low-sided iron rims, rotating about the axle (X).
        for (int side : {-1, 1})
            for (float z : {-1.6f, 1.6f})
            {
                const float x = side * (half + .18f);
                const auto ring = [&](float dx, float radius, float a) -> V {
                    return {x + dx, .76f + radius * std::cos(a), z + radius * std::sin(a)};
                };

                for (int i = 0; i < 12; ++i)
                {
                    const float a = 2 * Pi * i / 12, b = 2 * Pi * (i + 1) / 12;

                    for (float dx : {-.09f, .09f})
                        quad(ring(dx, .72f, a), ring(dx, .72f, b), ring(dx, .54f, b), ring(dx, .54f, a), iron);
                    quad(ring(-.09f, .72f, a), ring(.09f, .72f, a), ring(.09f, .72f, b), ring(-.09f, .72f, b), iron);
                    quad(ring(.09f, .54f, a), ring(-.09f, .54f, a), ring(-.09f, .54f, b), ring(.09f, .54f, b), wood);
                }

                for (int i = 0; i < 4; ++i)
                {
                    const float a = Pi * i / 4, dy = .53f * std::cos(a), dz = .53f * std::sin(a);
                    const float ey = -.04f * std::sin(a), ez = .04f * std::cos(a);

                    for (float dx : {-.095f, .095f})
                        quad({x + dx, .76f - dy + ey, z - dz + ez}, {x + dx, .76f + dy + ey, z + dz + ez},
                             {x + dx, .76f + dy - ey, z + dz - ez}, {x + dx, .76f - dy - ey, z - dz - ez}, wood);
                }

                box({x, .64f, z}, .30f, .24f, .24f, trim);
            }

        for (float z : {-1.6f, 1.6f})
            box({0, .68f, z}, 2 * half + .5f, .18f, .18f, iron);
        box({0, .85f, -.15f}, half * 2, 4.7f, .24f, wood);
        box({0, 1.09f, -2.4f}, half * 2, .15f, .8f, body);

        for (int side : {-1, 1})
        {
            box({side * half, 1.09f, -.55f}, .12f, 3.6f, .85f, body);

            // The side door and footboard give a readable boarding point.
            box({side * (half + .2f), .42f, -.2f}, .5f, 1.05f, .12f, wood);

            if (noble)
            {
                box({side * half, 1.94f, -.55f}, .12f, 3.6f, .85f, body);

                for (float z : {-1.65f, .55f})
                    quad({side * (half + .067f), 2, z - .36f}, {side * (half + .067f), 2.63f, z - .36f},
                         {side * (half + .067f), 2.63f, z + .36f}, {side * (half + .067f), 2, z + .36f},
                         {.13f, .18f, .19f, 1});
                box({side * (half + .08f), 1.12f, -.55f}, .04f, 3.6f, .09f, trim);
                quad({side * (half + .08f), 1.5f, -.55f}, {side * (half + .08f), 1.85f, -.25f},
                     {side * (half + .08f), 2.2f, -.55f}, {side * (half + .08f), 1.85f, -.85f}, trim);
            }
            else
            {
                box({side * .72f, 1.1f, -.55f}, .48f, 3.1f, .40f, wood);

                for (float z : {-2.3f, 1.2f})
                    box({side * half, 1.94f, z}, .09f, .09f, .81f, wood);
            }

            // Two thin shafts; the horse stands between them.
            box({side * .62f, 1.1f, 3.5f}, .09f, 4.3f, .09f, wood);
        }

        if (noble)
        {
            box({0, 1.1f, 1.25f}, half * 2, .12f, 1.68f, body);
            box({0, 1.89f, -2.4f}, half * 2, .15f, .9f, body);
            box({0, 2.79f, -.55f}, half * 2 + .2f, 3.95f, .20f, iron);
            box({0, 2.99f, -.55f}, half * 2 - .3f, 3.45f, .17f, body);
        }
        else
        {
            const Color canvas = {.51f, .46f, .35f, 1};
            quad({-half - .12f, 2.7f, -2.5f}, {-half - .12f, 2.7f, 1.35f}, {0, 3.05f, 1.35f}, {0, 3.05f, -2.5f}, canvas);
            quad({0, 3.05f, -2.5f}, {0, 3.05f, 1.35f}, {half + .12f, 2.7f, 1.35f}, {half + .12f, 2.7f, -2.5f}, canvas);
        }

        box({0, 1.1f, 1.82f}, 1.7f, .62f, .38f, wood);
        box({0, 1.48f, 1.57f}, 1.7f, .1f, .48f, wood);
    }
    // The seated pose puts the hips about .44 m above its origin.
    StationAttendant(detailed ? at(0,1.08f,1.86f) : at(0,.94f,2.05f),angle,true);
    Block(at(0, 0, -.1f), 2 * half + .65f, 5.2f, 3.2f, angle);
    Block(at(0, 0, 3.1f), 1.45f, 1.5f, 1.3f, angle);

    // One ordinary horse, or a paired team for the noble carriage.
    const int horses = noble ? 2 : 1;

    for (int i = 0; i < horses; ++i)
    {
        const float x = noble ? (i == 0 ? -.7f : .7f) : 0;
        if (detailed)
        {
            PlaceRemainingInstance(Asset::carriage_horse,at(x,0,5.35f),{1,1,1},angle);
            PlaceRemainingInstance(Asset::carriage_harness,at(x,0,5.35f),{1,1,1},angle);
        }
        else
        {
            const Color coat = noble ? Color{.36f, .34f, .31f, 1} : Color{.38f, .25f, .17f, 1};
            box({x, 1.02f, 5.1f}, .64f, 1.75f, .64f, coat);

            for (float side : {-.23f, .23f})
                for (float z : {4.45f, 5.73f})
                {
                    box({x + side, .13f, z}, .15f, .20f, .98f, coat);
                    box({x + side, .04f, z + .035f}, .19f, .28f, .15f, iron);
                }

            // Slanted neck silhouette, square muzzle and two ears.
            for (float side : {-.22f, .22f})
                quad({x + side, 1.1f, 5.52f}, {x + side, 1.52f, 5.15f}, {x + side, 2.12f, 5.75f}, {x + side, 1.88f, 6.05f},
                     coat);
            quad({x - .22f, 2.12f, 5.75f}, {x + .22f, 2.12f, 5.75f}, {x + .22f, 1.88f, 6.05f}, {x - .22f, 1.88f, 6.05f},
                 coat);
            box({x, 1.85f, 6.05f}, .4f, .78f, .36f, coat);

            for (float side : {-.13f, .13f})
                box({x + side, 2.2f, 5.82f}, .10f, .16f, .24f, coat);
            box({x, 1.82f, 6.3f}, .42f, .08f, .32f, iron);
            box({x, 1.01f, 5.4f}, .67f, .12f, .67f, iron);
            box({x, .6f, 4.19f}, .18f, .17f, .75f, iron);
        }
        Block(at(x, 0, 5.35f), .8f, 2.45f, 2.45f, angle);
    }

    RegisterFadeBuilding(begin);
}

void PrototypeWorld::BuildStationBlock()
{
    ActorScope actor(*this, "Station block", true);
    constexpr float Pi = 3.14159265f;
    m_buildingBlock = BuildingBlock::Station;

    // Seventh block: X [146,214], Z [-42,42]. Do not extend the northern void's ground.
    const Color road = {.41f, .42f, .39f, 1}, paving = {.47f, .46f, .41f, 1};
    const Color wood = {.32f, .25f, .18f, 1}, iron = {.21f, .22f, .20f, 1};
    Box({180, -.3f, 0}, 68, 84, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(179, 0, 70, 12, .023f, road);

    for (float z : {-39.f, 39.f})
        PaveStudy(179, z, 70, 4, .026f, road);

    for (float x : {148.f, 212.f})
        PaveStudy(x, 0, 3, 78, .025f, paving);

    // Broad carriage yard uses large stone bands instead of thousands of tiny tiles.
    for (float z : {-15.5f, 15.5f})
    {
        Quad({150, .024f, z - 8.5f}, {150, .024f, z + 8.5f}, {210, .024f, z + 8.5f}, {210, .024f, z - 8.5f}, paving,
             false);
        PaveStudy(180, z < 0 ? -23.f : 23.f, 60, 2, .027f, road);
    }

    for (float z : {-31.f, 31.f})
        for (int i = 0; i < 4; ++i)
        {
            const float x = 156 + 16.f * i;
            const BuildingUse use = (m_lodgingStudy || m_districtWorld) && i == 1 && z > 0 ? BuildingUse::GuildBranch
                                    : i == 0                                               ? BuildingUse::Inn
                                                                                           : BuildingUse::Shop;
            StreetBuilding({x, 0, z}, 1, i % 3, z < 0 ? -Pi / 2 : Pi / 2, {1, .94f + .03f * i, 1}, use);
            if (use == BuildingUse::Shop)
                m_buildingInstances.back().placement.shop = ShopKind::Supplies;

            if (use == BuildingUse::GuildBranch)
                GuildBranchSign({x, 0, z}, Pi / 2);
        }

    AddLandmark({{156, 4, -25}, L"마차길 여관"});
    AddLandmark({{172, 4, 25}, (m_lodgingStudy || m_districtWorld) ? L"승강장 블록 · 일반 지부" : L"여행 잡화점"});
    AddLandmark({{188, 4, 25}, L"마부의 주점"});

    for (float x : {158.f, 177.f, 196.f})
    {
        StationCarriage({x, 0, -17}, false, 0);

        for (float edge : {-2.2f, 2.2f})
            Box({x + edge, .029f, -16}, .10f, 10, .01f, {.60f, .54f, .41f, 1});
        AddLandmark({{x, 3.6f, -17}, L"일반 마차 · 대기"});
    }

    StationCarriage({201, 0, 17}, true, Pi);

    for (float edge : {-2.5f, 2.5f})
        Box({201 + edge, .029f, 16}, .10f, 10, .01f, {.52f, .40f, .25f, 1});
    AddLandmark({{201, 3.8f, 17}, L"귀족칸 · 평민 이용 불가"});

    // Sheltered pedestrian waiting area. Only posts/furniture collide, never the roof footprint.
    using Asset = RemainingModels::Asset;
    const size_t shelter = m_faces.size();
    const bool detailed = PlaceRemaining(Asset::station_shelter,{168,0,16});

    for (float x : {161.f, 175.f})
        for (float z : {13.f, 19.f})
        {
            if (!detailed) Box({x, 0, z}, .2f, .2f, 3.1f, wood);
            Block({x, 0, z}, .24f, .24f, 3.1f);
        }

    if (!detailed)
    {
        Quad({160, 3.1f, 12}, {160, 3.1f, 20}, {168, 3.8f, 20}, {168, 3.8f, 12}, wood);
        Quad({168, 3.8f, 12}, {168, 3.8f, 20}, {176, 3.1f, 20}, {176, 3.1f, 12}, wood);

    }
    for (float x : {164.f, 172.f})
    {
        if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,{x,0,18.5f},{3.5f,.95f,.8f},3.14159265f))
        {
            Box({x, 0, 18.5f}, 3.5f, .6f, .5f, wood);
            Box({x, .5f, 18.75f}, 3.5f, .12f, .45f, wood);
        }
        Block({x, 0, 18.5f}, 3.5f, .8f, .95f);
    }

    RegisterFadeBuilding(shelter);
    const size_t board = m_faces.size();

    if (!PlaceRemainingBoard(Asset::station_board,Asset::board_face_fares,{182.5f,0,15},{1,1,1},{0,1.2f,.0972f}))
    {
        for (float x : {181.f, 184.f})
            Box({x, 0, 15}, .18f, .18f, 2.9f, wood);
        Box({182.5f, 1.2f, 15}, 3.4f, .18f, 1.8f, wood);

        for (int i = 0; i < 3; ++i)
            Box({182.5f, 1.55f + i * .45f, 14.895f}, 2.8f, .025f, .12f, {.67f, .61f, .47f, 1});
    }
    Block({182.5f, 0, 15}, 3.6f, .4f, 3);
    RegisterFadeBuilding(board);
    const size_t npc = m_faces.size();
    StationAttendant({178, 0, 9}, Pi, false, RafdoniaModels::LegacyNpc::TicketClerk);
    Block({178, 0, 9}, .85f, .8f, 1.8f);
    RegisterFadeBuilding(npc);

    // Modest luggage stacks and lamps stay clear of the central 12 m departure lane.
    const size_t luggage = m_faces.size();

    for (int i = 0; i < 3; ++i)
    {
        const V base{154.f + i * 1.2f,0,18};
        const bool placed = i == 2 ? PlaceRemaining(Asset::station_luggage_bag,base) :
            PlaceRafdoniaProp(RafdoniaModels::Environment::Crate,base,{1,.7f,.8f});
        if (!placed)
        {
            Box(base, 1, .8f, .7f, wood);
            Box({base.x, .3f, 18}, 1.04f, .84f, .09f, iron);
        }
        Block({154.f + i * 1.2f, 0, 18}, 1.05f, .85f, .8f);
    }

    RegisterFadeBuilding(luggage);
    MarketLamp({151, 0, 8});
    MarketLamp({209, 0, -8});
    AddLandmark(
        {{168, 4.3f, 16}, L"공용 승강장"});
    AddLandmark({{178, 2.3f, 9}, L"매표원 · 목적지 안내"});
    AddLandmark({{182.5f, 3.4f, 15}, L"요금·목적지 안내판"});
    AddLandmark({{177, .1f, 3.8f}, L"승강장 앞"});
    AddLandmark({{210, .1f, 0}, L"마차 출발 대로"});
    AddLandmark({{148, .1f, 0}, (m_lodgingStudy || m_districtWorld) ? L"17 숙박·주거 연결로" : L"지부 골목 연결로"});
}
