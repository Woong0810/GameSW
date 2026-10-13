#include "stdafx.h"
#include "PrototypeBuildingLibrary.h"
#include "CharacterDimensions.h"
#include "NpcSimulation.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace
{
using V = BuildingVector;

// This builder owns only local mesh data, never scene state or placement data.
class StreetMeshBuilder
{
public:
    BuildingMesh Build(int side, int variant);
    BuildingMesh BuildProp(InteriorProp kind);
    BuildingMesh BuildNpc(int role, int pose, int ancestry);

private:
    BuildingMesh mesh;
    static Color Tint(Color color, float amount);
    void Tri(V a, V b, V c, Color color, bool shade = true);
    void Quad(V a, V b, V c, V d, Color color, bool shade = true);
    void Box(V p, float width, float depth, float height, Color color, float angle = 0);

    void Block(V p, float width, float depth, float height)
    {
        mesh.obstacles.push_back({p, width, depth, height, 0});
    }
};

Color StreetMeshBuilder::Tint(Color c, float f)
{
    return {c.r * f, c.g * f, c.b * f, c.a};
}

void StreetMeshBuilder::Tri(V a, V b, V c, Color color, bool shade)
{
    if (shade)
    {
        const V u = {b.x - a.x, b.y - a.y, b.z - a.z}, v = {c.x - a.x, c.y - a.y, c.z - a.z};
        const V n = {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
        const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);

        if (length > .0001f)
            color = Tint(color, .52f + .48f * (std::max)(0.f, (-.45f * n.x + .82f * n.y + .35f * n.z) / length));
    }

    mesh.faces.push_back({{{a, b, c}}, color});
}

void StreetMeshBuilder::Quad(V a, V b, V c, V d, Color color, bool shade)
{
    Tri(a, b, c, color, shade);
    Tri(a, c, d, color, shade);
}

void StreetMeshBuilder::Box(V p, float w, float d, float h, Color color, float angle)
{
    const auto at = [&](float x, float y, float z) -> V {
        return {p.x + x * std::cos(angle) - z * std::sin(angle), p.y + y,
                p.z + x * std::sin(angle) + z * std::cos(angle)};
    };
    const V a = at(-w / 2, 0, -d / 2), b = at(w / 2, 0, -d / 2), c = at(w / 2, 0, d / 2), e = at(-w / 2, 0, d / 2);
    const V A = at(-w / 2, h, -d / 2), B = at(w / 2, h, -d / 2), C = at(w / 2, h, d / 2), E = at(-w / 2, h, d / 2);
    Quad(A, E, C, B, color);
    Quad(a, A, B, b, color);
    Quad(b, B, C, c, color);
    Quad(c, C, E, e, color);
    Quad(e, E, A, a, color);
}

BuildingMesh StreetMeshBuilder::Build(int side, int variant)
{
    const V center = {0, 0, 0};
    const Color stone = Tint({.57f, .59f, .58f, 1}, 1.f - variant * .035f);
    const Color trim = {.46f, .49f, .49f, 1}, wood = {.24f, .20f, .17f, 1};
    const Color plaster = Tint({.53f, .52f, .47f, 1}, 1.f - variant * .045f);
    const Color iron = {.15f, .17f, .18f, 1};
    const Color roof = Tint({.42f, .31f, .21f, 1}, 1.f - variant * .045f);

    // u runs along the frontage, v away from the road; mirror for each side.
    const auto at = [&](float u, float y, float v) -> V {
        return {center.x + side * (v - 4), center.y + y, center.z + u};
    };
    const auto panel = [&](float u, float y, float width, float height, float v, Color color) {
        Quad(at(u - width / 2, y, v), at(u + width / 2, y, v), at(u + width / 2, y + height, v),
             at(u - width / 2, y + height, v), color, false);
    };
    const auto brace = [&](float u1, float y1, float u2, float y2, float width, float v) {
        const float length = std::hypot(u2 - u1, y2 - y1);
        const float du = -(y2 - y1) * width / (2 * length), dy = (u2 - u1) * width / (2 * length);
        Quad(at(u1 + du, y1 + dy, v), at(u2 + du, y2 + dy, v), at(u2 - du, y2 - dy, v), at(u1 - du, y1 - dy, v), wood,
             false);
    };
    Box(center, 8, 10, 10.5f, stone);
    Box({center.x, 3.5f, center.z}, 8.16f, 10.16f, 7, variant == 2 ? stone : plaster);
    Block(center, 8.2f, 10.2f, 15.f); // Ground footprint unchanged; upper details are overhead.
    Box(center, 8.2f, 10.2f, .45f, trim);

    for (int floor = 1; floor <= 3; ++floor)
        Box({center.x, floor * 3.5f - .14f, center.z}, 8.2f, 10.2f, .22f, wood);
    const float x = center.x, z = center.z;

    // Street-facing gables replace the long, plain eaves of the earlier blockout.
    // Four broad wooden courses per slope: retain the silhouette without hundreds
    // of individual shingles/grain polygons on every building.
    for (int slope : {-1, 1})
    {
        const auto roofPatch = [&](float a, float b, float v0, float v1, float lift, Color color) {
            Quad(at(slope * 5.4f * a, 15 - 4.5f * a + lift, v0), at(slope * 5.4f * a, 15 - 4.5f * a + lift, v1),
                 at(slope * 5.4f * b, 15 - 4.5f * b + lift, v1), at(slope * 5.4f * b, 15 - 4.5f * b + lift, v0), color,
                 false);
        };
        Quad(at(0, 15, -.45f), at(0, 15, 8.45f), at(slope * 5.4f, 10.5f, 8.45f), at(slope * 5.4f, 10.5f, -.45f),
             Tint(roof, .62f), false);

        for (int row = 0; row < 4; ++row)
        {
            const float shade = (slope == side ? .98f : .80f) * (1.f - (row % 2) * .10f);
            roofPatch(row / 4.f, (row + .97f) / 4.f, -.45f, 8.45f, .014f, Tint(roof, shade));
        }
    }

    Box(at(0, 14.96f, 4), 8.95f, .18f, .16f, wood);
    Box(at(-2.8f, 12.3f, 5.8f), .8f, .8f, 2.3f, trim);
    Box(at(-2.8f, 14.6f, 5.8f), 1, 1, .18f, stone);

    for (int back = 0; back < 2; ++back)
    {
        const float v = back ? 8.12f : -.12f, out = back ? .025f : -.025f;
        Tri(at(-5.08f, 10.5f, v), at(5.08f, 10.5f, v), at(0, 15, v), plaster, false);
        brace(-5.08f, 10.5f, 0, 15, .19f, v + out);
        brace(0, 15, 5.08f, 10.5f, .19f, v + out);
        panel(0, 10.5f, .22f, 4.45f, v + out, wood);
        panel(0, 11.4f, 7.8f, .18f, v + out, wood);

        for (int floor = 1; floor < 3; ++floor)
        {
            const float y = floor * 3.5f;

            for (float u : {-4.85f, -1.55f, 0.f, 1.55f, 4.85f})
                panel(u, y, .19f, 3.5f, v, wood);

            for (int bay : {-1, 1})
                brace(bay * 1.7f, y + .15f, bay * 4.7f, y + .85f, .16f, v + out);
        }
    }

    // Exposed beams on the alley walls as well as the street frontage.
    for (int end : {-1, 1})
        for (float dx : {-3.8f, 0.f, 3.8f})
            Quad({x + dx - .095f, 3.5f, z + end * 5.09f}, {x + dx + .095f, 3.5f, z + end * 5.09f},
                 {x + dx + .095f, 10.5f, z + end * 5.09f}, {x + dx - .095f, 10.5f, z + end * 5.09f}, wood, false);

    for (int floor = 0; floor < 3; ++floor)
        for (int bay : {-1, 1})
        {
            const float u = bay * 2.8f, y = floor * 3.5f + 1.05f;
            const Color glass = (floor == 1 && bay == (variant == 1 ? -1 : 1)) ? Color{.59f, .44f, .28f, 1}
                                                                               : Color{.19f, .25f, .28f, 1};

            for (int back = 0; back < 2; ++back)
            {
                const float v = back ? 8.18f : -.18f, offset = back ? .02f : -.02f;
                panel(u, y - .12f, 1.55f, 1.75f, v, trim);
                panel(u, y, 1.25f, 1.45f, v + offset, glass);
                panel(u, y, .09f, 1.45f, v + offset * 2, wood);
                panel(u, y + .70f, 1.25f, .09f, v + offset * 2, wood);
            }

            for (int end : {-1, 1})
            {
                const float wx = x + bay * 2.f, wz = z + end * 5.12f;
                Quad({wx - .55f, y - .1f, wz}, {wx + .55f, y - .1f, wz}, {wx + .55f, y + 1.5f, wz},
                     {wx - .55f, y + 1.5f, wz}, wood, false);
                Quad({wx - .425f, y, wz + end * .02f}, {wx + .425f, y, wz + end * .02f},
                     {wx + .425f, y + 1.35f, wz + end * .02f}, {wx - .425f, y + 1.35f, wz + end * .02f},
                     {.20f, .25f, .27f, 1}, false);
            }
        }

    // Round-headed plank door with a segmented stone arch; visual only, no interior.
    panel(0, .02f, 1.9f, 1.8f, -.13f, trim);
    panel(0, .02f, 1.4f, 1.8f, -.15f, wood);

    for (int segment = 0; segment < 6; ++segment)
    {
        const float a = segment * 3.14159265f / 6, b = (segment + 1) * 3.14159265f / 6;
        Tri(at(0, 1.82f, -.15f), at(.7f * std::cos(a), 1.82f + .7f * std::sin(a), -.15f),
            at(.7f * std::cos(b), 1.82f + .7f * std::sin(b), -.15f), wood, false);
        Quad(at(.72f * std::cos(a), 1.82f + .72f * std::sin(a), -.13f),
             at(.98f * std::cos(a), 1.82f + .98f * std::sin(a), -.13f),
             at(.98f * std::cos(b), 1.82f + .98f * std::sin(b), -.13f),
             at(.72f * std::cos(b), 1.82f + .72f * std::sin(b), -.13f), Tint(stone, .86f + (segment % 2) * .12f),
             false);
    }

    for (float y : {.5f, 1.55f})
        panel(0, y, 1.3f, .10f, -.19f, iron);
    panel(.4f, 1.1f, .13f, .13f, -.20f, {.61f, .51f, .32f, 1});

    if (variant != 2)
    {
        const Color cloth = variant == 0 ? Color{.30f, .24f, .23f, 1} : Color{.23f, .31f, .32f, 1};
        Quad(at(-2, 2.65f, -1.1f), at(2, 2.65f, -1.1f), at(2, 3.05f, -.12f), at(-2, 3.05f, -.12f), cloth, false);
        panel(0, 2.45f, 4, .20f, -1.1f, cloth);

        // Hanging sign projects perpendicular to the facade, above walking height.
        Box(at(3.65f, 4.08f, -.65f), 1.5f, .10f, .10f, iron);
        Box(at(3.65f, 3.3f, -.72f), 1.25f, .14f, .78f, wood);
    }

    return std::move(mesh);
}
}

