#pragma once
#include "PrototypeRenderer.h"
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

class PrototypeWorld
{
public:
    explicit PrototypeWorld(PrototypeRenderer& renderer);
    void Update(float dt, float horizontal, float vertical, bool running);
    void Render();
    void Interact();
    void ResetPosition();
    void Zoom(int direction);
    void ToggleGrid() { m_grid = !m_grid; }
    void ToggleAtmosphere() { m_atmosphere = !m_atmosphere; }
private:
    using Coord = std::int64_t;
    using Key = std::pair<Coord, Coord>;
    enum class Prop { None, Tree, Rock, Pillar, Grave };
    struct Tile { std::uint64_t hash; int biome; Prop prop; bool path; };
    struct Chunk { std::array<Tile, 64> tiles; };
    struct Npc { double x, y; int kind; float phase; };
    struct Drawable { double x, y; int kind; std::uint64_t hash; float phase; };
    static std::uint64_t Hash(Coord x, Coord y, std::uint64_t salt = 0);
    static Coord Cell(double coordinate);
    static Coord ChunkOf(Coord tile);
    static Tile MakeTile(Coord x, Coord y);
    void StreamChunks();
    void RefreshNpcs();
    bool Walkable(double x, double y) const;
    Point Project(double x, double y, float height = 0) const;
    bool Visible(Point p, float margin = 180) const;
    void DrawTile(Coord x, Coord y, const Tile& tile);
    void DrawProp(const Drawable& object);
    void DrawActor(const Drawable& actor);
    void DrawFire(double x, double y);
    void DrawUi();
    void Box(Point p, float halfWidth, float halfDepth, float height, Color color);
    void Diamond(Point p, float halfWidth, float halfDepth, Color color);
    PrototypeRenderer& m_renderer;
    std::map<Key, Chunk> m_chunks;
    std::vector<Npc> m_npcs;
    double m_x = 1.8, m_y = 2.6, m_cameraX = 1.8, m_cameraY = 2.6;
    float m_time = 0, m_zoom = 1.f, m_stride = 0, m_dialogTime = 0;
    bool m_grid = false, m_atmosphere = true, m_moving = false;
    int m_nearest = -1, m_radius = 0;
    Coord m_centerX = 0, m_centerY = 0;
    std::wstring m_speaker, m_dialog;
};
