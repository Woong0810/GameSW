#pragma once
#include <array>
#include <cstddef>
#include "LabyrinthModels.generated.h"

namespace CombatModels
{
// Order matches CrystalCaveLayout::Monster and the existing procedural gear slots.
enum Id : size_t { Goblin, Gnome, Ghoul, BladeWolf, Mace, Hammer, IronShield, Sword, Spear, SteelShield,
    HuntingBow, HuntingBowDrawn, CommonArrow, CrossbowBolt, ExplorerQuiver, ScoutCrossbow, ScoutCrossbowDrawn,
    ExplorerStaff, ArcaneHead, DivineHead, PoisonArrowFx, SpiritArrowFx, IceSpearFx, BladeStormFx, CorrosionFx,
    DivineHealFx, DivinePurifyFx, DivineWardFx, DivineReinforceFx, GhoulSummonFx, GnomeDecoy, Count };
inline constexpr size_t MonsterCount = 4;
inline constexpr size_t TotalCount = Count + static_cast<size_t>(LabyrinthModels::Monster::Count);
inline constexpr Id LabyrinthId(LabyrinthModels::Monster monster)
{
    return static_cast<Id>(Count + static_cast<size_t>(monster));
}
inline constexpr std::array<const wchar_t *, Count> Files{
    L"goblin.mesh", L"gnome.mesh", L"ghoul.mesh", L"blade_wolf.mesh", L"steel_mace.mesh",
    L"steel_hammer.mesh", L"iron_shield.mesh", L"steel_sword.mesh", L"steel_spear.mesh", L"steel_shield.mesh",
    L"hunting_bow.mesh", L"hunting_bow_drawn.mesh", L"common_arrow.mesh", L"crossbow_bolt.mesh", L"explorer_quiver.mesh",
    L"scout_crossbow.mesh", L"scout_crossbow_drawn.mesh", L"explorer_staff_base.mesh", L"staff_arcane_head.mesh",
    L"staff_divine_head.mesh", L"poison_arrow_fx.mesh", L"spirit_arrow_fx.mesh", L"ice_spear_fx.mesh",
    L"blade_storm_fx.mesh", L"corrosion_fx.mesh", L"divine_heal_fx.mesh", L"divine_purify_fx.mesh",
    L"divine_ward_fx.mesh", L"divine_reinforce_fx.mesh", L"ghoul_summon_fx.mesh", L"corrupted_gnome_decoy.mesh"};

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