BuildingMesh StreetMeshBuilder::BuildProp(InteriorProp kind)
{
    const Color wood = {.34f, .25f, .17f, 1}, edge = {.22f, .17f, .12f, 1};

    if (kind == InteriorProp::Crates)
    {
        for (const V p : {V{-.65f, 0, 0}, V{.65f, 0, .2f}, V{-.65f, .85f, 0}})
        {
            Box(p, 1.1f, .95f, .8f, wood);

            for (float z : {-.37f, .37f})
                Box({p.x, p.y + .8f, p.z + z}, 1.15f, .10f, .08f, edge);

            for (float x : {-.43f, .43f})
                Box({p.x + x, p.y, p.z - .49f}, .10f, .06f, .8f, edge);
        }

        Block({0, 0, .1f}, 2.5f, 1.2f, 1.75f);
    }
    else if (kind == InteriorProp::Timber)
    {
        for (float x : {-.8f, .8f})
            Box({x, 0, 0}, .22f, 1.65f, .2f, edge);

        for (int row = 0; row < 3; ++row)
            for (int k = 0; k < 3 - row; ++k)
                Box({0, .2f + row * .23f, (k - (2 - row) * .5f) * .4f}, 2.8f, .34f, .21f, wood);
        Block({0, 0, 0}, 2.8f, 1.65f, .9f);
    }
    else if (kind == InteriorProp::Workbench)
    {
        Box({0, .95f, 0}, 2.4f, 1.1f, .18f, wood);

        for (float x : {-.95f, .95f})
            for (float z : {-.38f, .38f})
                Box({x, 0, z}, .16f, .16f, .95f, edge);
        Box({-.5f, 1.13f, 0}, .75f, .45f, .3f, {.25f, .27f, .27f, 1});
        Box({.55f, 1.13f, .1f}, .8f, .14f, .12f, edge);
        Box({0, .28f, 0}, 1.9f, .8f, .12f, wood);
        Block({0, 0, 0}, 2.4f, 1.1f, 1.45f);
    }
    else if (kind == InteriorProp::Laundry)
    {
        for (float x : {-1.3f, 1.3f})
            Box({x, 0, 0}, .12f, .12f, 2.1f, edge);
        Box({0, 2, 0}, 2.7f, .05f, .05f, edge);

        for (int k = 0; k < 3; ++k)
            Box({(k - 1) * .8f, 1.05f + (k % 2) * .2f, 0}, .63f, .04f, .9f - (k % 2) * .2f,
                k % 2 ? Color{.40f, .34f, .29f, 1} : Color{.57f, .54f, .45f, 1});

        // Reserve the whole rack footprint rather than letting players walk through cloth.
        Block({0, 0, 0}, 2.8f, .6f, 2.1f);
    }

    return std::move(mesh);
}

