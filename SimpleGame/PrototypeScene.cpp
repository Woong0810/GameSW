#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

float PrototypeWorld::Scale() const
{
    return (std::min)(m_renderer.Width() / 460.f, m_renderer.Height() / 340.f) * m_zoom;
}

void PrototypeWorld::RefreshViewBasis()
{
    m_yawCos = std::cos(m_yaw);
    m_yawSin = std::sin(m_yaw);
    m_pitchCos = std::cos(m_pitch);
    m_pitchSin = std::sin(m_pitch);
}

PrototypeWorld::V PrototypeWorld::View(V p) const
{
    const float x = p.x - m_cameraX, z = p.z - m_cameraZ, y = p.y - m_cameraHeight;
    const float right = x * m_yawCos - z * m_yawSin;
    const float forward = x * m_yawSin + z * m_yawCos;
    return {right, forward * m_pitchSin - y * m_pitchCos, forward * m_pitchCos + y * m_pitchSin};
}

Point PrototypeWorld::Project(V p) const
{
    const V v = View(p);
    return {m_renderer.Width() * .5f + v.x * Scale(), m_renderer.Height() * .5f + v.y * Scale()};
}

void PrototypeWorld::DrawBackdrop()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());

    if (m_crystalCave)
    {
        m_renderer.Rect(0, 0, w, h, {.003f, .005f, .009f, 1});
        return;
    }

    for (int i = 0; i < 32; ++i)
    {
        const float t = i / 31.f;
        m_renderer.Rect(0, h * i / 32.f, w, h / 32.f + 1, {.12f + t * .08f, .17f + t * .09f, .24f + t * .08f, 1});
    }

    if (m_atmosphere && !m_scaleStudy && !m_layoutStudy)
    {
        m_renderer.Glow({w * .85f, h * .05f}, w * .5f, h * .65f, {.36f, .44f, .59f, .12f});

        for (int i = 0; i < 10; ++i)
        {
            const float x = w * (i * .14f - .1f), y = h * (.12f + .04f * std::sin(i * 1.7f));
            m_renderer.Glow({x, y}, w * .13f, h * .06f, {.30f, .36f, .43f, .12f});
        }
    }
}

