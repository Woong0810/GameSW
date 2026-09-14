#pragma once
#include "PrototypeRenderer.h"
#include <array>
#include <cstdint>
#include <random>
#include <vector>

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
    void UseTrap();
    void UseMedicine();
    void WaitForOpening();
    void RestartAfterDeath();
    void Zoom(int direction);
    void ToggleGrid() { m_grid = !m_grid; }
    void ToggleAtmosphere() { m_atmosphere = !m_atmosphere; }
    void ToggleHud() { m_showHud = !m_showHud; }
private:
    enum class Area { Sanctuary, City, Labyrinth };
    enum class Kind { Hero, Guard, Clerk, Priest, Scout, Elder, Trainer, Enemy,
                      Tower, Shop, Column, Brazier, Portal, ExitPortal, Crate, Crystal,
                      Hut, Totem, Dummy, Rest, Road, Core, Rock };
    struct Enemy
    {
        double x, y;
        int hp = 52;
        float cooldown = .8f, windup = 0, flash = 0, stun = 0, poisonCooldown = 0;
    };
    struct Drawable { double x, y; Kind kind; int detail = 0; };
    struct Trap { double x, y; float remaining; };
    enum class Interaction { None, Enter, Guild, Shrine, Scout, Return, ToCity,
                             ToSanctuary, Elder, Trainer, Rest, Survey, Supplies };
    struct Target { Interaction action; double x, y; const wchar_t* label; };
    static std::uint64_t Hash(int x, int y, int seed);
    static const wchar_t* EssenceName(int type);
    bool Ground(int x, int y) const;
    bool Walkable(double x, double y) const;
    bool ClearPath(double ax, double ay, double bx, double by) const;
    void Move(double& x, double& y, double dx, double dy) const;
    void CreateCave();
    void Enter(Area area);
    void ResetRun();
    std::vector<Drawable> Scenery() const;
    std::vector<Target> Targets() const;
    Target NearestTarget() const;
    const wchar_t* AreaName() const;
    std::wstring Objective() const;
    void Say(const std::wstring& speaker, const std::wstring& words);
    void Toast(const std::wstring& words);
    int Slots() const { return m_level; }
    int EssenceCount(int type) const;
    int CombatPower() const;
    int RemovalCost() const { return 15 * (m_removals + 1); }
    void Defeat(Enemy& enemy);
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
    Area m_area = Area::Sanctuary;
    std::vector<Enemy> m_enemies;
    std::vector<Trap> m_traps;
    std::array<int, 3> m_essences = {{-1, -1, -1}};
    std::vector<int> m_pending;
    std::mt19937 m_random{std::random_device{}()};
    double m_x = 0, m_y = 3, m_cameraX = 0, m_cameraY = 2;
    float m_time = 0, m_zoom = .95f, m_stride = 0, m_toastTime = 0;
    float m_attack = 0, m_invulnerable = 0, m_trapCooldown = 0, m_medicineCooldown = 0;
    int m_month = 1, m_health = 100, m_stones = 0, m_coins = 0;
    int m_level = 1, m_experience = 0, m_body = 10, m_mind = 5, m_soul = 1;
    int m_kills = 0, m_medicines = 2, m_removals = 0;
    bool m_firstKill = false, m_questAccepted = false, m_surveyed = false, m_reported = false;
    bool m_suppliesTaken = false, m_trained = false, m_resolveEarned = false;
    bool m_dead = false, m_gateOpen = true, m_moving = false;
    bool m_grid = false, m_atmosphere = true, m_showHud = true, m_dialogOpen = false;
    std::wstring m_speaker, m_dialog, m_toast;
};
