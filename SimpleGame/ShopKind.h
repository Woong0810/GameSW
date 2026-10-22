#pragma once

// Authored facility metadata, independent of NPC identity, names and spatial proximity.
enum class ShopKind { None, General, Weapons, Armor, Potions };
inline const wchar_t *ShopName(ShopKind kind)
{
    switch (kind)
    {
    case ShopKind::General: return L"잡화점";
    case ShopKind::Weapons: return L"무기점";
    case ShopKind::Armor: return L"방어구점";
    case ShopKind::Potions: return L"마법 상점 · 포션";
    default: return L"상점 없음";
    }
}
