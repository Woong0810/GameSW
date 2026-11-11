#pragma once
#include "InventoryUiLayout.h"

// Shared draw/hit-test coordinates, scaled by InventoryUi::Layout.
namespace TownServiceUi
{
inline constexpr int PageSize = 20;
inline InventoryUi::Rect Panel()
{
    return {InventoryUi::Layout::Width + InventoryUi::Layout::Gap, 0, InventoryUi::Layout::ServiceWidth,
            InventoryUi::Layout::Height};
}

inline InventoryUi::Rect Item(int slot)
{
    return {Panel().x + 20 + (slot % 5) * 96, 150.f + (slot / 5) * 76, 80, 64};
}

inline InventoryUi::Rect Buy()
{
    return {Panel().x + 20, 85, 104, 34};
}

inline InventoryUi::Rect Sell()
{
    return {Panel().x + 136, 85, 104, 34};
}

inline InventoryUi::Rect Confirm()
{
    return {Panel().x + 20, 324, 476, 44};
}

inline InventoryUi::Rect HospitalityOption(int row)
{
    return {Panel().x + 20, 84.f + row * 55.f, 476, 44};
}

inline InventoryUi::Rect AllStones()
{
    return {Panel().x + 20, 88, 152, 34};
}
}
