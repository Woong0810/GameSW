#pragma once

class PrototypeRenderer;

class ExplorationGuide
{
public:
    void Open(bool newGame = false);
    bool IsOpen() const { return m_open; }
    void Key(int key);
    void Click(bool pressed, int width, int height);
    void Pointer(int x, int y) { m_x = x; m_y = y; }
    void PointerOutside() { m_x = m_y = -1; m_pressed = Button::None; }
    void Draw(PrototypeRenderer &renderer) const;

private:
    enum class Button { None, Previous, Next, Close };
    int m_page = 0;
    bool m_open = false, m_newGame = false;
    int m_x = -1, m_y = -1;
    Button m_pressed = Button::None;
    bool Enabled(Button button) const;
    Button Hovered(int width, int height) const;
    void Activate(Button button);
};
