#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

void PrototypeWorld::BuildStreetStudy()
{
    ResetActors();
    m_buildingInstances.clear();
    m_buildingBlock = BuildingBlock::StreetSample;
    m_layoutStudy = false;
    m_scaleStudy = true;
    m_streetStudy = true;
    m_faces.clear();
    m_obstacles.clear();
    m_districts.clear();
    m_roads.clear();
    m_landmarks.clear();
    m_boundary.clear();
    m_fadeBuildings.clear();
    m_houses = 0;

    // Deliberately bounded to the approved 56 x 60 m scale-study site.
    Box({0, -.3f, 0}, 56, 60, .3f, {.30f, .32f, .33f, 1});
    Box({0, 0, 0}, StudyRoadWidth, 48, .02f, {.32f, .34f, .35f, 1});

    for (int row = 0; row < 40; ++row)
        for (int col = 0; col < 8; ++col)
        {
            const float x = -6 + col * 1.5f, z = -24 + row * 1.2f;
            const float shade = .92f + (Hash(row * 8 + col) % 9) * .012f;
            Quad({x + .025f, .025f, z + .025f}, {x + .025f, .025f, z + 1.175f}, {x + 1.475f, .025f, z + 1.175f},
                 {x + 1.475f, .025f, z + .025f}, Tint({.44f, .45f, .45f, 1}, shade), false);
        }

    for (int side : {-1, 1})
    {
        Box({side * 7.f, 0, 0}, 2, 48, .025f, {.48f, .50f, .50f, 1});

        // Flush paving keeps the approved movement and ground height unchanged.
        for (int row = 0; row < 40; ++row)
            Box({side * 7.f, .025f, -23.4f + row * 1.2f}, 1.94f, 1.14f, .005f, {.52f, .53f, .52f, 1});
        Box({side * 6.05f, .025f, 0}, .10f, 48, .005f, {.64f, .64f, .60f, 1});
        Box({side * 21.f, 0, 0}, 5.5f, 42, .025f, {.37f, .39f, .39f, 1});

        for (int direction : {-1, 1})
        {
            const float z = direction * 7.f;
            Box({side * 16.f, 0, z}, 16, 4, .026f, {.40f, .42f, .42f, 1});

            for (int tile = 0; tile < 16; ++tile)
                Box({side * (8.5f + tile), .026f, z}, .94f, 3.9f, .005f, {.44f, .46f, .45f, 1});
        }

        for (int row = 0; row < 3; ++row)
            StreetBuilding({side * 14.f, 0, -14.f + row * 14.f}, side, (row + (side == 1 ? 1 : 0)) % 3);

        for (int end : {-1, 1})
        {
            ActorScope lamp(*this, "Lamp");
            const V p = {side * 8.6f, 0, end * 20.5f};
            Box(p, .42f, .42f, .25f, {.36f, .38f, .38f, 1});
            Box({p.x, .25f, p.z}, .12f, .12f, 2.35f, {.17f, .20f, .21f, 1});
            Box({p.x, 2.6f, p.z}, .38f, .38f, .48f, {.73f, .52f, .28f, 1});
            Box({p.x, 3.08f, p.z}, .52f, .52f, .12f, {.19f, .22f, .24f, 1});
            Block(p, .45f, .45f, 3.2f);
            m_marketLamps.push_back({p.x, 2.8f, p.z});
            m_lampActors.push_back(lamp.id);
        }
    }

    // Keep the 30 m reference wall; no new gate or full fortifications yet.
    Box({0, 0, -25}, 48, 3, 30, {.48f, .51f, .52f, 1});
    Block({0, 0, -25}, 48, 3, 30);

    for (int x = -22; x <= 22; x += 4)
    {
        Box({static_cast<float>(x), 0, -23.3f}, .65f, .4f, 30, {.42f, .45f, .46f, 1});
        Block({static_cast<float>(x), 0, -23.3f}, .65f, .4f, 30);
    }
}
