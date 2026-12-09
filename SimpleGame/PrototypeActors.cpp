#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <utility>

PrototypeWorld::ActorScope::ActorScope(PrototypeWorld &owner, const char *name, bool group, bool onlyIfEmpty)
    : world(owner), previousParent(owner.m_actorParent), previousActor(owner.m_currentActor), id(previousActor)
{
    if (owner.m_capturingPlayer || (onlyIfEmpty && previousActor))
        return;

    id = owner.m_sceneGraph.Create(name, previousActor ? previousActor : previousParent);

    if (group)
    {
        owner.m_actorParent = id;
        owner.m_currentActor = 0;
        owner.m_groupActors.insert(id);
    }
    else
        owner.m_currentActor = id;
}

PrototypeWorld::ActorScope::~ActorScope()
{
    world.m_actorParent = previousParent;
    world.m_currentActor = previousActor;
}

void PrototypeWorld::ResetActors()
{
    m_cityGuards = {};
    m_cityExecution = false;
    m_guildPartyDialogue = false;
    m_guildRankDialogue = false;
    CancelPlayerAttack();
    ClearCaveHitFeedback();
    m_caveLoot.clear();
    m_crystalCave = false;
    m_caveMapOpen = false;
    m_caveChunks.clear();
    CloseNpcDialogue();
    m_nearbyNpc = 0;
    m_transportMenu = m_transportDestination = -1;
    m_districtCarriagePage = -1;
    m_transportMessage.clear();
    m_inventory.ResetPrototype();
    m_playerStats.ResetPrototype();
    ApplyPlayerLevelStats();
    ApplyEssenceStats();
    auto load = CarryLoad::Current(m_inventory, m_playerStats);
    const auto capacity = CarryLoad::Capacity(m_inventory, m_playerStats);
    unsigned skipped = 0;
    const auto grant = [&](CarryLoad::Load item, const auto &deposit) {
        if (CarryLoad::Check(load, capacity, item) == CarryLoad::Limit::None && deposit())
            load.Add(item);
        else
            ++skipped;
    };
    for (size_t i = 0; i < PlayerStatus::GearCatalog.size(); ++i)
    {
        const auto id = static_cast<PlayerStatus::GearId>(i);
        if (id != PlayerStatus::GearId::Axe) // Starting axe is already owned and equipped.
            grant(CarryLoad::Gear(id), [&] { return m_playerStats.AddEquipment(id) != 0; });
    }
    for (const auto &good : TownGoods::Catalog)
        if (good.id != TownGoods::Id::Backpack)
            grant(CarryLoad::Good(good.id), [&] { return m_inventory.AddGoods(good.id, 1) == 1; });
    for (const MagicStoneItem stone : {MagicStoneItem{9, 20}, MagicStoneItem{8, 100}})
        grant(CarryLoad::MagicStone, [&] { return m_inventory.AddMagicStone(stone); });
    m_statusGroup = -1;
    m_statusScroll = 0;
    m_exchangePolicy = {};
    m_inventoryOpen = m_exchangeOpen = false;
    m_inventoryPage = 0;
    m_selectedEquipment = 0;
    m_exchangeGrade = 0;
    m_exchangeActor = 0;
    m_exchangeResult.clear();
    m_systemMessages.Clear();
    m_systemMessages.Push(L"[테스트 지급] " + std::to_wstring(m_inventory.Stones()) + L"스톤을 획득했습니다.",
                          SystemMessageKind::Gain);
    m_systemMessages.Push(L"[테스트 지급] 기본 장비와 탐험 물품을 지급했습니다. Tab으로 확인.",
                          SystemMessageKind::Gain);
    if (skipped)
        m_systemMessages.Push(L"[테스트 지급] 소지 한도를 넘는 물품 " + std::to_wstring(skipped) + L"개를 제외했습니다.");

    for (auto &stops : m_cityTransportStops)
        stops = {{{1}, {5}, {10}, {17}, {19}}};

    for (const auto &npc : m_npcs) RememberCityNpc(npc);
    m_npcs.clear();
    ResetMonitor();
    m_npcBlocks.clear();
    m_npcCollisionGrid.Build({});
    m_npcUpdateCursor = m_npcPathSearches = m_npcSocialChecks = m_npcDecisions = 0;
    m_npcUpdateMs = 0;
    m_npcSocialTest = false;
    m_npcChatEvents = 0;
    m_npcObserved = 0;
    m_gameMinutes = 6 * 60 + 50;
    m_npcPaused = false;
    m_visibleNpcs = 0;
    m_sceneGraph.Clear();
    m_actorBindings.clear();
    m_actorBindingIndex.clear();
    m_lampActors.clear();
    m_marketLamps.clear();
    m_actorRoot = m_sceneGraph.Create("World");
    m_actorParent = m_sceneGraph.Create("City", m_actorRoot);
    m_currentActor = 0;
    m_groupActors.clear();
    m_groupActors.insert(m_actorRoot);
    m_groupActors.insert(m_actorParent);

    if (m_districtWorld)
    {
        m_actorParent = m_sceneGraph.Create("District " + std::to_string(m_activeDistrict), m_actorParent);
        m_groupActors.insert(m_actorParent);
    }

    m_playerActor = m_sceneGraph.Create("Player", m_actorRoot);
    m_playerEquipmentActor = m_sceneGraph.Create("Player equipment", m_playerActor);
    m_groundActor = m_actorParent;
    m_playerPublished = false;
    m_capturedFaces = m_capturedObstacles = m_capturedInstances = m_capturedFades = m_capturedLights =
        m_capturedLabels = 0;
}

