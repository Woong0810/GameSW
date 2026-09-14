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
                    m_area==Area::Labyrinth ? Color{.018f,.034f,.055f,1} : Color{.08f,.085f,.09f,1});
    // Painter-order floor tiles also gives exposed front edges their correct overlap.
    for (int sum=-22;sum<=22;++sum)
        for (int x=-11;x<=11;++x)
        {
            const int y=sum-x;
            if (y<-11 || y>11 || !Ground(x,y)) continue;
            const Point p=Project(x+.5,y+.5);
            if (!Visible(p,80)) continue;
            const auto hash=Hash(x,y,1);
            Color color=m_area==Area::City ? Color{.35f,.36f,.34f,1} :
                        m_area==Area::Sanctuary ? Color{.34f,.28f,.20f,1} : Color{.20f,.28f,.34f,1};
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
            if (m_area==Area::Labyrinth && hash%8==0)
                m_renderer.Line({p.x-12*z,p.y-6*z},{p.x+5*z,p.y+8*z},2*z,{.08f,.13f,.15f,1});
            if (m_area==Area::Labyrinth && hash%5==0)
                Diamond({p.x+9*z,p.y+3*z},17*z,7*z,{.12f,.29f,.38f,.55f});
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
    if (m_area==Area::Sanctuary)
    {
        const Point fire=Project(0,0);
        Ring(fire,115*z,57*z,3*z,{.57f,.42f,.24f,1});
        for (int i=0;i<10;++i)
        {
            const float a=i*Pi/5;
            Diamond({fire.x+std::cos(a)*110*z,fire.y+std::sin(a)*54*z},
                    7*z,4*z,{.72f,.59f,.39f,1});
        }
        const Point arena=Project(4,0);
        Ring(arena,95*z,48*z,2*z,{.51f,.37f,.23f,1});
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
    case Kind::Road:
        Ring(p,44*z,22*z,3*z,Gold);
        m_renderer.Line({p.x-20*z,p.y},{p.x+20*z,p.y},3*z,Gold);
        m_renderer.Line({p.x+20*z,p.y},{p.x+9*z,p.y-8*z},3*z,Gold);
        break;
    case Kind::Hut:
        Box(p,66,37,38,{.30f,.22f,.15f,stone.a});
        m_renderer.Polygon({{p.x-78*z,p.y-34*z},{p.x-13*z,p.y-126*z},
                            {p.x+79*z,p.y-40*z},{p.x+8*z,p.y-5*z}},{.49f,.35f,.23f,stone.a});
        m_renderer.Polygon({{p.x-13*z,p.y-126*z},{p.x+8*z,p.y-5*z},{p.x-78*z,p.y-34*z}},
                            {.33f,.24f,.17f,stone.a});
        m_renderer.Polygon({{p.x+3*z,p.y-5*z},{p.x+13*z,p.y-56*z},{p.x+29*z,p.y-14*z}},
                            {.08f,.055f,.04f,stone.a});
        for (int side : {-1,1})
            m_renderer.Line({p.x-13*z,p.y-112*z},{p.x+side*80*z,p.y-23*z},3*z,Gold);
        break;
    case Kind::Totem:
        Box(p,17,10,110,{.33f,.23f,.16f,stone.a});
        for (int i=0;i<3;++i)
        {
            const float y=p.y-(24+i*30)*z;
            Diamond({p.x,y},16*z,10*z,{.67f,.48f,.29f,stone.a});
            m_renderer.Line({p.x-9*z,y},{p.x+9*z,y},3*z,{.17f,.12f,.09f,stone.a});
        }
        m_renderer.Line({p.x-28*z,p.y-126*z},{p.x,p.y-102*z},6*z,White);
        m_renderer.Line({p.x+28*z,p.y-126*z},{p.x,p.y-102*z},6*z,White);
        break;
    case Kind::Dummy:
        m_renderer.Line({p.x,p.y},{p.x,p.y-62*z},5*z,Gold);
        m_renderer.Line({p.x-25*z,p.y-42*z},{p.x+25*z,p.y-42*z},5*z,Gold);
        m_renderer.Ellipse({p.x,p.y-41*z},13*z,19*z,{.57f,.43f,.26f,1});
        m_renderer.Ellipse({p.x,p.y-68*z},9*z,10*z,{.66f,.53f,.34f,1});
        break;
    case Kind::Rest:
        Box(p,38,23,8,{.28f,.19f,.14f,1});
        Diamond({p.x,p.y-10*z},35*z,20*z,{.64f,.54f,.39f,1});
        break;
    case Kind::Rock:
        m_renderer.Polygon({{p.x-44*z,p.y},{p.x-35*z,p.y-44*z},
                            {p.x-6*z,p.y-69*z},{p.x+33*z,p.y-48*z},
                            {p.x+45*z,p.y},{p.x,p.y+22*z}},Shade(stone,.65f));
        m_renderer.Polygon({{p.x-6*z,p.y-69*z},{p.x+4*z,p.y-12*z},
                            {p.x+45*z,p.y},{p.x+33*z,p.y-48*z}},Shade(stone,.86f));
        break;
    case Kind::Core:
        m_renderer.Glow({p.x,p.y-75*z},160*z,170*z,{.17f,.57f,1.3f,.35f});
        m_renderer.Polygon({{p.x-34*z,p.y-8*z},{p.x-23*z,p.y-108*z},{p.x+4*z,p.y-152*z},
                            {p.x+32*z,p.y-84*z},{p.x+20*z,p.y+6*z}},{.24f,.75f,1.2f,stone.a});
        m_renderer.Polygon({{p.x+4*z,p.y-152*z},{p.x-2*z,p.y-40*z},{p.x+20*z,p.y+6*z},
                            {p.x+32*z,p.y-84*z}},{.50f,1.1f,1.6f,stone.a});
        Ring(p,50*z,25*z,2*z,m_surveyed ? Gold : Cyan);
        break;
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
        const auto& e=m_enemies[static_cast<size_t>(o.detail)];
        if (e.hp<=0)
        {
            Diamond(p,12*z,5*z,{.18f,.20f,.20f,.7f});
            Diamond({p.x,p.y-4*z},3*z,6*z,Shade(Cyan,.6f)); return;
        }
        Color body=e.flash>0 ? White : Color{.36f,.54f,.25f,1};
        const int maxHp=52;
        m_renderer.Rect(p.x-20*z,p.y-61*z,40*z,3*z,{.08f,.1f,.1f,1});
        m_renderer.Rect(p.x-20*z,p.y-61*z,40*z*e.hp/maxHp,3*z,Red);
        if (e.windup>0)
        {
            Ring(p,62*z,31*z,2*z,Red);
            m_renderer.Ellipse(p,(1-e.windup/.7f)*62*z,(1-e.windup/.7f)*31*z,{.8f,.13f,.1f,.22f});
        }
        const float bob=std::sin(m_time*3+o.detail)*3*z;
        m_renderer.Line({p.x-7*z,p.y-17*z+bob},{p.x-11*z,p.y},5*z,Shade(body,.65f));
        m_renderer.Line({p.x+7*z,p.y-17*z+bob},{p.x+11*z,p.y},5*z,Shade(body,.65f));
        m_renderer.Ellipse({p.x,p.y-22*z+bob},14*z,17*z,body);
        m_renderer.Ellipse({p.x,p.y-43*z+bob},15*z,13*z,Shade(body,1.15f));
        m_renderer.Polygon({{p.x-12*z,p.y-47*z+bob},{p.x-29*z,p.y-54*z+bob},
                            {p.x-15*z,p.y-34*z+bob}},body);
        m_renderer.Polygon({{p.x+12*z,p.y-47*z+bob},{p.x+29*z,p.y-54*z+bob},
                            {p.x+15*z,p.y-34*z+bob}},body);
        m_renderer.Line({p.x-7*z,p.y-44*z+bob},{p.x-3*z,p.y-43*z+bob},3*z,Gold);
        m_renderer.Line({p.x+3*z,p.y-43*z+bob},{p.x+7*z,p.y-44*z+bob},3*z,Gold);
        m_renderer.Line({p.x-14*z,p.y-14*z},{p.x+14*z,p.y-14*z},7*z,{.32f,.23f,.16f,1});
        const float strike=e.windup>0 ? 12*z : 0;
        m_renderer.Line({p.x+15*z,p.y-24*z},{p.x+28*z,p.y-41*z-strike},5*z,{.42f,.30f,.19f,1});
        Diamond({p.x+29*z,p.y-46*z-strike},7*z,13*z,{.58f,.57f,.49f,1});
        if (e.stun>0) Ring({p.x,p.y-69*z},15*z,5*z,2*z,{.47f,.96f,.37f,1});
        return;
    }
    const bool hero=o.kind==Kind::Hero;
    const bool barbarian=hero || o.kind==Kind::Elder || o.kind==Kind::Trainer ||
                         (o.kind==Kind::Guard && m_area==Area::Sanctuary);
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
    if (barbarian)
    {
        m_renderer.Line({p.x-17*z,p.y-40*z},{p.x-21*z,p.y-22*z},9*z,skin);
        m_renderer.Line({p.x+17*z,p.y-40*z},{p.x+22*z,p.y-24*z},9*z,skin);
        m_renderer.Polygon({{p.x-16*z,p.y-46*z},{p.x+17*z,p.y-46*z},{p.x+12*z,p.y-35*z},
                            {p.x+5*z,p.y-40*z},{p.x-6*z,p.y-34*z}}, {.66f,.59f,.43f,1});
        const float swing=hero && m_attack>0 ? std::sin((.42f-m_attack)*12)*18*z : 0;
        m_renderer.Line({p.x+20*z,p.y-14*z},{p.x+31*z+swing,p.y-61*z},4*z,Gold);
        m_renderer.Polygon({{p.x+25*z+swing,p.y-60*z},{p.x+44*z+swing,p.y-68*z},
                            {p.x+48*z+swing,p.y-44*z},{p.x+29*z+swing,p.y-47*z}}, {.73f,.78f,.77f,1});
        if (hero && m_attack>.18f) Ring({p.x,p.y-16*z},52*z,25*z,3*z,{1.3f,.93f,.48f,.5f});
        if (hero) Ring(p,22*z,11*z,z,Gold);
        // Tribal paint makes the temporary barbarian silhouette distinct.
        m_renderer.Line({p.x-18*z,p.y-38*z},{p.x-22*z,p.y-30*z},3*z,{.52f,.18f,.12f,1});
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
    const bool cave=m_area==Area::Labyrinth;
    const bool sanctuary=m_area==Area::Sanctuary;
    const Point player=Project(m_x,m_y,35);
    const Point feature=cave ? Project(6,-5,85) : sanctuary ? Project(0,0,45) : Project(0,-2,80);
    const Point secondary=cave ? Project(-5,-4,30) : sanctuary ? Project(0,-5,60) : Project(-5,4,50);
    const std::array<ScreenLight,3> lights={{{player.x,player.y,220*m_zoom,.75f},
        {feature.x,feature.y,430*m_zoom,1.2f,sanctuary ? 1.9f : .35f,sanctuary ? .9f : 1.3f,sanctuary ? .3f : 1.8f},
        {secondary.x,secondary.y,270*m_zoom,.8f,cave ? .35f : 1.9f,cave ? .8f : 1.13f,cave ? 1.6f : .42f}}};
    m_renderer.Begin(m_time,m_atmosphere,lights);
    DrawGround();
    auto objects=Scenery();
    if (m_area==Area::City)
        for (int x=-9;x<=9;++x) Box(Project(x+.5,-6.7),45,22,64,{.25f,.31f,.35f,1});
    else
    {
        for (int y=-10;y<=10;++y)
            for (int x=-10;x<=10;++x)
            {
                const bool edge=!Ground(x,y) &&
                    (Ground(x+1,y)||Ground(x-1,y)||Ground(x,y+1)||Ground(x,y-1));
                if (edge) objects.push_back({x+.5,y+.5,cave ? Kind::Rock : Kind::Totem});
            }
    }
    if (cave)
    {
        for (const auto& trap : m_traps)
        {
            Point p=Project(trap.x,trap.y);
            Ring(p,26*m_zoom,13*m_zoom,2*m_zoom,{.55f,.85f,.30f,1});
            m_renderer.Line({p.x-15*m_zoom,p.y-6*m_zoom},{p.x+15*m_zoom,p.y+6*m_zoom},
                            3*m_zoom,Gold);
        }
        for (size_t i=0;i<m_enemies.size();++i)
            objects.push_back({m_enemies[i].x,m_enemies[i].y,Kind::Enemy,static_cast<int>(i)});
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
            m_renderer.Rect(x,y,1.4f,1.4f,cave ? Color{.38f,.78f,1,.3f} : Color{.86f,.60f,.28f,.25f});
        }
    m_renderer.EndScene();
    // Labels are kept sharp and use the same positions as interactions and collision.
    if (m_showHud && !m_dead)
        for (const auto& target : Targets())
        {
            const Point p=Project(target.x,target.y,92);
            if (Visible(p,20))
                m_renderer.Text(p.x-60*m_zoom,p.y,std::wstring(target.label),
                                cave ? Cyan : Gold,13*m_zoom,160*m_zoom);
        }
    DrawUi();
    m_renderer.Flush(false);
}
