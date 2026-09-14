#pragma once
#include "PrototypeRenderer.h"
#include <array>
#include <cstdint>
#include <map>
#include <vector>

// Session/gameplay state. Scene drawing lives separately in PrototypeScene.cpp.
class PrototypeWorld
{
public:
    explicit PrototypeWorld(PrototypeRenderer& renderer);
    void Update(float dt, float horizontal, float vertical, bool running);
    void Render();
    void Interact();
    void Attack();
    void Absorb(int slot);
    void RemoveEssence();
    void WaitForOpening();
    void RestartAfterDeath();
    void Zoom(int direction);
    void ToggleGrid() { m_grid = !m_grid; }
    void ToggleAtmosphere() { m_atmosphere = !m_atmosphere; }
    void ToggleHud() { m_showHud = !m_showHud; }
private:
    enum class Area { City, Labyrinth, Rift };
    enum class Kind { Hero, Guard, Clerk, Priest, Scout, Enemy, Tower, Shop,
                      Column, Brazier, Portal, RiftPortal, ExitPortal, Crate, Crystal };
    struct Enemy
    {
        double x, y;
        int species, hp;
        float cooldown = .8f, windup = 0, flash = 0;
    };
    struct Floor { std::vector<Enemy> enemies; };
    struct Drawable { double x, y; Kind kind; int detail = 0; };
    enum class Interaction { None, Enter, Guild, Shrine, Scout, Return, Descend, Rift };
    struct Target { Interaction action; double x, y; const wchar_t* label; };
    static std::uint64_t Hash(int x, int y, int depth);
    static const wchar_t* EssenceName(int species);
    bool Ground(int x, int y) const;
    bool Walkable(double x, double y) const;
    bool ClearPath(double ax, double ay, double bx, double by) const;
    void Move(double& x, double& y, double dx, double dy) const;
    Floor& CurrentFloor();
    void Enter(Area area);
    Target NearestTarget() const;
    void Say(const std::wstring& speaker, const std::wstring& words);
    void Toast(const std::wstring& words);
    int Slots() const { return m_firstKills >= 2 ? 3 : 2; }
    int EssenceCount(int type) const;
    void Die();
    Point Project(double x, double y, float height = 0) const;
    bool Visible(Point p, float margin = 250) const;
    void Diamond(Point p, float w, float d, Color color);
    void Box(Point p, float w, float d, float height, Color color);
    void Ring(Point p, float rx, float ry, float thickness, Color color, float phase = 0);
    void DrawGround();
    void DrawProp(const Drawable& object);
    void DrawActor(const Drawable& actor);
    void DrawPortal(Point p, Color color, bool open, float size = 1.f);
    void DrawUi();
    void DrawMap(float x, float y, float scale);
    PrototypeRenderer& m_renderer;
    Area m_area = Area::City;
    std::map<int, Floor> m_floors;
    std::array<int, 3> m_essences = {{-1, -1, -1}};
    std::array<bool, 3> m_seen = {};
    std::vector<int> m_pending;
    double m_x = 1.5, m_y = 3, m_cameraX = 1.5, m_cameraY = 1;
    float m_time = 0, m_zoom = .95f, m_stride = 0, m_toastTime = 0;
    float m_attack = 0, m_invulnerable = 0;
    int m_depth = 1, m_month = 1, m_health = 100, m_stones = 0, m_firstKills = 0;
    bool m_dead = false, m_gateOpen = true, m_moving = false;
    bool m_grid = false, m_atmosphere = true, m_showHud = true, m_dialogOpen = false;
    std::wstring m_speaker, m_dialog, m_toast;
};
