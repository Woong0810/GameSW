#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace
{
    constexpr float Pi = 3.14159265f;
    Color Shade(Color c, float v) { return {c.r*v,c.g*v,c.b*v,c.a}; }
    constexpr Color Amber = {.92f,.66f,.32f,1};
    constexpr Color Pale = {.76f,.79f,.73f,1};
    constexpr Color Muted = {.43f,.52f,.53f,1};
    constexpr Color Cyan = {.38f,.77f,.75f,1};
}

PrototypeWorld::PrototypeWorld(PrototypeRenderer& renderer) : m_renderer(renderer)
{
    StreamChunks();
    RefreshNpcs();
}

std::uint64_t PrototypeWorld::Hash(Coord x, Coord y, std::uint64_t salt)
{
    // Unsigned mixing is deterministic, including negative tile coordinates.
    std::uint64_t n = static_cast<std::uint64_t>(x) * 0x9e3779b97f4a7c15ULL;
    n ^= static_cast<std::uint64_t>(y) * 0xbf58476d1ce4e5b9ULL;
    n ^= 20260908ULL + salt * 0x94d049bb133111ebULL;
    n ^= n >> 30; n *= 0xbf58476d1ce4e5b9ULL;
    n ^= n >> 27; n *= 0x94d049bb133111ebULL;
    return n ^ (n >> 31);
}

PrototypeWorld::Coord PrototypeWorld::Cell(double coordinate)
{
    return static_cast<Coord>(std::floor(coordinate));
}

PrototypeWorld::Coord PrototypeWorld::ChunkOf(Coord tile)
{
    // C++ integer division truncates toward zero, so explicitly floor negative coordinates.
    Coord quotient = tile / 8;
    return quotient - (tile % 8 < 0 ? 1 : 0);
}

PrototypeWorld::Tile PrototypeWorld::MakeTile(Coord x, Coord y)
{
    Tile tile = {};
    tile.hash = Hash(x,y);
    tile.biome = static_cast<int>(Hash(ChunkOf(x),ChunkOf(y),2)%3);
    const double dx = static_cast<double>(x)+.5, dy = static_cast<double>(y)+.5;
    const bool camp = dx*dx+dy*dy < 27;
    const bool road = y == 0 || y == -1 || x == 0 || x == -1;
    tile.path = road || (camp && tile.hash%3 != 0);
    tile.prop = Prop::None;
    if (camp) tile.biome = 0;
    if (!camp && !road)
    {
        const int roll = static_cast<int>(tile.hash%100);
        if (roll < (tile.biome == 1 ? 18 : 8)) tile.prop = Prop::Tree;
        else if (roll < 23) tile.prop = Prop::Rock;
        else if (roll < 26) tile.prop = Prop::Pillar;
        else if (roll < 30) tile.prop = Prop::Grave;
    }
    return tile;
}

void PrototypeWorld::StreamChunks()
{
    const Coord cx = ChunkOf(Cell(m_x)), cy = ChunkOf(Cell(m_y));
    // The camera can see diagonally across chunk corners. Include tall props and a preload margin.
    const float halfW = m_renderer.Width()*.5f/(48.f*m_zoom);
    const float halfH = (m_renderer.Height()*.65f+200.f*m_zoom)/(24.f*m_zoom);
    const int radius = (std::max)(2, static_cast<int>(std::ceil((halfW+halfH)*.5f/8.f))+1);
    if (!m_chunks.empty() && cx == m_centerX && cy == m_centerY && radius == m_radius) return;
    m_centerX = cx; m_centerY = cy; m_radius = radius;
    for (auto it = m_chunks.begin(); it != m_chunks.end();)
    {
        if (it->first.first < cx-radius || it->first.first > cx+radius ||
            it->first.second < cy-radius || it->first.second > cy+radius) it = m_chunks.erase(it);
        else ++it;
    }
    for (int oy = -radius; oy <= radius; ++oy)
        for (int ox = -radius; ox <= radius; ++ox)
        {
            Key key(cx+ox,cy+oy);
            if (m_chunks.find(key) != m_chunks.end()) continue;
            Chunk chunk;
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x)
                    chunk.tiles[y*8+x] = MakeTile(key.first*8+x,key.second*8+y);
            m_chunks.emplace(key,std::move(chunk));
        }
}