size_t PrototypeBuildingLibrary::ModelIndex(BuildingModelKey key)
{
    if (key.npc != -1)
    {
        if (key.npc < 0 || key.npc > 2 || key.prop != InteriorProp::None || key.pose < 0 || key.pose > 3 ||
            key.ancestry < 0 || key.ancestry >= 9)
            throw std::invalid_argument("Unknown NPC model key");
        return 10 + key.ancestry * 12 + key.npc * 4 + key.pose;
    }

    if (key.prop != InteriorProp::None)
    {
        const int prop = static_cast<int>(key.prop);

        if (prop < 1 || prop > 4)
            throw std::invalid_argument("Unknown interior prop model");
        return SharedBuildingModelCount + prop - 1;
    }

    if ((key.side != -1 && key.side != 1) || key.variant < 0 || key.variant > 2)
        throw std::invalid_argument("Unknown building model key");
    return (key.side == 1 ? 3 : 0) + key.variant;
}

const BuildingMesh &PrototypeBuildingLibrary::Get(BuildingModelKey key)
{
    auto &model = m_models[ModelIndex(key)];

    if (model.faces.empty())
        model = key.npc >= 0                     ? StreetMeshBuilder{}.BuildNpc(key.npc, key.pose, key.ancestry)
                : key.prop == InteriorProp::None ? StreetMeshBuilder{}.Build(key.side, key.variant)
                                                 : StreetMeshBuilder{}.BuildProp(key.prop);
    return model;
}

