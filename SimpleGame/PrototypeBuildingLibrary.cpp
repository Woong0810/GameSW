#include "stdafx.h"
#include "PrototypeBuildingLibrary.h"
#include "CharacterDimensions.h"
#include "BoxPlayerModel.h"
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
    BuildingMesh BuildTemple(int side);
    BuildingMesh BuildMageTower(int side);
    BuildingMesh BuildProp(InteriorProp kind);
    BuildingMesh BuildNpc(int role, int pose, int ancestry, bool female, int outfit);
    BuildingMesh BuildBarbarianNpc(int pose, bool female);
    BuildingMesh BuildDwarfNpc(int role, int pose, bool female, int outfit);
    BuildingMesh BuildElfNpc(int role, int pose, bool female, int outfit);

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
    mesh.entrance = {{-side * 4.15f, 0, 0}, {-static_cast<float>(side), 0, 0}, .98f};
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

BuildingMesh StreetMeshBuilder::BuildTemple(int side)
{
    mesh.entrance = {{-side * 4.28f, 0, 0}, {-static_cast<float>(side), 0, 0}, 1.68f};
    // Same front-depth convention as street buildings: front is X = -side * 4.
    // A white Romanesque basilica is an adaptation, not a claim of a canon elevation.
    // Photo + attribution and novel-description limits are in TEMPLE_REFERENCE.md.
    const Color stone = {.87f, .86f, .81f, 1}, trim = {.96f, .94f, .87f, 1};
    const Color inlay = {.38f, .44f, .40f, 1}, roof = {.51f, .53f, .50f, 1};
    const Color bronze = {.66f, .55f, .32f, 1}, glass = {.28f, .34f, .34f, 1}, door = {.34f, .29f, .23f, 1};
    const auto at = [&](float u, float y, float v) -> V { return {side * v, y, u}; };
    const auto part = [&](float u, float y, float v, float w, float d, float h, Color color) {
        Box(at(u, y, v), d, w, h, color);
    };
    const auto tri = [&](V a, V b, V c, Color color, bool shade = true) {
        if (side < 0)
            std::swap(b, c);
        Tri(a, b, c, color, shade);
    };
    const auto quad = [&](V a, V b, V c, V d, Color color, bool shade = true) {
        if (side < 0)
            Quad(a, d, c, b, color, shade);
        else
            Quad(a, b, c, d, color, shade);
    };
    const auto strip = [&](float u0, float y0, float u1, float y1, float width, Color color) {
        const float length = std::hypot(u1 - u0, y1 - y0);
        const float du = -(y1 - y0) * width / (2 * length), dy = (u1 - u0) * width / (2 * length);
        quad(at(u0 + du, y0 + dy, -4.47f), at(u1 + du, y1 + dy, -4.47f),
             at(u1 - du, y1 - dy, -4.47f), at(u0 - du, y0 - dy, -4.47f), color, false);
    };
    const auto arch = [&](float u, float y, float radius, float width, float v, Color color) {
        constexpr int Segments = 12;
        for (int i = 0; i < Segments; ++i)
        {
            const float a = i * 3.14159265f / Segments, b = (i + 1) * 3.14159265f / Segments;
            quad(at(u + radius * std::cos(a), y + radius * std::sin(a), v),
                 at(u + (radius + width) * std::cos(a), y + (radius + width) * std::sin(a), v),
                 at(u + (radius + width) * std::cos(b), y + (radius + width) * std::sin(b), v),
                 at(u + radius * std::cos(b), y + radius * std::sin(b), v), color, false);
        }
    };
    const auto ring = [&](float u, float y, float radius, float width, Color color) {
        for (int i = 0; i < 16; ++i)
        {
            const float a = i * 6.2831853f / 16, b = (i + 1) * 6.2831853f / 16;
            quad(at(u + radius * std::cos(a), y + radius * std::sin(a), -4.29f),
                 at(u + (radius + width) * std::cos(a), y + (radius + width) * std::sin(a), -4.29f),
                 at(u + (radius + width) * std::cos(b), y + (radius + width) * std::sin(b), -4.29f),
                 at(u + radius * std::cos(b), y + radius * std::sin(b), -4.29f), color, false);
        }
    };

    // One integrated building: low aisles, raised central nave, no detached flank houses or spires.
    part(0, 0, 0, 24, 8, 7.8f, stone);
    part(0, 7.8f, 0, 12, 8, 7.2f, stone);
    part(0, 0, 0, 24.6f, 8.2f, .35f, trim);
    Block({0, 0, 0}, 8.2f, 24.6f, 19);

    const V a = at(-6.6f, 15, -4.4f), b = at(6.6f, 15, -4.4f), c = at(0, 19, -4.4f);
    const V A = at(-6.6f, 15, 4.4f), B = at(6.6f, 15, 4.4f), C = at(0, 19, 4.4f);
    tri(a, b, c, stone);
    tri(B, A, C, stone);
    quad(a, c, C, A, roof);
    quad(c, b, B, C, roof);
    quad(A, B, b, a, roof);
    for (float flank : {-1.f, 1.f})
    {
        const V p = at(flank * 6, 7.8f, -4.35f), q = at(flank * 13, 7.8f, -4.35f);
        const V r = at(flank * 6, 10.6f, -4.35f);
        const V P = at(flank * 6, 7.8f, 4.35f), Q = at(flank * 13, 7.8f, 4.35f);
        const V R = at(flank * 6, 10.6f, 4.35f);
        if (flank > 0)
        {
            tri(p, q, r, stone);
            tri(Q, P, R, stone);
            quad(q, Q, R, r, roof);
            quad(p, P, Q, q, stone);
            quad(P, p, r, R, stone);
        }
        else
        {
            tri(q, p, r, stone);
            tri(P, Q, R, stone);
            quad(Q, q, r, R, roof);
            quad(q, Q, P, p, stone);
            quad(p, P, R, r, stone);
        }
        strip(flank * 6.2f, 10.5f, flank * 12.8f, 7.9f, .16f, inlay);
    }

    // Five blind arches and six pilasters: marble inlay, not ground-floor windows.
    for (float u : {-11.5f, -6.9f, -2.3f, 2.3f, 6.9f, 11.5f})
    {
        part(u, .35f, -4.14f, .5f, .16f, 3.95f, trim);
        part(u, 4.1f, -4.16f, .8f, .19f, .3f, trim);
        part(u, .15f, -4.16f, .8f, .19f, .25f, trim);
    }
    for (float u : {-9.2f, -4.6f, 0.f, 4.6f, 9.2f})
    {
        arch(u, 4.3f, 2, .16f, -4.26f, inlay);
        if (u != 0)
        {
            for (float offset : {-1.4f, 1.4f})
                part(u + offset, .6f, -4.08f, .10f, .04f, 3, inlay);
            part(u, 3.6f, -4.08f, 2.9f, .04f, .10f, inlay);
        }
    }
    for (float y : {7.1f, 7.55f})
        part(0, y, -4.14f, 24.6f, .16f, .16f, inlay);
    part(0, 7.8f, -4.17f, 24.8f, .24f, .28f, trim);

    part(0, .25f, -4.16f, 2.8f, .12f, 3.6f, door);
    part(0, .25f, -4.23f, .09f, .04f, 3.6f, bronze);
    arch(0, 3.85f, 1.4f, .28f, -4.28f, trim);
    part(0, 0, -4.38f, 4.8f, .65f, .18f, trim);
    Block(at(0, 0, -4.38f), .65f, 4.8f, .4f);

    // Upper-level windows only. Side panes identify occupied rooms, not another detached house.
    part(0, 8.8f, -4.12f, 2, .06f, 2.6f, glass);
    part(0, 8.8f, -4.19f, .12f, .03f, 2.6f, bronze);
    arch(0, 11.4f, 1, .16f, -4.22f, inlay);
    for (float u : {-4.1f, 4.1f})
        ring(u, 12, .68f, .13f, inlay);
    for (float u : {-5.7f, -1.7f, 1.7f, 5.7f})
        part(u, 8.2f, -4.13f, .18f, .08f, 6.5f, inlay);
    for (float flank : {-1.f, 1.f})
        for (float v : {-2.4f, 0.f, 2.4f})
        {
            part(flank * 6.04f, 10.4f, v, .08f, .72f, 2.2f, inlay);
            part(flank * 6.09f, 10.55f, v, .04f, .57f, 1.9f, glass);
        }
    part(0, 14.7f, -4.16f, 12.8f, .2f, .25f, trim);
    strip(-6.2f, 15.2f, 0, 18.8f, .18f, inlay);
    strip(0, 18.8f, 6.2f, 15.2f, .18f, inlay);
    for (float u : {-4.5f, -3.f, -1.5f, 0.f, 1.5f, 3.f, 4.5f})
        arch(u, 15.4f, .45f, .09f, -4.45f, inlay);
    // Abstract gilded medallion; no Christian artwork or invented church emblem copied from the photo.
    ring(0, 13.3f, .42f, .10f, bronze);
    return std::move(mesh);
}

