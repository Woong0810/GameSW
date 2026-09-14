#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float Pi = 3.14159265f;
    constexpr Color Gold = {.85f,.68f,.39f,1}, Ink = {.035f,.049f,.064f,.95f};
    constexpr Color White = {.87f,.87f,.79f,1}, Muted = {.53f,.61f,.63f,1};
    constexpr Color Cyan = {.35f,.80f,.91f,1}, Red = {.86f,.28f,.22f,1};
    Color Shade(Color c,float f) { return {c.r*f,c.g*f,c.b*f,c.a}; }
}

Point PrototypeWorld::Project(double x,double y,float height) const
{
    const double dx=x-m_cameraX,dy=y-m_cameraY;
    return {m_renderer.Width()*.5f+static_cast<float>(dx-dy)*46*m_zoom,
            m_renderer.Height()*.53f+static_cast<float>(dx+dy)*23*m_zoom-height*m_zoom};
}

bool PrototypeWorld::Visible(Point p,float margin) const
{
    return p.x>-margin*m_zoom && p.x<m_renderer.Width()+margin*m_zoom &&
           p.y>-margin*m_zoom && p.y<m_renderer.Height()+margin*m_zoom;
}

void PrototypeWorld::Diamond(Point p,float w,float d,Color color)
{
    m_renderer.Polygon({{p.x,p.y-d},{p.x+w,p.y},{p.x,p.y+d},{p.x-w,p.y}},color);
}

void PrototypeWorld::Box(Point p,float w,float d,float height,Color color)
{
    const float z=m_zoom; w*=z; d*=z; height*=z;
    m_renderer.Polygon({{p.x-w,p.y-height},{p.x,p.y+d-height},{p.x,p.y+d},{p.x-w,p.y}},Shade(color,.57f));
    m_renderer.Polygon({{p.x,p.y+d-height},{p.x+w,p.y-height},{p.x+w,p.y},{p.x,p.y+d}},Shade(color,.79f));
    Diamond({p.x,p.y-height},w,d,color);
}

void PrototypeWorld::Ring(Point p,float rx,float ry,float thickness,Color color,float phase)
{
    for (int i=0;i<64;++i)
    {
        const float a=i*Pi/32+phase,b=(i+1)*Pi/32+phase;
        m_renderer.Line({p.x+std::cos(a)*rx,p.y+std::sin(a)*ry},
                        {p.x+std::cos(b)*rx,p.y+std::sin(b)*ry},thickness,color);
    }
}

void PrototypeWorld::DrawGround()
{
    const float z=m_zoom;
    m_renderer.Rect(0,0,static_cast<float>(m_renderer.Width()),static_cast<float>(m_renderer.Height()),
                    m_area==Area::City ? Color{.10f,.14f,.19f,1} : Color{.035f,.058f,.075f,1});
    // Painter-order floor tiles also gives exposed front edges their correct overlap.
    for (int sum=-22;sum<=22;++sum)
        for (int x=-11;x<=11;++x)
        {
            const int y=sum-x;
            if (y<-11 || y>11 || !Ground(x,y)) continue;
            const Point p=Project(x+.5,y+.5);
            if (!Visible(p,80)) continue;
            const auto hash=Hash(x,y,m_depth);
            Color color=m_area==Area::City ? Color{.35f,.36f,.34f,1} :
                        m_area==Area::Rift ? Color{.25f,.25f,.34f,1} : Color{.24f,.32f,.32f,1};
            const bool avenue=std::abs(x-y)<2 || (x*x+(y+2)*(y+2)<8);
            if (m_area==Area::City && avenue) color={.49f,.44f,.35f,1};
            color=Shade(color,.85f+static_cast<float>(hash%17)*.015f);
            if (!Ground(x+1,y))
                m_renderer.Polygon({{p.x,p.y+23*z},{p.x+46*z,p.y},{p.x+46*z,p.y+28*z},{p.x,p.y+51*z}},Shade(color,.42f));
            if (!Ground(x,y+1))
                m_renderer.Polygon({{p.x-46*z,p.y},{p.x,p.y+23*z},{p.x,p.y+51*z},{p.x-46*z,p.y+28*z}},Shade(color,.3f));
            Diamond(p,46.4f*z,23.4f*z,color);
            m_renderer.Line({p.x-45*z,p.y},{p.x,p.y-22*z},z,Shade(color,1.23f));
            for (int n=0;n<3;++n)
            {
                const float ox=(static_cast<int>((hash>>(n*7))%35)-17)*z;
                const float oy=(static_cast<int>((hash>>(n*5+3))%15)-7)*z;
                Diamond({p.x+ox,p.y+oy},(9+n*3)*z,(4+n)*z,Shade(color,.78f));
            }
            if (m_area!=Area::City && hash%8==0)
                m_renderer.Line({p.x-12*z,p.y-6*z},{p.x+5*z,p.y+8*z},2*z,{.08f,.13f,.15f,1});
            if (m_grid) Ring(p,5*z,3*z,z,Cyan);
        }
    if (m_area==Area::City)
    {
        const Point p=Project(0,-2);
        Ring(p,148*z,74*z,2*z,Shade(Gold,.68f));
        Ring(p,132*z,66*z,z,Shade(Gold,.8f));
        for (int i=0;i<12;++i)
        {
            const float a=i*Pi/6;
            m_renderer.Line({p.x+std::cos(a)*135*z,p.y+std::sin(a)*67*z},
                            {p.x+std::cos(a)*146*z,p.y+std::sin(a)*73*z},3*z,Gold);
        }
    }
}

