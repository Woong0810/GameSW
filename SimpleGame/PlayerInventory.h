#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

using StoneAmount = std::int64_t;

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

// Owns wallet/individual stones. Input is in PrototypeEconomy.cpp; UI in PrototypeInventoryHud.cpp.
class PlayerInventory
{
public:
    void ResetPrototype();
    StoneAmount Stones() const;
    const std::vector<MagicStoneItem> &MagicStones() const;
    size_t Count(int grade = 0) const;
    bool AddMagicStone(MagicStoneItem item);
    bool Spend(StoneAmount amount);
    ExchangeQuote Quote(int grade, const ExchangePolicy &policy) const;
    ExchangeQuote Exchange(int grade, const ExchangePolicy &policy);

private:
    StoneAmount m_stones = 0;
    std::vector<MagicStoneItem> m_magicStones;
};
