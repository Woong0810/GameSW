#pragma once

#include <array>
#include <cmath>
#include <vector>
#include <algorithm>

// Unit-height, +Y-up / +Z-front body on the existing eleven-bone player rig.
// Each cuboid follows one bone rigidly; equipment uses the same forearm pose.
namespace BoxPlayerModel
{
struct Part
{
    float minX, minY, minZ, maxX, maxY, maxZ;
    float r, g, b;
    int bone;
};

inline constexpr std::array<Part, 20> Parts{{
    {-.190f, .360f, -.100f, .190f, .680f, .120f, .79f, .56f, .37f, 0}, // Torso
    {-.165f, .285f, -.095f, .165f, .390f, .110f, .27f, .15f, .11f, 0}, // Waist
    {-.060f, .675f, -.060f, .060f, .765f, .065f, .79f, .56f, .37f, 0}, // Neck
    {-.125f, .745f, -.100f, .125f, .965f, .130f, .79f, .56f, .37f, 0}, // Head
    {-.140f, .920f, -.115f, .140f, 1.000f, .125f, .27f, .15f, .11f, 0}, // Hair
    {-.080f, .855f, .130f, -.035f, .885f, .135f, .08f, .07f, .06f, 0}, // Eyes
    {.035f, .855f, .130f, .080f, .885f, .135f, .08f, .07f, .06f, 0},
    {-.055f, .250f, .111f, .055f, .385f, .125f, .48f, .12f, .10f, 0}, // Red cloth
    {.045f, .165f, -.070f, .180f, .355f, .075f, .79f, .56f, .37f, 1}, // +X thigh
    {.065f, .065f, -.060f, .175f, .185f, .080f, .79f, .56f, .37f, 2}, // Shin
    {.060f, .000f, -.055f, .180f, .075f, .135f, .27f, .15f, .11f, 9}, // Foot
    {-.180f, .165f, -.070f, -.045f, .355f, .075f, .79f, .56f, .37f, 3},
    {-.175f, .065f, -.060f, -.065f, .185f, .080f, .79f, .56f, .37f, 4},
    {-.180f, .000f, -.055f, -.060f, .075f, .135f, .27f, .15f, .11f, 10},
    {.155f, .465f, -.065f, .305f, .645f, .075f, .79f, .56f, .37f, 5}, // +X upper arm
    {.225f, .355f, -.040f, .320f, .490f, .075f, .27f, .15f, .11f, 6}, // Bracer
    {-.305f, .465f, -.065f, -.155f, .645f, .075f, .79f, .56f, .37f, 7},
    {-.320f, .355f, -.040f, -.225f, .490f, .075f, .27f, .15f, .11f, 8},
    {.237f, .320f, -.020f, .317f, .386f, .070f, .79f, .56f, .37f, 6}, // Axe grip (.277,.353,.025)
    {-.317f, .320f, -.020f, -.237f, .386f, .070f, .79f, .56f, .37f, 8}
}};

inline std::vector<float> Vertices()
{
    // xyz / rgba / uv / four joint indices / four weights: existing PLY2 layout.
    std::vector<float> vertices;
    vertices.reserve(Parts.size() * 36 * 17);
    constexpr std::array<std::array<int, 4>, 6> faces{{
        {2, 6, 7, 3}, {0, 1, 5, 4}, {4, 5, 7, 6},
        {1, 3, 7, 5}, {0, 4, 6, 2}, {0, 2, 3, 1}
    }};
    constexpr std::array<std::array<float, 3>, 6> normals{{
        {0, 1, 0}, {0, -1, 0}, {0, 0, 1},
        {1, 0, 0}, {-1, 0, 0}, {0, 0, -1}
    }};
    constexpr std::array<int, 6> triangles{0, 1, 2, 0, 2, 3};

    for (const auto &part : Parts)
        for (size_t face = 0; face < faces.size(); ++face)
        {
            const auto &n = normals[face];
            const float shade = .52f + .48f * (std::max)(0.f, -.45f * n[0] + .82f * n[1] + .35f * n[2]);

            for (int corner : triangles)
            {
                const int point = faces[face][corner];
                vertices.insert(vertices.end(), {
                    point & 1 ? part.maxX : part.minX,
                    point & 2 ? part.maxY : part.minY,
                    point & 4 ? part.maxZ : part.minZ,
                    part.r * shade, part.g * shade, part.b * shade, 1,
                    0, 0, static_cast<float>(part.bone), 0, 0, 0, 1, 0, 0, 0
                });
            }
        }

    return vertices;
}
}
