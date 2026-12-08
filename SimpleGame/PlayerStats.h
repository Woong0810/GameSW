#pragma once

#include "CharacterDimensions.h"
#include "CombatStats.h"
#include "ShieldDefense.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>
#include <cstdint>
#include <limits>

namespace CitySave { struct Codec; }

// Prototype rules, not a complete canonical stat table. See PLAYER_STATS_AND_INVENTORY.md.
namespace PlayerStatus
{
enum class Group
{
    Body,
    Mind,
    Ability
};
enum class Source
{
    Base,
    Essence,
    Equipment,
    Permanent,
    Temporary,
    Count
};
enum class Stat
{
    Height,
    BodyWeight,
    Vitality,
    Strength,
    Agility,
    Flexibility,
    PhysicalResistance,
    BoneStrength,
    BoneDensity,
    Endurance,
    NaturalRecovery,
    MuscleMass,
    Jump,
    MentalStrength,
    Perception,
    PainTolerance,
    FightingSpirit,
    Patience,
    Obsession,
    Control,
    Adaptation,
    Dexterity,
    Vision,
    FieldOfView,
    Hearing,
    Smell,
    Soul,
    SoulRecovery,
    SixthSense,
    MagicResistance,
    FireAffinity,
    ColdAffinity,
    PoisonResistance,
    Accuracy,
    Luck,
    DetectionInterference,
    Count
};

struct Definition
{
    Stat id;
    Group group;
    const wchar_t *name;
    float weight;
    float initial;
    const wchar_t *description;
    bool referencedGroup; // Secondary-source evidence, not verified chapter text.
    bool referencedWeight;
    const wchar_t *unit = L"";
};

inline constexpr std::array<Definition, static_cast<size_t>(Stat::Count)> Definitions{
    {{Stat::Height, Group::Body, L"키", 0.f, CharacterDimensions::PlayerHeight * 100.f,
      L"현재 체격 설정입니다. 신체 치수는 육체 점수에 더하지 않습니다.", false, false, L"cm"},
     {Stat::BodyWeight, Group::Body, L"몸무게", 0.f, 140.f,
      L"초기 몸무게는 140kg으로 임시 설정했습니다. 소지품 무게와 별개입니다.", false, false, L"kg"},
     {Stat::Vitality, Group::Body, L"생명력", 0.f, 100.f,
      L"최대 HP입니다. 기력과 별개이며, 임시 규칙상 주 능력치 점수에는 더하지 않습니다.", false, false, L"HP"},
     {Stat::Strength, Group::Body, L"근력", .5f, 20.f, L"공격력에 근력 x1.25를 더하고 소지 한도에도 반영합니다.", true, false},
     {Stat::Agility, Group::Body, L"민첩성", .25f, 8.f, L"공격력에 민첩성 x0.5를 더합니다. 이동속도는 미연동입니다.", false,
      false},
     {Stat::Flexibility, Group::Body, L"유연성", .25f, 8.f, L"회피·치명타 관련 능력. 전투 연동은 추후 작업입니다.",
      true, false},
     {Stat::PhysicalResistance, Group::Body, L"물리 내성", 1.f, 1.f,
      L"물리 피해와 출혈 발생 확률을 줄입니다. 명중한 물리 공격의 최소 피해는 1입니다.", false, false},
     {Stat::BoneStrength, Group::Body, L"골강도", .5f, 4.f, L"뼈의 강도. 방어 계산은 추후 작업입니다.", false, false},
     {Stat::BoneDensity, Group::Body, L"골밀도", .25f, 4.f, L"뼈의 밀도. 3D 체격 변화는 아직 없습니다.", false, false},
     {Stat::Endurance, Group::Body, L"지구력", .25f, 10.f, L"미궁에서 최대 기력과 재생 속도를 높입니다. 기력이 10% 미만이면 이동할 수 없습니다.",
      false, false},
     {Stat::NaturalRecovery, Group::Body, L"자연 재생력", 2.f, 0.f, L"출혈 지속 시간을 줄입니다. 자동 HP 회복은 아직 없습니다.",
      false, false},
     {Stat::MuscleMass, Group::Body, L"근질량", 1.f, 0.f, L"1당 총 근력 +1%. 보정 전 근력에 적용합니다.", false, false},
     {Stat::Jump, Group::Body, L"도약력", .25f, 2.f, L"도약 능력. 점프 동작은 아직 없습니다.", false, false},

     {Stat::MentalStrength, Group::Mind, L"정신력", 1.f, 12.f, L"정신 능력. 정신 피해·상태 저항은 미구현입니다.", false,
      false},
     {Stat::Perception, Group::Mind, L"인지력", .5f, 10.f, L"상황 인지 능력. 플레이어 탐지 시스템과 미연결입니다.",
      false, false},
     {Stat::PainTolerance, Group::Mind, L"고통 내성", .25f, 8.f, L"고통을 견디는 능력. 피격 경직과 미연결입니다.",
      false, false},
     {Stat::FightingSpirit, Group::Mind, L"투쟁심", .5f, 8.f, L"전투 의지. 현재는 상태창에만 표시합니다.", false,
      false},
     {Stat::Patience, Group::Mind, L"인내력", .5f, 6.f, L"정수 보정용 세부 능력. 구체 효과는 임시 보류합니다.", false,
      false},
     {Stat::Obsession, Group::Mind, L"집착", .5f, 4.f, L"과한 집착을 나타냅니다. 행동에는 아직 적용하지 않습니다.", true,
      false},
     {Stat::Control, Group::Mind, L"통제력", .5f, 6.f, L"능력 통제와 관련된 값. 실제 효과는 미구현입니다.", false,
      false},
     {Stat::Adaptation, Group::Mind, L"적응력", .5f, 8.f, L"디버프 지속에 따른 완화 능력. 실제 효과는 미구현입니다.", false,
      false},

     {Stat::Dexterity, Group::Ability, L"손재주", .5f, 2.f, L"손재주 +1은 이능 +0.5. 공격력에도 x0.5로 반영합니다.",
      true, true},
     {Stat::Vision, Group::Body, L"시각", .5f, 4.f, L"시각·원거리 인지 능력. 카메라나 공격 범위는 유지합니다.",
      true, false},
     {Stat::FieldOfView, Group::Body, L"시야", .5f, 0.f, L"기본 시야각에 대한 추가 보정. 시야 제한은 미구현입니다.",
      false, false},
     {Stat::Hearing, Group::Body, L"청각", .5f, 2.f, L"소리를 듣는 능력. 플레이어 소리 탐지는 미구현입니다.", false,
      false},
     {Stat::Smell, Group::Body, L"후각", .5f, 1.f, L"냄새 감지 능력. 몬스터 후각 AI와는 별도입니다.", true, false},
     {Stat::Soul, Group::Ability, L"영혼력", 1.f, 10.f, L"레벨이 오르면 최대량이 증가합니다. 정수 액티브 사용 시 소모됩니다.",
      false, false},
     {Stat::SoulRecovery, Group::Ability, L"영혼 재생력", 2.f, 0.f, L"미궁의 기본 영혼력 회복 속도에 대한 추가 보정은 아직 없습니다.",
      false, false},
     {Stat::SixthSense, Group::Ability, L"육감", 1.f, 0.f, L"직감 관련 능력. 현재는 상태창에만 표시합니다.", false,
      false},
     {Stat::MagicResistance, Group::Ability, L"항마력", 3.f, 0.f,
      L"계수 3은 참고 자료에 등장합니다. 이능 분류는 임시입니다.", false, true},
     {Stat::FireAffinity, Group::Ability, L"화염 감응도", 1.f, 0.f,
      L"화염 속성 능력과의 감응. 속성 전투는 미구현입니다.", false, false},
     {Stat::ColdAffinity, Group::Ability, L"냉기 감응도", 1.f, 0.f,
      L"냉기 속성 능력과의 감응. 속성 전투는 미구현입니다.", false, false},
     {Stat::PoisonResistance, Group::Ability, L"독 내성", .5f, 0.f, L"마비독 발생 확률과 지속 시간을 줄입니다. 독 지속 피해는 없습니다.", false,
      false},
     {Stat::Accuracy, Group::Body, L"정확도", .5f, 1.f, L"공격 정확도. 현재 공격 판정에는 영향이 없습니다.", true,
      false},
     {Stat::Luck, Group::Ability, L"행운", .5f, 0.f, L"행운 관련 능력. 마석·정수 드롭 확률에는 영향이 없습니다.", false,
      false},
     {Stat::DetectionInterference, Group::Body, L"인식방해", .5f, 0.f,
      L"미궁에서 적의 시각 탐지 거리를 줄입니다.", true, false}}};

inline const wchar_t *GroupName(Group group)
{
    return group == Group::Body ? L"육체" : group == Group::Mind ? L"정신" : L"이능";
}

// Project rule: each barbarian starter item has level 24. Equipped items add up.
inline constexpr float BarbarianStartingItemLevel = 24.f;
inline constexpr int EquipmentSlotCount = 12;
inline constexpr int MainHandSlot = 3;
inline constexpr int OffHandSlot = 5;

enum class EquipmentKind { None, Axe, Mace, Hammer, Shield, Sword, Spear, Bow };

struct EquipmentDefinition
{
    const wchar_t *name;
    float itemLevel;
    float attack;
    EquipmentKind kind = EquipmentKind::Axe;
    ShieldDefense::Material material = ShieldDefense::Material::Iron;
    float maxDurability = 100.f;
};

inline constexpr EquipmentDefinition StartingAxe{L"바바리안 강철 도끼", BarbarianStartingItemLevel, 10.f,
                                                EquipmentKind::Axe, ShieldDefense::Material::Steel};
inline constexpr EquipmentDefinition TestMace{L"바바리안 강철 메이스", 24.f, 10.f, EquipmentKind::Mace,
                                             ShieldDefense::Material::Steel};
inline constexpr EquipmentDefinition TestHammer{L"바바리안 강철 망치", 24.f, 10.f, EquipmentKind::Hammer,
                                               ShieldDefense::Material::Steel};
inline constexpr EquipmentDefinition TestSword{L"바바리안 강철 검", 24.f, 10.f, EquipmentKind::Sword,
                                              ShieldDefense::Material::Steel};
inline constexpr EquipmentDefinition TestSpear{L"바바리안 강철 창", 24.f, 10.f, EquipmentKind::Spear,
                                              ShieldDefense::Material::Steel};
inline constexpr std::array<EquipmentDefinition, 2> TestShields{{
    {L"철 방패", 24.f, 0.f, EquipmentKind::Shield, ShieldDefense::Material::Iron, 120.f},
    {L"강철 방패", 32.f, 0.f, EquipmentKind::Shield, ShieldDefense::Material::Steel, 180.f}
}};

inline constexpr EquipmentDefinition TestBow{L"사냥용 활", 24.f, 7.f, EquipmentKind::Bow};
enum class GearId { Axe, Mace, Hammer, IronShield, SteelShield, Sword, Spear, Bow, Count };
inline constexpr std::array<EquipmentDefinition, static_cast<size_t>(GearId::Count)> GearCatalog{{
    StartingAxe, TestMace, TestHammer, TestShields[0], TestShields[1], TestSword, TestSpear, TestBow
}};
inline const EquipmentDefinition *GearDefinition(GearId id)
{
    const size_t index = static_cast<size_t>(id);
    return index < GearCatalog.size() ? &GearCatalog[index] : nullptr;
}
struct EquipmentInstance
{
    std::uint64_t instance = 0;
    GearId id = GearId::Count;
    float durability = 0;
};
inline constexpr size_t GearCapacity = 64; // Per-instance equipment, separate from consumable stacks.

class Stats
{
public:
    Stats()
    {
        ResetPrototype();
    }

