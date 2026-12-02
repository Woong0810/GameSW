#pragma once
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <limits>

// Physical game controls, independent of keyboard layout, IME, Caps Lock and text input.
namespace ApplicationInput
{
inline constexpr unsigned char DebugRemoveEssenceCommand = 127;

inline unsigned char Command(int key, int modifiers)
{
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z) return static_cast<unsigned char>('a' + key - GLFW_KEY_A);
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) return static_cast<unsigned char>('0' + key - GLFW_KEY_0);
    switch (key)
    {
    case GLFW_KEY_ESCAPE: return 27;
    case GLFW_KEY_TAB: return '\t';
    case GLFW_KEY_BACKSPACE: return '\b';
    case GLFW_KEY_DELETE: return modifiers & GLFW_MOD_SHIFT ? DebugRemoveEssenceCommand : 0;
    case GLFW_KEY_SPACE: return ' ';
    case GLFW_KEY_EQUAL: return modifiers & GLFW_MOD_SHIFT ? '+' : '=';
    case GLFW_KEY_MINUS: return modifiers & GLFW_MOD_SHIFT ? '_' : '-';
    case GLFW_KEY_KP_ADD: return '+';
    case GLFW_KEY_KP_SUBTRACT: return '-';
    case GLFW_KEY_LEFT_BRACKET: return '[';
    case GLFW_KEY_RIGHT_BRACKET: return ']';
    default: return 0;
    }
}
inline int PixelCoordinate(double coordinate, int pixels, int windowUnits)
{
    if (!std::isfinite(coordinate) || pixels <= 0 || windowUnits <= 0) return -1;
    const double value=std::floor(coordinate*pixels/windowUnits);
    return static_cast<int>((std::clamp)(value,static_cast<double>((std::numeric_limits<int>::min)()),
                                              static_cast<double>((std::numeric_limits<int>::max)())));
}
inline int ScrollSteps(double &remainder, double offset)
{
    if (!std::isfinite(offset)) return 0;
    remainder += (std::clamp)(offset,-32.,32.);
    const double whole=std::trunc(remainder);
    remainder -= whole;
    return static_cast<int>((std::clamp)(whole,-8.,8.));
}
}
