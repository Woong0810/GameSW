#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float Pi=3.14159265359f;
    constexpr Color Stone={.47f,.49f,.48f,1}, Trim={.61f,.60f,.54f,1};
    constexpr Color Roof={.13f,.19f,.25f,1}, Gold={.52f,.39f,.19f,1};
    constexpr Color Window={.07f,.11f,.15f,1}, Green={.18f,.25f,.20f,1};
    constexpr Color WarmWindow={.95f,.65f,.30f,1};
    constexpr Color Paving={.43f,.44f,.41f,1}, Water={.13f,.28f,.32f,1};
}

PrototypeWorld::PrototypeWorld(PrototypeRenderer& renderer) : m_renderer(renderer)
{
    auto& post=m_renderer.Post();
    post.exposure=.95f; post.environmentStrength=.72f; post.bloomStrength=.10f;
    post.vignetteStrength=.34f; post.edgeBlurStrength=.18f;
    post.edgeStart=.85f; post.edgeEnd=1.45f;
    BuildCity();
    FollowPlayer();
}

std::uint32_t PrototypeWorld::Hash(int value)
{
    std::uint32_t x=static_cast<std::uint32_t>(value)+0x9e3779b9U;
    x=(x^(x>>16))*0x85ebca6bU; x=(x^(x>>13))*0xc2b2ae35U;
    return x^(x>>16);
}
Color PrototypeWorld::Tint(Color c,float f) { return {c.r*f,c.g*f,c.b*f,c.a}; }