    void ResetPrototype()
    {
        m_values = {};
        for (const auto &definition : Definitions)
            m_values[static_cast<size_t>(Source::Base)][static_cast<size_t>(definition.id)] = definition.initial;

        m_equipment = {};
        m_ownedEquipment.clear();
        m_nextEquipment = 1;
        m_equipment[MainHandSlot] = AddEquipment(GearId::Axe);
    }

    float Contribution(Stat stat, Source source) const
    {
        if (static_cast<size_t>(stat) >= Definitions.size() ||
            static_cast<size_t>(source) >= static_cast<size_t>(Source::Count))
            return 0;

        return m_values[static_cast<size_t>(source)][static_cast<size_t>(stat)];
    }

    // Each modifier system writes its own source, preserving the other contributions.
    void SetContribution(Stat stat, Source source, float value)
    {
        if (static_cast<size_t>(stat) < Definitions.size() &&
            static_cast<size_t>(source) < static_cast<size_t>(Source::Count) && std::isfinite(value))
            m_values[static_cast<size_t>(source)][static_cast<size_t>(stat)] = value;
    }

    float Raw(Stat stat) const
    {
        if (static_cast<size_t>(stat) >= Definitions.size())
            return 0;

        float result = 0;
        for (const auto &source : m_values)
            result += source[static_cast<size_t>(stat)];
        // A low natural recovery extends bleeding; other base totals remain nonnegative.
        return stat == Stat::NaturalRecovery ? result : (std::max)(0.f, result);
    }

