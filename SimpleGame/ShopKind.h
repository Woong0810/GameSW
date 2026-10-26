#pragma once

// Authored facility metadata, independent of NPC identity, names and spatial proximity.
enum class ShopKind { None, General, Equipment, Potions };
inline const wchar_t *ShopName(ShopKind kind)
{
    switch (kind)
    {
    case ShopKind::General: return L"잡화점";
    case ShopKind::Equipment: return L"장비 상점";
    case ShopKind::Potions: return L"마법 상점 · 포션";
    default: return L"상점 없음";
    }
}
