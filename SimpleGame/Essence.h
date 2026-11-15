#pragma once

#include "CrystalCaveLayout.h"
#include "PlayerStats.h"
#include <array>
#include <cstdint>

namespace Essence
{
using Kind = CrystalCaveLayout::Monster;
using Stat = PlayerStatus::Stat;

inline constexpr unsigned TestDropPercent = 100;
inline constexpr int RemovalPrice = 3000;
inline constexpr float GroundLifetimeSeconds = 60.f;
inline constexpr float PickupRange = 2.5f;
inline constexpr float PoisonDuration = 3.f, PoisonScale = .5f;
inline constexpr float TrapCooldown = 20.f, TrapRadius = .65f;
inline constexpr float StillSightScale = .8f, CamouflageRadius = 3.f, CamouflageDuration = 15.f;
inline constexpr float StealthOpacity = .76f, CamouflageOpacity = .48f;
inline constexpr float StealthFeedbackInterval = 4.f;
inline constexpr int BleedChance = 30;
inline constexpr int BleedTicks = 4;
inline constexpr float ClawRange = 2.f, ClawCooldown = 15.f, ClawAttackScale = .5f;
inline constexpr float ScentMapFraction = .25f;
inline constexpr float TrackDetailRange = 32.f, TrackLifetime = 6.f, TrackInterval = .25f;
inline constexpr float DashDistance = 2.5f, DashSpeed = 14.f, DashCooldown = 15.f;

inline constexpr unsigned RollPercent(std::uint64_t seed)
{
    seed = (seed ^ (seed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    seed = (seed ^ (seed >> 27)) * 0x94d049bb133111ebULL;
    return static_cast<unsigned>((seed ^ (seed >> 31)) % 100);
}

struct Modifier
{
    Stat stat{};
    int amount = 0;
};

struct Definition
{
    Kind kind;
    const wchar_t *name, *active, *passive, *activeDescription, *passiveDescription;
    std::array<Modifier, 5> modifiers;
};

inline constexpr Definition Goblin{
    Kind::Goblin, L"고블린", L"덫 설치", L"마비독",
    L"전방에 덫 하나 설치 · 처음 밟은 몬스터에 마비독 · 재사용 20초",
    L"주무기 적중 시 3초 마비독 · 이동·공격 속도 50% 감소",
    {{{Stat::Patience, 2}, {Stat::Smell, 2}, {Stat::PoisonResistance, 4}, {Stat::Dexterity, 2}, {Stat::Vision, 3}}}};
inline constexpr Definition Gnome{
    Kind::Gnome, L"노움", L"일체화", L"위장",
    L"최대 15초간 자신과 3m 내 동료를 시야에서 은폐 · 움직이거나 공격하면 해제 · 사용 시간만큼 재사용 대기",
    L"가만히 있으면 몬스터의 시각 탐지 거리 20% 감소",
    {{{Stat::Perception, 2}, {Stat::Flexibility, 4}}}};
inline constexpr Definition Ghoul{
    Kind::Ghoul, L"구울", L"할퀴기", L"찢긴 상처",
    L"전방 2m의 몬스터 하나에 기본 물리 공격력의 50%로 공격 · 출혈 · 재사용 15초",
    L"주무기 적중 시 30% 확률로 출혈 · 4초간 매초 HP 1 감소",
    {{{Stat::Strength, 4}, {Stat::Agility, 2}, {Stat::Vitality, 8}}}};
inline constexpr Definition BladeWolf{
    Kind::BladeWolf, L"칼날 늑대", L"돌진", L"냄새 추적",
    L"조준 방향으로 최대 2.5m 이동 · 재사용 15초",
    L"맵 한 변의 1/4 반경 안의 몬스터·탐험가 냄새를 플레이 화면에 표시",
    {{{Stat::Smell, 8}, {Stat::Agility, 4}, {Stat::Hearing, 2}}}};

inline constexpr const Definition &For(Kind kind)
{
    switch (kind)
    {
    case Kind::Gnome: return Gnome;
    case Kind::Ghoul: return Ghoul;
    case Kind::BladeWolf: return BladeWolf;
    default: return Goblin;
    }
}
}
