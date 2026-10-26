#include "stdafx.h"
#include "PrototypeWorld.h"
#include "InventoryUiLayout.h"
#include "TownServiceUi.h"
#include "TownEquipment.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace
{
StoneAmount RepairValue(const PlayerStatus::EquipmentDefinition *item)
{
    using PlayerStatus::EquipmentKind;
    if (!item)
        return 0;
    switch (item->kind)
    {
    case EquipmentKind::Axe: return TownGoods::AxeValue;
    case EquipmentKind::Mace: return TownGoods::MaceValue;
    case EquipmentKind::Hammer: return TownGoods::HammerValue;
    case EquipmentKind::Sword: return TownGoods::SwordValue;
    case EquipmentKind::Spear: return TownGoods::SpearValue;
    case EquipmentKind::Shield:
        return item->material == ShieldDefense::Material::Steel ? TownGoods::SteelShieldValue
                                                               : TownGoods::IronShieldValue;
    default: return 0;
    }
}

std::wstring DurabilityText(float value)
{
    std::wostringstream text;
    text << std::fixed << std::setprecision(1) << value;
    return text.str();
}
}

bool PrototypeWorld::NearExchange() const
{
    const auto *actor = m_sceneGraph.Find(m_exchangeActor);
    if (m_observing || !ActorActive(m_playerActor) || !actor || !actor->Active())
        return false;

    if (m_districtWorld && (m_worldChunks.size() <= 3 || !m_worldChunks[3].active))
        return false;

    const auto target =
        actor->WorldTransform().Apply({m_exchangeApproach.x, m_exchangeApproach.y, m_exchangeApproach.z});
    return std::hypot(target.x - m_player.x, target.z - m_player.z) <= 3.5f &&
           std::abs(target.y - m_player.y) <= 1.5f && ClearInteractionPath({target.x, target.y, target.z});
}

void PrototypeWorld::UpdateEconomy(float dt)
{
    m_systemMessages.Update(dt);

    if (m_townService != TownService::None && !TownServiceAvailable())
        CloseNpcDialogue();

    if (m_exchangeOpen && !NearExchange())
    {
        m_inventoryOpen = m_exchangeOpen = false;
        m_systemMessages.Push(L"환전소에서 벗어나 환전을 취소했습니다.");
    }
}

bool PrototypeWorld::EconomyKey(unsigned char key)
{
    if (m_townService != TownService::None)
    {
        if (key == 27 || key == '\t')
            CloseNpcDialogue();
        else if (key >= '1' && key <= '4')
            SelectServiceRow(key - '1');
        else if (m_townService == TownService::Shop && (key == 'b' || key == 's'))
        {
            m_serviceSelling = key == 's';
            m_servicePage = 0;
            m_serviceSelection = m_serviceSelling ? -1 : 0;
            m_serviceInstance = 0;
            m_serviceResult.clear();
        }
        else if (key == '[' || key == ']')
            ChangeServicePage(key == '[' ? -1 : 1);
        else if (key == 'f')
            ConfirmTownService();
        return true; // Never propagate movement/scene/debug keys through a service menu.
    }

    if (key == 27 && m_inventoryOpen)
    {
        m_inventoryOpen = m_exchangeOpen = false;
        return true;
    }
    if (key == '\t')
    {
        m_inventoryOpen = !m_inventoryOpen;
        if (m_inventoryOpen)
            m_caveMapOpen = false;
        m_exchangeOpen = false;
        m_exchangeResult.clear();
        CloseNpcDialogue();
        m_transportMenu = m_transportDestination = -1;
        return true;
    }

    if (!m_inventoryOpen)
        return false;

    if (m_exchangeOpen && key >= '1' && key <= '3')
    {
        m_exchangeGrade = key == '1' ? 9 : key == '2' ? 8 : 0;
        m_exchangeResult.clear();
    }
    else if (m_exchangeOpen && key == 'f')
        ConfirmExchange();
    else if (!m_exchangeOpen && key >= '1' && key <= '3')
        SelectStatusGroup(key - '1');

    return true; // Modal UI owns number keys and scene shortcuts until closed.
}

