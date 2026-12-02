#include "stdafx.h"
#include "PlayerInventory.h"
#include <algorithm>
#include <limits>

void PlayerInventory::ResetPrototype()
{
    m_stones = 100000;
    m_magicStones.clear();
    m_goods = {}; // No free consumable grants on scene reload; scene snapshots preserve this inventory.
    m_survival = {}; // Cave entry explicitly refills this state after restoring the inventory snapshot.
    m_stamina = {}; // Preserve expedition fatigue with the existing inventory snapshots.
    m_torchMinutes = 0;
    m_torchOn = false;
    m_compassShown = m_pocketWatchShown = false;
    m_ailments = {};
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

unsigned PlayerInventory::GoodCount(TownGoods::Id id) const
{
    const auto *item = TownGoods::Find(id);
    return item ? m_goods[static_cast<size_t>(id)] : 0;
}

unsigned PlayerInventory::AddGoods(TownGoods::Id id, unsigned quantity)
{
    if (!TownGoods::Find(id))
        return 0;
    auto &count = m_goods[static_cast<size_t>(id)];
    if (id == TownGoods::Id::Backpack)
        quantity = (std::min)(quantity, count ? 0u : 1u);
    const unsigned added = (std::min)(quantity, TownGoods::StackLimit - count);
    count += added;
    return added;
}

bool PlayerInventory::Credit(StoneAmount amount)
{
    if (amount <= 0 || m_stones > (std::numeric_limits<StoneAmount>::max)() - amount)
        return false;
    m_stones += amount;
    return true;
}

TradeStatus PlayerInventory::BuyGood(TownGoods::Id id)
{
    const auto *item = TownGoods::Find(id);
    if (!item)
        return TradeStatus::InvalidItem;

    auto &count = m_goods[static_cast<size_t>(id)];
    if (count >= TownGoods::StackLimit || (id == TownGoods::Id::Backpack && count))
        return TradeStatus::StackFull;
    if (m_stones < item->buyPrice)
        return TradeStatus::InsufficientFunds;

    m_stones -= item->buyPrice;
    ++count;
    return TradeStatus::Ready;
}

TradeStatus PlayerInventory::SellGood(TownGoods::Id id)
{
    const auto *item = TownGoods::Find(id);
    if (!item)
        return TradeStatus::InvalidItem;

    auto &count = m_goods[static_cast<size_t>(id)];
    if (!count)
        return TradeStatus::Empty;
    if (m_stones > (std::numeric_limits<StoneAmount>::max)() - item->sellPrice)
        return TradeStatus::Overflow;

    --count;
    if (!count)
    {
        if (id == TownGoods::Id::Compass) m_compassShown = false;
        if (id == TownGoods::Id::PocketWatch) m_pocketWatchShown = false;
    }
    m_stones += item->sellPrice;
    return TradeStatus::Ready;
}

bool PlayerInventory::ToggleFieldTool(TownGoods::Id id)
{
    if (!GoodCount(id)) return false;
    switch (id)
    {
    case TownGoods::Id::Compass: m_compassShown = !m_compassShown; return true;
    case TownGoods::Id::PocketWatch: m_pocketWatchShown = !m_pocketWatchShown; return true;
    default: return false;
    }
}

bool PlayerInventory::FieldToolActive(TownGoods::Id id) const
{
    switch (id)
    {
    case TownGoods::Id::Compass: return m_compassShown;
    case TownGoods::Id::PocketWatch: return m_pocketWatchShown;
    default: return false;
    }
}

bool PlayerInventory::UseGood(TownGoods::Id id, int &hp, int maximumHp)
{
    const auto *item = TownGoods::Find(id);
    if (!item || item->healing <= 0 || hp <= 0 || maximumHp <= 0 || hp >= maximumHp || !GoodCount(id))
        return false; // Never resurrect or waste a bottle at full HP.

    hp += (std::min)(maximumHp - hp, item->healing);
    --m_goods[static_cast<size_t>(id)];
    return true;
}

bool PlayerInventory::EatGood(TownGoods::Id id)
{
    const auto *item = TownGoods::Find(id);
    if (!item || !GoodCount(id) || !m_survival.Eat(item->satiety))
        return false;
    --m_goods[static_cast<size_t>(id)];
    return true;
}

bool PlayerInventory::CureGood(TownGoods::Id id)
{
    const auto *item = TownGoods::Find(id);
    if (!item || !GoodCount(id) ||
        (item->use != TownGoods::Use::CureBleed && item->use != TownGoods::Use::CurePoison))
        return false;
    const auto kind = item->use == TownGoods::Use::CureBleed ?
        PlayerAilments::Kind::Bleeding : PlayerAilments::Kind::ParalyticPoison;
    if (!m_ailments.Cure(kind)) return false;
    --m_goods[static_cast<size_t>(id)];
    return true;
}

void PlayerInventory::AdvanceSurvival(double gameMinutes, bool active, int &hp, int maximumHp, bool preserveSatiety)
{
    if (active && hp > 0 && TorchLit() && std::isfinite(gameMinutes) && gameMinutes > 0)
    {
        m_torchMinutes = (std::max)(0.0, m_torchMinutes - gameMinutes);
        if (m_torchMinutes == 0)
            m_torchOn = false;
    }
    if (!preserveSatiety)
        m_survival.Advance(gameMinutes, active, hp, maximumHp);
}

bool PlayerInventory::ToggleTorch()
{
    if (TorchLit())
    {
        m_torchOn = false;
        return true;
    }
    if (m_torchMinutes <= 0)
    {
        auto &count = m_goods[static_cast<size_t>(TownGoods::Id::MagicTorch)];
        if (!count)
            return false;
        --count;
        m_torchMinutes = TownGoods::TorchMinutes;
    }
    m_torchOn = true;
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
