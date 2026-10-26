#pragma once

// Authored facility metadata, independent of NPC identity, names and spatial proximity.
enum class ShopKind { None, Food, Supplies, Equipment, Magic };
inline const wchar_t *ShopName(ShopKind kind)
{
    switch (kind)
    {
    case ShopKind::Food: return L"식료품점";
    case ShopKind::Supplies: return L"잡화점";
    case ShopKind::Equipment: return L"장비 상점";
    case ShopKind::Magic: return L"마법 상점";
    default: return L"상점 없음";
    }
}
