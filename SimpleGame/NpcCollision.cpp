#include "stdafx.h"
#include "NpcCollision.h"
#include <algorithm>
#include <cmath>

ActorId NpcCollision::Blocker(ActorId self, ActorVector from, ActorVector to, float radius, float height,
                              const std::vector<NpcCollisionBody> &bodies)
{
    const float dx = to.x - from.x, dz = to.z - from.z, length2 = dx * dx + dz * dz;

    for (const auto &body : bodies)
    {
        if (body.actor == self || (std::min)(from.y, to.y) >= body.position.y + body.height ||
            (std::max)(from.y, to.y) + height <= body.position.y)
            continue;

        const float x = from.x - body.position.x, z = from.z - body.position.z;
        const float limit = radius + body.radius;
        const float start2 = x * x + z * z;

        if (start2 < limit * limit - .00001f)
        {
            // Camera/debug teleport can start in contact. Allow only motion away
            // from the overlap so the player cannot become permanently trapped.
            if (length2 > 0 && x * dx + z * dz >= 0 && (x + dx) * (x + dx) + (z + dz) * (z + dz) > start2 + .000001f)
                continue;

            return body.actor;
        }

        const float t = length2 > .000001f ? (std::clamp)(-(x * dx + z * dz) / length2, 0.f, 1.f) : 0.f;

        if ((x + dx * t) * (x + dx * t) + (z + dz * t) * (z + dz * t) < limit * limit - .00001f)
            return body.actor;
    }

    return 0;
}

std::uint64_t NpcCollisionGrid::Key(int x, int z)
{
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) | static_cast<std::uint32_t>(z);
}

void NpcCollisionGrid::Build(const std::vector<NpcCollisionBody> &bodies)
{
    m_bodies = bodies;
    m_index.clear();
    m_cells.clear();
    m_maxRadius = 0;
    m_candidates = 0;
    m_scratch.reserve(32);
    for (size_t i = 0; i < bodies.size(); ++i)
    {
        const auto &body = bodies[i];
        m_index[body.actor] = i;
        m_cells[Key(static_cast<int>(std::floor(body.position.x / 3)),
                    static_cast<int>(std::floor(body.position.z / 3)))].push_back(i);
        m_maxRadius = (std::max)(m_maxRadius, body.radius);
    }
}

void NpcCollisionGrid::Update(ActorId actor, ActorVector position)
{
    const auto found = m_index.find(actor);
    if (found == m_index.end())
        return;
    auto &body = m_bodies[found->second];
    const auto oldKey = Key(static_cast<int>(std::floor(body.position.x / 3)),
                            static_cast<int>(std::floor(body.position.z / 3)));
    const auto newKey = Key(static_cast<int>(std::floor(position.x / 3)), static_cast<int>(std::floor(position.z / 3)));
    if (oldKey != newKey)
    {
        auto &previous = m_cells[oldKey];
        previous.erase(std::remove(previous.begin(), previous.end(), found->second), previous.end());
        m_cells[newKey].push_back(found->second);
    }
    body.position = position;
}

ActorId NpcCollisionGrid::Blocker(ActorId self, ActorVector from, ActorVector to, float radius, float height)
{
    m_scratch.clear();
    const float margin = radius + m_maxRadius;
    const int x0 = static_cast<int>(std::floor(((std::min)(from.x, to.x) - margin) / 3));
    const int x1 = static_cast<int>(std::floor(((std::max)(from.x, to.x) + margin) / 3));
    const int z0 = static_cast<int>(std::floor(((std::min)(from.z, to.z) - margin) / 3));
    const int z1 = static_cast<int>(std::floor(((std::max)(from.z, to.z) + margin) / 3));
    for (int x = x0; x <= x1; ++x)
        for (int z = z0; z <= z1; ++z)
        {
            const auto cell = m_cells.find(Key(x, z));
            if (cell != m_cells.end())
                for (size_t i : cell->second)
                    m_scratch.push_back(m_bodies[i]);
        }
    m_candidates += m_scratch.size();
    return NpcCollision::Blocker(self, from, to, radius, height, m_scratch);
}

std::vector<ActorId> NpcCollisionGrid::Neighbors(ActorId self, ActorVector position, float range, size_t limit) const
{
    std::vector<ActorId> result;
    const int x0 = static_cast<int>(std::floor((position.x - range) / 3));
    const int x1 = static_cast<int>(std::floor((position.x + range) / 3));
    const int z0 = static_cast<int>(std::floor((position.z - range) / 3));
    const int z1 = static_cast<int>(std::floor((position.z + range) / 3));
    for (int x = x0; x <= x1 && result.size() < limit; ++x)
        for (int z = z0; z <= z1 && result.size() < limit; ++z)
        {
            const auto cell = m_cells.find(Key(x, z));
            if (cell == m_cells.end())
                continue;
            for (size_t i : cell->second)
            {
                ++m_candidates;
                const auto &body = m_bodies[i];
                if (body.actor != self && std::hypot(position.x - body.position.x, position.z - body.position.z) <= range)
                {
                    result.push_back(body.actor);
                    if (result.size() == limit)
                        break;
                }
            }
        }
    return result;
}

const NpcCollisionBody *NpcCollisionGrid::Find(ActorId actor) const
{
    const auto found = m_index.find(actor);
    return found == m_index.end() ? nullptr : &m_bodies[found->second];
}