void PrototypeWorld::SelectStatusGroup(int group)
{
    m_statusGroup = m_statusGroup == group ? -1 : group;
    m_statusScroll = 0;
    m_selectedStat = -1;

    for (size_t i = 0; i < PlayerStatus::Definitions.size(); ++i)
        if (static_cast<int>(PlayerStatus::Definitions[i].group) == m_statusGroup)
        {
            m_selectedStat = static_cast<int>(i);
            break;
        }
}

bool PrototypeWorld::EconomyScroll(int direction)
{
    if (m_townService != TownService::None)
    {
        ChangeServicePage(-direction);
        return true;
    }
    if (!m_inventoryOpen)
        return false;

    if (!m_exchangeOpen && m_statusGroup >= 0)
    {
        int count = 0;
        for (const auto &definition : PlayerStatus::Definitions)
            if (static_cast<int>(definition.group) == m_statusGroup)
                ++count;

        m_statusScroll =
            (std::clamp)(m_statusScroll - direction, 0, (std::max)(0, count - InventoryUi::Layout::VisibleRows));
    }
    else if (!m_exchangeOpen && m_inventoryGearOpen)
    {
        const int last = m_playerStats.OwnedEquipment().empty() ? 0 :
            static_cast<int>((m_playerStats.OwnedEquipment().size() - 1) / TownServiceUi::PageSize);
        m_gearPage = (std::clamp)(m_gearPage - direction, 0, last);
        m_selectedEquipment = 0;
    }
    else if (!m_exchangeOpen && m_statusGroup < 0)
        m_goodPage = (std::clamp)(m_goodPage - direction, 0,
            static_cast<int>((TownGoods::Catalog.size() - 1) / TownServiceUi::PageSize));

    return true; // Never zoom the world through an open inventory.
}

