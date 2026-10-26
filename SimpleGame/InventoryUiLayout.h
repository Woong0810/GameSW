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
    static constexpr float Width = 628, Height = 550, ServiceWidth = 516, Gap = 16;
    static constexpr int VisibleRows = 10;
    static constexpr int PageSize = 20;
    float scale, left, top;

    Layout(int width, int height, bool paired = false)
        : scale((std::max)(.01f, (std::min)(width / 1280.f, height / 800.f))),
          left((width - (paired ? Width + Gap + ServiceWidth : Width) * scale) * .5f),
          top((height - (Height + 140) * scale) * .5f)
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
        return {574, 10, 44, 28};
    }

    static Rect GroupButton(int group)
    {
        return {580, 80.f + group * 41, 32, 30};
    }

    static Rect Item(int slot)
    {
        return {374.f + (slot % 5) * 48, 312.f + (slot / 5) * 48, 44, 44};
    }

    static Rect EquipmentSlot(int slot)
    {
        return {slot < 6 ? 18.f : 270.f, 155.f + (slot % 6) * 48, 52, 44};
    }

    static Rect Bag()
    {
        return {354, 269, 274, 281};
    }

    static Rect Details()
    {
        return {8, 150, 324, 398};
    }

    static Rect DetailRow(int row)
    {
        return {18, 184.f + row * 26, 304, 24};
    }
};
}