void PrototypeWorld::RefreshNpcs()
{
    m_npcs.clear();
    m_npcs.push_back({1.4,-.2,10,0}); // fixed keeper
    m_npcs.push_back({-2.4,2.0,12,0}); // authored echo example, not generated from player death yet
    m_npcs.push_back({3.8+std::sin(m_time*.25)*.65,2.8+std::cos(m_time*.25)*.65,11,m_time*2});
    for (const auto& entry : m_chunks)
    {
        const auto h = Hash(entry.first.first,entry.first.second,71);
        if (h%4 != 0) continue;
        // Local loops in cleared road tiles provide deterministic encounter anchors.
        const Coord tx = entry.first.first*8+static_cast<Coord>((h>>8)%8);
        const Coord ty = entry.first.second*8+static_cast<Coord>((h>>16)%8);
        if (std::abs(static_cast<double>(tx)) < 7 && std::abs(static_cast<double>(ty)) < 7) continue;
        if (entry.second.tiles[static_cast<size_t>((ty-entry.first.second*8)*8+(tx-entry.first.first*8))].prop != Prop::None) continue;
        const float phase = m_time*.4f+static_cast<float>(h%100);
        m_npcs.push_back({tx+.5+std::sin(phase)*.22,ty+.5+std::cos(phase)*.22,11,phase*3});
    }
    m_nearest = -1;
    double best = 2.1*2.1;
    for (size_t i = 0; i < m_npcs.size(); ++i)
    {
        const double x = m_npcs[i].x-m_x, y = m_npcs[i].y-m_y;
        if (x*x+y*y < best) { best=x*x+y*y; m_nearest=static_cast<int>(i); }
    }
}

bool PrototypeWorld::Walkable(double x, double y) const
{
    for (Coord ty = Cell(y)-1; ty <= Cell(y)+1; ++ty)
        for (Coord tx = Cell(x)-1; tx <= Cell(x)+1; ++tx)
        {
            const Tile tile = MakeTile(tx,ty);
            if (tile.prop == Prop::None) continue;
            const double dx = x-(tx+.5), dy = y-(ty+.5);
            const double radius = tile.prop == Prop::Rock ? .46 : .32;
            if (dx*dx+dy*dy < radius*radius) return false;
        }
    // Authored ruined gate pillars and beacon at the initial camp.
    const double obstacles[][3] = {{-3,-2,.42},{-1,-4,.42},{0,0,.55},{-3.5,1,.36}};
    for (const auto& o : obstacles)
        if ((x-o[0])*(x-o[0])+(y-o[1])*(y-o[1]) < o[2]*o[2]) return false;
    return true;
}

void PrototypeWorld::Update(float dt, float horizontal, float vertical, bool running)
{
    m_time += dt;
    m_dialogTime = (std::max)(0.f,m_dialogTime-dt);
    // Inverse isometric projection: WASD follows screen directions.
    float dx = horizontal+vertical*2, dy = vertical*2-horizontal;
    const float length = std::sqrt(dx*dx+dy*dy);
    m_moving = length > .01f;
    if (m_moving)
    {
        const double speed = (running ? 5.0 : 2.6)*dt;
        dx /= length; dy /= length;
        if (Walkable(m_x+dx*speed,m_y)) m_x += dx*speed;
        if (Walkable(m_x,m_y+dy*speed)) m_y += dy*speed;
        m_stride += dt*(running ? 13.f : 8.f);
    }
    const double follow = 1.0-std::exp(-8.0*dt);
    m_cameraX += (m_x-m_cameraX)*follow;
    m_cameraY += (m_y-m_cameraY)*follow;
    StreamChunks();
    RefreshNpcs();
}

