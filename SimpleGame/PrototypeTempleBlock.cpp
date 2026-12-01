#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::BuildTempleBlock()
{
    ActorScope actor(*this, "District temple", true);
    m_buildingBlock = BuildingBlock::Temple;
    constexpr float Pi = 3.14159265f;
    const Color paving = {.51f, .52f, .48f, 1}, stone = {.66f, .65f, .58f, 1};
    const Color wood = {.28f, .23f, .19f, 1}, foliage = {.27f, .34f, .26f, 1};
    const Color grass = {.34f, .41f, .29f, 1}, hedge = {.24f, .34f, .25f, 1};
    const Color trim = {.80f, .78f, .68f, 1}, bronze = {.59f, .48f, .29f, 1};
    const Color water = {.35f, .51f, .51f, 1}, soil = {.31f, .29f, .23f, 1};
    Box({0, -.3f, 0}, 80, 68, .3f, {.30f, .32f, .31f, 1});
    PaveStudy(0, 14, 48, 28, .024f, paving);
    // Keep the temple approach open. Staff lodging is represented within the hall,
    // not by a separate house; the ordinary guild branch is relocated by infill.
    RoadStrip({{-40, 0, 21}, {40, 0, 21}}, 8, .028f, paving);
    RoadStrip({{0, 0, 21}, {0, 0, 9}}, 4, .029f, paving);
    // The garden loop belongs to the pedestrian graph, not just painted paving.
    RoadStrip({{-21, 0, 13}, {21, 0, 13}}, 3, .03f, paving);
    RoadStrip({{-21, 0, -28}, {21, 0, -28}}, 3, .03f, paving);
    for (float x : {-21.f, 21.f})
        RoadStrip({{x, 0, 21}, {x, 0, -28}}, 3, .03f, paving);

    // White basilica facade, lower aisles and raised central nave; see TEMPLE_REFERENCE.md.
    StreetBuilding({0, 0, -8}, 1, 3, -Pi / 2, {3, 1, 1}, BuildingUse::Temple);
    SetBuildingServicePlaza({0, 0, 14}, 48, 28);
    AddLandmark({{0, 5, 5}, m_activeDistrict == 7 ? L"7구역 신전 · 안내" : L"5구역 신전 · 안내"});

    using Environment = RafdoniaModels::Environment;
    using Asset = RemainingModels::Asset;
    const auto bench = [&](V p) {
        ActorScope prop(*this, "Temple garden bench");
        const size_t begin = m_faces.size();
        if (!PlaceRafdoniaProp(Environment::Bench,p,{4,1.18f,.9f},Pi))
        {
            Box({p.x, .5f, p.z}, 4, .8f, .18f, wood);
            Box({p.x, .68f, p.z - .35f}, 4, .12f, .5f, wood);
            for (float dx : {-1.5f, 1.5f})
                Box({p.x + dx, 0, p.z}, .25f, .65f, .5f, stone);
        }
        Block({p.x, 0, p.z}, 4, .9f, 1.18f);
        RegisterFadeBuilding(begin);
    };
    const auto flowerbed = [&](V p, float width, float depth) {
        ActorScope prop(*this, "Temple flower bed");
        const size_t begin = m_faces.size();
        const bool detailed = PlaceRemaining(width < 10 ? Asset::temple_flowerbed_short : Asset::temple_flowerbed_long,p);
        if (!detailed)
        {
            Box(p, width, depth, .35f, stone);
            Box({p.x, .35f, p.z}, width - .3f, depth - .3f, .08f, soil);
            Box({p.x, .43f, p.z}, width - .6f, depth - .6f, .12f, foliage);
        }
        // Eight broad clusters per bed rather than individual stems/petals.
        for (int i = 0; i < 8; ++i)
        {
            const float x = p.x + ((i % 4) - 1.5f) * (width - 1) / 4;
            const float z = p.z + (i < 4 ? -.25f : .25f) * (depth - 1);
            constexpr Environment plants[] = {Environment::Shrub01,Environment::Shrub02,
                                               Environment::GrassClump01,Environment::GrassClump02};
            if (!PlaceRafdoniaProp(plants[i%4],{x,detailed ? .35f : .55f,z},{.85f,.32f,.65f}))
                Box({x, .71f, z}, .45f, .45f, .16f,
                    i % 3 == 0 ? Color{.72f, .62f, .35f, 1} : Color{.85f, .82f, .70f, 1});
        }
        Block(p, width, depth, .9f);
        RegisterFadeBuilding(begin);
    };
    const auto wall = [&](V p, float width, float depth) {
        ActorScope prop(*this, "Temple garden low wall");
        const size_t begin = m_faces.size();
        if (!PlaceRafdoniaProp(Environment::Wall4m,p,{width+.12f,.77f,depth+.12f}))
        {
            Box(p, width, depth, .65f, stone);
            Box({p.x, .65f, p.z}, width + .12f, depth + .12f, .12f, trim);
        }
        Block(p, width + .12f, depth + .12f, .77f);
        RegisterFadeBuilding(begin);
    };

    // Lawn and low edging occupy the cleared side areas, never the front through-road.
    for (float side : {-1.f, 1.f})
    {
        const float x = side * 30;
        PaveStudy(x, -10, 12, 38, .025f, grass, false);
        PaveStudy(side * 25, 29, 22, 4, .025f, grass, false);
        PaveStudy(x, -8, 9, 9, .04f, paving);
        RoadStrip({{side * 21, 0, -8}, {side * 26, 0, -8}}, 2.5f, .035f, paving);
        flowerbed({x, 0, -18}, 9, 3);
        flowerbed({side * 24, 0, 29}, 18, 2.6f);
        bench({side * 10, 0, 15.5f});
        bench({side * 27, 0, -13});
        bench({side * 27, 0, -3});

        // Two restrained stone basins; water is a static surface, not a new effect system.
        {
            ActorScope prop(*this, "Temple garden basin");
            const size_t begin = m_faces.size();
            if (!PlaceRafdoniaProp(Environment::Basin,{x,.04f,-8},{5.4f,1.86f,5.4f}))
            {
                Cylinder({x, .04f, -8}, 2.7f, .22f, stone, 16);
                Cylinder({x, .26f, -8}, 2.45f, .55f, trim, 16);
                Cylinder({x, .82f, -8}, 2.12f, .04f, water, 16);
                Cylinder({x, .86f, -8}, .33f, .75f, stone, 8);
                Cylinder({x, 1.61f, -8}, 1, .25f, trim, 12, .8f);
                Cylinder({x, 1.87f, -8}, .67f, .03f, water, 12);
            }
            Block({x, 0, -8}, 5.4f, 5.4f, 1.9f);
            RegisterFadeBuilding(begin);
        }
        {
            ActorScope prop(*this, "Temple garden clipped tree");
            const size_t begin = m_faces.size();
            constexpr float TreeZ = -24; // Leave clearance from the rear path centred at Z=-28.
            if (!PlaceRemaining(Asset::temple_topiary_plinth,{x,0,TreeZ}))
                Box({x, 0, TreeZ}, 2.2f, 2.2f, .4f, stone);
            if (!PlaceRafdoniaProp(Environment::TreeTopiary,{x,.4f,TreeZ},{3.8f,6,3.8f}))
            {
                Cylinder({x, .4f, TreeZ}, .25f, 2.1f, wood, 6);
                Cylinder({x, 2.1f, TreeZ}, 1.9f, 1.8f, hedge, 8, 1.3f);
                Cylinder({x, 3.6f, TreeZ}, 1.5f, 1.7f, foliage, 8, .9f);
                Cylinder({x, 5, TreeZ}, 1, 1.4f, hedge, 8, .1f);
            }
            Block({x, 0, TreeZ}, 3.8f, 3.8f, 6.4f);
            RegisterFadeBuilding(begin);
        }
        {
            ActorScope prop(*this, "Temple garden hedge");
            const size_t begin = m_faces.size();
            for (float z : {-22.f, 1.f})
            {
                if (!PlaceRafdoniaProp(Environment::Hedge,{side*36,.05f,z},{14,.8f,1},Pi/2))
                    Box({side * 36, .05f, z}, 1, 14, .8f, hedge);
                Block({side * 36, 0, z}, 1, 14, .85f);
            }
            RegisterFadeBuilding(begin);
        }

        // Small open stone portals frame the garden paths without becoming new houses.
        {
            ActorScope prop(*this, "Temple garden open stone portal");
            const size_t begin = m_faces.size();
            const bool detailed = PlaceRemaining(Asset::temple_garden_gate,{side * 21,0,9});
            for (float dx : {-2.2f, 2.2f})
            {
                const V p = {side * 21 + dx, 0, 9};
                if (!detailed)
                {
                    Box(p, .9f, 1.1f, .35f, trim);
                    Box({p.x, .35f, p.z}, .55f, .75f, 3.25f, stone);
                }
                Block(p, .9f, 1.1f, 3.6f);
            }
            if (!detailed)
            {
                Box({side * 21, 3.6f, 9}, 5.2f, 1.15f, .45f, trim);
                Box({side * 21, 3.78f, 9.59f}, 1.4f, .05f, .12f, bronze);
            }
            // Header is above every current character. Only posts enter the ground nav graph.
            RegisterFadeBuilding(begin);
        }
        {
            ActorScope prop(*this, "Temple garden offering stone");
            const size_t begin = m_faces.size();
            if (!PlaceRafdoniaProp(Environment::OfferingStone,{x,0,10},{2,3.3f,2}))
            {
                Box({x, 0, 10}, 2, 2, .35f, trim);
                Box({x, .35f, 10}, 1.2f, 1.2f, 2.4f, stone);
                Cylinder({x, 2.75f, 10}, .8f, .55f, trim, 8, .5f);
                Box({x, 1.2f, 10.62f}, .5f, .04f, .75f, bronze);
            }
            Block({x, 0, 10}, 2, 2, 3.3f);
            RegisterFadeBuilding(begin);
        }
        wall({side * 38, 0, -23}, .7f, 16);
        wall({side * 38, 0, 3}, .7f, 16);
        wall({side * 29, 0, -32}, 18, .7f);
        wall({side * 25, 0, 32}, 26, .7f);
        {
            ActorScope prop(*this, "Temple forecourt lantern pillar");
            const size_t begin = m_faces.size();
            if (!PlaceRemaining(Asset::temple_lantern_pillar,{side * 7,0,29}))
            {
                Box({side * 7, 0, 29}, 1.3f, 1.3f, .35f, trim);
                Box({side * 7, .35f, 29}, .8f, .8f, 2.2f, stone);
                Box({side * 7, 2.55f, 29}, 1.1f, 1.1f, .2f, trim);
                Box({side * 7, 2.75f, 29}, .55f, .55f, .65f, {.73f, .59f, .32f, 1});
                Box({side * 7, 3.4f, 29}, .85f, .85f, .15f, bronze);
            }
            Block({side * 7, 0, 29}, 1.3f, 1.3f, 3.55f);
            RegisterFadeBuilding(begin);
        }
    }

    // Flat geometric inlay marks the approach; it never becomes a collision obstacle.
    {
        ActorScope prop(*this, "Temple forecourt stone inlay");
        const size_t begin = m_faces.size();
        if (!PlaceRemaining(Asset::temple_inlay,{0,.075f,13}))
        {
            Cylinder({0, .075f, 13}, 2.6f, .008f, trim, 24);
            Cylinder({0, .084f, 13}, 2.35f, .008f, paving, 24);
            for (int i = 0; i < 8; ++i)
            {
                const float a = i * Pi / 4, b = a + Pi / 8;
                Tri({0, .094f, 13}, {2 * std::cos(a), .094f, 13 + 2 * std::sin(a)},
                    {.8f * std::cos(b), .094f, 13 + .8f * std::sin(b)}, bronze, false);
            }
        }
        RegisterFadeBuilding(begin);
    }
    for (float x : {-15.f, 15.f})
        MarketLamp({x, 0, 26});
    AddLandmark({{-30, 1, -8}, L"신전 정원 · 수반과 휴식 공간"});
    AddLandmark({{0, .1f, 21}, L"16 신전 앞마당 · G 시설 순회"});
}
