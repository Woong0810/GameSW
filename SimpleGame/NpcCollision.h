#pragma once
#include "Actor.h"
#include <vector>

struct NpcCollisionBody
{
    ActorId actor = 0;
    ActorVector position;
    float radius = .78f, height = 1.9f;
};

// Upright circles with vertical overlap, shared by player and NPC movement.
// A sweep checks the complete step, not just its destination.
class NpcCollision
{
public:
    static constexpr float Radius = .78f, Height = 1.9f;
    static ActorId Blocker(ActorId self, ActorVector from, ActorVector to, float radius, float height,
                           const std::vector<NpcCollisionBody> &bodies);
};
