#include "stdafx.h"
#include "NpcSimulation.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <functional>

int NpcSchedule::Destination(double minutes) const
{
    const int time = static_cast<int>(std::fmod((std::max)(0.0, minutes), 1440.0));

    if (time < leaveHome || time >= returnHome)
        return 0;

    return time < leaveWork ? 1 : 2;
}

bool NpcSimulation::Plan(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination, const EdgeClear &clear)
{
    npc.destination = destination;

    if (destination < 0 || destination > 2)
    {
        npc.activity = NpcActivity::Unreachable;
        return false;
    }

    return PlanNode(npc, graph, npc.places[destination], clear);
}

bool NpcSimulation::PlanNode(NpcState &npc, const std::vector<NpcNavNode> &graph, size_t target, const EdgeClear &clear)
{
    if (npc.node >= graph.size() || target >= graph.size() || (clear && !clear(npc.position, graph[npc.node].position)))
    {
        npc.activity = NpcActivity::Unreachable;
        return false;
    }

    const size_t missing = graph.size();
    std::vector<float> distance(graph.size(), (std::numeric_limits<float>::max)());
    std::vector<size_t> parent(graph.size(), missing);
    using Entry = std::pair<float, size_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    distance[npc.node] = 0;
    open.push({0, npc.node});

    while (!open.empty())
    {
        const auto current = open.top();
        open.pop();

        if (current.first > distance[current.second])
            continue;

        if (current.second == target)
            break;

        const auto a = graph[current.second].position;

        for (size_t next : graph[current.second].neighbors)
        {
            if (next >= graph.size())
                continue;

            const auto b = graph[next].position;

            if (clear && !clear(a, b))
                continue;

            const float cost = current.first + std::hypot(a.x - b.x, a.z - b.z);

            if (cost >= distance[next])
                continue;

            distance[next] = cost;
            parent[next] = current.second;
            open.push({cost, next});
        }
    }

    if (target != npc.node && parent[target] == missing)
    {
        npc.activity = NpcActivity::Unreachable;
        return false;
    }

    npc.route.clear();
    npc.routeCursor = 0;

    for (size_t node = target; node != npc.node; node = parent[node])
        npc.route.push_back(node);

    // Return to the current edge's start before taking a newly planned route.
    npc.route.push_back(npc.node);
    std::reverse(npc.route.begin(), npc.route.end());
    npc.activity = NpcActivity::Travelling;
    return true;
}

void NpcSimulation::Advance(NpcState &npc, const std::vector<NpcNavNode> &graph, float seconds)
{
    if (npc.activity != NpcActivity::Travelling)
        return;

    float budget = (std::max)(0.f, seconds) * npc.speed;

    while (npc.routeCursor < npc.route.size())
    {
        const size_t next = npc.route[npc.routeCursor];

        if (next >= graph.size())
        {
            npc.activity = NpcActivity::Unreachable;
            return;
        }

        const auto target = graph[next].position;
        const float dx = target.x - npc.position.x, dz = target.z - npc.position.z, length = std::hypot(dx, dz);

        if (length > .0001f)
            npc.yaw = -std::atan2(dx, dz);

        if (length <= budget + .0001f)
        {
            npc.position = target;
            npc.node = next;
            ++npc.routeCursor;
            budget = (std::max)(0.f, budget - length);
        }
        else
        {
            npc.position.x += dx * budget / length;
            npc.position.z += dz * budget / length;
            break;
        }
    }

    if (npc.routeCursor == npc.route.size())
        npc.activity = npc.destination == 0   ? NpcActivity::Home
                       : npc.destination == 1 ? NpcActivity::Work
                                              : NpcActivity::Rest;
}

void NpcSimulation::Settle(NpcState &npc, const std::vector<NpcNavNode> &graph, int destination)
{
    if (destination < 0 || destination > 2 || npc.places[destination] >= graph.size())
        return;

    npc.node = npc.places[destination];
    npc.position = graph[npc.node].position;
    npc.destination = destination;
    npc.route.clear();
    npc.routeCursor = 0;
    npc.blockedFor = npc.repathAfter = npc.holdFor = 0;
    npc.waiting = npc.yielding = npc.moving = false;
    npc.activity = destination == 0 ? NpcActivity::Home : destination == 1 ? NpcActivity::Work : NpcActivity::Rest;
}
