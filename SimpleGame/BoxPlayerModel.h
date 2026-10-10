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

inline constexpr std::array<Part, 40> Parts{{
    {-.190f, .360f, -.100f, .190f, .680f, .120f, .79f, .56f, .37f, 0}, // Torso
    {-.165f, .285f, -.095f, .165f, .390f, .110f, .27f, .15f, .11f, 0}, // Waist
    {-.060f, .675f, -.060f, .060f, .765f, .065f, .79f, .56f, .37f, 0}, // Neck
    {-.125f, .745f, -.100f, .125f, .965f, .130f, .79f, .56f, .37f, 0}, // Head
    {-.140f, .920f, -.115f, .140f, .980f, .125f, .27f, .15f, .11f, 0}, // Hair base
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

    // Small silhouette/face details. The tallest hair stays at unit height.
    {-.145f, .960f, -.090f, -.045f, 1.000f, .100f, .33f, .19f, .13f, 0},
    {.020f, .970f, -.065f, .130f, 1.000f, .095f, .36f, .21f, .14f, 0},
    {-.080f, .905f, .127f, .130f, .965f, .145f, .30f, .16f, .11f, 0}, // Fringe
    {-.085f, .890f, .136f, -.027f, .905f, .143f, .22f, .12f, .08f, 0}, // Brows
    {.027f, .890f, .136f, .085f, .905f, .143f, .22f, .12f, .08f, 0},
    {-.020f, .815f, .135f, .020f, .852f, .151f, .83f, .60f, .41f, 0}, // Nose
    {-.040f, .792f, .131f, .040f, .801f, .138f, .43f, .25f, .17f, 0}, // Mouth
    {.125f, .800f, -.005f, .149f, .880f, .075f, .75f, .51f, .33f, 0}, // Ears
    {-.149f, .800f, -.005f, -.125f, .880f, .075f, .75f, .51f, .33f, 0},

    // A broad belt and stepped leather sash read at the normal game camera.
    {-.172f, .350f, -.101f, .172f, .390f, .117f, .35f, .21f, .14f, 0}, // Belt
    {-.034f, .352f, .126f, .034f, .390f, .144f, .61f, .62f, .60f, 0}, // Buckle
    {.085f, .565f, .121f, .185f, .675f, .136f, .30f, .17f, .11f, 0}, // Sash
    {-.005f, .480f, .121f, .095f, .585f, .136f, .30f, .17f, .11f, 0},
    {-.095f, .395f, .121f, .005f, .500f, .136f, .30f, .17f, .11f, 0},

    // Details use the same arm bone as the base block, without stretching.
    {.219f, .357f, -.046f, .326f, .379f, .081f, .64f, .59f, .49f, 6}, // Fur cuffs
    {-.326f, .357f, -.046f, -.219f, .379f, .081f, .64f, .59f, .49f, 8},
    {.220f, .412f, -.045f, .325f, .429f, .080f, .48f, .12f, .10f, 6}, // Red bands
    {-.325f, .412f, -.045f, -.220f, .429f, .080f, .48f, .12f, .10f, 8},
    {.170f, .601f, .076f, .301f, .618f, .081f, .36f, .33f, .28f, 5}, // Simple shoulder tattoo
    {.177f, .537f, .076f, .194f, .608f, .081f, .36f, .33f, .28f, 5},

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
