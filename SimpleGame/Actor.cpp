#include "stdafx.h"
#include "Actor.h"
#include <cmath>
#include <utility>

Actor::Actor(ActorId id, std::string name, ActorId parent) : m_id(id), m_parent(parent), m_name(std::move(name)) {}

bool ActorTransform::Valid() const
{
    return std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(position.z) && std::isfinite(yaw) &&
           std::isfinite(scale) && scale > 0;
}

ActorVector ActorTransform::Apply(ActorVector p) const
{
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {position.x + scale * (p.x * c - p.z * s), position.y + scale * p.y,
            position.z + scale * (p.x * s + p.z * c)};
}

ActorVector ActorTransform::Inverse(ActorVector p) const
{
    const float x = p.x - position.x, z = p.z - position.z, c = std::cos(yaw), s = std::sin(yaw);
    return {(x * c + z * s) / scale, (p.y - position.y) / scale, (-x * s + z * c) / scale};
}

ActorTransform ActorTransform::Compose(const ActorTransform &parent, const ActorTransform &local)
{
    return {parent.Apply(local.position), parent.yaw + local.yaw, parent.scale * local.scale};
}
