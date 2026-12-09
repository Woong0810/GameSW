#include "stdafx.h"
#include "ExplorationGuide.h"
#include "ApplicationInput.h"
#include "InventoryUiLayout.h"
#include "UiAssets.h"
#include <algorithm>
#include <array>
#include <utility>

namespace
{
using Rect = InventoryUi::Rect;
constexpr float Width = 960.f, Height = 720.f;
constexpr Rect Previous{68, 628, 132, 39}, Next{718, 628, 132, 39}, Close{365, 625, 230, 45};
constexpr Color Ink{.18f,.105f,.062f,1}, Muted{.35f,.23f,.125f,1}, Accent{.46f,.12f,.075f,1};
constexpr Color Rule{.41f,.27f,.14f,.55f}, ButtonText{1,.92f,.76f,1};
constexpr wchar_t Parchment[] = L"Assets/UI/exploration_guide/v001/guide_parchment.png";

struct PageTitle { const wchar_t *title, *subtitle; };
constexpr std::array<PageTitle,3> Pages{{
    {L"라프도니아 탐험 안내", L"도시에서 준비하고, 미궁에서 살아 돌아오세요."},
    {L"기본 조작", L"도시와 미궁에서 사용하는 키"},
    {L"첫 탐사의 흐름", L"출발부터 귀환까지"},
}};

struct Entry { const wchar_t *heading, *detail; };
constexpr std::array<Entry,3> Introduction{{
    {L"차원광장에서 출발하기", L"도시 지도에서 현재 위치를 확인하고, 개방 기간에 차원 포털로 들어가세요."},
    {L"탐사 준비하기", L"장비와 횃불, 식량을 준비하세요. 탐험가 길드에서는 파티와 결속을 맺을 수 있어요."},
    {L"전리품으로 성장하기", L"마석을 환전하고, 정수를 흡수해 능력을 익히세요. 레벨만큼 정수를 보유할 수 있어요."},
}};
constexpr std::array<Entry,8> Movement{{
    {L"WASD", L"이동"}, {L"왼쪽 Shift", L"달리기"}, {L"마우스", L"방향 조준"},
    {L"좌클릭", L"주무기 공격"}, {L"우클릭", L"보조무기 사용"},
    {L"Q · E", L"카메라 회전"}, {L"V", L"카메라 각도 전환"}, {L"휠", L"화면 확대·축소"},
}};
constexpr std::array<Entry,8> Actions{{
    {L"F", L"대화·시설·포털"}, {L"Tab", L"소지품·장비"}, {L"M", L"도시·미궁 지도"},
    {L"Z", L"마석 줍기"}, {L"T", L"정수 확인·흡수"}, {L"1~3 · Ctrl+4", L"정수 액티브 스킬"},
    {L"B", L"미궁에서 잠들기"}, {L"Esc", L"열린 창 닫기"},
}};
constexpr std::array<Entry,5> Route{{
    {L"1. 차원 포털에서 F", L"개방 중인 차원광장 포털로 1층 수정동굴에 들어가세요."},
    {L"2. 사냥하고 전리품 챙기기", L"종류별 최초 처치로 경험치를 얻어요. 마석은 Z, 정수는 가까이에서 T로 확인한 뒤 T로 흡수해요."},
    {L"3. 포만감과 기력 관리하기", L"Tab에서 식량을 먹고 안전한 곳에서 B로 자세요. 혼자 잘 때 몬스터에게 맞고 살아남으면 깨어나요."},
    {L"4. 폐쇄 시각 확인하기", L"탐사 시작부터 1층은 7일, 2층은 10일이에요. 시계를 사용하면 남은 시간이 표시돼요."},
    {L"5. 도시로 귀환하기", L"폐쇄 시 생존자는 자동 귀환해요. 마석은 환전소에서 스톤으로 바꿀 수 있어요."},
}};

float Scale(int width, int height)
{
    return (std::min)(width / (Width + 40.f), height / (Height + 40.f));
}
}

void ExplorationGuide::Open(bool newGame)
{
    m_open = true;
    m_newGame = newGame;
    m_page = 0;
    PointerOutside();
}

bool ExplorationGuide::Enabled(Button button) const
{
    switch (button)
    {
    case Button::Previous: return m_page > 0;
    case Button::Next: return m_page + 1 < static_cast<int>(Pages.size());
    case Button::Close: return true;
    default: return false;
    }
}

ExplorationGuide::Button ExplorationGuide::Hovered(int width, int height) const
{
    const float u = Scale(width, height);
    if (u <= 0 || m_x < 0 || m_y < 0)
        return Button::None;
    const float x = (m_x - (width - Width*u)*.5f)/u, y = (m_y - (height - Height*u)*.5f)/u;
    if (Enabled(Button::Previous) && Previous.Contains(x,y)) return Button::Previous;
    if (Enabled(Button::Next) && Next.Contains(x,y)) return Button::Next;
    if (Close.Contains(x,y)) return Button::Close;
    return Button::None;
}

