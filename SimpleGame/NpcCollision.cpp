#include "stdafx.h"
#include "NpcCollision.h"
#include <algorithm>
#include <cmath>

bool NpcCollision::BoxClear(ActorVector from, ActorVector to, float halfWidth, float halfDepth, bool allowEscape)
{
    const float dx = to.x - from.x, dz = to.z - from.z;
    const float px = halfWidth - std::abs(from.x), pz = halfDepth - std::abs(from.z);
    if (px > 0 && pz > 0)
    {
        // An old frame/debug placement may start just inside the clearance margin. Only motion
        // monotonically away through a nearest face is allowed, never deeper/tangential motion.
        return allowEscape && ((px <= pz + .00001f && from.x * dx >= 0 && std::abs(dx) > .000001f) ||
                               (pz <= px + .00001f && from.z * dz >= 0 && std::abs(dz) > .000001f));
    }
    float enter = 0, leave = 1;
    const auto axis = [&](float start, float delta, float half) {
        if (std::abs(delta) < .0000001f)
            return std::abs(start) < half;
        float a = (-half - start) / delta, b = (half - start) / delta;
        if (a > b) std::swap(a, b);
        enter = (std::max)(enter, a);
        leave = (std::min)(leave, b);
        return enter < leave;
    };
    return !(axis(from.x, dx, halfWidth) && axis(from.z, dz, halfDepth) && enter < leave);
}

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
    if (!limit)
        return result;
    std::vector<float> distances;
    result.reserve(limit);
    distances.reserve(limit);
    const int x0 = static_cast<int>(std::floor((position.x - range) / 3));
    const int x1 = static_cast<int>(std::floor((position.x + range) / 3));
    const int z0 = static_cast<int>(std::floor((position.z - range) / 3));
    const int z1 = static_cast<int>(std::floor((position.z + range) / 3));
    for (int x = x0; x <= x1; ++x)
        for (int z = z0; z <= z1; ++z)
        {
            const auto cell = m_cells.find(Key(x, z));
            if (cell == m_cells.end())
                continue;
            for (size_t i : cell->second)
            {
                ++m_candidates;
                const auto &body = m_bodies[i];
                const float dx = position.x - body.position.x, dz = position.z - body.position.z;
                const float distance2 = dx * dx + dz * dz;
                if (body.actor != self && distance2 <= range * range)
                {
                    size_t at = 0;
                    while (at < distances.size() && (distances[at] < distance2 ||
                           (distances[at] == distance2 && result[at] < body.actor)))
                        ++at;
                    if (at >= limit)
                        continue;
                    distances.insert(distances.begin() + at, distance2);
                    result.insert(result.begin() + at, body.actor);
                    if (result.size() > limit)
                    {
                        result.pop_back();
                        distances.pop_back();
                    }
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
