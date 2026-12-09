#include "stdafx.h"
#include "SceneGraph.h"
#include <algorithm>
#include <stdexcept>
#include <unordered_set>
#include <utility>

Actor &SceneGraph::Require(ActorId id)
{
    auto found = m_actors.find(id);

    if (found == m_actors.end())
        throw std::invalid_argument("Unknown actor ID");
    return *found->second;
}

const Actor *SceneGraph::Find(ActorId id) const
{
    auto found = m_actors.find(id);
    return found == m_actors.end() ? nullptr : found->second.get();
}

ActorId SceneGraph::Create(std::string name, ActorId parent)
{
    if (parent)
        Require(parent);
    const ActorId id = m_next++;
    m_actors.emplace(id, std::unique_ptr<Actor>(new Actor(id, std::move(name), parent)));
    m_order.push_back(id);
    m_dirty = true;
    return id;
}

void SceneGraph::SetLocalTransform(ActorId id, const ActorTransform &transform)
{
    if (!transform.Valid())
        throw std::invalid_argument("Invalid actor transform");
    auto &actor = Require(id);
    const auto &old = actor.m_local;

    if (old.position.x == transform.position.x && old.position.y == transform.position.y &&
        old.position.z == transform.position.z && old.yaw == transform.yaw && old.scale == transform.scale)
        return;

    actor.m_local = transform;
    actor.m_dirty = true;
    m_dirty = true;
}

void SceneGraph::SetEnabled(ActorId id, bool enabled)
{
    auto &actor = Require(id);

    if (actor.m_enabled == enabled)
        return;

    actor.m_enabled = enabled;
    actor.m_dirty = true;
    m_dirty = true;
}

void SceneGraph::Reparent(ActorId id, ActorId parent)
{
    auto &actor = Require(id);

    if (actor.m_parent == parent)
        return;

    for (ActorId p = parent; p; p = Require(p).m_parent)
        if (p == id)
            throw std::invalid_argument("Actor hierarchy cycle");
    actor.m_parent = parent;
    actor.m_dirty = true;

    // Rebuild a parent-first order without recursion (also handles deep trees).
    std::vector<ActorId> ordered;
    std::unordered_map<ActorId, std::vector<ActorId>> children;

    for (ActorId item : m_order)
    {
        const ActorId owner = Require(item).m_parent;

        if (!owner)
            ordered.push_back(item);
        else
            children[owner].push_back(item);
    }

    for (size_t i = 0; i < ordered.size(); ++i)
    {
        auto found = children.find(ordered[i]);

        if (found != children.end())
            ordered.insert(ordered.end(), found->second.begin(), found->second.end());
    }

    m_order = std::move(ordered);
    m_dirty = true;
}

void SceneGraph::Remove(ActorId id)
{
    Require(id);
    Remove(std::vector<ActorId>{id});
}

void SceneGraph::Remove(const std::vector<ActorId> &roots)
{
    if (roots.empty()) return;
    // Parent-first order allows descendants to be removed in the same pass.
    std::unordered_set<ActorId> removed(roots.begin(),roots.end());
    m_order.erase(std::remove_if(m_order.begin(),m_order.end(),[&](ActorId id) {
        if (!removed.count(id) && !removed.count(Require(id).m_parent)) return false;
        removed.insert(id);
        m_actors.erase(id);
        return true;
    }),m_order.end());
    m_dirty = true;
}

void SceneGraph::Clear()
{
    m_actors.clear();
    m_order.clear();
    m_dirty = false;
}

void SceneGraph::Update()
{
    if (!m_dirty)
        return;

    ++m_revision;

    for (ActorId id : m_order)
    {
        auto &actor = Require(id);
        const Actor *parent = Find(actor.m_parent);

        if (!actor.m_dirty && (!parent || parent->m_revision != m_revision))
            continue;

        actor.m_world = parent ? ActorTransform::Compose(parent->m_world, actor.m_local) : actor.m_local;
        actor.m_worldActive = actor.m_enabled && (!parent || parent->m_worldActive);
        actor.m_revision = m_revision;
        actor.m_dirty = false;
    }

    m_dirty = false;
}
