#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::MarketLamp(V p)
{
    ActorScope actor(*this, "Lamp");
    if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Lantern,p,{.55f,3.27f,.55f}))
    {
        Box(p, .45f, .45f, .25f, {.35f, .37f, .36f, 1});
        Box({p.x, p.y + .25f, p.z}, .12f, .12f, 2.4f, {.17f, .19f, .18f, 1});
        Box({p.x, p.y + 2.65f, p.z}, .4f, .4f, .5f, {.76f, .54f, .28f, 1});
        Box({p.x, p.y + 3.15f, p.z}, .55f, .55f, .12f, {.22f, .25f, .23f, 1});
    }
    Block(p, .55f, .55f, 3.27f);
    m_marketLamps.push_back({p.x, p.y + 2.8f, p.z});
    m_lampActors.push_back(actor.id);
}

void PrototypeWorld::BuildWorkshopBlock()
{
    ActorScope actor(*this, "Workshop block", true);
    m_buildingBlock = BuildingBlock::Workshops;

    // Authored extension north of the first market. References guide enclosed
    // courtyards, staggered frontage and warm shop windows, at blockout detail.
    constexpr float Pi = 3.14159265f;
    const Color lane = {.39f, .40f, .38f, 1}, stone = {.46f, .48f, .47f, 1};
    const Color wood = {.30f, .23f, .17f, 1}, iron = {.16f, .18f, .19f, 1};

    if (m_districtWorld)
        Box({0, -.3f, -75}, 68, 68, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(0, -75, 12, 68, .022f, {.43f, .44f, .42f, 1});

    for (int side : {-1, 1})
    {
        PaveStudy(side * 8.f, -75, 4, 68, .024f, {.51f, .51f, .48f, 1});
        PaveStudy(side * 33.f, -75, 2, 68, .024f, lane);
    }

    PaveStudy(0, -47, 68, 8, .026f, {.46f, .46f, .42f, 1});
    PaveStudy(0, -93.5f, 68, 2.4f, .026f, lane);
    PaveStudy(0, -108, 68, 3, .026f, lane);

    // A small paving diamond makes the junction readable from the main avenue.
    Quad({0, .030f, -50}, {-3, .030f, -47}, {0, .030f, -44}, {3, .030f, -47}, {.57f, .54f, .46f, 1}, false);
    Quad({0, .031f, -49.2f}, {-2.2f, .031f, -47}, {0, .031f, -44.8f}, {2.2f, .031f, -47}, lane, false);

    // Inn: a U-shaped arrangement with its open courtyard facing the avenue.
    // Each wing has its own collision and fade range, so a whole block never vanishes.
    PaveStudy(-18.5f, -70, 19, 17, .028f, {.48f, .46f, .41f, 1});
    PaveStudy(-8, -70, 8, 12, .029f, {.47f, .45f, .40f, 1});
    StreetBuilding({-18, 0, -57}, 1, 0, Pi / 2, {1, 1.13f, 1.8f}, BuildingUse::Inn);
    SetBuildingServicePlaza({-18.5f, 0, -70}, 19, 17);
    StreetBuilding({-18, 0, -83}, 1, 0, -Pi / 2, {1, 1.13f, 1.8f}, BuildingUse::Inn);
    SetBuildingServicePlaza({-18.5f, 0, -70}, 19, 17);
    StreetBuilding({-28, 0, -70}, -1, 1, 0, {1, 1.2f, 1.6f}, BuildingUse::Inn);
    SetBuildingServicePlaza({-18.5f, 0, -70}, 19, 17);

    // Public well, a few benches and a muted red awning identify the inn court.
    using Environment = RafdoniaModels::Environment;
    if (!PlaceRafdoniaProp(Environment::Well,{-20,0,-70},{2.2f,2.8f,2.2f}))
    {
        Cylinder({-20, 0, -70}, 1.1f, .8f, stone, 12);
        Cylinder({-20, .81f, -70}, .87f, .025f, {.13f, .23f, .25f, 1}, 12);
    }
    Block({-20, 0, -70}, 2.2f, 2.2f, .84f);

    for (float z : {-65.f, -75.f})
    {
        if (!PlaceRafdoniaProp(Environment::Bench,{-23,0,z},{2.4f,.5f,.8f},Pi/2))
            Box({-23, 0, z}, .8f, 2.4f, .5f, wood);
        Block({-23, 0, z}, .8f, 2.4f, .5f);
    }

    MarketLamp({-10, 0, -68});

    // Commercial lane: varied setbacks, orientations and roof heights without
    // adding per-board detail. Two cross-passages connect to the outer service lane.
    const auto alley = [&](V a, V b, float width) {
        const float length = std::hypot(b.x - a.x, b.z - a.z);
        const float nx = -(b.z - a.z) * width / (2 * length), nz = (b.x - a.x) * width / (2 * length);
        const size_t begin = m_faces.size();
        Quad({a.x + nx, .027f, a.z + nz}, {b.x + nx, .027f, b.z + nz}, {b.x - nx, .027f, b.z - nz},
             {a.x - nx, .027f, a.z - nz}, lane, false);
        for (size_t f = begin; f < m_faces.size(); ++f)
            m_faces[f].walkablePaving = true;
    };
    alley({20, 0, -47}, {20.5f, 0, -70}, 3.8f);
    alley({20.5f, 0, -70}, {20, 0, -93.5f}, 3.8f);
    alley({8, 0, -64.5f}, {33, 0, -64.5f}, 3);
    alley({8, 0, -78.5f}, {20, 0, -78.5f}, 2.8f);
    alley({20, 0, -78.5f}, {33, 0, -79.5f}, 2.8f);
    StreetBuilding({13.5f, 0, -57}, 1, 1, -.035f, {1, 1.03f, 1}, BuildingUse::Workshop);
    StreetBuilding({13, 0, -72}, 1, 0, .025f, {1, 1, 1}, BuildingUse::Workshop);
    StreetBuilding({14, 0, -85}, 1, 1, -.025f, {1, 1.12f, 1}, BuildingUse::Workshop);
    StreetBuilding({26.5f, 0, -58}, 1, 2, .025f, {.95f, .93f, 1}, BuildingUse::Workshop);
    StreetBuilding({27, 0, -72.5f}, 1, 1, -.03f, {1, 1, 1}, BuildingUse::Workshop);
    StreetBuilding({26, 0, -87}, 1, 2, .04f, {1.1f, .96f, 1}, BuildingUse::Workshop);

    // Four shops enclose the far end while leaving a return route on both sides.
    StreetBuilding({-14, 0, -100}, -1, 1, .035f, {1, 1, 1}, BuildingUse::Shop);
    StreetBuilding({-26, 0, -100}, -1, 0, -.02f, {1, 1, 1}, BuildingUse::Shop);
    StreetBuilding({14, 0, -101}, 1, 0, .03f, {1, 1, 1}, BuildingUse::Shop);
    StreetBuilding({26, 0, -101}, 1, 1, -.03f, {1, 1, 1}, BuildingUse::Shop);

    for (int side : {-1, 1})
        PaveStudy(side * 20.f, -100, 3.8f, 18, .027f, lane);

    // Smithy's working porch: a simple canopy, posts, bench and anvil.
    using Asset = RemainingModels::Asset;
    const size_t forgeBegin = m_faces.size();
    const bool detailed = PlaceRemaining(Asset::workshop_lean_to,{18.35f,0,-72});
    if (!detailed)
        Quad({17.2f, 3.1f, -74.5f}, {17.2f, 3.1f, -69.5f}, {19.5f, 2.6f, -69.5f}, {19.5f, 2.6f, -74.5f},
         {.37f, .28f, .22f, 1}, false);

    for (float z : {-74.2f, -69.8f})
    {
        if (!detailed) Box({19.4f, 0, z}, .12f, .12f, 2.6f, wood);
        Block({19.4f, 0, z}, .14f, .14f, 2.6f);
    }

    if (!PlaceRafdoniaProp(Environment::Worktable,{18.3f,0,-72},{2.8f,.86f,1.6f},Pi/2))
        Box({18.3f, 0, -72}, 1.6f, 2.8f, .86f, wood);
    Block({18.3f, 0, -72}, 1.6f, 2.8f, .86f);
    if (!PlaceRafdoniaProp(Environment::Anvil,{18.3f,.86f,-72},{1.25f,.36f,.6f}))
    {
        Box({18.3f, .86f, -72}, .8f, .6f, .22f, iron);
        Box({18.3f, 1.08f, -72}, 1.25f, .45f, .14f, iron);
    }
    if (!PlaceRemaining(Asset::workshop_forge,{18.3f,0,-75.4f}))
    {
        Box({18.3f, 0, -75.4f}, 1.5f, 1.6f, 1.1f, stone);
        Box({18.3f, 1.11f, -75.4f}, 1, .9f, .025f, {.76f, .37f, .14f, 1});
    }
    Block({18.3f, 0, -75.4f}, 1.5f, 1.6f, 1.15f);
    RegisterFadeBuilding(forgeBegin);
    MarketLamp({8, 0, -62.8f});
    MarketLamp({8, 0, -91});

    // Goods stay at the edge of the loading area, clear of the junction centre.
    const size_t cargoBegin = m_faces.size();
    Box({28, 0, -50}, 3, 1.6f, .35f, wood);
    Box({28, .35f, -50}, 2.5f, 1.2f, .8f, Tint(wood, 1.25f));
    Block({28, 0, -50}, 3, 1.6f, 1.15f);

    for (int i = 0; i < 3; ++i)
    {
        if (!PlaceRafdoniaProp(i==1 ? Environment::Barrel : Environment::Crate,{31.2f,0,-68+i*1.1f},{1.1f,.9f,.9f}))
            Box({31.2f, 0, -68 + i * 1.1f}, 1.1f, .9f, .9f, Tint(wood, .9f + i * .08f));
        Block({31.2f, 0, -68 + i * 1.1f}, 1.1f, .9f, .9f);
    }

    RegisterFadeBuilding(cargoBegin);

    AddLandmark({{-18, 15, -57}, L"여관 · 남쪽 동"});
    AddLandmark({{-16, .1f, -70}, L"여관 안뜰 · 공동 우물"});
    AddLandmark({{20.5f, .1f, -72}, L"대장간 작업 골목"});
    AddLandmark({{28, .1f, -48}, L"목재 하역장"});
    AddLandmark({{0, .1f, -93.5f}, L"상점 뒤편 순환로"});
    AddLandmark({{0, .1f, -108}, L"북쪽 · 검토 경계"});
}
