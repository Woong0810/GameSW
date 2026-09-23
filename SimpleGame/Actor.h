#pragma once
#include <cstdint>
#include <string>

using ActorId = std::uint64_t;

struct ActorVector
{
    float x = 0, y = 0, z = 0;
};

// Prototype transform: Y-axis rotation and positive uniform scale. Keeping
// nonuniform model proportions in the mesh avoids sheared collision boxes.
struct ActorTransform
{
    ActorVector position{};
    float yaw = 0, scale = 1;

    ActorVector Apply(ActorVector point) const;
    ActorVector Inverse(ActorVector point) const;
    static ActorTransform Compose(const ActorTransform &parent, const ActorTransform &local);
    bool Valid() const;
};
class SceneGraph;

class Actor
{
public:
    ActorId Id() const
    {
        return m_id;
    }

    ActorId Parent() const
    {
        return m_parent;
    }

    const std::string &Name() const
    {
        return m_name;
    }

    const ActorTransform &LocalTransform() const
    {
        return m_local;
    }

    const ActorTransform &WorldTransform() const
    {
        return m_world;
    }

    bool Active() const
    {
        return m_worldActive;
    }

    std::uint64_t Revision() const
    {
        return m_revision;
    }

private:
    friend class SceneGraph;
    Actor(ActorId id, std::string name, ActorId parent);

    ActorId m_id, m_parent;
    std::string m_name;

    ActorTransform m_local{}, m_world{};
    bool m_enabled = true, m_worldActive = true;

    std::uint64_t m_revision = 0;
    bool m_dirty = true;
};
