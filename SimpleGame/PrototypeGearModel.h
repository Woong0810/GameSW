#pragma once

#include "BoxPlayerModel.h"
#include "PlayerAnimation.h"
#include "PlayerStats.h"

namespace PrototypeGearModel
{
inline size_t ModelIndex(PlayerStatus::EquipmentKind kind)
{
    using PlayerStatus::EquipmentKind;
    return kind == EquipmentKind::Mace ? 0 : kind == EquipmentKind::Hammer ? 1 :
           kind == EquipmentKind::Sword ? 3 : kind == EquipmentKind::Spear ? 4 : 2;
}
// Same +Y shaft / +X striking-head axes as axe.mesh. +Y points forward and
// 35 degrees above the ground in the palm, rather than straight up the arm.
inline PlayerAnimation::Matrix ToolRotation()
{
    const float c = std::cos(35.f * 3.14159265359f / 180.f);
    const float s = std::sin(35.f * 3.14159265359f / 180.f);
    return {0, -c, s, 0, 0, s, c, 0, -1, 0, 0, 0, 0, 0, 0, 1};
}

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
    else if (model == 3) // Steel sword, 1.45m overall, rigid grip and crossguard.
        parts = {
            {-.04f,-.22f,-.04f,.04f,.10f,.04f,.29f,.17f,.10f,0},
            {-.065f,-.27f,-.05f,.065f,-.20f,.05f,.55f,.59f,.64f,0},
            {-.22f,.08f,-.045f,.22f,.15f,.045f,.55f,.59f,.64f,0},
            {-.085f,.15f,-.028f,.085f,1.02f,.028f,.68f,.73f,.80f,0},
            {-.055f,1.02f,-.022f,.055f,1.12f,.022f,.76f,.80f,.86f,0},
            {-.025f,1.12f,-.016f,.025f,1.18f,.016f,.76f,.80f,.86f,0}
        };
    else if (model == 4) // 2.4m spear: wooden shaft, steel socket and pointed head.
        parts = {
            {-.035f,-.75f,-.035f,.035f,1.25f,.035f,.34f,.22f,.13f,0},
            {-.048f,-.10f,-.048f,.048f,.10f,.048f,.24f,.15f,.09f,0},
            {-.05f,1.18f,-.05f,.05f,1.30f,.05f,.52f,.57f,.63f,0},
            {-.10f,1.30f,-.028f,.10f,1.45f,.028f,.68f,.73f,.80f,0},
            {-.065f,1.45f,-.023f,.065f,1.56f,.023f,.76f,.80f,.86f,0},
            {-.025f,1.56f,-.016f,.025f,1.65f,.016f,.76f,.80f,.86f,0}
        };
    else // Shield, 84 triangles, 80cm wide / 100cm high. Palm is behind the plate.
        parts = {
            {-.40f,-.50f,.16f,.40f,.50f,.26f,.53f,.52f,.47f,0},
            {-.40f,.45f,.261f,.40f,.50f,.28f,.72f,.70f,.63f,0},
            {-.40f,-.50f,.261f,.40f,-.45f,.28f,.72f,.70f,.63f,0},
            {-.40f,-.45f,.261f,-.35f,.45f,.28f,.72f,.70f,.63f,0},
            {.35f,-.45f,.261f,.40f,.45f,.28f,.72f,.70f,.63f,0},
            {-.11f,-.11f,.261f,.11f,.11f,.30f,.78f,.77f,.72f,0},
            {-.025f,-.14f,-.015f,.025f,.14f,.16f,.25f,.16f,.10f,0}
        };
    const auto bodyVertices = BoxPlayerModel::Vertices(parts);
    std::vector<float> result;
    result.reserve(parts.size() * 36 * 9);
    for (size_t i = 0; i < bodyVertices.size(); i += 17)
        result.insert(result.end(), bodyVertices.begin() + i, bodyVertices.begin() + i + 9);
    return result;
}
}