void PrototypeWorld::DrawPlayerAttackRange()
{
    if (m_playerAttackTime <= 0 || m_observing || !ActorActive(m_playerActor))
        return;

    const V origin{m_player.x, m_player.y + .055f, m_player.z};
    constexpr size_t segments = 48;

    if (!m_playerAttackRangeCached || origin.x != m_playerAttackRangeOrigin.x ||
        origin.y != m_playerAttackRangeOrigin.y || origin.z != m_playerAttackRangeOrigin.z)
    {
        const float halfAngle = std::acos(PlayerAttack::ForwardCosine);

        for (size_t i = 0; i <= segments; ++i)
        {
            const float angle = m_playerAttackHeading - halfAngle +
                                2.f * halfAngle * static_cast<float>(i) / static_cast<float>(segments);
            const float dx = std::sin(angle), dz = std::cos(angle);
            float distance = PlayerAttack::Range;

            // Same wall predicate as damage. Cache once per stationary attack;
            // only projected triangles/colors are rebuilt in subsequent frames.
            if (m_crystalCave && !m_caveLayout.ClearSight(
                    {origin.x, origin.z}, {origin.x + dx * distance, origin.z + dz * distance}))
            {
                float low = 0, high = distance;

                for (int step = 0; step < 10; ++step)
                {
                    const float middle = (low + high) * .5f;
                    if (m_caveLayout.ClearSight({origin.x, origin.z},
                                               {origin.x + dx * middle, origin.z + dz * middle}))
                        low = middle;
                    else
                        high = middle;
                }

                distance = low;
            }

            m_playerAttackRangeEdges[i] = {origin.x + dx * distance, origin.y, origin.z + dz * distance};
        }

        m_playerAttackRangeOrigin = origin;
        m_playerAttackRangeCached = true;
    }

    const float elapsed = PlayerAttack::Elapsed(m_playerAttackTime);
    const bool impact = elapsed >= PlayerAttack::ImpactTime &&
                        elapsed < PlayerAttack::ImpactTime + PlayerAttack::ImpactFlashDuration;
    const Color fill = impact ? Color{1.f, .18f, .08f, .32f}
                             : (elapsed < PlayerAttack::ImpactTime ? Color{1.f, .65f, .12f, .18f}
                                                                   : Color{.35f, .65f, .9f, .10f});
    const Color border{fill.r, fill.g, fill.b, impact ? .95f : .65f};
    const float scale = Scale(), halfWidth = m_renderer.Width() * .5f, halfHeight = m_renderer.Height() * .5f;
    const auto triangle = [&](V a, V b, V c, Color color) {
        const V A = View(a), B = View(b), C = View(c);
        m_renderer.DepthTriangle({halfWidth + A.x * scale, halfHeight + A.y * scale},
                                 {halfWidth + B.x * scale, halfHeight + B.y * scale},
                                 {halfWidth + C.x * scale, halfHeight + C.y * scale},
                                 -A.z / 1200.f, -B.z / 1200.f, -C.z / 1200.f, color);
    };
    const auto line = [&](V a, V b) {
        const float dx = b.x - a.x, dz = b.z - a.z;
        const float length = std::hypot(dx, dz);
        if (length < .0001f)
            return;
        const float x = -dz / length * .015f, z = dx / length * .015f;
        const V A{a.x + x, a.y, a.z + z}, B{b.x + x, b.y, b.z + z};
        const V C{b.x - x, b.y, b.z - z}, D{a.x - x, a.y, a.z - z};
        triangle(A, B, C, border);
        triangle(A, C, D, border);
    };

    // World floor overlay, not a UI fan: opaque actors/walls still occlude it.
    m_renderer.SetDepthWrite(false);

    for (size_t i = 0; i < segments; ++i)
    {
        triangle(origin, m_playerAttackRangeEdges[i], m_playerAttackRangeEdges[i + 1], fill);
        line(m_playerAttackRangeEdges[i], m_playerAttackRangeEdges[i + 1]);
    }

    line(origin, m_playerAttackRangeEdges.front());
    line(origin, m_playerAttackRangeEdges.back());
    m_renderer.SetDepthWrite(true);
}