void PrototypeWorld::DrawPortal(Point p,Color color,bool open,float size)
{
    const float z=m_zoom*size;
    m_renderer.Ellipse({p.x,p.y+3*z},77*z,30*z,{.01f,.025f,.04f,.65f});
    // Pale stone jambs bracket a deep, animated aperture.
    for (float side : {-1.f,1.f})
    {
        Box({p.x+side*62*z,p.y},19*size,12*size,14*size,{.42f,.46f,.46f,1});
        Box({p.x+side*62*z,p.y-14*z},12*size,8*size,122*size,{.50f,.54f,.53f,1});
        Box({p.x+side*62*z,p.y-136*z},18*size,10*size,9*size,{.60f,.59f,.51f,1});
        for (int i=0;i<5;++i)
            m_renderer.Line({p.x+side*65*z,p.y-(25+i*22)*z},{p.x+side*59*z,p.y-(25+i*22)*z},2*z,Gold);
    }
    const Point center={p.x,p.y-76*z};
    m_renderer.Ellipse(center,51*z,77*z,{.022f,.045f,.08f,1});
    Ring(center,54*z,79*z,4*z,{.38f,.46f,.50f,1});
    if (!open) { Ring(center,46*z,70*z,z,Shade(color,.35f)); return; }
    Color glow=color; glow.a=.33f;
    m_renderer.Glow(center,99*z,112*z,glow);
    for (int i=0;i<5;++i)
    {
        const float f=.5f+.1f*i,pulse=1.f+.03f*std::sin(m_time*2+i);
        Color ring=Shade(color,1.1f+i*.18f); ring.a=.38f+.1f*i;
        Ring(center,48*z*f*pulse,70*z*f,1.5f*z,ring);
    }
    for (int i=0;i<23;++i)
    {
        const float phase=m_time*.5f+i*2.4f;
        Point q={center.x+std::cos(phase)*43*z,center.y+std::sin(phase)*65*z};
        Diamond(q,2*z,4*z,Shade(color,2.f));
    }
    m_renderer.Glow({p.x,p.y+4*z},110*z,35*z,glow);
}