    float Value(Stat stat) const
    {
        return Raw(stat) * (stat == Stat::Strength ? 1.f + Raw(Stat::MuscleMass) * .01f : 1.f);
    }

    float Total(Group group) const
    {
        float result = 0;
        for (const auto &definition : Definitions)
            if (definition.group == group)
                result += Value(definition.id) * definition.weight;
        return result;
    }

    CombatStats::Values Combat() const
    {
        const auto *weapon = Equipped(MainHandSlot);
        return {Value(Stat::Strength), Value(Stat::Agility), Value(Stat::Dexterity), Value(Stat::Vitality),
                Value(Stat::Endurance), Value(Stat::PhysicalResistance),
                weapon && Durability(MainHandSlot) > 0 ? weapon->attack : 0.f, Value(Stat::MagicResistance)};
    }

    CombatStats::Values AttackCombat(EquipmentKind kind) const
    {
        auto result = Combat();
        if (kind == EquipmentKind::Shield)
        {
            // Shield strikes use body stats only, never main-hand or shield power.
            // A depleted shield loses defense, not its ability to strike.
            result.weaponPower = 0.f;
        }
        return result;
    }

    int PhysicalAttack(EquipmentKind kind = EquipmentKind::None) const
    {
        if (kind == EquipmentKind::None)
            kind = WeaponKind() == EquipmentKind::None && ShieldEquipped() ? EquipmentKind::Shield : WeaponKind();
        return AttackCombat(kind).AttackPower();
    }

