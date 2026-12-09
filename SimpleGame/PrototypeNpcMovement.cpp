#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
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

bool PrototypeWorld::NpcStreetClear(const NpcState &npc, ActorVector from, ActorVector to, bool allowEscape) const
{
    const auto &block = m_npcBlocks[npc.block];
    const auto *actor = m_sceneGraph.Find(npc.actor);
    const auto *parent = actor ? m_sceneGraph.Find(actor->Parent()) : nullptr;
    const auto transform = parent ? parent->WorldTransform() : ActorTransform{};
    const float radius = NpcCollision::Radius * transform.scale;
    const int samples = (std::max)(1, static_cast<int>(std::ceil(std::hypot(to.x - from.x, to.z - from.z) / .15f)));
    float previousOutside = 0;
    for (int sample = 0; sample <= samples; ++sample)
    {
        const float t = static_cast<float>(sample) / samples;
        const ActorVector p = {from.x + (to.x - from.x) * t, from.y, from.z + (to.z - from.z) * t};
        if (!Inside(block.boundary, p.x, p.z))
            return false;
        bool onRoad = false;
        for (const auto &area : block.paving)
            if (area.Contains(p, 0))
            {
                onRoad = true;
                break;
            }
        for (const auto &road : block.roads)
        {
            if (onRoad)
                break;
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
        {
            if (!allowEscape || (sample > 0 && previousOutside <= 0))
                return false;
            // Legacy unchecked lane motion may already be just outside the walkable union.
            // Only continuous progress back toward it is allowed; never leave a valid surface.
            float outside = 1.e30f;
            for (const auto &area : block.paving)
                outside = (std::min)(outside, area.OutsideDistance(p));
            for (const auto &road : block.roads)
            {
                const float width = road.width * .5f - NpcCollision::Radius - .05f;
                if (width < 0) continue;
                const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z, length2 = dx * dx + dz * dz;
                const float along = length2 > .0001f
                    ? (std::clamp)(((p.x - road.a.x) * dx + (p.z - road.a.z) * dz) / length2, 0.f, 1.f) : 0;
                outside = (std::min)(outside, (std::max)(0.f,
                    std::hypot(p.x - road.a.x - dx * along, p.z - road.a.z - dz * along) - width));
            }
            if (outside >= 1.e29f || (sample > 0 && outside >= previousOutside - .000001f))
                return false;
            previousOutside = outside;
        }
        else
            previousOutside = 0;
    }
    return NpcBlockSegmentClear(npc.block,transform.Apply(from),transform.Apply(to),
        radius+.03f*transform.scale,NpcHeight(npc.appearance)*transform.scale,allowEscape);
}

bool PrototypeWorld::NpcBlockSegmentClear(size_t block, ActorVector a, ActorVector b,
                                           float margin, float height, bool allowEscape) const
{
    const auto &chunk = m_worldChunks[block];
    // One analytic sweep per nearby obstacle, not a full obstacle scan for every .15 m sample.
    // Thin props and corner crossings cannot slip between sample points.
    for (size_t i = chunk.obstacleBegin; i < chunk.obstacleEnd; ++i)
    {
        const auto &obstacle = m_obstacles[i];
        if (!obstacle.enabled || (std::min)(a.y, b.y) >= obstacle.base.y + obstacle.height ||
            (std::max)(a.y, b.y) + height <= obstacle.base.y)
            continue;
        const float reach = (obstacle.width + obstacle.depth) * .5f + 2 * margin;
        if ((std::min)(a.x, b.x) >= obstacle.base.x + reach ||
            (std::max)(a.x, b.x) <= obstacle.base.x - reach ||
            (std::min)(a.z, b.z) >= obstacle.base.z + reach ||
            (std::max)(a.z, b.z) <= obstacle.base.z - reach)
            continue;
        const float c = std::cos(obstacle.angle), s = std::sin(obstacle.angle);
        const auto local = [&](ActorVector p) {
            const float dx = p.x - obstacle.base.x, dz = p.z - obstacle.base.z;
            return ActorVector{dx * c + dz * s, 0, -dx * s + dz * c};
        };
        if (!NpcCollision::BoxClear(local(a), local(b), obstacle.width * .5f + margin,
                                    obstacle.depth * .5f + margin, allowEscape))
            return false;
    }
    return true;
}

void PrototypeWorld::UpdateNpcs(float dt)
{
    const auto start = std::chrono::steady_clock::now();
    m_npcPathSearches = m_npcSocialChecks = m_npcDecisions = 0;
    if (!m_npcPaused)
        m_gameMinutes += dt * 2.0 * ClockRates[m_cityClockSetting];
    m_npcCollisionGrid.Build(NpcBodies(true)); // Proximity for soft avoidance/social events only.
    std::vector<NpcCollisionBody> playerBody;
    if (const auto *player = m_npcCollisionGrid.Find(m_playerActor))
        playerBody.push_back(*player);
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
    int socialChecks = NpcCrowd::SocialBudget, avoidanceChecks = NpcCrowd::AvoidanceBudget;
    int newsChecks = 2;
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
        const auto *parent = m_sceneGraph.Find(actor->Parent());
        const auto transform = parent ? parent->WorldTransform() : ActorTransform{};
        const auto world = transform.Apply(npc.position);
        if (newsChecks > 0 && !npc.socialPartner && m_monitorClock >= npc.playerNewsAfter &&
            m_npcSocial.HasPlayerNewsToShare(npc,m_monitorClock))
        {
            --newsChecks;
            npc.playerNewsAfter = m_monitorClock + 3. + static_cast<double>(npc.identity % 5u)*.25;
            for (const ActorId candidate : m_npcCollisionGrid.Neighbors(npc.actor,world,7.f,8))
            {
                const auto found = indices.find(candidate);
                if (found == indices.end() || candidate == m_dialogueNpc) continue;
                auto &listener = m_npcs[found->second];
                const auto *body = m_npcCollisionGrid.Find(candidate);
                if (!listener.autonomous || listener.socialPartner || !body ||
                    std::abs(world.y-body->position.y) >= 1.6f) continue;
                auto from = world, to = body->position;
                from.y += 1.15f;
                to.y += 1.15f;
                if (!NpcBlockSegmentClear(npc.block,from,to,0,.01f) ||
                    (listener.block != npc.block && !NpcBlockSegmentClear(listener.block,from,to,0,.01f))) continue;
                if (m_npcSocial.Share(npc,listener,m_worldChunks[npc.block].district,static_cast<int>(m_worldChunks[npc.block].lot+1),
                                      m_monitorClock,true))
                {
                    listener.playerNewsAfter = (std::max)(listener.playerNewsAfter,m_monitorClock + 1.5);
                    break;
                }
            }
        }
        if (NpcOccupationIsStationary(npc.occupation))
        {
            npc.moving = false;
            npc.actionTime += dt;
            continue;
        }
        npc.speed=StudyNpcSpeed/(std::max)(.001f,transform.scale);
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
            return !NpcCollision::Blocker(npc.actor, transform.Apply(from), transform.Apply(to),
                                          NpcCollision::Radius * transform.scale,
                                          NpcHeight(npc.appearance) * transform.scale, playerBody);
        };
        npc.moving = false;
        npc.actionTime += seconds;
        npc.socialAfter = (std::max)(0.f, npc.socialAfter - seconds);
        npc.decisionAfter = (std::max)(0.f, npc.decisionAfter - seconds);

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
            if (target < graph.size())
            {
                --searches;
                ++m_npcPathSearches;
                npc.previousGoal = npc.goalNode;
                npc.goalNode = target;
                npc.waiting = false;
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
            npc.avoidanceAfter -= seconds;
            if (npc.avoidanceAfter <= 0 && avoidanceChecks > 0)
            {
                --avoidanceChecks;
                npc.avoidanceAfter = .12f + (npc.actor % 4) * .02f;
                npc.avoidanceCount = 0;
                for (ActorId other : m_npcCollisionGrid.Neighbors(npc.actor, world, 3.4f * transform.scale,
                                                                 NpcCrowd::AvoidanceNeighbors))
                    npc.avoidanceNeighbors[npc.avoidanceCount++] = other;
            }
            const auto forward = NpcSimulation::RouteDirection(npc, graph);
            std::array<NpcAvoidanceNeighbor, NpcCrowd::AvoidanceNeighbors> neighbors{};
            size_t neighborCount = 0;
            for (size_t n = 0; n < npc.avoidanceCount; ++n)
            {
                const ActorId id = npc.avoidanceNeighbors[n];
                const auto *body = m_npcCollisionGrid.Find(id);
                if (!body || world.y >= body->position.y + body->height ||
                    world.y + NpcHeight(npc.appearance) * transform.scale <= body->position.y)
                    continue;
                const auto local = transform.Inverse(body->position);
                ActorVector velocity{};
                float radius = body->radius / transform.scale;
                const auto found = indices.find(id);
                if (found != indices.end())
                {
                    const auto &other = m_npcs[found->second];
                    const auto *otherActor = m_sceneGraph.Find(id);
                    const auto *otherParent = otherActor ? m_sceneGraph.Find(otherActor->Parent()) : nullptr;
                    const auto otherTransform = otherParent ? otherParent->WorldTransform() : ActorTransform{};
                    radius = NpcSimulation::PersonalRadius(other.appearance) * otherTransform.scale / transform.scale;
                    if (other.actor != m_dialogueNpc && !other.waiting)
                    {
                        const auto direction = NpcSimulation::RouteDirection(other, m_npcBlocks[other.block].graph);
                        const auto tip = otherTransform.Apply({other.position.x + direction.x * other.speed, other.position.y,
                                                               other.position.z + direction.z * other.speed});
                        const auto endpoint = transform.Inverse(tip);
                        velocity = {endpoint.x - local.x, 0, endpoint.z - local.z};
                    }
                }
                neighbors[neighborCount++] = {id, {local.x - npc.position.x, 0, local.z - npc.position.z},
                                               velocity, radius};
            }
            npc.avoidanceTarget = NpcSimulation::CrowdOffset(npc.actor, forward, npc.speed,
                NpcSimulation::PersonalRadius(npc.appearance), npc.avoidance, npc.avoidanceTarget,
                neighbors.data(), neighborCount);
            const auto before = npc.position;
            bool playerBlocked = false;
            NpcSimulation::AdvanceStreet(npc, graph, seconds, [&](ActorVector a, ActorVector b) {
                if (!NpcStreetClear(npc, a, b, true))
                    return false;
                if (!clear(a, b))
                {
                    playerBlocked = true;
                    return false;
                }
                return true;
            });
            npc.yielding = std::abs(npc.avoidance) > .02f;
            npc.waiting = playerBlocked && std::hypot(npc.position.x - before.x, npc.position.z - before.z) < .0001f;
            if (npc.activity != NpcActivity::Travelling)
            {
                npc.decisionAfter = NpcSimulation::VisitDuration(npc);
                if (npc.activity == NpcActivity::Browsing)
                    m_npcSocial.Visit(npc, m_worldChunks[npc.block].district,
                        static_cast<int>(m_worldChunks[npc.block].lot + 1), m_monitorClock);
                npc.yielding = false;
                if (npc.visiting != NpcWorkplace::PublicSpace)
                    npc.yaw = -std::atan2(npc.visitFacing.x - npc.position.x, npc.visitFacing.z - npc.position.z);
            }
            const float distance = std::hypot(npc.position.x - before.x, npc.position.z - before.z);
            npc.moving = distance > .0001f;
            npc.blockedFor = npc.moving || npc.activity != NpcActivity::Travelling ? 0 : npc.blockedFor + seconds;
            npc.stride += distance * 5;
        }

        const float socialBeforeTest = npc.socialAfter;
        if (m_npcSocialTest && !npc.socialPartner)
            npc.socialAfter = 0;
        if (!distant && chatting < 2 * NpcCrowd::SocialPairLimit && socialChecks > 0 && NpcSimulation::CanChat(npc))
        {
            --socialChecks;
            ++m_npcSocialChecks;
            const unsigned chance = NpcSimulation::SocialChance(npc);
            if (m_npcSocialTest || NpcSimulation::Random(npc) % 100 < chance)
                for (ActorId candidate : m_npcCollisionGrid.Neighbors(npc.actor, transform.Apply(npc.position), 2.2f, 8))
                {
                    const auto found = indices.find(candidate);
                    if (found == indices.end() || candidate == m_dialogueNpc)
                        continue;
                    auto &partner = m_npcs[found->second];
                    const float partnerBeforeTest = partner.socialAfter;
                    if (m_npcSocialTest)
                        partner.socialAfter = 0;
                    if (partner.block != npc.block || !NpcSimulation::CanChat(partner) ||
                        !NpcStreetClear(npc, npc.position, partner.position))
                    {
                        partner.socialAfter = partnerBeforeTest;
                        continue;
                    }
                    if (NpcSimulation::BeginChat(npc, partner))
                    {
                        chatting += 2;
                        ++m_npcChatEvents;
                        m_npcSocial.Conversation(npc, partner, m_worldChunks[npc.block].district,
                            static_cast<int>(m_worldChunks[npc.block].lot + 1), m_monitorClock);
                        const bool test = m_npcSocialTest;
                        m_npcSocialTest = false;
                        if (test && !npc.passingChat)
                            npc.holdFor = partner.holdFor = 8.f; // Observation-only dwell, no relocation/route edits.
                        m_sceneGraph.SetLocalTransform(partner.actor, {partner.position, partner.yaw, 1});
                        std::cout << "[NPC SOCIAL] event=" << m_npcChatEvents << " a=" << npc.actor
                                  << " b=" << partner.actor << " passing=" << npc.passingChat << " test=" << test << '\n';
                        if (test)
                            ObserveNpcChat(false);
                        break;
                    }
                    partner.socialAfter = partnerBeforeTest;
                }
            if (!npc.socialPartner)
                npc.socialAfter = 5.f + NpcSimulation::Random(npc) % 10;
        }

        if (m_npcSocialTest && !npc.socialPartner)
            npc.socialAfter = socialBeforeTest;
        m_sceneGraph.SetLocalTransform(npc.actor, {npc.position, npc.yaw, 1});
        m_npcCollisionGrid.Update(npc.actor, transform.Apply(npc.position));
    }
    if (!m_npcs.empty())
        m_npcUpdateCursor = (m_npcUpdateCursor + 1) % m_npcs.size(); // Fair access to bounded decision budgets.
    m_sceneGraph.Update();
    m_npcUpdateMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
}
