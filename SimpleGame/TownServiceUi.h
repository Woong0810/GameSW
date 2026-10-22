#pragma once
#include "InventoryUiLayout.h"

// Shared draw/hit-test coordinates, scaled by InventoryUi::Layout.
namespace TownServiceUi
{
inline constexpr int PageSize = 4;
inline InventoryUi::Rect Row(int row)
{
    return {110, 150.f + row * 58, 980, 48};
}

inline InventoryUi::Rect Buy()
{
    return {110, 90, 180, 38};
}

inline InventoryUi::Rect Sell()
{
    return {300, 90, 180, 38};
}

inline InventoryUi::Rect Confirm()
{
    return {110, 410, 340, 44};
}

inline InventoryUi::Rect Close()
{
    return {930, 18, 160, 36};
}
inline InventoryUi::Rect Previous() { return {700, 410, 80, 34}; }
inline InventoryUi::Rect Next() { return {790, 410, 80, 34}; }
}
