#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

void PrototypeWorld::SelectStudy(bool layout)
{
    m_layoutStudy=layout;
    m_moving=false; m_stride=0;
    if (layout)
    {
        BuildLayoutStudy();
        m_labels=true;
        LayoutFocus(1);
    }
    else
    {
        BuildStreetStudy();
        m_labels=false;
        ResetStudy();
    }
}

void PrototypeWorld::BuildLayoutStudy()
{
    m_layoutStudy=true; m_scaleStudy=false; m_streetStudy=false;
    m_faces.clear(); m_obstacles.clear(); m_landmarks.clear(); m_roads.clear();
    m_fadeBuildings.clear(); m_houses=0;
    // Compressed planning coordinates, NOT metres or a walkable city simulation.
    m_boundary={{-315,0,-80},{-245,0,-225},{-70,0,-270},{120,0,-250},
        {285,0,-145},{325,0,45},{260,0,200},{110,0,275},
        {-80,0,275},{-250,0,210},{-320,0,60}};
    m_districts={
        {L"1 카르논",{-10,0,-10},{},{.65f,.59f,.44f,1}},
        {L"2 컴멜비",{-90,0,-75},{},{.50f,.44f,.36f,1}},
        {L"3 컴멜비",{-100,0,40},{},{.55f,.48f,.39f,1}},
        {L"4 컴멜비",{-10,0,100},{},{.51f,.45f,.37f,1}},
        {L"5 컴멜비",{80,0,30},{},{.57f,.50f,.40f,1}},
        {L"6 노움트리",{200,0,-10},{},{.27f,.52f,.25f,1}},
        {L"7 라비기온",{-175,0,-165},{},{.39f,.43f,.46f,1}},
        {L"8 라비기온",{-225,0,-25},{},{.43f,.46f,.49f,1}},
        {L"9 라비기온",{-170,0,115},{},{.38f,.42f,.44f,1}},
        {L"10 라비기온",{-70,0,220},{},{.44f,.47f,.49f,1}},
        {L"11 라비기온",{100,0,195},{},{.40f,.44f,.47f,1}},
        {L"12 라비기온",{120,0,-180},{},{.44f,.48f,.50f,1}},
        {L"13 라비기온",{-20,0,-185},{},{.38f,.42f,.46f,1}},
        {L"14 비프론",{-240,0,190},{},{.35f,.27f,.27f,1}}
    };
    // Clip shared half-planes so every district has a closed non-overlapping cell.
    // This is a review proposal; seeds can move after area/adjacency feedback.
    for (size_t i=0;i<m_districts.size();++i)
    {
        auto poly=m_boundary;
        const V c=m_districts[i].center;
        for (size_t j=0;j<m_districts.size();++j)
        {
            if (i==j || poly.empty()) continue;
            const V d=m_districts[j].center;
            const float nx=d.x-c.x,nz=d.z-c.z;
            const float limit=(d.x*d.x+d.z*d.z-c.x*c.x-c.z*c.z)*.5f;
            std::vector<V> clipped;
            for (size_t k=0;k<poly.size();++k)
            {
                const V a=poly[k],b=poly[(k+1)%poly.size()];
                const float fa=a.x*nx+a.z*nz-limit,fb=b.x*nx+b.z*nz-limit;
                if (fa<=0) clipped.push_back(a);
                if ((fa<=0)!=(fb<=0))
                {
                    const float t=fa/(fa-fb);
                    clipped.push_back({a.x+(b.x-a.x)*t,0,a.z+(b.z-a.z)*t});
                }
            }
            poly=clipped;
        }
        m_districts[i].boundary=poly;
        for (size_t k=1;k+1<poly.size();++k)
            Tri(poly[0],poly[k],poly[k+1],m_districts[i].ground,false);
    }
    const auto edge=[&](V a,V b,float width,Color color) {
        const float length=std::hypot(b.x-a.x,b.z-a.z);
        if (length<.01f) return;
        Box({(a.x+b.x)/2,.03f,(a.z+b.z)/2},length,width,.04f,color,
            std::atan2(b.z-a.z,b.x-a.x));
    };
    for (size_t i=0;i<m_districts.size();++i)
    {
        const auto& poly=m_districts[i].boundary;
        for (size_t k=0;k<poly.size();++k)
            edge(poly[k],poly[(k+1)%poly.size()],i==13 ? 4.f : 1.4f,
                 i==13 ? Color{.72f,.42f,.32f,1} : Color{.19f,.23f,.25f,1});
    }
    for (size_t k=0;k<m_boundary.size();++k)
        edge(m_boundary[k],m_boundary[(k+1)%m_boundary.size()],4,{.69f,.70f,.66f,1});

    // Connected, uneven road network. Bifron has exactly one planned approach.
    const int links[][2]={{0,1},{0,2},{0,3},{0,4},{1,2},{2,3},{3,4},
        {1,6},{2,7},{2,8},{3,9},{4,10},{4,5},{5,11},{0,12},
        {6,12},{12,11},{7,8},{9,10},{8,13}};
    for (const auto& link : links)
        Roadway(m_districts[link[0]].center,m_districts[link[1]].center,
                link[1]==13 ? 4.f : 8.f);
    Roadway({0,0,275},m_districts[3].center,12);
    Box({0,.28f,271},24,9,.2f,{.77f,.68f,.46f,1}); // Gate footprint only.
    Box({-10,.3f,-10},27,24,.5f,{.76f,.68f,.50f,1}); // Palace reservation, not a building.
    // Portal plaza reservations are squares, not fountains or active portals.
    for (size_t i=6;i<=12;++i)
    {
        const V c=m_districts[i].center;
        Box({c.x,.30f,c.z},23,23,.10f,{.33f,.70f,.72f,1});
        Box({c.x,.41f,c.z},17,17,.10f,{.19f,.29f,.32f,1});
    }
    // Straight agricultural spine and a garden reservation within green district 6.
    Roadway({200,0,-90},{200,0,85},7);
    Box({225,.30f,0},28,38,.10f,{.51f,.65f,.32f,1});
    Box({225,.41f,0},22,32,.10f,{.32f,.46f,.25f,1});
}