size_t PrototypeBuildingLibrary::CachedModelCount() const
{
    size_t count = 0;

    for (const auto &model : m_models)
        if (!model.faces.empty())
            ++count;
    return count;
}

BuildingMesh StreetMeshBuilder::BuildNpc(int role, int pose, int ancestry)
{
    const Color cloth = role == 0   ? Color{.37f, .43f, .32f, 1}
                        : role == 1 ? Color{.49f, .28f, .23f, 1}
                                    : Color{.34f, .36f, .43f, 1};
    const Color skin = {.67f, .49f, .35f, 1}, leather = {.23f, .18f, .13f, 1};

    for (float side : {-1.f, 1.f})
    {
        const float step = (pose == 1 ? .15f : pose == 2 ? -.15f : 0) * side;
        const float reach = pose == 3 ? .18f : -step * .5f;
        const float lift = pose == 3 && (role != 1 || side > 0) ? .23f : 0;
        Box({side * .15f, 0, .06f + step}, .23f, .38f, .17f, leather);
        Box({side * .15f, .17f, step * .5f}, .19f, .23f, .57f, leather);
        Box({side * .34f, .87f + lift, .02f + reach}, .17f, .25f, .48f, cloth);
        Box({side * .34f, .76f + lift, .10f + reach}, .16f, .18f, .18f, skin);
    }

    Box({0, .72f, 0}, .53f, .37f, .65f, ancestry == 1 ? skin : cloth);
    Box({0, 1.4f, 0}, .33f, .33f, .34f, skin);
    Box({0, 1.69f, 0}, .39f, .39f, .12f, leather);
    Box({0, 1.54f, .173f}, .20f, .025f, .035f, leather);

    if (role == 1)
        Box({.32f, .85f, .05f}, .18f, .30f, .30f, leather);

    if (ancestry == 1)
    {
        for (float y : {1.0f, 1.12f, 1.24f})
            Box({-.345f, y, .155f}, .17f, .025f, .04f, leather);
    }

    if (ancestry == 2)
        Box({0, 1.30f, .20f}, .30f, .16f, .35f, leather); // Beard.

    if (ancestry >= 3)
        for (float side : {-1.f, 1.f})
        {
            const bool rabbit = ancestry == 8;
            const Color fur = ancestry == 5 || rabbit ? Color{.85f, .83f, .78f, 1}
                              : ancestry == 7 ? Color{.30f, .38f, .48f, 1} : leather;
            if (ancestry == 3)
                Box({side * .23f, 1.55f, 0}, .16f, .11f, .09f, skin);
            else
                Box({side * .13f, 1.75f, 0}, .12f, .14f, rabbit ? .32f : .14f, fur);
        }

    // Normalize all shared resident poses, including their carried props.
    const float scale = NpcHeight(ancestry) / (ancestry == 8 ? 2.07f : ancestry >= 4 ? 1.89f : 1.81f);
    const float breadth = ancestry == 2 ? 1.35f : ancestry == 6 ? 1.20f : ancestry == 3 ? .88f : 1.f;
    for (auto &face : mesh.faces)
        for (auto &vertex : face.vertices)
        {
            vertex.x *= scale * breadth;
            vertex.y *= scale;
            vertex.z *= scale;
        }

    return std::move(mesh);
}