BuildingMesh StreetMeshBuilder::BuildMageTower(int side)
{
    mesh.entrance = {{-side * 4.22f, 0, 0}, {-static_cast<float>(side), 0, 0}, 2.2f};
    // Faceted plan and cornices are an adaptation; the black colour, no windows
    // and tall spire follow the researched description. See MAGE_TOWER_REFERENCE.md.
    const Color stone = {.17f, .19f, .21f, 1}, trim = {.28f, .30f, .31f, 1};
    const Color roof = {.13f, .15f, .17f, 1}, door = {.23f, .22f, .21f, 1};
    const Color metal = {.47f, .43f, .33f, 1};
    constexpr float BodyHeight = MageTowerDimensions::BodyHeight;
    // X is normalized for placement.scale.x=3: front stays X=-side*4.
    const std::array<V, 8> rim = {{{-4, 0, -7.5f}, {-4, 0, 7.5f}, {-2.5f, 0, 12}, {2.5f, 0, 12},
                                  {4, 0, 7.5f}, {4, 0, -7.5f}, {2.5f, 0, -12}, {-2.5f, 0, -12}}};
    const auto point = [&](V p, float y, float scale) -> V { return {side * p.x * scale, y, p.z * scale}; };
    const auto quad = [&](V a, V b, V c, V d, Color color, bool shade = true) {
        if (side < 0)
            Quad(a, d, c, b, color, shade);
        else
            Quad(a, b, c, d, color, shade);
    };
    const auto segment = [&](float bottom, float top, float low, float high, Color color) {
        for (size_t i = 0; i < rim.size(); ++i)
        {
            const V p = rim[i], q = rim[(i + 1) % rim.size()];
            if (high == 0)
            {
                if (side > 0)
                    Tri(point(p, bottom, low), point(q, bottom, low), {0, top, 0}, color);
                else
                    Tri(point(q, bottom, low), point(p, bottom, low), {0, top, 0}, color);
                continue;
            }
            quad(point(p, bottom, low), point(q, bottom, low), point(q, top, high), point(p, top, high), color);
            if (side > 0)
                Tri({0, top, 0}, point(p, top, high), point(q, top, high), color);
            else
                Tri({0, top, 0}, point(q, top, high), point(p, top, high), color);
        }
    };
    segment(0, .5f, 1.07f, 1.07f, trim);
    segment(.5f, 7, 1, 1, stone);
    segment(7, BodyHeight, 1, .88f, stone);
    for (int i = 1; i <= 8; ++i)
    {
        const float y = i * 13.4f;
        const float radius = 1 - (y - 7) / (BodyHeight - 7) * .12f;
        segment(y, y + .4f, radius + .025f, radius + .025f, trim);
    }
    segment(BodyHeight, BodyHeight + .6f, .94f, .94f, trim);
    segment(BodyHeight + .6f, MageTowerDimensions::Height, .94f, 0, roof);
    // Broad but shallow facets articulate the unbroken wall without painted windows.
    for (float u : {-6.9f, 6.9f})
        Box({-side * 3.80f, 7, u}, .12f, .35f, 92, trim);
    Box({0, 0, 0}, 8.6f, 25.8f, .18f, trim);
    Block({0, 0, 0}, 8.6f, 25.8f, MageTowerDimensions::Height);
    Box({-side * 4.06f, .18f, 0}, .08f, 3.4f, 5.2f, door);
    Box({-side * 4.12f, .18f, 0}, .05f, .12f, 5.2f, metal);
    for (float u : {-2.f, 2.f})
        Box({-side * 4.14f, .18f, u}, .16f, .32f, 5.7f, trim);
    Box({-side * 4.14f, 5.88f, 0}, .16f, 4.4f, .35f, trim);
    Box({-side * 4.4f, 0, 0}, .8f, 5, .18f, trim);
    Block({-side * 4.4f, 0, 0}, .8f, 5, .4f);
    return std::move(mesh);
}

BuildingEntrance PrototypeBuildingLibrary::GetEntrance(const BuildingPlacement &placement)
{
    auto entrance = Get(placement.model).entrance;
    if (entrance.halfWidth <= 0)
        return entrance;
    const float c = std::cos(placement.angle), s = std::sin(placement.angle);
    const float x = entrance.position.x * placement.scale.x, z = entrance.position.z * placement.scale.z;
    entrance.position = {placement.position.x + x * c - z * s, placement.position.y,
                         placement.position.z + x * s + z * c};
    // Every current facade is local X-normal and its doorway width runs along local Z.
    const float nx = entrance.outward.x, nz = entrance.outward.z;
    entrance.outward = {nx * c - nz * s, 0, nx * s + nz * c};
    entrance.halfWidth *= placement.scale.z;
    return entrance;
}

