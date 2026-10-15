#include "stdafx.h"
#include "PrototypeWorld.h"

void PrototypeWorld::BuildTempleBlock()
{
    ActorScope actor(*this, "District 5 temple", true);
    m_buildingBlock = BuildingBlock::Temple;
    constexpr float Pi = 3.14159265f;
    const Color paving = {.51f, .52f, .48f, 1}, stone = {.66f, .65f, .58f, 1};
    const Color wood = {.28f, .23f, .19f, 1}, foliage = {.27f, .34f, .26f, 1};
    Box({0, -.3f, 0}, 60, 68, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(0, 14, 48, 28, .024f, paving);
    // Walkable roads, not only decorative paving: NPCs reach the portal and side buildings.
    RoadStrip({{-30, 0, 21}, {30, 0, 21}}, 8, .028f, paving);
    RoadStrip({{0, 0, 21}, {0, 0, 9}}, 4, .029f, paving);
    RoadStrip({{-22, 0, 21}, {-22, 0, -5.5f}}, 4, .029f, paving);
    RoadStrip({{22, 0, 21}, {22, 0, 14.5f}}, 4, .029f, paving);

    // Dedicated shared temple mesh: 24 m hall, 24 m twin spires, front faces +Z.
    StreetBuilding({0, 0, -8}, 1, 3, -Pi / 2, {3, 1, 1}, BuildingUse::Temple);
    AddLandmark({{0, 5, 5}, L"5구역 신전 · 안내"});

    // Staff lodging and the required ordinary guild branch remain outside the hall.
    StreetBuilding({-22, 0, -12}, 1, 2, -Pi / 2, {1, .85f, 1}, BuildingUse::Residence);
    StreetBuilding({22, 0, 8}, 1, 2, -Pi / 2, {1, 1, 1}, BuildingUse::GuildBranch);
    GuildBranchSign({22, 0, 8}, -Pi / 2);
    AddLandmark({{22, 4, 13}, L"탐험가 길드 · 신전 골목 지부"});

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