void PrototypeWorld::ResetPosition()
{
    m_x=m_cameraX=1.8; m_y=m_cameraY=2.6;
    m_dialogTime=0;
    StreamChunks(); RefreshNpcs();
}

void PrototypeWorld::Zoom(int direction)
{
    m_zoom = (std::max)(.65f,(std::min)(1.65f,m_zoom+direction*.1f));
    StreamChunks();
}

Point PrototypeWorld::Project(double x, double y, float height) const
{
    // Subtract the camera in double precision BEFORE converting to GPU floats.
    const double dx=x-m_cameraX, dy=y-m_cameraY;
    return {m_renderer.Width()*.5f+static_cast<float>(dx-dy)*48*m_zoom,
            m_renderer.Height()*.53f+static_cast<float>(dx+dy)*24*m_zoom-height*m_zoom};
}

bool PrototypeWorld::Visible(Point p, float margin) const
{
    margin *= m_zoom;
    return p.x > -margin && p.x < m_renderer.Width()+margin &&
           p.y > -margin && p.y < m_renderer.Height()+margin;
}

void PrototypeWorld::Diamond(Point p, float w, float d, Color color)
{
    m_renderer.Polygon({{p.x,p.y-d},{p.x+w,p.y},{p.x,p.y+d},{p.x-w,p.y}},color);
}

void PrototypeWorld::Box(Point p, float w, float d, float height, Color color)
{
    w*=m_zoom; d*=m_zoom; height*=m_zoom;
    m_renderer.Polygon({{p.x-w,p.y-height},{p.x,p.y+d-height},{p.x,p.y+d},{p.x-w,p.y}},Shade(color,.64f));
    m_renderer.Polygon({{p.x,p.y+d-height},{p.x+w,p.y-height},{p.x+w,p.y},{p.x,p.y+d}},Shade(color,.82f));
    Diamond({p.x,p.y-height},w,d,color);
}

void PrototypeWorld::DrawTile(Coord x, Coord y, const Tile& tile)
{
    Point p=Project(x+.5,y+.5);
    if (!Visible(p,70)) return;
    const float variation=.88f+static_cast<float>(tile.hash%23)*.012f;
    const Color palette[]={{.21f,.25f,.23f,1},{.15f,.23f,.21f,1},{.25f,.24f,.25f,1}};
    Color ground=Shade(tile.path ? Color{.31f,.30f,.26f,1} : palette[tile.biome],variation);
    Diamond(p,48.5f*m_zoom,24.5f*m_zoom,ground);
    const float z=m_zoom;
    // Stone fragments and grass give a readable surface without texture assets.
    for (int i=0; i<3; ++i)
    {
        const auto h=Hash(x,y,static_cast<std::uint64_t>(10+i));
        Point detail=Project(x+.15+(h%70)*.01,y+.15+((h>>8)%70)*.01);
        if (tile.path)
        {
            const float w=(8+static_cast<float>(h%12))*z;
            Diamond(detail,w,w*.47f,Shade(ground,.75f));
            m_renderer.Line({detail.x-w,detail.y},{detail.x,detail.y-w*.47f},z,Shade(ground,1.2f));
        }
        else
        {
            const float lean=static_cast<float>(h%7)-3;
            m_renderer.Line(detail,{detail.x+lean*z,detail.y-(3+h%5)*z},z,Shade(ground,1.45f));
            if (h%3==0) Diamond(detail,3*z,1.4f*z,Shade(ground,.75f));
        }
    }
    if (m_grid)
    {
        const Color edge=(x%8==0 || y%8==0) ? Cyan : Color{.3f,.4f,.4f,.22f};
        m_renderer.Line({p.x,p.y-24*z},{p.x+48*z,p.y},1,edge);
        m_renderer.Line({p.x,p.y-24*z},{p.x-48*z,p.y},1,edge);
    }
}