void PrototypeWorld::Render()
{
    if (m_crystalCave && m_caveMapOpen)
    {
        m_renderer.Begin(m_time, false, {});
        m_renderer.EndScene();
        DrawCaveMap();
        m_renderer.Flush(false);
        return;
    }
    if (m_districtWorld)
        UpdateDistrictChunks();
    SyncActors();
    RefreshViewBasis();
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const Point plaza = Project({0, 2, 220}), palace = Project({0, 20, -40});

    // Cool overcast fill, with restrained warm accents anchored to city landmarks.
    std::array<ScreenLight, 3> lights = {{{w * .7f, h * .12f, w * 1.3f, .16f, .64f, .78f, 1.05f},
                                          {plaza.x, plaza.y, 35 * Scale(), .28f, 1.35f, .78f, .32f},
                                          {palace.x, palace.y, 24 * Scale(), .18f, 1.20f, .72f, .34f}}};

    if (m_scaleStudy)
        lights = {{{w * .5f, h * .1f, w * 1.5f, .20f, .9f, .95f, 1.f}, {0, 0, 1, 0, 1, 1, 1}, {0, 0, 1, 0, 1, 1, 1}}};

    if (m_streetStudy)
    {
        const Point a = Project({-8.6f, 2.8f, -20.5f}), b = Project({8.6f, 2.8f, 20.5f});
        lights[1] = {a.x, a.y, 7 * Scale(), .24f, 1.2f, .75f, .34f};
        lights[2] = {b.x, b.y, 7 * Scale(), .24f, 1.2f, .75f, .34f};
    }

    if (m_marketStudy || m_streetStudy)
    {
        // Keep the same two local light slots as the market grows. Choose nearby
        // lamps on the CPU instead of adding a fragment-shader loop per fixture.
        std::array<float, 2> distance = {1.e30f, 1.e30f};
        std::array<V, 2> nearest{};

        for (size_t lampIndex = 0; lampIndex < m_marketLamps.size(); ++lampIndex)
        {
            if (!ActorActive(m_lampActors[lampIndex]))
                continue;

            const V lamp = m_marketLamps[lampIndex];
            const float dx = lamp.x - m_cameraX, dz = lamp.z - m_cameraZ, d = dx * dx + dz * dz;

            if (d < distance[0])
            {
                distance[1] = distance[0];
                nearest[1] = nearest[0];
                distance[0] = d;
                nearest[0] = lamp;
            }
            else if (d < distance[1])
            {
                distance[1] = d;
                nearest[1] = lamp;
            }
        }

        for (size_t i = 0; i < 2; ++i)
        {
            const Point p = Project(nearest[i]);
            const float strength = .24f * (std::clamp)(1.f - distance[i] / (32.f * 32.f), 0.f, 1.f);
            lights[i + 1] = {p.x, p.y, 8 * Scale(), strength, 1.2f, .75f, .34f};
        }
    }

    // Cave surface colors contain local crystal illumination; never add city daylight.
    m_renderer.Begin(m_time, m_atmosphere && !m_layoutStudy && !m_crystalCave, lights);
    DrawBackdrop();
    m_renderer.SetDepthEnabled(true);
    const float scale = Scale();
    const size_t cityFaces = m_faces.size();

    if (m_crystalCave && m_showCaveVision)
        BuildCaveVision();
    if (m_crystalCave)
        BuildCaveMonsters();
    if (!m_layoutStudy && ActorActive(m_playerActor))
        BuildPlayer();
    const auto submit = [&](const ProjectedFace &face) {
        m_renderer.DepthTriangle(face.points[0], face.points[1], face.points[2], face.depth[0], face.depth[1],
                                 face.depth[2], face.color);
    };
    m_transparentFaces.clear(); // Retain capacity across frames.
    size_t group = 0, instance = 0, chunkOrder = 0;

    for (size_t i = 0; i < m_faces.size(); ++i)
    {
        if (!m_faces[i].visible)
            continue;

        if (m_districtWorld)
        {
            while (chunkOrder < m_loadedChunkOrder.size() && i >= m_worldChunks[m_loadedChunkOrder[chunkOrder]].faceEnd)
                ++chunkOrder;

            if (chunkOrder < m_loadedChunkOrder.size())
            {
                const auto &chunk = m_worldChunks[m_loadedChunkOrder[chunkOrder]];

                if (i == chunk.faceBegin && !chunk.active)
                {
                    i = chunk.faceEnd - 1;
                    continue;
                }
            }
        }

        while (group < m_fadeBuildings.size() && i >= m_fadeBuildings[group].end)
            ++group;

        while (instance < m_buildingInstances.size() && i >= m_buildingInstances[instance].faceEnd)
            ++instance;

        if (instance < m_buildingInstances.size() && i == m_buildingInstances[instance].faceBegin &&
            !m_buildingInstances[instance].active)
        {
            i = m_buildingInstances[instance].faceEnd - 1;
            continue;
        }

        float opacity = 1.f;

        if (group < m_fadeBuildings.size() && i >= m_fadeBuildings[group].begin)
        {
            const auto &building = m_fadeBuildings[group];

            if (i == building.begin)
            {
                V low, high;
                BuildingViewBounds(building, low, high);

                if (high.x * scale + w * .5f < 0 || low.x * scale + w * .5f > w || high.y * scale + h * .5f < 0 ||
                    low.y * scale + h * .5f > h)
                {
                    i = building.end - 1; // Cull the whole building before projecting its detail.
                    continue;
                }
            }

            opacity = building.opacity;
        }

        if (instance < m_buildingInstances.size() && i == m_buildingInstances[instance].faceBegin &&
            m_renderer.QueueBuildingInstance(m_buildingInstances[instance].placement, opacity))
        {
            // Cull happened above. Skip only shared model faces; unique signs and porches
            // still use this building's opacity in the CPU pass. Fading buildings queue nothing.
            i = m_buildingInstances[instance].meshFaceEnd - 1;
            continue;
        }

        ProjectedFace projected{};
        projected.color = m_faces[i].color;
        projected.color.a *= opacity;

        for (size_t vertex = 0; vertex < 3; ++vertex)
        {
            const V v = View(m_faces[i].vertices[vertex]);
            projected.points[vertex] = {w * .5f + v.x * scale, h * .5f + v.y * scale};
            projected.depth[vertex] = -v.z / 1200.f;
            projected.sortDepth += v.z;
        }

        const auto &p = projected.points;

        if ((std::max)({p[0].x, p[1].x, p[2].x}) < 0 || (std::min)({p[0].x, p[1].x, p[2].x}) > w ||
            (std::max)({p[0].y, p[1].y, p[2].y}) < 0 || (std::min)({p[0].y, p[1].y, p[2].y}) > h)
            continue;

        if (projected.color.a < .999f)
            m_transparentFaces.push_back(projected);
        else
            submit(projected);
    }

    if (m_districtWorld)
        DrawNpcs();
    m_renderer.DrawBuildingInstances(
        {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale});

    if (!m_layoutStudy && ActorActive(m_playerActor))
    {
        const auto &transform = m_sceneGraph.Find(m_playerActor)->WorldTransform();
        Color tint = {1, 1, 1, 1};
        if (m_crystalCave)
        {
            const float light = m_caveLayout.Illumination(m_player.x, m_player.z);
            const float ambient = 1 - m_caveLayout.Darkness(m_player.x, m_player.z);
            const float brightness = (.055f * ambient + .85f * light) * 3.96f;
            tint = {brightness * .82f, brightness * .95f, brightness * 1.08f, 1};
        }
        const float height = CharacterDimensions::PlayerHeight * transform.scale;
        m_renderer.DrawPlayerModel(
            {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale},
            transform.position.x, transform.position.y, transform.position.z, height, transform.yaw, tint,
            m_stride, m_playerWalkBlend, m_playerRunBlend, PlayerAttack::Elapsed(m_playerAttackTime));

        if (ActorActive(m_playerEquipmentActor))
        {
            const auto &equipment = m_sceneGraph.Find(m_playerEquipmentActor)->WorldTransform();
            m_renderer.DrawPlayerEquipment(
                {m_cameraX, m_cameraHeight, m_cameraZ, m_yawCos, m_yawSin, m_pitchCos, m_pitchSin, scale},
                equipment.position.x, equipment.position.y, equipment.position.z, equipment.scale,
                equipment.yaw, tint, m_stride, m_playerWalkBlend, m_playerRunBlend,
                PlayerAttack::Elapsed(m_playerAttackTime));
        }
    }

    if (!m_transparentFaces.empty())
    {
        // Opaque terrain/player first. Keep depth testing, but don't let a transparent
        // wall write depth and hide the character. Sort all building faces far-to-near.
        std::stable_sort(m_transparentFaces.begin(), m_transparentFaces.end(),
                         [](const ProjectedFace &a, const ProjectedFace &b) { return a.sortDepth < b.sortDepth; });
        m_renderer.SetDepthWrite(false);

        for (const auto &face : m_transparentFaces)
            submit(face);
        m_renderer.SetDepthWrite(true);
    }

    DrawPlayerAttackRange();

    m_faces.resize(cityFaces); // Keep static geometry; animated actors are rebuilt each frame.
    m_renderer.SetDepthEnabled(false);

    // Sparse animated mist softens the island's edge without covering the central avenue.
    if (m_atmosphere && !m_scaleStudy && !m_layoutStudy)
        for (int i = 0; i < 12; ++i)
        {
            const float angle = i * 6.2831853f / 12 + m_time * .003f;
            const Point p = Project({325 * std::cos(angle), -12, 285 * std::sin(angle)});
            m_renderer.Glow(p, 32 * scale, 12 * scale, {.32f, .40f, .46f, .14f});
        }

    m_renderer.EndScene();

    // A small locator remains visible through tall buildings without changing their rendering.
    const Point player =
        Project({m_player.x, m_player.y + CharacterDimensions::PlayerHeight + .3f, m_player.z});

    if (!m_layoutStudy && m_showHud && player.x > 40 && player.x < w - 40 && player.y > 25 && player.y < h - 100)
    {
        m_renderer.Rect(player.x - 35, player.y - 23, 70, 22, {.05f, .07f, .09f, .88f});
        m_renderer.Text(player.x - 29, player.y - 21, L"바바리안", {.94f, .81f, .50f, 1}, 12, 62);
        m_renderer.Polygon({{player.x - 4, player.y - 1}, {player.x + 4, player.y - 1}, {player.x, player.y + 4}},
                           {.94f, .81f, .50f, 1});
    }

    if (m_showHud && m_playerAttackTime > 0 && !m_observing)
    {
        const float elapsed = PlayerAttack::Elapsed(m_playerAttackTime);
        const wchar_t *phase = elapsed < PlayerAttack::ImpactTime ? L"공격 준비"
                              : elapsed < PlayerAttack::ImpactTime + PlayerAttack::ImpactFlashDuration ? L"HIT 판정"
                                                                         : L"공격 회복";
        m_renderer.Text(player.x - 35, player.y - 44, phase, {1.f, .8f, .4f, 1.f}, 12, 90);
    }

    if (m_scaleStudy && m_labels && !m_districtWorld && !m_crystalCave)
        DrawStudyMeasures();

    if (m_labels && !m_scaleStudy && !m_layoutStudy)
        for (const auto &landmark : m_landmarks)
        {
            if (!ActorActive(landmark.actor))
                continue;

            const Point p = Project(landmark.position);

            if (p.x < 0 || p.x > w - 174 || p.y < 85 || p.y > h - 100)
                continue;

            m_renderer.Rect(p.x - 6, p.y - 5, 174, 27, {.08f, .12f, .15f, .86f});
            m_renderer.Text(p.x, p.y, std::wstring(landmark.name), {.94f, .85f, .64f, 1}, 14, 164);
        }

    DrawHud();
    DrawInteractionHud();
    DrawTransportHud();
    DrawEconomyHud();
    DrawSystemMessages();
    m_renderer.Flush(false);
}

