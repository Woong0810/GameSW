#include "stdafx.h"
#include "TitleScreen.h"
#include "PrototypeRenderer.h"
#include "ApplicationInput.h"
#include <algorithm>
#include <array>
#include <utility>

namespace
{
using Rect = InventoryUi::Rect;
constexpr float Width = 1280.f, Height = 800.f;
constexpr wchar_t Root[] = L"Assets/UI/title_screen/v001/";
constexpr Rect Panel{300, 267, 680, 272};

float Scale(int width, int height)
{
    return (std::min)(static_cast<float>(width)/Width, static_cast<float>(height)/Height);
}

Rect PanelButton(float x, float y, float w, float h)
{
    return {Panel.x + Panel.w*x, Panel.y + Panel.h*y, Panel.w*w, Panel.h*h};
}
}

void TitleScreen::Show(Mode mode, bool playable, bool canContinue, std::wstring message)
{
    m_mode = mode;
    m_playable = playable;
    m_canContinue = canContinue;
    m_message = std::move(message);
    m_selected = Enabled(0) ? 0 : Enabled(1) ? 1 : -1;
    m_pressed = -1;
}

InventoryUi::Rect TitleScreen::Button(int index) const
{
    if (m_mode == Mode::ConfirmNew)
        return PanelButton(index == 0 ? .148f : .525f, .621f, .328f, .19f);
    if (m_mode == Mode::GameOver)
        return PanelButton(.342f, .675f, .316f, .171f);
    return {index == 0 ? 387.f : 653.f, 706, 240, 44};
}

bool TitleScreen::Enabled(int index) const
{
    if (index < 0 || index > 1) return false;
    if (m_mode == Mode::Title) return m_playable && (index == 1 || m_canContinue);
    return m_mode == Mode::ConfirmNew || index == 0;
}

int TitleScreen::Hovered(int width, int height) const
{
    const float scale = Scale(width, height);
    if (scale <= 0 || m_x < 0 || m_y < 0) return -1;
    const float x = (static_cast<float>(m_x) - (width - Width*scale)*.5f)/scale;
    const float y = (static_cast<float>(m_y) - (height - Height*scale)*.5f)/scale;
    for (int index = 0; index < 2; ++index)
        if (Enabled(index) && Button(index).Contains(x,y)) return index;
    return -1;
}

TitleScreen::Action TitleScreen::Activate(int index)
{
    if (!Enabled(index)) return Action::None;
    if (m_mode == Mode::GameOver) return Action::ReturnToTitle;
    if (m_mode == Mode::ConfirmNew) return index == 0 ? Action::ReturnToTitle : Action::ConfirmNew;
    return index == 0 ? Action::Continue : Action::NewGame;
}

TitleScreen::Action TitleScreen::Key(int key)
{
    if (key == GLFW_KEY_ESCAPE && m_mode != Mode::Title) return Action::ReturnToTitle;
    if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_SPACE)
        return Activate(m_selected);
    if (key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT || key == GLFW_KEY_TAB)
    {
        const int other = m_selected == 1 ? 0 : 1;
        if (Enabled(other)) m_selected = other;
    }
    return Action::None;
}

TitleScreen::Action TitleScreen::Click(bool pressed, int width, int height)
{
    const int hover = Hovered(width, height);
    if (pressed)
    {
        m_pressed = hover;
        if (hover >= 0) m_selected = hover;
        return Action::None;
    }
    const int pressedIndex = std::exchange(m_pressed, -1);
    return pressedIndex == hover ? Activate(hover) : Action::None;
}