void PrototypeWorld::DrawProp(const Drawable& o)
{
    Point p=Project(o.x,o.y);
    if (!Visible(p)) return;
    float z=m_zoom;
    float fade=1;
    const Point hero=Project(m_x,m_y);
    // Foreground objects become translucent near the player silhouette.
    if (p.y>hero.y && p.y-hero.y<140*z && std::abs(p.x-hero.x)<48*z) fade=.32f;
    auto c=[fade](float r,float g,float b) { return Color{r,g,b,fade}; };
    m_renderer.Ellipse({p.x+12*z,p.y+5*z},29*z,11*z,{.015f,.025f,.026f,.35f*fade});
    if (o.kind==1)
    {
        const float tall=(88+static_cast<float>(o.hash%44))*z;
        const float lean=(static_cast<float>((o.hash>>5)%17)-8)*z;
        Point tip={p.x+lean,p.y-tall};
        m_renderer.Polygon({{p.x-9*z,p.y+3*z},{p.x-4*z,p.y-tall*.6f},tip,{p.x+5*z,p.y-tall*.45f},{p.x+10*z,p.y}},c(.095f,.12f,.115f));
        m_renderer.Line({p.x+3*z,p.y-6*z},{p.x+lean*.5f,p.y-tall*.72f},2*z,c(.24f,.27f,.23f));
        for (int i=0;i<3;++i)
        {
            const float side=i%2==0 ? -1.f : 1.f;
            Point a={p.x,p.y-tall*(.38f+i*.17f)};
            Point b={p.x+side*(28+i*3)*z,p.y-tall*(.65f+i*.11f)};
            m_renderer.Line(a,b,(5-i)*z,c(.12f,.145f,.13f));
            m_renderer.Line(b,{b.x+side*8*z,b.y-20*z},2*z,c(.12f,.145f,.13f));
        }
        if (o.hash%3==0)
        {
            m_renderer.Polygon({tip,{p.x+31*z,p.y-tall*.48f},{p.x+11*z,p.y-tall*.51f},
                               {p.x+42*z,p.y-tall*.24f},{p.x-35*z,p.y-tall*.24f},{p.x-17*z,p.y-tall*.51f},
                               {p.x-27*z,p.y-tall*.47f}},c(.115f,.19f,.16f));
        }
    }
    else if (o.kind==2)
    {
        Box(p,20,11,13,c(.34f,.38f,.37f));
        m_renderer.Polygon({{p.x-20*z,p.y-13*z},{p.x-4*z,p.y-31*z},{p.x+17*z,p.y-17*z},{p.x,p.y-2*z}},c(.39f,.43f,.40f));
        m_renderer.Line({p.x-4*z,p.y-31*z},{p.x-7*z,p.y-14*z},1.5f*z,c(.16f,.20f,.20f));
    }
    else if (o.kind==3 || o.kind==5)
    {
        const float height=o.kind==5 ? 118.f : 53.f+static_cast<float>(o.hash%30);
        Box(p,23,12,10,c(.31f,.35f,.34f));
        Box({p.x,p.y-10*z},14,8,height,c(.37f,.40f,.38f));
        Box({p.x,p.y-(height+10)*z},19,10,8,c(.45f,.46f,.41f));
        for (int i=1;i<5;++i)
            m_renderer.Line({p.x-14*z,p.y-(10+i*height/5)*z},{p.x,p.y-(2+i*height/5)*z},z,c(.14f,.19f,.19f));
        m_renderer.Line({p.x+5*z,p.y-(height+8)*z},{p.x+2*z,p.y-(height*.5f)*z},2*z,c(.19f,.24f,.23f));
        if (o.kind==5)
        {
            float sway=std::sin(m_time*1.2f)*3*z;
            m_renderer.Polygon({{p.x+8*z,p.y-110*z},{p.x+37*z+sway,p.y-102*z},
                                {p.x+33*z+sway,p.y-61*z},{p.x+24*z,p.y-70*z},{p.x+8*z,p.y-65*z}},c(.36f,.16f,.12f));
            m_renderer.Line({p.x+20*z,p.y-98*z},{p.x+20*z,p.y-78*z},2*z,c(.66f,.43f,.24f));
        }
    }
    else if (o.kind==4)
    {
        Box(p,15,8,5,c(.23f,.29f,.27f));
        Box({p.x,p.y-4*z},9,4,30,c(.38f,.42f,.40f));
        m_renderer.Line({p.x-3*z,p.y-29*z},{p.x-3*z,p.y-17*z},2*z,c(.16f,.23f,.22f));
        m_renderer.Line({p.x-7*z,p.y-25*z},{p.x+1*z,p.y-21*z},2*z,c(.16f,.23f,.22f));
    }
}

