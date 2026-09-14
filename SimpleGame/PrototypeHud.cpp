#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr Color Gold={.85f,.68f,.39f,1}, Ink={.035f,.049f,.064f,.95f};
    constexpr Color White={.87f,.87f,.79f,1}, Muted={.53f,.61f,.63f,1};
    constexpr Color Cyan={.35f,.80f,.91f,1}, Red={.86f,.28f,.22f,1};
}

void PrototypeWorld::DrawMap(float x,float y,float u)
{
    const float cell=5.3f*u;
    for (int ty=-10;ty<=10;++ty)
        for (int tx=-10;tx<=10;++tx)
            m_renderer.Rect(x+(tx+10)*cell,y+(ty+10)*cell,cell-u*.6f,cell-u*.6f,
                Ground(tx,ty) ? Color{.25f,.34f,.35f,1} : Color{.07f,.11f,.14f,1});
    auto marker=[&](double px,double py,Color color)
    {
        m_renderer.Rect(x+static_cast<float>(px+10)*cell,y+static_cast<float>(py+10)*cell,4*u,4*u,color);
    };
    marker(m_x,m_y,Gold);
    if (m_area==Area::City) marker(0,-2,Cyan);
    else
    {
        marker(-7,5,Cyan);
        if (m_area==Area::Labyrinth) { marker(7,-5,Cyan); marker(5,5,{.7f,.45f,.93f,1}); }
        for (const auto& e : CurrentFloor().enemies) if (e.hp>0) marker(e.x,e.y,Red);
    }
}

