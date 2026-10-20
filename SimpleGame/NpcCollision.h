#pragma once
#include "Actor.h"
#include "CharacterDimensions.h"
#include <vector>
#include <cstdint>
#include <cstddef>
#include <unordered_map>

struct NpcCollisionBody
{
    ActorId actor = 0;
    ActorVector position;
    float radius = .24f, height = CharacterDimensions::ResidentHeight;
};

// Upright circles with vertical overlap, shared by player and NPC movement.
// A sweep checks the complete step, not just its destination.
class NpcCollision
{
public:
    static constexpr float Radius = .24f, NavigationRadius = .65f, PostRadius = .78f;
    static constexpr float PlacementRadius = .45f; // Visual post clearance, not the player's collision proxy.
    static constexpr float Height = CharacterDimensions::ResidentHeight;
    // Segment versus an inflated box in its own XZ axes; escape permits only decreasing penetration.
    static bool BoxClear(ActorVector from, ActorVector to, float halfWidth, float halfDepth,
                         bool allowEscape = false);
    static ActorId Blocker(ActorId self, ActorVector from, ActorVector to, float radius, float height,
                           const std::vector<NpcCollisionBody> &bodies);
};

// One body per 3 m cell; sweeps query only cells along their bounding box.
class NpcCollisionGrid
{
public:
    void Build(const std::vector<NpcCollisionBody> &bodies);
    void Update(ActorId actor, ActorVector position);
    ActorId Blocker(ActorId self, ActorVector from, ActorVector to, float radius, float height);
    // Nearest first, not hash-cell/insertion order: an overlapping body must not be hidden by the limit.
    std::vector<ActorId> Neighbors(ActorId self, ActorVector position, float range, size_t limit) const;
    const NpcCollisionBody *Find(ActorId actor) const;
    size_t Candidates() const { return m_candidates; }

private:
    static std::uint64_t Key(int x, int z);
    std::vector<NpcCollisionBody> m_bodies, m_scratch;
    std::unordered_map<ActorId, size_t> m_index;
    std::unordered_map<std::uint64_t, std::vector<size_t>> m_cells;
    float m_maxRadius = 0;
    mutable size_t m_candidates = 0;
};
