#include "stdafx.h"
#include "PlayerInventory.h"
#include <algorithm>
#include <limits>

void PlayerInventory::ResetPrototype()
{
    m_stones = 10000;
    m_magicStones.clear();

    // Test appraisals, not canonical grade-wide fixed exchange rates.
    for (int i = 0; i < 10; ++i)
        m_magicStones.push_back({9, 18 + i % 5});

    m_magicStones.push_back({8, 95});
    m_magicStones.push_back({8, 105});
}

StoneAmount PlayerInventory::Stones() const
{
    return m_stones;
}

const std::vector<MagicStoneItem> &PlayerInventory::MagicStones() const
{
    return m_magicStones;
}

size_t PlayerInventory::Count(int grade) const
{
    return static_cast<size_t>(
        std::count_if(m_magicStones.begin(), m_magicStones.end(),
                      [grade](const MagicStoneItem &item) { return !grade || item.grade == grade; }));
}

bool PlayerInventory::AddMagicStone(MagicStoneItem item)
{
    if (item.grade < 1 || item.grade > 9 || item.assessedValue <= 0)
        return false;

    m_magicStones.push_back(item);
    return true;
}

bool PlayerInventory::Spend(StoneAmount amount)
{
    if (amount < 0 || amount > m_stones)
        return false;

    m_stones -= amount;
    return true;
}

ExchangeQuote PlayerInventory::Quote(int grade, const ExchangePolicy &policy) const
{
    ExchangeQuote quote;
    for (const auto &item : m_magicStones)
    {
        if (grade && item.grade != grade)
            continue;

        if (item.assessedValue < 0 || quote.gross > (std::numeric_limits<StoneAmount>::max)() - item.assessedValue)
        {
            quote.status = ExchangeStatus::Overflow;
            return quote;
        }

        ++quote.count;
        quote.gross += item.assessedValue;
    }

    if (!quote.count)
        return quote;

    if (!policy.noviceExemption)
    {
        if (!policy.feeBasisPoints || *policy.feeBasisPoints < 0 || *policy.feeBasisPoints > 10000 ||
            policy.discountBasisPoints < 0 || policy.discountBasisPoints > 10000)
        {
            quote.status = ExchangeStatus::UnconfiguredFee;
            return quote;
        }

        const int rate = (std::max)(0, *policy.feeBasisPoints - policy.discountBasisPoints);
        // Integer-stone prototype settlement, rounded down without multiplying the full balance.
        quote.fee = (quote.gross / 10000) * rate + (quote.gross % 10000) * rate / 10000;
    }

    quote.net = quote.gross - quote.fee;
    quote.status = m_stones > (std::numeric_limits<StoneAmount>::max)() - quote.net ? ExchangeStatus::Overflow
                                                                                    : ExchangeStatus::Ready;
    return quote;
}

ExchangeQuote PlayerInventory::Exchange(int grade, const ExchangePolicy &policy)
{
    const auto quote = Quote(grade, policy); // Always re-evaluate current contents at confirmation.
    if (quote.status != ExchangeStatus::Ready)
        return quote;

    m_magicStones.erase(std::remove_if(m_magicStones.begin(), m_magicStones.end(),
                                       [grade](const MagicStoneItem &item) { return !grade || item.grade == grade; }),
                        m_magicStones.end());
    m_stones += quote.net;
    return quote;
}