    int MaxHp() const
    {
        return Combat().MaxHp();
    }

    int MaxStamina() const
    {
        return Combat().MaxStamina();
    }

    int MaxSoul() const
    {
        return static_cast<int>(std::lround(Value(Stat::Soul)));
    }

    float CarryCapacity() const
    {
        return 20.f + Value(Stat::Strength);
    }

    const EquipmentDefinition *Equipped(int slot) const
    {
        const auto *item = FindEquipment(EquippedInstance(slot));
        return item ? GearDefinition(item->id) : nullptr;
    }

    const std::vector<EquipmentInstance> &OwnedEquipment() const { return m_ownedEquipment; }
    const EquipmentInstance *FindEquipment(std::uint64_t instance) const
    {
        const auto found = std::find_if(m_ownedEquipment.begin(), m_ownedEquipment.end(),
            [instance](const EquipmentInstance &item) { return item.instance == instance; });
        return found == m_ownedEquipment.end() ? nullptr : &*found;
    }
    std::uint64_t EquippedInstance(int slot) const
    {
        return slot >= 0 && slot < EquipmentSlotCount ? m_equipment[slot] : 0;
    }
    bool IsEquipped(std::uint64_t instance) const
    {
        return instance && std::find(m_equipment.begin(), m_equipment.end(), instance) != m_equipment.end();
    }
    std::uint64_t AddEquipment(GearId id)
    {
        const auto *definition = GearDefinition(id);
        return definition ? AddEquipment(id, definition->maxDurability) : 0;
    }
    std::uint64_t AddEquipment(GearId id, float durability)
    {
        const auto *definition = GearDefinition(id);
        if (!definition || !std::isfinite(durability) || durability < 0 || durability > definition->maxDurability ||
            m_ownedEquipment.size() >= GearCapacity ||
            m_nextEquipment == (std::numeric_limits<std::uint64_t>::max)())
            return 0;
        const auto instance = m_nextEquipment++;
        m_ownedEquipment.push_back({instance, id, durability});
        return instance;
    }
    bool RemoveEquipment(std::uint64_t instance)
    {
        const auto found = std::find_if(m_ownedEquipment.begin(), m_ownedEquipment.end(),
            [instance](const EquipmentInstance &item) { return item.instance == instance; });
        if (found == m_ownedEquipment.end())
            return false;
        for (auto &equipped : m_equipment)
            if (equipped == instance)
                equipped = 0;
        m_ownedEquipment.erase(found);
        return true;
    }

