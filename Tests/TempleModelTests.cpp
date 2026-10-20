// Standalone regression source, not linked into the game. Not executed by this change.
// Link with PrototypeBuildingLibrary.cpp; use the game's include/runtime configuration.
#include "../SimpleGame/PrototypeBuildingLibrary.h"
#include <cassert>
#include <cmath>
#include <set>

int main()
{
    std::set<size_t> indices;
    for (int side : {-1, 1})
        for (int variant = 0; variant < 3; ++variant)
            assert(indices.insert(PrototypeBuildingLibrary::ModelIndex({side, variant})).second);
    for (int prop = 1; prop <= 4; ++prop)
        assert(indices.insert(PrototypeBuildingLibrary::ModelIndex({1, 0, static_cast<InteriorProp>(prop)})).second);
    for (int ancestry = 0; ancestry < 8; ++ancestry)
        for (bool female : {false, true})
            for (int outfit = 0; outfit < (ancestry == 1 ? 1 : 4); ++outfit)
                for (int role = 0; role < 3; ++role)
                    for (int pose = 0; pose < 4; ++pose)
                    {
                        BuildingModelKey key;
                        key.npc = role;
                        key.pose = pose;
                        key.ancestry = ancestry;
                        key.female = female;
                        key.outfit = outfit;
                        assert(indices.insert(PrototypeBuildingLibrary::ModelIndex(key)).second);
                    }
    PrototypeBuildingLibrary library;
    for (int side : {-1, 1})
    {
        const BuildingModelKey key = {side, 3};
        const size_t index = PrototypeBuildingLibrary::ModelIndex(key);
        assert(index >= SharedTempleModelBegin && index < SharedModelCount);
        assert(indices.insert(index).second);
        const auto &mesh = library.Get(key);
        assert(!mesh.faces.empty() && !mesh.obstacles.empty());
        bool portalCollision = false;
        float peak = 0;
        for (const auto &obstacle : mesh.obstacles)
            portalCollision = portalCollision || side * obstacle.base.x < -4;
        assert(portalCollision);
        for (const auto &face : mesh.faces)
            for (const auto &p : face.vertices)
            {
                assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
                assert(std::abs(p.x * 3) < 16 && std::abs(p.z) <= 13);
                assert(p.y >= 0 && p.y <= 19); // Raised nave, no old 24 m spires.
                if (p.y > peak)
                    peak = p.y;
            }
        assert(peak == 19);
        assert(&mesh == &library.Get(key)); // Stable shared cache, not per-placement geometry.
    }
    assert(library.CachedModelCount() == 2);
    for (int side : {-1, 1})
    {
        const BuildingModelKey key = {side, 4};
        const size_t index = PrototypeBuildingLibrary::ModelIndex(key);
        assert(index >= SharedMageTowerModelBegin && index < SharedModelCount);
        assert(indices.insert(index).second);
        const auto &mesh = library.Get(key);
        float peak = 0;
        bool portalCollision = false;
        for (const auto &face : mesh.faces)
            for (const auto &p : face.vertices)
            {
                assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
                assert(std::abs(p.x * 3) <= 15 && std::abs(p.z) <= 13);
                assert(p.y >= 0 && p.y <= MageTowerDimensions::Height);
                if (p.y > peak)
                    peak = p.y;
            }
        for (const auto &obstacle : mesh.obstacles)
            portalCollision = portalCollision || side * obstacle.base.x < -4;
        assert(portalCollision && peak == MageTowerDimensions::Height && peak > 30);
        assert(&mesh == &library.Get(key));
    }
    assert(library.CachedModelCount() == 4);

    // Door metadata follows the same mirror, non-uniform scale and rotation as the rendered facade.
    const float fronts[] = {4.15f, 4.15f, 4.15f, 4.28f, 4.22f};
    const float widths[] = {.98f, .98f, .98f, 1.68f, 2.2f};
    constexpr float radius = .78f, Pi = 3.14159265f;
    for (int side : {-1, 1})
        for (int variant = 0; variant < 5; ++variant)
            for (float angle : {0.f, Pi / 2, -Pi / 2, .63f})
            {
                const BuildingPlacement placement = {{side, variant}, {37, 2, -19}, angle, {3, 1.2f, 1.8f}};
                const auto door = library.GetEntrance(placement);
                const float c = std::cos(angle), s = std::sin(angle);
                assert(std::abs(door.position.x - (37 - side * fronts[variant] * 3 * c)) < .0001f);
                assert(std::abs(door.position.z - (-19 - side * fronts[variant] * 3 * s)) < .0001f);
                assert(std::abs(door.outward.x + side * c) < .0001f);
                assert(std::abs(door.outward.z + side * s) < .0001f);
                assert(std::abs(door.halfWidth - widths[variant] * 1.8f) < .0001f);
                const auto posts = PrototypeBuildingLibrary::EntranceSidePositions(door, radius);
                assert(posts.size() == 40);
                for (const auto p : posts)
                {
                    const float dx = p.x - door.position.x, dz = p.z - door.position.z;
                    const float forward = dx * door.outward.x + dz * door.outward.z;
                    const float lateral = -dx * door.outward.z + dz * door.outward.x;
                    assert(forward > radius && forward < radius + 1.66f);
                    assert(std::abs(lateral) > door.halfWidth + radius + .5f);
                    assert(std::abs(p.y - 2.04f) < .0001f);
                }
            }
    assert(PrototypeBuildingLibrary::EntranceSidePositions({}, radius).empty());
    assert(library.GetEntrance({{1, 0, InteriorProp::Crates}, {0, 0, 0}}).halfWidth == 0);

    BuildingPlacement plaza = {{1, 0}, {12, 0, 23}, .63f, {3, 1, 2}};
    assert(PrototypeBuildingLibrary::PlazaEdgePositions(plaza, radius).empty());
    plaza.hasServicePlaza = true;
    plaza.servicePlaza = {{{-5, 0, -4}, {5, 0, -4}, {5, 0, 4}, {-5, 0, 4}}};
    const auto posts = PrototypeBuildingLibrary::PlazaEdgePositions(plaza, radius);
    assert(posts.size() == 16);
    for (const auto p : posts)
    {
        const float dx = p.x - plaza.position.x, dz = p.z - plaza.position.z;
        const float x = dx * std::cos(plaza.angle) + dz * std::sin(plaza.angle);
        const float z = -dx * std::sin(plaza.angle) + dz * std::cos(plaza.angle);
        assert(std::abs(x) <= 15 - radius - .1499f && std::abs(z) <= 8 - radius - .1499f);
        assert(std::abs(std::abs(x) - (15 - radius - .15f)) < .0001f ||
               std::abs(std::abs(z) - (8 - radius - .15f)) < .0001f); // Never a central walking position.
    }
    // Camera-facing facade flips preserve the authored courtyard instead of flipping it behind the inn.
    plaza.angle += Pi;
    for (auto &corner : plaza.servicePlaza)
    {
        corner.x = -corner.x;
        corner.z = -corner.z;
    }
    const auto flipped = PrototypeBuildingLibrary::PlazaEdgePositions(plaza, radius);
    for (size_t i = 0; i < posts.size(); ++i)
        assert(std::hypot(posts[i].x - flipped[i].x, posts[i].z - flipped[i].z) < .0001f);
    assert(PrototypeBuildingLibrary::PlazaEdgePositions(plaza, 9).empty()); // No room for this body.
}
