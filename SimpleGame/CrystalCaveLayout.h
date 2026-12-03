#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <optional>
#include <vector>

// Renderer-independent, deterministic content recipe. Increasing the version is
// required when changing topology: saved exploration belongs to this map identity.
class CrystalCaveLayout
{
public:
    struct Config
    {
        uint32_t seed = 170103;
        int version = 2;
        int cells = 641;
        float cellSize = 4.f;
        int nodeRows = 23;
        float loopChance = .57f;
        float centralRadius = 30.f;
        bool secondFloor = false;
    };

    struct Point
    {
        float x = 0, z = 0;
    };
    enum class Monster
    {
        Goblin,
        Gnome,
        Ghoul,
        BladeWolf
    };
    // Index order matches both floors' portal pairs (north, east, south, west).
    enum class Region { GoblinForest, BeastsLair, LandOfDead, RockDesert };
    static Region SecondFloorRegion(Point point);
    static float SecondFloorTrailDistance(Point point);
    static Monster SecondFloorMonster(Region region);
    static Monster BiomeMonster(float x, float z, uint32_t variation)
    {
        if (std::hypot(x, z) < 250.f) return static_cast<Monster>(variation % 4);
        return std::abs(x) > std::abs(z) ? (x < 0 ? Monster::Gnome : Monster::BladeWolf)
                                       : (z < 0 ? Monster::Goblin : Monster::Ghoul);
    }
    enum class LandmarkKind
    {
        Pool,
        Boulder,
        Tree,
        Ruin
    };

    struct Landmark
    {
        Point position;
        float radius;
        LandmarkKind kind;
    };

    struct Crystal
    {
        Point position;
        float height;
        float hue;
        Point inward = {0, 1};
        float baseHeight = 0;
    };

    struct Spawn
    {
        uint32_t id;
        Point position;
        Monster monster;
        int grade = 9;
        uint32_t groupId = 0;
        // Placement data, not a live combat actor or a monthly respawn timer.
    };

    struct DarkPatch
    {
        Point position;
        float radius, transition;
    };

    void Generate(const Config &config);
    void GenerateSecondFloor();
    std::vector<Spawn> MonsterPopulation() const;
    bool ClearSight(Point from, Point to) const;
    bool ClearWalk(Point from, Point to, float radius = 1.25f) const;
    std::vector<Point> FindRoute(Point from, Point to, int expansionLimit = 1200, float radius = 1.25f) const;

    const Config &Settings() const
    {
        return m_config;
    }

    float Origin() const
    {
        return -(m_config.cells - 1) * m_config.cellSize * .5f;
    }

    Point Vertex(int x, int z) const;
    float Density(int x, int z) const;
    float Sample(float x, float z) const;
    bool Walkable(float x, float z, float radius = .55f) const;
    float Illumination(float x, float z) const;
    float Darkness(float x, float z) const;

    bool Connected() const
    {
        return m_connected;
    }

    const std::vector<Crystal> &Crystals() const
    {
        return m_crystals;
    }

    const std::vector<Landmark> &Landmarks() const
    {
        return m_landmarks;
    }
    std::vector<Landmark> LandmarksIn(Point low, Point high) const;

    const std::vector<Spawn> &Spawns() const
    {
        return m_spawns;
    }

    const std::vector<Point> &Entries() const
    {
        return m_entries;
    }

    const std::array<Point, 4> &Portals() const
    {
        return m_portals;
    }

private:
    Config m_config;
    std::vector<float> m_density, m_light;
    std::vector<Crystal> m_crystals;
    std::vector<Landmark> m_landmarks;
    std::vector<Spawn> m_spawns;
    std::vector<Point> m_entries;
    std::vector<DarkPatch> m_darkPatches;
    std::array<Point, 4> m_portals{};
    bool m_connected = false;
    static constexpr float LandmarkCellSize = 24.f;
    int m_landmarkCells = 0;
    float m_landmarkRadius = 0.f;
    std::vector<std::vector<std::size_t>> m_landmarkBins;
    struct LandmarkCacheEntry
    {
        int x = 0, z = 0;
        bool occupied = false;
        std::optional<Landmark> landmark;
    };
    mutable std::array<LandmarkCacheEntry,1024> m_fieldLandmarkCache{};
    std::optional<Landmark> FieldLandmark(int x, int z) const;

    int LandmarkCell(float coordinate) const;
    void IndexLandmarks();
    template <class Test> bool AnyLandmark(Point low, Point high, Test hit) const;
    void Carve(Point p, float radius);
    bool ValidateConnections(const std::vector<Point> &nodes) const;
};
