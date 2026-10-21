#pragma once
#include "InventoryUiLayout.h"

// Shared draw/hit-test coordinates, scaled by InventoryUi::Layout.
namespace TownServiceUi
{
inline InventoryUi::Rect Row(int row)
{
    return {110, 150.f + row * 78, 980, 68};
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
    return {110, 360, 340, 46};
}

inline InventoryUi::Rect Close()
{
    return {930, 18, 160, 36};
}
}
