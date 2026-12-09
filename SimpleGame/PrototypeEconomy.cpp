#include "stdafx.h"
#include "PrototypeWorld.h"
#include "InventoryUiLayout.h"
#include "TownServiceUi.h"
#include "TownEquipment.h"
#include "TownHospitality.h"
#include "UiAssets.h"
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
    case EquipmentKind::Bow: return TownGoods::BowValue;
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
    const auto &district = CityDistrict(m_activeDistrict);
    const auto *actor = m_sceneGraph.Find(m_districtWorld ? district.exchanger : m_exchangeActor);
    if (m_observing || !ActorActive(m_playerActor) || !actor || !actor->Active())
        return false;

    const size_t block = CityDistricts::Block(m_activeDistrict,3);
    if (m_districtWorld && (block >= m_worldChunks.size() || !m_worldChunks[block].active))
        return false;

    const V approach = m_districtWorld ? district.exchange : m_exchangeApproach;
    const auto target = actor->WorldTransform().Apply({approach.x,approach.y,approach.z});
    return std::hypot(target.x - m_player.x, target.z - m_player.z) <= 3.5f &&
           std::abs(target.y - m_player.y) <= 1.5f && ClearInteractionPath({target.x, target.y, target.z});
}

void PrototypeWorld::UpdateEconomy(float dt)
{
    m_systemMessages.Update(dt);
    UpdateGuildBond(dt);
    m_townMealTime = (std::max)(0.f, m_townMealTime - dt);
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
    if (GuildInvestigationKey(key)) return true;
    if (GuildPartyKey(key)) return true;
    if (NightDialogueKey(key)) return true;
    if (m_townMealTime > 0) return true;
    if (key==27 && m_dialogueNpc)
    {
        CloseNpcDialogue();
        return true;
    }
    if (m_townService != TownService::None)
    {
        if (key == 27 || key == '\t')
            CloseNpcDialogue();
        else if (m_townService == TownService::EssenceRemoval)
        {
            if (key == 'f')
                ConfirmTownService();
            else if (key >= '1' && static_cast<size_t>(key - '1') < m_absorbedEssences.size() &&
                     m_absorbedEssences[static_cast<size_t>(key - '1')])
            {
                m_serviceSelection = key - '1';
                m_serviceResult.clear();
            }
        }
        else if (m_townService == TownService::Lodging || m_townService == TownService::Meals)
        {
            const size_t count = m_townService == TownService::Lodging ? TownHospitality::StayNames.size()
                                                                       : TownHospitality::Meals.size();
            if (key == 'f')
                ConfirmTownService();
            else if (key >= '1' && static_cast<size_t>(key - '1') < count)
            {
                m_serviceSelection = key - '1';
                m_serviceResult.clear();
            }
        }
        else if (m_townService == TownService::Shop && (key == 'b' || key == 's'))
        {
            m_serviceSelling = key == 's';
            m_servicePage = 0;
            m_serviceSelection = -1;
            m_serviceInstance = 0;
            m_serviceResult.clear();
        }
        else if (key == '[' || key == ']')
            ChangeServicePage(key == '[' ? -1 : 1);
        return true; // Modal UI consumes movement, attacks and scene shortcuts.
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
        m_districtCarriagePage = -1;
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
    else if (key >= '1' && key <= '3')
        SelectStatusGroup(key - '1');
    return true;
}

void PrototypeWorld::SelectStatusGroup(int group)
{
    m_statusGroup = m_statusGroup == group ? -1 : group;
    m_statusScroll = 0;
}

std::vector<PrototypeWorld::UiItem> PrototypeWorld::InventoryItems() const
{
    std::vector<UiItem> items;
    items.reserve(9 + TownGoods::Catalog.size() + m_playerStats.OwnedEquipment().size());
    for (int grade = 9; grade >= 1; --grade)
        if (m_inventory.Count(grade))
            items.push_back({TownGoods::Id::Count, PlayerStatus::GearId::Count, 0, grade});
    for (const auto &good : TownGoods::Catalog)
        if (m_inventory.GoodCount(good.id) ||
            (good.id == TownGoods::Id::MagicTorch && m_inventory.TorchFuelMinutes() > 0))
            items.push_back({good.id});
    for (const auto &owned : m_playerStats.OwnedEquipment())
        if (!m_playerStats.IsEquipped(owned.instance))
            items.push_back({TownGoods::Id::Count, owned.id, owned.instance});
    return items;
}

bool PrototypeWorld::EconomyScroll(int direction)
{
    if (m_caveMapOpen) return false;
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    if (m_pointerValid && m_pointerX >= InteractionHud::LogX*u && m_pointerX < w-InteractionHud::LogX*u &&
        m_pointerY >= h-(InteractionHud::LogBottom+InteractionHud::LogHeight)*u && m_pointerY < h-InteractionHud::LogBottom*u)
    {
        m_systemMessages.Scroll(direction);
        return true;
    }
    if (!m_inventoryOpen && m_townService == TownService::None)
        return false;
    const InventoryUi::Layout layout(m_renderer.Width(), m_renderer.Height(),
                                    m_townService != TownService::None || m_exchangeOpen);
    const float x = layout.LocalX(m_pointerX), y = layout.LocalY(m_pointerY);
    if (m_pointerValid && m_statusGroup >= 0 && InventoryUi::Layout::Details().Contains(x, y))
    {
        int count = 0;
        for (const auto &definition : PlayerStatus::Definitions)
            if (static_cast<int>(definition.group) == m_statusGroup)
                ++count;
        m_statusScroll = (std::clamp)(m_statusScroll - direction, 0,
                            (std::max)(0, count - InventoryUi::Layout::VisibleRows));
    }
    else if (m_pointerValid && InventoryUi::Layout::Bag().Contains(x, y))
    {
        const auto items = InventoryItems();
        const int last = items.empty() ? 0 : static_cast<int>((items.size() - 1) / InventoryUi::Layout::PageSize);
        m_inventoryPage = (std::clamp)(m_inventoryPage - direction, 0, last);
    }
    else if (m_pointerValid && TownServiceUi::Panel().Contains(x, y))
        ChangeServicePage(-direction);
    return true; // No camera zoom through either open panel.
}

bool PrototypeWorld::EconomyClick(int x, int y)
{
    if (ClockButtonClick(x, y)) return true;
    if (GuildPartyClick(x,y)) return true;
    if (NightDialogueClick(x,y)) return true;
    if (m_townMealTime > 0) return true;
    if (!m_inventoryOpen && m_townService == TownService::None)
        return false;
    const InventoryUi::Layout layout(m_renderer.Width(), m_renderer.Height(),
                                    m_townService != TownService::None || m_exchangeOpen);
    const float px = layout.LocalX(x), py = layout.LocalY(y);
    const auto hit = [&](InventoryUi::Rect rect) { return rect.Contains(px, py); };
    if (hit(InventoryUi::Layout::Close()))
    {
        EconomyKey('\t');
        return true; // A closing click never becomes an attack.
    }
    for (int i = 0; i < 3; ++i)
        if (hit(InventoryUi::Layout::GroupButton(i)))
        {
            SelectStatusGroup(i);
            return true;
        }

    if (m_statusGroup < 0)
        for (int slot = 0; slot < PlayerStatus::EquipmentSlotCount; ++slot)
            if (hit(InventoryUi::Layout::EquipmentSlot(slot)))
            {
                m_selectedEquipment = m_playerStats.EquippedInstance(slot);
                if (m_selectedEquipment)
                    EquipInventoryItem(true);
                return true;
            }

    const auto items = InventoryItems();
    const int last = items.empty() ? 0 : static_cast<int>((items.size() - 1) / InventoryUi::Layout::PageSize);
    m_inventoryPage = (std::clamp)(m_inventoryPage, 0, last);
    for (int slot = 0; slot < InventoryUi::Layout::PageSize; ++slot)
    {
        const size_t at = static_cast<size_t>(m_inventoryPage * InventoryUi::Layout::PageSize + slot);
        if (at >= items.size())
            break;
        if (!hit(InventoryUi::Layout::Item(slot)))
            continue;
        const auto item = items[at]; // Do not keep references across consumption/equip.
        if (item.stoneGrade)
        {
            if (m_exchangeOpen)
            {
                m_exchangeGrade = item.stoneGrade;
                m_exchangeResult.clear();
            }
        }
        else if (item.instance)
        {
            m_selectedEquipment = item.instance;
            EquipInventoryItem(false);
        }
        else if (!m_exchangeOpen)
            UseInventoryGood(item.good);
        return true;
    }

    if (m_exchangeOpen)
    {
        if (hit(TownServiceUi::AllStones()))
        {
            m_exchangeGrade = 0;
            m_exchangeResult.clear();
        }
        if (hit(TownServiceUi::Confirm()))
            ConfirmExchange();
    }
    else if (m_townService == TownService::EssenceRemoval)
    {
        for (size_t slot = 0; slot < EssenceCapacity(); ++slot)
            if (hit(TownServiceUi::HospitalityOption(static_cast<int>(slot))))
                return EconomyKey(static_cast<unsigned char>('1' + slot));
        if (hit(TownServiceUi::Confirm()))
            return EconomyKey('f');
    }
    else if (m_townService == TownService::Lodging || m_townService == TownService::Meals)
    {
        const size_t count = m_townService == TownService::Lodging ? TownHospitality::StayNames.size()
                                                                   : TownHospitality::Meals.size();
        for (size_t row = 0; row < count; ++row)
            if (hit(TownServiceUi::HospitalityOption(static_cast<int>(row))))
                return EconomyKey(static_cast<unsigned char>('1' + row));
        if (hit(TownServiceUi::Confirm()))
            return EconomyKey('f');
    }
    else if (m_townService != TownService::None)
    {
        if (m_townService == TownService::Shop &&
            (hit(TownServiceUi::Buy()) || hit(TownServiceUi::Sell())))
        {
            EconomyKey(hit(TownServiceUi::Sell()) ? 's' : 'b');
            return true;
        }
        for (int i = 0; i < TownServiceUi::PageSize; ++i)
            if (hit(TownServiceUi::Item(i)))
            {
                m_serviceSelection = -1;
                m_serviceInstance = 0;
                SelectServiceItem(i);
                ConfirmTownService(); // Exactly one transaction per icon click.
                return true;
            }
    }
    return true; // Empty space and non-actionable details never attack through the UI.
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
    switch (m_townService)
    {
    case TownService::Shop:
        return npc->occupation == NpcOccupation::Merchant &&
            npc->shop != ShopKind::None && npc->shop == m_serviceShop;
    case TownService::Repair: return npc->occupation == NpcOccupation::Blacksmith;
    case TownService::Lodging: return npc->occupation == NpcOccupation::Innkeeper;
    case TownService::Meals: return npc->occupation == NpcOccupation::Cook;
    case TownService::EssenceRemoval: return npc->occupation == NpcOccupation::Priest;
    default: return false;
    }
}

std::vector<PrototypeWorld::UiItem> PrototypeWorld::TownServiceOffers() const
{
    std::vector<UiItem> offers;
    if (m_townService != TownService::Shop)
        return offers;
    for (const auto &good : TownGoods::Catalog)
        if (TownGoods::SoldAt(good.id, m_serviceShop) && (!m_serviceSelling || m_inventory.GoodCount(good.id)))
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

void PrototypeWorld::SelectServiceItem(int row)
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
    if (m_townService == TownService::EssenceRemoval)
    {
        const auto count = AbsorbedEssenceCount();
        if (count == 0)
            return;
        if (m_serviceSelection < 0)
        {
            if (count == 1)
            {
                const auto slot = std::find_if(m_absorbedEssences.begin(),m_absorbedEssences.end(),
                    [](const auto *essence) { return essence != nullptr; });
                m_serviceSelection = static_cast<int>(slot - m_absorbedEssences.begin());
                m_serviceResult = L"제거하려면 F 또는 확인 버튼을 다시 누르세요.";
            }
            else
                m_serviceResult = L"제거할 정수를 먼저 선택하세요.";
            return;
        }
        const auto slot = static_cast<size_t>(m_serviceSelection);
        if (slot >= m_absorbedEssences.size() || !m_absorbedEssences[slot])
            return;
        if (!m_inventory.Spend(Essence::RemovalPrice))
        {
            m_serviceSelection = -1;
            m_serviceResult = L"스톤이 부족합니다.";
            return;
        }
        m_serviceResult = std::wstring(m_absorbedEssences[slot]->name) + L" 정수 제거 완료.";
        SetEssence(slot, nullptr);
        m_serviceSelection = -1;
        m_systemMessages.Push(L"[신전] " + m_serviceResult + L" 3,000스톤을 지불했습니다.", SystemMessageKind::Loss);
        return;
    }
    if (m_townService == TownService::Lodging)
    {
        const auto quote = TownHospitality::QuoteLodging(m_serviceSelection, m_gameMinutes, m_activeDistrict);
        if (!quote.price)
        {
            m_serviceResult = L"이용할 수 있는 숙박을 선택하세요.";
            return;
        }
        if (!m_inventory.Spend(quote.price))
        {
            m_serviceResult = L"스톤이 부족합니다.";
            return;
        }
        m_lodgingWakeMinute = quote.wakeMinute;
        m_lodgingPrice = quote.price;
        BeginSceneTransition(SceneTransition::Lodging);
        return;
    }
    if (m_townService == TownService::Meals)
    {
        if (m_townMealTime > 0 || m_serviceSelection < 0 ||
            static_cast<size_t>(m_serviceSelection) >= TownHospitality::Meals.size())
            return;
        const auto &meal = TownHospitality::Meals[m_serviceSelection];
        if (!m_inventory.Spend(meal.price))
        {
            m_serviceResult = L"스톤이 부족합니다.";
            return;
        }
        const auto cook = std::find_if(m_npcs.begin(), m_npcs.end(),
                                       [&](const NpcState &entry) { return entry.actor == m_dialogueNpc; });
        m_dialogueText = NpcUsesPoliteSpeech(*cook) ? L"따뜻할 때 드세요." : L"따뜻할 때 들게.";
        m_serviceResult = std::wstring(meal.name) + L" 주문 · -" + std::to_wstring(meal.price) + L"스톤";
        m_systemMessages.Push(L"[식사] " + m_serviceResult, SystemMessageKind::Loss);
        m_serviceSelection = -1;
        m_townMealTime = 2.f;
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
                    // The next icon click selects a fresh instance on the remaining page.
                    const auto remaining = TownServiceOffers().size();
                    m_servicePage = (std::min)(m_servicePage, remaining ? static_cast<int>((remaining - 1) / TownServiceUi::PageSize) : 0);
                }
            }
            else
                m_serviceResult = result.status == TownEquipment::Status::InsufficientFunds ? L"스톤이 부족합니다." :
                    result.status == TownEquipment::Status::Full ? L"소지 장비는 최대 64개입니다." :
                    result.status == TownEquipment::Status::LoadLimit ? CarryLoad::Message(result.loadLimit) :
                    result.status == TownEquipment::Status::Overflow ? L"소지금 상한으로 판매하지 못했습니다. 장비는 유지됩니다." :
                    L"현재 상점에서 이 장비를 거래할 수 없습니다. 소지 장비를 다시 선택하세요.";
            return;
        }
        const auto &item = *TownGoods::Find(offer.good);
        if (!TownGoods::SoldAt(item.id, m_serviceShop))
            return;
        const auto load = CarryLoad::Current(m_inventory, m_playerStats);
        auto capacity = CarryLoad::Capacity(m_inventory, m_playerStats);
        if (item.id == TownGoods::Id::Backpack)
        {
            if (!m_serviceSelling && m_inventory.GoodCount(item.id))
            {
                m_serviceResult = L"배낭은 한 개만 보유할 수 있습니다.";
                return;
            }
            if (m_serviceSelling && m_inventory.GoodCount(item.id) && load.deciliters > CarryLoad::BaseStorage)
            {
                m_serviceResult = L"배낭을 팔려면 수납 부피를 기본 한도 이하로 줄이세요.";
                return;
            }
            if (!m_serviceSelling)
                capacity.deciliters += CarryLoad::BackpackStorage;
        }
        if (!m_serviceSelling)
        {
            const auto limit = CarryLoad::Check(load, capacity, CarryLoad::Good(item.id));
            if (limit != CarryLoad::Limit::None)
            {
                m_serviceResult = CarryLoad::Message(limit);
                return;
            }
        }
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
    if ((!m_inventoryOpen && m_townService == TownService::None) || m_exchangeOpen || m_observing || !ActorActive(m_playerActor) ||
        (m_crystalCave && m_cavePlayerHp <= 0))
        return;
    if (item->use == TownGoods::Use::Storage)
    {
        if (m_inventory.GoodCount(id))
            m_systemMessages.Push(L"[탐험 배낭] 소지 중 · 수납 20L 추가.");
        return;
    }
    if (item->use == TownGoods::Use::Direction || item->use == TownGoods::Use::Time)
    {
        if (!m_inventory.ToggleFieldTool(id))
        {
            m_systemMessages.Push(L"해당 도구를 소지하고 있지 않습니다.");
            return;
        }
        m_systemMessages.Push(std::wstring(item->name) +
            (m_inventory.FieldToolActive(id) ? L" 표시 켬" : L" 표시 끔"));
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
        if (m_debugInvulnerable)
        {
            m_systemMessages.Push(L"[디버그] 포만감 고정 중입니다. 식량은 소모하지 않았습니다.");
            return;
        }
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
    if (m_townMealTime > 0)
    {
        const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
        const float u = (std::min)(w / 1280.f, h / 800.f);
        const float width = 560 * u, height = 132 * u;
        const float x = (w - width) * .5f, y = (h - height) * .68f;
        m_renderer.Rect(0, 0, w, h, {0, 0, 0, .42f});
        if (!UiAssets::Draw(m_renderer, UiAssets::Asset::ui_dialogue_panel, x, y, width, height, u))
            m_renderer.Rect(x, y, width, height, {.07f, .06f, .05f, .96f});
        m_renderer.Text(x + 32*u, y + 31*u, L"식사 중", {.96f, .8f, .52f, 1}, 18*u, width - 64*u);
        m_renderer.Text(x + 32*u, y + 64*u, m_dialogueText, {.93f, .91f, .85f, 1}, 16*u, width - 64*u);
        return;
    }

    const InventoryUi::Layout layout(m_renderer.Width(), m_renderer.Height(), true);
    const auto panel = TownServiceUi::Panel();
    const float u = layout.scale;
    const Color dark{.09f, .10f, .12f, .98f}, gold{.95f, .79f, .46f, 1}, white{.9f, .9f, .86f, 1};
    const Color muted{.64f, .69f, .72f, 1};
    const auto text = [&](float x, float y, const std::wstring &value, Color color, float size = 15.f,
                          float width = 476.f) {
        m_renderer.Text(layout.X(panel.x + x), layout.Y(y), value, color, size * u, width * u);
    };
    const auto button = [&](InventoryUi::Rect rect, const std::wstring &value, bool selected, bool enabled = true) {
        using UiAssets::Asset;
        const bool hovered = m_pointerValid && rect.Contains(layout.LocalX(m_pointerX),layout.LocalY(m_pointerY));
        const bool disabled = !enabled || (m_exchangeOpen && rect.y == TownServiceUi::Confirm().y &&
            m_inventory.Quote(m_exchangeGrade,m_exchangePolicy).status != ExchangeStatus::Ready);
        const auto image = m_townService == TownService::Shop ?
            (selected ? Asset::ui_trade_tab_active : Asset::ui_trade_tab_inactive) :
            disabled ? Asset::ui_button_disabled : hovered && m_pointerLeftDown ? Asset::ui_button_pressed :
            hovered ? Asset::ui_button_hover : Asset::ui_button_normal;
        if (!UiAssets::Draw(m_renderer,image,layout.X(rect.x),layout.Y(rect.y),rect.w*u,rect.h*u,u,
                            m_townService == TownService::Shop && hovered && m_pointerLeftDown ?
                                Color{.85f,.85f,.85f,1} : Color{1,1,1,1}))
            m_renderer.Rect(layout.X(rect.x),layout.Y(rect.y),rect.w*u,rect.h*u,
                            selected ? Color{.26f,.23f,.18f,1} : Color{.12f,.14f,.17f,1});
        text(rect.x - panel.x + 10, rect.y + 8, value, disabled ? muted : selected ? gold : white, 15, rect.w - 20);
    };
    const auto panelSkin = m_exchangeOpen ? UiAssets::Asset::ui_exchange_window :
        (m_townService == TownService::Repair || m_townService == TownService::EssenceRemoval) ?
            UiAssets::Asset::ui_repair_window : UiAssets::Asset::ui_shop_window;
    if (!UiAssets::Draw(m_renderer,panelSkin,layout.X(panel.x),layout.Y(panel.y),panel.w*u,panel.h*u,u))
        m_renderer.Rect(layout.X(panel.x),layout.Y(panel.y),panel.w*u,panel.h*u,dark);

    if (m_exchangeOpen)
    {
        text(20, 14, L"환전소 · 개별 마석 가치 측정", gold, 22);
        text(20, 52, L"왼쪽 마석 아이콘으로 환전할 등급을 선택하세요.", muted, 13);
        button(TownServiceUi::AllStones(), L"전체 마석 선택", m_exchangeGrade == 0);
        text(190, 98, m_exchangeGrade ? std::to_wstring(m_exchangeGrade) + L"등급 선택 중" : L"전체 선택 중",
             muted, 14, 306);
        const auto quote = m_inventory.Quote(m_exchangeGrade, m_exchangePolicy);
        text(20, 147, L"선택 수량  " + std::to_wstring(quote.count) + L"개", white, 18);
        text(20, 193, L"감정 총액  " + std::to_wstring(quote.gross) + L"스톤", white, 18);
        text(20, 239, m_exchangePolicy.noviceExemption ? L"수수료  0스톤 · 초년 탐험가 면제"
            : quote.status == ExchangeStatus::UnconfiguredFee ? L"수수료  미설정 (환전 불가)"
            : L"수수료  " + std::to_wstring(quote.fee) + L"스톤", muted, 16);
        text(20, 283, L"최종 지급액  " + std::to_wstring(quote.net) + L"스톤", gold, 22);
        button(TownServiceUi::Confirm(), quote.status == ExchangeStatus::Ready ? L"F 환전하기" : L"환전 불가",
               quote.status == ExchangeStatus::Ready);
        text(20, 391, m_exchangeResult.substr(0, 36), gold, 14);
        text(20, 414, m_exchangeResult.substr((std::min)(size_t{36}, m_exchangeResult.size())), gold, 14);
        text(20, 472, L"왼쪽 마석 아이콘으로도 등급을 선택할 수 있습니다.", muted, 13);
        text(20, 500, L"선택한 마석만 차감하고 스톤을 지급합니다.", muted, 13);
        return;
    }

    if (m_townService == TownService::EssenceRemoval)
    {
        text(20, 14, L"신전 · 정수 제거", gold, 22);
        const auto count = AbsorbedEssenceCount();
        text(20, 52, count ? L"제거할 정수를 선택하세요 · 개당 3,000스톤" : L"흡수한 정수 없음", muted, 14);
        for (size_t slot = 0; slot < EssenceCapacity(); ++slot)
        {
            const auto *essence = m_absorbedEssences[slot];
            button(TownServiceUi::HospitalityOption(static_cast<int>(slot)), std::to_wstring(slot + 1) + L"  " +
                   (essence ? essence->name : L"빈 슬롯"), m_serviceSelection == static_cast<int>(slot), essence != nullptr);
        }
        button(TownServiceUi::Confirm(), m_serviceSelection < 0 ? L"F 정수 제거" : L"F 선택한 정수 제거",
               m_serviceSelection >= 0, count > 0);
        text(20, 391, m_serviceResult, gold, 14);
        return;
    }
    if (m_townService == TownService::Lodging || m_townService == TownService::Meals)
    {
        const bool lodging = m_townService == TownService::Lodging;
        text(20, 14, lodging ? (m_activeDistrict == 5 ? L"여관 · 객실" : L"여관 · 공동 숙소") : L"식사 주문", gold, 22);
        text(20, 50, m_dialogueRole, muted, 12);
        const size_t count = lodging ? TownHospitality::StayNames.size() : TownHospitality::Meals.size();
        bool selectionAvailable = false;
        for (size_t i = 0; i < count; ++i)
        {
            const int row = static_cast<int>(i);
            const bool selected = m_serviceSelection == row;
            std::wstring label = std::to_wstring(row + 1) + L"  ";
            if (lodging)
            {
                const auto quote = TownHospitality::QuoteLodging(row, m_gameMinutes, m_activeDistrict);
                label += TownHospitality::StayNames[i];
                label += L" · " + TownHospitality::DateTime(quote.wakeMinute) + L" · " +
                    std::to_wstring(quote.price) + L"스톤";
            }
            else
            {
                const auto &meal = TownHospitality::Meals[i];
                label += std::wstring(meal.name) + L" · " + std::to_wstring(meal.price) + L"스톤";
            }
            button(TownServiceUi::HospitalityOption(row), label, selected);
            selectionAvailable |= selected;
        }
        button(TownServiceUi::Confirm(), lodging ? L"F 숙박 결제" : L"F 주문 결제", false, selectionAvailable);
        text(20, 385, L"보유 " + std::to_wstring(m_inventory.Stones()) + L"스톤", muted, 14);
        text(20, 419, m_serviceResult, gold, 14);
        return;
    }

    if (m_townService == TownService::Shop)
        UiAssets::Draw(m_renderer,UiAssets::ShopIcon(m_serviceShop),layout.X(panel.x+18),layout.Y(10),30*u,30*u,u);
    text(m_townService == TownService::Shop ? 54.f : 20.f, 14, m_townService == TownService::Shop ? std::wstring(ShopName(m_serviceShop))
                                                   : L"대장간 · 착용 장비 수리", gold, 22);
    text(20, 50, m_dialogueRole, muted, 12);
    if (m_townService == TownService::Shop)
    {
        button(TownServiceUi::Buy(), L"구매", !m_serviceSelling);
        button(TownServiceUi::Sell(), L"판매", m_serviceSelling);
        UiAssets::Draw(m_renderer,UiAssets::Asset::currency_stone_wallet,layout.X(panel.x+260),layout.Y(91),20*u,20*u,u);
        text(286, 94, std::to_wstring(m_inventory.Stones()) + L"스톤", gold, 14, 210);
        text(20, 130, m_serviceSelling ? L"아이콘 클릭: 1개 판매 · 호버: 상세 정보"
                                     : L"아이콘 클릭: 1개 구매 · 호버: 상세 정보", muted, 13);
        const auto offers = TownServiceOffers();
        const int last = offers.empty() ? 0 : static_cast<int>((offers.size() - 1) / TownServiceUi::PageSize);
        m_servicePage = (std::clamp)(m_servicePage, 0, last);
        for (int i = 0; i < TownServiceUi::PageSize; ++i)
        {
            const size_t at = static_cast<size_t>(m_servicePage * TownServiceUi::PageSize + i);
            if (at >= offers.size()) break;
            DrawInventoryItem(layout, TownServiceUi::Item(i), offers[at], !m_serviceSelling);
        }
        if (offers.empty())
            text(20, 180, m_serviceSelling ? L"이 상점에 판매할 소지품이 없습니다." : L"판매 중인 상품이 없습니다.",
                 muted, 15);
        text(20, 448, L"휠 / [ ] 페이지 " + std::to_wstring(m_servicePage + 1) + L" / " + std::to_wstring(last + 1),
             muted, 12);
    }
    else
    {
        text(20, 94, L"아이콘 클릭: 최대 내구도로 수리 · 호버: 수리비", muted, 13);
        for (int i = 0; i < 2; ++i)
        {
            const int slot = i == 0 ? PlayerStatus::MainHandSlot : PlayerStatus::OffHandSlot;
            const auto instance = m_playerStats.EquippedInstance(slot);
            if (const auto *owned = m_playerStats.FindEquipment(instance))
                DrawInventoryItem(layout, TownServiceUi::Item(i), {TownGoods::Id::Count, owned->id, instance});
        }
        text(20, 244, L"왼쪽에서 착용한 주무기와 방패가 표시됩니다.", muted, 14);
        text(20, 275, L"정상 장비는 비용 없음 · 내구도 0도 수리 가능", muted, 14);
    }
    text(20, 471, m_serviceResult.substr(0, 36), gold, 13);
    text(20, 491, m_serviceResult.substr((std::min)(size_t{36}, m_serviceResult.size())), gold, 13);
    text(20, 525, m_townService == TownService::Repair ? L"완전 수리비: 기준가 50%"
            : L"매입가: 기준가 40% · 장비는 내구도 반영 (일부 가격 임시)", muted, 12);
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
    const float x = InteractionHud::LogX*u, y = h-(InteractionHud::LogBottom+InteractionHud::LogHeight)*u;
    const float width = w-2*x, height = InteractionHud::LogHeight*u;
    if (!UiAssets::Draw(m_renderer,UiAssets::Asset::ui_message_log_panel,x,y,width,height,u))
        m_renderer.Rect(x,y,width,height,{.035f,.045f,.06f,.91f});
    const auto &messages = m_systemMessages.Messages();
    const size_t first = m_systemMessages.FirstVisible();
    const size_t end = (std::min)(messages.size(),first+SystemMessageLog::VisibleRows);
    m_renderer.Text(x+22*u,y+23*u,end < messages.size() ? L"시스템 메시지 · 이전 기록 · 휠" :
        L"시스템 메시지 · 휠로 기록 보기",{.65f,.72f,.73f,1},11*u,width-44*u);

    for (size_t i=first;i<end;++i)
    {
        const auto &message=messages[i];
        Color color = {.84f, .87f, .88f, 1};
        if (message.kind == SystemMessageKind::Gain)
            color = {.57f, .88f, .65f, 1};
        else if (message.kind == SystemMessageKind::Loss)
            color = {.95f, .74f, .43f, 1};
        else if (message.kind == SystemMessageKind::Status)
            color = {1, .47f, .44f, 1};

        m_renderer.Text(x+22*u,y+(36+(i-first)*13)*u,message.text,color,11*u,width-44*u);
    }
}