bool PrototypeWorld::ActorActive(ActorId id) const
{
    const auto *actor = m_sceneGraph.Find(id);
    return actor && actor->Active();
}

void PrototypeWorld::CaptureActors()
{
    if (m_capturedFaces == m_faces.size() && m_capturedObstacles == m_obstacles.size() &&
        m_capturedInstances == m_buildingInstances.size() && m_capturedFades == m_fadeBuildings.size() &&
        m_capturedLights == m_marketLamps.size() && m_capturedLabels == m_landmarks.size())
        return;

    // Capture only appended geometry, including lazily generated city blocks.
    const auto binding = [&](ActorId id) -> ActorBinding & {
        if (!id)
            id = m_actorParent;
        auto found = m_actorBindingIndex.find(id);

        if (found != m_actorBindingIndex.end())
            return m_actorBindings[found->second];

        const size_t index = m_actorBindings.size();
        m_actorBindingIndex.emplace(id, index);
        ActorBinding item;
        item.actor = id;
        m_actorBindings.push_back(std::move(item));
        return m_actorBindings.back();
    };
    size_t instanceCursor = m_capturedInstances;

    for (size_t i = m_capturedFaces; i < m_faces.size(); ++i)
    {
        while (instanceCursor < m_buildingInstances.size() && i >= m_buildingInstances[instanceCursor].meshFaceEnd)
            ++instanceCursor;

        if (instanceCursor < m_buildingInstances.size() && i == m_buildingInstances[instanceCursor].faceBegin &&
            !m_buildingInstances[instanceCursor].placement.useProxyFaces)
        {
            // Common building meshes already live in the shared model catalog.
            // Do not store another per-actor copy of their triangles.
            i = m_buildingInstances[instanceCursor].meshFaceEnd - 1;
            continue;
        }

        auto &face = m_faces[i];

        if (!face.actor)
            face.actor = m_actorParent;
        auto &item = binding(face.actor);
        item.faceIndices.push_back(i);
        item.faces.push_back(face);
        item.revision = 0;
    }

    for (size_t i = m_capturedObstacles; i < m_obstacles.size(); ++i)
    {
        auto &obstacle = m_obstacles[i];

        if (!obstacle.actor)
            obstacle.actor = m_actorParent;
        auto &item = binding(obstacle.actor);
        item.obstacleIndices.push_back(i);
        item.obstacles.push_back(obstacle);
        item.revision = 0;
    }

    for (size_t i = m_capturedInstances; i < m_buildingInstances.size(); ++i)
    {
        const auto &instance = m_buildingInstances[i];
        auto &item = binding(m_faces[instance.faceBegin].actor);
        item.instanceIndices.push_back(i);
        item.placements.push_back(instance.placement);
        item.revision = 0;
    }

    for (size_t i = m_capturedFades; i < m_fadeBuildings.size(); ++i)
        binding(m_faces[m_fadeBuildings[i].begin].actor).fadeIndices.push_back(i);

    for (size_t i = m_capturedLights; i < m_marketLamps.size(); ++i)
    {
        auto &item = binding(m_lampActors.at(i));
        item.lightIndices.push_back(i);
        item.lights.push_back(m_marketLamps[i]);
        item.revision = 0;
    }

    for (size_t i = m_capturedLabels; i < m_landmarks.size(); ++i)
    {
        auto &label = m_landmarks[i];

        if (!label.actor)
            label.actor = m_actorParent;
        auto &item = binding(label.actor);
        item.labelIndices.push_back(i);
        item.labels.push_back(label.position);
        item.revision = 0;
    }

    m_capturedFaces = m_faces.size();
    m_capturedObstacles = m_obstacles.size();
    m_capturedInstances = m_buildingInstances.size();
    m_capturedFades = m_fadeBuildings.size();
    m_capturedLights = m_marketLamps.size();
    m_capturedLabels = m_landmarks.size();

    // Give each object a useful local pivot. Group nodes keep their authored
    // origin; child attachment pivots are relative to the owning building.
    for (auto &item : m_actorBindings)
        if (!item.initialized)
        {
            if (!item.placements.empty())
            {
                const auto p = item.placements[0].position;
                item.authored.position = {p.x, p.y, p.z};
                item.authored.yaw = item.placements[0].angle;
            }
            else if (!item.faces.empty() && !m_groupActors.count(item.actor))
            {
                V low = item.faces[0].vertices[0], high = low;

                for (const auto &face : item.faces)
                    for (V p : face.vertices)
                    {
                        low.x = (std::min)(low.x, p.x);
                        high.x = (std::max)(high.x, p.x);
                        low.y = (std::min)(low.y, p.y);
                        high.y = (std::max)(high.y, p.y);
                        low.z = (std::min)(low.z, p.z);
                        high.z = (std::max)(high.z, p.z);
                    }

                item.authored.position = {(low.x + high.x) * .5f, low.y, (low.z + high.z) * .5f};
            }
        }

    for (auto &item : m_actorBindings)
        if (!item.initialized)
        {
            ActorTransform local = item.authored;
            const Actor *actor = m_sceneGraph.Find(item.actor);

            if (!actor)
            {
                item.initialized = true;
                continue;
            }

            const auto found = m_actorBindingIndex.find(actor->Parent());

            if (found != m_actorBindingIndex.end())
            {
                const auto &parent = m_actorBindings[found->second].authored;
                local.position = parent.Inverse(local.position);
                local.yaw -= parent.yaw;
                local.scale /= parent.scale;
            }

            m_sceneGraph.SetLocalTransform(item.actor, local);
            item.initialized = true;
        }
}