void PrototypeWorld::DrawActor(const Drawable& actor)
{
    Point p=Project(actor.x,actor.y);
    if (!Visible(p,70)) return;
    const float z=m_zoom;
    const bool player=actor.kind==9, echo=actor.kind==12;
    Color robe=player ? Color{.43f,.28f,.19f,1} :
               echo ? Color{.22f,.45f,.44f,.8f} :
               actor.kind==10 ? Color{.44f,.39f,.24f,1} : Color{.34f,.31f,.39f,1};
    float step=std::sin(actor.phase)*2*z;
    m_renderer.Ellipse({p.x,p.y+2*z},14*z,6*z,{.01f,.02f,.025f,.6f});
    if (echo) m_renderer.Glow({p.x,p.y-20*z},30*z,45*z,{.12f,.55f,.52f,.18f});
    if (player) Diamond({p.x,p.y+2*z},20*z,9*z,{.85f,.59f,.27f,.25f});
    m_renderer.Line({p.x-5*z,p.y-12*z},{p.x-6*z,p.y+step},5*z,{.1f,.12f,.12f,1});
    m_renderer.Line({p.x+5*z,p.y-12*z},{p.x+6*z,p.y-step},5*z,{.1f,.12f,.12f,1});
    m_renderer.Polygon({{p.x-7*z,p.y-40*z},{p.x+7*z,p.y-40*z},{p.x+15*z,p.y-6*z},
                        {p.x+3*z,p.y-10*z},{p.x-13*z,p.y-5*z}},robe);
    m_renderer.Polygon({{p.x-7*z,p.y-39*z},{p.x,p.y-33*z},{p.x-2*z,p.y-10*z},{p.x-13*z,p.y-5*z}},Shade(robe,.65f));
    m_renderer.Polygon({{p.x-9*z,p.y-38*z},{p.x-8*z,p.y-51*z},{p.x,p.y-57*z},
                        {p.x+9*z,p.y-49*z},{p.x+10*z,p.y-38*z}},Shade(robe,1.3f));
    m_renderer.Polygon({{p.x-5*z,p.y-47*z},{p.x+5*z,p.y-47*z},{p.x+4*z,p.y-37*z},{p.x-4*z,p.y-37*z}},
                       {.065f,.09f,.10f,1});
    m_renderer.Line({p.x-3*z,p.y-43*z},{p.x+3*z,p.y-43*z},z,echo ? Cyan : Color{.65f,.56f,.42f,1});
    m_renderer.Line({p.x-8*z,p.y-25*z},{p.x+8*z,p.y-25*z},3*z,{.18f,.15f,.12f,1});
    m_renderer.Rect(p.x-1*z,p.y-27*z,3*z,4*z,Amber);
    if (player)
    {
        m_renderer.Line({p.x-12*z,p.y-32*z},{p.x-20*z,p.y+1*z},3*z,{.43f,.48f,.47f,1});
        m_renderer.Line({p.x-19*z,p.y-19*z},{p.x-7*z,p.y-16*z},3*z,Amber);
        m_renderer.Line({p.x+11*z,p.y-25*z},{p.x+19*z,p.y-41*z},4*z,{.28f,.22f,.14f,1});
        m_renderer.Glow({p.x+20*z,p.y-45*z},22*z,30*z,{1,.48f,.12f,.35f});
        m_renderer.Polygon({{p.x+14*z,p.y-42*z},{p.x+19*z,p.y-58*z},{p.x+25*z,p.y-44*z},
                            {p.x+20*z,p.y-39*z}},{1,.68f,.23f,1});
    }
    else
    {
        m_renderer.Line({p.x+16*z,p.y+1*z},{p.x+16*z,p.y-47*z},2*z,Shade(robe,1.5f));
        if (actor.kind==11) Box({p.x-11*z,p.y-19*z},8,5,15,{.30f,.25f,.20f,1});
        const Color mark=echo ? Cyan : actor.kind==10 ? Amber : Color{.68f,.59f,.80f,1};
        Diamond({p.x,p.y-69*z},4*z,6*z,mark);
    }
}