bool PrototypeWorld::EconomyClick(int x, int y)
{
    if (m_townService != TownService::None)
    {
        const InventoryUi::Layout layout(m_renderer.Width(), m_renderer.Height());
        const float px = layout.LocalX(x), py = layout.LocalY(y);
        if (TownServiceUi::Close().Contains(px, py))
            CloseNpcDialogue();
        else if (TownServiceUi::Confirm().Contains(px, py))
            ConfirmTownService();
        else if (TownServiceUi::Previous().Contains(px, py))
            ChangeServicePage(-1);
        else if (TownServiceUi::Next().Contains(px, py))
            ChangeServicePage(1);
        else
        {
            for (int i = 0; i < TownServiceUi::PageSize; ++i)
                if (TownServiceUi::Row(i).Contains(px, py))
                    SelectServiceRow(i);
            if (m_townService == TownService::Shop &&
                (TownServiceUi::Buy().Contains(px, py) || TownServiceUi::Sell().Contains(px, py)))
            {
                m_serviceSelling = TownServiceUi::Sell().Contains(px, py);
                m_servicePage = 0;
                m_serviceSelection = m_serviceSelling ? -1 : 0;
                m_serviceInstance = 0;
                m_serviceResult.clear();
            }
        }
        return true; // Including a closing click: never attack through this event.
    }
    if (!m_inventoryOpen)
        return false;

    const InventoryUi::Layout layout(m_renderer.Width(), m_renderer.Height());
    const float px = layout.LocalX(x), py = layout.LocalY(y);
    const auto hit = [&](InventoryUi::Rect rect) { return rect.Contains(px, py); };

    if (hit(InventoryUi::Layout::Close()))
    {
        EconomyKey('i');
        return true;
    }

    if (m_exchangeOpen)
    {
        for (int i = 0; i < 3; ++i)
            if (hit(InventoryUi::Layout::ExchangeGrade(i)))
            {
                m_exchangeGrade = i == 0 ? 9 : i == 1 ? 8 : 0;
                m_exchangeResult.clear();
            }

        if (hit(InventoryUi::Layout::ExchangeConfirm()))
            ConfirmExchange();
    }
    else
    {
        for (int i = 0; i < 2; ++i)
            if (hit(InventoryUi::Layout::EquipmentButton(i)))
            {
                m_statusGroup = -1;
                m_inventoryGearOpen = i == 0;
            }

        for (int i = 0; i < 3; ++i)
            if (hit(InventoryUi::Layout::GroupButton(i)))
                SelectStatusGroup(i);

        if (m_statusGroup < 0)
        {
            if (hit(InventoryUi::Layout::Category(false))) m_inventoryGearOpen = false;
            if (hit(InventoryUi::Layout::Category(true))) m_inventoryGearOpen = true;
        }
        if (m_statusGroup < 0 && !m_inventoryGearOpen)
        {
            const int last = static_cast<int>((TownGoods::Catalog.size() - 1) / TownServiceUi::PageSize);
            m_goodPage = (std::clamp)(m_goodPage, 0, last);
            for (int row = 0; row < TownServiceUi::PageSize; ++row)
            {
                const size_t at = static_cast<size_t>(m_goodPage * TownServiceUi::PageSize + row);
                if (at < TownGoods::Catalog.size() && hit(InventoryUi::Layout::GoodUse(row)))
                    UseInventoryGood(TownGoods::Catalog[at].id);
            }
            if (hit(InventoryUi::Layout::GearPrevious()) || hit(InventoryUi::Layout::GearNext()))
                m_goodPage = (std::clamp)(m_goodPage + (hit(InventoryUi::Layout::GearNext()) ? 1 : -1), 0, last);
        }
        if (m_statusGroup < 0 && m_inventoryGearOpen)
        {
            const auto &owned = m_playerStats.OwnedEquipment();
            const int last = owned.empty() ? 0 : static_cast<int>((owned.size() - 1) / TownServiceUi::PageSize);
            m_gearPage = (std::clamp)(m_gearPage, 0, last);
            for (int i = 0; i < TownServiceUi::PageSize; ++i)
            {
                const size_t at = static_cast<size_t>(m_gearPage * TownServiceUi::PageSize + i);
                if (at < owned.size() && hit(InventoryUi::Layout::GearRow(i)))
                    m_selectedEquipment = owned[at].instance;
            }
            if (hit(InventoryUi::Layout::GearEquip())) EquipInventoryItem(false);
            if (hit(InventoryUi::Layout::GearRemove())) EquipInventoryItem(true);
            if (hit(InventoryUi::Layout::GearPrevious()) || hit(InventoryUi::Layout::GearNext()))
            {
                m_gearPage = (std::clamp)(m_gearPage + (hit(InventoryUi::Layout::GearNext()) ? 1 : -1), 0, last);
                m_selectedEquipment = 0;
            }
        }

        if (hit(InventoryUi::Layout::ScrollUp()))
            EconomyScroll(1);
        if (hit(InventoryUi::Layout::ScrollDown()))
            EconomyScroll(-1);

        int row = 0;
        for (size_t i = 0; i < PlayerStatus::Definitions.size(); ++i)
        {
            if (static_cast<int>(PlayerStatus::Definitions[i].group) != m_statusGroup)
                continue;

            const int visible = row++ - m_statusScroll;
            if (visible >= 0 && visible < InventoryUi::Layout::VisibleRows &&
                hit(InventoryUi::Layout::DetailRow(visible)))
                m_selectedStat = static_cast<int>(i);
        }
    }

    int slot = 0;
    for (int grade = 9; grade >= 1; --grade)
        if (m_inventory.Count(grade))
        {
            if (hit(InventoryUi::Layout::Item(slot)))
                m_selectedStoneGrade = grade;
            ++slot;
        }

    for (size_t i = 0; i < TownGoods::Catalog.size(); ++i)
        if (hit(InventoryUi::Layout::Item(slot++)) && !m_exchangeOpen)
        {
            m_statusGroup = -1;
            m_inventoryGearOpen = false;
            m_goodPage = static_cast<int>(i / TownServiceUi::PageSize);
        }

    return true;
}

bool PrototypeWorld::InteractExchange()
{
    if (m_dialogueNpc || !NearExchange())
        return false;

    m_inventoryOpen = m_exchangeOpen = true;
    m_exchangeGrade = 0;
    m_exchangeResult.clear();
    return true;
}

bool PrototypeWorld::TownServiceAvailable() const
{
    if (!m_dialogueNpc || m_townService == TownService::None || m_inventoryOpen || m_transportMenu >= 0)
        return false;
    const auto npc = std::find_if(m_npcs.begin(), m_npcs.end(),
                                 [&](const NpcState &entry) { return entry.actor == m_dialogueNpc; });
    if (npc == m_npcs.end() || !CanTalkTo(*npc))
        return false;
    return m_townService == TownService::Shop ? npc->occupation == NpcOccupation::Merchant &&
                                                npc->shop != ShopKind::None && npc->shop == m_serviceShop
                                             : npc->occupation == NpcOccupation::Blacksmith;
}

