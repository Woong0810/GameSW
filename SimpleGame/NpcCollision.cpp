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
