#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

float PrototypeWorld::Scale() const
{
    return (std::min)(m_renderer.Width()/460.f,m_renderer.Height()/340.f)*m_zoom;
}

PrototypeWorld::V PrototypeWorld::View(V p) const
{
    const float x=p.x-m_cameraX,z=p.z-m_cameraZ,y=p.y-m_cameraHeight;
    const float right=x*std::cos(m_yaw)-z*std::sin(m_yaw);
    const float forward=x*std::sin(m_yaw)+z*std::cos(m_yaw);
    return {right,forward*std::sin(m_pitch)-y*std::cos(m_pitch),
            forward*std::cos(m_pitch)+y*std::sin(m_pitch)};
}

Point PrototypeWorld::Project(V p) const
{
    const V v=View(p);
    return {m_renderer.Width()*.5f+v.x*Scale(),m_renderer.Height()*.5f+v.y*Scale()};
}

void PrototypeWorld::DrawBackdrop()
{
    const float w=static_cast<float>(m_renderer.Width()),h=static_cast<float>(m_renderer.Height());
    for (int i=0;i<32;++i)
    {
        const float t=i/31.f;
        m_renderer.Rect(0,h*i/32.f,w,h/32.f+1,{.12f+t*.08f,.17f+t*.09f,.24f+t*.08f,1});
    }
    if (m_atmosphere && !m_scaleStudy && !m_layoutStudy)
    {
        m_renderer.Glow({w*.85f,h*.05f},w*.5f,h*.65f,{.36f,.44f,.59f,.12f});
        for (int i=0;i<10;++i)
        {
            const float x=w*(i*.14f-.1f),y=h*(.12f+.04f*std::sin(i*1.7f));
            m_renderer.Glow({x,y},w*.13f,h*.06f,{.30f,.36f,.43f,.12f});
        }
    }
}

void PrototypeWorld::Render()
{
    const float w=static_cast<float>(m_renderer.Width()),h=static_cast<float>(m_renderer.Height());
    const Point plaza=Project({0,2,220}),palace=Project({0,20,-40});
    // Cool overcast fill, with restrained warm accents anchored to city landmarks.
    std::array<ScreenLight,3> lights={{{w*.7f,h*.12f,w*1.3f,.16f,.64f,.78f,1.05f},
        {plaza.x,plaza.y,35*Scale(),.28f,1.35f,.78f,.32f},
        {palace.x,palace.y,24*Scale(),.18f,1.20f,.72f,.34f}}};
    if (m_scaleStudy) lights={{{w*.5f,h*.1f,w*1.5f,.20f,.9f,.95f,1.f},
                               {0,0,1,0,1,1,1},{0,0,1,0,1,1,1}}};
    if (m_streetStudy)
    {
        const Point a=Project({-8.6f,2.8f,-20.5f}),b=Project({8.6f,2.8f,20.5f});
        lights[1]={a.x,a.y,7*Scale(),.24f,1.2f,.75f,.34f};
        lights[2]={b.x,b.y,7*Scale(),.24f,1.2f,.75f,.34f};
    }
    if (m_marketStudy)
    {
        const Point a=Project({-16,2.8f,4}),b=Project({16,2.8f,4});
        lights[1]={a.x,a.y,8*Scale(),.24f,1.2f,.75f,.34f};
        lights[2]={b.x,b.y,8*Scale(),.24f,1.2f,.75f,.34f};
    }
    m_renderer.Begin(m_time,m_atmosphere && !m_layoutStudy,lights);
    DrawBackdrop();
    m_renderer.SetDepthEnabled(true);
    const float scale=Scale();
    const size_t cityFaces=m_faces.size();
    if (!m_layoutStudy) BuildPlayer();
    const auto drawFace=[&](const Face& face,float opacity) {
        std::array<Point,3> p;
        std::array<float,3> depth;
        for (size_t i=0;i<3;++i)
        {
            const V v=View(face.vertices[i]);
            p[i]={w*.5f+v.x*scale,h*.5f+v.y*scale};
            depth[i]=-v.z/1200.f;
        }
        if ((std::max)({p[0].x,p[1].x,p[2].x})<0 || (std::min)({p[0].x,p[1].x,p[2].x})>w ||
            (std::max)({p[0].y,p[1].y,p[2].y})<0 || (std::min)({p[0].y,p[1].y,p[2].y})>h) return;
        Color color=face.color; color.a*=opacity;
        m_renderer.DepthTriangle(p[0],p[1],p[2],depth[0],depth[1],depth[2],color);
    };
    struct TransparentFace { size_t index; float depth,opacity; };
    std::vector<TransparentFace> sorted;
    for (size_t i=0;i<m_faces.size();++i)
    {
        float opacity=1.f;
        for (const auto& building : m_fadeBuildings)
            if (i>=building.begin && i<building.end) { opacity=building.opacity; break; }
        if (opacity<.999f)
        {
            const auto& v=m_faces[i].vertices;
            sorted.push_back({i,(View(v[0]).z+View(v[1]).z+View(v[2]).z)/3,opacity});
            continue;
        }
        drawFace(m_faces[i],1.f);
    }
    if (!sorted.empty())
    {
        // Opaque terrain/player first. Keep depth testing, but don't let a transparent
        // wall write depth and hide the character. Sort all building faces far-to-near.
        std::stable_sort(sorted.begin(),sorted.end(),[](const TransparentFace& a,const TransparentFace& b) {
            return a.depth<b.depth;
        });
        m_renderer.SetDepthWrite(false);
        for (const auto& face : sorted) drawFace(m_faces[face.index],face.opacity);
        m_renderer.SetDepthWrite(true);
    }
    m_faces.resize(cityFaces); // Keep the static city intact; rebuild only the animated player.
    m_renderer.SetDepthEnabled(false);
    // Sparse animated mist softens the island's edge without covering the central avenue.
    if (m_atmosphere && !m_scaleStudy && !m_layoutStudy)
        for (int i=0;i<12;++i)
        {
            const float angle=i*6.2831853f/12+m_time*.003f;
            const Point p=Project({325*std::cos(angle),-12,285*std::sin(angle)});
            m_renderer.Glow(p,32*scale,12*scale,{.32f,.40f,.46f,.14f});
        }
    m_renderer.EndScene();
    // A small locator remains visible through tall buildings without changing their rendering.
    const Point player=Project({m_player.x,m_player.y+(m_scaleStudy ? StudyPlayerHeight+.3f : 3.6f),m_player.z});
    if (!m_layoutStudy && m_showHud && player.x>40 && player.x<w-40 && player.y>25 && player.y<h-100)
    {
        m_renderer.Rect(player.x-35,player.y-23,70,22,{.05f,.07f,.09f,.88f});
        m_renderer.Text(player.x-29,player.y-21,L"바바리안",{.94f,.81f,.50f,1},12,62);
        m_renderer.Polygon({{player.x-4,player.y-1},{player.x+4,player.y-1},
                            {player.x,player.y+4}},{.94f,.81f,.50f,1});
    }
    if (m_scaleStudy && m_labels) DrawStudyMeasures();
    if (m_labels && !m_scaleStudy && !m_layoutStudy)
        for (const auto& landmark : m_landmarks)
        {
            const Point p=Project(landmark.position);
            if (p.x<0 || p.x>w-174 || p.y<85 || p.y>h-100) continue;
            m_renderer.Rect(p.x-6,p.y-5,174,27,{.08f,.12f,.15f,.86f});
            m_renderer.Text(p.x,p.y,std::wstring(landmark.name),{.94f,.85f,.64f,1},14,164);
        }
    DrawHud();
    m_renderer.Flush(false);
}