void PrototypeWorld::DrawProp(const Drawable& o)
{
    Point p=Project(o.x,o.y);
    if (!Visible(p)) return;
    const float z=m_zoom;
    Color stone={.40f,.45f,.45f,1};
    const Point hero=Project(m_x,m_y);
    if (p.y>hero.y && p.y-hero.y<170*z && std::abs(p.x-hero.x)<60*z) stone.a=.4f;
    switch (o.kind)
    {
    case Kind::Portal: DrawPortal(p,Cyan,m_gateOpen); break;
    case Kind::ExitPortal: DrawPortal(p,Cyan,true,.66f); break;
    case Kind::RiftPortal: DrawPortal(p,{.74f,.43f,.98f,1},m_firstKills>0,.74f); break;
    case Kind::Tower:
        Box(p,48,26,24,stone);
        Box({p.x,p.y-24*z},34,21,156,stone);
        for (int i=0;i<6;++i)
            m_renderer.Line({p.x-32*z,p.y-(35+i*24)*z},{p.x,p.y-(14+i*24)*z},z,Shade(stone,.45f));
        Box({p.x,p.y-180*z},45,25,14,Shade(stone,1.1f));
        for (int i=-1;i<=1;++i) Box({p.x+i*27*z,p.y-193*z},9,8,16,stone);
        m_renderer.Polygon({{p.x+4*z,p.y-150*z},{p.x+27*z,p.y-140*z},{p.x+27*z,p.y-80*z},
                            {p.x+16*z,p.y-91*z},{p.x+4*z,p.y-92*z}},{.29f,.15f,.18f,stone.a});
        Diamond({p.x+16*z,p.y-123*z},5*z,9*z,Gold);
        break;
    case Kind::Column:
        Box(p,22,13,12,stone);
        Box({p.x,p.y-12*z},12,8,75,Shade(stone,1.1f));
        Box({p.x,p.y-87*z},18,12,8,stone);
        break;
    case Kind::Shop:
        Box(p,58,33,34,{.34f,.28f,.22f,1});
        for (int side : {-1,1})
            m_renderer.Line({p.x+side*52*z,p.y},{p.x+side*52*z,p.y-106*z},4*z,{.31f,.28f,.24f,1});
        m_renderer.Polygon({{p.x-66*z,p.y-81*z},{p.x-15*z,p.y-119*z},{p.x+62*z,p.y-88*z},
                            {p.x+8*z,p.y-56*z}},{.37f,.20f,.21f,1});
        for (int i=0;i<4;++i)
            m_renderer.Line({p.x+(-55+i*23)*z,p.y+(-86+i*8)*z},
                            {p.x+(-13+i*20)*z,p.y+(-116+i*8)*z},6*z,{.63f,.48f,.32f,.7f});
        for (int i=0;i<4;++i) Box({p.x+(-30+i*17)*z,p.y-29*z},7,5,8,{.55f,.48f,.32f,1});
        break;
    case Kind::Brazier:
        Box(p,16,10,9,stone); Box({p.x,p.y-9*z},7,5,35,stone);
        m_renderer.Ellipse({p.x,p.y-43*z},18*z,8*z,{.44f,.34f,.22f,1});
        m_renderer.Glow({p.x,p.y-53*z},60*z,67*z,{1,.43f,.10f,.30f});
        for (int i=0;i<3;++i)
            m_renderer.Polygon({{p.x+(-14+i*8)*z,p.y-45*z},
                                {p.x+(-5+i*5+std::sin(m_time*5+i)*3)*z,p.y-(69+i*7)*z},
                                {p.x+(-2+i*8)*z,p.y-43*z}},{1.5f,.83f,.24f,.9f});
        break;
    case Kind::Crate:
        Box(p,23,14,26,{.35f,.30f,.23f,1});
        m_renderer.Line({p.x-20*z,p.y-25*z},{p.x-2*z,p.y+10*z},3*z,{.55f,.44f,.29f,1});
        break;
    case Kind::Crystal:
        m_renderer.Glow({p.x,p.y-14*z},33*z,35*z,{.18f,.65f,.8f,.18f});
        for (int i=0;i<3;++i)
            m_renderer.Polygon({{p.x+(i-1)*13*z,p.y+4*z},{p.x+(i-1)*11*z,p.y-(24+i*9)*z},
                                {p.x+(i-1)*13*z+9*z,p.y-5*z}},{.35f,.7f,.76f,.85f});
        break;
    default: break;
    }
}

