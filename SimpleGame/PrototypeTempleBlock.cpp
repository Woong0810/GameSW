#include "stdafx.h"
#include "PrototypeWorld.h"

void PrototypeWorld::BuildTempleBlock()
{
    ActorScope actor(*this, "District 5 temple", true);
    m_buildingBlock = BuildingBlock::Temple;
    constexpr float Pi = 3.14159265f;
    const Color paving = {.51f, .52f, .48f, 1}, stone = {.66f, .65f, .58f, 1};
    const Color wood = {.28f, .23f, .19f, 1}, foliage = {.27f, .34f, .26f, 1};
    Box({0, -.3f, 0}, 80, 68, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(0, 14, 48, 28, .024f, paving);
    // Keep the temple approach open. Staff lodging is represented within the hall,
    // not by a separate house; the ordinary guild branch is relocated by infill.
    RoadStrip({{-40, 0, 21}, {40, 0, 21}}, 8, .028f, paving);
    RoadStrip({{0, 0, 21}, {0, 0, 9}}, 4, .029f, paving);

    // White basilica facade, lower aisles and raised central nave; see TEMPLE_REFERENCE.md.
    StreetBuilding({0, 0, -8}, 1, 3, -Pi / 2, {3, 1, 1}, BuildingUse::Temple);
    AddLandmark({{0, 5, 5}, L"5구역 신전 · 안내"});

    // Hand-authored furniture leaves the axial approach and cross street clear.
    for (float x : {-10.f, 10.f})
    {
        const size_t begin = m_faces.size();
        Box({x, .5f, 15}, 4, .8f, .18f, wood);
        for (float dx : {-1.5f, 1.5f})
            Box({x + dx, 0, 15}, .25f, .65f, .5f, stone);
        Block({x, 0, 15}, 4, .8f, .7f);
        RegisterFadeBuilding(begin);
    }
    for (float x : {-17.f, 17.f})
    {
        const size_t begin = m_faces.size();
        Box({x, 0, -5}, 2.6f, 5, .6f, stone);
        Box({x, .6f, -5}, 2.2f, 4.6f, .7f, foliage);
        Block({x, 0, -5}, 2.6f, 5, 1.3f);
        RegisterFadeBuilding(begin);
    }
    for (float x : {-15.f, 15.f})
        MarketLamp({x, 0, 26});
    AddLandmark({{0, .1f, 21}, L"16 신전 앞마당 · G 시설 순회"});
}