std::vector<PrototypeWorld::ServiceOffer> PrototypeWorld::TownServiceOffers() const
{
    std::vector<ServiceOffer> offers;
    if (m_townService != TownService::Shop)
        return offers;
    for (const auto &good : TownGoods::Catalog)
        if (TownGoods::SoldAt(good.id, m_serviceShop))
            offers.push_back({good.id});
    if (m_serviceSelling)
    {
        for (const auto &owned : m_playerStats.OwnedEquipment())
            if (TownEquipment::SoldAt(owned.id, m_serviceShop))
                offers.push_back({TownGoods::Id::Count, owned.id, owned.instance});
    }
    else
        for (size_t i = 0; i < PlayerStatus::GearCatalog.size(); ++i)
        {
            const auto id = static_cast<PlayerStatus::GearId>(i);
            if (TownEquipment::SoldAt(id, m_serviceShop))
                offers.push_back({TownGoods::Id::Count, id});
        }
    return offers;
}

void PrototypeWorld::SelectServiceRow(int row)
{
    const int at = m_servicePage * TownServiceUi::PageSize + row;
    const auto offers = TownServiceOffers();
    const int size = m_townService == TownService::Shop ? static_cast<int>(offers.size()) : 2;
    if (row < 0 || row >= TownServiceUi::PageSize || at >= size)
        return;
    m_serviceSelection = at;
    m_serviceInstance = m_townService == TownService::Shop ? offers[at].instance : 0;
    m_serviceResult.clear();
}

void PrototypeWorld::ChangeServicePage(int direction)
{
    if (m_townService != TownService::Shop)
        return;
    const auto offers = TownServiceOffers();
    const int last = offers.empty() ? 0 : static_cast<int>((offers.size() - 1) / TownServiceUi::PageSize);
    m_servicePage = (std::clamp)(m_servicePage + direction, 0, last);
    m_serviceSelection = -1;
    m_serviceInstance = 0;
    m_serviceResult.clear();
}