void PrototypeWorld::DrawActor(const Drawable& o)
{
    Point p=Project(o.x,o.y); if (!Visible(p,100)) return;
    const float z=m_zoom;
    m_renderer.Ellipse({p.x,p.y+2*z},20*z,8*z,{.01f,.02f,.025f,.65f});
    if (o.kind==Kind::Enemy)
    {
        const auto& e=CurrentFloor().enemies[static_cast<size_t>(o.detail)];
        if (e.hp<=0)
        {
            Diamond(p,12*z,5*z,{.18f,.20f,.20f,.7f});
            Diamond({p.x,p.y-4*z},3*z,6*z,Shade(Cyan,.6f)); return;
        }
        const Color colors[]={{.44f,.53f,.46f,1},{.58f,.31f,.29f,1},{.31f,.61f,.68f,1}};
        Color body=e.flash>0 ? White : colors[e.species];
        const int maxHp=48+e.species*10+(std::min)(m_depth-1,15)*4;
        m_renderer.Rect(p.x-20*z,p.y-61*z,40*z,3*z,{.08f,.1f,.1f,1});
        m_renderer.Rect(p.x-20*z,p.y-61*z,40*z*e.hp/maxHp,3*z,Red);
        if (e.windup>0)
        {
            Ring(p,62*z,31*z,2*z,Red);
            m_renderer.Ellipse(p,(1-e.windup/.7f)*62*z,(1-e.windup/.7f)*31*z,{.8f,.13f,.1f,.22f});
        }
        const float bob=std::sin(m_time*3+o.detail)*3*z;
        if (e.species==0)
        {
            Box({p.x,p.y+bob},22,13,24,body);
            Box({p.x,p.y-24*z+bob},14,9,16,Shade(body,1.2f));
        }
        else
        {
            m_renderer.Ellipse({p.x,p.y-18*z+bob},25*z,16*z,body);
            m_renderer.Polygon({{p.x-18*z,p.y-23*z+bob},{p.x-13*z,p.y-52*z+bob},{p.x-1*z,p.y-26*z+bob}},body);
            m_renderer.Polygon({{p.x+5*z,p.y-24*z+bob},{p.x+18*z,p.y-49*z+bob},{p.x+22*z,p.y-19*z+bob}},body);
        }
        m_renderer.Line({p.x-8*z,p.y-28*z+bob},{p.x-3*z,p.y-28*z+bob},3*z,Shade(Red,1.7f));
        m_renderer.Line({p.x+4*z,p.y-28*z+bob},{p.x+9*z,p.y-28*z+bob},3*z,Shade(Red,1.7f));
        return;
    }
    const bool hero=o.kind==Kind::Hero;
    const bool guard=o.kind==Kind::Guard;
    const float step=hero && m_moving && !m_dialogOpen ? std::sin(m_stride)*3*z : 0;
    Color cloth=hero ? Color{.42f,.27f,.19f,1} : guard ? Color{.36f,.39f,.44f,1} :
                o.kind==Kind::Priest ? Color{.76f,.73f,.58f,1} : Color{.29f,.42f,.45f,1};
    if (hero && m_invulnerable>0 && std::sin(m_time*32)>0) cloth=White;
    m_renderer.Line({p.x-7*z,p.y-19*z},{p.x-8*z,p.y+step},7*z,Shade(cloth,.5f));
    m_renderer.Line({p.x+7*z,p.y-19*z},{p.x+8*z,p.y-step},7*z,Shade(cloth,.6f));
    m_renderer.Polygon({{p.x-14*z,p.y-44*z},{p.x+14*z,p.y-44*z},{p.x+12*z,p.y-13*z},
                        {p.x-12*z,p.y-13*z}},cloth);
    const Color skin={.65f,.47f,.33f,1};
    if (hero)
    {
        m_renderer.Line({p.x-17*z,p.y-40*z},{p.x-21*z,p.y-22*z},9*z,skin);
        m_renderer.Line({p.x+17*z,p.y-40*z},{p.x+22*z,p.y-24*z},9*z,skin);
        m_renderer.Polygon({{p.x-16*z,p.y-46*z},{p.x+17*z,p.y-46*z},{p.x+12*z,p.y-35*z},
                            {p.x+5*z,p.y-40*z},{p.x-6*z,p.y-34*z}}, {.66f,.59f,.43f,1});
        const float swing=m_attack>0 ? std::sin((.42f-m_attack)*12)*18*z : 0;
        m_renderer.Line({p.x+20*z,p.y-14*z},{p.x+31*z+swing,p.y-61*z},4*z,Gold);
        m_renderer.Polygon({{p.x+25*z+swing,p.y-60*z},{p.x+44*z+swing,p.y-68*z},
                            {p.x+48*z+swing,p.y-44*z},{p.x+29*z+swing,p.y-47*z}}, {.73f,.78f,.77f,1});
        if (m_attack>.18f) Ring({p.x,p.y-16*z},52*z,25*z,3*z,{1.3f,.93f,.48f,.5f});
        Ring(p,22*z,11*z,z,Gold);
    }
    else
    {
        m_renderer.Line({p.x+21*z,p.y},{p.x+21*z,p.y-72*z},3*z,Gold);
        Diamond({p.x+21*z,p.y-74*z},5*z,10*z,guard ? White : Gold);
    }
    m_renderer.Ellipse({p.x,p.y-53*z},10*z,12*z,guard ? Shade(cloth,1.4f) : skin);
    m_renderer.Rect(p.x-10*z,p.y-65*z,20*z,7*z,hero ? Color{.25f,.18f,.14f,1} : Shade(cloth,.7f));
    m_renderer.Line({p.x-5*z,p.y-54*z},{p.x+5*z,p.y-54*z},2*z,{.10f,.11f,.12f,1});
    m_renderer.Line({p.x-12*z,p.y-21*z},{p.x+12*z,p.y-21*z},4*z,{.22f,.19f,.15f,1});
    Diamond({p.x,p.y-21*z},3*z,4*z,Gold);
}