void PrototypeWorld::DrawFire(double x, double y)
{
    Point p=Project(x,y);
    if (!Visible(p,160)) return;
    const float z=m_zoom;
    m_renderer.Glow(p,105*z,48*z,{.91f,.40f,.10f,.24f});
    Box(p,29,15,9,{.27f,.28f,.25f,1});
    Box({p.x,p.y-9*z},23,12,14,{.37f,.35f,.28f,1});
    for (int i=0;i<8;++i)
    {
        float angle=i*Pi*.25f;
        m_renderer.Ellipse({p.x+std::cos(angle)*21*z,p.y-21*z+std::sin(angle)*10*z},6*z,4*z,{.42f,.39f,.30f,1});
    }
    for (int i=0;i<5;++i)
    {
        const float px=p.x+(i-2)*6*z;
        const float h=(30+std::sin(m_time*6+i*2)*9+(i%2)*10)*z;
        m_renderer.Polygon({{px-8*z,p.y-22*z},{px+std::sin(m_time*3+i)*5*z,p.y-22*z-h},
                            {px+8*z,p.y-22*z}},{1,.37f+i*.08f,.08f,.85f});
    }
    m_renderer.Glow({p.x,p.y-31*z},32*z,49*z,{1,.68f,.22f,.35f});
    for (int i=0;i<13;++i)
    {
        const float age=std::fmod(m_time*.35f+i*.077f,1.f);
        const float px=p.x+std::sin(i*4.f+age*6)*16*z+age*17*z;
        m_renderer.Rect(px,p.y-(28+age*110)*z,2*z,2*z,{1,.62f,.2f,1-age});
    }
}

void PrototypeWorld::Interact()
{
    if (m_dialogTime>0) { m_dialogTime=0; return; }
    if (m_nearest<0) return;
    const int kind=m_npcs[static_cast<size_t>(m_nearest)].kind;
    if (kind==10)
    {
        m_speaker=L"불꽃지기 / 거점 주민";
        m_dialog=L"죽은 나무 너머에도 길은 이어진다네.\n돌아올 때까지, 작은 불씨 하나는 남겨 두게.";
    }
    else if (kind==12)
    {
        m_speaker=L"오래된 잔향 / 예시 인물";
        m_dialog=L"나도 한때는 누군가와 이 길을 걸었지.\n그 발소리가 들리면… 아직도 걸음을 멈추게 돼.";
    }
    else
    {
        m_speaker=L"떠도는 정찰병 / 조우 인물";
        m_dialog=L"갈림길 너머에도 폐허가 있더군.\n그곳에서 누군가 계속 불을 피우고 있어.";
    }
    m_dialogTime=12;
}