void PrototypeWorld::ConfirmTownService()
{
    if (!TownServiceAvailable())
    {
        CloseNpcDialogue();
        return;
    }
    const auto offers = TownServiceOffers();
    const int rows = m_townService == TownService::Shop ? static_cast<int>(offers.size()) : 2;
    if (m_serviceSelection < 0 || m_serviceSelection >= rows)
        return;

    if (m_townService == TownService::Shop)
    {
        const auto &offer = offers[static_cast<size_t>(m_serviceSelection)];
        if (offer.gear != PlayerStatus::GearId::Count)
        {
            if (m_serviceSelling && (!m_serviceInstance || offer.instance != m_serviceInstance))
            {
                m_serviceResult = L"판매할 소지 장비를 다시 선택하세요.";
                return;
            }
            const std::wstring name = PlayerStatus::GearDefinition(offer.gear)->name;
            const auto result = m_serviceSelling
                ? TownEquipment::Sell(m_playerStats, m_inventory, m_serviceShop, m_serviceInstance)
                : TownEquipment::Buy(m_playerStats, m_inventory, m_serviceShop, offer.gear);
            if (result.status == TownEquipment::Status::Ready)
            {
                CancelPlayerAttack();
                m_shieldResponseTime = 0;
                m_serviceResult = name + (m_serviceSelling ? L" 판매 · +" : L" 구매 · -") +
                    std::to_wstring(result.price) + L"스톤" + (m_serviceSelling ? L" · 착용 시 자동 해제" : L" · Tab 소지장비에서 착용");
                m_systemMessages.Push(m_serviceResult, m_serviceSelling ? SystemMessageKind::Gain : SystemMessageKind::Loss);
                m_serviceInstance = 0;
                m_serviceSelection = -1; // Require a fresh selection before another expensive gear transaction.
                if (m_serviceSelling)
                {
                    // Held F must never sell the next item after a row disappears.
                    const auto remaining = TownServiceOffers().size();
                    m_servicePage = (std::min)(m_servicePage, remaining ? static_cast<int>((remaining - 1) / TownServiceUi::PageSize) : 0);
                }
            }
            else
                m_serviceResult = result.status == TownEquipment::Status::InsufficientFunds ? L"스톤이 부족합니다." :
                    result.status == TownEquipment::Status::Full ? L"소지 장비는 최대 64개입니다." :
                    result.status == TownEquipment::Status::Overflow ? L"소지금 상한으로 판매하지 못했습니다. 장비는 유지됩니다." :
                    L"현재 상점에서 이 장비를 거래할 수 없습니다. 소지 장비를 다시 선택하세요.";
            return;
        }
        const auto &item = *TownGoods::Find(offer.good);
        if (!TownGoods::SoldAt(item.id, m_serviceShop))
            return;
        const auto result = m_serviceSelling ? m_inventory.SellGood(item.id) : m_inventory.BuyGood(item.id);
        if (result == TradeStatus::Ready)
        {
            const auto price = m_serviceSelling ? item.sellPrice : item.buyPrice;
            m_serviceResult = std::wstring(item.name) + (m_serviceSelling ? L" 1개 판매 · +" : L" 1개 구매 · -") +
                              std::to_wstring(price) + L"스톤";
            m_systemMessages.Push(m_serviceResult, m_serviceSelling ? SystemMessageKind::Gain : SystemMessageKind::Loss);
        }
        else
            m_serviceResult = result == TradeStatus::InsufficientFunds ? L"스톤이 부족합니다."
                              : result == TradeStatus::StackFull ? L"종류별 소지 한도 99개입니다."
                              : result == TradeStatus::Empty ? L"판매할 물품이 없습니다."
                              : L"거래할 수 없습니다. 금액과 상품을 확인하세요.";
        return;
    }

    const int slot = m_serviceSelection == 0 ? PlayerStatus::MainHandSlot : PlayerStatus::OffHandSlot;
    const auto *item = m_playerStats.Equipped(slot);
    const auto quote = item ? TownGoods::RepairPrice(RepairValue(item), m_playerStats.Durability(slot), item->maxDurability)
                            : std::nullopt;
    if (!quote || *quote == 0)
    {
        m_serviceResult = item ? L"수리가 필요하지 않거나 수리할 수 없는 장비입니다." : L"해당 손에 장비가 없습니다.";
        return;
    }

    // Apply both or neither; re-quote the actual equipped item at confirmation, never trust a stale UI price.
    auto repaired = m_playerStats;
    if (!repaired.Repair(slot) || !m_inventory.Spend(*quote))
    {
        m_serviceResult = L"스톤이 부족하거나 수리할 수 없습니다.";
        return;
    }
    m_playerStats = repaired;
    m_serviceResult = L"수리 완료 · -" + std::to_wstring(*quote) + L"스톤 · 내구도 최대치 복구";
    m_systemMessages.Push(m_serviceResult, SystemMessageKind::Loss);
}