void ExplorationGuide::Activate(Button button)
{
    if (!Enabled(button))
        return;
    switch (button)
    {
    case Button::Previous: --m_page; break;
    case Button::Next: ++m_page; break;
    case Button::Close: m_open = false; PointerOutside(); break;
    default: break;
    }
}

void ExplorationGuide::Key(int key)
{
    switch (key)
    {
    case GLFW_KEY_LEFT: Activate(Button::Previous); break;
    case GLFW_KEY_RIGHT: Activate(Button::Next); break;
    case GLFW_KEY_ENTER:
    case GLFW_KEY_KP_ENTER:
    case GLFW_KEY_ESCAPE:
    case GLFW_KEY_P: Activate(Button::Close); break;
    default: break;
    }
}

void ExplorationGuide::Click(bool pressed, int width, int height)
{
    const auto hover = Hovered(width, height);
    if (pressed)
        m_pressed = hover;
    else if (std::exchange(m_pressed, Button::None) == hover)
        Activate(hover);
}

void ExplorationGuide::Draw(PrototypeRenderer &renderer) const
{
    const int width = renderer.Width(), height = renderer.Height();
    const float u = Scale(width, height);
    if (u <= 0)
        return;
    const float ox = (width - Width*u)*.5f, oy = (height - Height*u)*.5f;
    const auto rect = [&](Rect r, Color color) {
        renderer.Rect(ox+r.x*u,oy+r.y*u,r.w*u,r.h*u,color);
    };
    const auto text = [&](float x, float y, const std::wstring &label, Color color, float size, float limit) {
        renderer.Text(ox+x*u,oy+y*u,label,color,size*u,limit*u);
    };
    renderer.Rect(0,0,static_cast<float>(width),static_cast<float>(height),{.025f,.015f,.01f,.78f});
    if (!renderer.UiImage(Parchment,ox,oy,Width*u,Height*u,{1,1,1,1},1.f,true))
        rect({0,0,Width,Height},{.87f,.74f,.52f,1});

    const auto &page = Pages[static_cast<size_t>(m_page)];
    text(68,62,page.title,Ink,40,824);
    text(68,115,page.subtitle,Muted,21,824);
    rect({68,154,824,1.6f},Rule);

    const auto entries = [&](const auto &items, float y, float stride, float headingSize, float detailSize) {
        for (const auto &item : items)
        {
            text(68,y,item.heading,Accent,headingSize,824);
            text(68,y+headingSize+3,item.detail,Ink,detailSize,824);
            y += stride;
        }
    };
    if (m_page == 0)
        entries(Introduction,194,111,27,22);
    else if (m_page == 1)
    {
        const auto column = [&](const auto &items, float x) {
            float y = 185;
            for (const auto &item : items)
            {
                text(x,y,item.heading,Accent,22,145);
                text(x+151,y,item.detail,Ink,22,242);
                y += 48;
            }
        };
        rect({475,178,1.5f,382},Rule);
        column(Movement,68);
        column(Actions,502);
    }
    else
    {
        entries(Route,172,77,22,20);
        text(68,565,L"P 키로 이 안내를 언제든지 다시 열 수 있어요.",Accent,21,824);
    }

    rect({68,590,824,1.6f},Rule);
    text(454,598,std::to_wstring(m_page+1)+L" / "+std::to_wstring(Pages.size()),Muted,18,55);
    const auto hovered = Hovered(width,height);
    const auto button = [&](Button action, Rect r, float textX, const wchar_t *label) {
        if (!Enabled(action)) return;
        using UiAssets::Asset;
        const bool hot = hovered == action;
        const auto asset = !hot ? Asset::ui_button_normal :
            m_pressed == action ? Asset::ui_button_pressed : Asset::ui_button_hover;
        if (!UiAssets::Draw(renderer,asset,ox+r.x*u,oy+r.y*u,r.w*u,r.h*u,u))
            rect(r,hot ? Color{.32f,.18f,.10f,1} : Color{.21f,.13f,.075f,1});
        text(textX,r.y+8,label,ButtonText,21,r.w-24);
    };
    button(Button::Previous,Previous,98,L"◀ 이전");
    button(Button::Next,Next,749,L"다음 ▶");
    button(Button::Close,Close,m_newGame ? 439.f : 429.f,m_newGame ? L"시작한다" : L"게임으로");
    text(375,678,L"← → 쪽 넘기기  ·  Esc 닫기",Muted,15,240);
    renderer.Flush(false);
}