void PrototypeWorld::LayoutFocus(int view)
{
    if (view<1 || view>7) return;
    m_observing=true; m_view=view;
    m_cameraX=0; m_cameraZ=5; m_cameraHeight=0;
    m_yaw=0; m_pitch=view==2 ? 1.5707963f : 1.05f;
    m_zoom=view==2 ? .43f : .49f;
    if (view>=3)
    {
        const int indices[]={0,8,2,5,13};
        const V c=m_districts[indices[view-3]].center;
        m_cameraX=c.x; m_cameraZ=c.z; m_pitch=1.3f; m_zoom=1.f;
    }
}

void PrototypeWorld::DrawLayoutHud()
{
    const float w=static_cast<float>(m_renderer.Width()),h=static_cast<float>(m_renderer.Height());
    const float u=(std::min)(w/1280.f,h/800.f);
    const Color ink={.05f,.07f,.09f,.92f},white={.92f,.92f,.88f,1},muted={.74f,.79f,.80f,1};
    if (m_labels)
        for (const auto& district : m_districts)
        {
            const Point p=Project(district.center);
            if (p.x<52*u || p.x>w-52*u || p.y<130*u || p.y>h-110*u) continue;
            m_renderer.Rect(p.x-51*u,p.y-28*u,102*u,22*u,ink);
            m_renderer.Text(p.x-46*u,p.y-26*u,std::wstring(district.name),white,12*u,94*u);
        }
    if (!m_showHud) return;
    m_renderer.Rect(20*u,18*u,w-40*u,96*u,ink);
    m_renderer.Text(36*u,28*u,L"3단계 · 라프도니아 14구역 배치안",white,22*u,w-72*u);
    m_renderer.Text(36*u,60*u,L"황토: 왕가·상업 / 녹색: 노움트리 / 회색: 주거 / 적갈색: 비프론 / 청록 사각형: 포탈 광장 7곳",muted,13*u,w-72*u);
    std::array<float,5> area={};
    for (size_t i=0;i<m_districts.size();++i)
    {
        float sum=0;
        const auto& poly=m_districts[i].boundary;
        for (size_t k=0;k<poly.size();++k)
        {
            const V a=poly[k],b=poly[(k+1)%poly.size()];
            sum+=a.x*b.z-b.x*a.z;
        }
        const size_t group=i==0 ? 0 : i<5 ? 1 : i==5 ? 2 : i<13 ? 3 : 4;
        area[group]+=std::abs(sum)*.5f;
    }
    float total=0; for (float value : area) total+=value;
    std::wostringstream ratios;
    ratios<<std::fixed<<std::setprecision(1)<<L"면적 비율(인구 아님): ";
    const wchar_t* names[]={L"카르논",L"컴멜비",L"노움트리",L"라비기온",L"비프론"};
    for (size_t i=0;i<area.size();++i) ratios<<names[i]<<L" "<<(total>0 ? area[i]*100/total : 0)<<L"%  ";
    m_renderer.Text(36*u,86*u,ratios.str(),muted,12*u,w-72*u);
    m_renderer.Rect(20*u,h-103*u,w-40*u,83*u,ink);
    m_renderer.Text(36*u,h-93*u,L"WASD 지도 이동 · 휠 확대 · Q/E 회전 · V 각도 · 1 전체 · 2 평면 · R 초기화 · 9 거리 샘플 · 8 배치도",white,13*u,w-72*u);
    m_renderer.Text(36*u,h-68*u,L"3 카르논 · 4 주거 · 5 상업 · 6 노움트리 · 7 비프론 / F1 구역명 · H 안내",muted,13*u,w-72*u);
    m_renderer.Text(36*u,h-43*u,L"축약 배치 검토용: 실제 크기·도보 시간 아님 / 성문·왕성·키아르비스는 자리만 표시 / 세부 건물 없음",muted,12*u,w-72*u);
}
