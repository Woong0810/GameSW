#pragma once

#include <algorithm>

// One coordinate system for painting and hit testing. No fixed physical pixels.
namespace InventoryUi
{
struct Rect
{
    float x, y, w, h;

    bool Contains(float px, float py) const
    {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

struct Layout
{
    static constexpr float Width = 1200, Height = 550;
    static constexpr int VisibleRows = 10;
    float scale, left, top;

    Layout(int width, int height)
        : scale((std::max)(.01f, (std::min)(width / 1280.f, height / 800.f))), left((width - Width * scale) * .5f),
          top((height - 800 * scale) * .5f + 100 * scale)
    {
    }

    float X(float x) const
    {
        return left + x * scale;
    }

    float Y(float y) const
    {
        return top + y * scale;
    }

    float LocalX(int x) const
    {
        return (x - left) / scale;
    }

    float LocalY(int y) const
    {
        return (y - top) / scale;
    }

    static Rect Close()
    {
        return {1140, 10, 44, 28};
    }

    static Rect GroupButton(int group)
    {
        return {580, 80.f + group * 41, 32, 30};
    }

    static Rect Item(int slot)
    {
        return {374.f + (slot % 5) * 48, 312.f + (slot / 5) * 48, 44, 44};
    }

    static Rect DetailRow(int row)
    {
        return {648, 86.f + row * 26, 510, 26};
    }

    static Rect ScrollUp()
    {
        return {1162, 86, 22, 26};
    }

    static Rect ScrollDown()
    {
        return {1162, 320, 22, 26};
    }

    static Rect ExchangeGrade(int button)
    {
        return {648.f + button * 170, 88, 164, 34};
    }

    static Rect ExchangeConfirm()
    {
        return {648, 324, 250, 44};
    }

    static Rect EquipmentButton(int button)
    {
        return {18.f + button * 152, 519, 144, 26};
    }

    static Rect GoodUse(int item)
    {
        return {648, 160.f + item * 64, 510, 56};
    }
    static Rect Category(bool gear) { return {648.f + (gear ? 180.f : 0.f), 100, 168, 32}; }
    static Rect GearRow(int row) { return {648, 150.f + row * 58, 510, 48}; }
    static Rect GearEquip() { return {648, 410, 238, 40}; }
    static Rect GearRemove() { return {898, 410, 260, 40}; }
    static Rect GearPrevious() { return {648, 464, 80, 28}; }
    static Rect GearNext() { return {740, 464, 80, 28}; }
};
}
