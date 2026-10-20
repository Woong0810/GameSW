#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

std::vector<NpcCollisionBody> PrototypeWorld::NpcBodies(bool includePlayer) const
{
    std::vector<NpcCollisionBody> bodies;
    bodies.reserve(m_npcs.size() + 1);

    for (const auto &npc : m_npcs)
    {
        const Actor *actor = m_sceneGraph.Find(npc.actor);

        if (!actor || !actor->Active())
            continue;

        const Actor *parent = m_sceneGraph.Find(actor->Parent());
        const auto transform = parent ? parent->WorldTransform() : ActorTransform{};
        bodies.push_back({npc.actor, transform.Apply(npc.position), NpcCollision::Radius * transform.scale,
                          NpcHeight(npc.appearance) * transform.scale});
    }

    if (includePlayer)
    {
        const Actor *player = m_sceneGraph.Find(m_playerActor);

        if (player && player->Active())
            bodies.push_back({m_playerActor,
                              {m_player.x, m_player.y, m_player.z},
                              CharacterDimensions::PlayerRadius * player->WorldTransform().scale,
                              CharacterDimensions::PlayerHeight * player->WorldTransform().scale});
    }

    return bodies;
}

bool PrototypeWorld::NpcPlayerClear(V from, V to, float radius, float height) const
{
    return !NpcCollision::Blocker(m_playerActor, {from.x, from.y, from.z}, {to.x, to.y, to.z}, radius, height,
                                  NpcBodies(false));
}