void PrototypeWorld::Tri(V a,V b,V c,Color color,bool shade)
{
    if (shade)
    {
        const V u={b.x-a.x,b.y-a.y,b.z-a.z},v={c.x-a.x,c.y-a.y,c.z-a.z};
        const V n={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        const float length=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
        if (length>.0001f)
            color=Tint(color,.52f+.48f*(std::max)(0.f,(-.45f*n.x+.82f*n.y+.35f*n.z)/length));
    }
    m_faces.push_back({{{a,b,c}},color});
}
void PrototypeWorld::Quad(V a,V b,V c,V d,Color color,bool shade)
{
    Tri(a,b,c,color,shade); Tri(a,c,d,color,shade);
}

void PrototypeWorld::Box(V p,float w,float d,float h,Color color,float angle)
{
    const auto at=[&](float x,float y,float z) -> V {
        return {p.x+x*std::cos(angle)-z*std::sin(angle),p.y+y,p.z+x*std::sin(angle)+z*std::cos(angle)};
    };
    const V a=at(-w/2,0,-d/2),b=at(w/2,0,-d/2),c=at(w/2,0,d/2),e=at(-w/2,0,d/2);
    const V A=at(-w/2,h,-d/2),B=at(w/2,h,-d/2),C=at(w/2,h,d/2),E=at(-w/2,h,d/2);
    Quad(A,E,C,B,color);
    Quad(a,A,B,b,color); Quad(b,B,C,c,color); Quad(c,C,E,e,color); Quad(e,E,A,a,color);
}

void PrototypeWorld::Cylinder(V p,float radius,float height,Color color,int segments,float topRadius)
{
    if (topRadius<0) topRadius=radius;
    const V center={p.x,p.y+height,p.z};
    for (int i=0;i<segments;++i)
    {
        const float a=2*Pi*i/segments,b=2*Pi*(i+1)/segments;
        const V lowA={p.x+std::cos(a)*radius,p.y,p.z+std::sin(a)*radius};
        const V lowB={p.x+std::cos(b)*radius,p.y,p.z+std::sin(b)*radius};
        const V highA={p.x+std::cos(a)*topRadius,p.y+height,p.z+std::sin(a)*topRadius};
        const V highB={p.x+std::cos(b)*topRadius,p.y+height,p.z+std::sin(b)*topRadius};
        Quad(lowA,highA,highB,lowB,color);
        if (topRadius>0) Tri(center,highB,highA,color);
    }
}

void PrototypeWorld::Ring(float inner,float outer,float height,Color color,int segments)
{
    for (int i=0;i<segments;++i)
    {
        const float a=2*Pi*i/segments,b=2*Pi*(i+1)/segments;
        Quad({std::cos(a)*inner,height,std::sin(a)*inner},
             {std::cos(b)*inner,height,std::sin(b)*inner},
             {std::cos(b)*outer,height,std::sin(b)*outer},
             {std::cos(a)*outer,height,std::sin(a)*outer},color,false);
    }
}

void PrototypeWorld::House(V p,float w,float d,float h,Color roof,float angle)
{
    ++m_houses;
    Block(p,w,d,h,angle);
    Box(p,w,d,h,Tint(Stone,.85f+(Hash(m_houses)%17)*.008f),angle);
    const auto at=[&](float x,float y,float z) -> V {
        return {p.x+x*std::cos(angle)-z*std::sin(angle),p.y+y,p.z+x*std::sin(angle)+z*std::cos(angle)};
    };
    const float rise=w*.58f;
    Quad(at(-w*.6f,h,-d*.6f),at(-w*.6f,h,d*.6f),at(0,h+rise,d*.6f),at(0,h+rise,-d*.6f),roof);
    Quad(at(0,h+rise,-d*.6f),at(0,h+rise,d*.6f),at(w*.6f,h,d*.6f),at(w*.6f,h,-d*.6f),roof);
    Tri(at(-w*.5f,h,d*.5f),at(w*.5f,h,d*.5f),at(0,h+rise,d*.5f),Stone);
    Tri(at(w*.5f,h,-d*.5f),at(-w*.5f,h,-d*.5f),at(0,h+rise,-d*.5f),Stone);
    // Windows are real small quads on the facade, not image textures.
    for (int floor=0;floor<2;++floor)
        for (int side : {-1,1})
        {
            const float x=side*w*.24f,y=h*.24f+floor*h*.43f;
            const Color window=Hash(m_houses*11+floor*2+(side+1)/2)%7==0 ? WarmWindow : Window;
            Quad(at(x-.45f,y,d*.5f+.03f),at(x+.45f,y,d*.5f+.03f),
                 at(x+.45f,y+1.25f,d*.5f+.03f),at(x-.45f,y+1.25f,d*.5f+.03f),window,false);
        }
    Box(at(w*.22f,h+rise*.3f,-d*.2f),.8f,.8f,2,Stone,angle);
}

void PrototypeWorld::Tower(V p,float width,float height)
{
    Block(p,width,width,height);
    Box(p,width,width,height,Stone);
    Box({p.x,p.y+height-1,p.z},width+1,width+1,1.4f,Trim);
    Cylinder({p.x,p.y+height+.4f,p.z},width*.78f,width*1.5f,Roof,4,0);
    Cylinder({p.x,p.y+height+width*1.5f,p.z},.22f,3.5f,Gold,6,.07f);
    for (int side : {-1,1})
        Box({p.x+side*width*.24f,p.y+height*.57f,p.z+width*.5f+.03f},.65f,.07f,height*.21f,Window);
}

void PrototypeWorld::Tree(V p,float h)
{
    Block(p,.65f,.65f,h*.4f);
    Box(p,.65f,.65f,h*.4f,{.30f,.24f,.16f,1});
    Cylinder({p.x,p.y+h*.2f,p.z},h*.3f,h*.65f,Green,7,0);
    Cylinder({p.x,p.y+h*.5f,p.z},h*.22f,h*.55f,Tint(Green,1.15f),7,0);
}

void PrototypeWorld::Arch(V p,float span,float height,float depth,float angle)
{
    const auto at=[&](float x,float y,float z) -> V {
        return {p.x+x*std::cos(angle)-z*std::sin(angle),p.y+y,p.z+x*std::sin(angle)+z*std::cos(angle)};
    };
    const float r=span*.5f,spring=height-r;
    Block(at(-r-1,0,0),2,depth,height,angle);
    Block(at(r+1,0,0),2,depth,height,angle);
    Box(at(-r-1,0,0),2,depth,height,Stone,angle);
    Box(at(r+1,0,0),2,depth,height,Stone,angle);
    // Curved masonry above the opening. The arch remains genuinely hollow.
    for (int i=0;i<12;++i)
    {
        const float a=Pi*i/12,b=Pi*(i+1)/12;
        const float x1=std::cos(a)*r,x2=std::cos(b)*r;
        const float y1=spring+std::sin(a)*r,y2=spring+std::sin(b)*r;
        Quad(at(x1,y1,depth/2),at(x1,height+2,depth/2),at(x2,height+2,depth/2),at(x2,y2,depth/2),Stone);
        Quad(at(x2,y2,-depth/2),at(x2,height+2,-depth/2),at(x1,height+2,-depth/2),at(x1,y1,-depth/2),Stone);
        Quad(at(x1,y1,-depth/2),at(x1,y1,depth/2),at(x2,y2,depth/2),at(x2,y2,-depth/2),Tint(Stone,.8f));
    }
    Box(at(0,height+2,0),span+4,depth+1,1,Trim,angle);
}

void PrototypeWorld::Wall(float radius,float base,float height,int sections)
{
    const float step=2*Pi/sections;
    for (int i=0;i<sections;++i)
    {
        const float angle=step*(i+.5f);
        const float x=radius*std::cos(angle),z=radius*std::sin(angle);
        if (std::abs(x)<8 || std::abs(z)<8) continue; // Four radial gates.
        Block({x,base,z},radius*step+1,2.4f,height,angle+Pi/2);
        Box({x,base,z},radius*step+1,2.4f,height,Stone,angle+Pi/2);
        Box({x,base+height,z},radius*step+1,3.2f,.8f,Trim,angle+Pi/2);
        for (float t : {-.28f,.28f})
        {
            const float a=angle+t*step;
            Box({radius*std::cos(a),base+height+.8f,radius*std::sin(a)},1.4f,2.6f,1.4f,Stone,a+Pi/2);
        }
        if (i%8==4) Tower({x,base,z},5,height+6);
    }
    for (int side=0;side<4;++side)
    {
        const float a=side*Pi/2;
        Arch({radius*std::sin(a),base,radius*std::cos(a)},14,(std::max)(9.f,height-1),4,-a);
        for (int s : {-1,1})
            Tower({radius*std::sin(a)+s*10*std::cos(a),base,
                   radius*std::cos(a)-s*10*std::sin(a)},5.7f,height+8);
    }
}

void PrototypeWorld::Fountain(V p,float r)
{
    // Conservative square footprint keeps the character outside the basin.
    Block(p,2*r,2*r,10);
    Cylinder(p,r,1,Trim,48);
    Cylinder({p.x,p.y+1.02f,p.z},r*.88f,.15f,Water,48);
    Cylinder({p.x,p.y+1.2f,p.z},r*.22f,3,Stone,12);
    Cylinder({p.x,p.y+4.2f,p.z},r*.5f,.65f,Trim,32);
    Cylinder({p.x,p.y+4.87f,p.z},r*.41f,.1f,Tint(Water,1.2f),32);
    Cylinder({p.x,p.y+4.97f,p.z},.75f,4,Stone,8,.35f);
    Cylinder({p.x,p.y+8.97f,p.z},1.2f,2.1f,Gold,6,0);
}

void PrototypeWorld::BuildCity()
{
    m_faces.clear(); m_obstacles.clear(); m_houses=0;
    m_faces.reserve(100000);
    // Island, moat, two raised districts and a crown-like royal precinct.
    Cylinder({0,-24,0},191,1.5f,Water,192);
    Cylinder({0,-22,0},154,22,{.26f,.29f,.28f,1},128,150);
    Cylinder({0,0,0},145,.12f,{.29f,.32f,.27f,1},192);
    Cylinder({0,0,0},86,9,Stone,128);
    Cylinder({0,9,0},45,11,Stone,96);
    Cylinder({0,20,0},42,.12f,{.38f,.40f,.32f,1},96);
    const float roads[][3]={{102,107,.17f},{121,126,.17f},{139,142,.17f},
                            {60,65,9.17f},{78,82,9.17f}};
    for (const auto& road : roads)
        Ring(road[0],road[1],road[2],Paving);
    Ring(41,44,20.18f,Trim);
    // A straight processional avenue is kept free of buildings.
    for (int tier=0;tier<3;++tier)
    {
        const float y=tier==0 ? .22f : tier==1 ? 9.22f : 20.22f;
        const float edge=tier==0 ? 142.f : tier==1 ? 84.f : 43.f;
        Box({0,y,0},16,edge*2,.12f,Trim);
        Box({0,y,0},edge*2,11,.10f,Paving);
    }
    // The lower road surfaces inside raised tiers are hidden by depth testing.
    for (int z=56;z<141;z+=7)
    {
        const float y=z<85 ? 9.5f : .5f;
        Quad({0,y,static_cast<float>(z)-2.5f},{3,y,static_cast<float>(z)},
             {0,y,static_cast<float>(z)+2.5f},{-3,y,static_cast<float>(z)},Gold,false);
    }
    for (float radius : {86.f,45.f})
    {
        const float base=radius>50 ? 0.f : 9.f;
        const float rise=radius>50 ? 9.f : 11.f;
        for (int i=0;i<12;++i)
            Box({0,base,radius+13-i*1.25f},15,1.35f,rise*(i+1)/12,Trim);
    }
    // Housing rings leave the main roads and circular plazas open.
    int serial=0;
    const float housingRadii[]={94,113,133,53,71};
    for (int row=0;row<5;++row)
    {
        const float radius=housingRadii[row];
        const float base=row<3 ? .2f : 9.2f;
        const int count=static_cast<int>(2*Pi*radius/8.5f);
        for (int i=0;i<count;++i)
        {
            const auto hash=Hash(++serial);
            const float a=2*Pi*(i+.5f*(row%2))/count;
            const float x=radius*std::cos(a),z=radius*std::sin(a);
            if (std::abs(x)<12 || std::abs(z)<10) continue;
            if (std::hypot(x,z-111)<22 || std::hypot(x-64,z-43)<15 ||
                std::hypot(x+61,z-42)<14) continue;
            const Color roof=hash%4==0 ? Color{.31f,.23f,.20f,1} : Tint(Roof,.85f+(hash%25)*.015f);
            House({x,base,z},5.f+(hash%3),5.5f+((hash>>4)%3),5.f+((hash>>8)%6),roof,a+Pi/2);
        }
    }
    Wall(144,0,12,144);
    Wall(86,9,8,96);
    Wall(45,20,6,64);
    // Front plaza and radiating paving.
    Cylinder({0,.37f,111},19,.2f,Trim,64);
    Fountain({0,.6f,111},8);
    for (int i=0;i<12;++i)
    {
        const float a=2*Pi*i/12;
        const V p={std::cos(a)*15,.65f,111+std::sin(a)*15};
        Box(p,1.0f,6,.1f,Gold,a+Pi/2);
    }
    Fountain({0,9.5f,65},4);
    // Cathedral-shaped central royal complex; silhouette is a visual placeholder.
    Box({0,20.4f,-7},23,32,24,Stone);
    Box({0,20.4f,-8},39,12,17,Stone);
    Block({0,20.4f,-7},23,32,24);
    Block({0,20.4f,-8},39,12,17);
    Quad({-13,44.4f,-24},{-13,44.4f,10},{0,56,10},{0,56,-24},Roof);
    Quad({0,56,-24},{0,56,10},{13,44.4f,10},{13,44.4f,-24},Roof);
    Tri({-11.5f,44.4f,9},{11.5f,44.4f,9},{0,56,9},Stone);
    for (int side : {-1,1})
    {
        Tower({side*15.f,20.4f,8},6,34);
        Tower({side*17.f,20.4f,-20},5,30);
        for (int i=0;i<4;++i)
        {
            Tower({side*12.f,20.4f,-19+i*7.f},2.8f,25);
            Box({side*11.55f,28,-19+i*7.f},.2f,2,10,Window);
        }
    }
    Tower({0,43,-7},7,37);
    Arch({0,20.5f,10},7,12,2);
    Box({0,20.45f,9.10f},6,.12f,10,Window);
    Box({0,34,9.05f},4,.14f,7,Window);
    for (int side : {-1,1})
    {
        Box({side*10.f,5,147.02f},2.3f,.12f,9,Roof);
        Box({side*10.f,8,147.10f},.3f,.12f,4,Gold);
    }
    // Secondary landmarks break up the repeated housing.
    Cylinder({64,9.18f,43},12.5f,.2f,Trim,32);
    Cylinder({-61,9.18f,42},13.5f,.2f,Trim,32);
    Tower({64,9.4f,43},8,24);
    Box({-61,9.4f,42},17,13,13,Stone);
    Block({-61,9.4f,42},17,13,13);
    Cylinder({-61,22.4f,42},10,9,Roof,24,0);
    for (int side : {-1,1}) Tower({-61+side*9.f,9.4f,48},3,17);
    // Four approach bridges, built from a sequence of open arches.
    for (int direction=0;direction<4;++direction)
    {
        const float a=direction*Pi/2;
        for (int i=0;i<5;++i)
        {
            const float r=154+i*12.f;
            // Arch axis along the bridge, so the openings are seen from its side.
            Arch({std::sin(a)*r,-22,std::cos(a)*r},10,19,12,Pi/2-a);
        }
        Box({std::sin(a)*178,0.3f,std::cos(a)*178},12,72,1.2f,Trim,-a);
        for (int side : {-1,1})
            Box({std::sin(a)*178+side*6.3f*std::cos(a),1.5f,
                 std::cos(a)*178-side*6.3f*std::sin(a)},.8f,72,1.2f,Stone,-a);
    }
    // A distant ring of aqueduct arches supplies a second skyline rhythm.
    for (int i=0;i<64;++i)
    {
        const float a=2*Pi*i/64;
        if (std::sin(a)>.45f || std::abs(std::cos(a))<.055f) continue;
        Arch({184*std::cos(a),-18,184*std::sin(a)},14,26,3,a+Pi/2);
    }
    // Trees along the boulevard and terraces, with restrained garden beds.
    for (int z=26;z<140;z+=8)
    {
        if (z>80 && z<102) continue;
        const float y=z<44 ? 20.4f : z<84 ? 9.4f : .4f;
        for (int side : {-1,1})
        {
            Box({side*12.f,y,static_cast<float>(z)},3,5,.3f,Green);
            Tree({side*12.f,y+.3f,static_cast<float>(z)},6.5f);
        }
    }
    for (int i=0;i<80;++i)
    {
        const float a=2*Pi*i/80;
        if (std::abs(std::sin(a))<.08f || std::abs(std::cos(a))<.08f) continue;
        Tree({135*std::cos(a),.3f,135*std::sin(a)},5+(Hash(i)%3));
    }
    // Faceted cliffs and waterfalls around the moat; these are city scenery.
    for (int i=0;i<80;++i)
    {
        const float a=2*Pi*i/80;
        Cylinder({151*std::cos(a),-22,151*std::sin(a)},3.5f,8+(Hash(i)%10),
                 {.25f,.29f,.28f,1},5,1.4f);
        if (i%7==0)
        {
            const V p={152*std::cos(a),-21,152*std::sin(a)};
            Box(p,3,1,20,{.23f,.39f,.43f,1},a+Pi/2);
            Cylinder({p.x,-21.8f,p.z},5,.12f,{.34f,.46f,.47f,1},20);
        }
    }
    m_landmarks={{{0,67,-7},L"중앙 왕성"},{{0,2,111},L"분수 광장"},
                 {{0,15,145},L"라프도니아 정문"},{{64,36,43},L"시계탑 구역"},
                 {{-61,32,42},L"교단 구역"},{{-104,10,-55},L"주거 구역"}};
}

void PrototypeWorld::Update(float dt,float horizontal,float vertical,bool fast)
{
    m_time+=dt;
    const float speed=m_observing ? 65*dt*(fast ? 2.5f : 1.f)/m_zoom : 12*dt*(fast ? 1.8f : 1.f);
    const float length=std::hypot(horizontal,vertical);
    m_moving=false;
    if (length>.01f)
    {
        const float h=horizontal/length*speed,v=vertical/length*speed;
        const float dx=h*std::cos(m_yaw)+v*std::sin(m_yaw);
        const float dz=-h*std::sin(m_yaw)+v*std::cos(m_yaw);
        if (m_observing)
        {
            m_cameraX+=dx; m_cameraZ+=dz;
            const float radius=std::hypot(m_cameraX,m_cameraZ);
            if (radius>225) { m_cameraX*=225/radius; m_cameraZ*=225/radius; }
            m_view=0;
        }
        else
        {
            m_facing=std::atan2(dx,dz);
            const V before=m_player;
            MovePlayer(dx,dz);
            const float distance=std::hypot(m_player.x-before.x,m_player.z-before.z);
            m_moving=distance>.001f;
            m_stride+=distance*1.8f;
        }
    }
    if (!m_observing)
    {
        const float blend=1-std::exp(-12*dt);
        m_cameraX+=(m_player.x-m_cameraX)*blend;
        m_cameraZ+=(m_player.z-m_cameraZ)*blend;
        m_cameraHeight+=(m_player.y+2-m_cameraHeight)*blend;
    }
}
void PrototypeWorld::Zoom(int direction)
{
    m_zoom=(std::clamp)(m_zoom*std::pow(1.15f,static_cast<float>(direction)),.55f,10.f);
    if (!m_observing) m_walkZoom=m_zoom;
}
void PrototypeWorld::Rotate(int direction)
{
    m_yaw=std::remainder(m_yaw+direction*Pi/12,2*Pi);
}
void PrototypeWorld::TogglePitch() { m_pitch=m_pitch>.8f ? .65f : 1.12f; }
void PrototypeWorld::Focus(int view)
{
    if (!m_observing) m_walkZoom=m_zoom;
    m_observing=true;
    m_view=view; m_yaw=.12f; m_pitch=.65f;
    m_cameraX=0; m_cameraZ=5; m_cameraHeight=12; m_zoom=.9f;
    if (view==2) { m_cameraZ=115; m_cameraHeight=7; m_zoom=2.4f; }
    if (view==3) { m_cameraZ=-5; m_cameraHeight=40; m_zoom=2.7f; }
    if (view==4) { m_cameraX=88; m_cameraZ=45; m_cameraHeight=8; m_zoom=3; }
}

void PrototypeWorld::FollowPlayer()
{
    m_observing=false; m_view=0; m_zoom=m_walkZoom;
    m_cameraX=m_player.x; m_cameraZ=m_player.z; m_cameraHeight=m_player.y+2;
}

void PrototypeWorld::ToggleObservation()
{
    if (m_observing) FollowPlayer(); else Focus(1);
}

void PrototypeWorld::Block(V base,float width,float depth,float height,float angle)
{
    m_obstacles.push_back({base,width,depth,height,angle});
}

bool PrototypeWorld::Ground(float x,float z,float& height) const
{
    // Match existing terraces, front stair boxes and bridge decks; do not change the city.
    const float radius=std::hypot(x,z);
    bool supported=radius<=144.3f;
    height=radius<=45 ? 20.4f : radius<=86 ? 9.4f : .4f;
    if (std::abs(x)<=6.8f)
        for (float edge : {86.f,45.f})
        {
            const float base=edge>50 ? 0.f : 9.f, rise=edge>50 ? 9.f : 11.f;
            for (int i=0;i<12;++i)
                if (std::abs(z-(edge+13-i*1.25f))<=.675f)
                {
                    height=(std::max)(height,base+rise*(i+1)/12+.04f);
                    supported=true;
                }
        }
    if ((std::abs(x)<=5.25f && std::abs(z)>=142 && std::abs(z)<=213.3f) ||
        (std::abs(z)<=5.25f && std::abs(x)>=142 && std::abs(x)<=213.3f))
    {
        height=1.55f; supported=true;
    }
    return supported;
}

bool PrototypeWorld::CanStand(V p) const
{
    constexpr float radius=.65f;
    for (const auto& obstacle : m_obstacles)
    {
        if (p.y+3<=obstacle.base.y || p.y+.35f>=obstacle.base.y+obstacle.height) continue;
        const float dx=p.x-obstacle.base.x,dz=p.z-obstacle.base.z;
        const float x=dx*std::cos(obstacle.angle)+dz*std::sin(obstacle.angle);
        const float z=-dx*std::sin(obstacle.angle)+dz*std::cos(obstacle.angle);
        const float ox=(std::max)(0.f,std::abs(x)-obstacle.width*.5f);
        const float oz=(std::max)(0.f,std::abs(z)-obstacle.depth*.5f);
        if (ox*ox+oz*oz<radius*radius) return false;
    }
    return true;
}

void PrototypeWorld::MovePlayer(float dx,float dz)
{
    // Short steps avoid tunnelling while running; axis fallback slides along walls.
    const int steps=(std::max)(1,static_cast<int>(std::ceil(std::hypot(dx,dz)/.2f)));
    const auto attempt=[&](float x,float z) {
        V next={m_player.x+x,m_player.y,m_player.z+z};
        if (!Ground(next.x,next.z,next.y) || std::abs(next.y-m_player.y)>1.6f || !CanStand(next)) return false;
        m_player=next; return true;
    };
    for (int i=0;i<steps;++i)
        if (!attempt(dx/steps,dz/steps))
        {
            attempt(dx/steps,0); attempt(0,dz/steps);
        }
}

void PrototypeWorld::BuildPlayer()
{
    // Temporary barbarian assembled from geometry; replace with the user's sprite later.
    const float swing=m_moving ? std::sin(m_stride)*.32f : 0;
    const float bob=m_moving ? std::abs(std::sin(m_stride))*.08f : 0;
    const auto at=[&](float x,float y,float z) -> V {
        return {m_player.x+x*std::cos(m_facing)+z*std::sin(m_facing),m_player.y+y,
                m_player.z-x*std::sin(m_facing)+z*std::cos(m_facing)};
    };
    const Color skin={.79f,.56f,.37f,1},leather={.27f,.15f,.11f,1},fur={.58f,.53f,.44f,1};
    Cylinder({m_player.x,m_player.y+.03f,m_player.z},.85f,.035f,{.46f,.36f,.19f,1},24);
    for (int side : {-1,1})
    {
        Box(at(side*.3f,.08f,side*swing),.43f,.62f,.55f,leather,-m_facing);
        Box(at(side*.3f,.58f,side*swing*.5f),.42f,.45f,.65f,skin,-m_facing);
        Box(at(side*.76f,1.33f+bob,-side*swing),.39f,.43f,1.0f,skin,-m_facing);
    }
    Box(at(0,1.1f+bob,0),1.05f,.65f,.45f,leather,-m_facing);
    Box(at(0,1.5f+bob,0),1.3f,.72f,.95f,skin,-m_facing);
    Box(at(0,1.38f+bob,0),1.18f,.77f,.18f,fur,-m_facing);
    Box(at(0,2.46f+bob,0),.62f,.63f,.65f,skin,-m_facing);
    Box(at(0,3.03f+bob,-.03f),.71f,.70f,.22f,leather,-m_facing);
    for (int side : {-1,1}) Box(at(side*.16f,2.79f+bob,.33f),.10f,.04f,.09f,Window,-m_facing);
    Box(at(.98f,.70f+bob,.2f),.12f,.12f,1.7f,leather,-m_facing);
    Box(at(1.14f,1.88f+bob,.2f),.63f,.20f,.54f,{.64f,.68f,.69f,1},-m_facing);
}
