#pragma once
#include "Actor.h"
#include <memory>
#include <unordered_map>
#include <vector>

// Owns actors; IDs are never reused, including after Clear(). No cached raw pointers.
class SceneGraph
{
public:
    ActorId Create(std::string name, ActorId parent = 0);
    const Actor *Find(ActorId id) const;

    const std::vector<ActorId> &Order() const
    {
        return m_order;
    }

    void SetLocalTransform(ActorId id, const ActorTransform &transform);
    void SetEnabled(ActorId id, bool enabled);
    void Reparent(ActorId id, ActorId parent); // Preserve local transform.
    void Remove(ActorId id);                   // Remove the subtree.
    void Remove(const std::vector<ActorId> &roots);
    void Clear();
    void Update();

private:
    Actor &Require(ActorId id);

    std::unordered_map<ActorId, std::unique_ptr<Actor>> m_actors;
    std::vector<ActorId> m_order;

    ActorId m_next = 1;
    std::uint64_t m_revision = 0;
    bool m_dirty = false;
};