void PrototypeWorld::UseInventoryGood(TownGoods::Id id)
{
    const auto *item = TownGoods::Find(id);
    if (!item)
        return;
    if (!m_inventoryOpen || m_exchangeOpen || m_observing || !ActorActive(m_playerActor) ||
        (m_crystalCave && m_cavePlayerHp <= 0))
        return;
    if (item->use == TownGoods::Use::Direction || item->use == TownGoods::Use::Time)
    {
        if (!m_inventory.GoodCount(id))
        {
            m_systemMessages.Push(L"해당 도구를 소지하고 있지 않습니다.");
            return;
        }
        if (item->use == TownGoods::Use::Direction)
        {
            constexpr float turn = 6.28318530718f;
            const wchar_t *directions[] = {L"남", L"남동", L"동", L"북동", L"북", L"북서", L"서", L"남서"};
            const int facing = static_cast<int>(std::floor(std::fmod(m_facing + turn, turn) * 8 / turn + .5f)) & 7;
            m_systemMessages.Push(std::wstring(L"[나침반] 바라보는 방향: ") + directions[facing] + L" · 소모 없음");
        }
        else
        {
            const int minute = static_cast<int>(std::fmod(m_gameMinutes, 1440.0));
            m_systemMessages.Push(L"[회중시계] " + std::to_wstring(minute / 60) + L":" +
                (minute % 60 < 10 ? L"0" : L"") + std::to_wstring(minute % 60) + L" · 소모 없음");
        }
        return;
    }
    if (!m_crystalCave)
    {
        m_systemMessages.Push(L"식량·회복품·횃불은 미궁에서 생존 중일 때만 사용할 수 있습니다.");
        return;
    }
    if (item->use == TownGoods::Use::Torch)
    {
        if (!m_inventory.ToggleTorch())
            m_systemMessages.Push(L"사용할 마법 횃불이 없습니다.");
        else
            m_systemMessages.Push(std::wstring(L"[마법 횃불] ") + (m_inventory.TorchLit() ? L"켬" : L"끔") +
                L" · 잔여 " + std::to_wstring(static_cast<int>(std::ceil(m_inventory.TorchFuelMinutes()))) + L"게임 분");
        return;
    }
    if (item->use == TownGoods::Use::CureBleed || item->use == TownGoods::Use::CurePoison)
    {
        if (!m_inventory.CureGood(id))
            m_systemMessages.Push(L"치료할 상태이상이 없거나 물품이 없습니다. 소모하지 않았습니다.");
        else
            m_systemMessages.Push(std::wstring(item->name) + L" 사용 · " +
                (item->use == TownGoods::Use::CureBleed ? L"출혈 해제" : L"마비독 해제"), SystemMessageKind::Gain);
        return;
    }
    if (item->satiety > 0)
    {
        const double beforeSatiety = m_inventory.Survival().Satiety();
        if (!m_inventory.EatGood(id))
        {
            m_systemMessages.Push(L"식량이 없거나 포만감이 가득 찼습니다.");
            return;
        }
        m_systemMessages.Push(std::wstring(item->name) + L" 섭취 · 포만감 +" +
            std::to_wstring(static_cast<int>(std::ceil(m_inventory.Survival().Satiety() - beforeSatiety))),
            SystemMessageKind::Gain);
        return;
    }
    const int before = m_cavePlayerHp;
    if (!m_inventory.UseGood(id, m_cavePlayerHp, m_playerStats.MaxHp()))
    {
        m_systemMessages.Push(L"회복품이 없거나 HP가 가득 찼습니다. 사망 상태에서는 사용할 수 없습니다.");
        return;
    }
    m_systemMessages.Push(std::wstring(TownGoods::Find(id)->name) + L" 사용 · HP +" +
                          std::to_wstring(m_cavePlayerHp - before), SystemMessageKind::Gain);
}