std::vector<BuildingVector> PrototypeBuildingLibrary::EntranceSidePositions(const BuildingEntrance &entrance,
                                                                          float radius)
{
    std::vector<BuildingVector> positions;
    if (entrance.halfWidth <= 0 || !(radius > 0))
        return positions;
    const auto n = entrance.outward;
    const BuildingVector tangent = {-n.z, 0, n.x};
    // Preserve the door frame plus a player-sized passage; offsets are metres, not model scale.
    const float jamb = entrance.halfWidth + radius + .55f;
    for (float extra : {0.f, .4f, 1.75f, 2.2f})
        for (float forward : {radius + .10f, radius + .45f, radius + .85f, radius + 1.2f, radius + 1.65f})
            for (float side : {-1.f, 1.f})
                positions.push_back({entrance.position.x + n.x * forward + tangent.x * side * (jamb + extra),
                                     entrance.position.y + .04f,
                                     entrance.position.z + n.z * forward + tangent.z * side * (jamb + extra)});
    return positions;
}

std::vector<BuildingVector> PrototypeBuildingLibrary::PlazaEdgePositions(const BuildingPlacement &placement,
                                                                      float radius)
{
    std::vector<BuildingVector> positions;
    if (!placement.hasServicePlaza || !(radius > 0))
        return positions;
    std::array<BuildingVector, 4> corners;
    const float c = std::cos(placement.angle), s = std::sin(placement.angle);
    for (size_t i = 0; i < corners.size(); ++i)
    {
        const auto p = placement.servicePlaza[i];
        const float x = p.x * placement.scale.x, z = p.z * placement.scale.z;
        corners[i] = {placement.position.x + x * c - z * s, placement.position.y + .04f,
                      placement.position.z + x * s + z * c};
    }
    const auto a = corners[0], b = corners[1], d = corners[3];
    const float width = std::hypot(b.x - a.x, b.z - a.z), depth = std::hypot(d.x - a.x, d.z - a.z);
    const float inset = radius + .15f;
    if (width <= 2 * inset || depth <= 2 * inset)
        return positions;
    const float u = inset / width, v = inset / depth;
    const auto at = [&](float x, float z) {
        positions.push_back({a.x + (b.x - a.x) * x + (d.x - a.x) * z, a.y,
                             a.z + (b.z - a.z) * x + (d.z - a.z) * z});
    };
    // Use corner-side perimeter zones; leave the centre and the middle of each access edge empty.
    for (float fraction : {0.f, .2f, .8f, 1.f})
    {
        const float x = u + (1 - 2 * u) * fraction, z = v + (1 - 2 * v) * fraction;
        at(x, v);
        at(x, 1 - v);
        at(u, z);
        at(1 - u, z);
    }
    return positions;
}

size_t PrototypeBuildingLibrary::ModelIndex(BuildingModelKey key)
{
    if (key.npc != -1)
    {
        if (key.npc < 0 || key.npc > 2 || key.prop != InteriorProp::None || key.pose < 0 || key.pose > 3 ||
            key.ancestry < 0 || key.ancestry >= 8 || key.outfit < 0 || key.outfit >= 4)
            throw std::invalid_argument("Unknown NPC model key");
        // Barbarians have their own costume, independent of the civilian outfit selector.
        const int outfit = key.ancestry == 1 ? 0 : key.outfit;
        return 10 + (((key.ancestry * 2 + (key.female ? 1 : 0)) * 4 + outfit) * 3 + key.npc) * 4 + key.pose;
    }

    if (key.prop != InteriorProp::None)
    {
        const int prop = static_cast<int>(key.prop);

        if (prop < 1 || prop > 4)
            throw std::invalid_argument("Unknown interior prop model");
        return SharedBuildingModelCount + prop - 1;
    }

    if ((key.side != -1 && key.side != 1) || key.variant < 0 || key.variant > 4)
        throw std::invalid_argument("Unknown building model key");
    if (key.variant == 3)
        return SharedTempleModelBegin + (key.side == 1 ? 1 : 0);
    if (key.variant == 4)
        return SharedMageTowerModelBegin + (key.side == 1 ? 1 : 0);
    return (key.side == 1 ? 3 : 0) + key.variant;
}

