#pragma once
#include "Actor.h"
#include <array>
#include <cstddef>
#include <functional>
#include <vector>

enum class NpcRole
{
    Resident,
    Merchant,
    Porter
};

enum class NpcActivity
{
    Home,
    Work,
    Rest,
    Travelling,
    Unreachable
};

struct NpcSchedule
{
    int leaveHome = 7 * 60, leaveWork = 18 * 60, returnHome = 21 * 60;

    int Destination(double minutes) const;
};

struct NpcNavNode
{
    ActorVector position;
    std::vector<size_t> neighbors;
};

struct NpcState
{
    ActorId actor = 0;
    size_t block = 0, node = 0, routeCursor = 0;

    NpcRole role = NpcRole::Resident;
    NpcSchedule schedule;
    std::array<size_t, 3> places{}; // Home, work, rest: outdoor approach points.
    std::vector<size_t> route;

    ActorVector position;
    float yaw = 0, speed = 1.4f;

    float blockedFor = 0, repathAfter = 0, holdFor = 0, actionTime = 0, stride = 0;
    bool waiting = false, yielding = false, moving = false;

    int destination = -1;
    NpcActivity activity = NpcActivity::Home;
};

// Pure schedule/path logic. Rendering, actor ownership and city geometry stay outside.
class NpcSimulation
{
public:
    using EdgeClear = std::function<bool(ActorVector, ActorVector)>;
    static bool Plan(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination, const EdgeClear &clear = {});
    static bool PlanNode(NpcState &npc, const std::vector<NpcNavNode> &graph, size_t target,
                         const EdgeClear &clear = {});
    static void Advance(NpcState &npc, const std::vector<NpcNavNode> &graph, float seconds);
    static void Settle(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination);
};