bool PrototypeWorld::BuildingOccludesPlayer(const FadeBuilding& building) const
{
    if (!m_scaleStudy || building.begin>=building.end || building.end>m_faces.size()) return false;
    // Test several points on the player's visible body against the actual roof/facade
    // triangles. Camera-space XY is independent of zoom; Z distinguishes front/back.
    for (float height : {.25f,.55f,.90f})
        for (float side : {-.28f,0.f,.28f})
        {
            const V p=View({m_player.x+side*std::cos(m_yaw),m_player.y+StudyPlayerHeight*height,
                            m_player.z-side*std::sin(m_yaw)});
            for (size_t i=building.begin;i<building.end;++i)
            {
                const auto& face=m_faces[i];
                const V a=View(face.vertices[0]),b=View(face.vertices[1]),c=View(face.vertices[2]);
                const float area=(b.y-c.y)*(a.x-c.x)+(c.x-b.x)*(a.y-c.y);
                if (std::abs(area)<.00001f) continue;
                const float u=((b.y-c.y)*(p.x-c.x)+(c.x-b.x)*(p.y-c.y))/area;
                const float v=((c.y-a.y)*(p.x-c.x)+(a.x-c.x)*(p.y-c.y))/area;
                const float t=1-u-v;
                if (u>=0 && v>=0 && t>=0 && u*a.z+v*b.z+t*c.z>p.z+.03f) return true;
            }
        }
    return false;
}

void PrototypeWorld::UpdateBuildingFade(float dt)
{
    if (!m_scaleStudy) return;
    for (auto& building : m_fadeBuildings)
    {
        if (BuildingOccludesPlayer(building)) building.hold=.12f;
        else building.hold=(std::max)(0.f,building.hold-dt);
        const bool hidden=building.hold>0;
        const float target=hidden ? OccludedBuildingOpacity : 1.f;
        const float speed=(1.f-OccludedBuildingOpacity)/(hidden ? .20f : .32f);
        building.opacity+=(std::clamp)(target-building.opacity,-speed*dt,speed*dt);
    }
}
