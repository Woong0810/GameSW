#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_map>

std::vector<NpcCollisionBody> PrototypeWorld::NpcBodies(bool includePlayer) const
{
    std::vector<NpcCollisionBody> bodies;
    bodies.reserve(m_npcs.size() + 1);
    for (const auto &npc : m_npcs)
    {
        const Actor *actor = m_sceneGraph.Find(npc.actor);
        if (!actor || !actor->Active() || npc.block >= m_worldChunks.size() || !m_worldChunks[npc.block].active)
            continue;
        const Actor *parent = m_sceneGraph.Find(actor->Parent());
        const auto transform = parent ? parent->WorldTransform() : ActorTransform{};
        const float radius = NpcOccupationIsStationary(npc.occupation) ? NpcCollision::PostRadius : NpcCollision::Radius;
        bodies.push_back({npc.actor, transform.Apply(npc.position), radius * transform.scale,
                          NpcHeight(npc.appearance) * transform.scale});
    }
    if (includePlayer)
    {
        const Actor *player = m_sceneGraph.Find(m_playerActor);
        if (player && player->Active())
            bodies.push_back({m_playerActor, {m_player.x, m_player.y, m_player.z},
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

bool PrototypeWorld::NpcStreetClear(const NpcState &npc, ActorVector from, ActorVector to) const
{
    const auto &block = m_npcBlocks[npc.block];
    const auto &chunk = m_worldChunks[npc.block];
    const auto *actor = m_sceneGraph.Find(npc.actor);
    const auto *parent = actor ? m_sceneGraph.Find(actor->Parent()) : nullptr;
    const auto transform = parent ? parent->WorldTransform() : ActorTransform{};
    const float radius = NpcCollision::Radius * transform.scale;
    const int samples = (std::max)(1, static_cast<int>(std::ceil(std::hypot(to.x - from.x, to.z - from.z) / .15f)));
    for (int sample = 0; sample <= samples; ++sample)
    {
        const float t = static_cast<float>(sample) / samples;
        const ActorVector p = {from.x + (to.x - from.x) * t, from.y, from.z + (to.z - from.z) * t};
        if (!Inside(block.boundary, p.x, p.z))
            return false;
        bool onRoad = false;
        for (const auto &road : block.roads)
        {
            const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, length2 = dx * dx + dz * dz;
            const float along = length2 > .0001f
                ? (std::clamp)(((p.x - road.a.x) * dx + (p.z - road.a.z) * dz) / length2, 0.f, 1.f) : 0;
            if (std::hypot(p.x - road.a.x - dx * along, p.z - road.a.z - dz * along) <=
                road.width * .5f - NpcCollision::Radius - .05f)
            {
                onRoad = true;
                break;
            }
        }
        if (!onRoad)
            return false;
        const auto world = transform.Apply(p);
        // Only used for short avoidance steps/social sight checks, not every normal path step.
        for (size_t i = chunk.obstacleBegin; i < chunk.obstacleEnd; ++i)
        {
            const auto &obstacle = m_obstacles[i];
            if (!obstacle.enabled || world.y >= obstacle.base.y + obstacle.height ||
                world.y + NpcHeight(npc.appearance) * transform.scale <= obstacle.base.y)
                continue;
            const float dx = world.x - obstacle.base.x, dz = world.z - obstacle.base.z;
            if (std::abs(dx) + std::abs(dz) > obstacle.width + obstacle.depth + 2 * transform.scale)
                continue;
            const float c = std::cos(obstacle.angle), s = std::sin(obstacle.angle);
            if (std::abs(dx * c + dz * s) < obstacle.width * .5f + radius + .03f * transform.scale &&
                std::abs(-dx * s + dz * c) < obstacle.depth * .5f + radius + .03f * transform.scale)
                return false;
        }
    }
    return true;
}

void PrototypeWorld::UpdateNpcs(float dt)
{
    const auto start = std::chrono::steady_clock::now();
    m_npcPathSearches = m_npcSocialChecks = m_npcDecisions = 0;
    if (!m_npcPaused)
        m_gameMinutes += dt * 2.0;
    m_npcCollisionGrid.Build(NpcBodies(true)); // O(active population), never an all-pairs pass.
    std::unordered_map<ActorId, size_t> indices;
    indices.reserve(m_npcs.size());
    size_t chatting = 0;
    for (size_t i = 0; i < m_npcs.size(); ++i)
    {
        indices.emplace(m_npcs[i].actor, i);
        if (m_npcs[i].socialPartner && m_worldChunks[m_npcs[i].block].active)
            ++chatting;
    }
    int searches = NpcCrowd::PathBudget, decisions = NpcCrowd::DecisionBudget;
    int socialChecks = NpcCrowd::SocialBudget, steerChecks = 24, reroutes = 1;
    const auto endConversation = [&](NpcState &npc) {
        const auto partner = indices.find(npc.socialPartner);
        if (partner != indices.end() && m_npcs[partner->second].socialPartner == npc.actor)
            NpcSimulation::EndChat(m_npcs[partner->second]);
        if (npc.socialPartner)
            chatting = chatting >= 2 ? chatting - 2 : 0;
        NpcSimulation::EndChat(npc);
    };

    for (size_t ordinal = 0; ordinal < m_npcs.size(); ++ordinal)
    {
        const size_t index = (m_npcUpdateCursor + ordinal) % m_npcs.size();
        auto &npc = m_npcs[index];
        const auto *actor = m_sceneGraph.Find(npc.actor);
        if (!actor || !actor->Active() || npc.block >= m_npcBlocks.size() || !m_worldChunks[npc.block].active)
            continue; // Offscreen inactive parcels freeze in place: no searches, chats or teleports.
        if (npc.actor == m_dialogueNpc)
        {
            if (npc.socialPartner)
                endConversation(npc);
            npc.moving = false;
            continue;
        }
        if (m_npcPaused)
            continue;
        if (NpcOccupationIsStationary(npc.occupation))
        {
            npc.moving = false;
            npc.actionTime += dt;
            continue;
        }
        const auto *parent = m_sceneGraph.Find(actor->Parent());
        const auto transform = parent ? parent->WorldTransform() : ActorTransform{};
        const auto world = transform.Apply(npc.position);
        const bool distant = std::hypot(world.x - m_player.x, world.z - m_player.z) > 75 &&
                             std::hypot(world.x - m_cameraX, world.z - m_cameraZ) > 75;
        npc.coarseTime += dt;
        if (distant && npc.coarseTime < .25f)
            continue; // Far visible crowds use 4 Hz simulation; near crowds keep frame-rate motion.
        const float seconds = (std::min)(npc.coarseTime, distant ? .25f : .1f);
        npc.coarseTime = 0;
        auto &block = m_npcBlocks[npc.block];
        const auto &graph = block.graph;
        const auto clear = [&](ActorVector from, ActorVector to) {
            return !m_npcCollisionGrid.Blocker(npc.actor, transform.Apply(from), transform.Apply(to),
                                               NpcCollision::Radius * transform.scale,
                                               NpcHeight(npc.appearance) * transform.scale);
        };
        npc.moving = false;
        npc.actionTime += seconds;
        npc.socialAfter = (std::max)(0.f, npc.socialAfter - seconds);
        npc.decisionAfter = (std::max)(0.f, npc.decisionAfter - seconds);
        npc.repathAfter = (std::max)(0.f, npc.repathAfter - seconds);

        if (npc.socialPartner)
        {
            npc.holdFor -= seconds;
            const auto *partner = m_npcCollisionGrid.Find(npc.socialPartner);
            if (npc.holdFor <= 0 || !partner || npc.socialPartner == m_dialogueNpc ||
                std::hypot(world.x - partner->position.x, world.z - partner->position.z) > 2.8f)
                endConversation(npc);
        }
        if (npc.activity != NpcActivity::Travelling && npc.activity != NpcActivity::Chatting &&
            npc.decisionAfter <= 0 && searches > 0 && decisions > 0)
        {
            --decisions;
            ++m_npcDecisions;
            const auto previousVisit = npc.visiting;
            const auto previousFacing = npc.visitFacing;
            const size_t target = NpcSimulation::ChooseStreetGoal(npc, graph, block.streets, block.visits);
            npc.decisionAfter = .3f; // Retry timers are staggered; never search repeatedly within one frame.
            if (target < graph.size() && clear(graph[target].position, graph[target].position))
            {
                --searches;
                ++m_npcPathSearches;
                npc.previousGoal = npc.goalNode;
                npc.goalNode = target;
                npc.waiting = false; // Preserve static avoidance checks until a detour rejoins its path.
                if (!NpcSimulation::PlanNode(npc, graph, target))
                    npc.decisionAfter = 1.f;
            }
            else
            {
                npc.visiting = previousVisit;
                npc.visitFacing = previousFacing;
            }
        }
        if (npc.activity == NpcActivity::Travelling)
        {
            const auto before = npc.position;
            const auto node = npc.node, cursor = npc.routeCursor;
            const float yaw = npc.yaw;
            NpcSimulation::Advance(npc, graph, seconds);
            const auto intended = npc.position;
            const bool blocked = !clear(before, intended) || (npc.yielding && !NpcStreetClear(npc, before, intended));
            if (!blocked)
            {
                npc.waiting = false;
                npc.blockedFor = 0;
                if (npc.node != node)
                    npc.yielding = false;
                if (npc.activity != NpcActivity::Travelling)
                {
                    npc.decisionAfter = NpcSimulation::VisitDuration(npc);
                    npc.yielding = false;
                    if (npc.visiting != NpcWorkplace::PublicSpace)
                        npc.yaw = -std::atan2(npc.visitFacing.x - npc.position.x, npc.visitFacing.z - npc.position.z);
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
                npc.blockedFor += seconds;
                const float dx = intended.x - before.x, dz = intended.z - before.z;
                const float length = std::hypot(dx, dz);
                const float fx = length > .0001f ? dx / length : -std::sin(yaw);
                const float fz = length > .0001f ? dz / length : std::cos(yaw);
                for (float side : {1.f, -1.f})
                {
                    if (steerChecks <= 0)
                        break;
                    --steerChecks;
                    const float step = npc.speed * seconds;
                    const ActorVector dodge = {before.x + (fz * side * .94f + fx * .34f) * step, before.y,
                                                before.z + (-fx * side * .94f + fz * .34f) * step};
                    if (clear(before, dodge) && NpcStreetClear(npc, before, dodge))
                    {
                        npc.position = dodge;
                        npc.yaw = -std::atan2(dodge.x - before.x, dodge.z - before.z);
                        npc.yielding = true;
                        npc.waiting = false;
                        break;
                    }
                }
                if (npc.blockedFor > 1 && npc.repathAfter <= 0 && searches > 0 && reroutes > 0)
                {
                    --reroutes;
                    --searches;
                    ++m_npcPathSearches;
                    npc.repathAfter = 1.f + (npc.actor % 5) * .1f;
                    // Route around occupied edges, with a global per-frame search cap.
                    NpcSimulation::PlanNode(npc, graph, npc.goalNode, clear);
                }
                if (npc.blockedFor > 3 || npc.activity == NpcActivity::Unreachable)
                {
                    // Drop the blocked errand and choose a different direction, never wait indefinitely.
                    npc.previousGoal = npc.goalNode;
                    npc.activity = NpcActivity::Rest;
                    npc.visiting = NpcWorkplace::PublicSpace;
                    npc.socialAfter = (std::max)(npc.socialAfter, 3.f); // Clear a jam before starting a chat.
                    npc.route.clear();
                    npc.decisionAfter = .15f + (npc.actor % 5) * .05f;
                    npc.blockedFor = 0;
                    npc.waiting = false;
                }
            }
            const float distance = std::hypot(npc.position.x - before.x, npc.position.z - before.z);
            npc.moving = distance > .0001f;
            npc.stride += distance * 5;
        }

        if (!distant && chatting < 2 * NpcCrowd::SocialPairLimit && socialChecks > 0 && NpcSimulation::CanChat(npc))
        {
            --socialChecks;
            ++m_npcSocialChecks;
            const unsigned chance = npc.personality == NpcPersonality::Sociable ? 75u :
                                    npc.personality == NpcPersonality::Reserved ? 15u : 40u;
            if (NpcSimulation::Random(npc) % 100 < chance)
                for (ActorId candidate : m_npcCollisionGrid.Neighbors(npc.actor, transform.Apply(npc.position), 2.2f, 8))
                {
                    const auto found = indices.find(candidate);
                    if (found == indices.end() || candidate == m_dialogueNpc)
                        continue;
                    auto &partner = m_npcs[found->second];
                    if (partner.block != npc.block || !NpcSimulation::CanChat(partner) ||
                        !NpcStreetClear(npc, npc.position, partner.position))
                        continue;
                    if (NpcSimulation::BeginChat(npc, partner))
                    {
                        chatting += 2;
                        m_sceneGraph.SetLocalTransform(partner.actor, {partner.position, partner.yaw, 1});
                        break;
                    }
                }
            if (!npc.socialPartner)
                npc.socialAfter = 5.f + NpcSimulation::Random(npc) % 10;
        }

        m_sceneGraph.SetLocalTransform(npc.actor, {npc.position, npc.yaw, 1});
        m_npcCollisionGrid.Update(npc.actor, transform.Apply(npc.position));
    }
    if (!m_npcs.empty())
        m_npcUpdateCursor = (m_npcUpdateCursor + 1) % m_npcs.size(); // Fair access to bounded decision budgets.
    m_sceneGraph.Update();
    m_npcUpdateMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
}