void PrototypeWorld::Render()
{
    const Point player=Project(m_x,m_y,35);
    const Point portal=m_area==Area::City ? Project(0,-2,80) : Project(-7,5,55);
    const Point fire=m_area==Area::City ? Project(-5,4,50) : Project(0,0,50);
    const std::array<ScreenLight,3> lights={{{player.x,player.y,210*m_zoom,.55f},
        {portal.x,portal.y,390*m_zoom,1.1f,.35f,1.3f,1.8f},
        {fire.x,fire.y,300*m_zoom,1.0f}}};
    m_renderer.Begin(m_time,m_atmosphere,lights);
    DrawGround();
    std::vector<Drawable> objects;
    if (m_area==Area::City)
    {
        // Rear ramparts remain behind the plaza's actors and portal.
        for (int x=-9;x<=9;++x) Box(Project(x+.5,-6.7),45,22,64,{.25f,.31f,.35f,1});
        objects={{-6,-5,Kind::Tower},{6,-5,Kind::Tower},{-3,-4,Kind::Column},{3,-4,Kind::Column},
                 {-4,0,Kind::Shop},{4,0,Kind::Column},{-5,4,Kind::Brazier},{5,4,Kind::Brazier},
                 {0,-2,Kind::Portal},{-3,1,Kind::Clerk},{4,1,Kind::Priest},{3,4,Kind::Scout},
                 {-2,-2,Kind::Guard},{2,-2,Kind::Guard},{-5,1,Kind::Crate},{-5,2,Kind::Crate}};
    }
    else
    {
        // Short wall sections make holes legible without hiding the combat area.
        for (int y=-10;y<=10;++y)
            for (int x=-10;x<=10;++x)
            {
                if (!Ground(x,y) && Ground(x,y+1)) Box(Project(x+.5,y+.5),45,22,30,{.24f,.30f,.31f,1});
                if (Ground(x,y) && Hash(x,y,m_depth)%29==0 && std::abs(x)>2 && std::abs(y)>2)
                    objects.push_back({x+.85,y+.85,Kind::Crystal});
            }
        objects.push_back({-7,5,Kind::ExitPortal});
        objects.push_back({0,0,Kind::Brazier});
        if (m_area==Area::Labyrinth)
        {
            objects.push_back({7,-5,Kind::ExitPortal});
            objects.push_back({5,5,Kind::RiftPortal});
        }
        auto& enemies=CurrentFloor().enemies;
        for (size_t i=0;i<enemies.size();++i) objects.push_back({enemies[i].x,enemies[i].y,Kind::Enemy,static_cast<int>(i)});
    }
    if (!m_dead) objects.push_back({m_x,m_y,Kind::Hero});
    std::stable_sort(objects.begin(),objects.end(),[](const Drawable& a,const Drawable& b) { return a.x+a.y<b.x+b.y; });
    for (const auto& o : objects)
        if (o.kind<=Kind::Enemy) DrawActor(o); else DrawProp(o);
    if (m_atmosphere)
        for (int i=0;i<45;++i)
        {
            const float x=std::fmod(i*137.f+m_time*(2+i%4),static_cast<float>(m_renderer.Width()));
            const float y=std::fmod(i*71.f+m_time*(3+i%3),static_cast<float>(m_renderer.Height()));
            m_renderer.Rect(x,y,1.4f,1.4f,{.62f,.74f,.77f,.22f});
        }
    m_renderer.EndScene();
    DrawUi();
    m_renderer.Flush(false);
}