const BuildingMesh &PrototypeBuildingLibrary::Get(BuildingModelKey key)
{
    auto &model = m_models[ModelIndex(key)];

    if (model.faces.empty())
    {
        if (key.npc >= 0)
            model = StreetMeshBuilder{}.BuildNpc(key.npc, key.pose, key.ancestry, key.female, key.outfit);
        else if (key.prop != InteriorProp::None)
            model = StreetMeshBuilder{}.BuildProp(key.prop);
        else if (key.variant == 4)
            model = StreetMeshBuilder{}.BuildMageTower(key.side);
        else if (key.variant == 3)
            model = StreetMeshBuilder{}.BuildTemple(key.side);
        else
            model = StreetMeshBuilder{}.Build(key.side, key.variant);
    }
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

BuildingMesh StreetMeshBuilder::BuildBarbarianNpc(int pose, bool female)
{
    // Unit-height geometry, +Z front, using the player's size and colour convention.
    const float phase = pose == 1 ? .045f : pose == 2 ? -.045f : 0;
    const auto leg = [&](float side) -> V { return {0, 0, side * phase}; };
    const auto arm = [&](float side) -> V {
        return {0, pose == 3 ? .07f : 0, pose == 3 ? .07f : -side * phase * .5f};
    };
    const auto part = [&](V p, float width, float depth, float height, Color color, V offset = V{}) {
        Box({p.x + offset.x, p.y + offset.y, p.z + offset.z}, width, depth, height, color);
    };

    if (!female)
    {
        // Share the actual player's torso, shorts, hair and raised ink blocks.
        // Every detail on a limb receives exactly the same rigid pose offset.
        for (const auto &p : BoxPlayerModel::Parts)
        {
            V offset{};
            if (p.bone == 1 || p.bone == 2 || p.bone == 9)
                offset = leg(1);
            else if (p.bone == 3 || p.bone == 4 || p.bone == 10)
                offset = leg(-1);
            else if (p.bone == 5 || p.bone == 6)
                offset = arm(1);
            else if (p.bone == 7 || p.bone == 8)
                offset = arm(-1);

            part({(p.minX + p.maxX) * .5f, p.minY, (p.minZ + p.maxZ) * .5f},
                 p.maxX - p.minX, p.maxZ - p.minZ, p.maxY - p.minY, {p.r, p.g, p.b, 1}, offset);
        }
    }
    else
    {
        const Color skin = {.79f, .56f, .37f, 1}, leather = {.25f, .17f, .14f, 1};
        const Color dark = {.18f, .14f, .13f, 1}, fur = {.83f, .77f, .66f, 1};
        const Color hair = {.83f, .63f, .33f, 1}, hairLight = {.95f, .77f, .45f, 1};
        const Color red = {.46f, .14f, .12f, 1}, metal = {.58f, .57f, .52f, 1};
        const Color ink = {.23f, .23f, .23f, 1};

        part({0, .35f, 0}, .29f, .19f, .20f, skin); // Exposed abdomen.
        part({0, .55f, 0}, .35f, .22f, .14f, skin); // Muscular upper torso.
        part({0, .68f, 0}, .105f, .11f, .08f, skin);
        part({0, .31f, 0}, .34f, .20f, .08f, leather);
        part({0, .54f, .015f}, .33f, .24f, .10f, dark); // Leather top.
        part({0, .36f, 0}, .35f, .22f, .035f, leather);
        part({0, .36f, .122f}, .065f, .025f, .035f, metal);
        part({0, .23f, .121f}, .09f, .035f, .13f, red);
        part({0, .25f, -.12f}, .11f, .035f, .11f, red);

        for (float side : {-1.f, 1.f})
        {
            const V legs = leg(side), arms = arm(side);
            part({side * .108f, .17f, 0}, .12f, .14f, .19f, skin, legs);
            part({side * .108f, .065f, .005f}, .10f, .125f, .12f, skin, legs);
            part({side * .108f, 0, .035f}, .13f, .19f, .08f, dark, legs);
            part({side * .108f, .065f, .005f}, .12f, .15f, .08f, leather, legs);
            part({side * .108f, .13f, .005f}, .14f, .16f, .025f, fur, legs);
            part({side * .15f, .32f, 0}, .065f, .23f, .035f, fur);
            part({side * .11f, .29f, .09f}, .07f, .045f, .05f, leather, legs);

            part({side * .205f, .47f, 0}, .13f, .14f, .18f, skin, arms);
            part({side * .245f, .355f, .012f}, .10f, .13f, .14f, leather, arms);
            part({side * .245f, .32f, .025f}, .085f, .09f, .065f, skin, arms);
            part({side * .245f, .36f, .012f}, .12f, .15f, .022f, fur, arms);
            part({side * .245f, .43f, .012f}, .11f, .14f, .017f, red, arms);

            // Collar lies behind the exposed shoulder; it does not cover the ink.
            part({side * .13f, .66f, -.085f}, .12f, .12f, .035f, fur);
            part({side * .145f, .62f, .095f}, .035f, .025f, .065f, leather);
        }

        part({0, .745f, 0}, .235f, .20f, .21f, skin);
        part({0, .92f, -.01f}, .27f, .23f, .065f, hair);
        part({-.04f, .975f, -.015f}, .15f, .18f, .025f, hairLight);
        part({-.05f, .89f, .10f}, .18f, .04f, .065f, hair);
        part({.085f, .86f, .10f}, .065f, .05f, .10f, hairLight);
        for (float side : {-1.f, 1.f})
        {
            part({side * .12f, .79f, -.055f}, .055f, .18f, .16f, hair);
            part({side * .056f, .845f, .105f}, .035f, .012f, .028f, dark);
            part({side * .056f, .878f, .107f}, .055f, .012f, .015f, leather);
        }
        part({0, .79f, .105f}, .04f, .012f, .008f, leather);

        // Thick alternating braid segments, tied near the lower back.
        for (int k = 0; k < 6; ++k)
            part({-.13f + (k % 2) * .035f, .86f - k * .055f, -.15f},
                 .10f - k * .007f, .09f, .07f, k % 2 ? hairLight : hair);
        part({-.11f, .565f, -.15f}, .07f, .10f, .025f, leather);

        // Raised square spiral: visible ink on shoulder/front/back/outer arm/top.
        const V arms = arm(1), legs = leg(1);
        for (float z : {-.073f, .073f})
        {
            part({.205f, .615f, z}, .115f, .006f, .018f, ink, arms);
            part({.205f, .535f, z}, .115f, .006f, .018f, ink, arms);
            part({.155f, .54f, z}, .018f, .006f, .085f, ink, arms);
            part({.255f, .565f, z}, .018f, .006f, .06f, ink, arms);
            part({.215f, .565f, z}, .065f, .006f, .018f, ink, arms);
        }
        for (float y : {.53f, .61f})
            part({.273f, y, 0}, .006f, .12f, .018f, ink, arms);
        part({.273f, .54f, .03f}, .006f, .018f, .075f, ink, arms);
        for (float z : {-.045f, .045f})
            part({.205f, .652f, z}, .11f, .018f, .005f, ink, arms);
        part({.108f, .195f, .073f}, .10f, .006f, .018f, ink, legs);
        part({.108f, .26f, .073f}, .10f, .006f, .018f, ink, legs);
        part({.064f, .20f, .073f}, .018f, .006f, .073f, ink, legs);
        part({.152f, .23f, .073f}, .018f, .006f, .043f, ink, legs);
        part({.168f, .20f, 0}, .006f, .12f, .018f, ink, legs);
        part({.168f, .26f, 0}, .006f, .12f, .018f, ink, legs);
    }

    for (auto &face : mesh.faces)
        for (auto &vertex : face.vertices)
        {
            vertex.x *= CharacterDimensions::PlayerHeight;
            vertex.y *= CharacterDimensions::PlayerHeight;
            vertex.z *= CharacterDimensions::PlayerHeight;
        }
    return std::move(mesh);
}

BuildingMesh StreetMeshBuilder::BuildDwarfNpc(int role, int pose, bool female, int outfit)
{
    // Approved civilian reference: green jacket/beard, ochre jacket/apron/braid.
    // Short legs and a deep, broad torso are built in, rather than shrinking a human.
    // Hair reaches y=1 in every pose; both sexes retain the agreed 1.40 m total height.
    const Color skin = {.82f, .61f, .46f, 1}, cheek = {.74f, .44f, .33f, 1};
    const Color hair = {.65f, .24f, .10f, 1}, hairLight = {.80f, .34f, .13f, 1};
    const Color dark = {.19f, .13f, .11f, 1}, leather = {.30f, .20f, .14f, 1};
    const Color boot = {.24f, .17f, .13f, 1}, shirt = {.88f, .83f, .72f, 1};
    const Color bronze = {.66f, .49f, .25f, 1};
    const Color jacket = Tint(female ? Color{.64f, .41f, .17f, 1} : Color{.27f, .34f, .22f, 1},
                              1.f - (outfit % 4) * .035f);
    const float shoulder = female ? .44f : .50f, waist = female ? .37f : .44f;
    const float armX = shoulder * .5f + .075f;
    const float phase = pose == 1 ? .055f : pose == 2 ? -.055f : 0;
    const auto part = [&](V p, float width, float depth, float height, Color color, V offset = V{}) {
        Box({p.x + offset.x, p.y + offset.y, p.z + offset.z}, width, depth, height, color);
    };

    part({0, .32f, 0}, waist + .02f, .28f, .14f, leather);
    part({0, .45f, 0}, waist, .29f, .14f, jacket);
    part({0, .59f, 0}, shoulder, .33f, .15f, jacket);
    part({0, .49f, .175f}, .20f, .025f, .23f, shirt);
    part({0, .73f, 0}, .13f, .16f, .065f, skin);
    part({0, .435f, 0}, waist + .045f, .34f, .055f, dark);
    part({.025f, .44f, .18f}, .10f, .035f, .055f, bronze);
    part({.025f, .452f, .202f}, .065f, .012f, .03f, leather);
    for (float side : {-1.f, 1.f})
    {
        const V leg = {0, 0, side * phase};
        const V arm = {0, pose == 3 && (role != 1 || side > 0) ? .07f : 0,
                       pose == 3 ? .055f : -side * phase * .5f};
        part({side * .13f, .09f, 0}, .19f, .22f, .25f, leather, leg);
        part({side * .13f, 0, .045f}, .23f, .33f, .10f, boot, leg);
        part({side * .13f, 0, .045f}, .24f, .34f, .025f, dark, leg);
        part({side * .13f, .095f, 0}, .21f, .245f, .09f, boot, leg);
        part({side * .13f, .18f, 0}, .23f, .26f, .045f, leather, leg);
        part({side * .13f, .14f, .13f}, .10f, .025f, .025f, dark, leg);
        part({side * .13f, .14f, .148f}, .035f, .012f, .025f, bronze, leg);

        part({side * armX, .59f, 0}, .17f, .26f, .135f, jacket, arm);
        part({side * armX, .515f, .01f}, .18f, .25f, .10f, shirt, arm);
        part({side * armX, .515f, .01f}, .20f, .27f, .03f, shirt, arm); // Rolled cuffs.
        part({side * armX, .43f, .02f}, .155f, .21f, .085f, skin, arm);
        part({side * armX, .385f, .04f}, .17f, .22f, .045f, dark, arm);
        part({side * armX, .40f, .156f}, .035f, .012f, .02f, bronze, arm);
        part({side * armX, .335f, .055f}, .17f, .20f, .055f, skin, arm);

        // Broad lapels, hem piping and a few large geometric embroidery marks.
        part({side * .145f, .58f, .18f}, .07f, .035f, .15f, jacket);
        part({side * .145f, .58f, .203f}, .015f, .012f, .15f, bronze);
        part({side * .15f, .69f, .18f}, .10f, .05f, .045f, jacket);
        part({side * .17f, .50f, .173f}, .08f, .015f, .012f, bronze);
        part({side * .20f, .51f, .173f}, .012f, .015f, .045f, bronze);
        part({side * armX, .61f, .139f}, .12f, .012f, .012f, bronze, arm);
        part({side * armX, .62f, .139f}, .014f, .012f, .04f, bronze, arm);
    }

    if (female)
    {
        part({0, .24f, .182f}, .36f, .035f, .195f, leather); // Belt-hung work apron.
        part({0, .245f, .206f}, .33f, .012f, .012f, bronze);
        part({.055f, .29f, .21f}, .18f, .025f, .095f, boot);
        part({.055f, .37f, .227f}, .18f, .012f, .015f, bronze);
        part({-.135f, .29f, .213f}, .04f, .025f, .12f, dark);
    }
    else
    {
        for (float side : {-1.f, 1.f})
        {
            part({side * .17f, .33f, -.03f}, .095f, .30f, .10f, jacket);
            part({side * .20f, .33f, .127f}, .015f, .012f, .10f, bronze);
        }
    }
    // Civilian belt pouch; no armour plates or permanently carried war hammer.
    part({-.22f, .355f, .09f}, .12f, .15f, .10f, boot);
    part({-.22f, .425f, .17f}, .12f, .025f, .03f, leather);
    part({-.22f, .405f, .187f}, .025f, .012f, .035f, bronze);

    part({0, .78f, 0}, female ? .25f : .29f, .24f, .18f, skin);
    part({0, .93f, -.015f}, .31f, .28f, .045f, hair);
    part({-.04f, .975f, -.035f}, .20f, .22f, .025f, hairLight);
    part({0, .82f, -.11f}, .29f, .08f, .13f, hair);
    part({0, .815f, .133f}, .065f, .045f, .045f, skin); // Broad nose.
    for (float side : {-1.f, 1.f})
    {
        part({side * .15f, .83f, 0}, .055f, .11f, .07f, skin);
        part({side * .135f, .865f, -.015f}, .055f, .23f, .08f, hair);
        part({side * .067f, .865f, .125f}, .04f, .012f, .023f, dark);
        part({side * .067f, .90f, .126f}, .07f, .015f, .018f, hair);
        part({side * .10f, .827f, .125f}, .045f, .012f, .018f, cheek);
    }
    if (!female)
    {
        part({0, .735f, .115f}, .28f, .12f, .10f, hair);
        part({0, .79f, .16f}, .24f, .06f, .04f, hairLight); // Full moustache.
        for (int braid = -1; braid <= 1; ++braid)
        {
            const float base = braid == 0 ? .55f : .61f;
            for (int k = 0; k < 3; ++k)
                part({braid * .085f + (k % 2 ? .008f : -.008f), base + k * .045f, .17f},
                     braid == 0 ? .09f : .065f, .075f, .05f, k % 2 ? hair : hairLight);
            part({braid * .085f, base + .025f, .17f}, braid == 0 ? .10f : .075f, .085f, .025f, bronze);
        }
        part({0, .86f, -.18f}, .17f, .13f, .08f, hair);
        part({0, .87f, -.18f}, .12f, .14f, .025f, bronze);
    }
    else
    {
        part({0, .79f, .126f}, .05f, .012f, .008f, cheek);
        part({.075f, .88f, .10f}, .10f, .06f, .08f, hairLight);
        part({0, .91f, -.18f}, .15f, .14f, .09f, hair); // High tied ponytail, max y=1.
        part({0, .925f, -.18f}, .16f, .15f, .025f, bronze);
        part({0, .74f, -.23f}, .20f, .14f, .18f, hair);
        part({.025f, .65f, -.24f}, .15f, .12f, .10f, hairLight);
        for (int k = 0; k < 6; ++k)
            part({-.13f + (k % 2 ? .013f : -.013f), .86f - k * .048f, .17f},
                 .07f, .07f, .055f, k % 2 ? hairLight : hair);
        for (float y : {.68f, .80f})
            part({-.13f, y, .17f}, .08f, .08f, .024f, bronze);
    }

    for (auto &face : mesh.faces)
        for (auto &vertex : face.vertices)
        {
            vertex.x *= NpcHeight(2);
            vertex.y *= NpcHeight(2);
            vertex.z *= NpcHeight(2);
        }
    return std::move(mesh);
}

BuildingMesh StreetMeshBuilder::BuildElfNpc(int role, int pose, bool female, int outfit)
{
    // User reference: silver hair, pointed ears, green/ivory cloth and brown leather.
    // Fixed unit height, +Z front. Hair tops at y=1; every boot sole starts at y=0.
    const Color skin = {.87f, .72f, .58f, 1}, earInner = {.73f, .49f, .36f, 1};
    const Color hair = {.77f, .75f, .69f, 1}, hairLight = {.91f, .89f, .82f, 1};
    const Color ivory = {.86f, .83f, .72f, 1}, leather = {.30f, .22f, .16f, 1};
    const Color dark = {.17f, .16f, .14f, 1}, bronze = {.57f, .49f, .31f, 1};
    const Color green = Tint({.29f, .34f, .20f, 1}, 1.f - (outfit % 4) * .035f);
    const Color eyes = female ? Color{.61f, .42f, .19f, 1} : Color{.37f, .44f, .22f, 1};
    const float shoulder = female ? .24f : .28f, waist = female ? .18f : .22f;
    const float armX = shoulder * .5f + .045f;
    const float phase = pose == 1 ? .05f : pose == 2 ? -.05f : 0;
    const auto part = [&](V p, float width, float depth, float height, Color color, V offset = V{}) {
        Box({p.x + offset.x, p.y + offset.y, p.z + offset.z}, width, depth, height, color);
    };
    const auto band = [&](float x1, float y1, float x2, float y2, float width, float z, Color color) {
        const float length = std::hypot(x2 - x1, y2 - y1);
        const float dx = -(y2 - y1) * width / (2 * length), dy = (x2 - x1) * width / (2 * length);
        Quad({x1 + dx, y1 + dy, z}, {x1 - dx, y1 - dy, z},
             {x2 - dx, y2 - dy, z}, {x2 + dx, y2 + dy, z}, color, false);
    };

    part({0, .44f, 0}, waist + .04f, .17f, .105f, dark);
    part({0, .54f, 0}, waist, .16f, .08f, green);
    part({0, .62f, 0}, shoulder, .18f, .145f, ivory);
    part({0, .76f, 0}, .085f, .09f, .065f, skin);
    for (float side : {-1.f, 1.f})
    {
        const V leg = {0, 0, side * phase};
        const V arm = {0, pose == 3 && (role != 1 || side > 0) ? .065f : 0,
                       pose == 3 ? .055f : -side * phase * .5f};
        part({side * .073f, .25f, 0}, .095f, .12f, .21f, female ? skin : dark, leg);
        part({side * .073f, .07f, 0}, .085f, .11f, .19f, dark, leg);
        part({side * .073f, 0, .03f}, .12f, .20f, .075f, leather, leg);
        part({side * .073f, 0, .03f}, .125f, .205f, .02f, dark, leg);
        part({side * .073f, .065f, 0}, .105f, .13f, female ? .09f : .14f, leather, leg);
        part({side * .073f, female ? .14f : .20f, 0}, .115f, .14f, .025f, leather, leg);
        part({side * .073f, .10f, .073f}, .09f, .012f, .018f, dark, leg);
        part({side * .073f, .10f, .084f}, .025f, .012f, .018f, bronze, leg);

        part({side * armX, .64f, 0}, .095f, .145f, .105f, green, arm);
        part({side * armX, .56f, 0}, .08f, .12f, .09f, female ? skin : ivory, arm);
        part({side * armX, .49f, .018f}, .085f, .13f, .08f, leather, arm);
        part({side * armX, .49f, .018f}, .095f, .14f, .02f, dark, arm);
        part({side * armX, .545f, .018f}, .095f, .14f, .018f, dark, arm);
        part({side * armX, .45f, .035f}, .085f, .10f, .045f, skin, arm);
        part({side * shoulder * .38f, .72f, 0}, .095f, .20f, .035f, green);
    }

    if (female)
    {
        part({0, .36f, .035f}, .25f, .20f, .18f, ivory); // Short layered tunic over shorts.
        for (float side : {-1.f, 1.f})
        {
            part({side * .11f, .37f, .04f}, .035f, .22f, .17f, green);
            part({side * .09f, .60f, .099f}, .045f, .025f, .13f, green);
            part({side * .17f, .22f, -.035f}, .065f, .06f, .29f, green);
            part({side * .17f, .24f, 0}, .04f, .025f, .25f, ivory);
        }
        band(-.10f, .64f, .10f, .56f, .022f, .12f, leather);
        band(.10f, .64f, -.10f, .56f, .022f, .122f, leather);
        part({0, .72f, .105f}, .035f, .025f, .025f, bronze);
    }
    else
    {
        for (float side : {-1.f, 1.f})
        {
            part({side * .075f, .36f, .10f}, .10f, .025f, .18f, ivory);
            part({side * .14f, .34f, -.015f}, .045f, .21f, .20f, leather);
        }
        part({0, .35f, .12f}, .045f, .025f, .20f, green);
        band(-.12f, .735f, .11f, .555f, .035f, .11f, leather);
        part({.03f, .60f, .118f}, .04f, .018f, .035f, bronze);
        part({0, .735f, -.005f}, .34f, .25f, .065f, green); // Broad wrapped scarf.
        part({0, .73f, .13f}, .28f, .025f, .025f, Tint(green, .82f));
    }
    part({0, .535f, 0}, waist + .055f, .23f, .035f, leather);
    part({0, .54f, .128f}, .06f, .025f, .03f, bronze);
    part({0, .547f, .144f}, .035f, .01f, .016f, dark);
    part({-.14f, .46f, .015f}, .075f, .11f, .09f, leather);
    part({-.14f, .52f, .075f}, .08f, .025f, .025f, dark);

    // Closed, tapered cape: visible from either side, clear of the walking legs.
    const float capeBottom = female ? .32f : .34f, capeHalf = female ? .18f : .21f;
    const V a = {-.13f, .75f, -.095f}, b = {.13f, .75f, -.095f};
    const V c = {capeHalf, capeBottom, -.17f}, d = {-capeHalf, capeBottom + .025f, -.17f};
    const V A = {a.x, a.y, a.z - .025f}, B = {b.x, b.y, b.z - .025f};
    const V C = {c.x, c.y, c.z - .025f}, D = {d.x, d.y, d.z - .025f};
    Quad(a, d, c, b, green);
    Quad(A, B, C, D, green);
    Quad(a, b, B, A, green);
    Quad(d, D, C, c, green);
    Quad(a, A, D, d, green);
    Quad(b, c, C, B, green);

    part({0, .815f, 0}, .205f, .18f, .155f, skin);
    part({0, .945f, -.012f}, .235f, .21f, .04f, hair);
    part({-.025f, .985f, -.025f}, .13f, .16f, .015f, hairLight);
    part({-.045f, .91f, .092f}, .085f, .04f, .055f, hairLight);
    part({.045f, .94f, .092f}, .085f, .04f, .03f, hair);
    part({0, .82f, -.09f}, .22f, .065f, .13f, hair);
    for (float side : {-1.f, 1.f})
    {
        part({side * .105f, .85f, .015f}, .045f, .17f, .10f, hair);
        part({side * .048f, .875f, .095f}, .045f, .012f, .037f, dark);
        part({side * .048f, .879f, .104f}, .026f, .012f, .026f, eyes);
        part({side * .048f, .921f, .095f}, .05f, .012f, .01f, hair);
        // A triangular prism, rather than the old rectangular ear blocks.
        const V e0 = {side * .105f, .87f, .025f}, e1 = {side * .105f, .925f, .025f};
        const V tip = {side * .235f, .95f, .025f};
        const V E0 = {e0.x, e0.y, -.025f}, E1 = {e1.x, e1.y, -.025f};
        const V Tip = {tip.x, tip.y, -.025f};
        if (side > 0)
        {
            Tri(e0, tip, e1, skin);
            Tri(E0, E1, Tip, skin);
            Tri({.12f, .887f, .026f}, {.21f, .94f, .026f}, {.12f, .916f, .026f}, earInner, false);
        }
        else
        {
            Tri(e0, e1, tip, skin);
            Tri(E0, Tip, E1, skin);
            Tri({-.12f, .887f, .026f}, {-.12f, .916f, .026f}, {-.21f, .94f, .026f}, earInner, false);
        }
        // Mirror the side winding to keep the prism outward-facing.
        if (side > 0)
        {
            Quad(e0, e1, E1, E0, skin);
            Quad(e1, tip, Tip, E1, skin);
            Quad(tip, e0, E0, Tip, skin);
        }
        else
        {
            Quad(e0, E0, E1, e1, skin);
            Quad(e1, E1, Tip, tip, skin);
            Quad(tip, Tip, E0, e0, skin);
        }
    }
    part({0, .84f, .095f}, .03f, .01f, .006f, earInner);
    if (female)
    {
        for (float side : {-1.f, 1.f})
        {
            part({side * .115f, .68f, -.025f}, .055f, .145f, .22f, hair);
            part({side * .13f, .61f, -.085f}, .05f, .10f, .12f, hairLight);
        }
        part({0, .63f, -.16f}, .20f, .075f, .28f, hair);
        part({.025f, .56f, -.18f}, .14f, .06f, .15f, hairLight);
        // Small green leaves on the tied-back side of the hair, below the height cap.
        Tri({.09f, .935f, -.11f}, {.14f, .99f, -.11f}, {.15f, .94f, -.11f}, green, false);
        Tri({.09f, .935f, -.112f}, {.15f, .94f, -.112f}, {.14f, .99f, -.112f}, green, false);
        part({.115f, .93f, -.11f}, .04f, .055f, .02f, bronze);
    }
    else
    {
        part({0, .88f, -.14f}, .10f, .08f, .06f, hair);
        part({0, .87f, -.145f}, .075f, .09f, .02f, leather);
        part({.015f, .80f, -.17f}, .08f, .07f, .09f, hairLight);
    }

    for (auto &face : mesh.faces)
        for (auto &vertex : face.vertices)
        {
            vertex.x *= NpcHeight(3);
            vertex.y *= NpcHeight(3);
            vertex.z *= NpcHeight(3);
        }
    return std::move(mesh);
}

BuildingMesh StreetMeshBuilder::BuildNpc(int role, int pose, int ancestry, bool female, int outfit)
{
    if (ancestry == 1)
        return BuildBarbarianNpc(pose, female);
    if (ancestry == 2)
        return BuildDwarfNpc(role, pose, female, outfit);
    if (ancestry == 3)
        return BuildElfNpc(role, pose, female, outfit);

    const bool cat = ancestry == 4, bear = ancestry == 5, wolf = ancestry == 6, rabbit = ancestry == 7;
    const Color leather = {.24f, .17f, .14f, 1}, trousers = {.20f, .21f, .24f, 1};
    const Color shirt = {.87f, .83f, .73f, 1}, metal = {.59f, .59f, .55f, 1};
    const Color colors[] = {{.48f, .16f, .17f, 1}, {.29f, .39f, .29f, 1},
                            {.53f, .39f, .25f, 1}, {.26f, .33f, .46f, 1}};
    const Color cloth = colors[outfit];
    const Color skin = rabbit ? Color{.91f, .78f, .67f, 1} : Color{.78f, .58f, .43f, 1};
    const Color hair = cat ? Color{.62f, .17f, .18f, 1}
                       : bear ? Color{.19f, .15f, .16f, 1}
                       : wolf ? Color{.32f, .42f, .59f, 1}
                       : rabbit ? Color{.88f, .86f, .82f, 1} : Color{.25f, .16f, .12f, 1};
    const Color paleFur = {.87f, .85f, .80f, 1};
    const float shoulder = female ? .48f : .56f, waist = female ? .36f : .47f;
    const float armX = shoulder * .5f + .09f;
    const bool shortBottom = female && outfit != 1;

    // Feet stay on the ground in every pose. Arms and legs alternate on opposite phases.
    for (float side : {-1.f, 1.f})
    {
        const float step = (pose == 1 ? .15f : pose == 2 ? -.15f : 0) * side;
        const float reach = pose == 3 ? .18f : -step * .5f;
        const float lift = pose == 3 && (role != 1 || side > 0) ? .20f : 0;
        Box({side * .15f, 0, .06f + step}, .23f, .38f, .16f, leather);
        Box({side * .15f, .16f, step * .5f}, .19f, .23f, .58f, shortBottom ? skin : trousers);
        Box({side * .15f, .16f, step * .5f}, .21f, .25f, shortBottom ? .30f : .16f, leather);
        if (shortBottom)
            Box({side * .15f, .61f, step * .5f}, .22f, .25f, .15f, trousers);

        // Broad white sleeves on the vest, short sleeves on the apron and tunic.
        const Color sleeve = outfit == 0 || outfit == 2 ? shirt : cloth;
        Box({side * armX, 1.07f + lift, .02f + reach}, .20f, .26f, .27f, sleeve);
        Box({side * armX, .85f + lift, .03f + reach}, outfit == 0 ? .23f : .17f,
            .24f, .22f, outfit == 0 || outfit == 3 ? sleeve : skin);
        Box({side * armX, .77f + lift, .10f + reach}, .17f, .19f, .16f, skin);
        if (outfit == 0)
            Box({side * armX, .92f + lift, .03f + reach}, .25f, .27f, .16f, shirt);
    }

    Box({0, .73f, 0}, female ? .46f : .50f, .35f, .15f, trousers);
    Box({0, .88f, 0}, waist, .32f, .20f, outfit == 0 ? cloth : outfit == 2 ? shirt : cloth);
    Box({0, 1.08f, 0}, shoulder, .37f, .29f, outfit == 2 ? shirt : cloth);
    Box({0, 1.37f, 0}, .18f, .23f, .08f, skin);

    if (outfit == 0)
    {
        Box({0, 1.24f, .194f}, .15f, .025f, .13f, shirt);
        for (float side : {-1.f, 1.f})
            Box({side * .15f, 1.30f, .196f}, .11f, .035f, .08f, shirt, side * .35f);
        for (float y : {1.06f, 1.14f, 1.22f})
            Box({0, y, .194f}, .035f, .025f, .03f, leather);
    }
    else if (outfit == 1)
        Box({0, .60f, 0}, .55f, .39f, .30f, cloth); // Loose everyday tunic.
    else if (outfit == 2)
    {
        Box({0, .56f, .20f}, .44f, .04f, .48f, cloth); // Work apron.
        Box({0, 1.04f, .20f}, .31f, .04f, .22f, cloth);
        for (float side : {-1.f, 1.f})
            Box({side * .15f, 1.26f, .20f}, .05f, .04f, .10f, cloth);
        Box({0, .72f, .23f}, .25f, .025f, .12f, Tint(cloth, .78f));
    }
    else
    {
        for (float side : {-1.f, 1.f})
        {
            Box({side * .16f, .66f, 0}, .21f, .39f, .30f, cloth);
            Box({side * .12f, 1.27f, .20f}, .08f, .05f, .10f, shirt);
        }
        Box({0, 1.0f, .20f}, .09f, .035f, .25f, shirt);
    }
    Box({0, .89f, 0}, waist + .04f, .38f, .07f, leather);
    Box({0, .90f, .20f}, .10f, .035f, .07f, metal);
    if (role == 1 || role == 2)
        Box({armX - .04f, .82f, -.06f}, .16f, .22f, .22f, leather);

    Box({0, 1.44f, 0}, .34f, .33f, .30f, skin);
    Box({0, 1.70f, -.015f}, .42f, .39f, .12f, hair);
    Box({0, 1.65f, .15f}, .37f, .08f, .09f, hair);
    for (float side : {-1.f, 1.f})
    {
        Box({side * .18f, 1.54f, -.06f}, .07f, .30f, .20f, hair);
        Box({side * .095f, 1.58f, .175f}, .055f, .025f, .035f, leather);
        Box({side * .13f, 1.78f, -.015f}, .13f, .24f, .06f, hair, side * .25f);
    }
    if (female)
    {
        const float length = cat ? .26f : .48f;
        Box({0, 1.70f - length, -.19f}, .39f, .12f, length, hair);
        if (rabbit)
            for (int k = 0; k < 3; ++k)
                Box({.17f, 1.46f - k * .16f, -.22f}, .16f, .15f, .18f, hair);
        for (float side : {-1.f, 1.f})
            Box({side * .20f, 1.40f, -.03f}, .09f, .26f, .20f, hair);
    }
    if (!female && bear)
        Box({0, 1.39f, .18f}, .29f, .10f, .17f, hair);

    for (float side : {-1.f, 1.f})
    {
        if (bear)
        {
            Box({side * .19f, 1.77f, 0}, .18f, .16f, .13f, hair);
            Box({side * .19f, 1.90f, 0}, .12f, .13f, .05f, hair);
            Box({side * .19f, 1.80f, .086f}, .09f, .025f, .09f, skin);
        }
        else if (cat || wolf || rabbit)
        {
            const float tall = rabbit ? .42f : wolf ? .27f : .23f;
            for (int k = 0; k < 3; ++k)
            {
                const float width = (rabbit ? .13f : .18f) * (1.f - k * .27f);
                Box({side * (.15f + k * .015f), 1.78f + k * tall / 3, 0},
                    width, .15f - k * .025f, tall / 3, hair);
                Box({side * (.15f + k * .015f), 1.79f + k * tall / 3, .08f - k * .0125f},
                    width * .5f, .02f, tall / 3 - .015f, rabbit || cat ? skin : paleFur);
            }
        }
    }

    // Species silhouettes: slim curled cat tail, broad wolf tail, small rabbit/bear tail.
    if (cat || wolf)
    {
        for (int k = 0; k < 5; ++k)
        {
            const float width = wolf ? (k < 3 ? .26f : .20f) : .09f;
            Box({-.10f - k * .09f, .73f - k * .035f, -.23f - k * .075f},
                width, wolf ? .23f : .13f, wolf ? .22f : .10f,
                wolf && k >= 3 ? paleFur : hair);
        }
        if (cat)
            Box({-.47f, .65f, -.53f}, .10f, .13f, .20f, hair);
    }
    else if (rabbit || bear)
        Box({0, .77f, -.24f}, rabbit ? .24f : .17f, .18f, rabbit ? .23f : .15f,
            rabbit ? paleFur : hair);

    if (wolf || rabbit)
        for (float side : {-1.f, 1.f})
            Box({side * shoulder * .40f, 1.29f, -.015f}, .19f, .42f, .09f, paleFur);
    // Height includes ears/hair. Use measured bounds, keeping all feet at y=0.
    float top = 0;
    for (const auto &face : mesh.faces)
        for (const auto &vertex : face.vertices)
            top = (std::max)(top, vertex.y);
    const float scale = NpcHeight(ancestry) / top;
    const float breadth = bear ? 1.25f : 1.f;
    for (auto &face : mesh.faces)
        for (auto &vertex : face.vertices)
        {
            vertex.x *= scale * breadth;
            vertex.y *= scale;
            vertex.z *= scale;
        }

    return std::move(mesh);
}
