#pragma once

#include "BoxPlayerModel.h"

namespace PrototypeGearModel
{
// Metre-scale rigid test meshes. The grip is (0,0,0); no per-frame geometry generation.
inline std::vector<float> Vertices(size_t model)
{
    using BoxPlayerModel::Part;
    std::vector<Part> parts;
    if (model == 0) // Mace, 48 triangles.
        parts = {
            {-.045f,-.15f,-.045f,.045f,.62f,.045f,.32f,.20f,.13f,0},
            {-.13f,.52f,-.13f,.13f,.78f,.13f,.52f,.55f,.59f,0},
            {-.19f,.55f,-.05f,.19f,.75f,.05f,.65f,.67f,.70f,0},
            {-.05f,.55f,-.19f,.05f,.75f,.19f,.65f,.67f,.70f,0}
        };
    else if (model == 1) // Hammer, 48 triangles.
        parts = {
            {-.045f,-.15f,-.045f,.045f,.65f,.045f,.32f,.20f,.13f,0},
            {-.25f,.53f,-.11f,.25f,.77f,.11f,.53f,.56f,.59f,0},
            {-.27f,.51f,-.13f,-.21f,.79f,.13f,.68f,.70f,.73f,0},
            {.21f,.51f,-.13f,.27f,.79f,.13f,.68f,.70f,.73f,0}
        };
    else // Shield, 84 triangles, 80cm wide / 100cm high / 12cm deep.
        parts = {
            {-.40f,-.50f,-.04f,.40f,.50f,.06f,.53f,.52f,.47f,0},
            {-.40f,.45f,.061f,.40f,.50f,.08f,.72f,.70f,.63f,0},
            {-.40f,-.50f,.061f,.40f,-.45f,.08f,.72f,.70f,.63f,0},
            {-.40f,-.45f,.061f,-.35f,.45f,.08f,.72f,.70f,.63f,0},
            {.35f,-.45f,.061f,.40f,.45f,.08f,.72f,.70f,.63f,0},
            {-.11f,-.11f,.061f,.11f,.11f,.10f,.78f,.77f,.72f,0},
            {-.025f,-.14f,-.10f,.025f,.14f,-.04f,.25f,.16f,.10f,0}
        };
    const auto bodyVertices = BoxPlayerModel::Vertices(parts);
    std::vector<float> result;
    result.reserve(parts.size() * 36 * 9);
    for (size_t i = 0; i < bodyVertices.size(); i += 17)
        result.insert(result.end(), bodyVertices.begin() + i, bodyVertices.begin() + i + 9);
    return result;
}
}