void PrototypeWorld::Render()
{
    const Point player=Project(m_x,m_y,35), fire=Project(0,0,25);
    std::array<ScreenLight,3> lights = {{
        {player.x+18*m_zoom,player.y,230*m_zoom,.75f},
        {fire.x,fire.y,400*m_zoom,1.25f+std::sin(m_time*7)*.08f},
        {0,0,1,0}
    }};
    m_renderer.Begin(m_time,m_atmosphere,lights);
    std::vector<Drawable> objects;
    for (const auto& entry : m_chunks)
    {
        const Coord baseX=entry.first.first*8, baseY=entry.first.second*8;
        for (int y=0;y<8;++y)
            for (int x=0;x<8;++x)
            {
                const Tile& tile=entry.second.tiles[y*8+x];
                DrawTile(baseX+x,baseY+y,tile);
                if (tile.prop!=Prop::None)
                    objects.push_back({baseX+x+.5,baseY+y+.5,static_cast<int>(tile.prop),tile.hash,0});
            }
    }
    // Deliberately authored starting landmark; the rest of the landscape is seeded.
    objects.push_back({-3,-2,5,4,0});
    objects.push_back({-1,-4,5,6,0});
    objects.push_back({-3.5,1,4,0,0});
    objects.push_back({0,0,6,0,0});
    for (const auto& npc:m_npcs) objects.push_back({npc.x,npc.y,npc.kind,0,npc.phase});
    objects.push_back({m_x,m_y,9,0,m_moving ? m_stride : 0});
    // Sorting relative depths avoids losing precision by adding large absolute coordinates.
    std::stable_sort(objects.begin(),objects.end(),[this](const Drawable& a,const Drawable& b)
    {
        const double da=(a.x-m_cameraX)+(a.y-m_cameraY), db=(b.x-m_cameraX)+(b.y-m_cameraY);
        if (da!=db) return da<db;
        return a.kind<b.kind;
    });
    for (const auto& object:objects)
    {
        if (object.kind>=9) DrawActor(object);
        else if (object.kind==6) DrawFire(object.x,object.y);
        else DrawProp(object);
    }
    // Quiet airborne ash; decorative only, never feeds gameplay or world generation.
    if (m_atmosphere)
        for (int i=0;i<55;++i)
        {
            float x=std::fmod(i*137.3f+m_time*(4+i%4),static_cast<float>(m_renderer.Width()));
            float y=std::fmod(i*83.7f+m_time*(2+i%3),static_cast<float>(m_renderer.Height()));
            m_renderer.Rect(x,y,1.5f,1.5f,{.64f,.70f,.65f,.17f});
        }
    m_renderer.EndScene();
    DrawUi();
    m_renderer.Flush(false);
}

