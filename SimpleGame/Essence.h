#pragma once

#include "CrystalCaveLayout.h"
#include "LabyrinthModels.generated.h"
#include "PlayerStats.h"
#include <array>
#include <cstdint>

namespace Essence
{
enum class Kind
{
    Goblin, Gnome, Ghoul, BladeWolf,
    GoblinArcher, GoblinSwordsman, GiantBladeWolf, WallMole,
    SaberTiger, Werewolf, Vulkar, Skeleton,
    Banshee, ChimeraWolf, Deathfiend, CorruptedGnome,
    Kobold, KoboldShieldbearer, StoneGolem, Megalith,
    Sandman, Count
};
enum class Family { Field, Armed, Ranged, Large, Mutation };
using Stat = PlayerStatus::Stat;

inline constexpr unsigned RankNineDropPercent = 1, RankEightDropPercent = 2, SpecialDropPercent = 3;
inline constexpr float SandGustRange = 6.f, SandGustPush = 2.f;
inline constexpr int RemovalPrice = 3000;
inline constexpr float GroundLifetimeSeconds = 60.f;
inline constexpr float SoulRecoverySeconds = 15.f;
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
    std::array<Modifier, 9> modifiers;
    int grade = 9;
    Family family = Family::Field;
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

inline constexpr Definition GoblinArcher{
    Kind::GoblinArcher, L"고블린 궁수", L"도둑걸음", L"독화살",
    L"12초간 몬스터의 공격 사거리 밖에서 감지되지 않음 · 공격하면 해제 · 재사용 30초",
    L"활 적중 시 3초 마비독",
    {{{Stat::Agility, 2}, {Stat::Flexibility, 4}, {Stat::Vision, 6}, {Stat::Smell, 2}, {Stat::Perception, 2}, {Stat::DetectionInterference, 6}, {Stat::Accuracy, 8}, {Stat::PoisonResistance, 4}, {Stat::Obsession, 7}}}, 9, Family::Ranged};
inline constexpr Definition GoblinSwordsman{
    Kind::GoblinSwordsman, L"고블린 검사", L"받아치기", L"칼끝 견제",
    L"0.6초 안의 첫 정면 근접 공격을 흘리고 검으로 반격",
    L"칼끝으로 적중 시 피해 10% 증가",
    {{{Stat::Strength, 4}, {Stat::Agility, 4}, {Stat::Dexterity, 5}, {Stat::Accuracy, 7}, {Stat::Perception, 5}, {Stat::Endurance, 5}}}, 9, Family::Armed};
inline constexpr Definition GiantBladeWolf{
    Kind::GiantBladeWolf, L"거대칼날늑대", L"냄새 기억", L"피 냄새",
    L"조준한 대상의 이동 냄새를 12초간 추적",
    L"출혈 중인 몬스터·탐험가 냄새 감지 거리 50% 증가",
    {{{Stat::Strength, 5}, {Stat::Agility, 4}, {Stat::Smell, 10}, {Stat::Hearing, 5}, {Stat::Endurance, 7}}}, 9, Family::Large};
inline constexpr Definition WallMole{
    Kind::WallMole, L"벽두더지", L"길 짚기", L"진동 감지",
    L"가까운 갈림길을 살펴 안쪽 통로와 막힌 방향을 표시",
    L"6m 내 움직이는 지상 생물의 방향 감지",
    {{{Stat::Hearing, 6}, {Stat::Perception, 3}, {Stat::BoneStrength, 3}}}, 9, Family::Field};
inline constexpr Definition SaberTiger{
    Kind::SaberTiger, L"샤벨타이거", L"깊은 상처", L"매복",
    L"5초 이내 다음 근접 적중에 출혈 부여",
    L"발각 전 첫 근접 적중 피해 20% 증가",
    {{{Stat::Agility, 10}, {Stat::Strength, 6}, {Stat::Flexibility, 6}}}, 8, Family::Field};
inline constexpr Definition Werewolf{
    Kind::Werewolf, L"웨어울프", L"난전 본능", L"사냥의 숨",
    L"6초간 근접 공격 후딜 20% 감소 · 공격당 기력 25% 증가",
    L"몬스터 직접 처치 시 최대 기력 3% 회복",
    {{{Stat::Strength, 8}, {Stat::Endurance, 8}, {Stat::NaturalRecovery, 5}}}, 8, Family::Field};
inline constexpr Definition Vulkar{
    Kind::Vulkar, L"불카르", L"들이받기", L"돌진의 관성",
    L"4m까지 직진 · 처음 맞힌 적을 밀고 멈춤",
    L"2초간 직선 달리기 후 첫 근접 적중의 밀쳐내기 거리 30% 증가",
    {{{Stat::Strength, 6}, {Stat::Endurance, 5}, {Stat::BoneStrength, 4}}}, 9, Family::Field};
inline constexpr Definition Skeleton{
    Kind::Skeleton, L"스켈레톤", L"뼈 갑옷", L"메마른 뼈",
    L"6초 안의 첫 물리 피해 30% 감소",
    L"마비독의 공격속도 감소폭을 35%로 완화",
    {{{Stat::BoneStrength, 5}, {Stat::PoisonResistance, 4}, {Stat::NaturalRecovery, -2}}}, 9, Family::Field};
inline constexpr Definition Banshee{
    Kind::Banshee, L"벤시", L"벤시의 울음", L"메아리",
    L"4m 내 적의 이능 시전을 끊고 2초간 봉인",
    L"이능을 사용한 적의 위치가 2초간 드러남",
    {{{Stat::MentalStrength, 5}, {Stat::Hearing, 4}, {Stat::MagicResistance, 2}}}, 9, Family::Field};
inline constexpr Definition ChimeraWolf{
    Kind::ChimeraWolf, L"키메라 울프", L"포식자의 압박", L"몰아붙이기",
    L"근거리 적 하나를 1.5초간 행동 불가",
    L"같은 적에게 세 번째 연속 타격 피해 15% 증가",
    {{{Stat::Strength, 14}, {Stat::Agility, 4}, {Stat::PainTolerance, 4}}}, 8, Family::Field};
inline constexpr Definition Deathfiend{
    Kind::Deathfiend, L"데스핀드", L"망자의 부름", L"육체보존",
    L"구울 2마리를 20초간 소환 · 재사용 60초",
    L"출혈 최대 3초 · 피격 없이 6초 후 초당 최대 HP의 0.5% 재생",
    {{{Stat::NaturalRecovery, 12}, {Stat::PhysicalResistance, 6}, {Stat::BoneStrength, 6}}}, 8, Family::Field};
inline constexpr Definition CorruptedGnome{
    Kind::CorruptedGnome, L"타락한 노움", L"돌가루 허상", L"암벽 위장",
    L"4초간 몬스터를 유인하는 허상 · 피격 한 번에 소멸",
    L"바위 옆 2초간 정지 시 시각 탐지 거리 25% 감소",
    {{{Stat::Perception, 6}, {Stat::Flexibility, 5}, {Stat::Vision, 5}, {Stat::SixthSense, 5}, {Stat::PhysicalResistance, 5}, {Stat::PoisonResistance, 5}}}, 9, Family::Mutation};
inline constexpr Definition Kobold{
    Kind::Kobold, L"코볼트", L"교대 신호", L"무리 감각",
    L"파티원을 공격 중인 몬스터 한 마리의 주의를 3초간 돌림",
    L"8m 내 체력이 낮은 파티원의 이름과 방향 표시",
    {{{Stat::Smell, 4}, {Stat::Hearing, 4}, {Stat::Agility, 3}}}, 9, Family::Field};
inline constexpr Definition KoboldShieldbearer{
    Kind::KoboldShieldbearer, L"코볼트 방패병", L"엄호", L"방패 숙련",
    L"4초간 바로 뒤 동료를 향한 첫 정면 공격 대신 방어",
    L"방어 시 방패 내구도 소모 20% 감소",
    {{{Stat::PhysicalResistance, 8}, {Stat::BoneStrength, 7}, {Stat::Endurance, 5}, {Stat::Strength, 4}, {Stat::Patience, 5}, {Stat::Agility, -2}}}, 9, Family::Armed};
inline constexpr Definition StoneGolem{
    Kind::StoneGolem, L"스톤골렘", L"진압", L"",
    L"6m 내 적 하나를 최대 4초간 행동 불가 · 피격 해제 · 항마력 저항 · 재사용 30초",
    L"",
    {{{Stat::PhysicalResistance, 12}, {Stat::BoneStrength, 10}, {Stat::Patience, 4}}}, 8, Family::Field};
inline constexpr Definition Megalith{
    Kind::Megalith, L"거석병", L"지면 강타", L"고정된 중심",
    L"제자리에서 2.5m 범위에 피해와 1초 경직",
    L"1.5초간 멈추면 다음 경직 1회에 저항",
    {{{Stat::BoneStrength, 12}, {Stat::Strength, 8}, {Stat::PhysicalResistance, 5}}}, 8, Family::Field};
inline constexpr Definition Sandman{
    Kind::Sandman, L"샌드맨", L"모래바람", L"모래의 몸",
    L"전방 6m 이내 적의 공격을 끊고 2m까지 밀침 · 재사용 20초",
    L"이동 둔화 지속시간 20% 감소",
    {{{Stat::Flexibility, 8}, {Stat::Agility, 7}, {Stat::Perception, 4}}}, 8, Family::Field};

inline constexpr const Definition &For(Kind kind)
{
    switch (kind)
    {
    case Kind::Gnome: return Gnome;
    case Kind::Ghoul: return Ghoul;
    case Kind::BladeWolf: return BladeWolf;
    case Kind::GoblinArcher: return GoblinArcher;
    case Kind::GoblinSwordsman: return GoblinSwordsman;
    case Kind::GiantBladeWolf: return GiantBladeWolf;
    case Kind::WallMole: return WallMole;
    case Kind::SaberTiger: return SaberTiger;
    case Kind::Werewolf: return Werewolf;
    case Kind::Vulkar: return Vulkar;
    case Kind::Skeleton: return Skeleton;
    case Kind::Banshee: return Banshee;
    case Kind::ChimeraWolf: return ChimeraWolf;
    case Kind::Deathfiend: return Deathfiend;
    case Kind::CorruptedGnome: return CorruptedGnome;
    case Kind::Kobold: return Kobold;
    case Kind::KoboldShieldbearer: return KoboldShieldbearer;
    case Kind::StoneGolem: return StoneGolem;
    case Kind::Megalith: return Megalith;
    case Kind::Sandman: return Sandman;
    default: return Goblin;
    }
}
inline constexpr int SoulCost(Kind kind)
{
    if (kind == Kind::Deathfiend || kind == Kind::Megalith)
        return 4;
    return For(kind).grade == 8 ? 3 : 2;
}

inline constexpr unsigned DropPercent(Kind kind)
{
    const auto &definition = For(kind);
    if (definition.family != Family::Field)
        return SpecialDropPercent;
    return definition.grade == 8 ? RankEightDropPercent : RankNineDropPercent;
}

inline constexpr Kind MonsterKind(CrystalCaveLayout::Monster base, LabyrinthModels::Monster visual)
{
    switch (visual)
    {
    case LabyrinthModels::Monster::goblin_archer: return Kind::GoblinArcher;
    case LabyrinthModels::Monster::goblin_swordsman: return Kind::GoblinSwordsman;
    case LabyrinthModels::Monster::giant_blade_wolf: return Kind::GiantBladeWolf;
    case LabyrinthModels::Monster::wall_mole: return Kind::WallMole;
    case LabyrinthModels::Monster::saber_tiger: return Kind::SaberTiger;
    case LabyrinthModels::Monster::werewolf: return Kind::Werewolf;
    case LabyrinthModels::Monster::vulkar: return Kind::Vulkar;
    case LabyrinthModels::Monster::skeleton: return Kind::Skeleton;
    case LabyrinthModels::Monster::banshee: return Kind::Banshee;
    case LabyrinthModels::Monster::chimera_wolf: return Kind::ChimeraWolf;
    case LabyrinthModels::Monster::deathfiend: return Kind::Deathfiend;
    case LabyrinthModels::Monster::corrupted_gnome: return Kind::CorruptedGnome;
    case LabyrinthModels::Monster::kobold: return Kind::Kobold;
    case LabyrinthModels::Monster::kobold_shieldbearer: return Kind::KoboldShieldbearer;
    case LabyrinthModels::Monster::stone_golem: return Kind::StoneGolem;
    case LabyrinthModels::Monster::megalith: return Kind::Megalith;
    case LabyrinthModels::Monster::sandman: return Kind::Sandman;
    default: break;
    }
    switch (base)
    {
    case CrystalCaveLayout::Monster::Gnome: return Kind::Gnome;
    case CrystalCaveLayout::Monster::Ghoul: return Kind::Ghoul;
    case CrystalCaveLayout::Monster::BladeWolf: return Kind::BladeWolf;
    default: return Kind::Goblin;
    }
}

inline constexpr const wchar_t *FamilyName(Family family)
{
    switch (family)
    {
    case Family::Armed: return L" · 특수 무장형";
    case Family::Ranged: return L" · 특수 원거리형";
    case Family::Large: return L" · 특수 대형종";
    case Family::Mutation: return L" · 특수 변이형";
    default: return L"";
    }
}
}
