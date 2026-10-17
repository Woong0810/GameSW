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
}
