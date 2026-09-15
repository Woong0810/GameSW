#include "stdafx.h"
#include "PrototypeWorld.h"

void PrototypeWorld::BuildStreetStudy()
{
    m_scaleStudy=true; m_streetStudy=true;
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

void PrototypeWorld::StreetBuilding(V center,int side,int variant)
{
    const size_t begin=m_faces.size();
    ++m_houses;
    const Color stone=Tint({.57f,.59f,.58f,1},1.f-variant*.035f);
    const Color trim={.46f,.49f,.49f,1},wood={.26f,.23f,.21f,1};
    const Color roof=Tint({.28f,.33f,.37f,1},1.f-variant*.055f);
    // u runs along the frontage, v away from the road; mirror for each side.
    const auto at=[&](float u,float y,float v) -> V {
        return {center.x+side*(v-4),center.y+y,center.z+u};
    };
    const auto panel=[&](float u,float y,float width,float height,float v,Color color) {
        Quad(at(u-width/2,y,v),at(u+width/2,y,v),at(u+width/2,y+height,v),
             at(u-width/2,y+height,v),color,false);
    };
    Box(center,8,10,10.5f,stone);
    Block(center,8.2f,10.2f,13.5f); // Includes shallow plinth and corner stones.
    Box(center,8.2f,10.2f,.45f,trim);
    for (int floor=1;floor<=3;++floor)
        Box({center.x,floor*3.5f-.14f,center.z},8.18f,10.18f,.18f,trim);
    const float x=center.x,z=center.z;
    Quad({x-4.35f,10.5f,z-5.35f},{x-4.35f,10.5f,z+5.35f},
         {x,13.5f,z+5.35f},{x,13.5f,z-5.35f},roof);
    Quad({x,13.5f,z-5.35f},{x,13.5f,z+5.35f},
         {x+4.35f,10.5f,z+5.35f},{x+4.35f,10.5f,z-5.35f},roof);
    Tri({x-4,10.5f,z+5},{x+4,10.5f,z+5},{x,13.5f,z+5},stone);
    Tri({x+4,10.5f,z-5},{x-4,10.5f,z-5},{x,13.5f,z-5},stone);
    Box({x,13.48f,z},.16f,10.8f,.12f,trim);
    Box({x+side*1.8f,11.9f,z-2.8f},.8f,.8f,1.7f,trim);
    Box({x+side*1.8f,13.6f,z-2.8f},1,1,.18f,stone);
    for (int row=0;row<15;++row)
        for (int corner : {-1,1})
            Box(at(corner*4.85f,row*.68f+.5f,.05f),.22f,.45f,.28f,Tint(stone,1.08f));
    for (int floor=0;floor<3;++floor)
        for (int bay : {-1,1})
        {
            const float u=bay*2.8f,y=floor*3.5f+1.05f;
            const Color glass=(floor==1 && bay==(variant==1 ? -1 : 1))
                ? Color{.59f,.44f,.28f,1} : Color{.19f,.25f,.28f,1};
            for (int back=0;back<2;++back)
            {
                const float v=back ? 8.02f : -.02f,offset=back ? .02f : -.02f;
                panel(u,y-.12f,1.55f,1.75f,v,trim);
                panel(u,y,1.25f,1.45f,v+offset,glass);
                panel(u,y,.09f,1.45f,v+offset*2,wood);
                panel(u,y+.70f,1.25f,.09f,v+offset*2,wood);
            }
            for (int end : {-1,1})
                Box({x+bay*2.f,y,z+end*5.02f},.9f,.03f,1.4f,{.20f,.25f,.27f,1});
        }
    panel(0,.02f,1.65f,2.6f,-.04f,trim);
    panel(0,.02f,1.25f,2.3f,-.06f,wood);
    for (int plank=-2;plank<=2;++plank)
        panel(plank*.23f,.04f,.018f,2.25f,-.08f,{.14f,.17f,.18f,1});
    panel(.4f,1.1f,.13f,.13f,-.10f,{.61f,.51f,.32f,1});
    if (variant!=2)
    {
        const Color cloth=variant==0 ? Color{.30f,.24f,.23f,1} : Color{.23f,.31f,.32f,1};
        Quad(at(-2,2.65f,-1.1f),at(2,2.65f,-1.1f),at(2,3.05f,-.12f),at(-2,3.05f,-.12f),cloth,false);
        panel(0,2.45f,4,.20f,-1.1f,cloth);
        panel(3.6f,2.7f,.75f,.8f,-.14f,wood);
        panel(3.6f,2.96f,.44f,.16f,-.16f,{.67f,.61f,.44f,1});
    }
    // Attached details fade with the building; collision is unaffected.
    m_fadeBuildings.push_back({begin,m_faces.size()});
}
