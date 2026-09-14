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
    for (const auto& t : Targets()) marker(t.x,t.y,Cyan);
    if (m_area==Area::Labyrinth)
        for (const auto& e : m_enemies) if (e.hp>0) marker(e.x,e.y,Red);
    marker(m_x,m_y,Gold);
}

void PrototypeWorld::DrawUi()
{
    const float w=static_cast<float>(m_renderer.Width()),h=static_cast<float>(m_renderer.Height());
    const float u=(std::min)(w/1280.f,h/800.f);
    auto text=[&](float x,float y,const std::wstring& s,Color c,float size=16.f,float width=0.f)
    { m_renderer.Text(x,y,s,c,size*u,width*u); };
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
        text(45*u,55*u,L"첫 원정 / 프로토타입 03",Muted,13);
        text(w*.5f-145*u,24*u,AreaName(),m_area==Area::Labyrinth ? Cyan : Gold,22,340);
        text(w-238*u,21*u,L"바바리안 · 도끼 탐험가",White,17);
        text(w-238*u,52*u,L"사망하면 성지에서 처음부터",Red,14);

        panel(24*u,112*u,258,175);
        text(40*u,126*u,m_reported ? L"첫 원정 완료" : L"장로의 첫 원정",Gold,20);
        text(40*u,161*u,Objective(),White,15,225);
        text(40*u,230*u,L"달력: "+std::to_wstring(m_month)+L"월 1일 / 시간 생략",Muted,12,225);
        text(40*u,253*u,m_gateOpen ? L"차원문 개방 · 1층만 탐험" : L"차원문 닫힘 · 거점에서 T",Cyan,14,225);
        panel(24*u,307*u,258,104);
        text(40*u,321*u,L"원정 기록",Gold,17);
        text(40*u,349*u,L"고블린 처치 "+std::to_wstring(m_kills)+L" · 조사 "+(m_surveyed ? L"완료" : L"미완료"),White,14,230);
        const int alive=static_cast<int>(std::count_if(m_enemies.begin(),m_enemies.end(),
            [](const Enemy& e) { return e.hp>0; }));
        text(40*u,377*u,m_area==Area::Labyrinth ? L"동굴의 남은 고블린: "+std::to_wstring(alive) :
            L"성지 휴식처: 치료와 회복약 보충",Muted,13,230);

        const float rx=w-250*u;
        panel(rx,112*u,226,456);
        text(rx+16*u,126*u,L"탐험가 상태",Gold,20);
        text(rx+16*u,160*u,L"레벨 "+std::to_wstring(m_level)+L" · 경험치 "+std::to_wstring(m_experience)+L" / 3",White,16,194);
        text(rx+16*u,190*u,L"육체 "+std::to_wstring(m_body)+L"  정신 "+std::to_wstring(m_mind),White,15,194);
        text(rx+16*u,217*u,L"이능 "+std::to_wstring(EssenceCount(0))+L"  아이템 레벨 1",White,15,194);
        text(rx+16*u,244*u,L"종합전투수치 "+std::to_wstring(CombatPower()),Gold,16,194);
        text(rx+16*u,273*u,L"영혼력 "+std::to_wstring(m_soul)+L" · 슬롯과 독립",Muted,13,194);
        text(rx+16*u,300*u,L"마석 "+std::to_wstring(m_stones)+L" / 화폐 "+std::to_wstring(m_coins)+L"닢",White,14,194);
        DrawMap(rx+57*u,337*u,u);
        text(rx+16*u,464*u,L"금색: 나 / 청색: 상호작용",Muted,12,194);
        text(rx+16*u,486*u,L"붉은색: 고블린 / 전체 공개",Muted,12,194);
        text(rx+16*u,517*u,L"반복 처치 경험치 없음",Cyan,13,194);
        text(rx+16*u,539*u,L"정수 드롭 8% · 시연 수치",Muted,12,194);

        panel(24*u,h-170*u,250,102);
        text(40*u,h-159*u,L"생명 "+std::to_wstring(m_health)+L" / 100",Gold,16);
        m_renderer.Rect(40*u,h-128*u,217*u,9*u,{.18f,.16f,.16f,1});
        m_renderer.Rect(40*u,h-128*u,217*u*m_health/100.f,9*u,Red);
        text(40*u,h-106*u,L"C 회복약 "+std::to_wstring(m_medicines)+L"개 · 35 회복",White,14,217);
        text(40*u,h-84*u,L"회복약 재사용 대기 "+std::to_wstring(static_cast<int>(std::ceil(m_medicineCooldown)))+L"초",Muted,11,217);

        const float sx=310*u;
        for (int i=0;i<3;++i)
        {
            const float x=sx+i*191*u;
            panel(x,h-157*u,181,89);
            text(x+12*u,h-147*u,L"정수 슬롯 "+std::to_wstring(i+1),Gold,14);
            text(x+12*u,h-122*u,i>=Slots() ? L"레벨 "+std::to_wstring(i+1)+L"에 개방" : EssenceName(m_essences[i]),
                 i>=Slots() ? Muted : White,13,157);
            text(x+12*u,h-95*u,i>=Slots() ? L"레벨당 슬롯 +1" : L"1 흡수 · Q 덫 생성",Muted,12,157);
        }
        if (!m_pending.empty())
            text(sx,h-185*u,L"흡수 대기: 고블린 정수 "+std::to_wstring(m_pending.size())+L"개",Cyan,15,560);
        if (EssenceCount(0)>0)
        {
            text(sx,h-229*u,L"인내심 +2 · 후각 +2 · 독내성 +3 · 손재주 +2 · 시각 +3",White,13,620);
            text(sx,h-207*u,L"근접 마비독 · 덫 대기 "+std::to_wstring(static_cast<int>(std::ceil(m_trapCooldown)))+L"초",Cyan,13,620);
        }
        m_renderer.Rect(0,h-54*u,w,54*u,{.025f,.038f,.051f,.97f});
        text(26*u,h-45*u,L"WASD 이동  왼쪽 Shift 달리기  E 대화/조사  J 공격  C 회복약  Q 덫  1 정수  T 다음 달",White,14,1210);
        text(26*u,h-23*u,L"K 신관 정수 제거  H HUD  F3 후처리  F4 블룸  F5 비네트  F6 블러  휠 확대  Esc 종료",Muted,12,1210);
        if (m_grid) m_renderer.Text(28*u,92*u,m_renderer.PostStatus(),Muted,.95f*u);
        if (m_toastTime>0 && !m_dialogOpen)
        {
            const float bx=w*.5f-310*u,by=105*u;
            panel(bx,by,620,92);
            text(bx+15*u,by+10*u,m_toast,White,15,590);
        }
    }
    if (!m_dead && !m_dialogOpen)
    {
        const auto target=NearestTarget();
        if (target.action!=Interaction::None)
        {
            const float bx=w*.5f-175*u,by=h*.60f;
            panel(bx,by,350,37);
            text(bx+12*u,by+5*u,std::wstring(L"[E] ")+target.label,Gold,17,326);
        }
    }
    if (m_dialogOpen)
    {
        const float bx=w*.5f-350*u,by=h-400*u;
        panel(bx,by,700,205);
        m_renderer.Rect(bx,by,3*u,205*u,Gold);
        text(bx+22*u,by+13*u,m_speaker,Gold,20,656);
        text(bx+22*u,by+49*u,m_dialog,White,18,656);
        text(bx+22*u,by+176*u,L"E 닫기 · 대화 중 일시정지 · 회차 진행에 따른 고정 대사",Muted,13,656);
    }
    if (m_dead)
    {
        m_renderer.Rect(0,0,w,h,{.02f,.025f,.035f,.85f});
        const float bx=w*.5f-280*u,by=h*.5f-140*u;
        panel(bx,by,560,280);
        text(bx+40*u,by+26*u,L"이번 탐험은 끝났다",Red,34,480);
        text(bx+40*u,by+90*u,L"바바리안 성지에서 새로운 시도를 시작한다.\n정수, 경험치, 재화와 NPC의 기억은 초기화된다.",White,20,480);
        text(bx+40*u,by+167*u,L"수정 동굴 / 고블린 "+std::to_wstring(m_kills)+L"마리 / 조사 "+
            (m_surveyed ? L"완료" : L"미완료"),Muted,17,480);
        text(bx+40*u,by+227*u,L"[R] 성지에서 다시 시작     [Esc] 종료",Gold,20,480);
    }
}