void PrototypeWorld::DrawUi()
{
    const float w=static_cast<float>(m_renderer.Width()),h=static_cast<float>(m_renderer.Height());
    const float u=(std::min)(w/1280.f,h/800.f);
    auto text=[&](float x,float y,const std::wstring& s,Color c,float size=16.f,float width=0.f)
    {
        m_renderer.Text(x,y,s,c,size*u,width*u);
    };
    auto panel=[&](float x,float y,float width,float height)
    {
        m_renderer.Rect(x,y,width*u,height*u,Ink);
        m_renderer.Line({x,y},{x+width*u,y},u,{.43f,.40f,.29f,.8f});
    };
    if (m_showHud && !m_dead)
    {
        m_renderer.Rect(0,0,w,89*u,{.025f,.038f,.051f,.96f});
        m_renderer.Rect(26*u,22*u,3*u,43*u,Gold);
        text(43*u,16*u,L"던전 앤 스톤",White,30);
        text(45*u,55*u,L"차원광장과 미궁  /  렌더링 프로토타입 02",Muted,13);
        const std::wstring title=m_area==Area::City ? L"라프도니아 · 차원광장" :
            m_area==Area::Rift ? L"균열 · 푸른 심장" : L"미궁 "+std::to_wstring(m_depth)+L"층 · 잊힌 회랑";
        text(w*.5f-120*u,24*u,title,m_area==Area::City ? Gold : Cyan,22,300);
        text(w-238*u,21*u,L"한 번의 죽음, 시도의 끝",Red,17);
        text(w-238*u,52*u,L"바바리안 / 도끼 탐험가",Muted,14);

        panel(24*u,112*u,248,154);
        text(40*u,126*u,m_area==Area::City ? L"도시를 지탱하는 원정" : L"살아서 돌아갈 것",Gold,20);
        if (m_area==Area::City)
        {
            text(40*u,160*u,L"마석은 도시의 식량과 자원이 된다.\n차원광장에서 다음 원정을 시작하자.",White,15,219);
            text(40*u,215*u,m_gateOpen ? L"1일 자정 · 차원문 개방 중" : L"차원문 닫힘 · T: 다음 개방일",Cyan,15,219);
            text(40*u,241*u,L"도시 달력: "+std::to_wstring(m_month)+L"월 / 시간 압축 예시",Muted,12,219);
        }
        else
        {
            text(40*u,160*u,L"새로운 종을 찾아 영혼력을 얻자.\n붉은 공격 예고에서 벗어난 뒤 반격.",White,15,219);
            text(40*u,215*u,L"청색 포탈: 귀환 / 다음 층",Cyan,15,219);
            text(40*u,241*u,L"보라색 포탈: 조건부 균열",Muted,12,219);
        }

        panel(w-226*u,112*u,202,272);
        text(w-210*u,126*u,L"탐험 기록",Gold,20);
        text(w-210*u,160*u,L"마석  "+std::to_wstring(m_stones)+L"개",White,18);
        text(w-210*u,188*u,L"영혼력  "+std::to_wstring(m_firstKills)+L" / 첫 처치 3종",Cyan,14,174);
        DrawMap(w-181*u,225*u,u);
        text(w-210*u,350*u,L"주변 지도 · 전체 공개 예시",Muted,12,174);

        panel(24*u,h-167*u,228,96);
        text(40*u,h-154*u,L"탐험가의 생명",Gold,15);
        m_renderer.Rect(40*u,h-123*u,193*u,8*u,{.18f,.16f,.16f,1});
        m_renderer.Rect(40*u,h-123*u,193*u*m_health/100.f,8*u,Red);
        text(40*u,h-103*u,std::to_wstring(m_health)+L" / 100",White,17);

        const float sx=w*.5f-277*u;
        for (int i=0;i<3;++i)
        {
            const float x=sx+i*185*u;
            panel(x,h-155*u,175,83);
            text(x+12*u,h-145*u,L"정수 슬롯 "+std::to_wstring(i+1),Gold,14);
            text(x+12*u,h-116*u,i>=Slots() ? L"잠김 · 첫 처치 2종" : EssenceName(m_essences[i]),
                 i>=Slots() ? Muted : White,14,151);
            text(x+12*u,h-92*u,i>=Slots() ? L"영혼력으로 개방" : L"숫자 키로 정수 흡수",Muted,11,151);
        }
        if (!m_pending.empty()) text(sx,h-181*u,std::wstring(L"흡수 대기: ")+EssenceName(m_pending.front()),Cyan,15,520);
        m_renderer.Rect(0,h-54*u,w,54*u,{.025f,.038f,.051f,.97f});
        text(26*u,h-45*u,L"WASD 이동   왼쪽 Shift 달리기   E 상호작용   J 공격   1~3 정수   T 도시 대기   H 화면만 보기",White,14,1160);
        text(26*u,h-23*u,L"F3 후처리   F4 블룸   F5 비네트   F6 블러   [ / ] 노출   휠 확대  ·  최초 종 처치 정수 확정 지급은 시연 규칙",Muted,12,1190);
        if (m_grid) m_renderer.Text(28*u,92*u,m_renderer.PostStatus(),Muted,.95f*u);

        if (m_toastTime>0 && !m_dialogOpen)
        {
            const float bx=w*.5f-275*u,by=h-263*u;
            panel(bx,by,550,70);
            text(bx+15*u,by+10*u,m_toast,White,15,520);
        }
    }

    // Critical interactions and death remain visible in the HUD-hidden presentation mode.
    if (!m_dead && !m_dialogOpen)
    {
        const auto target=NearestTarget();
        if (target.action!=Interaction::None)
        {
            const float bx=w*.5f-160*u,by=h*.60f;
            panel(bx,by,320,34);
            text(bx+12*u,by+4*u,std::wstring(L"[E] ")+target.label,Gold,17,296);
        }
    }
    if (m_dialogOpen)
    {
        const float bx=w*.5f-340*u,by=h-368*u;
        panel(bx,by,680,178);
        m_renderer.Rect(bx,by,3*u,178*u,Gold);
        text(bx+22*u,by+13*u,m_speaker,Gold,20,636);
        text(bx+22*u,by+49*u,m_dialog,White,19,636);
        text(bx+22*u,by+150*u,L"E 닫기 · 대화 중 일시정지 · 미리 작성된 대화",Muted,13,636);
    }
    if (m_dead)
    {
        m_renderer.Rect(0,0,w,h,{.02f,.025f,.035f,.85f});
        const float bx=w*.5f-280*u,by=h*.5f-140*u;
        panel(bx,by,560,280);
        text(bx+40*u,by+26*u,L"이번 탐험은 끝났다",Red,34,480);
        text(bx+40*u,by+90*u,L"부활도, 정수의 계승도 없다.\n다음 시도에 남는 것은 당신이 배운 공략뿐.",White,21,480);
        text(bx+40*u,by+167*u,L"도달 층 "+std::to_wstring(m_depth)+L"  /  첫 처치 "+std::to_wstring(m_firstKills)+
             L"종  /  마석 "+std::to_wstring(m_stones)+L"개",Muted,17,480);
        text(bx+40*u,by+227*u,L"[R] 처음부터 새로 시작     [Esc] 종료",Gold,20,480);
    }
}