void PrototypeWorld::DrawUi()
{
    const float w=static_cast<float>(m_renderer.Width()), h=static_cast<float>(m_renderer.Height());
    const float ui=(std::min)(1.f,w/1000.f);
    const float text=1.5f*ui;
    m_renderer.Rect(0,0,w,90*ui,{.022f,.033f,.042f,.91f});
    m_renderer.Rect(24*ui,22*ui,3*ui,44*ui,Amber);
    m_renderer.Text(40*ui,20*ui,"GAMESW / THE LAST EMBER",Pale,2.5f*ui);
    m_renderer.Text(40*ui,51*ui,"2.5D FIELD STUDY   -   RENDERING PROTOTYPE 01",Muted,text);
    m_renderer.Line({24*ui,89*ui},{w-24*ui,89*ui},1,{.35f,.32f,.22f,.65f});

    m_renderer.Rect(24*ui,111*ui,230*ui,102*ui,{.03f,.045f,.055f,.82f});
    const bool nearCamp=m_x*m_x+m_y*m_y<55;
    const int biome=MakeTile(Cell(m_x),Cell(m_y)).biome;
    const char* area=nearCamp ? "EMBER REFUGE" : biome==1 ? "THE HOLLOW WOODS" : biome==2 ? "ASHEN GRAVES" : "THE GREY MARCH";
    m_renderer.Text(38*ui,125*ui,area,nearCamp ? Amber : Pale,text);
    m_renderer.Text(38*ui,148*ui,nearCamp ? "A SMALL LIGHT REMAINS." : "FOLLOW THE OLD STONE ROAD.",Muted,1.15f*ui);
    m_renderer.Text(38*ui,177*ui,"LIGHT",Muted,1.2f*ui);
    m_renderer.Rect(91*ui,177*ui,144*ui,7*ui,{.15f,.18f,.17f,1});
    m_renderer.Rect(91*ui,177*ui,(nearCamp ? 144.f : 82.f)*ui,7*ui,Amber);
    m_renderer.Text(38*ui,195*ui,"AMBIENT INDICATOR / NO SURVIVAL YET",Muted,.8f*ui);

    // A local map illustrates loaded terrain, not a persistent exploration record.
    const float mx=w-166*ui,my=111*ui,cell=5.5f*ui;
    m_renderer.Rect(mx-12*ui,my-10*ui,154*ui,171*ui,{.025f,.04f,.05f,.92f});
    m_renderer.Text(mx,my,"LOCAL SURVEY",Amber,1.25f*ui);
    const Coord tx=Cell(m_x),ty=Cell(m_y);
    for (int y=-10;y<=10;++y)
        for (int x=-10;x<=10;++x)
        {
            const Tile tile=MakeTile(tx+x,ty+y);
            Color c=tile.path ? Color{.42f,.39f,.29f,1} : Color{.14f,.23f,.21f,1};
            if (tile.prop!=Prop::None) c={.08f,.12f,.12f,1};
            m_renderer.Rect(mx+(x+10)*cell,my+24*ui+(y+10)*cell,cell-.4f,cell-.4f,c);
        }
    for (const auto& npc:m_npcs)
    {
        const double dx=npc.x-static_cast<double>(tx),dy=npc.y-static_cast<double>(ty);
        if (std::abs(dx)>10 || std::abs(dy)>10) continue;
        m_renderer.Rect(mx+static_cast<float>(dx+10)*cell,my+24*ui+static_cast<float>(dy+10)*cell,4*ui,4*ui,npc.kind==12 ? Cyan : Amber);
    }
    m_renderer.Rect(mx+static_cast<float>(m_x-static_cast<double>(tx)+10)*cell,
                    my+24*ui+static_cast<float>(m_y-static_cast<double>(ty)+10)*cell,5*ui,5*ui,Pale);
    m_renderer.Text(mx,my+148*ui,"SEED 20260908",Muted,ui);

    if (m_nearest>=0 && m_dialogTime<=0)
    {
        const auto& npc=m_npcs[static_cast<size_t>(m_nearest)];
        Point p=Project(npc.x,npc.y,86);
        const float bx=(std::max)(5.f,(std::min)(w-133.f,p.x-64.f));
        m_renderer.Rect(bx,p.y-4,128,22,{.025f,.035f,.04f,.9f});
        m_renderer.Text(bx+10,p.y-2,L"[E] 대화",npc.kind==12 ? Cyan : Amber,17.f,108.f);
    }
    if (m_dialogTime>0)
    {
        const float panelW=650*ui,px=(w-panelW)*.5f,py=h-255*ui;
        m_renderer.Rect(px,py,panelW,156*ui,{.025f,.035f,.045f,.97f});
        m_renderer.Rect(px,py,3*ui,156*ui,Amber);
        m_renderer.Text(px+22*ui,py+13*ui,m_speaker,Amber,18*ui,panelW-44*ui);
        m_renderer.Text(px+22*ui,py+44*ui,m_dialog,Pale,21*ui,panelW-44*ui);
        m_renderer.Text(px+22*ui,py+129*ui,L"미리 작성된 예시 대화  /  E 닫기",Muted,14*ui,panelW-44*ui);
    }
    m_renderer.Rect(0,h-79*ui,w,79*ui,{.022f,.033f,.042f,.94f});
    m_renderer.Line({24*ui,h-79*ui},{w-24*ui,h-79*ui},1,{.35f,.32f,.22f,.65f});
    m_renderer.Text(28*ui,h-62*ui,"WASD MOVE   SPACE RUN   E SPEAK   WHEEL ZOOM   R RETURN",Pale,text);
    std::ostringstream status;
    status<<"CHUNK "<<m_centerX<<","<<m_centerY<<"  /  LOADED "<<m_chunks.size()
          <<"  /  F1 GRID "<<(m_grid ? "ON" : "OFF")<<"  /  F2 ATMOSPHERE "<<(m_atmosphere ? "ON" : "OFF");
    m_renderer.Text(28*ui,h-34*ui,status.str(),Muted,1.15f*ui);
    m_renderer.Text(28*ui,h-16*ui,m_renderer.PostStatus(),Muted,.95f*ui);
}