void TitleScreen::Draw(PrototypeRenderer &renderer) const
{
    const int width = renderer.Width(), height = renderer.Height();
    const float u = Scale(width, height);
    if (u <= 0) return;
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float ox = (w - Width*u)*.5f, oy = (h - Height*u)*.5f;
    const auto image = [&](const wchar_t *file, Rect rect) {
        return renderer.UiImage(std::wstring(Root) + file, ox + rect.x*u, oy + rect.y*u,
            rect.w*u, rect.h*u, {1,1,1,1}, 1.f, true);
    };
    const auto rectangle = [&](Rect rect, Color color) {
        renderer.Rect(ox + rect.x*u, oy + rect.y*u, rect.w*u, rect.h*u, color);
    };
    const auto text = [&](float x, float y, const wchar_t *label, float size, float maxWidth) {
        renderer.Text(ox + x*u, oy + y*u, std::wstring(label), {.94f,.81f,.66f,1}, size*u, maxWidth*u);
    };
    const auto fallbackButton = [&](Rect rect, const wchar_t *caption, bool enabled) {
        rectangle(rect, enabled ? Color{.19f,.12f,.085f,1} : Color{.11f,.11f,.115f,1});
        text(rect.x + 20, rect.y + 9, caption, 19, rect.w - 40);
    };

    renderer.Begin(0, false, {});
    renderer.EndScene();
    constexpr float BackgroundWidth = 1586.f, BackgroundHeight = 992.f;
    const float cover = (std::max)(w/BackgroundWidth, h/BackgroundHeight);
    if (!renderer.UiImage(std::wstring(Root) + L"title_background.png",
        (w - BackgroundWidth*cover)*.5f, (h - BackgroundHeight*cover)*.5f,
        BackgroundWidth*cover, BackgroundHeight*cover))
        renderer.Rect(0,0,w,h,{.045f,.052f,.054f,1});
    if (!image(L"title_wordmark.png",{340,-8,600,300}))
        text(430,125,L"DUNGEON AND STONE",40,500);

    const int hovered = Hovered(width, height);
    const int focus = hovered >= 0 ? hovered : m_selected;
    if (m_mode == Mode::Title)
    {
        constexpr std::array<std::array<const wchar_t *,4>,2> buttons{{
            {L"controls/title_continue_normal.png", L"controls/title_continue_hover.png",
                L"controls/title_continue_pressed.png", L"controls/title_continue_disabled.png"},
            {L"controls/title_new_game_normal.png", L"controls/title_new_game_hover.png",
                L"controls/title_new_game_pressed.png", L"controls/title_new_game_disabled.png"}
        }};
        for (int index = 0; index < 2; ++index)
        {
            const bool enabled = Enabled(index);
            const int state = !enabled ? 3 : m_pressed == index && hovered == index ? 2 : focus == index ? 1 : 0;
            if (!image(buttons[index][state], Button(index)))
                fallbackButton(Button(index), index == 0 ? L"이어하기" : L"새 게임", enabled);
        }
    }
    else
    {
        renderer.Rect(0,0,w,h,{0,0,0,.68f});
        const bool confirm = m_mode == Mode::ConfirmNew;
        if (!image(confirm ? L"panels/title_save_overwrite.png" : L"panels/title_game_over.png", Panel))
        {
            rectangle(Panel,{.08f,.065f,.058f,1});
            text(504,315,confirm ? L"저장 덮어쓰기" : L"게임 오버",32,395);
            text(467,382,confirm ? L"기존 저장 기록을 덮어쓸까요?" : L"미궁에서 쓰러졌습니다.",21,470);
            fallbackButton(Button(0),confirm ? L"취소" : L"타이틀로",true);
            if (confirm) fallbackButton(Button(1), L"새 게임", true);
        }
        if (Enabled(focus))
        {
            const auto rect = Button(focus);
            rectangle({rect.x+6, rect.y+rect.h-4, rect.w-12, 2}, {.93f,.63f,.36f,.85f});
        }
    }
    if (!m_message.empty())
    {
        rectangle({235,756,810,35},{.045f,.034f,.025f,.9f});
        text(250,762,m_message.c_str(),17,780);
    }
    renderer.Flush(false);
}