void PrototypeWorld::DrawTownService()
{
    const InventoryUi::Layout layout(m_renderer.Width(), m_renderer.Height());
    const Color dark{.06f, .07f, .085f, .98f}, gold{.95f, .79f, .46f, 1}, white{.9f, .9f, .86f, 1};
    const Color muted{.64f, .69f, .72f, 1};
    const auto text = [&](float x, float y, const std::wstring &value, Color color, float size = 17.f, float width = 980.f) {
        m_renderer.Text(layout.X(x), layout.Y(y), value, color, size * layout.scale, width * layout.scale);
    };
    const auto button = [&](InventoryUi::Rect rect, const std::wstring &value, bool selected) {
        m_renderer.Rect(layout.X(rect.x), layout.Y(rect.y), rect.w * layout.scale, rect.h * layout.scale,
                        selected ? Color{.26f, .23f, .18f, 1} : Color{.12f, .14f, .17f, 1});
        text(rect.x + 10, rect.y + 10, value, selected ? gold : white, 16, rect.w - 20);
    };
    m_renderer.Rect(0, 0, static_cast<float>(m_renderer.Width()), static_cast<float>(m_renderer.Height()),
                    {.015f, .02f, .025f, .7f});
    m_renderer.Rect(layout.X(90), layout.Y(0), 1020 * layout.scale, 540 * layout.scale, dark);
    text(110, 18, m_townService == TownService::Shop ? std::wstring(ShopName(m_serviceShop)) + L" · 구매 / 판매"
                                                   : L"대장간 · 착용 장비 수리", gold, 23, 790);
    button(TownServiceUi::Close(), L"ESC / Tab 닫기", false);
    text(110, 58, m_dialogueRole, muted, 13);
    text(680, 98, L"보유 " + std::to_wstring(m_inventory.Stones()) + L"스톤", gold, 19, 410);

    if (m_townService == TownService::Shop)
    {
        button(TownServiceUi::Buy(), L"B 구매", !m_serviceSelling);
        button(TownServiceUi::Sell(), L"S 판매", m_serviceSelling);
        const auto offers = TownServiceOffers();
        for (int i = 0; i < TownServiceUi::PageSize; ++i)
        {
            const size_t at = static_cast<size_t>(m_servicePage * TownServiceUi::PageSize + i);
            if (at >= offers.size()) break;
            const auto &offer = offers[at];
            std::wstring label = std::to_wstring(i + 1) + L" · ";
            if (const auto *good = TownGoods::Find(offer.good))
                label += std::wstring(good->name) + L" / " +
                    std::to_wstring(m_serviceSelling ? good->sellPrice : good->buyPrice) + L"스톤 / " +
                    (good->satiety > 0 ? L"포만감 +" + std::to_wstring(good->satiety) : L"HP +" + std::to_wstring(good->healing)) +
                    L" / 소지 " + std::to_wstring(m_inventory.GoodCount(good->id));
            else if (const auto *gear = PlayerStatus::GearDefinition(offer.gear))
            {
                const auto *owned = m_playerStats.FindEquipment(offer.instance);
                const auto price = owned ? TownEquipment::SellPrice(*owned).value_or(0) : TownEquipment::BasePrice(offer.gear);
                label += std::wstring(gear->name) + (owned ? L" #" + std::to_wstring(owned->instance) : L" [신품]") +
                    (owned && m_playerStats.IsEquipped(owned->instance) ? L" [착용]" : L"") +
                    L" / " + std::to_wstring(price) + L"스톤 / 내구 " +
                    DurabilityText(owned ? owned->durability : gear->maxDurability) + L"/" + DurabilityText(gear->maxDurability);
            }
            button(TownServiceUi::Row(i), label, m_serviceSelection == static_cast<int>(at));
        }
        if (offers.empty()) text(130, 165, m_serviceSelling ? L"이 상점에 판매할 소지 장비가 없습니다." : L"판매 중인 상품이 없습니다.", muted, 17);
        const auto *selectedGood = m_serviceSelection >= 0 && static_cast<size_t>(m_serviceSelection) < offers.size() ?
            TownGoods::Find(offers[m_serviceSelection].good) : nullptr;
        text(110, 384, selectedGood ? selectedGood->description : m_serviceShop == ShopKind::Equipment ?
            L"장비는 I → 소지장비에서 착용 · 착용 중 장비를 판매하면 자동 해제" :
            L"한 번에 1개 거래 · I → 소모품 / 도구에서 사용 · 가격/효과 근거는 상품 설명 참고", muted, 14);
        button(TownServiceUi::Confirm(), m_serviceSelling ? L"F 선택 물품 1개 판매" : L"F 선택 물품 1개 구매", true);
        button(TownServiceUi::Previous(), L"[ 이전", false);
        button(TownServiceUi::Next(), L"] 다음", false);
        text(890, 418, std::to_wstring(m_servicePage + 1) + L" / " +
            std::to_wstring((std::max)(1, static_cast<int>((offers.size() + 3) / 4))), muted, 14, 170);
    }
    else
    {
        text(110, 98, L"1 주무기 / 2 방패 선택", white, 17, 500);
        for (int i = 0; i < 2; ++i)
        {
            const int slot = i == 0 ? PlayerStatus::MainHandSlot : PlayerStatus::OffHandSlot;
            const auto *item = m_playerStats.Equipped(slot);
            const auto quote = item ? TownGoods::RepairPrice(RepairValue(item), m_playerStats.Durability(slot), item->maxDurability)
                                    : std::nullopt;
            const auto label = std::to_wstring(i + 1) + L" · " + (item ? item->name : L"착용 장비 없음") +
                (item ? L" / 내구도 " + DurabilityText(m_playerStats.Durability(slot)) + L"/" + DurabilityText(item->maxDurability) : L"") +
                (quote ? L" / " + std::to_wstring(*quote) + L"스톤 [수리비]" : L"");
            button(TownServiceUi::Row(i), label, m_serviceSelection == i);
        }
        text(110, 384, L"선택한 장비만 최대 내구도로 수리 · 정상 장비는 비용/변화 없음 · 내구도 0도 수리 가능", muted, 14);
        button(TownServiceUi::Confirm(), L"F 선택 장비 수리", true);
    }
    text(110, 464, m_serviceResult, gold, 16);
    text(110, 497, m_townService == TownService::Repair || m_serviceShop == ShopKind::Equipment ?
        L"장비 매입: 기준가 40% × 내구도 비율(임시, 최소 1스톤) · 완전 수리비: 기준가 50%" :
        L"물품 매입가: 구매가 40%(임시) · 해당 상점에서 취급하는 소지품을 판매 · 마석은 환전소 전용", muted, 14);
    text(110, 521, L"1~4 또는 행 클릭 → F / 확인 · 장비 64개 / 물품별 99개 · 일부 가격과 효과는 임시 설정", muted, 13);
}

