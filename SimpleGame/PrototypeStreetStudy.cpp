#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

void PrototypeWorld::BuildStreetStudy()
{
    m_layoutStudy=false; m_scaleStudy=true; m_streetStudy=true;
    m_faces.clear(); m_obstacles.clear(); m_districts.clear(); m_roads.clear();
    m_landmarks.clear(); m_boundary.clear(); m_fadeBuildings.clear(); m_houses=0;
    // Deliberately bounded to the approved 56 x 60 m scale-study site.
    Box({0,-.3f,0},56,60,.3f,{.30f,.32f,.33f,1});
    Box({0,0,0},StudyRoadWidth,48,.02f,{.32f,.34f,.35f,1});
    for (int row=0;row<40;++row)
        for (int col=0;col<8;++col)
        {
            const float x=-6+col*1.5f,z=-24+row*1.2f;
            const float shade=.92f+(Hash(row*8+col)%9)*.012f;
            Quad({x+.025f,.025f,z+.025f},{x+.025f,.025f,z+1.175f},
                 {x+1.475f,.025f,z+1.175f},{x+1.475f,.025f,z+.025f},
                 Tint({.44f,.45f,.45f,1},shade),false);
        }
    for (int side : {-1,1})
    {
        Box({side*7.f,0,0},2,48,.025f,{.48f,.50f,.50f,1});
        // Flush paving keeps the approved movement and ground height unchanged.
        for (int row=0;row<40;++row)
            Box({side*7.f,.025f,-23.4f+row*1.2f},1.94f,1.14f,.005f,{.52f,.53f,.52f,1});
        Box({side*6.05f,.025f,0},.10f,48,.005f,{.64f,.64f,.60f,1});
        Box({side*21.f,0,0},5.5f,42,.025f,{.37f,.39f,.39f,1});
        for (int direction : {-1,1})
        {
            const float z=direction*7.f;
            Box({side*16.f,0,z},16,4,.026f,{.40f,.42f,.42f,1});
            for (int tile=0;tile<16;++tile)
                Box({side*(8.5f+tile),.026f,z},.94f,3.9f,.005f,{.44f,.46f,.45f,1});
        }
        for (int row=0;row<3;++row)
            StreetBuilding({side*14.f,0,-14.f+row*14.f},side,(row+(side==1 ? 1 : 0))%3);
        for (int end : {-1,1})
        {
            const V p={side*8.6f,0,end*20.5f};
            Box(p,.42f,.42f,.25f,{.36f,.38f,.38f,1});
            Box({p.x,.25f,p.z},.12f,.12f,2.35f,{.17f,.20f,.21f,1});
            Box({p.x,2.6f,p.z},.38f,.38f,.48f,{.73f,.52f,.28f,1});
            Box({p.x,3.08f,p.z},.52f,.52f,.12f,{.19f,.22f,.24f,1});
            Block(p,.45f,.45f,3.2f);
        }
    }
    // Keep the 30 m reference wall; no new gate or full fortifications yet.
    Box({0,0,-25},48,3,30,{.48f,.51f,.52f,1});
    Block({0,0,-25},48,3,30);
    for (int x=-22;x<=22;x+=4)
    {
        Box({static_cast<float>(x),0,-23.3f},.65f,.4f,30,{.42f,.45f,.46f,1});
        Block({static_cast<float>(x),0,-23.3f},.65f,.4f,30);
    }
}