    // Compatibility API selects an already-owned instance. Never creates free equipment.
    bool Equip(int slot, const EquipmentDefinition *item)
    {
        if (!item)
            return EquipInstance(slot, 0);
        for (const auto &owned : m_ownedEquipment)
        {
            const auto *definition = GearDefinition(owned.id);
            if (definition && definition->kind == item->kind && definition->material == item->material)
                return EquipInstance(slot, owned.instance);
        }
        return false;
    }

    bool EquipInstance(int slot, std::uint64_t instance)
    {
        if (slot < 0 || slot >= EquipmentSlotCount)
            return false;
        const auto *owned = FindEquipment(instance);
        if (instance && !owned)
            return false;
        const auto *item = owned ? GearDefinition(owned->id) : nullptr;
        if (item)
        {
            if (item->kind == EquipmentKind::Shield && static_cast<size_t>(item->material) >= TestShields.size())
                return false;
            if (item->kind == EquipmentKind::Shield && slot != OffHandSlot)
                return false;
            if (item->kind != EquipmentKind::Shield && slot != MainHandSlot)
                return false;
            const auto *other = Equipped(slot == MainHandSlot ? OffHandSlot : MainHandSlot);
            const auto *main = slot == MainHandSlot ? item : other;
            const bool shield = item->kind == EquipmentKind::Shield || (other && other->kind == EquipmentKind::Shield);
            if (shield && main && main->kind != EquipmentKind::Mace && main->kind != EquipmentKind::Hammer)
                return false; // Reject atomically; never silently drop another item.
        }
        m_equipment[slot] = instance;
        return true;
    }

    EquipmentKind WeaponKind() const
    {
        const auto *item = Equipped(MainHandSlot);
        return item ? item->kind : EquipmentKind::None;
    }

    bool ShieldEquipped() const
    {
        const auto *item = Equipped(OffHandSlot);
        return item && item->kind == EquipmentKind::Shield &&
               (WeaponKind() == EquipmentKind::None || WeaponKind() == EquipmentKind::Mace || WeaponKind() == EquipmentKind::Hammer);
    }

    float Durability(int slot) const
    {
        const auto *item = FindEquipment(EquippedInstance(slot));
        return item ? item->durability : 0.f;
    }

    bool Wear(int slot, float amount)
    {
        const auto *item = Equipped(slot);
        if (!item || !std::isfinite(amount) || amount <= 0)
            return false;
        auto *owned = FindMutableEquipment(EquippedInstance(slot));
        if (!owned)
            return false;
        auto &remaining = owned->durability;
        const float before = remaining;
        remaining = (std::max)(0.f, before - amount);
        return before > 0 && remaining == 0; // Emit depletion once, retain the item.
    }

    bool Repair(int slot)
    {
        const auto *item = Equipped(slot);
        if (!item || !std::isfinite(item->maxDurability) || item->maxDurability <= 0 ||
            Durability(slot) >= item->maxDurability)
            return false;

        auto *owned = FindMutableEquipment(EquippedInstance(slot));
        if (!owned)
            return false;
        owned->durability = item->maxDurability;
        return true;
    }

    float ItemLevel() const
    {
        float result = 0;
        for (int slot = 0; slot < EquipmentSlotCount; ++slot)
            if (const auto *item = Equipped(slot))
                result += item->itemLevel;
        return result;
    }

    float BattleIndex() const
    {
        // Inferred from the recorded early status screens; keep fractional values.
        return Total(Group::Body) + Total(Group::Mind) + Total(Group::Ability) + ItemLevel() * .25f;
    }

private:
    friend struct CitySave::Codec;
    EquipmentInstance *FindMutableEquipment(std::uint64_t instance)
    {
        const auto found = std::find_if(m_ownedEquipment.begin(), m_ownedEquipment.end(),
            [instance](const EquipmentInstance &item) { return item.instance == instance; });
        return found == m_ownedEquipment.end() ? nullptr : &*found;
    }

    std::vector<EquipmentInstance> m_ownedEquipment;
    std::uint64_t m_nextEquipment = 1;
    std::array<std::array<float, static_cast<size_t>(Stat::Count)>, static_cast<size_t>(Source::Count)> m_values{};

    std::array<std::uint64_t, EquipmentSlotCount> m_equipment{};
};
}
