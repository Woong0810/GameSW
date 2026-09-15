#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

void PrototypeWorld::DrawHud()
{
    if (!m_showHud) return;
    const float w=static_cast<float>(m_renderer.Width()),h=static_cast<float>(m_renderer.Height());
    const float u=(std::min)(w/1280.f,h/800.f);
    const Color ink={.055f,.085f,.105f,.91f},ivory={.94f,.90f,.78f,1},muted={.69f,.76f,.76f,1},gold={.84f,.68f,.40f,1};
    auto text=[&](float x,float y,const std::wstring& value,Color c,float size,float width) {
        m_renderer.Text(x*u,y*u,value,c,size*u,width*u);
    };
    m_renderer.Rect(22*u,20*u,354*u,82*u,ink);
    m_renderer.Rect(22*u,20*u,3*u,82*u,gold);
    text(40,31,L"라프도니아",ivory,29,310);
    text(41,73,L"성채도시 · 보행 프로토타입 05",muted,13,310);
    const wchar_t* view=m_observing ? L"자유 관찰" : L"바바리안 · 도시 탐색";
    if (m_view==1) view=L"도시 전체";
    if (m_view==2) view=L"정문과 분수 광장";
    if (m_view==3) view=L"중앙 왕성";
    if (m_view==4) view=L"주거 구역";
    m_renderer.Rect(w-240*u,20*u,218*u,73*u,ink);
    m_renderer.Text(w-224*u,32*u,std::wstring(view),ivory,17*u,184*u);
    m_renderer.Text(w-224*u,60*u,L"확대 "+std::to_wstring(static_cast<int>(m_zoom*100))+
        L"%  /  "+(m_pitch>.8f ? L"높은 시점" : L"사선 시점"),muted,13*u,190*u);

    m_renderer.Rect(22*u,h-92*u,w-44*u,70*u,ink);
    m_renderer.Text(40*u,h-80*u,m_observing ?
                    L"관찰 모드 | WASD 카메라 이동   휠 확대   Q / E 회전   V 시점 높이   R / Tab 플레이어 복귀" :
                    L"WASD 이동   왼쪽 Shift 달리기   휠 확대   Q / E 회전   V 시점 높이   Tab 도시 관찰   R 추적",
                    ivory,15*u,w-80*u);
    m_renderer.Text(40*u,h-52*u,L"관찰: 1 전체 / 2 광장 / 3 왕성 / 4 주거지   F1 구역명   F2 조명·안개   F3 후처리   H 안내",
                    muted,13*u,w-80*u);
    if (m_labels)
    {
        m_renderer.Rect(22*u,115*u,354*u,85*u,ink);
        text(40,128,L"주거 건물 "+std::to_wstring(m_houses)+L"동 · 코드 생성 도형",ivory,14,314);
        text(40,153,L"상층 진입: 정면 대로의 계단 이용",muted,12,314);
        text(40,176,L"건물 내부·전투 없음 / 임시 도형 캐릭터",muted,12,314);
    }
}