void PrototypeWorld::StreetBuilding(V center,int side,int variant,float angle,V stretch)
{
    const size_t begin=m_faces.size();
    const size_t obstacleBegin=m_obstacles.size();
    ++m_houses;
    const Color stone=Tint({.57f,.59f,.58f,1},1.f-variant*.035f);
    const Color trim={.46f,.49f,.49f,1},wood={.24f,.20f,.17f,1};
    const Color plaster=Tint({.53f,.52f,.47f,1},1.f-variant*.045f);
    const Color iron={.15f,.17f,.18f,1};
    const Color roof=Tint({.42f,.31f,.21f,1},1.f-variant*.045f);
    // u runs along the frontage, v away from the road; mirror for each side.
    const auto at=[&](float u,float y,float v) -> V {
        return {center.x+side*(v-4),center.y+y,center.z+u};
    };
    const auto panel=[&](float u,float y,float width,float height,float v,Color color) {
        Quad(at(u-width/2,y,v),at(u+width/2,y,v),at(u+width/2,y+height,v),
             at(u-width/2,y+height,v),color,false);
    };
    const auto brace=[&](float u1,float y1,float u2,float y2,float width,float v) {
        const float length=std::hypot(u2-u1,y2-y1);
        const float du=-(y2-y1)*width/(2*length),dy=(u2-u1)*width/(2*length);
        Quad(at(u1+du,y1+dy,v),at(u2+du,y2+dy,v),
             at(u2-du,y2-dy,v),at(u1-du,y1-dy,v),wood,false);
    };
    Box(center,8,10,10.5f,stone);
    Box({center.x,3.5f,center.z},8.16f,10.16f,7,variant==2 ? stone : plaster);
    Block(center,8.2f,10.2f,15.f); // Ground footprint unchanged; upper details are overhead.
    Box(center,8.2f,10.2f,.45f,trim);
    for (int floor=1;floor<=3;++floor)
        Box({center.x,floor*3.5f-.14f,center.z},8.2f,10.2f,.22f,wood);
    const float x=center.x,z=center.z;
    // Street-facing gables replace the long, plain eaves of the earlier blockout.
    // Four broad wooden courses per slope: retain the silhouette without hundreds
    // of individual shingles/grain polygons on every building.
    for (int slope : {-1,1})
    {
        const auto roofPatch=[&](float a,float b,float v0,float v1,float lift,Color color) {
            Quad(at(slope*5.4f*a,15-4.5f*a+lift,v0),
                 at(slope*5.4f*a,15-4.5f*a+lift,v1),
                 at(slope*5.4f*b,15-4.5f*b+lift,v1),
                 at(slope*5.4f*b,15-4.5f*b+lift,v0),color,false);
        };
        Quad(at(0,15,-.45f),at(0,15,8.45f),at(slope*5.4f,10.5f,8.45f),
             at(slope*5.4f,10.5f,-.45f),Tint(roof,.62f),false);
        for (int row=0;row<4;++row)
        {
            const float shade=(slope==side ? .98f : .80f)*(1.f-(row%2)*.10f);
            roofPatch(row/4.f,(row+.97f)/4.f,-.45f,8.45f,.014f,Tint(roof,shade));
        }
    }
    Box(at(0,14.96f,4),8.95f,.18f,.16f,wood);
    Box(at(-2.8f,12.3f,5.8f),.8f,.8f,2.3f,trim);
    Box(at(-2.8f,14.6f,5.8f),1,1,.18f,stone);
    for (int back=0;back<2;++back)
    {
        const float v=back ? 8.12f : -.12f,out=back ? .025f : -.025f;
        Tri(at(-5.08f,10.5f,v),at(5.08f,10.5f,v),at(0,15,v),plaster,false);
        brace(-5.08f,10.5f,0,15,.19f,v+out);
        brace(0,15,5.08f,10.5f,.19f,v+out);
        panel(0,10.5f,.22f,4.45f,v+out,wood);
        panel(0,11.4f,7.8f,.18f,v+out,wood);
        for (int floor=1;floor<3;++floor)
        {
            const float y=floor*3.5f;
            for (float u : {-4.85f,-1.55f,0.f,1.55f,4.85f})
                panel(u,y,.19f,3.5f,v,wood);
            for (int bay : {-1,1})
                brace(bay*1.7f,y+.15f,bay*4.7f,y+.85f,.16f,v+out);
        }
    }
    // Exposed beams on the alley walls as well as the street frontage.
    for (int end : {-1,1})
        for (float dx : {-3.8f,0.f,3.8f})
            Quad({x+dx-.095f,3.5f,z+end*5.09f},{x+dx+.095f,3.5f,z+end*5.09f},
                 {x+dx+.095f,10.5f,z+end*5.09f},{x+dx-.095f,10.5f,z+end*5.09f},wood,false);
    for (int floor=0;floor<3;++floor)
        for (int bay : {-1,1})
        {
            const float u=bay*2.8f,y=floor*3.5f+1.05f;
            const Color glass=(floor==1 && bay==(variant==1 ? -1 : 1))
                ? Color{.59f,.44f,.28f,1} : Color{.19f,.25f,.28f,1};
            for (int back=0;back<2;++back)
            {
                const float v=back ? 8.18f : -.18f,offset=back ? .02f : -.02f;
                panel(u,y-.12f,1.55f,1.75f,v,trim);
                panel(u,y,1.25f,1.45f,v+offset,glass);
                panel(u,y,.09f,1.45f,v+offset*2,wood);
                panel(u,y+.70f,1.25f,.09f,v+offset*2,wood);
            }
            for (int end : {-1,1})
            {
                const float wx=x+bay*2.f,wz=z+end*5.12f;
                Quad({wx-.55f,y-.1f,wz},{wx+.55f,y-.1f,wz},
                     {wx+.55f,y+1.5f,wz},{wx-.55f,y+1.5f,wz},wood,false);
                Quad({wx-.425f,y,wz+end*.02f},{wx+.425f,y,wz+end*.02f},
                     {wx+.425f,y+1.35f,wz+end*.02f},{wx-.425f,y+1.35f,wz+end*.02f},
                     {.20f,.25f,.27f,1},false);
            }
        }
    // Round-headed plank door with a segmented stone arch; visual only, no interior.
    panel(0,.02f,1.9f,1.8f,-.13f,trim);
    panel(0,.02f,1.4f,1.8f,-.15f,wood);
    for (int segment=0;segment<6;++segment)
    {
        const float a=segment*3.14159265f/6,b=(segment+1)*3.14159265f/6;
        Tri(at(0,1.82f,-.15f),at(.7f*std::cos(a),1.82f+.7f*std::sin(a),-.15f),
            at(.7f*std::cos(b),1.82f+.7f*std::sin(b),-.15f),wood,false);
        Quad(at(.72f*std::cos(a),1.82f+.72f*std::sin(a),-.13f),
             at(.98f*std::cos(a),1.82f+.98f*std::sin(a),-.13f),
             at(.98f*std::cos(b),1.82f+.98f*std::sin(b),-.13f),
             at(.72f*std::cos(b),1.82f+.72f*std::sin(b),-.13f),Tint(stone,.86f+(segment%2)*.12f),false);
    }
    for (float y : {.5f,1.55f}) panel(0,y,1.3f,.10f,-.19f,iron);
    panel(.4f,1.1f,.13f,.13f,-.20f,{.61f,.51f,.32f,1});
    if (variant!=2)
    {
        const Color cloth=variant==0 ? Color{.30f,.24f,.23f,1} : Color{.23f,.31f,.32f,1};
        Quad(at(-2,2.65f,-1.1f),at(2,2.65f,-1.1f),at(2,3.05f,-.12f),at(-2,3.05f,-.12f),cloth,false);
        panel(0,2.45f,4,.20f,-1.1f,cloth);
        // Hanging sign projects perpendicular to the facade, above walking height.
        Box(at(3.65f,4.08f,-.65f),1.5f,.10f,.10f,iron);
        Box(at(3.65f,3.3f,-.72f),1.25f,.14f,.78f,wood);
    }
    // Reuse the low-poly module at different proportions/orientations. Transform
    // both geometry and its ground footprint before caching the fade bounds.
    if (angle!=0 || stretch.x!=1 || stretch.y!=1 || stretch.z!=1)
    {
        const float cosine=std::cos(angle),sine=std::sin(angle);
        const auto transform=[&](V p) -> V {
            const float x=(p.x-center.x)*stretch.x,z=(p.z-center.z)*stretch.z;
            return {center.x+x*cosine-z*sine,center.y+(p.y-center.y)*stretch.y,
                    center.z+x*sine+z*cosine};
        };
        for (size_t i=begin;i<m_faces.size();++i)
            for (V& p : m_faces[i].vertices) p=transform(p);
        for (size_t i=obstacleBegin;i<m_obstacles.size();++i)
        {
            auto& obstacle=m_obstacles[i];
            obstacle.base=transform(obstacle.base);
            obstacle.width*=stretch.x; obstacle.depth*=stretch.z;
            obstacle.height*=stretch.y; obstacle.angle+=angle;
        }
    }
    RegisterFadeBuilding(begin);
}
