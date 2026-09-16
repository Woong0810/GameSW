#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::SelectMarketStudy()
{
    BuildMarketStudy();
    m_labels=false;
    ResetStudy();
}

void PrototypeWorld::BuildMarketStudy()
{
    m_marketStudy=true; m_scaleStudy=true; m_streetStudy=false; m_layoutStudy=false;
    m_faces.clear(); m_obstacles.clear(); m_districts.clear(); m_roads.clear();
    m_landmarks.clear(); m_boundary.clear(); m_fadeBuildings.clear(); m_houses=0;
    // A walkable local block INSIDE district 5, not a replacement for its city-map shape.
    Box({0,-.3f,0},80,100,.3f,{.30f,.32f,.31f,1});
    const auto pave=[&](float x,float z,float width,float depth,float y,Color color) {
        const int cols=static_cast<int>(std::ceil(width/2)),rows=static_cast<int>(std::ceil(depth/2));
        const float dx=width/cols,dz=depth/rows;
        Quad({x-width/2,y-.002f,z-depth/2},{x-width/2,y-.002f,z+depth/2},
             {x+width/2,y-.002f,z+depth/2},{x+width/2,y-.002f,z-depth/2},Tint(color,.75f),false);
        for (int row=0;row<rows;++row)
            for (int col=0;col<cols;++col)
            {
                const float a=x-width/2+col*dx+.025f,b=z-depth/2+row*dz+.025f;
                const Color stone=Tint(color,.95f+(Hash(row*cols+col)%7)*.012f);
                Quad({a,y,b},{a,y,b+dz-.05f},{a+dx-.05f,y,b+dz-.05f},{a+dx-.05f,y,b},stone,false);
            }
    };
    pave(0,0,12,90,.022f,{.43f,.44f,.42f,1});
    for (int side : {-1,1})
    {
        pave(side*8.f,0,4,90,.024f,{.51f,.51f,.48f,1});
        pave(side*22.f,22,6,44,.024f,{.37f,.39f,.38f,1});
        pave(side*14.f,7,28,6,.026f,{.42f,.43f,.40f,1});
        pave(side*14.f,24,28,5,.026f,{.42f,.43f,.40f,1});
        pave(side*17.f,-24,34,6,.026f,{.42f,.43f,.40f,1});
        pave(side*30.f,-10,5,28,.024f,{.37f,.39f,.38f,1});
        // Roadside buildings leave a central opening for the market square.
        StreetBuilding({side*14.f,0,-34},side,1);
        StreetBuilding({side*14.f,0,16},side,side==1 ? 0 : 1);
        StreetBuilding({side*14.f,0,32},side,side==1 ? 0 : 2);
        StreetBuilding({side*22.f,0,-10},side,1);
    }
    // A second western row defines a real back lane, with passages at both ends.
    StreetBuilding({-30,0,14},-1,1);
    StreetBuilding({-30,0,32},-1,2);
    pave(-35,23,3,40,.024f,{.34f,.36f,.35f,1});
    pave(0,-10,34,28,.029f,{.52f,.50f,.44f,1});
    // A simple inlaid border gives the plaza a different rhythm from the avenue.
    for (int side : {-1,1})
    {
        Box({side*16.5f,.03f,-10},.25f,27,.003f,{.65f,.60f,.46f,1});
        Box({0,.03f,-10+side*13.5f},33,.25f,.003f,{.65f,.60f,.46f,1});
    }
    for (int side : {-1,1})
        for (int row=0;row<2;++row)
        {
            const V p={side*10.f,0,-17.f+row*12.f};
            const size_t begin=m_faces.size();
            const Color wood={.29f,.23f,.17f,1};
            const Color cloth=side<0 ? Color{.43f,.29f,.22f,1} : Color{.32f,.37f,.29f,1};
            Box({p.x,.2f,p.z},3.2f,2.4f,.82f,wood);
            Box({p.x,1.02f,p.z},3.5f,2.7f,.12f,{.43f,.34f,.23f,1});
            for (int a : {-1,1})
                for (int b : {-1,1}) Box({p.x+a*1.55f,0,p.z+b*1.12f},.10f,.10f,2.5f,wood);
            Quad({p.x-1.85f,2.5f,p.z-1.4f},{p.x-1.85f,2.5f,p.z+1.4f},
                 {p.x,2.9f,p.z+1.4f},{p.x,2.9f,p.z-1.4f},cloth,false);
            Quad({p.x,2.9f,p.z-1.4f},{p.x,2.9f,p.z+1.4f},
                 {p.x+1.85f,2.5f,p.z+1.4f},{p.x+1.85f,2.5f,p.z-1.4f},Tint(cloth,.85f),false);
            for (int crate=-1;crate<=1;++crate)
            {
                Box({p.x+crate*.94f,1.14f,p.z},.78f,1.4f,.22f,Tint(wood,1.2f));
                for (int item=0;item<3;++item)
                    Box({p.x+crate*.94f,1.36f,p.z-.42f+item*.4f},.46f,.30f,.18f,
                        row==0 ? Color{.56f,.43f,.24f,1} : Color{.39f,.43f,.28f,1});
            }
            Block(p,3.5f,2.7f,2.9f);
            m_fadeBuildings.push_back({begin,m_faces.size()});
        }
    // Street furniture stays outside the twelve-metre central route.
    for (int side : {-1,1})
    {
        const V p={side*16.f,0,4};
        Box(p,.45f,.45f,.25f,{.35f,.37f,.36f,1});
        Box({p.x,.25f,p.z},.12f,.12f,2.4f,{.17f,.19f,.18f,1});
        Box({p.x,2.65f,p.z},.4f,.4f,.5f,{.76f,.54f,.28f,1});
        Box({p.x,3.15f,p.z},.55f,.55f,.12f,{.22f,.25f,.23f,1});
        Block(p,.55f,.55f,3.27f);
        Box({side*16.f,0,-.5f},.8f,2.8f,.52f,{.32f,.26f,.18f,1});
        Block({side*16.f,0,-.5f},.8f,2.8f,.52f);
    }
    for (int i=0;i<3;++i)
    {
        const V p={-25.2f,0,12+i*1.3f};
        Cylinder(p,.42f,.95f,{.36f,.28f,.18f,1},8);
        Cylinder({p.x,.20f,p.z},.44f,.09f,{.20f,.22f,.21f,1},8);
        Cylinder({p.x,.72f,p.z},.44f,.09f,{.20f,.22f,.21f,1},8);
        Block(p,.9f,.9f,.95f);
    }
    m_landmarks={{{0,.1f,40},L"시장 진입 대로"},{{0,.1f,-10},L"컴멜비 시장 광장"},
        {{14,11,32},L"여관 · 외관"},{{-30,11,14},L"공방 · 외관"},
        {{-22,.1f,24},L"공방 뒤편 골목"},{{0,.1f,-43},L"대로 북쪽 · 검토 경계"}};
}
