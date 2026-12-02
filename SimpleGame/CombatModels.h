#pragma once
#include <array>
#include <cstddef>
#include "LabyrinthModels.generated.h"

namespace CombatModels
{
// Order matches CrystalCaveLayout::Monster and the existing procedural gear slots.
enum Id : size_t { Goblin, Gnome, Ghoul, BladeWolf, Mace, Hammer, IronShield, Sword, Spear, SteelShield, Count };
inline constexpr size_t MonsterCount = 4;
inline constexpr size_t TotalCount = Count + static_cast<size_t>(LabyrinthModels::Monster::Count);
inline constexpr Id LabyrinthId(LabyrinthModels::Monster monster)
{
    return static_cast<Id>(Count + static_cast<size_t>(monster));
}
inline constexpr std::array<const wchar_t *, Count> Files{
    L"goblin.mesh", L"gnome.mesh", L"ghoul.mesh", L"blade_wolf.mesh", L"steel_mace.mesh",
    L"steel_hammer.mesh", L"iron_shield.mesh", L"steel_sword.mesh", L"steel_spear.mesh", L"steel_shield.mesh"};

// CMV1 uses rigid pose pivots. LMV1 uses part-local positions and a rigid matrix slot.
struct Vertex
{
    std::array<float, 3> position;
    std::array<float, 4> color;
    std::array<float, 4> pivot; // xyz + pose group
    std::array<float, 3> parentPivot; // Wolf jaw follows the posed head.
};
static_assert(sizeof(Vertex) == 14 * sizeof(float));

struct Instance
{
    float x, y, z, scale, cosine, sine;
    std::array<float, 4> body; // lean, crouch, twist, stride pitch
    std::array<float, 4> arms; // left/right pitch, left/right roll
    std::array<float, 4> effects; // brightness, flash, recoil, jaw opening
    std::array<float, 3> hitAndWindup; // world hit direction x/z, windup tint
    std::array<float, 4> poseFrames{}; // Two frame indices, interpolation, rows per frame.
};
}