void PrototypeWorld::RegisterFadeBuilding(size_t begin)
{
    if (begin >= m_faces.size())
        return;

    FadeBuilding building{begin, m_faces.size(), m_faces[begin].vertices[0], m_faces[begin].vertices[0]};

    for (size_t i = begin; i < building.end; ++i)
        for (const V p : m_faces[i].vertices)
        {
            building.minimum.x = (std::min)(building.minimum.x, p.x);
            building.minimum.y = (std::min)(building.minimum.y, p.y);
            building.minimum.z = (std::min)(building.minimum.z, p.z);
            building.maximum.x = (std::max)(building.maximum.x, p.x);
            building.maximum.y = (std::max)(building.maximum.y, p.y);
            building.maximum.z = (std::max)(building.maximum.z, p.z);
        }

    m_fadeBuildings.push_back(building);
}

void PrototypeWorld::BuildingViewBounds(const FadeBuilding &building, V &minimum, V &maximum) const
{
    minimum = maximum = View(building.minimum);

    for (int corner = 1; corner < 8; ++corner)
    {
        const V v = View({corner & 1 ? building.maximum.x : building.minimum.x,
                          corner & 2 ? building.maximum.y : building.minimum.y,
                          corner & 4 ? building.maximum.z : building.minimum.z});
        minimum.x = (std::min)(minimum.x, v.x);
        maximum.x = (std::max)(maximum.x, v.x);
        minimum.y = (std::min)(minimum.y, v.y);
        maximum.y = (std::max)(maximum.y, v.y);
        minimum.z = (std::min)(minimum.z, v.z);
        maximum.z = (std::max)(maximum.z, v.z);
    }
}

