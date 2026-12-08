#pragma once

#include "TownGoods.h"
#include "PlayerSurvival.h"
#include "PlayerStamina.h"
#include "PlayerAilments.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

using StoneAmount = std::int64_t;
namespace CitySave { struct Codec; }

struct MagicStoneItem
{
    int grade;
    StoneAmount assessedValue;
};

struct ExchangePolicy
{
    bool noviceExemption = true;
    std::optional<int> feeBasisPoints; // Unconfirmed standard rate stays unset.
    int discountBasisPoints = 0;
};

enum class ExchangeStatus
{
    Ready,
    Empty,
    UnconfiguredFee,
    Overflow
};

struct ExchangeQuote
{
    ExchangeStatus status = ExchangeStatus::Empty;
    size_t count = 0;
    StoneAmount gross = 0, fee = 0, net = 0;
};

enum class TradeStatus { Ready, InvalidItem, InsufficientFunds, StackFull, Empty, Overflow };

// Owns wallet/individual stones. Input is in PrototypeEconomy.cpp; UI in PrototypeInventoryHud.cpp.
class PlayerInventory
{
public:
    void ResetPrototype();
    void RefillSatiety() { m_survival = {}; } // Also clears the fractional starvation timer.
    StoneAmount Stones() const;
    const std::vector<MagicStoneItem> &MagicStones() const;
    size_t Count(int grade = 0) const;
    bool AddMagicStone(MagicStoneItem item);
    bool Spend(StoneAmount amount);
    bool Credit(StoneAmount amount);
    unsigned GoodCount(TownGoods::Id id) const;
    unsigned AddGoods(TownGoods::Id id, unsigned quantity);
    TradeStatus BuyGood(TownGoods::Id id);
    TradeStatus SellGood(TownGoods::Id id);
    bool UseGood(TownGoods::Id id, int &hp, int maximumHp);
    bool EatGood(TownGoods::Id id);
    bool CureGood(TownGoods::Id id);
    bool ToggleFieldTool(TownGoods::Id id);
    bool FieldToolActive(TownGoods::Id id) const;
    const PlayerAilments::State &Ailments() const { return m_ailments; }
    bool InflictAilment(PlayerAilments::Kind kind, const PlayerAilments::Resistance &resistance, float roll,
                       float movementDurationScale = 1.f)
    { return m_ailments.Inflict(kind, resistance, roll, movementDurationScale); }
    void AdvanceAilments(double seconds, bool active, int &hp, int maximumHp)
    { m_ailments.Advance(seconds, active, hp, maximumHp); }
    void ClearAilments() { m_ailments = {}; }
    void LimitAilment(PlayerAilments::Kind kind, double seconds) { m_ailments.LimitDuration(kind, seconds); }
    bool ToggleTorch();
    bool TorchLit() const { return m_torchOn && m_torchMinutes > 0; }
    double TorchFuelMinutes() const { return m_torchMinutes; }
    const PlayerSurvival::State &Survival() const { return m_survival; }
    void AdvanceSurvival(double gameMinutes, bool active, int &hp, int maximumHp, bool preserveSatiety = false);
    const PlayerStamina::State &Stamina() const { return m_stamina; }
    bool SpendAttackStamina(int maximum, bool preserveStamina = false, double costScale = 1.)
    { return m_stamina.TryAttack(maximum, preserveStamina, costScale); }
    void RecoverStamina(double points) { m_stamina.Restore(points); }
    void PreserveCurrentStamina(int previousMaximum, int maximum) { m_stamina.PreserveCurrent(previousMaximum, maximum); }
    bool BeginSleep() { return m_stamina.BeginSleep(); }
    bool Wake() { return m_stamina.Wake(); }
    void AdvanceStamina(double gameMinutes, bool active, int maximum, float endurance,
                        bool moving, bool running, bool preserveStamina = false, bool freezeStamina = false)
    { m_stamina.Advance(gameMinutes, active, maximum, endurance, moving, running, preserveStamina, freezeStamina); }
    ExchangeQuote Quote(int grade, const ExchangePolicy &policy) const;
    ExchangeQuote Exchange(int grade, const ExchangePolicy &policy);

private:
    friend struct CitySave::Codec;
    StoneAmount m_stones = 0;
    std::vector<MagicStoneItem> m_magicStones;
    std::array<unsigned, TownGoods::Catalog.size()> m_goods{};
    PlayerSurvival::State m_survival;
    PlayerStamina::State m_stamina;
    PlayerAilments::State m_ailments;
    double m_torchMinutes = 0;
    bool m_torchOn = false;
    bool m_compassShown = false, m_pocketWatchShown = false;
};