void PrototypeWorld::SyncActors()
{
    CaptureActors();
    m_sceneGraph.Update();
    bool changed = false;

    for (auto &binding : m_actorBindings)
    {
        const Actor *actor = m_sceneGraph.Find(binding.actor);

        if (binding.retired || (actor && binding.revision == actor->Revision()))
            continue;

        const bool active = actor && actor->Active();
        changed = true;
        const ActorTransform transform = actor ? actor->WorldTransform() : binding.authored;
        const auto point = [&](V p) -> V {
            const auto result = transform.Apply(binding.authored.Inverse({p.x, p.y, p.z}));
            return {result.x, result.y, result.z};
        };
        const float ratio = transform.scale / binding.authored.scale;

        for (size_t i = 0; i < binding.faces.size(); ++i)
        {
            auto face = binding.faces[i];
            face.visible = active;

            for (V &p : face.vertices)
                p = point(p);
            m_faces[binding.faceIndices[i]] = face;
        }

        for (size_t i = 0; i < binding.obstacles.size(); ++i)
        {
            auto obstacle = binding.obstacles[i];
            obstacle.base = point(obstacle.base);
            obstacle.angle += transform.yaw - binding.authored.yaw;
            obstacle.width *= ratio;
            obstacle.depth *= ratio;
            obstacle.height *= ratio;
            obstacle.enabled = active;
            m_obstacles[binding.obstacleIndices[i]] = obstacle;
        }

        for (size_t i = 0; i < binding.instanceIndices.size(); ++i)
        {
            auto &instance = m_buildingInstances[binding.instanceIndices[i]];
            instance.active = active;
            instance.placement = binding.placements[i];
            instance.placement.position = point(instance.placement.position);
            instance.placement.angle += transform.yaw - binding.authored.yaw;
            auto &scale = instance.placement.scale;
            scale = {scale.x * ratio, scale.y * ratio, scale.z * ratio};
            const auto &placement = instance.placement;
            if (placement.useProxyFaces) continue; // Transformed through the captured faces above.
            const auto *supplemental = m_buildingLibrary.RemainingVisual(placement.remainingAsset);
            const auto &mesh = supplemental ? supplemental->mesh : m_buildingLibrary.Get(placement.model);
            const float c = std::cos(placement.angle), s = std::sin(placement.angle);

            for (size_t f = 0; f < mesh.faces.size(); ++f)
            {
                auto face = mesh.faces[f];
                face.actor = binding.actor;
                face.visible = active;

                for (V &p : face.vertices)
                {
                    const float x = p.x * scale.x, z = p.z * scale.z;
                    p = {placement.position.x + x * c - z * s, placement.position.y + p.y * scale.y,
                         placement.position.z + x * s + z * c};
                }

                m_faces[instance.faceBegin + f] = face;
            }
        }

        for (size_t i : binding.fadeIndices)
        {
            m_fadeBuildings[i].opacity = 1;
            m_fadeBuildings[i].hold = 0;
        }

        for (size_t i = 0; i < binding.lightIndices.size(); ++i)
            m_marketLamps[binding.lightIndices[i]] = point(binding.lights[i]);

        for (size_t i = 0; i < binding.labelIndices.size(); ++i)
            m_landmarks[binding.labelIndices[i]].position = point(binding.labels[i]);
        binding.revision = actor ? actor->Revision() : 0;
        binding.retired = !actor;
    }

    if (changed)
    {
        // Composite fade groups can span a building and child attachments.
        // Refit after every actor has updated, never midway through the subtree.
        for (auto &fade : m_fadeBuildings)
        {
            fade.minimum = fade.maximum = m_faces[fade.begin].vertices[0];

            for (size_t f = fade.begin; f < fade.end; ++f)
                for (V p : m_faces[f].vertices)
                {
                    fade.minimum.x = (std::min)(fade.minimum.x, p.x);
                    fade.maximum.x = (std::max)(fade.maximum.x, p.x);
                    fade.minimum.y = (std::min)(fade.minimum.y, p.y);
                    fade.maximum.y = (std::max)(fade.maximum.y, p.y);
                    fade.minimum.z = (std::min)(fade.minimum.z, p.z);
                    fade.maximum.z = (std::max)(fade.maximum.z, p.z);
                }
        }

        for (auto &chunk : m_worldChunks)
            if (m_districtWorld && chunk.loaded)
            {
                const auto &lot = m_planLots[CityDistricts::Block(chunk.district,chunk.lot)];
                chunk.minimum = chunk.maximum = lot.boundary[0];

                for (V p : lot.boundary)
                {
                    chunk.minimum.x = (std::min)(chunk.minimum.x, p.x);
                    chunk.maximum.x = (std::max)(chunk.maximum.x, p.x);
                    chunk.minimum.z = (std::min)(chunk.minimum.z, p.z);
                    chunk.maximum.z = (std::max)(chunk.maximum.z, p.z);
                }

                for (size_t i = chunk.faceBegin; i < chunk.faceEnd; ++i)
                    for (V p : m_faces[i].vertices)
                    {
                        chunk.minimum.x = (std::min)(chunk.minimum.x, p.x);
                        chunk.maximum.x = (std::max)(chunk.maximum.x, p.x);
                        chunk.minimum.z = (std::min)(chunk.minimum.z, p.z);
                        chunk.maximum.z = (std::max)(chunk.maximum.z, p.z);
                    }
            }
    }
}