bool PrototypeWorld::BuildingOccludesPlayer(const FadeBuilding &building) const
{
    if (!m_scaleStudy || building.begin >= building.end || building.end > m_faces.size())
        return false;

    // Broad phase uses conservative bounds only; the final test still uses actual
    // triangles so empty space beside a gable does not falsely hide the building.
    V low, high;
    BuildingViewBounds(building, low, high);
    std::array<V, 9> samples{};
    size_t count = 0;

    for (float height : {.25f, .55f, .90f})
        for (float side : {-.28f, 0.f, .28f})
        {
            const V p = View(
                {m_player.x + side * m_yawCos, m_player.y + StudyPlayerHeight * height, m_player.z - side * m_yawSin});

            if (p.x >= low.x && p.x <= high.x && p.y >= low.y && p.y <= high.y && p.z + .03f < high.z)
                samples[count++] = p;
        }

    if (count == 0)
        return false;

    for (size_t i = building.begin; i < building.end; ++i)
    {
        const auto &face = m_faces[i];
        const V a = View(face.vertices[0]), b = View(face.vertices[1]), c = View(face.vertices[2]);
        const float area = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);

        if (std::abs(area) < .00001f)
            continue;

        const float inverseArea = 1.f / area;

        for (size_t sample = 0; sample < count; ++sample)
        {
            const V p = samples[sample];
            const float u = ((b.y - c.y) * (p.x - c.x) + (c.x - b.x) * (p.y - c.y)) * inverseArea;
            const float v = ((c.y - a.y) * (p.x - c.x) + (a.x - c.x) * (p.y - c.y)) * inverseArea;
            const float t = 1 - u - v;

            if (u >= 0 && v >= 0 && t >= 0 && u * a.z + v * b.z + t * c.z > p.z + .03f)
                return true;
        }
    }

    return false;
}