void PrototypeWorld::UpdateNpcs(float dt)
{
    if (!m_npcPaused)
        m_gameMinutes += dt * 2.0;
    auto bodies = NpcBodies(true);
    std::vector<size_t> order(m_npcs.size());
    std::iota(order.begin(), order.end(), size_t{0});

    // Longest-waiting pedestrians receive the next movement opportunity first.
    std::stable_sort(order.begin(), order.end(),
                     [&](size_t a, size_t b) { return m_npcs[a].blockedFor > m_npcs[b].blockedFor; });
    int searchBudget = 2; // Bound expensive re-routing during crowd congestion.
    for (size_t index : order)
    {
        auto &npc = m_npcs[index];
        const auto *actor = m_sceneGraph.Find(npc.actor);

        if (!actor || !actor->Active() || npc.block >= m_npcBlocks.size())
            continue;

        if (npc.actor == m_dialogueNpc)
        {
            npc.moving = false;
            continue; // Only the conversation partner pauses; the city keeps its schedule.
        }

        if (NpcOccupationIsStationary(npc.occupation))
        {
            npc.moving = false;
            if (!m_npcPaused)
                npc.actionTime += dt; // Optional in-place work pose, never a route or offscreen relocation.
            continue;
        }

        const auto *parent = m_sceneGraph.Find(actor->Parent());
        const auto transform = parent ? parent->WorldTransform() : ActorTransform{};
        const auto &graph = m_npcBlocks[npc.block].graph;
        const int destination = NpcSimulation::Destination(npc, m_gameMinutes);
        const auto clear = [&](ActorVector from, ActorVector to) {
            return !NpcCollision::Blocker(npc.actor, transform.Apply(from), transform.Apply(to),
                                          NpcCollision::Radius * transform.scale,
                                          NpcHeight(npc.appearance) * transform.scale, bodies);
        };

        if (m_npcPaused)
            continue; // Freeze movement, waiting timers and poses together.
        npc.moving = false;
        npc.actionTime += dt;
        npc.repathAfter = (std::max)(0.f, npc.repathAfter - dt);

        if (!m_worldChunks[npc.block].active)
        {
            if (npc.destination != destination || npc.activity == NpcActivity::Travelling || npc.yielding)
            {
                // Abstract simulation may relocate, but never onto another body.
                const auto target = graph[npc.places[destination]].position;

                if (clear(target, target))
                    NpcSimulation::Settle(npc, graph, destination);
            }
        }
        else
        {
            if (npc.destination != destination)
            {
                npc.waiting = npc.yielding = false;
                npc.holdFor = npc.blockedFor = 0;
                NpcSimulation::Plan(npc, graph, destination);
            }

            if (npc.yielding && npc.activity != NpcActivity::Travelling)
            {
                npc.holdFor -= dt;
                npc.waiting = true;

                if (npc.holdFor <= 0)
                {
                    npc.yielding = false;
                    npc.waiting = false;
                    NpcSimulation::Plan(npc, graph, destination);
                }
            }

            if (npc.activity == NpcActivity::Travelling)
            {
                // Save only advancing fields; do not copy every route every frame.
                const auto before = npc.position;
                const auto node = npc.node, cursor = npc.routeCursor;
                const float yaw = npc.yaw;
                NpcSimulation::Advance(npc, graph, dt);
                const ActorId blocker = NpcCollision::Blocker(
                    npc.actor, transform.Apply(before), transform.Apply(npc.position),
                    NpcCollision::Radius * transform.scale, NpcHeight(npc.appearance) * transform.scale, bodies);

                if (!blocker)
                {
                    const float distance = std::hypot(npc.position.x - before.x, npc.position.z - before.z);
                    npc.moving = distance > .0001f;
                    npc.stride += distance * 5;
                    npc.waiting = false;
                    npc.blockedFor = 0;

                    if (npc.yielding && npc.activity != NpcActivity::Travelling)
                    {
                        npc.holdFor = 1.5f;
                        npc.waiting = true;
                    }
                }
                else
                {
                    npc.position = before;
                    npc.node = node;
                    npc.routeCursor = cursor;
                    npc.yaw = yaw;
                    npc.activity = NpcActivity::Travelling;
                    npc.waiting = true;
                    npc.blockedFor += dt;

                    if (npc.blockedFor > .6f && npc.repathAfter <= 0 && searchBudget > 0)
                    {
                        --searchBudget;
                        npc.repathAfter = 1.5f + static_cast<float>(npc.actor % 5) * .1f;
                        NpcState alternative = npc;

                        if (NpcSimulation::Plan(alternative, graph, destination, clear))
                        {
                            npc.route = std::move(alternative.route);
                            npc.routeCursor = 0;
                            npc.yielding = false;
                        }
                        else if (blocker == m_playerActor || npc.actor > blocker)
                        {
                            // One of a facing pair steps aside; the other keeps its path.
                            // Every candidate is a prevalidated graph edge, never free space.
                            size_t best = graph.size();
                            float score = -1;
                            const auto blocked =
                                std::find_if(bodies.begin(), bodies.end(),
                                             [&](const NpcCollisionBody &b) { return b.actor == blocker; });

                            for (size_t next : graph[npc.node].neighbors)
                            {
                                const auto target = graph[next].position;

                                if (!clear(target, target) || !clear(npc.position, graph[npc.node].position) ||
                                    !clear(graph[npc.node].position, target))
                                    continue;

                                const auto world = transform.Apply(target);
                                const float gap = blocked == bodies.end() ? 0
                                                                          : std::hypot(world.x - blocked->position.x,
                                                                                       world.z - blocked->position.z);

                                if (gap > score)
                                {
                                    score = gap;
                                    best = next;
                                }
                            }

                            if (best != graph.size())
                            {
                                // Both legs were checked above; no second graph search is needed.
                                npc.route = {npc.node, best};
                                npc.routeCursor = 0;
                                npc.yielding = true;
                            }
                        }
                    }
                }
            }
        }

        m_sceneGraph.SetLocalTransform(npc.actor, {npc.position, npc.yaw, 1});

        // Later NPCs see accepted positions, preventing two simultaneous moves into one place.
        for (auto &body : bodies)
            if (body.actor == npc.actor)
            {
                body.position = transform.Apply(npc.position);
                break;
            }
    }

    m_sceneGraph.Update();
}
