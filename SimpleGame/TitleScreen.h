#pragma once

#include "InventoryUiLayout.h"
#include <string>

class PrototypeRenderer;

class TitleScreen
{
public:
    enum class Mode { Title, ConfirmNew, GameOver };
    enum class Action { None, Continue, NewGame, ConfirmNew, ReturnToTitle };

    void Show(Mode mode, bool playable, bool canContinue, std::wstring message = {});
    Action Key(int key);
    Action Click(bool pressed, int width, int height);
    void Pointer(int x, int y) { m_x = x; m_y = y; }
    void PointerOutside() { m_x = m_y = m_pressed = -1; }
    void Draw(PrototypeRenderer &renderer) const;

private:
    InventoryUi::Rect Button(int index) const;
    int Hovered(int width, int height) const;
    bool Enabled(int index) const;
    Action Activate(int index);

    Mode m_mode = Mode::Title;
    bool m_playable = false, m_canContinue = false;
    std::wstring m_message;
    int m_selected = -1, m_pressed = -1, m_x = -1, m_y = -1;
};