void PrototypeWorld::UpdateBuildingFade(float dt)
{
    if (!m_scaleStudy)
        return;

    RefreshViewBasis();
    size_t chunkOrder = 0;

    for (size_t i = 0; i < m_fadeBuildings.size(); ++i)
    {
        auto &building = m_fadeBuildings[i];

        if (!m_faces[building.begin].visible)
            continue;

        if (m_districtWorld)
        {
            while (chunkOrder < m_loadedChunkOrder.size() &&
                   building.begin >= m_worldChunks[m_loadedChunkOrder[chunkOrder]].faceEnd)
                ++chunkOrder;

            if (chunkOrder < m_loadedChunkOrder.size() &&
                building.begin >= m_worldChunks[m_loadedChunkOrder[chunkOrder]].faceBegin &&
                !m_worldChunks[m_loadedChunkOrder[chunkOrder]].active)
            {
                i = m_worldChunks[m_loadedChunkOrder[chunkOrder]].fadeEnd - 1;
                continue;
            }
        }

        if (BuildingOccludesPlayer(building))
            building.hold = .12f;
        else
            building.hold = (std::max)(0.f, building.hold - dt);
        const bool hidden = building.hold > 0;
        const float target = hidden ? OccludedBuildingOpacity : 1.f;
        const float speed = (1.f - OccludedBuildingOpacity) / (hidden ? .20f : .32f);
        building.opacity += (std::clamp)(target - building.opacity, -speed * dt, speed * dt);
    }
}