void PrototypeWorld::ConfirmExchange()
{
    if (!m_exchangeOpen || !NearExchange())
        return;

    const size_t grade9 = m_exchangeGrade == 8 ? 0 : m_inventory.Count(9);
    const size_t grade8 = m_exchangeGrade == 9 ? 0 : m_inventory.Count(8);
    const auto result = m_inventory.Exchange(m_exchangeGrade, m_exchangePolicy);

    if (result.status != ExchangeStatus::Ready)
    {
        m_exchangeResult = result.status == ExchangeStatus::Empty ? L"선택한 마석이 없습니다."
                           : result.status == ExchangeStatus::UnconfiguredFee
                               ? L"적용할 수수료가 아직 정해지지 않았습니다."
                               : L"금액을 처리할 수 없어 환전을 취소했습니다.";
        m_systemMessages.Push(m_exchangeResult);
        return;
    }

    if (grade9)
        m_systemMessages.Push(L"[환전] 9등급 마석 " + std::to_wstring(grade9) + L"개를 넘겼습니다.",
                              SystemMessageKind::Loss);

    if (grade8)
        m_systemMessages.Push(L"[환전] 8등급 마석 " + std::to_wstring(grade8) + L"개를 넘겼습니다.",
                              SystemMessageKind::Loss);

    m_systemMessages.Push(L"[획득] " + std::to_wstring(result.net) + L"스톤을 받았습니다.", SystemMessageKind::Gain);
    m_exchangeResult = L"환전 완료: " + std::to_wstring(result.count) + L"개 / 지급 " + std::to_wstring(result.net) +
                       L"스톤 / 수수료 " + std::to_wstring(result.fee) + L"스톤";
}

void PrototypeWorld::PreviewStatusMessage()
{
    m_systemMessages.Push(L"[상태 알림 예시] 출혈이 발생하고 있습니다. (UI 테스트)", SystemMessageKind::Status);
}

void PrototypeWorld::DrawEconomyHud()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const Color gold = {.95f, .78f, .43f, 1};

    if (!m_inventoryOpen)
    {
        if (NearExchange() && !m_dialogueNpc && m_transportMenu < 0)
            m_renderer.Text(32 * u, 173 * u, L"F 마석 환전 · 초년 탐험가 수수료 면제", gold, 18 * u, 640 * u);
        return;
    }

    DrawInventoryStatus();
}

void PrototypeWorld::DrawSystemMessages()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const float x = 20 * u, y = h - 126 * u;
    m_renderer.Rect(x, y, w - 40 * u, 110 * u, {.035f, .045f, .06f, .91f});
    m_renderer.Text(x + 12 * u, y + 5 * u, L"시스템 메시지", {.65f, .72f, .73f, 1}, 12 * u, 160 * u);
    size_t row = 0;

    for (const auto &message : m_systemMessages.Messages())
    {
        const float alpha = (std::clamp)((SystemMessageLog::Lifetime - message.age) / 2.f, 0.f, 1.f);
        Color color = {.84f, .87f, .88f, alpha};
        if (message.kind == SystemMessageKind::Gain)
            color = {.57f, .88f, .65f, alpha};
        else if (message.kind == SystemMessageKind::Loss)
            color = {.95f, .74f, .43f, alpha};
        else if (message.kind == SystemMessageKind::Status)
            color = {1, .47f, .44f, alpha};

        m_renderer.Text(x + 12 * u, y + (25 + row * 16) * u, message.text, color, 13 * u, w - 64 * u);
        ++row;
    }
}
