#include "stdafx.h"
#include "PrototypeWorld.h"

void PrototypeWorld::BuildMageTowerBlock()
{
    ActorScope actor(*this, "District 7 mage tower", true);
    m_buildingBlock = BuildingBlock::MageTower;
    constexpr float Pi = 3.14159265f;
    const Color paving = {.43f, .45f, .44f, 1}, stone = {.39f, .41f, .41f, 1};
    const Color trim = {.58f, .58f, .53f, 1}, wood = {.27f, .23f, .20f, 1};
    Box({0, -.3f, 0}, 76, 84, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(0, 16, 62, 34, .024f, paving);
    RoadStrip({{-38, 0, 24}, {38, 0, 24}}, 10, .028f, paving);
    RoadStrip({{0, 0, 24}, {0, 0, 5}}, 6, .03f, paving);
    RoadStrip({{-22, 0, -28}, {22, 0, -28}}, 4, .03f, paving);
    for (float x : {-22.f, 22.f})
        RoadStrip({{x, 0, 24}, {x, 0, -28}}, 4, .03f, paving);

    StreetBuilding({0, 0, -10}, 1, 4, -Pi / 2, {3, 1, 1}, BuildingUse::MageTower);
    AddLandmark({{0, 6, 4}, L"7구역 마탑 · 안내"});
    for (float x : {-17.f, 17.f})
    {
        ActorScope prop(*this, "Mage tower forecourt pillar");
        const size_t begin = m_faces.size();
        if (!PlaceRemaining(RemainingModels::Asset::mage_forecourt_pillar,{x,0,11}))
        {
            Box({x, 0, 11}, 1.8f, 1.8f, .35f, trim);
            Box({x, .35f, 11}, 1, 1, 2.4f, stone);
            Box({x, 2.75f, 11}, 1.4f, 1.4f, .25f, trim);
        }
        Block({x, 0, 11}, 1.8f, 1.8f, 3);
        RegisterFadeBuilding(begin);
    }
    for (float x : {-13.f, 13.f})
    {
        ActorScope prop(*this, "Mage tower forecourt bench");
        const size_t begin = m_faces.size();
        if (!PlaceRemaining(RemainingModels::Asset::mage_forecourt_bench,{x,0,16}))
        {
            Box({x, .5f, 16}, 4, .8f, .18f, wood);
            for (float dx : {-1.5f, 1.5f})
                Box({x + dx, 0, 16}, .25f, .65f, .5f, stone);
        }
        Block({x, 0, 16}, 4, .8f, .7f);
        RegisterFadeBuilding(begin);
    }
    for (float x : {-18.f, 18.f})
        MarketLamp({x, 0, 32});
    AddLandmark({{0, .1f, 24}, L"19 마탑 앞 광장 · G 시설 순회"});
    // The required guild branch is selected from this parcel's outer streets.
}
