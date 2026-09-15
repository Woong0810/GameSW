#pragma once
#include "PrototypeRenderer.h"
#include <array>
#include <cstdint>
#include <vector>

// Rafdonia-only architectural blockout. All geometry is generated locally.
class PrototypeWorld
{
public:
    explicit PrototypeWorld(PrototypeRenderer& renderer);
    void Update(float dt, float horizontal, float vertical, bool fast);
    void Render();
    void Zoom(int direction);
    void Rotate(int direction);
    void Focus(int view);
    void TogglePitch();
    void ToggleGrid() { m_labels = !m_labels; }
    void ToggleAtmosphere() { m_atmosphere = !m_atmosphere; }
    void ToggleHud() { m_showHud = !m_showHud; }
private:
    struct V { float x, y, z; };
    struct Face { std::array<V,3> vertices; Color color; };
    struct Landmark { V position; const wchar_t* name; };
    static std::uint32_t Hash(int value);
    static Color Tint(Color color, float amount);
    void Tri(V a,V b,V c,Color color,bool shade=true);
    void Quad(V a,V b,V c,V d,Color color,bool shade=true);
    void Box(V base,float width,float depth,float height,Color color,float angle=0);
    void Cylinder(V base,float radius,float height,Color color,int segments=32,float topRadius=-1);
    void Ring(float inner,float outer,float height,Color color,int segments=160);
    void House(V base,float width,float depth,float height,Color roof,float angle);
    void Tower(V base,float width,float height);
    void Tree(V base,float height);
    void Arch(V base,float span,float height,float depth,float angle=0);
    void Wall(float radius,float base,float height,int sections);
    void Fountain(V base,float radius);
    void BuildCity();
    float Scale() const;
    V View(V point) const;
    Point Project(V point) const;
    void DrawBackdrop();
    void DrawHud();
    PrototypeRenderer& m_renderer;
    std::vector<Face> m_faces;
    std::vector<Landmark> m_landmarks;
    float m_time=0, m_zoom=1, m_yaw=.12f, m_pitch=.65f;
    float m_cameraX=0, m_cameraZ=5, m_cameraHeight=12;
    bool m_labels=false, m_atmosphere=true, m_showHud=true;
    int m_view=1, m_houses=0;
};
