#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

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
};

inline constexpr std::array<Definition, static_cast<size_t>(Stat::Count)> Definitions{
    {{Stat::Strength, Group::Body, L"근력", 1.f, 20.f, L"물리 공격력과 소지 중량에 영향을 줍니다.", true, false},
     {Stat::Agility, Group::Body, L"민첩성", .5f, 12.f, L"이동·반응 능력. 이동속도 연동은 아직 없습니다.", false,
      false},
     {Stat::Flexibility, Group::Body, L"유연성", .5f, 10.f, L"회피·치명타 관련 능력. 전투 연동은 추후 작업입니다.",
      false, false},
     {Stat::PhysicalResistance, Group::Body, L"물리 내성", 1.f, 6.f,
      L"물리 피해 저항. 피해 감소는 아직 적용하지 않습니다.", false, false},
     {Stat::BoneStrength, Group::Body, L"골강도", .5f, 8.f, L"뼈의 강도. 방어 계산은 추후 작업입니다.", false, false},
     {Stat::BoneDensity, Group::Body, L"골밀도", .25f, 8.f, L"뼈의 밀도. 현재는 상태창에만 표시합니다.", false, false},
     {Stat::Endurance, Group::Body, L"지구력", .5f, 10.f, L"임시 규칙으로 최대 HP를 계산합니다. 기력은 미구현입니다.",
      false, false},
     {Stat::NaturalRecovery, Group::Body, L"자연 재생력", 2.f, 2.f, L"자연 회복 능력. 자동 HP 회복은 아직 없습니다.",
      false, false},
     {Stat::MuscleMass, Group::Body, L"근질량", 1.f, 0.f, L"1당 총 근력 +1%. 보정 전 근력에 적용합니다.", false, false},
     {Stat::Jump, Group::Body, L"도약력", .5f, 5.f, L"도약 능력. 점프 동작은 아직 없습니다.", false, false},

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
     {Stat::Obsession, Group::Mind, L"집착", .5f, 4.f, L"정신 하위 능력. 구체적인 효과는 확인되지 않았습니다.", true,
      false},
     {Stat::Control, Group::Mind, L"통제력", .5f, 6.f, L"능력 통제와 관련된 값. 실제 효과는 미구현입니다.", false,
      false},
     {Stat::Adaptation, Group::Mind, L"적응력", .5f, 6.f, L"환경 적응 관련 능력. 실제 효과는 미구현입니다.", false,
      false},

     {Stat::Dexterity, Group::Ability, L"손재주", .5f, 8.f, L"손재주 +1은 이능 +0.5. 장비 조작 효과는 미구현입니다.",
      true, true},
     {Stat::Vision, Group::Ability, L"시각", .5f, 10.f, L"시각·원거리 인지 능력. 카메라나 공격 범위는 유지합니다.",
      false, false},
     {Stat::FieldOfView, Group::Ability, L"시야", .5f, 6.f, L"시야 각도 관련 값. 플레이어 시야 제한은 미구현입니다.",
      false, false},
     {Stat::Hearing, Group::Ability, L"청각", .5f, 8.f, L"소리를 듣는 능력. 플레이어 소리 탐지는 미구현입니다.", false,
      false},
     {Stat::Smell, Group::Ability, L"후각", .5f, 6.f, L"냄새 감지 능력. 몬스터 후각 AI와는 별도입니다.", false, false},
     {Stat::Soul, Group::Ability, L"영혼력", 1.f, 10.f, L"이능 사용 자원. 정수 슬롯과 별개이며 소비는 미구현입니다.",
      false, false},
     {Stat::SoulRecovery, Group::Ability, L"영혼 재생력", 2.f, 1.f, L"영혼력 회복 능력. 자원 회복은 미구현입니다.",
      false, false},
     {Stat::SixthSense, Group::Ability, L"육감", 1.f, 4.f, L"직감 관련 능력. 현재는 상태창에만 표시합니다.", false,
      false},
     {Stat::MagicResistance, Group::Ability, L"항마력", 3.f, 2.f,
      L"계수 3은 참고 자료에 등장합니다. 이능 분류는 임시입니다.", false, true},
     {Stat::FireAffinity, Group::Ability, L"화염 감응도", 1.f, 0.f,
      L"화염 속성 능력과의 감응. 속성 전투는 미구현입니다.", false, false},
     {Stat::ColdAffinity, Group::Ability, L"냉기 감응도", 1.f, 0.f,
      L"냉기 속성 능력과의 감응. 속성 전투는 미구현입니다.", false, false},
     {Stat::PoisonResistance, Group::Ability, L"독 내성", .5f, 3.f, L"독 저항. 중독 피해 계산은 미구현입니다.", false,
      false},
     {Stat::Accuracy, Group::Ability, L"정확도", .5f, 8.f, L"공격 정확도. 현재 공격 판정에는 영향이 없습니다.", false,
      false},
     {Stat::Luck, Group::Ability, L"행운", .5f, 2.f, L"행운 관련 능력. 마석·정수 드롭 확률에는 영향이 없습니다.", false,
      false}}};

inline const wchar_t *GroupName(Group group)
{
    return group == Group::Body ? L"육체" : group == Group::Mind ? L"정신" : L"이능";
}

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
    }

    float Contribution(Stat stat, Source source) const
    {
        if (static_cast<size_t>(stat) >= Definitions.size() ||
            static_cast<size_t>(source) >= static_cast<size_t>(Source::Count))
            return 0;

        return m_values[static_cast<size_t>(source)][static_cast<size_t>(stat)];
    }

    // Future essence/equipment systems write their own source, never the display aggregate.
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
        return (std::max)(0.f, result);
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

    int PhysicalAttack() const
    {
        return static_cast<int>(std::lround(10.f + Value(Stat::Strength) * .5f));
    }

    int MaxHp() const
    {
        return (std::max)(1, static_cast<int>(std::lround(Value(Stat::Endurance) * 10.f)));
    }

    float CarryCapacity() const
    {
        return 20.f + Value(Stat::Strength) * 2.5f;
    }

    int BattleIndex() const
    {
        return static_cast<int>(std::lround(Total(Group::Body) * .5f + Total(Group::Mind) * .3f +
                                            Total(Group::Ability) * .2f + 2.f)); // Prototype axe item level 1.
    }

private:
    std::array<std::array<float, static_cast<size_t>(Stat::Count)>, static_cast<size_t>(Source::Count)> m_values{};
};
}