void PrototypeWorld::SyncPlayerActor()
{
    const Actor *actor = m_sceneGraph.Find(m_playerActor);

    if (!actor)
        return;

    if (!m_playerPublished || m_player.x != m_publishedPlayer.x || m_player.y != m_publishedPlayer.y ||
        m_player.z != m_publishedPlayer.z || m_facing != m_publishedFacing)
    {
        ActorTransform local = {{m_player.x, m_player.y, m_player.z}, -m_facing, actor->WorldTransform().scale};

        if (const Actor *parent = m_sceneGraph.Find(actor->Parent()))
        {
            local.position = parent->WorldTransform().Inverse(local.position);
            local.yaw -= parent->WorldTransform().yaw;
            local.scale /= parent->WorldTransform().scale;
        }

        m_sceneGraph.SetLocalTransform(m_playerActor, local);
    }

    m_sceneGraph.Update();
    const auto &world = actor->WorldTransform();
    m_player = {world.position.x, world.position.y, world.position.z};
    m_facing = -world.yaw;
    m_publishedPlayer = world.position;
    m_publishedFacing = m_facing;
    m_playerPublished = true;
}

void PrototypeWorld::AddLandmark(Landmark landmark)
{
    if (!landmark.actor)
        landmark.actor = m_currentActor ? m_currentActor : m_actorParent;
    m_landmarks.push_back(landmark);
}
